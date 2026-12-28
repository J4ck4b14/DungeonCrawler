#!/usr/bin/env python3
"""Generate the V4.2 feel report from the two final expedition matrices."""
import csv, statistics as stats, sys, re
from pathlib import Path
from html import escape
root=Path(__file__).resolve().parents[1]
results=root/'results-v4'
rows=lambda path:list(csv.DictReader(path.open()))
dev=rows(results/'expeditions.csv'); val=rows(results/'holdout.csv')
assert len(dev)==len(val)==10752, 'expected two complete 32-seed matrices'
assert {r['seed'] for r in dev}.isdisjoint({r['seed'] for r in val})
builds=['barbarian','mage','balanced']
def subset(data,scenario=3,policy=None,build=None,rt=None):
    return [r for r in data if int(r['scenario'])==scenario and (policy is None or int(r['policy'])==policy)
            and (build is None or r['build']==build) and (rt is None or int(r['reaction_ms']) in rt)]
def won(r):
    p=int(r['policy'])
    return int(r['escaped']) and (p!=1 or int(r['treasure'])>0) and (p!=3 or int(r['dragon_encounters'])>0)
def rate(a): return 100*stats.mean(won(r) for r in a)
def mean(a,k):return stats.mean(int(r[k]) for r in a)
def total(a,k):return sum(int(r[k]) for r in a)
def fmt(x,n=1):return f'{x:,.{n}f}'.replace(',','_').replace('.',',').replace('_','.')
def pct(x):return fmt(x)+' %'
def esc(s): return escape(str(s))
def table(headers,data):
    return '<div class="scroll"><table><thead><tr>'+''.join(f'<th>{esc(v)}</th>' for v in headers)+'</tr></thead><tbody>'+''.join('<tr>'+''.join(f'<td>{esc(v)}</td>' for v in row)+'</tr>' for row in data)+'</tbody></table></div>'
def class_row(p,rt=None,data=val):
    v=[rate(subset(data,policy=p,build=b,rt=rt)) for b in builds]
    return [*(pct(x) for x in v),fmt(max(v)-min(v))+' pp']
def table_reaction(p):
    return table(['Respuesta','Bárbaro','Mago','Equilibrado','Brecha'],[[str(rt)+' ms']+class_row(p,[rt]) for rt in range(120,481,60)])
policies=['Sigilo','Tesoro','Caminar','Desafío voluntario','Carrera']
route_table=table(['Ruta (3 plantas)','Éxito calibración','Éxito validación','Turnos validación','Combates validación','Turnos dragón despierto'],
    [[label,pct(rate(subset(dev,policy=p))),pct(rate(subset(val,policy=p))),fmt(mean(subset(val,policy=p),'turns')),fmt(mean(subset(val,policy=p),'encounters'),2),fmt(mean(subset(val,policy=p),'dragon_hunt_turns'),2)] for p,label in enumerate(policies)])
