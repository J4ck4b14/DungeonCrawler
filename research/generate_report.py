#!/usr/bin/env python3
"""Regenerate the measured V4 reconstruction report and grouped CSV summaries."""
from pathlib import Path
import csv
from collections import defaultdict
from html import escape
root=Path(__file__).resolve().parents[1]
results=root/'results'
def groups(file, keys):
    rows=defaultdict(list)
    with (results/file).open() as f:
        for row in csv.DictReader(f):
            row={k:int(v) if v.lstrip('-').isdigit() else v for k,v in row.items()}
            rows[tuple(row[k] for k in keys)].append(row)
    return rows
def total(rows,k):return sum(r[k] for r in rows)
def avg(rows,k):return total(rows,k)/len(rows)
def rate(rows,k):return 100*sum(bool(r[k]) for r in rows)/len(rows)
def parry(rows):
    n=sum(total(rows,k) for k in ('perfect','block','miss'))
    return {k+'_pct':100*total(rows,k)/n if n else 0 for k in ('perfect','block','miss')}
def combat(rows):
    return dict(n=len(rows),win_pct=rate(rows,'win'),timeout_pct=rate(rows,'timeout'),**parry(rows),
      qte_seconds=total(rows,'qte_ms')/max(1,total(rows,'guard_challenges'))/1000,mean_rounds=avg(rows,'rounds'))
def micro(rows):
    return dict(n=len(rows),**parry(rows),full_pct=rate(rows,'full'),qte_seconds=avg(rows,'qte_ms')/1000)
def expedition(rows):
    return dict(n=len(rows),escaped_pct=rate(rows,'escaped'),timeout_pct=rate(rows,'timeout'),treasure_pct=rate(rows,'treasure'),
      hunter_pursuit_pct=rate(rows,'hunter_pursuit_turns'),dragon_awake_pct=rate(rows,'dragon_hunt_turns'),
      dragon_combat_pct=rate(rows,'dragon_encounters'),mean_encounters=avg(rows,'encounters'),mean_turns=avg(rows,'turns'),mean_hp=avg(rows,'hp'))
def summarize(file,keys,fn,name):
    out=[]
    for key,rows in sorted(groups(file,keys).items()):
        out.append(dict(zip(keys,key))|fn(rows))
    with (results/name).open('w',newline='') as f:
        w=csv.DictWriter(f,fieldnames=out[0].keys());w.writeheader()
        w.writerows({k:round(v,5) if isinstance(v,float) else v for k,v in row.items()} for row in out)
    return out
c=summarize('combat.csv',['version','reaction_ms','policy'],combat,'combat-summary.csv')
m=summarize('combat.csv.timing.csv',['version','reaction_ms','noise'],micro,'micro-summary.csv')
e=summarize('expeditions.csv',['scenario','policy'],expedition,'expedition-summary.csv')
p=summarize('expeditions.csv',['scenario','policy','reaction_ms','build'],expedition,'expedition-profile-summary.csv')
b=summarize('expeditions.csv',['scenario','policy','build'],expedition,'expedition-build-summary.csv')
cb=summarize('combat.csv',['version','reaction_ms','policy','build'],combat,'combat-profile-summary.csv')
def fmt(x):return f'{x:.1f}'.replace('.',',')
def f2(x):return f'{x:.2f}'.replace('.',',')
def table(headers, rows):
    return '<div class="scroll"><table><thead><tr>'+''.join('<th>'+escape(str(x))+'</th>' for x in headers)+'</tr></thead><tbody>'+''.join('<tr>'+''.join('<td>'+escape(str(x))+'</td>' for x in row)+'</tr>' for row in rows)+'</tbody></table></div>'
