# Plan: las cuevas grandes (v0.14)

Pedido del usuario (4 de noviembre de 2026), con once imágenes de referencia:

> «Es necesario incrementar las dimensiones de las recámaras y la cisterna magna, y que el techo de ellas sea más alto
> (al menos 3 veces la altura de una persona). Los pasillos también requieren mejoras: incrementa su longitud, haz que
> tengan trayecto tortuoso. Los objetos en las cuevas como estalactitas, columnas, cofres, rocas, fuentes, y otros
> elementos geológicos deberán ser renderizados con voxels. Los demás elementos deben ser refinados según las imágenes
> de referencia que se adjuntan aquí. Para agilizar el gameplay y prevenir que se sature el motor de gráficos, los
> interiores de las cavernas cargan por separado una vez que el jugador se aproxima a la entrada y acciona "explorar",
> esto permite que el mundo exterior y la geometría de los túneles y recámaras de la cueva no interfieran entre sí.»

El reparto: **Claude Code puso la base (v0.14.0)**. Sobre ella, **Copilot hace las tareas de abajo en el Codespace**,
una por rama y por PR, en orden. Claude verifica cada PR, lo fusiona y publica una versión en cada hito.

---

## 1. La base (v0.14.0, hecha)

### La planta (`src/sim/caves.c`, C puro, con sus pruebas)

- **Las salas:**
  - las recámaras tienen de 6,5 a 9,5 m de radio y la Cisterna Magna, de 13 a 17 (antes, 3,5 a 5,5 y 7 a 9);
  - la pared es recta hasta 6 m (la Cisterna, 12) y después viene la bóveda hasta 9 m (18);
  - sobre todo el suelo de cada sala, el techo está a más de tres personas (`CAVE_PERSON_HEIGHT`, 1,8 m). La prueba lo
    mide punto por punto.
- **Los pasillos:**
  - miden 10 m o más (los de la boca, hasta unos 70 m) y dan hasta tres vueltas;
  - el eje tiene 24 tramos (`CaveCorridor.px` y `pz`) y no pisa salas ajenas ni otros pasillos;
  - la bajada sigue recta y es la más empinada.
- **El suelo** de cada sala sigue a su pared despareja. La pared, el perfil de la bóveda, la roca sobre cada punto y el
  lugar de cada objeto salen de la planta: `cave_wall_radius`, `cave_room_profile`, `cave_rock_above`,
  `cave_object_at` y `cave_door_at`. Lo que se dibuja y lo que se choca salen de lo mismo.
- **El decorado** (`cave_decor`, `CaveDecor`) es la roca misma: no se toma ni se guarda, y sale de la cueva cada vez
  que se carga.
  - Por ahora son rocas (`CDEC_ROCK`).
  - Lo que tapa el paso va solo junto a la pared: del centro de cada sala se llega a todas sus puertas, y la prueba lo
    comprueba.
- **Las partidas viejas siguen valiendo.** La planta nueva usa los mismos números al azar, en el mismo orden, que la de
  la v0.13, y las vueltas salen de otro hilo de azar. Así cada objeto sigue siendo el mismo (lo tomado se guarda por
  su número, en `GameActions.cave_done`). La prueba compara la «huella» de los objetos con la de la v0.13.

### Explorar y la carga aparte (`src/game/`)

- **Junto a la boca** (en el umbral o en el túnel oscuro) aparece «F: explorar la cueva». Al pulsar F:
  - se juega la escena de la entrada, de cualquier tipo de cueva y a cualquier hora (`src/sim/cave_cine.h/.c`): el
    jugador se para delante de la boca, desenfunda la espada con la derecha, enciende la antorcha con la izquierda y se
    acerca con cautela hasta el umbral, con la camara de costado y algo inclinada hacia la entrada. Desde la v0.26.0 la
    camara mira mas adelante cuanto mas le falta al jugador para el umbral (`CAVE_CINE_CAM_TOWARD`) y queda un poco mas
    lejos (`CAVE_CINE_CAM_SIDE`, 6,2 m): la boca entra entera en el cuadro, con el jugador;
  - el cuadro se funde a negro (el negro tapa el cambio) y se arma la escena (`cave_scene.c`) y se entra; adentro, el
    negro se abre en un fade-in corto. Mientras dura la escena el mundo y el HUD esperan, sin entrada del jugador, salvo
    para saltarla (v0.26.0): Esc, Enter, F o un clic (en tactil, tocar la pantalla) la llevan al fundido a negro
    (`cave_cine_skip`). El aviso va abajo a la derecha: «Esc, Enter o F: saltar» o «Toca la pantalla para saltar».
- **Al salir** caminando por la boca, la escena se libera. Ya no se entra caminando. Los guardias en pie, la montura y
  un animal que tiene agarrado al jugador siguen cerrando el paso.
- **Mientras se está adentro, el mundo de afuera no se dibuja.** La cueva es otro espacio: sus túneles y salas no se
  cruzan con el terreno.
- **La escena:**
  - las mallas de la roca: el vestíbulo, cada sala y cada pasillo por su eje, en trozos;
  - el decorado y los modelos de voxeles.
- **La luz sigue siendo por vértice**, pero solo se calcula en los trozos a menos de 48 m del ojo (`CS_VIEW`) y con
  las llamas que los alcanzan. Nada se arma por cuadro.
- **En la consola**, cada carga anota sus trozos, sus triángulos, los modelos de voxeles y los milisegundos (la línea
  `CUEVA`).

### Los voxeles de adentro (`src/world/voxcave.c`)

- **Ya están** las estalactitas, las estalagmitas y las rocas (`VC_STALACTITE`, `VC_STALAGMITE`, `VC_ROCK`), y desde la
  sección 1b los racimos, la columna natural, el derrumbe, las cajas, los sacos y la estela, con la roca de la cueva
  (`vc_set_rock`) y la calcita clara.
- **Cada modelo** se arma al cargar la cueva (`vc_preload`, desde `cp_preload` o `cs_load`) y se libera al salir
  (`vc_unload`).
- **La receta** de cada uno está en `build_kind`: es la plantilla para las tareas.

### Quién es quién

| Archivo | Qué es | Quién lo toca |
|---|---|---|
| `src/sim/caves.c` y `.h` | La planta, el decorado y sus reglas (C puro). | Las tareas que agregan decorado. Siempre con su prueba en `tests/test_main.c`. |
| `src/world/voxcave.c` y `.h` | Los modelos de voxeles de adentro. | Casi todas las tareas. |
| `src/game/cave_props.c` | Cómo se ve cada objeto (cofres, celdas, pinturas, antorchas...). | Las tareas de los objetos. |
| `src/game/cave_scene.c` | La roca (salas y pasillos), la luz, el decorado y la boca vista desde adentro. | Las tareas de los túneles, del lago y de la boca. |
| `src/game/cave_game.c` | Lo que se juega: entrar, moverse, F, los prisioneros, la cámara, el plano. | Ninguna tarea, salvo para agregar su lugar de prueba a `DECOR_SPOTS` (en `cv_test_enter`). Lo demás lo toca Claude. |

### Cómo mirar

Desde `build/`, con `xvfb-run -a ./estepa --screenshot x.png --frames 40` y esto:

| Lo que se quiere ver | Opciones |
|---|---|
| Una sala, con la antorcha | `--cueva forajidos:0 --antorcha` (la Cisterna; `:1`, `:2`..., las recámaras) |
| Un pasillo con sus vueltas | `--cueva tribu:pasillo3 --antorcha` |
| Ante un objeto | `--cueva imperio:columna --antorcha` (también `cofre`, `celda`, `pintura`, `fogata`, `antorcha`, `veta`, `huesos`, `estalactita`, `estalagmita`...) |
| Ante algo del decorado | `--cueva forajidos:roca --antorcha` (los lugares, en la sección 1b; cada tarea que agrega un decorado suma su nombre a `DECOR_SPOTS`) |
| Desde más lejos y arriba | `--dron 7 --camara 0.15` |
| Explorar desde la boca | `--ir boca-abandonada --explorar`: la escena de la entrada a los 8 cuadros y adentro al fundirse a negro (unos 490 cuadros) |

El presupuesto se lee en la consola, en la línea `CUEVA`.

### Los presupuestos (los mide Claude al verificar)

- **La roca de una cueva:** hasta 20 000 triángulos (la base usa unos 12 600).
- **Un modelo de voxeles:** hasta 1 500 triángulos, sin refinar.
- **Todos los modelos armados en una cueva:** hasta 40 000 triángulos.
- **La carga:** hasta 150 ms en la PC (la base tarda de 2 a 3).
- **Nada se arma, se carga ni se reserva por cuadro:**
  - los modelos y las texturas, en `cp_preload` o `cs_load`;
  - lo que se libera, en `cs_unload`.

---

## 1b. El plan de cada tipo (v0.14.3, hecho)

Pedido del usuario (15 de noviembre de 2026):

> «Utiliza las capacidades de WorldClaw y Perchance para renderizar y diseñar los espacios interiores de las cavernas;
> con sus particularidades individuales según el tipo de caverna a dibujar.»

Antes, los cinco tipos se veían casi iguales: la roca dependía solo de la región, el suelo solo de si estaba habitada,
y el decorado eran rocas. Ahora cada tipo tiene su forma, su superficie, su luz y su decorado, armados con el orden de
WorldClaw (como en el mundo, skill `mundo`):

1. **El plan:** qué es cada tipo, su paleta (la de las referencias de la sección 2), su luz y qué lleva cada sala. Está
   escrito como datos: `PLAN_*` en `src/sim/caves.c` (el decorado) y `KIND_LOOK` en `src/game/cave_look.c` (la
   superficie, la luz y la bruma).
2. **La forma** (lo que en el mundo es el relieve): la pared de cada tipo (`cave_wall_radius`) y, en las labradas, un
   polígono de lados rectos (`cave_room_sides`: la Cisterna de 12, las recámaras de 8, el vestíbulo de 6) con su
   cornisa y su cúpula (`cave_room_profile`). Al dibujarla, la roca natural entra y sale también a lo alto (`jag`).