midtable=table(['Objetivo 240–300 ms','Bárbaro','Mago','Equilibrado','Brecha'],[[label]+class_row(p,[240,300]) for p,label in enumerate(policies)])
n= len(dev)+len(val)
ptest=(results/'pty.txt').read_text()
assert ptest.count('PASS ')==12, ptest
unit=(results/'rules.txt').read_text(); exp=(results/'expedition-tests.txt').read_text()
unit_count=int(re.search(r'passed \((\d+) assertions\)',unit).group(1))
exp_count=int(re.search(r'(\d+) assertions; 0 failed',exp).group(1))
html=f"""<!doctype html><html lang="es"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>DungeonCrawler — V4.2 Feel & Hunt</title>
<style>
:root{{color-scheme:dark;--bg:#141613;--panel:#20241e;--fg:#e9e9d8;--muted:#aeb5a6;--gold:#dcc18c;--line:#3a4438}}*{{box-sizing:border-box}}body{{margin:0;background:var(--bg);color:var(--fg);font:16px/1.65 system-ui,sans-serif}}main{{max-width:1070px;margin:auto;padding:45px 24px}}h1,h2,h3{{font-family:Georgia,serif;color:var(--gold);line-height:1.15}}h1{{font-size:clamp(35px,6vw,63px);margin:12px 0}}h2{{margin:42px 0 15px;font-size:30px}}.lead{{font-size:20px;color:var(--muted)}}.kicker{{font-size:12px;letter-spacing:.15em;color:var(--gold)}}.cards{{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px;margin:25px 0}}.card,.notice{{padding:17px;background:var(--panel);border:1px solid var(--line);border-radius:8px}}.card strong{{font-size:27px;color:var(--gold);display:block}}.card small{{color:var(--muted)}}.scroll{{overflow:auto}}table{{border-collapse:collapse;width:100%;margin:12px 0;font-size:14px}}th,td{{padding:9px 10px;border-bottom:1px solid var(--line);text-align:right;white-space:nowrap}}th:first-child,td:first-child{{text-align:left}}th{{color:var(--gold);background:var(--panel)}}a{{color:var(--gold)}}code{{color:#f0d7a8}}pre{{overflow:auto;padding:16px;background:var(--panel);border-radius:8px}}@media print{{:root{{color-scheme:light;--bg:white;--fg:#242822;--gold:#795519;--panel:#f5f4ed;--line:#ddd;--muted:#555}}body{{font-size:11pt}}h2{{break-after:avoid}}table{{break-inside:avoid}}}}
</style><main><div class="kicker">DUNGEONCRAWLER / EXPEDITION / V4.2 FEEL & HUNT</div>
<h1>Que el golpe se pueda leer.</h1><p class="lead">El objetivo no es que el jugador reaccione a una letra sin contexto, sino que aprenda la intención del enemigo, anticipe la caída y se reponga de sus errores.</p>
<div class="cards"><div class="card"><strong>{fmt(n,0)}</strong><small>expediciones simuladas</small></div><div class="card"><strong>21</strong><small>perfiles de reacción y clase</small></div><div class="card"><strong>{fmt(unit_count+exp_count,0)}</strong><small>aserciones aprobadas</small></div><div class="card"><strong>12/12</strong><small>pruebas de terminal Linux</small></div></div>
<div class="notice"><b>Lectura principal:</b> El sigilo mantiene una vía de extracción muy fiable. La carrera reduce turnos, pero a cambio disminuye la tasa de extracción respecto al sigilo. En la banda 240–300 ms y las semillas de validación, el desafío voluntario al dragón queda entre {pct(min(rate(subset(val,policy=3,build=b,rt=[240,300])) for b in builds))} y {pct(max(rate(subset(val,policy=3,build=b,rt=[240,300])) for b in builds))}. La prueba demuestra comportamiento y resultados bajo el modelo, no satisfacción humana.</div>
<h2>1. Qué se aprende de Expedition 33</h2><p>El director creativo explica que la reacción permite implicar al jugador durante el turno rival. Los desarrolladores también describen un problema muy pertinente: al perder un golpe de una cadena difícil de leer, era fácil perder los restantes. Introdujeron una última oportunidad más legible y ajustaron las señales. El equipo de sonido trabajó en cues consistentes que indican el momento de impacto. La idea transferida aquí es anticipación y recuperación legibles, no reproducir sus coreografías ni recursos.</p>
<ul><li><a href="https://www.gamesradar.com/games/rpg/clair-obscur-expedition-33-creative-director-put-parrying-in-his-turn-based-rpg-after-playing-sekiro-and-thinking-why-cant-i-parry-in-my-game/">GamesRadar: entrevista al director Guillaume Broche</a>.</li><li><a href="https://mobilesyrup.com/2025/11/27/clair-obscur-expedition-33-devs-combat-hard-juicy/">MobileSyrup: retrospectiva de legibilidad y dificultad</a>.</li><li><a href="https://www.gamesradar.com/games/rpg/parrying-was-not-easy-clair-obscur-expedition-33-devs-had-to-turn-to-sound-to-fix-an-integral-part-of-the-jrpgs-combat/">GamesRadar: señales sonoras, GDC 2026</a>.</li><li><a href="https://news.xbox.com/en-us/2024/08/28/clair-obscur-expedition-33-combat-breakdown-preview/">Xbox Wire: explicación del combate y defensa</a>.</li></ul>
<h2>2. Coreografía y aislamiento de inputs</h2><p>Tras entrar en una secuencia, 1050 ms de preparación libre de penalización. El primer movimiento tiene 420 ms adicionales de anticipación. Las teclas se muestran desde el inicio; los golpes pesados añaden 180 ms de preparación con un tramo suspendido. Las fintas no son una segunda ventana ni una moneda al aire: la curva avanza al 65 %, se detiene, retrocede al 35 % y vuelve a subir. En todas las coreografías V4.2, la barra llena coincide con el único impacto real. Las variantes siguen un ciclo por ronda, especie y acción. El final de la ventana deja 280 ms para recuperar postura: se descartan teclas en ese intervalo.</p>
{table(['Fase','Comportamiento','Input'],[['Preparación','1050 ms','Ignorado'],['Anticipación','Lead propio +420 ms al primer golpe','Prematuro = fallo del golpe'],['Finta','Avance / pausa / retroceso / commit','Leer la misma tecla'],['Impacto','Barra completa / STRIKE','Perfect / block / miss'],['Recuperación','280 ms','Ignorado'],['Silencio de frase','P. ej. 440 ms antes de llama','Ignorado']])}
<p>Se conservan los pesos por impacto, la secuencia de cola y fuego, los porcentajes de daño y las reglas de carga de V4.1. El plazo antes del impacto pesado ya no se confunde con un segundo STRIKE. Esto aumenta la ventana efectiva respecto a una respuesta al antiguo pseudo-release: es una modificación intencionada de legibilidad y debe comprobarse con jugadores humanos.</p>
<h2>3. Encontrar y ser encontrado</h2><ul><li>El dragón ocupa siete casillas reales; gigante y trol tienen huella de cuatro. La niebla solo muestra las partes visibles. Los cuerpos son obstáculos para el jugador y para otros actores; su movimiento comprueba la huella entera.</li><li>WASD entra directamente en combate al contactar, eliminando F. Un contacto sigiloso por un lado ciego (o con una criatura dormida) da iniciativa y daño adicional de hasta el 15 % de vida máxima, tope 12 y no letal. Contactar de frente da iniciativa salvo si el enemigo está preparado o persiguiendo. Si tiene iniciativa el enemigo, el jugador empieza preparado para responder pero sin carga de riposte.</li><li>Creep: 1 celda, mucho menos ruido y los perseguidores pueden avanzar más durante los pasos lentos. Walk: 1 celda y ruido normal. Run: hasta 2 celdas, mucho ruido, tres impulsos de aliento; al agotarse, camina, y cada acción normal recupera uno. No atraviesa paredes, puertas cerradas, criaturas o recursos como si no existieran.</li><li>El licántropo investiga sonido real o huellas recientes (12 turnos, alcance por ruta de hasta 8). Se aproxima a la última pista, revisa los alrededores más despacio y solo entra en persecución al confirmar contacto visual. La visión de búsqueda tiene un cono frontal de 90 grados y rango de cinco; las puertas y piedras bloquean la vista. No recibe la posición actual de un jugador oculto. Las pistas no se guardan indefinidamente.</li></ul>
<h2>4. Matriz de expedición</h2><p>32 semillas de calibración (64001–64032) y 32 semillas independientes (74001–74032), siete tiempos de reacción (120, 180, 240, 300, 360, 420 y 480 ms), tres builds, 16 combinaciones de planta/objetivo. 10.752 expediciones por matriz. Los bots ven solo el mapa observable, no las casillas ocultas ni el HP oculto. Las políticas de desplazamiento son deliberadamente simples. Éxito aquí significa extracción viva y, cuando proceda, tesoro o encuentro voluntario con dragón.</p>
{route_table}
<p><b>Lectura de carrera:</b> permite reducir trayecto, pero el riesgo aumenta; no se exige combatir siempre. Creep mantiene al dragón dormido en la ruta periférica. Las rutas voluntarias son distintas: la cifra de desafío no implica que todos los jugadores deban enfrentarse al dragón.</p>
<h3>Validación: público objetivo de 240–300 ms</h3>{midtable}
<h3>Tesoro: por latencia (32 partidas por celda)</h3>{table_reaction(1)}
<h3>Desafío voluntario: por latencia (32 partidas por celda)</h3>{table_reaction(3)}
<h3>Comportamiento del mundo en las semillas de validación</h3>
{table(['Evento','Número'],[[name,fmt(total(val,key),0)] for name,key in [('Emboscadas traseras','rear_ambushes'),('Iniciativas enemigas','enemy_openings'),('Iniciativas frontales del jugador','player_openings'),('Turnos de investigación','hunter_investigate_turns'),('Turnos de búsqueda local','hunter_search_turns'),('Turnos de persecución visual','hunter_pursuit_turns'),('Timeouts','timeout')]])}
<h2>5. Verificación y límites</h2>
<p>Regresión C++: {fmt(unit_count,0)} aserciones; reglas de expedición/coreografía: {fmt(exp_count,0)}. Ambos sin fallos. PTY real: 12 pruebas aprobadas, incluida finta legible, input ignorado durante la preparación, recuperación tras fallo, silencio y cadena de fuego. No se confunde el modelo de latencia con una prueba de humanos. La build Windows x64 se ha compilado mediante LLVM-MinGW y se ha identificado como ejecutable PE32+, pero no se ha ejecutado en Windows. El juego no ha sido migrado a Unity ni se ha actualizado la build WebAssembly de itch.</p>
<p>No se pretende establecer una frecuencia óptima de combates. Las clases conservan sus fórmulas V4.1. La comparación histórica de porcentajes V4.1 con V4.2 está confundida por huellas, ritmo, IA, iniciativa, rutas y ventanas; no se debe atribuir el cambio a un único ajuste. Las simulaciones no miden aprendizaje, lectura del señuelo, sorpresa, fatiga mental ni el retraso real de pantalla/teclado de cada equipo. Las terminales nativas no distinguen siempre key-up y autorrepetición; pulsar, no mantener.</p>
<p>Recomendación de playtest: primero <code>GoblinFeint.bat</code>, después <code>DragonChain.bat</code>, luego <code>SleepingKing.bat</code> (probar la misma semilla con caminar y correr si se desea) y finalmente <code>Expedition.bat</code>, opción 4 equilibrado. Fíjate en cuánto tiempo necesitas para preparar las manos, si la finta se distingue antes de su compromiso y si el cazador parece actuar con información limitada.</p>
<p>Los CSV y logs completos se adjuntan al código fuente. Instrucciones reproducibles en BUILD_V42.md.</p></main></html>"""
target=Path(sys.argv[1]) if len(sys.argv)>1 else root/'research'/'DungeonCrawler_Expedition_V4_2_Report.html'
target.write_text(html,encoding='utf-8')
print(target)
