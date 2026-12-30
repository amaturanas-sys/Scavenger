# Arquitectura

## Principios
1. **Liviano por defecto.** C11 + raylib, sin motor. Cada dependencia nueva debe justificar su peso.
2. **Simulación separada del render.** `src/sim/` es C puro sin raylib: se testea sin pantalla, es determinista y portable.
3. **Datos sobre código.** El balance (efectos de acciones, valores de los reinos) vive en tablas, no en lógica dispersa.
4. **Assets como código.** Los modelos se describen en programas Kiln versionados; el GLB es un derivado.

## Estructura

```
src/
  sim/      Nucleo determinista (sin raylib)
    rng.h        xorshift32 con semilla
    noise.*      ruido de valor + fBm (terreno)
    troop.*      tropa, moral, politica, reinos
    loadout.*    amuletos, tatuajes, arbol de habilidades
    memory_map.* mapa de memoria: exploracion, olvido, marcas
    champion.*   grandes guerreros: azar, historia, dones
    clock.*      reloj de juego: dias de 30 min, estaciones, luz y noche
    climate.*    clima: temperatura, tiempo, nieve, lagos, glaciares, el deshielo y el hielo del mar
    hazards.*    frio, barro, hielo, socavones, desierto, minijuego (QTE)
    health.*     vida, sangre y heridas (jugador, tribu, enemigos)
    combat.*     armas y sus rasgos (pico, maza, martillo, sable, lanza pesada, daga de anillo; templada o fragil), enemigos (y jinetes, el soldado del reino y su ejercito: infante pesado, arquero, ballestero y carro de guerra), reglas de cada golpe y su paso por la armadura, botin, inercia montada y armas que se traban
    body.*       cuerpo humano articulado por zonas (dibujo e impactos)
    armor.*      armadura por piezas: materiales, cobertura, durabilidad
    mudas.*      las mudas del protagonista: de cual de sus ocho mudas sale cada pieza del jugador (cabeza, torso, piernas, pies), segun lo puesto (el torso, tambien segun lo que va debajo)
    gente.*      la gente: que malla lleva cada persona (y cada niño) segun su papel y su region, sus colores, y los guerreros legendarios del mundo (donde esta cada uno, su actitud, si prefiere morir y el gran guerrero que es al sumarse)
    ballistics.* armas a distancia (y cuanto les pesa la montura) y trayectoria de proyectiles
    inventory.*  inventario de assets (lee assets/inventario.tsv)
    actions.*    manos y empunadura, acciones individuales, construcciones en grupo
    economy.*    acopio, comida y recoleccion diaria, produccion por oficio, efectos del campamento, forja, fabricar a mano (y el secado en el acopio), reparar (y untar con grasa)
    world.*      el mundo de cada semilla: regiones, relieve, bordes, agua (y como esta en cada estacion: seca, helada), pueblos, tribus y estructuras (docs/MUNDO.md, docs/AGUA.md)
    hydro.*      la hidrologia: Priority-Flood, la suma del agua, los lagos por su desborde y los rios (docs/AGUA.md)
    city.*       las ciudades y aldeas: su economia por dia (gente, cosechas, granero, impuestos, talleres, tesoro, soldados y mercenarios), el saqueo de sus campos, sus precios, el tributo al kanato y el trazado que crece desde el centro
    army.*       el ejercito de los reinos y el asedio: lo que sale de la guarnicion segun el tesoro, la formacion cerrada, la velocidad del carro de guerra, las expediciones de castigo y su saqueo, la muralla y sus puertas (con el antemuro de la puerta acodada y el rodeo de los que entran y salen), la guerra, el cerco, el fuego, la rendicion y la ciudad tomada
    forge.*      la forja: las vetas de hierro y el hierro de pantano de cada mundo (de la semilla), que estacion sirve para cada receta (forja movil, hornos, taller) y la probabilidad del temple
    trade.*      el valor de las cosas en plata, precios por region, lo que vende cada mercado y las rutas de las caravanas
    riding.*     la monta: el tiro a caballo segun el arco (y el disparo parto), la lanza en ristre (y la pesada), el cansancio de la montura, la maniobra de los arqueros a caballo, el giro del torso del jinete hacia su blanco y la caida de la silla (rider_fall)
    animals.*    fauna: clases, relaciones (manada, acecho, rivalidad, huida), doma, montura, ganado (y el rebaño que sigue a la caravana), anfibios, cria (sexo, herencia, preñez)
    swarms.*     enjambres y bancos: peces, abejas, avispas, mosquitos, moscas
    fire.*       fuego que se propaga y se apaga, incendios, rayos, mantenimiento de estructuras
    buildkit.*   el kit de edificios de la edad del hierro: casas, palacios, talleres, graneros, templos del fuego y carretas de cada region, la muralla de las capitales (tramos, torres y puertas acodadas), las ruinas y las obras de la tribu, con piezas de 1 m y reglas con semilla (la puerta al frente, lo de adentro relleno, cuatro variantes), en voxeles
    voxmat.h     los materiales de las estructuras de voxeles (src/world/voxstruct.c los pinta con la paleta de su region)
    flora.*      la vegetacion baja: donde crece cada mata (por celdas de 2 m, segun la region y el agua; ni en la roca, los rios, los pueblos o los campamentos), cuanto crece con la estacion y cuanto la mueven el viento y quien pasa; y de que clase es cada arbol (flora_tree_kind) y como esta en cada estacion (flora_tree_season)
    melee.*      cuerpo a cuerpo: combos, pesado, patadas, escudo, agarre, gancho, parry, el choque de aceros (los dos a la vez), cambiar de mano
    keymap.*     el mapa de teclas: cada accion con su tecla y sus modificadores (H J K L, Tab, O, F, Enter, N, X...)
    camview.*    las vistas de la camara que N alterna (cerca, sobre el hombro; media; lejos): distancia, inclinacion y altura, y el encuadre de cada una (donde cae cada altura del cuerpo en la pantalla)
    ancient.*    los asentamientos antiguos: la planta (el palacio con su patio, las casas con sus cuartos, las calles, las puertas), lo que queda de alto de cada muro y los tramos de pie
    targeting.*  el selector de objetivo (enemigos y animales salvajes): el siguiente a la izquierda o la derecha, se pierde a 25 m o tras 6 s sin verlo (cubierto, no), y los clics con arma a distancia (elegir, cambiar, mantener 1 s para soltar)
    stealth.*    la espalda (cono trasero, lo que ve un enemigo segun de donde vienes), cuanto tarda en reconocerte (5, 7 o 3 s, menos de cerca), la cobertura (el obstaculo tapa a quien mira del otro lado), el rehen que tapa el tiro (y cuando se suelta) y los abatidos
    caves.*      las cuevas de cada guarida (de la semilla): la planta (el vestibulo, la Cisterna, el anillo de recamaras, la bajada sin vuelta), el suelo y los pasos que valen, lo que hay adentro, lo que se toma y los prisioneros que se unen o traicionan (docs/PLAN_TACTICO_Y_CUEVAS.md)
    squad.*      la escolta con ordenes, la ronda de los guardias y la alarma de los pobladores
    placement.*  ubicar una obra: la huella girada, si el sitio vale (radio, agua, pendiente, lo que pisa), la rejilla y los muros de dos puntos
    camps.*      campamentos y sus tareas: capacitar, y las de la tribu (reclutas, explorar, cazar, pastorear, guardia) con su riesgo y lo que traen; migrar (levantar y plantar) y los pastos de cada region y estacion
    travel.*     viajes de la tribu fuera de la vista: despachar, mensajeros, sitios conocidos
    storage.*    contenedores: bolsillos, mochila, alforjas, carreta, acopio; peso y estado de las piezas
    loadout.*    amuletos (y tatuajes) con sus efectos
    anim_index.* que clip de animacion corresponde a cada estado (y a caballo, que clip va del torso para arriba segun el arma)
    pose.*       las poses del esqueleto: la de en medio entre dos cuadros, el fundido de dos clips (en el espacio de cada hueso, sin estirarlos), cuanto va del fundido y las capas con un peso por hueso (el BlendingJob de ozz-animation: el tajo del jinete sobre sus piernas en la silla)
    ik.*         lo de despues del clip: la IK de dos huesos (la idea del IKTwoBoneJob de ozz-animation; la pierna que lleva el pie a su suelo, con la planta como en el clip) y las cadenas con resorte (los spring bones de WickedEngine: las colas que se mecen con retraso)
    skin.*       la piel en la CPU: cada vertice movido por sus huesos, con el mapa de las posiciones y normales unicas de cada malla (la idea del remapeo de meshoptimizer)
    sweep.*      moverse barriendo y deslizando (la idea del CharacterVirtual de JoltPhysics): un circulo contra circulos, capsulas y cajas en la planta, o contra lo que solo se pregunta punto por punto (las obras de voxeles)
    nav.*        los caminos (las ideas de Recast/Detour): una grilla de 48 x 48 casillas de 1 m con los obstaculos de sweep.h inflados por el radio de quien camina, A* con ocho vecinos y el camino tirado como una cuerda; y esquivarse con velocidades reciprocas (la idea de DetourCrowd)
    recinto.*    el piso oscuro de adentro de las yurtas y la tienda (los recintos con abertura y su radio de adentro): el circulo recortado por los triangulos del suelo como se dibuja, para que siga cualquier pendiente (src/world/props.c lo guarda y lo dibuja)
    particles.*  las particulas por datos (la idea de Effekseer): lee los efectos de assets/efectos.tsv, los dispara en un cono y los mueve (gravedad, freno del aire hacia el viento, el vaiven de las hojas, el suelo que las para o donde se pegan), en un arreglo fijo
    save_format.* partida por bloques con esquema: escribir, leer y convertir campo por campo
  world/    Mundo (raylib)
    terrain.*    chunks con streaming, altura consultable
    voxstruct.*  estructuras de voxeles: los sitios del mundo, los edificios del kit (la muralla, las ruinas y las obras de la tribu sin modelo tambien) y la roca de la boca de las cuevas (con su arco y su tunel); de cerca, refinados; de lejos, simples
    voxcave.*    lo de adentro de las cuevas, de voxeles (estalactitas, estalagmitas, rocas y lo que agreguen las tareas de docs/PLAN_CUEVAS_GRANDES.md): se arma al cargar la cueva y se libera al salir
    vegetation.* el pasto, la stipa, las flores, los helechos, los juncos y las hierbas aromaticas alrededor del jugador (una ventana de celdas que sigue al jugador; triangulos de color con rlgl), y las matas sueltas del inventario (la hierba alta, las hierbas curativas, el arbusto) con las mismas hojas
    trees.*      los arboles del mundo con sus .vox del inventario (el pino, el sauce y el arce): tres detalles segun la distancia (vox_downsample), sus estaciones (pelados, de otoño, nevados), solo los que caen delante de la camara
    camp.*       campamento, props
    gallery.*    galeria del inventario (--galeria)
    sky.*        cielo, tinte de noche, estrellas y brillo de los fuegos
    weather.*    lluvia, nieve, ventisca, relampagos y bruma
    body_draw.*  dibuja el cuerpo articulado con su armadura (body_set_tint: teñido con la luz del lugar, en una cueva)
    props.*      objetos sueltos en el mundo (modelo, el kit para las obras de la tribu, o marcador; props_set_tint: la luz del lugar), y lo animado con su piel: la de quien esta lejos, guardada en su propia copia y rehecha cada 2 o 4 cuadros (props_frame)
    perf.*       lo que tarda cada parte del cuadro en la CPU: el panel de Ctrl+D y --perf
    fastnoise.*  el ruido de lo que se ve, con FastNoise Lite (third_party/fastnoise): manchas de OpenSimplex2 con el dominio torcido, para las manchas grandes del suelo, los frentes de nubes y la roca, el musgo y los charcos de las cuevas. No es el de las reglas (sim/noise.*): no promete el mismo numero en todas las plataformas
  game/     Jugador e input
    player.*
    actions_game.*  menu de acciones, atajos, obras en curso
    camp_game.*     el guardian (Enter): obras, escolta, pobladores y sus tareas, capacitar, migrar (levantar, la columna, plantar) y disolver
    place_game.*    la vista aerea para ubicar una obra: la huella verde o roja, girar, rejilla, muros de dos puntos
    city_game.*     las ciudades en el juego: la economia de cada dia, el tributo, las bajas de su guardia, su informe y el dibujo (los edificios del kit: palacio, talleres, casas, graneros, templo y carretas; campos segun la estacion, corrales, labradores y guardias); y el asedio (la guerra, la muralla que corta el paso, las puertas que arden, las escalas, la guarnicion que sale, el cerco, la rendicion y la ciudad tomada) y las expediciones de castigo
    forge_game.*    la forja en el juego: las vetas que se ven, se marcan al pasar y se pican (F), la estacion a mano (forja movil, hornos, taller) y la tirada del temple
    trade_game.*    comerciar (F en tribus, aldeas, capitales, caravasares y caravanas; con el tesoro y los precios de cada ciudad, y el tributo al kanato), las caravanas con su escolta, asaltarlas, saquear campamentos rivales y los campos de las ciudades
    hazards_game.*  peligros en el juego: calor corporal, hielo, socavones, escolta, rescates
    combat_game.*   combate (a pie y montado), enemigos (y el ejercito de los reinos: la formacion cerrada, el pavés que para flechas, el carro de guerra que hace pasadas y arrolla), botin, vendajes, salud de la tribu y del jugador
    fauna_game.*    fauna en el mundo: aparicion por bioma (y las fieras de las guaridas de animales y abandonadas), ataques, K (comer, despiezar, ordeñar)
    nav_game.*      los caminos en el juego (src/sim/nav.c): la tropa, la escolta y los enemigos rodean troncos, rocas, decorado, yurtas y lo puesto (la recta, si esta libre; si no, la grilla, a lo sumo 3 por cuadro) y se esquivan entre ellos y con el jugador
    fx_game.*       las particulas en el juego: la sangre al herir, las chispas al parar un golpe, el polvo de los pasos y los cascos, las chispas del yunque y las esquirlas de la veta (en el golpe del martillo) y las hojas de los arces de otoño (src/sim/particles.c), dibujadas juntas como carteles que miran a la camara (un disco suave, de 2,5 px o mas; las de estela, estiradas a lo largo de su velocidad)
    world_game.*    los pueblos, las tribus, las estructuras y las guaridas del mundo al verlos (al mapa); la boca de cada cueva desde afuera (la roca de voxstruct, el tunel oscuro y lo de cada tipo delante: escaleras, salientes, estacada, estandartes, la fachada de las abandonadas), sus antorchas de noche, y la camara y quien camina, que no se meten en la roca
    cave_game.*     adentro de una cueva: explorar desde la boca (F) y salir por ella, moverse por cave_floor (y el decorado), la camara bajo la boveda, F (tomar, encender, mirar, liberar), el dialogo con un prisionero, los guardias de las habitadas y el plano
    cave_scene.*    la escena de una cueva, que se carga al explorar y se libera al salir: las mallas de la roca (el vestibulo, las salas y los pasillos, en trozos), el decorado, la luz por vertice (solo en lo que esta cerca, con las llamas que lo alcanzan) y la boca vista desde adentro
    cave_props.*    como se ve cada objeto de la cueva (estalactitas y estalagmitas de voxeles, cofres, celdas, pinturas, antorchas...), con la luz de la escena
    leyendas_game.* los guerreros legendarios en el juego: su fuego, el hostil y el neutral que entran al combate cerca de su punto, el amigo que espera (Enter: se suma), el vencido al que F le ofrece sumarse (o prefiere morir), y lo hecho con cada uno (GameActions.leyendas)
    disasters_game.* fuego, rayos, lluvia torrencial, fogatas apagadas por la lluvia
    save_game.*     partidas guardadas: tres huecos con minifoto y fecha, por bloques (docs/PARTIDAS.md)
    save_schema.inc esquema de lo que se guarda (generado por tools/save/esquema.py)
    save_v1.inc     esquema congelado de las partidas planas (hasta la v0.4.3)
    save_check.c    resumen del estado y partidas de referencia (--probar-partidas)
    title_menu.*    menu de entrada y de pausa, huecos, instructivo (arte en assets/ui/)
    inventory_game.* inventario (I) y equipo (P): contenedores a mano, armadura, amuletos, reparar, bolsas de botin
  ui/       Interfaz (raylib)
    theme.*      tema de orfebreria: paneles, barras, texto
    minimap.*    minimapa circular tipo brujula
  entities/ Andamiaje sin conectar (v0.10.8): personajes 3D con piezas de armadura en los huesos (ver abajo)
  main.c    Bucle principal, render low-res, HUD
tests/      Tests del nucleo (arnes propio, sin dependencias)
third_party/ El codigo de otros, tal cual y con su licencia (docs/FUENTES_ASSETS.md): fastnoise/ (FastNoise Lite 1.1.1, MIT)
assets/     Assets de runtime: inventario.tsv, animaciones.tsv, models/<categoria>/<sub>/<nombre>.glb, textures/
tools/      Herramientas de produccion (programas Kiln, validadores, text-to-cad; modelos/: la tuberia de TRELLIS.2 y RigNet al juego; assets/nodos.py: las texturas del suelo desde sus grafos de nodos; ci/guardas.py: las guardas del CI)
.githooks/  El pre-push del Codespace: nada a main ni a claude/*, y las guardas a la vista
.claude/skills/cad/  Skill CAD de text-to-cad (MIT, earthtojake/text-to-cad)
docs/       Diseño, roadmap, arquitectura
```