3. **La dispersión por región:** las regiones son las salas. La Cisterna lleva lo que define el tipo; las recámaras, lo
   demás (`cave_decor`, con las reglas de siempre: en el suelo de su sala, lejos de puertas y objetos, y lo que tapa,
   junto a la pared).
4. **Los objetos de cada región:** lo que se ordena va antes que lo que se esparce: en ronda (los braseros), alrededor
   del fuego (jergones y alfombras, del lado de adentro si el fuego está junto a la pared), al fondo frente a la bajada
   (las estelas), en las esquinas (las pilastras) y de costado a la pared (cajas, sacos y jergones).
5. **La revisión mirando imágenes:** el antes y el después de cada tipo con las mismas cámaras (las de «Cómo mirar»),
   y cada pieza de cerca; lo que se veía mal se corrigió y se volvió a mirar (las grietas de la caliza parecían
   baldosas, el haz de luz era un bloque blanco, las pilastras eran cajas lisas, cuatro modelos pasaban de 1 500
   triángulos).

| Tipo | La forma | La superficie | La luz | La Cisterna | Las recámaras |
|---|---|---|---|---|---|
| **De fieras** | Karst: lóbulos grandes y entrantes chicos | Caliza gris azulada con capas y coladas; grava mojada | Fría y azul; los hongos brillan | El lago, columnas naturales, racimos, huesos | Racimos, estalagmitas, pozas, hongos, huesos |
| **Abandonada** | Natural, con lo que se cayó | Roca con grietas y musgo; losas rotas, con musgo en las juntas y grava donde faltan; niebla verde | La del agujero de la bóveda (de día, el sol) | El agujero con el derrumbe debajo, escombro | Escombro, cajas rotas, vasijas, musgo |
| **Forajidos** | Picada a medias | Roca con golpes de pico y hollín arriba; tierra con paja | Cálida, de antorchas y fuego | Jergones alrededor del fuego, una piel, cajas y sacos | Cajas, sacos, algún jergón y escombro |
| **Tribu** | Gastada: redonda y lisa | Roca ocre lisa; tierra roja | Cálida, del hogar y las lámparas | Alfombras de fieltro alrededor del hogar, lámparas en ronda, el bastidor con pieles, vasijas | Alfombras, jergones de fieltro, lámparas, vasijas |
| **Imperio** | Labrada: polígonos, cornisa y cúpula | Sillares, cúpula de ladrillo, losas labradas en hiladas; los túneles con bóveda de cañón | Neutra, de braseros y lámparas colgadas | Seis braseros en ronda, las estelas al fondo, pilastras, tinajas | Dos braseros, cajas, sacos y tinajas en fila, pilastras |

Los objetos (los que se guardan por su número) no cambian; cambia cómo se ven según el tipo (`src/game/cave_props.c`):

- **las columnas:** de sillares con basa y capitel en el imperio, rotas y con un tambor caído en las abandonadas, un poste
  pintado en la tribu y un puntal de madera en los forajidos;
- **las pinturas:** manos en negativo y cazadores con ciervos en la tribu (desvaídas en las abandonadas), rayas de
  conteo y un monigote al carbón en los forajidos, y una tabla con renglones de caracteres en el imperio;
- **en el imperio**, las «estalactitas» son lámparas de bronce colgadas (alumbran) y las «estalagmitas», pedestales;
- **los charcos:** agua en las naturales, una mancha mojada en las habitadas.

Las texturas se pintan por código al cargar la cueva (`cl_load`, 128 × 128, en grises que tiñe el color de cada vértice;
se repiten sin costura) y se liberan al salir. La roca va en tres mallas por sala y por trozo de pasillo (pared, bóveda y
suelo), cada una con su textura; la luz sigue por vértice, con la luz de fondo y la bruma de cada tipo, y el fondo de la
pantalla es la bruma.

**Los lugares para mirar el decorado** (`DECOR_SPOTS`): `roca`, `racimo`, `estalagmitas`, `columna_natural` (o `pilar`),
`poza` (o `lago`), `osamenta`, `musgo`, `derrumbe` (o `escombro`), `claraboya`, `cajas`, `sacos`, `jergon`, `alfombra`,
`bastidor`, `lampara`, `vasijas`, `brasero`, `estela`, `pilastra`, `columna_rota`, `marco`, `antorcha_pared`, `tapiz` y
`poste`. Por ejemplo, `--cueva abandonada:claraboya --antorcha`.

**Lo que se midió** (la línea `CUEVA`, que ahora dice también el modelo mayor), en las cinco cuevas de la semilla 1206:
la roca, de 10 500 a 17 900 triángulos (el peor caso de las tres semillas de las pruebas, unos 18 600); el modelo mayor,
1 352; todos los modelos, hasta 22 400; la carga, de 7 a 19 ms. Con OpenGL ES 2 se ve igual.

### El paso 0 (Perchance): las referencias de cada tipo

Perchance no tiene una API, y su generador pide comprobar en el navegador que no es un robot: las imágenes las genera
el usuario en https://perchance.org/ai-text-to-image-generator y las adjunta en la conversación (no se suben al repo,
como las once de la sección 2). Con ellas se compara cada tipo y se ajustan `KIND_LOOK` y los `PLAN_*`. Los prompts (en
inglés, que es como mejor responde), con un estilo de ilustración y, si el generador lo deja, esto en lo que no se quiere:
`people, characters, text, watermark, photorealistic, modern objects, blurry`.

- **De fieras:** `Interior of a natural limestone karst cave used as a wild beast den, wide cavern hall with a still dark
  underground lake, clusters of pale stalactites hanging from a low irregular vault, stalagmite clusters and a natural
  column where a stalactite meets a stalagmite, scattered animal bones and a skull near a nest of twigs, faint cyan
  glowing fungi on the wet floor, cold blue grey palette (#1C232C #354352 #476E8E #85939B), the glow of a single torch,
  blue haze, eye level view, wide angle, low poly game concept art, matte colors`
- **Abandonada:** `Interior of an abandoned cave with traces of an ancient vanished civilization, a beam of daylight
  falling through a collapsed hole in the rock vault onto a heap of fallen dressed stone blocks, green moss on the lower
  walls and on the floor, a broken stone column stump and a fallen column drum, broken crates and cracked clay pots,
  cobwebs, greenish mist, palette #122B2E #2A5453 #4B8D89 with dusty sunlight, eye level view, low poly game concept
  art, matte colors`
- **Forajidos:** `Interior of a rough bandit hideout inside a cave, rock walls roughly hewn with pick marks and blackened
  by torch soot near the ceiling, a campfire in the middle of the hall with straw bedrolls and grey wool blankets
  around it, stacked wooden crates, a barrel and grain sacks along the walls, wooden support posts, wall torches,
  charcoal tally marks and a crude stick figure drawn on the wall, packed earth floor with straw, warm brown and orange
  palette (#614B39 #8E7257 #A68B6F #D34607), eye level view, low poly game concept art, matte colors`
- **Tribu:** `Interior of a cave home of a nomadic steppe tribe, smooth ochre rock walls with red Levantine style hunting
  paintings of archers and running deer and negative hand stencils, a stone ringed hearth in the center with colorful
  felt rugs (red, blue and ochre with diamond motifs) around it, felt bedding along the walls, a wooden rack with drying
  hides, small clay oil lamps on stones, clay pots with painted bands, a carved wooden post with painted rings, warm
  palette (#CB9770 #B4896D #A56749 #754D3B #D38732), eye level view, low poly game concept art, matte colors`
- **Imperio:** `Interior of an ancient imperial storehouse carved into the rock, octagonal hall with walls of large ashlar
  stone blocks, a brick dome rising above a carved cornice, pilasters in the corners, stone columns with bases and
  capitals, flagstone floor, six bronze tripod braziers burning in a ring, a tall inscribed stone stele on a stone
  turtle at the back, rows of tall storage jars, wooden crates and grain sacks, a barrel vaulted brick tunnel leading
  away, hanging bronze lamps on chains, palette (#2D2828 #473C38 #5C5656 #5E584F #9C8873) with warm firelight, eye
  level view, low poly game concept art, matte colors`

### Lo que se tomó de las referencias de Perchance

El usuario generó cuatro imágenes por tipo con esos prompts y las dejó en su Drive (la carpeta «CAVE REFERENCE IMAGES
PERCHANCE»; no se suben al repo). Se pusieron junto a capturas de las mismas salas, se cambió lo que no se parecía y se
volvió a mirar:

- **En todas:**
  - la roca en facetas, como el low poly de las referencias: cada triángulo con su tono (`ClLook.facet`);
  - las piezas del decorado con sombra por cara (`cs_solid`, `cs_box` y `cs_ellipsoid`, en
    `src/game/cave_scene.c`), en vez de un solo color;
  - la paleta y la bruma de cada tipo, tomadas de las imágenes;
  - en las cuevas frías, las llamas más blancas (`ClLook.warm`), para que la roca siga de su color.
- **De fieras:** roca azul verdosa, el lago oscuro con el reflejo de la luz que baja, rayos fríos con enredaderas en el
  borde del agujero, racimos largos y la calcita azulada (`vc_set_growth`).
- **Abandonada:** el agujero con musgo y enredaderas, rayos verdes de bordes suaves, columnas talladas en pie o rotas
  (`CDEC_RUIN_COLUMN`, de tambores con la textura de la pared, musgo encima y un tambor caído) y musgo sobre los bloques
  caídos y los cantos.
- **Forajidos:**
  - paredes de piedras grandes (la textura `TX_STONEWALL`);
  - marcos de madera contra la roca (`CDEC_TIMBER`);
  - antorchas de pared que alumbran (`CDEC_WALL_TORCH`, con las llamas de los fogones: `hearth_add_flame`);
  - jergones claros y mullidos sobre un bastidor bajo;
  - palotes y monigotes al carbón, más grandes y doblados con la pared.
