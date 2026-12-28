#!/usr/bin/env python3
"""Compact report generated from final V4.3 logs and actual PTY frames."""
from pathlib import Path
import csv,statistics as st,json,re,sys
from html import escape
root=Path(__file__).resolve().parents[1]
r=root/'results-v4'
combat=list(csv.DictReader((r/'combat.csv').open()))
exp=list(csv.DictReader((r/'expeditions.csv').open()))
assert len(combat)==21120 and len(exp)==10752
slime=[v for v in combat if v['scenario']=='Slime']
tactical=[v for v in slime if v['policy']=='0']
attack=[v for v in slime if v['policy']=='1']
guard=[v for v in slime if v['policy']=='2']
assert len(tactical)==672 and len(attack)==96 and len(guard)==192
count=lambda a,k:sum(int(v[k]) for v in a)
avg=lambda a,k:st.mean(int(v[k]) for v in a)
fmt=lambda v:f'{v:,.0f}'.replace(',','.')
num=lambda v:f'{v:.2f}'.replace('.',',')
pct=lambda v:f'{v:.1f}'.replace('.',',')+' %'
units=int(re.search(r'passed \((\d+) assertions\)',(r/'rules.txt').read_text()).group(1))
world=int(re.search(r'(\d+) assertions; 0 failed',(r/'expedition-tests.txt').read_text()).group(1))
pty=(r/'pty.txt').read_text()
assert pty.count('PASS ')==14,pty
frames=json.loads((r/'frames.json').read_text())
def table(headers,data):
    return '<table><thead><tr>'+''.join('<th>'+escape(str(v))+'</th>' for v in headers)+'</tr></thead><tbody>'+''.join('<tr>'+''.join('<td>'+escape(str(v))+'</td>' for v in row)+'</tr>' for row in data)+'</tbody></table>'
def frame(key,name,cls):
    return '<div class="frame"><small>'+name+'</small><pre class="'+cls+'">'+escape('\n'.join(frames[key]))+'</pre></div>'
groups=[]
for rt in range(120,481,60):
    row=[f'{rt} ms']
    for b in ['barbarian','mage','balanced']:
        x=[v for v in tactical if int(v['reaction_ms'])==rt and v['build']==b]
        row.append(f"{count(x,'win')}/{len(x)}")
    groups.append(row)
pol=['Sigilo','Tesoro','Caminar','Desafío voluntario','Carrera']
routes=[]
for i,label in enumerate(pol):
    a=[v for v in exp if v['scenario']=='3' and v['policy']==str(i)]
    def success(v):return int(v['escaped']) and (i!=1 or int(v['treasure'])>0) and (i!=3 or int(v['dragon_encounters'])>0)
    routes.append([label,pct(100*st.mean(success(v) for v in a)),num(avg(a,'turns')),num(avg(a,'encounters'))])