sc=['Catacumbas','La cacería','Rey dormido','Las tres plantas']
po=['Extracción sigilosa','Tesoro','Sin sigilo','Desafío al dragón']
builds=['barbarian','mage','balanced'];bn={'barbarian':'Bárbaro','mage':'Mago','balanced':'Equilibrado'}
lookup={(r['version'],r['reaction_ms'],r['policy']):r for r in c}
rows=[]
for rt in range(120,481,60):
    a,d,f=[lookup[v,rt,0] for v in (2,3,4)]
    rows.append([rt,fmt(a['win_pct']),fmt(d['win_pct']),fmt(f['win_pct']),fmt(f['perfect_pct']),fmt(f['block_pct']),fmt(f['miss_pct']),f"{f2(d['qte_seconds'])} → {f2(f['qte_seconds'])}"])
controls=[[r['version'],r['reaction_ms'],'Ofensiva' if r['policy']==1 else 'Guardia intensiva',r['n'],fmt(r['win_pct']),fmt(r['timeout_pct'])] for r in c if r['policy']!=0]
exp_rows=[[sc[r['scenario']],po[r['policy']],r['n'],fmt(r['escaped_pct']),fmt(r['dragon_awake_pct']),fmt(r['dragon_combat_pct']),fmt(r['hunter_pursuit_pct']),f2(r['mean_encounters']),f2(r['mean_turns'])] for r in e]
es={(r['scenario'],r['policy']):r for r in e}
profiles=[]
for rt in range(120,481,60):
    for build in builds:
        q=[r for r in p if r['scenario']==3 and r['reaction_ms']==rt and r['build']==build]
        profiles.append([rt,bn[build],*[fmt(r['escaped_pct']) for r in q]])