- **Tribu:**
  - más luz y una bruma dorada;
  - el friso grande de ciervos y cazadores con manos rojas, doblado con la pared y sin pasar por la boca de un pasillo;
  - el fogón con su anillo alto de piedras;
  - tapices de fieltro con guarda y rombos (`CDEC_TAPESTRY`);
  - postes pintados de suelo a bóveda (`CDEC_POST`).
- **Imperio:**
  - piedra gris fría en vez de parda;
  - los braseros alumbran cerca;
  - las columnas, sueltas y adosadas, de sillares con su textura;
  - el óculo con su anillo de piedra y la luz del día.

### Los detalles de adentro (6 de diciembre de 2026)

Pedido del usuario: «afinar detalles estéticos del interior de las cuevas». Se sacaron capturas nuevas de cada tipo
(las de «Cómo mirar» y de cerca, con `--dron 3` a `--dron 6`), se cambió lo que desentonaba y se volvió a mirar con
las mismas cámaras:

- **Los suelos** (`KIND_LOOK` y las texturas de `src/game/cave_look.c`). La tribu y las abandonadas llevaban las mismas
  losas poligonales con la junta negra que el imperio, y el suelo de una cueva natural parecía una plaza pavimentada:
  - **la tribu**, la tierra roja apisonada del plan (`TX_RED_EARTH`, que estaba sin usar), más roja que la pared;
  - **las abandonadas**, losas rotas (`TX_FLAGS`): una de cada tres, partida por una grieta que serpentea; una de cada
    cinco ya no está, y queda la grava con musgo de abajo; el musgo, en las juntas y a su orilla;
  - **el imperio**, losas labradas de 1 × 0,5 m en hiladas trabadas (`TX_PAVERS`), como los sillares de sus muros, con
    la junta fina y clara, el canto gastado y alguna esquina saltada.
- **Los jergones de los forajidos** (`CDEC_BEDROLL`): eran de lona casi blanca y abultados, y con la luz del fuego se
  veían como panes amarillos. Ahora, un colchón chato de arpillera con paja y una manta de lana gris que lo tapa casi
  entero, como en las referencias («straw bedrolls and grey wool blankets»).
- **El fogón de la tribu** (`COBJ_FIRE`): las catorce cajas claras y pegadas se veían como un aro liso. Ahora son doce
  piedras sueltas, cada una de su tamaño y su tono, grises pardas y una de cada tres tiznada.
- **El musgo de las rocas y el derrumbe de las abandonadas** (`moss_tops` en `src/world/voxcave.c`): tapaba casi toda
  la cara de arriba, y parecían matas verdes. Ahora va en manchas, en un tercio de ella, y más oscuro.
- **Los huesos** (C7): los del objeto (`COBJ_BONES`) y la osamenta de la guarida (`CDEC_BONES`) eran palitos y esferas
  y, de lejos, un monigote. Ahora, con `cs_skull`, `cs_long_bone` y `cs_ribcage` (`src/game/cave_scene.c`):
  - el cráneo, con la bóveda, la cara, las dos cuencas oscuras y la mandíbula;
  - los huesos largos, con sus dos cabezas;
  - un costillar;
  - en las de fieras, esparcidos; en las demás, una pila cruzada con dos cráneos encima.

---

## 1c. El caminante al azar: pasillos más hondos, altos y enrevesados (mejora)

Pedido del usuario (27 de diciembre de 2026): cavar los túneles con un caminante al azar (random walkers o «drunkard's
walk», túneles garantizados) que avanza por la roca y al que el destino llama, y unirlo al estilo de las cuevas para
que sean más hondas, más altas y más enrevesadas.

- **El caminante** (`build_walker`, en `src/sim/caves.c`): el de cada pasillo (salvo la bajada) sale en línea recta
  del borde de su sala (3,8 m, `WALK_DIRECT`), avanza a pasos de 0,8 m (`WALK_STEP`), tuerce al azar hasta ±0,95 rad
  (`WALK_TURN`) y el destino lo llama un poco en cada paso (`WALK_PULL`); cerca de la sala de llegada, si hay paso
  recto, entra por él y termina en la línea recta de llegada. Si un paso da contra la roca, prueba otros giros (al
  final, cualquier rumbo). Se intenta 24 veces (`WALK_TRIES`); si ninguna sirve, queda el respaldo de las vueltas de
  senos de la v0.14. El eje se muestrea en los mismos 24 tramos (`CAVE_PATH_PTS`): la salida y la llegada quedan fijas
  en su eje recto (un punto en la mitad de cada tramo, para que `cave_route` entre y salga sin oscilar), y el centro se
  suaviza dos pases (`WALK_SMOOTH`). Así se dibuja, se camina, se le ponen trampas y puertas y se recorre igual que
  antes: el eje no pasa por un codo de más de 0,90 rad (`WALK_MAX_BEND`) ni vuelve sobre sí mismo (dos tramos ya
  separados no se acercan a menos de 2,4 m, `WALK_SELF_MIN`).
- **Los tramos reservados** (`CavePlan`): antes de cavar, se apuntan la salida y la llegada rectas de todos los
  pasillos; el caminante no pisa los de los demás (salvo junto a una sala compartida, como manda `path_clear`), y cada
  tramo muestreado se comprueba cada 12 cm (`WALK_MARGIN` 0,18 m). Así el eje nunca queda más cerca de lo que pide la
  planta y una vuelta no tapa la abertura de otra sala.
- **Lo de siempre, igual:** la planta sigue usando los mismos números al azar (`s`), en el mismo orden, que la v0.13;
  el caminante usa su hilo aparte (`wind`). La huella de los objetos de las partidas viejas (`cave_objects_print`) no
  cambia.
- **Más honda y más alta:** la Cisterna queda de 26 a 36 m bajo la boca (antes, 18 a 26; `CAVE_DEPTH_MIN` y
  `CAVE_DEPTH_SPAN`); las recámaras tienen la bóveda a 12 m (antes, 9), la pared recta a 8 m (antes, 6), el techo de
  los pasillos a 3,8 m (antes, 2,8) y el vestíbulo a 4,4 m (antes, 3,6). La Cisterna sigue al doble de alto.
- **Los pasillos más enrevesados:** en el banco local de 960 cuevas sueltas (8.084 pasillos), todos los pasillos
  no-bajada rodean más de 1,03 veces al camino recto; el 85% más de 1,08 y el 28% más de 1,2; el rodeo medio es 1,17
  y el mayor 2,18 (antes, las vueltas de senos no pasaban de `WIND_MAX` = 12 m de costado). La prueba del juego
  recorre todas las salas de ida y vuelta por los pasillos nuevos (`cave_route`), y pasa igual que con los viejos.
- **La prueba:** `test_cave_walker`, nueva (en cuevas sueltas de los tres tipos de semilla, deterministas, con
  `cave_layout_valid`, la hondura y las alturas medidas, y los giros de los pasillos). Las pruebas de antes no se
  tocaron: `test_caves`, `test_caves_big` y `test_cave_style` siguen pasando con las medidas nuevas y la huella de la
  v0.13.

---

## 2. Las referencias

Las once imágenes del pedido **no están en el repositorio**: el repositorio es público y la mayoría son fotos de
terceros. Para cada tarea hay que **adjuntar en el chat de Copilot la imagen que indica** (el usuario las tiene). De
cada una, qué tomar (no se copia la foto: se toma la forma, la composición y la paleta) y sus colores dominantes:

| # | Qué es | Qué tomar | Paleta | Tarea |
|---|---|---|---|---|
| 1 | Cráneos y huesos sobre una losa, junto a la roca, con luz cálida | Cráneos de a dos o tres; huesos largos cruzados encima de una losa caída; polvo y piedritas alrededor | `#1E1609` `#947350` `#B49065` `#64492E` `#8E6234` `#C9B294` | C7 |
| 2 | Una pila de huesos y tres cráneos en fila sobre un saliente | La pila de huesos largos; los cráneos alineados sobre el saliente de roca; el ocre del hueso sobre la roca gris | `#C6AC8F` `#584B44` `#A48D77` `#8B7766` `#CEA679` | C7 |
| 3 | Una antorcha encendida | La llama en gota, con una lengua que sube; el núcleo casi blanco y el borde rojo anaranjado; la cabeza envuelta, oscura | `#260202` `#5F1005` `#9D2904` `#D34607` `#F7DFBF` `#7A4139` | C8 |
| 4 | Pintura levantina: ciervos y arqueros | Siluetas planas de rojo oscuro sobre ocre; ciervos a la carrera, con astas; arqueros de cuerpo de palito; las grietas de la roca | `#EA9961` `#4E1A0F` `#A4582F` `#C16E3F` `#D38D5B` `#F8BB8D` | C9 |
| 5 | La Cueva de las Manos | Manos en negativo (soplado) rojas, blancas y ocres; guanacos en fila; un zigzag rojo; una espiral | `#CB9770` `#B4896D` `#A56749` `#CFA588` `#754D3B` `#D38732` | C9 |
| 6 | Un calabozo | Cadenas colgadas de argollas; grilletes; cuencos de barro; una bola de hierro; paja en el suelo; muro de piedras irregulares | `#8E7257` `#614B39` `#A68B6F` `#88603C` `#C4AF95` `#C2A076` | C10 |
| 7 | Túnel de bóveda de ladrillo y una puerta de tablas al fondo | La bóveda de medio punto; la puerta de tablas con luz entre ellas; escombros en el suelo | `#110E0F` `#2D2828` `#473C38` `#5C5656` `#DEDDDE` `#837978` | C11, C12 |
| 8 | Un arco de piedra y una escalera que sube, en penumbra | El arco labrado; los escalones de piedra; un banco de piedra; casi todo oscuro y la luz desde arriba | `#070708` `#1F2020` `#2E2E2D` `#5E584F` `#46413B` `#9C8873` | C13 |
| 9 | Túnel de bóveda de sillares, suelo de losas, niebla verdosa | Los sillares de la bóveda; las losas del suelo; la niebla al fondo y la luz lejana | `#061216` `#122B2E` `#17282C` `#2A5453` `#305051` `#4B8D89` | C11 |
| 10 | Una sala con estalactitas y un lago que las refleja | Las estalactitas en racimos y cortinas; el agua quieta que las refleja; la luz fría azulada con un foco cálido | `#090C11` `#1C232C` `#354352` `#314C63` `#476E8E` `#85939B` | C1, C5, C6 |
| 11 | La boca vista desde adentro | La abertura encandilada; los rayos de luz que entran; el suelo de tierra con relieve; lo demás, negro | `#070606` `#2C2521` `#59473C` `#FEF9F3` `#B57E57` `#ECC29B` | C14 |

