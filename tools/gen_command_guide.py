"""Genera la página /help del dashboard web a partir de tools/COMANDOS.md.

PlatformIO lo ejecuta antes de compilar (extra_scripts = pre:...). Convierte
el Markdown a HTML con el estilo del dashboard, lo comprime con gzip y lo
escribe como array en src/modules/net/command_guide_html.h (archivo generado,
fuera de git). Solo reescribe el header si el contenido cambia, para no forzar
recompilaciones.

También se puede ejecutar a mano: python tools/gen_command_guide.py

El conversor cubre solo lo que usa la guía: títulos #..###, párrafos, --- ,
tablas (con \\| para una barra dentro de una celda), bloques ``` , listas
con - o 1. (con líneas de continuación sangradas), **negrita** y `código`.
"""

import gzip
import html
import re
from pathlib import Path

SRC_REL = "tools/COMANDOS.md"
OUT_REL = "src/modules/net/command_guide_html.h"

CSS = """
:root{--bg:#f4f5f7;--card:#fff;--fg:#1d2330;--mut:#667085;--line:#e3e6eb;--link:#1a73e8}
@media (prefers-color-scheme:dark){:root{--bg:#14171c;--card:#1d2128;--fg:#e8eaed;--mut:#9aa0a6;--line:#2c313a;--link:#8ab4f8}}
*{box-sizing:border-box}body{margin:0;font:15px/1.5 system-ui,sans-serif;background:var(--bg);color:var(--fg)}
header{position:sticky;top:0;display:flex;gap:16px;align-items:center;padding:14px 16px;background:var(--card);border-bottom:1px solid var(--line)}
a{color:var(--link);text-decoration:none}a:hover{text-decoration:underline}
h1{font-size:18px;margin:0}main{max-width:920px;margin:0 auto;padding:4px 16px 48px}
h2{font-size:20px;margin:32px 0 8px;scroll-margin-top:64px}h3{font-size:16px;margin:24px 0 6px;scroll-margin-top:64px}
nav{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:10px 16px;margin:16px 0}
nav ul{list-style:none;margin:6px 0 0;padding:0}nav li{margin:3px 0}nav .sub{font-size:13px;color:var(--mut)}
.tw{overflow-x:auto}table{border-collapse:collapse;margin:8px 0}
th,td{padding:5px 8px;border:1px solid var(--line);text-align:left;vertical-align:top}th{background:var(--card);color:var(--mut);font-weight:600}
code{font:13px ui-monospace,Consolas,monospace;background:var(--card);border:1px solid var(--line);border-radius:4px;padding:0 4px}
pre{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:10px 12px;overflow-x:auto}
pre code{border:0;padding:0;background:none}hr{border:0;border-top:1px solid var(--line);margin:28px 0}
""".strip()


