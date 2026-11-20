"""Genera project_structure.txt con el árbol de src/ (carpetas primero, en orden).

Uso, desde la raíz del repositorio:
    python tools/describe_tree.py             # muestra el árbol, lo guarda y espera ENTER
    python tools/describe_tree.py --no-pause  # sin esperar (terminal, scripts)
"""

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUTPUT = ROOT / "project_structure.txt"


def has_files(folder):
    return any(p.is_file() for p in folder.rglob("*"))


def describe_tree(folder, prefix=""):
    """Árbol con conectores ├── / └──; omite carpetas vacías."""
    entries = [p for p in folder.iterdir() if p.is_file() or has_files(p)]
    entries.sort(key=lambda p: (p.is_file(), p.name.lower()))
    lines = []
    for i, entry in enumerate(entries):
        last = i == len(entries) - 1
        lines.append(f"{prefix}{'└── ' if last else '├── '}{entry.name}{'/' if entry.is_dir() else ''}")
        if entry.is_dir():
            lines.extend(describe_tree(entry, prefix + ("    " if last else "│   ")))
    return lines


def main():
    # La consola de Windows puede no admitir los caracteres del árbol.
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    output ="\n".join(["src/"] + describe_tree(ROOT / "src")) + "\n"
    print("\nPROJECT STRUCTURE\n")
    print(output)
    OUTPUT.write_text(output, encoding="utf-8", newline="\n")
    print(f"Saved to {OUTPUT.name}")
    if "--no-pause" not in sys.argv:
        input("\nPress ENTER to exit...")


if __name__ == "__main__":
    main()