---

## 3. Las reglas de todas las tareas

Son las de `.github/copilot-instructions.md` (el detalle está en `docs/GUIA_IA.md`). Además, en estas tareas:

1. **Rama y PR:** una tarea por rama, `copilot/cuevas-cN-<nombre>`, desde `main` al día, con un PR por tarea. No se
   tocan `VERSION`, las novedades del `README.md` ni `docs/ROADMAP.md`.
2. **Lo nuevo de la roca es decorado (`CaveDecor`), no un objeto (`CaveObject`).** Los objetos se guardan por su
   número: uno nuevo, o uno que cambia de lugar en la lista, rompe las partidas y la prueba de la huella. Si algo nuevo
   tiene que tomarse, se para y se pregunta.
3. **Las reglas del decorado van en `src/sim/caves.c`** (dónde va, si tapa el paso) **y su prueba, en
   `tests/test_main.c`.** Las pruebas solo crecen. Los tipos (`CaveDecorKind`, `VoxCaveKind`) crecen al final.
4. **Los modelos y las texturas se arman al cargar** (`vc_preload` en `cp_preload` o `cs_load`) y se liberan al salir:
   los modelos, en `cs_unload` (`vc_unload`), y lo demás que arme `cave_props.c`, en `cp_unload`. Nunca en un `draw`.
5. **Se mira antes y después:** con las opciones de «Cómo mirar», el antes y el después lado a lado (`montage`),
   abiertos. En el PR van la captura y la línea `CUEVA` de la consola, antes y después.
6. **Los textos**, si hay, con `T()` o `N_()` y su traducción en `assets/i18n/en.tsv`.
7. **El pedido en el chat:** con el agente `pulir`, «Haz la tarea Cn de `docs/PLAN_CUEVAS_GRANDES.md`», con la
   imagen que indica la tarea adjunta.

---

## 4. Las tareas (en este orden)

Los hitos de versión son tres: v0.14.1 al terminar C4, v0.14.2 al terminar C10 y v0.14.3 al terminar C16.

### C1 — Las estalactitas y las estalagmitas, en racimos (referencia 10)

- **Qué:**
  - dos decorados nuevos en `cave_decor`: `CDEC_STALACTITES` (un racimo colgado de la bóveda, de 3 a 6 por sala, más
    junto a la pared) y `CDEC_STALAGMITES` (un racimo en el suelo, junto a la pared; tapa el paso);
  - sus modelos en `voxcave.c`: cada racimo es un solo modelo, con 3 a 5 conos de largos distintos;
  - las estalactitas sueltas que ya hay, con más variación (cortinas, gotas) y las vetas húmedas.
- **Archivos:** `src/sim/caves.c` y `.h`, `tests/test_main.c` (el racimo del techo no baja de 2,5 m sobre el suelo; el
  del suelo cumple las reglas del decorado que tapa), `src/world/voxcave.c` y `.h`, `src/game/cave_scene.c` (dibujar
  los dos kinds).
- **Se prueba:** `--cueva animal:racimo --antorcha --dron 7 --camara 0.15` (el lugar `racimo`, en `DECOR_SPOTS`) y
  `--cueva tribu:estalagmita --antorcha`.
- **Hecho cuando:** cada sala tiene racimos; desde el centro se llega a todas las puertas (la prueba); cada modelo
  tiene menos de 1 500 triángulos.

### C2 — Las columnas de voxeles

- **Qué:**
  - `COBJ_COLUMN` pasa a voxeles (`VC_COLUMN`), de la mampostería del tipo de cueva: sillares en el imperio, piedra
    apilada en los forajidos y la tribu, y rota y caída en las abandonadas;
  - un decorado `CDEC_COLUMN` para las de fieras y las abandonadas: una columna natural, donde una estalactita se
    juntó con una estalagmita. Va del suelo a la bóveda (`cave_rock_above`) y tapa el paso.
- **Archivos:** `voxcave.c` y `.h`, `cave_props.c` (la columna del objeto; su choque sigue en `cave_game.c` y no se
  toca), `caves.c` y `.h` con su prueba (`CDEC_COLUMN`), `cave_scene.c`.
- **Se prueba:** `--cueva imperio:columna --antorcha --dron 7 --camara 0.15` y `--cueva animal:pilar --antorcha --dron 7`
  (el lugar `pilar`, la columna natural, en `DECOR_SPOTS`).
- **Hecho cuando:** la columna llega justo a la bóveda, sin pasarla ni quedar corta.

### C3 — Los cofres de voxeles

- **Qué:** `COBJ_CHEST` pasa a voxeles, con dos modelos (`VC_CHEST` cerrado y `VC_CHEST_OPEN` abierto y vacío, para
  cuando ya se tomó), de madera con flejes y cerradura de hierro:
  - los del imperio, con esquinas de bronce;
  - los de la tribu, más bajos, de cuero sobre madera.
- **Archivos:** `voxcave.c` y `.h`, `cave_props.c`.
- **Se prueba:** `--cueva forajidos:cofre --antorcha`, y lo mismo con `--cueva-f` (abierto).
- **Hecho cuando:** se ve cerrado y, después de F, abierto; el choque (`object_blocks`) sigue igual.

### C4 — Las rocas: variantes y escombro

- **Qué:**
  - más variantes de `VC_ROCK`: canto rodado, bloque caído anguloso y laja;
  - un decorado `CDEC_RUBBLE`: un montón de piedras chicas que no tapa el paso, en todas las cuevas y más en las
    abandonadas (el techo se viene abajo).
- **Archivos:** `voxcave.c` y `.h`, `caves.c` y `.h` con su prueba, `cave_scene.c`.
- **Se prueba:** `--cueva abandonada:escombro --antorcha --dron 7 --camara 0.15` (el lugar `escombro`, en `DECOR_SPOTS`) y
  `--cueva forajidos:roca --antorcha`.
- **Hecho cuando:** las salas se ven pedregosas sin tapar las puertas. **Hito: v0.14.1** (lo publica Claude).

### C5 — Las fuentes (referencia 10)

- **Qué:** un decorado `CDEC_SPRING`, en algunas cuevas: una pila de roca junto a la pared, con un hilo de agua que
  cae de una grieta, y el agua de la pila animada (un plano con ondas en `cave_scene.c`, sin shader nuevo). No tapa el
  paso, salvo la pila misma.
- **Archivos:** `caves.c` y `.h` con su prueba, `voxcave.c` (la pila), `cave_scene.c` (el agua y el hilo).
- **Se prueba:** `--cueva animal:fuente --antorcha` (el lugar `fuente` se agrega a `DECOR_SPOTS`), en una cueva que
  tenga fuente.
- **Hecho cuando:** el agua se mueve y el hilo cae de la pared a la pila.

### C6 — El lago de la Cisterna (referencia 10)

- **Qué:** en algunas Cisternas (más en los fiordos y el bosque), un lago:
  - es un decorado `CDEC_POOL` en una parte de la sala, lejos de las puertas y de los objetos;
  - el agua es quieta y oscura, y refleja las estalactitas (un falso reflejo: los modelos de arriba, dibujados al
    revés bajo el agua con poca luz);
  - lo hondo tapa el paso.
- **Archivos:** `caves.c` y `.h` con su prueba (no tapa ninguna puerta ni objeto, y se cruza la sala por otro lado),
  `cave_scene.c`.
- **Se prueba:** `--cueva animal:lago --antorcha --dron 9 --camara 0.25` (el lugar `lago`, en `DECOR_SPOTS`).
- **Hecho cuando:** se ve el reflejo y no se camina sobre el agua.

### C7 — El osario (referencias 1 y 2)

- **Qué:** `COBJ_BONES` deja de ser tres palitos y una esfera:
  - en las de fieras, restos esparcidos;
  - en las abandonadas y las habitadas, una pila de huesos largos con dos o tres cráneos encima, sobre una losa o un
    saliente.

  Al tomarlos desaparecen, como ahora. Puede ser de voxeles finos (celdas de 0,03 a 0,05 m) o de primitivas: lo que
  quede mejor dentro del presupuesto.
- **Archivos:** `cave_props.c` (y `voxcave.c` si es de voxeles).
- **Se prueba:** `--cueva abandonada:huesos --antorcha` y `--cueva animal:huesos --antorcha`.
- **Hecho cuando:** se reconoce un cráneo desde 3 m.

### C8 — Las antorchas (referencia 3)

- **Qué:** la antorcha de la pared (`COBJ_TORCH`):
  - el soporte de hierro y el palo;
  - la cabeza envuelta y oscura;
  - la llama en gota con su lengua, de dos o tres capas (el núcleo claro y el borde rojo), que tiembla con el tiempo;
  - apagada, la cabeza carbonizada.

  La luz (`cs_gather_lights`) no cambia.
- **Archivos:** `cave_props.c`.
- **Se prueba:** `--cueva forajidos:antorcha --antorcha` y `--cueva abandonada:antorcha` (apagada).
- **Hecho cuando:** la llama se lee como tal a 5 m, sin parecer una esfera.

### C9 — Las pinturas (referencias 4 y 5)