## Render
- Todo el mundo y el HUD se dibujan en un `RenderTexture` de **640×360** con filtro *point*, y se escala a la ventana conservando la proporción.
- Iluminación **horneada** en los colores de vértice del terreno (ambiente + difusa del sol): sin shaders de luz, costo cero en GPU.
- **Un solo shader propio, el del agua** (`src/world/terrain.c`, [AGUA.md](AGUA.md) fase 4): GLSL 330 en la PC y GLSL ES 100 en Android, del mismo código; lo demás usa el de raylib. Si no compila, el agua se dibuja como antes. El CI compila también la variante OpenGL ES 2.0 y la dibuja con Mesa.
- **Las cuevas** (`src/game/cave_game.c`) son un espacio aparte, en sus coordenadas: la roca se arma con triángulos de
  `rlgl` (las salas con bóveda, los pasillos por tramos de 1,3 m) y la luz se calcula en la CPU en cada vértice (las
  antorchas y la fogata, la boca de día, la antorcha del jugador y un poco alrededor de él), sin shaders. Los modelos y el
  cuerpo articulado se tiñen con la luz del lugar (`props_set_tint`, `body_set_tint`). Sin descarte de caras (se ven
  desde adentro): se vacía el lote de raylib antes de cambiarlo.
- Objetivo de rendimiento: 60 fps en Android de gama baja. Referencia actual: 60 fps con render **por software** (Mesa llvmpipe) en CI.

