#include "web_dashboard.h"

#include <WebServer.h>

#include "status_report.h"
#include "command_guide_html.h" // generado desde tools/COMANDOS.md (tools/gen_command_guide.py)

static WebServer server(80);
static bool running = false;
static char json[STATUS_REPORT_MAX];

// Página única: pide /api/status cada segundo y dibuja el estado.
static const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Estado de la máquina</title>
<style>
:root{--bg:#f4f5f7;--card:#fff;--fg:#1d2330;--mut:#667085;--line:#e3e6eb;--ok:#1e8e3e;--run:#1a73e8;--bad:#d93025;--warn:#e37400}
@media (prefers-color-scheme:dark){:root{--bg:#14171c;--card:#1d2128;--fg:#e8eaed;--mut:#9aa0a6;--line:#2c313a}}
*{box-sizing:border-box}body{margin:0;font:15px/1.4 system-ui,sans-serif;background:var(--bg);color:var(--fg)}
header{display:flex;flex-wrap:wrap;gap:12px;align-items:center;padding:14px 16px;background:var(--card);border-bottom:1px solid var(--line)}
h1{font-size:18px;margin:0 auto 0 0}main{display:grid;gap:14px;padding:16px;grid-template-columns:repeat(auto-fit,minmax(300px,1fr))}
section{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:12px 14px}
h2{font-size:13px;text-transform:uppercase;letter-spacing:.05em;color:var(--mut);margin:0 0 8px}
table{width:100%;border-collapse:collapse}td,th{padding:5px 4px;border-top:1px solid var(--line);text-align:left}
th{color:var(--mut);font-weight:500;border-top:0}td.n{text-align:right;font-variant-numeric:tabular-nums}
.badge{padding:4px 12px;border-radius:99px;color:#fff;font-weight:600}.IDLE{background:var(--ok)}.RUNNING{background:var(--run)}
.FAULT,.E-STOP{background:var(--bad)}.dot{display:inline-block;width:10px;height:10px;border-radius:50%;background:var(--line)}
.on{background:var(--ok)}.mut{color:var(--mut)}#err{color:var(--warn);display:none}
header a{color:var(--run);text-decoration:none;font-weight:500}header a:hover{text-decoration:underline}
</style></head><body>
<header><h1>Estado de la máquina</h1><a href="/help">Comandos</a><span id="err">Sin conexión con el equipo</span>
<span class="badge" id="state">…</span></header>
<main>
<section><h2>General</h2><table id="general"></table></section>
<section><h2>Motores</h2><table><thead><tr><th>Motor</th><th>Estado</th><th class="n">Posición</th><th class="n">Velocidad</th></tr></thead><tbody id="motors"></tbody></table></section>
<section><h2>Sensores</h2><table><thead><tr><th>Sensor</th><th>Estado</th><th class="n">Valor</th><th class="n">Cuenta</th></tr></thead><tbody id="sensors"></tbody></table></section>
<section><h2>Salidas</h2><table><thead><tr><th>Salida</th><th>Estado</th><th class="n">Duty</th></tr></thead><tbody id="outputs"></tbody></table></section>
<section><h2>Contadores</h2><table><thead><tr><th>Contador</th><th>Entrada</th><th class="n">Cuenta</th><th>Estado</th></tr></thead><tbody id="counters"></tbody></table></section>
</main>
<script>
const $=id=>document.getElementById(id);
function row(cells){const tr=document.createElement('tr');for(const c of cells){const td=document.createElement('td');
if(c instanceof Node)td.append(c);else td.textContent=c;if(typeof c==='number')td.className='n';tr.append(td)}return tr}
function dot(on){const s=document.createElement('span');s.className='dot'+(on?' on':'');return s}
function fill(id,rows){$(id).replaceChildren(...rows.map(row))}
function dur(s){const h=Math.floor(s/3600),m=Math.floor(s%3600/60);return h+' h '+m+' min'}
async function tick(){try{const r=await fetch('/api/status',{cache:'no-store'});const d=await r.json();
$('err').style.display='none';const b=$('state');b.textContent=d.state;b.className='badge '+d.state;
fill('general',[['Firmware',d.fw],['Fallo',d.fault],['Reloj',d.clock||'sin ajustar'],
['Receta',d.recipe?('Receta '+d.recipe.id+' · paso '+d.recipe.step):'ninguna'],['En marcha desde',dur(d.uptime)],['WiFi',d.wifi.rssi+' dBm']]);
fill('motors',d.motors.map(m=>[m.name,m.state,m.pos,m.speed]));
fill('sensors',d.sensors.map(s=>[s.name,dot(s.state),s.value+(s.unit?' '+s.unit:''),s.count]));
fill('outputs',d.outputs.map(o=>[o.name,dot(o.state),o.pwm?o.duty+' %':'—']));
fill('counters',d.counters.map(c=>['C'+c.id,c.input<0?'—':c.input_name,c.value,c.input<0?'—':(c.running?'contando':'en pausa')]));
}catch(e){$('err').style.display='inline'}}
tick();setInterval(tick,1000);
</script></body></html>)HTML";

static void handle_page(void)
{
    server.send_P(200, "text/html; charset=utf-8", PAGE);
}

static void handle_status(void)
{
    if (status_report_json(json, sizeof(json)) == 0)
    {
        server.send(500, "application/json", "{\"error\":\"status too large\"}");
        return;
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", json);
}

// Guía de comandos: HTML ya comprimido, se envía tal cual desde la flash.
static void handle_help(void)
{
    server.sendHeader("Content-Encoding", "gzip");
    server.send_P(200, "text/html; charset=utf-8", (PGM_P)COMMAND_GUIDE_GZ, COMMAND_GUIDE_GZ_LEN);
}

static void handle_not_found(void)
{
    server.send(404, "text/plain", "Not found");
}

void web_dashboard_start(void)
{
    if (running)
        return;
    static bool routes = false; // las rutas se registran una sola vez (hay reconexiones)
    if (!routes)
    {
        server.on("/", HTTP_GET, handle_page);
        server.on("/api/status", HTTP_GET, handle_status);
        server.on("/help", HTTP_GET, handle_help);
        server.onNotFound(handle_not_found);
        routes = true;
    }
    server.begin();
    running = true;
}

void web_dashboard_stop(void)
{
    if (!running)
        return;
    server.stop();
    running = false;
}

void web_dashboard_update(void)
{
    if (running)
        server.handleClient();
}