- **Qué:** cada pintura (`COBJ_PAINTING`) pasa a ser una textura armada al cargar la cueva (una imagen chica, de 128 ×
  64 píxeles, dibujada por código: nada de archivos de fotos), según quién vive allí:
  - la tribu: una cacería al modo levantino, con ciervos a la carrera y arqueros;
  - las abandonadas: manos en negativo, guanacos en fila, un zigzag y una espiral;
  - los forajidos: rayas de conteo;
  - el imperio: un relieve con soldados en fila.

  Se dibuja sobre la pared con la luz del lugar. La textura se arma en `cp_preload`, se libera en `cp_unload` y se
  olvida en `cp_forget_gpu` (Android).
- **Archivos:** `cave_props.c`.
- **Se prueba:** `--cueva tribu:pintura --antorcha` y `--cueva abandonada:pintura --antorcha`.
- **Hecho cuando:** se distinguen las figuras y la pared sigue viéndose como roca alrededor.

### C10 — Las celdas (referencia 6)

- **Qué:** la celda (`COBJ_CELL`):
  - cadenas colgadas de argollas en la pared, con grilletes;
  - cuencos de barro en el suelo y una bola de hierro;
  - paja en el suelo de la celda y un parche de muro de piedras irregulares detrás.

  Los barrotes y la puerta abierta del liberado siguen.
- **Archivos:** `cave_props.c` (y `voxcave.c` si algo es de voxeles).
- **Se prueba:** `--cueva forajidos:celda --antorcha` y `--cueva imperio:dialogo --cueva-f --antorcha`.
- **Hecho cuando:** se ve como un calabozo, sin tapar al prisionero. **Hito: v0.14.2** (lo publica Claude).

### C11 — Los túneles labrados (referencias 7 y 9)

- **Qué:** en las cuevas del imperio (y en el vestíbulo de las habitadas), los pasillos que salen de la boca se ven
  labrados:
  - una bóveda de sillares o ladrillo (el perfil del túnel, más redondo, con hiladas en los colores);
  - el suelo de losas.

  Es solo el color y la forma de la malla del pasillo en `build_corridor`. Lo que se choca no cambia: el ancho y el
  alto siguen siendo los de `src/sim/caves.h`.
- **Archivos:** `cave_scene.c`.
- **Se prueba:** `--cueva imperio:pasillo1 --antorcha`, `--cueva imperio:pasillo2 --antorcha`.
- **Hecho cuando:** se nota la mano del hombre en el imperio y la roca natural en las demás; la roca sigue por debajo
  de 20 000 triángulos.

### C12 — La puerta del calabozo (referencia 7)

- **Qué:** en las habitadas, en la puerta de la recámara del calabozo (la de las celdas), una puerta de tablas abierta
  contra la pared, con luz que se filtra entre las tablas si hay antorchas adentro. Es un decorado `CDEC_DOOR` que no
  tapa el paso.
- **Archivos:** `caves.c` y `.h` con su prueba (va en una puerta de esa sala y no la tapa), `voxcave.c`,
  `cave_scene.c`.
- **Se prueba:** `--cueva forajidos:puerta --antorcha --dron 7 --camara 0.15` (el lugar `puerta`, en `DECOR_SPOTS`).
- **Hecho cuando:** la puerta queda junto a la abertura, sin cerrarla.

### C13 — Las escaleras talladas (referencia 8)

- **Qué:** en las cuevas del imperio, los pasillos de subida (los que no son la bajada) con más de 0,3 de pendiente
  muestran escalones de piedra en el suelo, y donde entran a una sala, un arco labrado. Solo se ve: se sigue
  caminando por la rampa de `cave_floor`.
- **Archivos:** `cave_scene.c` (y `voxcave.c` para el arco).
- **Se prueba:** el pasillo del imperio más empinado (`--cueva imperio:pasilloN --antorcha`).
- **Hecho cuando:** los escalones siguen la pendiente sin que el jugador flote ni se hunda más de un escalón.

### C14 — La boca vista desde adentro (referencia 11)

- **Qué:** `draw_mouth` (`cave_scene.c`):
  - de día, la abertura encandilada, con la forma del arco;
  - unos rayos de luz que entran (planos translúcidos aditivos, del arco hacia el vestíbulo) y motas de polvo;
  - de noche, la luz azul de la luna, apenas.
- **Archivos:** `cave_scene.c`.
- **Se prueba:** `--cueva abandonada:boca` de día, y con `--minuto` de noche.
- **Hecho cuando:** desde el vestíbulo, la salida se ve como en la referencia, sin tapar al jugador.

### C15 — El rendimiento (para Android)

- **Qué:** con el diagnóstico en pantalla (`draw_diagnostics` en `src/main.c`), las cifras de la escena (`cs_stats`):
  los trozos dibujados, los triángulos y los modelos. Con eso, el usuario mide en la tableta. Si hace falta, se ajustan
  `CS_VIEW` y lo fino de los anillos.
- **Archivos:** `src/main.c` (solo `draw_diagnostics`; nada más de ese archivo), `cave_scene.c`.
- **Se prueba:** el diagnóstico adentro de una cueva grande (`--cueva imperio:0`).
- **Hecho cuando:** las cifras se ven en pantalla; el PR dice cuántos cuadros por segundo da la PC con OpenGL por
  software, antes y después.

### C16 — Las capturas y los documentos

- **Qué:** las capturas de las cuevas para la documentación:
  - en `tools/capturas.sh`: un pasillo, una estalagmita, el lago y una pintura;
  - las de `docs/capturas/cueva_*`, de nuevo;
  - `docs/CAPTURAS.md`;
  - en este plan, cada tarea marcada como hecha, con su PR.
- **Archivos:** `tools/capturas.sh` (solo agregar líneas), `docs/capturas/`, `docs/CAPTURAS.md`, este documento.
- **Hecho cuando:** cada captura está abierta y su texto dice lo que se ve. **Hito: v0.14.3** (lo publica Claude).

---

## 5. Estado