html=f"""<!doctype html><html lang="es"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>DungeonCrawler — V4.3 legibilidad</title>
<style>
:root{{color-scheme:dark;--bg:#141613;--fg:#e8e8e0;--panel:#1e231f;--line:#39433a;--gold:#dcc18c}}*{{box-sizing:border-box}}body{{margin:0;background:var(--bg);color:var(--fg);font:16px/1.6 system-ui,sans-serif}}main{{max-width:980px;margin:auto;padding:36px 22px}}h1,h2{{color:var(--gold);font-family:Georgia,serif;line-height:1.15}}h1{{font-size:clamp(32px,6vw,63px);margin:7px 0 15px}}h2{{margin:35px 0 13px}}small{{color:#aab8a7}}.kicker{{color:var(--gold);font-size:12px;letter-spacing:.13em}}.stats{{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:10px;margin:20px 0}}.stat,.frame,.note{{background:var(--panel);border:1px solid var(--line);border-radius:8px;padding:14px}}.stat strong{{display:block;font-size:26px;color:var(--gold)}}.frames{{display:grid;grid-template-columns:repeat(auto-fit,minmax(350px,1fr));gap:12px}}pre{{background:#0b100f;border-radius:4px;padding:18px 8px;overflow:auto;font:clamp(7px,1.3vw,12px)/1.25 monospace;margin:7px 0 0}}.cue{{color:#67e8f9}}.impact{{color:#fff}}.perfect{{color:#70ed8b}}.block{{color:#f5d365}}.miss{{color:#f48585}}table{{border-collapse:collapse;width:100%;margin:12px 0;font-size:14px}}th,td{{border-bottom:1px solid var(--line);padding:8px;text-align:right}}th:first-child,td:first-child{{text-align:left}}th{{color:var(--gold)}}code{{color:var(--gold)}}@media(max-width:480px){{.frames{{grid-template-columns:1fr}}pre{{font-size:7px}}}}
</style><main><div class="kicker">DUNGEONCRAWLER / EXPEDITION / V4.3</div><h1>Menos pantalla. Más impacto.</h1><p>Una sola señal, un solo momento de decisión. El Slime enseña primero la regla; los enemigos posteriores juegan con ella.</p>
<div class="stats"><div class="stat"><strong>{fmt(units+world)}</strong><small>aserciones aprobadas</small></div><div class="stat"><strong>14/14</strong><small>pruebas de teclado y pantalla reales</small></div><div class="stat"><strong>{count(tactical,'win')}/{len(tactical)}</strong><small>tutoriales superados</small></div><div class="stat"><strong>{fmt(len(exp))}</strong><small>expediciones verificadas</small></div></div>
<h2>1. Interfaz de ataque</h2><p>Los siguientes cinco estados contienen las cadenas exactas capturadas por la prueba PTY de terminal. El color HTML reproduce el estilo de cada resultado; no son maquetas de una interfaz distinta. La posición en el juego es centrada, con el resto de la pantalla en blanco.</p>
<div class="frames">{frame('anticipation','Anticipación','cue')}{frame('impact','Momento de pulsar','impact')}{frame('perfect','Parry perfecto','perfect')}{frame('block','Bloqueo','block')}{frame('miss','Fallo','miss')}</div>
<p>Hasta 56 segmentos y doble altura. Un único indicador de tecla. Sin descripción del ataque, etiquetas de fase, numeración ni historial durante la reacción. El impacto se distingue por el llenado total, ángulos y blanco; se mantiene la curva de fintas y pausas V4.2. La confirmación del parry tiene una chispa, se asienta en una barra positiva y tiene un efecto metálico; bloqueo y fallo cambian color, forma y sonido. No se modifican las ventanas de las demás criaturas.</p>
<h2>2. El Slime como tutorial real</h2><ul><li>Primer encuentro de la mazmorra clásica: un Slime. En Catacombs aparece visible cerca de la entrada, sin eliminar la opción de evitar encuentros.</li><li>Una tecla W, anticipación lineal de 1400 ms, 1050 ms de preparación, 700 ms para perfecto; bloqueo tardío hasta 1000 ms, recuperación de 280 ms. Sin fintas ni golpes críticos; como máximo 2 HP de daño amenazado.</li><li>El núcleo es inmune a ataques, magia, daño por estados, emboscada y contraataques tardíos hasta un parry perfecto. El perfecto lo abre de forma permanente para el encuentro, y después admite daño normal y contraataque. Bloquear no malgasta la carga de riposte cuando el núcleo está sellado.</li></ul>
<h2>3. Pruebas contra el Slime</h2>{table(['Reacción','Bárbaro','Mago','Equilibrado'],groups)}
<p>32 semillas por celda, modelo de latencia con jitter y errores del bot. El tutorial táctico ha requerido {num(avg(tactical,'rounds'))} rondas de media y ha costado {num(avg(tactical,'damage_taken'))} HP de media. No ha habido bloqueos en esta política.</p>
{table(['Control','Victorias','Timeouts','Daño máximo causado'],[['Táctico',f"{count(tactical,'win')}/{len(tactical)}",count(tactical,'timeout'),max(int(v['damage_dealt']) for v in tactical)],['Solo ataques',f"{count(attack,'win')}/{len(attack)}",count(attack,'timeout'),max(int(v['damage_dealt']) for v in attack)],['Solo guardia (estrés)',f"{count(guard,'win')}/{len(guard)}",count(guard,'timeout'),max(int(v['damage_dealt']) for v in guard)]])}
<p>El control de solo guardia puede abrir el núcleo, pero no aprende a rematar ni recargar el riposte; sus timeouts son deliberados. El de solo ataques demuestra que no es posible ganar por fuerza bruta. Además se ha jugado la lección completa empleando el teclado real, incluyendo un ataque bloqueado, Defend, el parry y la victoria.</p>
<h2>4. Regresión de la expedición</h2>{table(['Ruta (tres plantas)','Éxito','Turnos medios','Combates medios'],routes)}<p>{fmt(len(exp))} expediciones con 21 perfiles, 16 rutas/escenarios y 32 semillas (74001–74032); {count(exp,'timeout')} timeouts. {fmt(len(combat))} combates aislados, incluidos controles. Se reutilizan las reglas de balance V4.2 para el resto, pero sustituir un enemigo y modificar el comportamiento del Slime cambia la muestra; no es una comparación causal perfecta.</p>
<h2>5. Límites y reproducción</h2><p>El WAV de feedback se sintetiza en memoria y se reproduce en Windows con WinMM. Se ha compilado Windows x64, pero no ha sido posible comprobarlo en Windows ni evaluar el sonido en esa plataforma. Linux verifica la pantalla y teclado a 80×24 y 40×16, sin depender de audio ni color. Los bots no miden satisfacción. La versión WebAssembly publicada permanece intacta. Las instrucciones y los CSV, frames y logs completos se incluyen en el ZIP de fuentes.</p>
<div class="note"><b>Orden de prueba recomendado:</b> SlimeLesson.bat → GoblinFeint.bat → DragonChain.bat → Expedition.bat. Si el primer parry te resulta tedioso o el impacto todavía no parece suficientemente contundente, esa es la siguiente iteración.</div></main></html>"""
target=Path(sys.argv[1]) if len(sys.argv)>1 else root/'research'/'DungeonCrawler_Expedition_V4_3_Report.html'
target.write_text(html,encoding='utf-8')
print(target)