def inline(text):
    out = []
    for part in re.split(r"(`[^`]*`)", text):
        if len(part) >= 2 and part[0] == "`" and part[-1] == "`":
            out.append("<code>" + html.escape(part[1:-1].replace("\\|", "|")) + "</code>")
        else:
            t = html.escape(part.replace("\\|", "|"))
            out.append(re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", t))
    return "".join(out)


def table_cells(line):
    s = line.strip()
    if s.startswith("|"):
        s = s[1:]
    if s.endswith("|") and not s.endswith("\\|"):
        s = s[:-1]
    return [c.strip() for c in re.split(r"(?<!\\)\|", s)]


def convert(md):
    """Devuelve (título, html del cuerpo, lista de (nivel, id, texto) de h2/h3)."""
    lines = md.splitlines()
    body, toc = [], []
    title = "Comandos"
    para, items, list_tag = [], [], None
    n_sec = 0

    def flush():
        nonlocal para, items, list_tag
        if para:
            body.append("<p>" + inline(" ".join(para)) + "</p>")
            para = []
        if items:
            body.append("<%s>%s</%s>" % (list_tag, "".join("<li>" + inline(i) + "</li>" for i in items), list_tag))
            items, list_tag = [], None

    i = 0
    while i < len(lines):
        line = lines[i]
        stripped = line.strip()

        if stripped.startswith("```"):
            flush()
            code = []
            i += 1
            while i < len(lines) and not lines[i].strip().startswith("```"):
                code.append(lines[i])
                i += 1
            body.append("<pre><code>" + html.escape("\n".join(code)) + "</code></pre>")
        elif not stripped:
            flush()
        elif stripped == "---":
            flush()
            body.append("<hr>")
        elif m := re.match(r"(#{1,3})\s+(.*)", stripped):
            flush()
            level, text = len(m.group(1)), m.group(2)
            if level == 1:
                title = text
            else:
                n_sec += 1
                sid = "s%d" % n_sec
                toc.append((level, sid, text))
                body.append('<h%d id="%s">%s</h%d>' % (level, sid, inline(text), level))
        elif stripped.startswith("|"):
            flush()
            rows = []
            while i < len(lines) and lines[i].strip().startswith("|"):
                rows.append(table_cells(lines[i]))
                i += 1
            i -= 1
            head = rows[0]
            data = [r for r in rows[1:] if not all(re.fullmatch(r":?-+:?", c) for c in r)]
            t = ["<div class=tw><table><thead><tr>"]
            t += ["<th>" + inline(c) + "</th>" for c in head]
            t.append("</tr></thead><tbody>")
            for r in data:
                t.append("<tr>" + "".join("<td>" + inline(c) + "</td>" for c in r) + "</tr>")
            t.append("</tbody></table></div>")
            body.append("".join(t))
        elif m := re.match(r"(-|\d+\.)\s+(.*)", stripped):
            if para:
                flush()
            tag = "ul" if m.group(1) == "-" else "ol"
            if list_tag and list_tag != tag:
                flush()
            list_tag = tag
            items.append(m.group(2))
        elif items and line.startswith((" ", "\t")):
            items[-1] += " " + stripped
        else:
            if items:
                flush()
            para.append(stripped)
        i += 1
    flush()
    return title, "\n".join(body), toc


def build_page(md):
    title, body, toc = convert(md)
    # Índice: cada h2 en una línea y sus h3 debajo, en pequeño (hasta los ':').
    nav = []
    for level, sid, text in toc:
        if level == 2:
            nav.append(['<a href="#%s">%s</a>' % (sid, inline(text)), []])
        elif nav:
            nav[-1][1].append('<a href="#%s">%s</a>' % (sid, inline(text.split(":")[0])))
    nav = "".join(
        "<li>%s%s</li>" % (h2, "<br><span class=sub>%s</span>" % " · ".join(subs) if subs else "")
        for h2, subs in nav
    )
    t = html.escape(title)
    return (
        "<!doctype html><html lang=es><head><meta charset=utf-8>"
        '<meta name=viewport content="width=device-width,initial-scale=1">'
        "<title>%s</title><style>%s</style></head><body>"
        '<header><a href="/">&larr; Estado</a><h1>%s</h1></header><main>'
        "<nav><strong>Contenido</strong><ul>%s</ul></nav>%s</main></body></html>"
    ) % (t, CSS, t, nav, body)


def build_header(md):
    page = build_page(md).encode("utf-8")
    gz = gzip.compress(page, compresslevel=9, mtime=0)
    rows = []
    for k in range(0, len(gz), 20):
        rows.append("    " + ",".join("0x%02x" % b for b in gz[k:k + 20]) + ",")
    return (
        "// Generado por tools/gen_command_guide.py a partir de tools/COMANDOS.md.\n"
        "// No editar: se regenera en cada compilación.\n"
        "#pragma once\n\n"
        "#include <stddef.h>\n"
        "#include <pgmspace.h>\n\n"
        "// Página /help comprimida con gzip (%d bytes de HTML).\n"
        "static const unsigned char COMMAND_GUIDE_GZ[] PROGMEM = {\n%s\n};\n"
        "static const size_t COMMAND_GUIDE_GZ_LEN = sizeof(COMMAND_GUIDE_GZ);\n"
    ) % (len(page), "\n".join(rows))


def generate(root):
    src = Path(root) / SRC_REL
    out = Path(root) / OUT_REL
    text = build_header(src.read_text(encoding="utf-8"))
    if out.exists() and out.read_text(encoding="utf-8") == text:
        return
    out.write_text(text, encoding="utf-8", newline="\n")
    print("gen_command_guide: %s -> %s" % (SRC_REL, OUT_REL))


try:
    Import("env")  # noqa: F821  (definido por PlatformIO/SCons)
    generate(env.subst("$PROJECT_DIR"))  # noqa: F821
except NameError:
    if __name__ == "__main__":
        generate(Path(__file__).resolve().parent.parent)