class_rows=[[bn[build],*[fmt(next(r['escaped_pct'] for r in b if r['scenario']==3 and r['policy']==pol and r['build']==build)) for pol in range(4)]] for build in builds]
chart=''.join(f'<div class="chartrow"><span>{po[k]}</span><div class="bar"><span style="width:{es[3,k]["escaped_pct"]:.3f}%"></span><b>{fmt(es[3,k]["escaped_pct"])}%</b></div></div>' for k in range(4))
checks=(results/'expedition-tests.log').read_text().strip()
reg=(results/'legacy-regression.log').read_text().strip().splitlines()[-1]
page=f"""<!doctype html><html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>DungeonCrawler | Expedition V4 — informe de reconstrucción</title>
<style>
:root{{color-scheme:dark;--bg:#141613;--panel:#1e211c;--fg:#e9e9d8;--muted:#aeb5a6;--gold:#dcc18c;--line:#333c31}}
*{{box-sizing:border-box}}body{{margin:0;background:var(--bg);color:var(--fg);font:16px/1.6 system-ui,sans-serif}}main{{max-width:1120px;padding:48px 24px;margin:auto}}h1,h2,h3{{font-family:Georgia,serif;color:var(--gold);line-height:1.13}}h1{{font-size:clamp(36px,6vw,65px);margin:12px 0}}h2{{margin:48px 0 16px;font-size:30px}}h3{{font-size:22px}}p{{max-width:88ch}}a{{color:var(--gold)}}.kicker{{font:13px monospace;letter-spacing:.14em;color:var(--muted)}}.lead{{font-size:20px;color:var(--muted)}}.cards{{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:10px;margin:28px 0}}.card,.notice{{padding:18px;border:1px solid var(--line);background:var(--panel)}}.card strong{{display:block;font:32px Georgia;color:var(--gold)}}.card small{{color:var(--muted)}}.notice{{border-left:3px solid var(--gold)}}.warn{{border-left-color:#b77a48}}.scroll{{overflow:auto}}table{{border-collapse:collapse;width:100%;font-size:14px;font-variant-numeric:tabular-nums}}td,th{{padding:10px 12px;text-align:right;border-bottom:1px solid var(--line);white-space:nowrap}}td:first-child,th:first-child{{text-align:left}}th{{color:var(--gold);background:var(--panel)}}.chartrow{{display:grid;grid-template-columns:160px 1fr;gap:12px;align-items:center;margin:10px 0}}.bar{{height:26px;position:relative;background:#30362d}}.bar span{{height:100%;display:block;background:#72936e}}.bar b{{position:absolute;left:8px;top:0;color:#fff;text-shadow:0 1px 3px #000}}code,pre{{font-family:monospace;color:#e3cda0}}pre{{overflow:auto;background:var(--panel);padding:16px}}.muted{{color:var(--muted)}}@media(max-width:600px){{main{{padding:24px 14px}}.chartrow{{grid-template-columns:110px 1fr}}}}
</style></head><body><main><div class="kicker">DUNGEONCRAWLER / EXPEDITION / V4 RECONSTRUIDA</div>
<h1>La mazmorra también caza.</h1><p class="lead">Coreografías, visión espacial, depredadores y una guarida que no obliga a combatir. Vertical slice jugable en C++20.</p>
<div class="cards"><div class="card"><strong>{sum(r['n'] for r in c):,}</strong><small>combates comparados</small></div><div class="card"><strong>{sum(r['n'] for r in m):,}</strong><small>desafíos aislados</small></div><div class="card"><strong>{sum(r['n'] for r in e):,}</strong><small>expediciones</small></div><div class="card"><strong>21</strong><small>perfiles de bot</small></div></div>
<div class="notice"><b>Informe de la build entregada, no del prototipo perdido.</b> El entorno que contenía la anterior V4 se reinició antes de guardar sus archivos. Esta candidata se reconstruyó desde V3, conservando el diseño y mejorando la navegación y la persecución. Todas las tablas de este informe proceden de los nuevos CSV incluidos en el ZIP de fuente y pruebas. No se mezclan las métricas antiguas de V4 con las nuevas.</div>
<h2>1. Implementación</h2>
<ul><li><b>Combate:</b> 16 familias de enemigos con anticipaciones según gesto, peso y especie, no según daño bruto. Pesados se preparan más que otros ataques físicos del mismo enemigo; sus golpes retrasados premian esperar la señal de impacto. Especies con engaño tienen variaciones de gesto acotadas; las revisiones de ataques de los tricksters en el combate V4 se producen en rondas sistemáticas, no por una nueva tirada ambigua. El espejo de lateralidad varía dentro de una gramática estable.</li>
<li><b>Ritmo y feedback:</b> respuesta visible al pulsar y una única entrada válida por impacto. Las pausas son desarmadas; la siguiente fase no se muestra en el silencio. Duración nominal fija independiente del tiempo de respuesta. Hombre lobo: dos impactos rápidos, 420 ms de silencio y cierre pesado de peso 3. Dragón: dos impactos de cola, 440 ms de silencio, 1120 ms de anticipación de llamarada, W–W–W. La cadena reparte presupuesto 40% físico, 60% mágico antes de armadura; no añade daño, acciones ni maná adicionales a un conjuro de fuego. El daño mágico que atraviesa la guardia gobierna el estado elemental. En combate sin Defend sigue habiendo anticipación textual de la primera fase, no QTE.</li>
<li><b>Exploración:</b> radio de visión 6 con oclusión de muros, puertas y esquinas; terreno recordado distinto del visible, sin memorizar posiciones antiguas de criaturas. Movimiento directo WASD, ruido por acción y propagación atenuada por puertas. La escucha muestra indicios textuales de actores reales y dirección; INT amplía alcance. No se incorporó audio posicional nuevo.</li>
<li><b>Justicia:</b> un cazador ocupa casillas reales y sigue estímulos de vista/ruido. Advierte al acercarse a distancia de ataque; si después de la siguiente acción comprometida sigue en alcance y visión inicia combate. Los enemigos derrotados no reaparecen. El mapa se congela durante combate.</li>
<li><b>Guarida:</b> ruido, distancia y tesoro acumulan presión. Dragón dormido, inquieto, alerta y perseguidor. Caminar normalmente puede despertarlo antes y, una vez despierto, puede cerrar distancia rápidamente. Agacharse reduce ruido, pero los perseguidores tienen un avance adicional cada dos turnos de movimiento sigiloso frente a cada tres en marcha normal. Este coste se aplica al movimiento efectivo mientras persiguen; cambiar postura es gratis. La extracción no exige matarlo.</li></ul>
<h3>Tres formas de peligro</h3>
{table(['Planta','Cuadrícula (incluye muros)','Máx. actores','Identidad'],[['Catacumbas','25 × 13 = 325',3,'Territorios y patrullas'],['La cacería','29 × 13 = 377',3,'Depredador móvil; puertas'],['Rey dormido','33 × 14 = 462',1,'Cámara abierta, sigilo y tesoro']])}
<p>Plantillas diseñadas; variaciones de espejo, aparición y puertas por semilla. No son las plantas procedurales del modo clásico. El modo enlazado lleva HP, maná e inventario entre plantas (+8 HP, +4 MP al cambiar); las tres builds representan un perfil intermedio, no nivel 1. No modifica Legacy ni la progresión de la campaña. La muerte en combate permite death save interactivo, no en bots.</p>
<h2>2. Combate</h2>
<p>21 perfiles = 7 retrasos de reacción (120–480 ms, intervalos de 60) × 3 builds. 22 encuentros × 32 semillas por perfil y versión. 44.352 pruebas tácticas y 19.008 controles (ofensiva a 240 ms; guardia intensiva a 120 y 240 ms). V2/V3 usan los modos históricos del motor. Se verificó que las 42.240 filas antiguas V2/V3 del banco coinciden exactamente con las de la candidata V3 guardada. 258.048 probes aislados analizan patrones con/sin ruido de entrada. Modelo: desviación temporal de 28 ms, sobrecarga 0–24 ms, 2,5% de error de tecla y espera aprendida en golpes retrasados. No representa aprendizaje humano ni mide latencia del hardware.</p>
{table(['RT ms','V2 gana %','V3 gana %','V4 gana %','V4 perfecto %','V4 bloquea %','V4 fallo %','QTE V3→V4 s'],rows)}
<p class="muted">Tácticos; 2.112 combates por fila y versión. Perfecto, bloqueo y fallo son proporciones de impactos defendidos. QTE = tiempo virtual total por desafío de defensa; no FPS ni duración de un combate completo.</p>
<p>A 240 ms, 81,5% victorias; a 300 ms, 79,0%. La mitigación de impactos defendidos se sitúa aproximadamente en 98%. La cadencia se estabiliza entre 1,63 y 1,67 s por desafío, frente al aumento histórico con reacción más lenta. A 120–180 ms los perfectos siguen cerca de 95%: <b>el techo experto no está validado</b>. Los combos y la espera rítmica son la hipótesis, no una prueba de diversión.</p>
<h3>Controles de estrategia</h3>{table(['Versión','RT ms','Política','N','Victorias %','Agotan límite %'],controls)}
<p>Guardia intensiva no domina. Los timeouts no cuentan como victoria; límite de 80 rondas. Esta comparación usa snapshots de profundidad, no una run completa.</p>
<h2>3. Exploración: las decisiones tienen coste</h2>
<p>6.720 expediciones: 21 perfiles × 10 combinaciones escenario/política × 32 semillas (64001–64032). Bot ve solo vista y memoria, usa caminos calculados sobre mapa conocido y consume pociones por debajo de media vida. Semillas compartidas, no mapas ocultos entregados al bot. La política espacial no varía por reflexión temporal; límite 600 intentos de navegación y 80 rondas de combate. Primera pasada de prueba había revelado oscilación de la IA al rehuir enemigos; la corrección penaliza revisitas y permite confrontación tras varios movimientos repetidos. Ninguna de las 6.720 ejecuciones finales agotó el límite.</p>
<h3>Probabilidad de completar las tres plantas</h3>{chart}
{table(['Escenario','Política','N','Escapa %','Dragón caza %','Combate dragón %','Cazador persigue %','Combates medios','Turnos medios'],exp_rows)}
<p>«Dragón caza» o «cazador persigue» indica al menos un turno en tal estado. Las catacumbas y la cacería no contienen dragón. «Sin sigilo» no obliga a buscar enemigos: un bot puede despertar al dragón y escapar sin enfrentarlo. En la guarida, la marcha normal despierta al dragón en el 100% y termina en combate en el 43,8% de las expediciones. El modo enlazado prudente promedia 3,09 peleas y 150,52 turnos frente a los 259,24 observados en el prototipo perdido (comparación descriptiva, no controlada). No se ha ejecutado un ensayo espacial equivalente con el generador clásico.</p>
<h3>Equilibrio por build: un problema descubierto</h3>{table(['Build','Prudente %','Tesoro %','Sin sigilo %','Desafío %'],class_rows)}
<div class="notice warn"><b>No es un balance final:</b> en la expedición enlazada, el bárbaro tiene una probabilidad de 80,4% de extraer tras tomar el tesoro; mago 1,8% y equilibrado 0%. Son los perfiles iniciales y políticas concretas del banco, no toda posible build. No sería honesto vender la pelea con dragón como equilibrada entre clases. Se debe revisar economía de maná, equipamiento, defensa y respuesta táctica de cada clase, sin homogenizarlas. La ruta prudente sigue muy segura (97,8%); la siguiente calibración debe subir la tensión sin volver a multiplicar encuentros obligatorios.</div>
<h3>Los 21 perfiles, expedición enlazada</h3>{table(['RT ms','Build','Prudente %','Tesoro %','Sin sigilo %','Desafío %'],profiles)}
<p>32 semillas por celda. La extracción tras obtener tesoro o desafiar al dragón es mucho más exigente que la prudente; no confundir diferencias de build o políticas automáticas con reflejos humanos. En ruta sigilosa la defensa no se ejerce contra el dragón. No se ha medido percepción, fatiga, placer ni accesibilidad humana.</p>
<h2>4. Verificación</h2>
<ul><li>{escape(reg)} {escape(checks)} Las aserciones no equivalen a igual número de casos independientes. Las nuevas cubren invariantes de visión y sonido, estados, persistencia, justicia de encuentros, cadencia y daño por impacto.</li><li>10 smoke tests interactivos Linux/PTY superados, con entradas reales: rápido, tarde, absent, tecla incorrecta, temprano, pesado prematuro y sincronizado, cierre lobo, dragón con silencio/cola/llamarada y exploración directa. Son entradas interiores de ventana; no benchmark de latencia física.</li><li>Una matriz espacial de una semilla repetida obtuvo CSV idénticos byte a byte; los universos de semillas y plantillas no son exhaustivos.</li><li>Linux x86_64 compilado y probado; Windows x64 cross-compilado a PE32+ e inspeccionado, no ejecutado en Windows. CMake preparado, no ejecutado en este entorno. WebAssembly/itch y Unity no migrados. No se ha publicado ni hecho push al repositorio.</li></ul>
<h2>5. Reproducción</h2><pre>./tools/build-linux.sh
./build-local/DungeonCrawlerTests
./build-local/DungeonCrawlerExpeditionTests
./build-local/DungeonCrawlerBots results/combat.csv 32
./build-local/DungeonCrawlerBots --expedition results/expeditions.csv 32
python3 research/generate_report.py
python3 -m pip install pexpect
python3 tools/test-vertical-pty.py ./build-local/DungeonCrawlerPP</pre>
<p>Datos brutos, CSV agrupados, código y logs incluidos en Source_and_Tests. Las cifras de las tablas se regeneran a partir de los CSV finales. Pruebas y ejecución de los bots emplean el núcleo de C++ real, no una implementación paralela del combate.</p>
<div class="notice"><b>Siguiente decisión:</b> jugar Catacumbas, Cacería y sobre todo Rey Dormido; evaluar lectura de gestos, ritmo, duración de exploración y opciones de huida. Después calibrar específicamente mago y equilibrado frente al dragón, volver a comparar y solo entonces extender el sistema al generador clásico o decidir si merece portar el núcleo a Unity.</div>
</main></body></html>"""
(root/'research'/'DungeonCrawler_Expedition_V4_Report.html').write_text(page,encoding='utf-8')