## Mundo
- Chunks de 48 m con 24×24 celdas (2 m por celda, facetado low-poly); se mantienen 5×5 chunks cargados alrededor del jugador.
- `terrain_height(x, z)` es una función pura: física, IA y colocación de props la consultan sin tocar mallas.
- El terreno se aplana alrededor del campamento inicial.

## Plataformas
- **Windows / Linux:** CMake descarga raylib 5.5 (FetchContent) y lo enlaza estáticamente.
- **Android:** mismo código; con la toolchain del NDK el juego se compila como `libestepa.so` (raylib en modo Android, OpenGL ES 2) y `tools/android/build_apk.sh` lo empaqueta con `aapt2`, `zipalign` y `apksigner`, sin Gradle. Los assets van dentro del APK.
- `src/platform.*` concentra las diferencias: rutas de assets y detección de teclado físico (`AConfiguration_getKeyboard`). El port se juega con teclado; sin teclado, el juego se pausa con un aviso.

## Andamiajes sin conectar: `src/entities/`
- **Qué es:** la base de un sistema de personajes 3D (v0.10.8, del Codespace): un modelo con esqueleto, piezas de armadura colgadas de sus huesos (`equipment.*`) y texturas por material (fieltro, cuero, bronce, hierro, acero, oro). Compila, pero **nada del juego lo llama**.
- **Lo que dibuja hoy a las personas:** `src/world/body_draw.c` (el cuerpo por zonas de `src/sim/body.*`) y, cuando hay un modelo, `src/world/props.c`, que carga cada GLB y sus clips por el id del inventario. Esos dos siguen siendo el camino.
- **Antes de conectarlo o de crecerlo** (el VAT de Copilot, por ejemplo, que quedó en la rama de archivo `cline/rescate-codespace`), un plan aprobado por el usuario que diga:
  - cómo se suma a `props.c` y a `body_draw.c`, en vez de reemplazarlos;
  - de dónde salen los cuerpos riggeados y las piezas (`tools/modelos`, con sus ids del inventario; nada de archivos vacíos);
  - y cómo se prueba.

## Testing
- `ctest` corre `sim_tests`: unas 130 pruebas y más de 150 000 comprobaciones (cada versión las dice en su PR).
- **Las guardas** (`tools/ci/guardas.py`, en el CI de cada PR y en el pre-push del Codespace): pruebas que no se borran ni se recortan, enums que crecen al final, un tipo en un solo header, nada vacío ni suelto, versiones con sus novedades (ver [GUIA_IA.md](GUIA_IA.md), sección 6).
- CI compila el juego, corre los tests, las partidas de referencia y genera una captura del render bajo Xvfb como artefacto.