| Tarea | Estado | PR |
|---|---|---|
| Base (planta, explorar, escena, voxeles) | hecha (v0.14.0) | la de Claude |
| El plan de cada tipo (sección 1b) | hecho | la de Claude |
| C1 Los racimos | hecha: los racimos del techo y del suelo (las estalactitas sueltas siguen como estaban) | la de Claude |
| C2 Las columnas | hecha: la natural (`CDEC_PILLAR`) y la del objeto según el tipo, con figuras simples (no voxeles) | la de Claude |
| C3 Los cofres | hecha: `VC_CHEST` y `VC_CHEST_OPEN`, en celdas de 7 cm (de 1 130 y 1 408 triángulos): tablas, flejes y cerradura de hierro; el del imperio con esquinas y cerradura de bronce, el de la tribu más bajo y de cuero, el de las abandonadas roto; abierto, la tapa levantada contra el fondo y vacío | la de Claude |
| C4 Las rocas y el escombro | hecha: el derrumbe (`CDEC_RUBBLE`, tapa el paso junto a la pared) y las cuatro variantes de `VC_ROCK`: el canto caído de dos lóbulos, el canto rodado, el bloque caído anguloso (ladeado, con las aristas saltadas y la cara de la fractura) y las lajas apiladas | la de Claude |
| C5 Las fuentes | hecha: `CDEC_SPRING`, la pila de roca contra la pared (`VC_BASIN`, mojada por dentro y con su colada) y, de una grieta, el hilo de agua en arco con sus gotas, la roca mojada, las ondas en la pila y las salpicaduras; siempre una en la Cisterna de las de fieras y a veces en las abandonadas y en las de la tribu (la prueba, en `test_cave_style`); el lugar `fuente` | la de Claude |
| C6 El lago | hecha: el lago de la Cisterna de las de fieras va en la mitad de afuera de la sala; lo hondo (la mitad del medio de su agua, casi negro) tapa el paso y la orilla se camina; nada del decorado ni de los objetos cae en su agua; la luz que baja, encima. El reflejo es falso (sin dibujar la escena de nuevo) pero con la geometría de un espejo, visto desde la cámara: el haz de luz deja una franja clara del pie hacia la cámara, y las estalactitas, una cuña pálida cuando su reflejo cae en el agua (con la bóveda de unos 16 m, casi siempre cae fuera). La prueba, en `test_cave_style` | la de Claude |
| C7 El osario | hecha: el cráneo, los huesos largos y el costillar (`cs_skull`, `cs_long_bone`, `cs_ribcage`), en la osamenta de la guarida (`CDEC_BONES`) y en `COBJ_BONES`: esparcidos en las de fieras, en pila con dos cráneos en las demás (sección 1b, «Los detalles de adentro») | la de Claude |
| C8 Las antorchas | hecha: `cs_wall_torch`, para el objeto (`COBJ_TORCH`) y el decorado (`CDEC_WALL_TORCH`): la planchuela de hierro clavada en la roca, el brazo con su aro, el palo inclinado y la cabeza envuelta con sus vueltas de trapo; apagada, carbonizada y con ceniza. La llama sigue siendo la de los fogones (lenguas en cuatro capas, de la roja de afuera al centro blanco, que tiemblan) y la luz no cambia | la de Claude |
| C9 Las pinturas | hecha, con figuras sobre la pared en vez de una textura | la de Claude |
| C10 Las celdas | hecha (`cell_furnish`): detrás, un parche de muro de piedras en hiladas desparejas con su mezcla oscura, doblado con la pared; dos argollas con sus cadenas de eslabones, que llegan a las manos del prisionero o, ya libre, caen al suelo con el grillete abierto; la paja del suelo, dos cuencos de barro y una bola de hierro con su cadena. Los barrotes y la puerta abierta del liberado siguen | la de Claude |
| C11 Los túneles labrados | hecha: sillares, bóveda de cañón de ladrillo y losas en el imperio | la de Claude |
| C12 La puerta del calabozo | hecha: `CDEC_DOOR`, en las habitadas, en una abertura de la sala de las celdas (la primera donde cabe): el marco a los lados de la abertura (postes y dintel de madera; en el imperio, jambas de piedra) y una o dos hojas de tablas abiertas contra la roca, con sus travesaños, la riostra, los herrajes (ataduras de cuero en la tribu, clavos de bronce en el imperio) y la argolla. Con piezas, no vóxeles: las rendijas entre las tablas son de verdad, y si hay fuego en la sala, su luz tiembla en la roca detrás de cada hoja y se ve entre ellas. `cave_door_edges` y `cave_door_leaf` dicen dónde va cada cosa; la prueba (en `test_cave_style`), que ninguna hoja cae sobre una abertura. El lugar `puerta` | la de Claude |
| C13 Las escaleras talladas | hecha: en las del imperio, los pasillos de subida con más de 0,3 de pendiente (`cave_corridor_steps`) llevan escalones de piedra de 12 a 22 cm, con la huella de losas y la contrahuella más oscura; cada huella queda a la altura de su escalón (`cave_step_height`) y la rampa por la que se camina la cruza por su medio, así que el jugador no flota ni se hunde más de medio escalón (la prueba, en `test_cave_style`). Donde entran a una sala, el arco labrado (`CDEC_ARCH`, salvo donde va la puerta del calabozo, que la busca en otra abertura): las jambas con su imposta, nueve dovelas con la clave que sobresale y, alrededor, la pared labrada que tapa lo que la abertura tiene de más. Con piezas, no vóxeles. El lugar `arco` | la de Claude |
| C14 La boca vista desde adentro | hecha: detrás de la abertura del vestíbulo, la roca de la boca en sombra y el hueco con la forma de un arco natural, de borde desparejo, encandilado de día (casi blanco, más cálido abajo y en los bordes) y azul oscuro de noche. Sumados a lo dibujado y sin escribir la profundidad (el jugador queda delante): el resplandor que se come los bordes de la abertura, cinco rayos que bajan hasta el suelo del vestíbulo y se mueven despacio, el charco de luz y, de día, el polvo que flota; de noche, la luna, apenas | la de Claude |
| C15 El rendimiento | hecha: adentro de una cueva, el diagnóstico (Ctrl+D o `--diagnostico`) suma tres líneas de `cs_stats`: los trozos y las cosas del decorado dibujados en el último cuadro (de cuántos), los triángulos de roca de ese cuadro (de cuántos) y los modelos de vóxeles con sus triángulos, el mayor y lo que tardó la carga. En la PC con OpenGL por software (llvmpipe, 1280×720, sin el tope de 60), en la Cisterna, antes de los detalles de adentro (v0.18.3) y después de C14, dos tomas de cada una: imperio 61 y 57 → 54 y 59; forajidos 94 y 78 → 87 y 85; fieras 22 y 22 → 24 y 24 cuadros por segundo. No cambia más que el ruido; la más pesada sigue siendo la de las fieras, ya antes. `CS_VIEW` y los anillos quedan como estaban hasta medir en la tableta | la de Claude |
| C16 Las capturas | hecha: en `tools/capturas.sh`, trece tomas más de los detalles de adentro (el cofre, una estalagmita, el derrumbe, la fuente, el lago, la osamenta, la antorcha de la pared, las celdas, la puerta del calabozo, la escalera y su arco, y la boca vista desde adentro de día y de noche) y su montaje, `cuevas_detalles.png`; el pasillo, el lago y la pintura ya estaban. Todas las `cueva_*` de adentro, de nuevo, y en `docs/CAPTURAS.md` el texto de cada una dice lo que se ve. Al rehacerlas apareció un error viejo: el lugar de `--cueva` se cortaba a 23 letras («forajidos:antorcha_pared» caía en la boca); ahora caben 47. El hito de versión (aquí, v0.14.3) lo publica Claude cuando el usuario lo pida | la de Claude (#200, v0.18.4) |

---

## 6. La segunda tanda: más vida y más juego adentro (D1 a D12)

Lo pidió el usuario el 6 de diciembre de 2026, con la v0.18.4 publicada: mejoras de las cuevas en su estética y en lo que
se juega adentro. Hoy adentro se camina, se toma (cofres, ánforas, armas, botín, vetas, huesos, nidos), se encienden
las antorchas apagadas, se miran las pinturas y se libera a los prisioneros; nada se mueve salvo el agua y las llamas, y
nada amenaza (B3 de [PLAN_TACTICO_Y_CUEVAS.md](PLAN_TACTICO_Y_CUEVAS.md): el combate vive afuera). La idea:
- **que se sienta viva:** el agua que gotea, los murciélagos, el humo, la niebla, lo verde donde llega la luz;
- **que la antorcha decida:** con ella se ven las vetas, las trampas y la grieta de un escondite, y la fiera le teme;
  sin ella se pasa sin despertar a nadie, pero a ciegas;
- **que sirva de refugio:** el agua de sus fuentes y el abrigo de la roca en invierno;
- **que adentro se pelee** (lo decidió el usuario: «Lo decidido», al final): con el combate de siempre, a muerte o
  hasta que la amenaza, malherida, decide huir, y eso depende del renombre del jugador;
- **que haya qué encontrar:** las trampas y los escondites, guardados en la partida.

Las reglas son las de la sección 3. Las tareas, en este orden: primero lo que se ve (D1 a D5), después el agua y el
abrigo (D6 y D7) y al final lo que se juega con riesgo (D8 a D10).

### D1 — Las gotas
- **Qué:** en las naturales (las de fieras y las abandonadas; en las de la tribu, pocas), de la punta de algunas
  estalactitas (los racimos del decorado y las sueltas) cae una gota cada tanto: un trazo claro que baja y, al llegar,
  un anillo que se abre en el suelo mojado o en el agua (los charcos, las pozas, el lago). Con la antorcha cerca, brilla.
  Hasta 32 a la vez, en un arreglo fijo; el ritmo de cada estalactita sale de su número.
- **Archivos:** `cave_scene.c` (y `cave_props.c`, las de las estalactitas sueltas).
- **Se prueba:** `--cueva animal:racimo --antorcha` y `--cueva animal:lago --antorcha`.
- **Hecho cuando:** se ve caer cada gota y su anillo, y el diagnóstico (C15) no cambia más que el ruido.

### D2 — Los murciélagos
- **Qué:** en las de fieras y las abandonadas, una colonia colgada de la bóveda de la Cisterna (`CDEC_BATS`, un decorado
  de la bóveda como los racimos, lejos del agujero de la luz). Quietos, son manchas oscuras que se confunden con la roca;
  si el jugador llega a menos de 8 m con la antorcha encendida, o corre cerca, se echan a volar: dan vueltas por la sala
  y al rato vuelven a colgarse. Un cuerpo y dos alas que baten, sin estado por murciélago.
- **Archivos:** `caves.c` y `.h` con su prueba (cuelgan de la bóveda, sobre el suelo de la sala, lejos de la luz),
  `cave_scene.c` y `cave_game.c` (lo que los asusta).
- **Se prueba:** `--cueva animal:murcielagos --antorcha` (el lugar `murcielagos`, en `DECOR_SPOTS`) y sin `--antorcha`.
- **Hecho cuando:** sin luz siguen colgados; con la antorcha se van volando y vuelven.

### D3 — El humo y la niebla
- **Qué:** el humo de las antorchas, los braseros y los fogones sube en volutas y se junta bajo la bóveda (donde ya está
  el hollín); en las de fieras y las abandonadas, una niebla baja a ras del suelo de las salas hondas, que se abre
  alrededor del jugador. Manchas y planos translúcidos, sin escribir la profundidad, como la luz del agujero.
- **Archivos:** `cave_scene.c`.
- **Se prueba:** `--cueva forajidos:0 --antorcha` y `--cueva abandonada:claraboya`.
- **Hecho cuando:** el humo sube y la niebla queda en el suelo, sin tapar al jugador ni lo que se toma.

### D4 — Lo verde de la boca
- **Qué:** donde llega la luz de afuera (el vestíbulo y el primer tramo de los pasillos de la boca), raíces que cuelgan
  de la bóveda y helechos y musgo al pie de la pared; en las abandonadas, enredaderas. Se acaba hacia adentro, donde ya
  no llega la luz. Solo se ve: sale de la cueva, sin decorado nuevo.
- **Archivos:** `cave_scene.c`.
- **Se prueba:** `--cueva abandonada:boca --dron 6 --camara 0.45` y `--cueva animal:boca`.
- **Hecho cuando:** la boca se ve verde desde adentro y lo hondo sigue desnudo.

### D5 — Las vetas que brillan
- **Qué:** las vetas (`COBJ_VEIN`) llevan puntos de mineral que destellan cuando les llega la luz de la antorcha:
  rojizos los del hierro, verdes los del cobre. Se encuentran recorriendo las paredes con la antorcha encendida; a
  oscuras, apenas se ven.
- **Archivos:** `cave_props.c`.
- **Se prueba:** `--cueva abandonada:veta --antorcha` y sin `--antorcha`.
- **Hecho cuando:** con la antorcha cerca, la veta brilla y se distingue del mineral que es.

### D6 — El agua de adentro
- **Qué:** frente a una fuente (`CDEC_SPRING`) o en la orilla del lago o de una poza, `L` llena el odre y `N` bebe, como
  afuera. El agua de la fuente sale de la roca, limpia; la del lago y las pozas está quieta y es cruda (hay que hervirla),
  como la de un río. El aviso dice cuál es: «L: llenar el odre (agua de la fuente)».
- **Archivos:** `caves.c` y `.h` (`cave_water_at`: qué agua hay delante de un punto, con su prueba) y `cave_game.c` (las
  teclas, como en `actions_game.c`).
- **Se prueba:** `--cueva animal:fuente` y `L`; `--cueva animal:lago` y `L`.
- **Hecho cuando:** el odre se llena con el agua que corresponde.

### D7 — La cueva abriga
- **Qué:** adentro no hay viento, ni lluvia, ni nieve, y la temperatura es la de la roca: unos 10 °C, algo más junto al
  fuego de las habitadas, y hacia la boca se mezcla con la de afuera. El HUD la muestra («adentro · 10 °C») y el frío
  deja de pesar. Una cueva es un refugio en invierno y en una tormenta.
- **Archivos:** `caves.c` y `.h` (`cave_temperature`: por la distancia a la boca y a los fuegos, con su prueba),
  `cave_game.c` y, de donde se calcula el frío del jugador, solo la entrada de esta temperatura.
- **Se prueba:** `--cueva animal:1` en un día de invierno, con nieve afuera.
- **Hecho cuando:** adentro el HUD dice la de la cueva y el abrigo no baja.

### D8 — El combate adentro y el renombre
- **Qué:** adentro se pelea con el combate de siempre (`src/game/combat_game.c`: las mismas armas, golpes, paradas,
  heridas, tiros y botín), que mientras el jugador está adentro corre en las coordenadas de la cueva: el suelo, el paso y
  lo que lo tapa salen de la cueva (`cave_floor`, `cave_step_ok`, `cave_decor_blocked`), no del terreno de afuera.
  - **Quiénes:** en las de fieras, la fiera de la guarida (su especie, `Cave.animal_species`), que duerme junto al nido y
    despierta con el ruido o con la luz; en las abandonadas, a veces una; en las habitadas, los que viven allí (los
    forajidos con su arquero, los guerreros de la tribu, la guardia del imperio con su ballestero): unos alrededor del
    fuego de la Cisterna y uno en el calabozo, que pelean al verte. Los guardias de la boca siguen como hasta ahora.
  - **A muerte o hasta huir:** cada amenaza pelea hasta caer, o hasta que su vida baja de un umbral y decide huir (corre
    hacia la boca y sale). Ese umbral depende del **renombre** del jugador: con más combates ganados seguidos (la racha),
    huyen antes; sin renombre, pelean hasta el final.
  - **El renombre** es nuevo y se guarda en la partida: los combates ganados (todos los enemigos del encuentro, muertos,
    abatidos o idos) y la racha, que vuelve a cero si el jugador cae. Cuenta adentro y afuera.
  - **Lo que queda:** los que mueren no vuelven (se guarda, por cueva); los que huyen vuelven al día siguiente.
- **Archivos:** en `src/sim/`, el renombre y el umbral de la huida (en C puro, con sus pruebas), dónde está cada habitante
  y la fiera (`caves.c`, con su prueba: en el suelo de su sala, lejos de las puertas); `combat_game.c` (el suelo y el paso
  de la cueva cuando se está adentro), `cave_game.c` (quién aparece, despertar a la fiera, lo que se guarda),
  `fauna`/`combat` para la fiera como enemigo, y el esquema de la partida (`tools/save/esquema.py`, su bloque y su
  migración, `docs/PARTIDAS.md`).
- **Se prueba:** `--cueva animal:nido --antorcha`, `--cueva forajidos:0 --antorcha` y `--cueva imperio:celda`, peleando y
  viendo huir a uno malherido con renombre (`--renombre N`, para probar).
- **Hecho cuando:** adentro se pelea como afuera, nadie atraviesa la roca ni el decorado que tapa el paso, la huida
  depende del renombre y, al volver a entrar, los muertos no están.

### D9 — Las trampas
- **Qué:** en los pasillos del imperio y de las abandonadas, una o dos placas que se hunden (nunca en la bajada ni junto
  a una sala), que ocupan la mitad del ancho: se pasa por el costado. Con la antorcha se ven (la losa más clara, su junta
  y los agujeros de los dardos en la pared); a oscuras, no. Pisarla dispara los dardos: daño y un sangrado leve. `F`,
  frente a ella, la traba con una piedra. **Se guarda en la partida** (decidido): la trabada queda trabada y la
  disparada, vacía.
- **Archivos:** `caves.c` y `.h` (dónde van, dejando el paso libre a un lado, con su prueba), `cave_game.c` (pisarla,
  trabarla, lo que se guarda: un bit por trampa en su bloque, con su versión y su migración) y `cave_scene.c` (la placa,
  los agujeros, los dardos).
- **Se prueba:** `--cueva imperio:trampa --antorcha` (el lugar `trampa`) y sin `--antorcha`.
- **Hecho cuando:** con la antorcha se ve y se esquiva; a oscuras se la pisa; al guardar y cargar, sigue como quedó.

### D10 — Los escondites
- **Qué:** en las abandonadas, las del imperio y las de los forajidos, una pared falsa en una recámara: una grieta por la
  que corre el aire (el polvo se mueve y la llama de la antorcha se inclina hacia ella). `F`: «la pared suena hueca»;
  otra vez, se rompe y queda un nicho con lo que alguien escondió (decidido): provisiones, municiones, armas, armaduras,
  dinero, especias de valor y **trozos de mapa**, que al leerlos marcan en el mapa del mundo un lugar que no se conocía
  (una ruina, una ciudad enterrada, otra cueva, un oasis). Lo de cada escondite sale de la semilla, según el tipo de la
  cueva. **Se guarda en la partida:** un bit por cueva (abierto y vaciado), en su bloque, con su versión y su migración
  (no es un objeto nuevo: regla 2).
- **Archivos:** `caves.c` y `.h` (dónde va, en un tramo libre de la pared, y qué trae, con su prueba), `cave_game.c`,
  `cave_scene.c`, los objetos nuevos en `assets/inventario.tsv` (el trozo de mapa, las especias que falten) con sus
  íconos, y lo que marca el mapa.
- **Se prueba:** `--cueva abandonada:escondite --antorcha` (el lugar `escondite`).
- **Hecho cuando:** la corriente se nota con la antorcha, el nicho se abre y se vacía, el trozo de mapa marca su lugar y,
  al guardar y cargar, el escondite sigue vacío.

### D11 — Los sonidos de adentro (si hay con qué)
- **Qué:** el eco de los pasos (los de piedra, con una cola más larga), las gotas (D1), el aleteo (D2), el gruñido (D8)
  y los dardos (D9). En los paquetes de `arte/fuentes/sonidos` hoy solo está el bucle de la cueva: lo demás necesita
  sonidos que suba el usuario, salvo las gotas, que se pueden sintetizar en `tools/sonido/sonidos.py`.
- **Archivos:** `tools/sonido/sonidos.py`, `assets/sonidos/` (con sus créditos), `src/sim/sonido.c` y
  `audio_game.c`.
- **Hecho cuando:** cada cosa nueva se oye donde está y se apaga con la distancia.

### D12 — Las capturas y los documentos
- **Qué:** las tomas de cada tarea en `tools/capturas.sh` (solo líneas nuevas), `docs/CAPTURAS.md`, este plan y, en
  [PLAN_TACTICO_Y_CUEVAS.md](PLAN_TACTICO_Y_CUEVAS.md), lo que cambie de B2 y B3.
- **Hecho cuando:** cada captura está mirada y su texto dice lo que se ve. Al terminar, la versión la publica Claude.

### Lo decidido (6 de diciembre de 2026)
1. **Adentro hay combate** (cambia B3 de [PLAN_TACTICO_Y_CUEVAS.md](PLAN_TACTICO_Y_CUEVAS.md)): a muerte, o hasta que la
   amenaza recibe daño suficiente para decidir huir; cuándo, depende de la reputación del jugador o de su racha de
   combates ganados (D8).
2. **Las trampas se guardan en la partida** (D9).
3. **Los escondites traen objetos:** provisiones, municiones, armas, armaduras, dinero, especias de valor y trozos de
   mapa que revelan dónde quedan lugares del mundo (D10).

### Estado de la segunda tanda

| Tarea | Estado |
|---|---|
| D1 Las gotas | hecha: de la punta de los racimos y de las estalactitas sueltas (de todas en las naturales, de una de cada tres en las de los forajidos y de la tribu), cada una con su ritmo, sin estado: el trazo que cae, más largo con la velocidad, y al llegar el anillo (en el agua, más grande y doble) o la salpicadura; con la luz de donde están |
| D2 Los murciélagos | hecha: `CDEC_BATS`, una colonia en la bóveda de la Cisterna de las de fieras y de las abandonadas (`place_bats`, con su propio azar: lo demás sale igual), en la mitad de afuera y lejos de la luz del agujero (la prueba, en `test_cave_style`). Colgados son manchas del color de la roca; la antorcha a menos de 8 m, o correr a menos de 6, los espanta: veinte revolotean en ronda entre la colonia y quien los espantó, con las alas que baten, y a los 22 s vuelven a colgarse. En vez de salir por un pasillo, se quedan en la sala: así se los ve. El lugar `murcielagos` |
| D3 El humo y la niebla | hecha: de cada llama encendida (las antorchas, las de la pared, los fogones, los braseros y las lámparas) suben seis volutas que crecen y se aclaran y, bajo la bóveda, se abren (manchas de frente a la cámara, con la luz de donde están); en la Cisterna de las de fieras y de las abandonadas, doce manchas de niebla a ras del suelo, azulada o verdosa, que se mueven despacio y se abren alrededor del jugador. Sin estado, sin escribir la profundidad, y el jugador queda delante |
| D4 Lo verde de la boca | hecha: al pie de la pared del vestíbulo (no en sus aberturas), helechos en abanico con su mancha de musgo, más cerca de la boca, y en el primer tramo de los pasillos que salen de él; de la roca, cerca de la boca, cuelgan raíces y, en las abandonadas, enredaderas con sus hojas; en el imperio, menos. Con la luz de donde están: de noche apenas se ven. De paso, un arreglo de C14 (publicado en la v0.18.4): con la cámara en la boca mirando hacia adentro, el resplandor le quedaba delante y lavaba la imagen; ahora se enciende a medida que la cámara entra al vestíbulo |
| D5 Las vetas que brillan | hecha: diez puntos de mineral sobre cada veta destellan (una cruz de luz que aparece y se va) cuando les llega luz, rojizos los del hierro y verdes los del cobre, y cambian al moverse quien mira; a oscuras, nada. Se encuentran recorriendo las paredes con la antorcha |
| D6 El agua de adentro | hecha: frente a una fuente (a un paso de la pila, mirándola) o en la orilla del lago, la casilla del odre lo llena o bebe, y un aviso lo dice. La fuente da agua limpia, que no hace falta hervir; la del lago es cruda y trae el riesgo de siempre. La regla, `cave_water_at` en `src/sim/caves.c`, con su prueba |
| D7 La cueva abriga | hecha: adentro no hay viento, ni lluvia, ni sol. Lejos de la boca, el aire es el de la roca, todo el año: 10 °C en la estepa, 16 en el desierto, 5 en el altiplano, 7 en los fiordos y 8 en el bosque; en los primeros 14 m desde la boca se mezcla con el de afuera, y junto a las llamas se entibia (la fogata, hasta 6 °C más; los braseros, 3; las lámparas y las antorchas, 1). Bajo el minimapa dice «adentro · 10 °C», y el calor del cuerpo no baja: se recupera si la ropa alcanza (junto al fuego, siempre), la ropa mojada se seca y el sofoco del desierto se va. La regla, `cave_temperature` en `src/sim/caves.c`, con su prueba; en el juego, `hz_update_cave` en lugar de `hz_update` |
| D8 El combate adentro y el renombre | hecha: adentro corre el combate de siempre (`cb_cave_enter`: los de afuera esperan aparte y se guardan ellos; el suelo, el paso, la vista y los tiros salen de la roca). Viven alli (`cave_dwellers`, con su prueba) la fiera de la guarida junto al nido (`ENEMY_BEAST`, con el nombre, el modelo y los números de su especie; duerme hasta que la despiertan la antorcha a menos de 9 m, el ruido o un golpe), y en las habitadas de tres a cuatro alrededor del fuego, uno que tira, y uno de guardia en la sala de las celdas. Persiguen y huyen de sala en sala por los pasillos (`cave_route`, con su prueba). El renombre (`Renown` en `GameActions`: los ganados y la racha, que se corta al caer) es lo único que los hace huir adentro: sin él pelean a muerte; con él, malheridos, corren a la boca y se van hasta el día siguiente. Los muertos no vuelven (`cave_dead`). Lo que sueltan queda en bolsas que F recoge; caer muerto adentro te saca a la boca, donde mueres. `--renombre N` para probar |
| D9 Las trampas | hecha: en las del imperio y las abandonadas, una o dos placas (`cave_traps` en `src/sim/caves.c`, con su propio azar y su prueba en `test_cave_style`), una por pasillo: nunca en la bajada ni en una escalera, a más de 3 m de sus salas y a más de 16 m de la boca (donde ya no llega la luz de afuera), con roca maciza a los dos lados. Cada una ocupa la mitad del ancho, desde 15 cm antes del eje (quien va por el medio la pisa) hasta la pared de su lado; por el otro lado se pasa. Con la antorcha encendida y a menos de 12 m, la losa más clara con su junta oscura y, en la pared de su lado, dos hileras de agujeros; a oscuras, nada. Pisarla dispara los dardos de pared a pared: un corte en el muslo que sangra un poco y un roce en la canilla; queda hundida, con la mitad de los dardos clavados en la otra pared. F, delante, la traba con una piedra. Se guarda en la partida (`GameActions.cave_traps`: dos bits por placa, disparada y trabada; una partida vieja empieza con todas armadas). Los lugares `trampa` (a un paso, mirándola) y `trampa_encima` (se dispara al llegar) |
| D10 Los escondites | hecha: en las abandonadas, las del imperio y las de los forajidos, una pared falsa en una recámara (`cave_hideout` en `src/sim/caves.c`, con su propio azar y su prueba en `test_caves`): un tramo de pared sin puertas a menos de 1,5 m, sin nada colgado a menos de 1,4 m y con el suelo de delante libre. Con la antorcha encendida se ve su grieta, con tres ramas; el polvo se mete en ella y la llama de la antorcha se inclina hacia allá (hasta 3,5 m). F: «La pared suena hueca»; otra vez, se rompe y queda el nicho oscuro con su borde de piedras y el escombro. Lo de adentro (`cave_hideout_loot`), según el tipo: un trozo de mapa (el objeto nuevo `utileria.objeto.trozo_mapa`), plata, especias, carne seca o queso, flechas (virotes en las del imperio), un arma y una armadura de las suyas, viejas; pasa a lo que llevas y lo que no cabe queda en una bolsa delante. El trozo de mapa se lee a los 3,5 s: marca en el mapa (M) el lugar más cercano que no conocías de lo que le toca (una ruina, una ciudad enterrada, otra cueva o un oasis; `world_map_piece_place`) y lo descubre alrededor. Se guarda en la partida: un bit por cueva, abierto y vacío (`GameActions.cave_hideouts`; una partida vieja empieza con todos cerrados). El lugar `escondite` |
| D11 Los sonidos de adentro | hecha, salvo el gruñido: los pasos de adentro vuelven de la roca (`amb_eco` en `src/sim/sonido.c`, con su prueba: afuera nada; en la cueva, cada vez más tarde y más bajo, y la piedra con cuatro ecos, más cola que la tierra); las gotas que llegan al suelo o al agua suenan donde caen, hasta 16 m (`cs_drip_landings`), y los murciélagos, mientras revolotean, desde su ronda (`cs_bats_flying`), las dos sintetizadas por `tools/sonido/sonidos.py` (`gota_1` a `gota_3`, un «plic» que sube con su eco; `aleteo`, cinco pares de alas), que ahora hace lo que los paquetes no traen y rehace solo lo que se le pide (`--solo`); la trampa suena con el arco al disparar, desde la pared de su lado, y con la flecha al clavarse en la otra (`au_play_later`, la cola de sonidos que llegan después, la misma del eco). El gruñido de la fiera espera un sonido que suba el usuario (los paquetes no traen fieras) |
| D12 Las capturas y los documentos | hecha: las tomas de D1 a D10 en `tools/capturas.sh` (con los montajes `cuevas_vivas.png` y `cuevas_juego.png`, el de las trampas y el escondite), cada una mirada y con su texto en `docs/CAPTURAS.md`; en [PLAN_TACTICO_Y_CUEVAS.md](PLAN_TACTICO_Y_CUEVAS.md), B2 (las trampas, el escondite y el agua, que se guardan aparte) y B3 (adentro se pelea, desde la v0.18.5); este cuadro y la sección 9 de `docs/GUIA_IA.md`. La versión de la segunda tanda, cuando el usuario la pida |

## 7. Los esqueletos (v0.27.1)

Pedido del usuario el 28 de diciembre de 2026, después de los naufragios: «coloca esqueletos también en cuevas y celdas».
Son los restos de [MUNDO.md](MUNDO.md) («Los naufragios»): el modelo del usuario (`personaje.restos.esqueleto`), en una
de las posturas de los caídos que salen de las referencias del usuario (`arte/fuentes/restos`, `tools/modelos/posturas.py`),
con la luz de donde está (`draw_skeletons`, en `src/game/cave_game.c`).
- **En el suelo** (`CDEC_SKELETON`, al final de `cave_decor` y con su propio azar: lo de antes no se mueve):
  - en las abandonadas, de uno a tres en el suelo de sus salas. El primero cae junto a lo que se derrumbó bajo el agujero
    de la bóveda, si lo hay: quien cayó por él. Con las semillas 1206, 7 y 42, las 15 abandonadas tienen esqueletos, y en
    las 7 que tienen el derrumbe el primero quedó junto a él;
  - en las de fieras, a veces el de un cazador, junto a la osamenta de la guarida (19 de 61);
  - en las habitadas, ninguno.

  No tapan el paso. Quedan lejos de las puertas, de los objetos y de lo demás del decorado, y pueden quedar sobre el
  musgo. Yacen tendidos en una de las cuatro posturas de las cuevas (`variant`, de 0 a 3: las primeras de
  `restos_postura`). `x, z` es el medio del cuerpo y `yaw`, hacia dónde queda la cabeza: `ng_draw_esqueleto_tendido`
  (`src/game/naufragios_game.c`) gira el modelo y lo corre según sus huesos.
- **El sentado contra la pared** (`CDEC_SKELETON_SEATED`): en la mitad de las abandonadas (131 de 263, con
  cuarenta semillas), uno más, recostado contra la pared de una sala con las piernas estiradas hacia el centro (la
  referencia `sentado_madero`, en la postura `yacer_sentado`). Va después de los tendidos y con su propio azar, así que
  ellos no se mueven. Busca un tramo de la pared sin puertas y sin nada de la pared a menos de 2 m (celdas, vetas,
  marcos, antorchas, tapices), y sus piernas, como el pie de lo que va contra la pared, en el suelo y lejos del resto.
  `x, z` es el medio del cuerpo, en el suelo como todo el decorado, y `yaw`, hacia dónde mira; la espalda queda a
  `size / 2` detrás, a `CAVE_REMAINS_DEPTH` de la roca: `ng_draw_esqueleto_sentado`.
- **El preso que murió en su celda** (`cave_cell_remains`): es de la celda, no del decorado del suelo, porque el
  interior de la celda queda más cerca de la pared que el suelo por el que se camina. Solo en las celdas vacías: en las
  abandonadas, seis de cada diez (20 de 32), y en las habitadas, tres de cada diez (18 de 53). Está sentado y encogido
  contra el muro (`yacer_encogido`: tendido o con las piernas estiradas no cabe), la espalda a `CAVE_REMAINS_DEPTH`
  (6 cm) de las piedras, mirando a la sala, dentro de los barrotes, sobre la paja y las cadenas sueltas: llega a 0,78 m
  del muro, y los barrotes están a 0,85.
- **Los lugares** `esqueleto` (el primero del suelo), `esqueleto_celda` (la primera celda con su preso muerto) y
  `esqueleto_sentado` (el sentado contra la pared, en la abandonada más cercana que lo tiene), con las pruebas
  `test_cuevas_esqueletos` y `test_cuevas_esqueleto_sentado`.
