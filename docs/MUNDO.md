# El mundo: reglas fijas y detalles al azar

El mundo es una **gran tierra casi redonda** de 4,8 km de radio medio. Su borde es **fractal**: tiene entrantes y salientes, no es una circunferencia neta. Cada partida nueva tira una **semilla**. Las reglas de abajo no cambian nunca; la semilla solo mueve los detalles. Todo sale de `src/sim/world.c` (C puro): la altura y el agua son funciones de (x, z) que consultan el terreno, la física, la fauna y los mapas.

El norte es −Z y el este +X.

![Seis semillas](mundo/semillas.png)

*Seis mundos (semillas 1206, 7, 42, 1984, 2024 y 31337) generados con las mismas reglas.*

## Reglas fijas

| Regla | Qué hace |
|---|---|
| **La estepa en el centro** | Allí acampa la tribu, en una loma suave (el agua baja alrededor, nunca por el campamento). La cruzan los ríos que bajan del altiplano hacia el bosque y la costa. |
| **Cuatro regiones alrededor** | **Noroeste:** bosque de coníferas muy tupido, con alerces que se doran en otoño. **Noreste:** desierto. **Sureste:** altiplano glaciar. **Suroeste:** costa de fiordos. |
| **Altitud media por región** | De mayor a menor (v0.11.0, [AGUA.md](AGUA.md)): altiplano 70 m · desierto 55 m · estepa 40 m · bosque 33 m · costa 12 m (con su relieve, las medias son ~82, 61, 40, 33 y 26 m). Encima va el relieve propio de cada una: matas y colinas suaves en la estepa, lomas en el bosque, crestas afiladas y cumbres nevadas en el altiplano, costa abrupta en los fiordos, dunas y mesetas en el desierto. |
| **El borde de los fiordos** | La tierra baja al **mar** (nivel 0). Los fiordos entran tierra adentro. |
| **El nivel del mar** (v0.17.0) | Es el mismo en todo el mundo (0 m) y es el límite de lo de tierra. El mar llega a todo lo que queda debajo y se alcanza desde mar abierto (`World.ocean`); una cuenca bajo el nivel del mar sin entrada queda seca. Bajo el nivel del mar no nace nada de tierra (`world_submerged`): bajo el mar, el pasto marino y las algas del arrecife; en una cuenca seca, juncos. Más allá del arrecife, el mar hondo es opaco, como una niebla: no se ve el fondo. Ver [AGUA.md](AGUA.md). |
| **El borde del desierto** | Un **gran cañón** y, detrás, un **muro de siete estratos** de 132 a 188 m (más alto en los macizos): cada estrato, un acantilado sobre un talud; la línea del muro sale y entra en promontorios y bahías, la cortan cárcavas en V y lleva contrafuertes y agujas en el filo (v0.14.2, como los acantilados de los mapas de WorldClaw). |
| **El borde del altiplano** | Un **muro de hielo glaciar**: el frente, casi a pique, de 56 a 112 m, en columnas (tubos de órgano) coronadas de agujas y más alto en los macizos y las cumbres; detrás, el hielo sube hasta 120-200 m en el borde (v0.14.2, como la pared nevada de los mapas de WorldClaw). Al pie, bloques de hielo caídos. Su deshielo da los ríos más grandes, que bajan **trenzados** por anchos lechos de grava; sus lagos son turquesa. Lo flanquean dos **cordilleras**: hacia el desierto (al este) y hacia la costa (al sur). |
| **El borde del bosque** | Un **canal sigmoideo** (serpentea) de 90 m de ancho (60 hasta la v0.18.10, y todavía hacia los fiordos), donde desembocan los **ríos tributarios** del bosque. Del otro lado (v0.11.4, [AGUA.md](AGUA.md) fase 5), un **muro de roca** de estratos levantados de unos 120 m, sin árboles: se ve desde la orilla despejada y no se alcanza. |
| **La frontera invisible** | Sigue el borde fractal, antes del mar abierto, del muro, del hielo o del canal. Un aviso explica por qué no se pasa. En la costa, antes está la **línea del tiburón** (v0.11.4): mar adentro de ella, el tiburón muerde y el jugador despierta en la playa con secuelas. |
| **El agua baja** | Ver [AGUA.md](AGUA.md). Los ríos nacen donde se junta el agua (el deshielo del glaciar y las lluvias), bajan por la cota más baja, se ramifican como raíces y terminan en el canal del bosque, en el mar o en el cañón del desierto. Cada lago llena una depresión hasta su punto de desborde, y de ahí sale su río. Donde el agua cae sin pendiente, una cascada. Hay un lago siempre cerca del campamento; en el desierto no nace ningún río y solo tiene oasis. |
| **Cada región, su gente y sus fieras** | **Gente:** un reino vecino por región, con su capital amurallada y tres aldeas al estilo de la región. **Fieras:** guaridas de las especies de la región. La fauna que aparece es la del hábitat de la región. |
| **Tribus nómadas** | Tres o cuatro por región (16 por mundo), con las tres actitudes en cada una: **rivales**, que salen al paso con jinetes o bandidos (de nuevo si te alejas 600 m y vuelves); **neutrales**, que observan; y **amigables**, que marcan en el mapa una estructura cercana que no viste. Sus campamentos de yurtas llevan un estandarte del color de su actitud: rojo, crudo o azul. |
| **Estructuras** | Unas 78 por mundo, según la región (de ellas, veintiséis fortalezas derruidas, en todas las regiones, y seis ciudades enterradas, en el desierto; v0.14.7: eran catorce y dos). Al verlas quedan en el mapa. Las ruinas son kurganes, balbales, piedras de ciervos, fortalezas derruidas, ciudades enterradas, asentamientos antiguos y petroglifos. En uso están los caravasares, torres de vigía, ovoos, pozos y embarcaderos. Reparto por región: estepa (kurganes, balbales, piedras de ciervos, ovoos, pozos, caravasar); bosque (fortalezas, torres, petroglifos); altiplano (ovoos, piedras de ciervos, petroglifos); costa (embarcaderos, túmulos); desierto (ciudades enterradas, caravasares, pozos); fortalezas derruidas en todas (de cuatro a siete por región). |
| **Reinos** | Estepa: **Kanato de Hierro** (al que la tribu rinde tributo). Bosque: **Principado de los Pinos Negros**. Altiplano: **Señorío del Glaciar**. Costa: **Jarlazgo de la Costa Helada**. Desierto: **Reino de los Oasis**. |

![La v0.17.0](mundo/v0.17.png)

*La v0.17.0: el arrecife con su pasto marino y sus algas, y el mar hondo · la transición de la estepa al bosque, en
manchas · la de la estepa al desierto, seca · la frontera del bosque con el desierto, con los árboles secos y muertos
(`--ir arrecife`, `linde-bosque`, `linde-desierto` y `bosque-seco`).*

## Lo que cambia con cada semilla

- **El borde:** el contorno fractal de la tierra.
- **Fronteras entre regiones:** el radio de la estepa varía con ruido y las fronteras entre cuadrantes se tuercen. Ninguna región sale de su cuadrante.
- **Ríos y lagos** (v0.11.0): salen del relieve de cada semilla (la hidrología, [AGUA.md](AGUA.md)).
  - Unos 130 a 180 tramos: trenzados del deshielo en el altiplano y la costa, de meandros en la estepa,
    tributarios en el bosque y arroyos de 2 a 3,5 m en todas partes.
  - 13 a 22 cascadas.
  - 25 a 30 lagos en las depresiones (con su río de salida), más 3 a 4 oasis en el desierto. Su forma, el
    largo de onda de los meandros y por dónde baja cada río cambian con la semilla.
- **Montañas:** dónde se levantan los macizos y cuánto miden.
  - En el altiplano, 8 a 12, con cumbres que llegan a las nubes.
  - En la costa, 5 a 8.
  - En el bosque, 4 a 6.
  - En la estepa, 2 a 3 lomas.
- **Pueblos y guaridas:** dónde caen, siempre dentro de su región, en seco y en llano.
  - Los pueblos quedan separados entre sí y lejos del campamento.
  - Las guaridas quedan lejos de los pueblos.
- **Nombres de los pueblos:** se arman con sílabas de cada región, sin repetirse.
- **Tribus y estructuras:** dónde caen y qué actitud tiene cada tribu (siempre de las tres en cada región).
- **Nada en el agua** (v0.10.1, `world_footprint_dry` y `settle_all` en `src/sim/world.c`): ningún pueblo, tribu, estructura o guarida queda sobre un lago o dentro de él, con su orilla; tampoco sobre un río, el canal o el mar (el embarcadero sí da al mar). Se mira toda su huella: la capital con su muralla (50 m de radio), la aldea con sus casas (24 m), el corro de la tribu (20 m), la estructura (18 m) y la guarida (8 m), también con la crecida de la primavera.
  - Los pueblos y las tribus, además, quedan por debajo de la nieve de todo el año: la línea de nieve del verano, 40 m sobre el llano del campamento, menos 4 m (no más ciudades sobre el glaciar del altiplano).
  - Lo que no cumple se corre al lugar válido más cercano (con las mismas reglas de su región y distancias), al final de la generación y sin tocar el azar: el resto del mundo y los nombres quedan iguales. En cada semilla se mueven unas 7 a 11 cosas de unas 127, de 20 a 340 m.

## El suelo, el horizonte y el cielo

- **Texturas del suelo** (`src/world/terrain.c`): un atlas low-res de 4×4 celdas de 32 px, `assets/terrain/texturas.png`. Cada celda cubre 8 m de suelo. Están inspiradas en fotos de la estepa y del Altai:
  - matas y pasto alto de la estepa;
  - suelo del bosque, tundra del altiplano y musgo de la costa;
  - arena con ondas, estratos, grava de los ríos trenzados, nieve de glaciar, roca, barro cuarteado de las orillas y muro de hielo.

  La celda lleva luces y sombras en grises; la región y la estación ponen el color. En las paredes la textura va de pie y sin estirarse (v0.14.2, `push_tri`): cada triángulo empinado se corta en franjas horizontales de 8 m, cada una con su pedazo de la celda y su color por la altura (los estratos del muro del cañón y las capas del muro de hielo, `strata_band` e `ice_band`); lo ancho sigue el eje de la pared que no mira (antes, una celda de 8 m se estiraba sobre todo el muro y se corría de costado: se veía en bloques y rayas). Cada celda es un grafo de nodos (`arte/fuentes/texturas/terreno.json`, a la manera de Material Maker, v0.18.6): un mapa de alturas (matas, cantos, ondas de arena, grietas) que se ilumina desde arriba a la izquierda, así el brillo sigue a la altura y el shader, que mezcla dos texturas por su brillo, deja la piedra sobre la junta. El atlas se rehace con `.venv/bin/python tools/assets/nodos.py terreno` (también la guía con los nombres); `nodos.py ver <nombre> <png>` muestra una sola, repetida.
- **El color y el shader del suelo** (paso 1 de `docs/PLAN_MOTOR_PRESTADO.md`, con las ideas de Terrain3D):
  - **El color va por vértice** (`paint_chunk`). Cada vértice de la rejilla lleva el color medio de los triángulos de suelo que lo tocan, también los del chunk vecino (`Chunk.grid_at` guarda una vuelta de celdas alrededor), por una variación grande de ±6 % en manchas de unos 80 m. Así el color no salta de celda en celda (el damero de 2 m); la luz sigue siendo la de cada cara: el facetado. Las paredes, las rocas y las matas conservan el color de cada triángulo.
  - **El shader del suelo** (GLSL 330 y ES 100) hace tres cosas:
    - **La mezcla por alturas:** cerca del borde con un vecino de otra textura, gana en cada píxel la de más relieve (el brillo del texel). La frontera queda dentada al píxel, sin la línea recta del triángulo; en el borde, los dos lados pesan lo mismo, así que no hay costura, tampoco entre chunks.
    - **Sin repetición:** cada textura se toma dos veces, la de siempre y otra girada un cuarto de vuelta, a 3/4 y corrida. En cada píxel gana la de más relieve más una mancha de unos 40 m, así que el patrón de 8 m se pierde. Las texturas con dirección (las ondas de la arena, los estratos, el muro de hielo, los seracs) no se giran.
    - **Al píxel:** cada texel se toma al centro de su píxel del atlas, nítido y sin tomar la celda vecina.

    Las paredes, las rocas y las matas usan su celda tal cual, como antes. El brillo de cada textura (`g_tex_boost`) lo pone el shader para cada una.
  - **Sin shader** (OpenGL 1.1 o 2.1, si no compila, o con `--sin-shader`): cada triángulo con su celda del atlas, como antes, y el color por vértice igual.
- **Rocas y matas:** se generan por chunk, siempre iguales en cada sitio.
  - **Lo que se recoge junto a los campamentos** (v0.14.1): las rocas que se rompen, el pedernal, el montón de piedras, el barro, la leña, el caldero, el odre y el arrecife de coral de los lagos tienen su modelo de voxeles (`tools/voxeles/estructuras.py`, de las fotos de referencia del usuario); el cofre espera un modelo animado (se abre y se cierra).
  - **Rocas facetadas:** pedreros en el altiplano y la costa, cantos rojizos en el desierto, con nieve encima en invierno.
  - **Matas y arbustos:** en la estepa (más junto al agua, y en manchas: tupidas en unas, ralas entre ellas; v0.14.7), sotobosque y saxaul; nunca en el glaciar.
  - **Bosquecillos de la estepa** (v0.14.7, `steppe_grove` en `src/world/terrain.c`): manchas de pinos cada unos 90 m, en uno de cada doce lugares de la llanura; además, algún árbol suelto.
  - **Flores** de la estepa en primavera.
  - **Bosque** más tupido y sotos junto a ríos y oasis.
- **Paisajes de las fotos de referencia**: cada región tiene sus rasgos, sembrados por chunk y siempre iguales en el mismo sitio.
  - **Fiordos:**
    - playas anchas de **arena volcánica negra** que alternan por ruido con costas que caen al mar;
    - **roqueríos de columnas de basalto** en la orilla y las rompientes, y **farallones** en el mar con gorro de hierba;
    - **espuma** que sigue la orilla, porque su opacidad sale de la profundidad del agua en cada esquina.
  - **Ríos** (meandros, tributarios, arroyos):
    - el cauce y la orilla baja son un **lecho de cantos rodados** claros que el agua lava; allí no crecen pasto, matas ni árboles;
    - **cantos** grandes en el agua y en la orilla, y **rápidos blancos** donde el agua es baja.
  - **Desierto** (v0.14.2, de las fotos de referencia del usuario: los badlands, el arco de AlUla y las torres del Sahara):
    - **farallones de arenisca** en el cañón al pie del muro: dos o tres torres juntas, color óxido, con estrías que bajan, alguna capa blanda metida, grietas, el barniz del desierto en las caras y una cueva al pie;
    - **hongos de arenisca:** un pie angosto que el viento come y un sombrero de roca dura;
    - **arcos naturales** de arenisca, con un ojo grande y uno chico;
    - formaciones de **creta blanca** redondeadas por el viento, con vetas;
    - **cantos de arenisca** en bloques (antes, discos chatos).
  - **Altiplano:**
    - al pie del frente del glaciar, **bloques de hielo caídos**: inclinados, el tope en bisel, blancos y celestes, con grietas de azul hondo;
    - el muro lleva textura de seracs: columnas, grietas azules y las capas del hielo;
    - hay **témpanos** en los lagos de deshielo.

  Las formaciones son modelos de voxeles (`voxs_draw_feature`, 4 variantes de cada una; `--formaciones desierto|hielo|costa` las muestra). La arena, el hielo, la creta y la arenisca van casi sin tono de celda a celda (`VoxGrid.tone`): las capas y las grietas los dibujan. El suelo usa tres celdas del atlas: arena volcánica, cantos rodados y seracs.

  ![Paisajes](mundo/paisajes.png)

  *Farallones y basalto en los fiordos, roquerío con espuma, arroyo con cantos y rápidos · cañón con farallones en estratos, torre de arenisca y creta, frente de seracs (hasta la v0.14.1).*

  ![Los muros y las formaciones](mundo/muros.png)

  *v0.14.2: el muro del cañón de cerca (`--ir muro`) y entero (`--ir panorama-muro`), con sus estratos; el frente del glaciar, en columnas, con los bloques caídos al pie (`--ir hielo`); las formaciones de arenisca y la creta (`--formaciones desierto`).*
- **Agua:**
  - es una malla continua sobre la rejilla del suelo (2 m) con el nivel en cada vértice: los ríos bajan en pendiente como un torrente, sin escalones;
  - un vértice seco toma el nivel de sus vecinos con agua, así el borde se mete bajo la orilla y no quedan huecos;
  - lleva una textura de ondas (`assets/terrain/agua.png`) teñida con el color de cada agua;
  - cambia con la estación (v0.11.1, [AGUA.md](AGUA.md)): los cauces secos no tienen agua, y el hielo que aguanta va en su propia malla, con la textura de placas y grietas (`assets/terrain/hielo.png`). Las mallas se rehacen cuando la estación cambia lo suficiente;
  - se mueve con su shader (v0.11.3, [AGUA.md](AGUA.md) fase 4): el vaivén de los lagos, la corriente de los ríos por su cauce, las olas del mar que suben y se retiran en la costa, la espuma de las orillas, las rocas, los rápidos y de quien está en el agua (`assets/terrain/espuma.png`), y la cortina de las cascadas que baja, con su bruma.
- **Vegetación** (`src/world/vegetation.c`, reglas en `src/sim/flora.c`; v0.9.2):
  - pasto, stipa (con sus plumas plateadas en verano), flores de primavera, helechos y juncos alrededor del jugador, por celdas de 2 m como el suelo y sobre su facetado;
  - del color del suelo de su región y su estación; crecen, se secan de pie, el invierno las aplasta y la nieve las tapa donde cubre el suelo (asoman la stipa y los juncos secos);
  - el viento las mece en olas que cruzan el pasto; al pasar se apartan;
  - una ventana de 100 m que sigue al jugador; se dibujan hasta 48 m (24 m en Android), con menos hojas a lo lejos y, desde 24 m (8 m en Android), menos matas pero más anchas (v0.14.7);
  - hasta cuatro matas por m² (v0.14.7; en la v0.14.1, tres): en la estepa, unas 3,4 por m² (el pasto, la stipa, las flores y las hierbas aromáticas; eran 2,5); en el bosque, el pasto entre los helechos, tres veces más tupido que antes;
  - las **hierbas aromáticas** de la estepa (v0.14.1, `FLORA_HERB`): el ajenjo, el tomillo y la salvia, de hojas grises; con las plumas de la stipa echan sus espigas moradas (y algún ajenjo amarillo); se secan, pero el invierno no las tumba del todo;
  - **el fondo del mar** (v0.17.0, `FLORA_SEAGRASS` y `FLORA_KELP`): sobre el arrecife, el pasto marino en praderas
    (de 0,4 a 4,5 m de hondo, en la arena) y las algas en bosques (de 1,2 a 7 m), en manchas; nunca asoman del agua,
    las mece la resaca (no el viento) y no las tapa la nieve;
  - **la transición al desierto, seca** (v0.17.0, `flora_arid`): desde que el desierto pesa 0,03 hasta que pesa 0,15,
    lejos del agua, el pasto, la stipa, las hierbas, las matas y el suelo quedan pajizos todo el año, sin flores ni
    helechos (junto al agua, los oasis y los sotos siguen verdes);
  - **las matas sueltas del inventario** (v0.14.1, `vegetation_draw_prop`): la hierba alta del escondite (stipa con sus plumas y pasto, de 1 m), las hierbas curativas (salvia, menta y tomillo, en flor mientras están verdes) y el arbusto, con las mismas hojas: se mecen con el viento y toman el color de la estación.
- **Árboles** (v0.10.3, más que antes): densidad 0,85 en el bosque, 0,20 en los fiordos, 0,10 en las faldas del altiplano y hasta 0,36 junto al agua en la estepa; 160 alrededor del campamento inicial (fuera de sus 30 m).
  - **De voxeles** (v0.14.1, `src/world/trees.c`): el pino, el sauce y el arce del inventario (`mapa.vegetacion.*`), del 60 al 100 % de su alto y girados al azar. Junto a los lagos y los ríos (no el mar), sauces: sobre todo en el bosque y la costa, menos en la estepa y el desierto, pocos en el altiplano. En el bosque, uno de cada seis es un arce (de cada diez casillas, tres le tocan al arce y la mitad de esas queda vacía, en damero). Los demás, pinos; los del campamento inicial, también. Los de copa ancha (el sauce y el arce), en una casilla de cada dos (`flora_tree_kind`).
  - **Las estaciones** (`flora_tree_season`): en otoño el arce se pone rojo y naranja, y suelta hojas que caen con
    vaivén y las lleva el viento (`terrain_shedding_trees` y `fxg_leaves`, `src/game/fx_game.c`); al caer la hoja (y hasta que reverdece) queda pelado, con el tronco y las ramas; con nieve, el pino lleva nieve sobre cada piso de ramas. El sauce es perenne (v0.15.1): como el pino, conserva la hoja todo el año y se nieva. Al pie del glaciar, nevados todo el año.
  - **En la transición al desierto** (v0.17.0, `flora_tree_state`): secos (la copa parda y rala) o muertos (el tronco y las ramas), todo el año; casi la mitad, muertos. Junto al agua, verdes.
  - **El detalle:** de cerca (34 m; en Android, 16), el modelo tal cual; a media distancia (72 m; en Android, 40), con celdas del doble; más lejos, del cuádruple (`vox_downsample`). Solo los que caen delante de la cámara; en Android, hasta 85 m. La copa que tapa al personaje, entre él y la cámara lejana, no se dibuja.
  - **Quemados:** los del campamento inicial, en un incendio, se oscurecen; calcinados, queda el tronco negro.

  ![Vegetación](mundo/vegetacion.png)

  *Al galope por la estepa en verano · la estepa en otoño · el cañón de un río en verano · tallos secos en la nieve.*
- **Estructuras de voxeles, resolución:** cada modelo se refina al doble (`vox_refine`: cada celda en 2×2×2, esquinas salientes gastadas y rincones rellenos) y lleva tono por celda, piedra a piedra y tabla a tabla. Las murallas de las capitales, los fuertes y las fortalezas derruidas son de piezas, sin vóxeles (abajo, «Las murallas»).
- **Horizonte lejano:** una malla gruesa, de una celda por chunk, que llega a ~2,4 km bajo los chunks cargados. Deja un hueco donde están los chunks. Así se ven a lo lejos las montañas, los muros, el hielo y el mar. Lo lejano se pierde en una bruma del color del horizonte. Los muros del cañón y del hielo llevan una textura de rampa (v0.14.2, `far_ramp`): cada píxel toma la franja de su altura, así de lejos se ven los mismos estratos que de cerca y no un biombo de triángulos de un color.
- **Cielo** (`src/world/sky.c`):
  - un degradado del cenit al horizonte;
  - el **sol** sale por el este, pasa por el sur a mediodía y se pone por el oeste, con un resplandor cálido cuando está bajo;
  - la **luna** recorre el mismo arco, retrasada según su fase (una luna cada 14 días: nueva junto al sol, llena opuesta);
  - las **estrellas** giran alrededor del polo norte.
- **Nubes de voxeles** (`src/world/clouds.c`, `src/sim/voxel.c`), al modo de Nubis (Guerrilla, *Horizon*):
  - una capa a altura fija, 80 m sobre el llano del campamento; el viento la arrastra y la cobertura sale del clima;
  - las nubes van en **frentes** (`cell_front`, con FastNoise Lite): bandas torcidas de un par de kilómetros que viajan
    con el viento; en el frente hay más nubes, y más grandes, y entre dos frentes el cielo queda limpio. La cobertura
    del clima es la media: los frentes no agregan nubes, las juntan;
  - cada nube es una rejilla de voxeles de 8 m. La densidad sale de un **perfil dimensional** (gradiente de abajo, de arriba y del borde) erosionado por ruido 3D: `densidad = saturar(ruido − (1 − perfil))`;
  - la luz de cada voxel se hornea en su color:
    - **directa:** transmitancia de Beer-Lambert, marchando por la rejilla hacia el sol, con un toque de polvo en el borde;
    - **ambiente:** entra por arriba y por los bordes;
    - se vuelve a iluminar cuando el sol se mueve unos 8°;
  - tipos: cúmulos, estratos, cielo cubierto y nubarrones de tormenta (3 plantillas de cada uno); las cumbres altas llevan un **gorro** en anillo;
  - lejos (más de 950 m), cada nube pasa a carteles pixelados del atlas `assets/sky/nubes.png`, sacado de fotos con `tools/assets/nubes.py`;
  - con la cámara dentro de una nube (según la densidad de sus voxeles), la vista se cubre de niebla.
- **Estructuras de voxeles** (`src/world/voxstruct.c`): cada estructura del mundo y cada casa son un modelo de voxeles de 0,25 a 0,5 m.
  - **Malla:** solo las caras expuestas, como en la representación por voxeles de nubes de puntos, con oclusión ambiental por vértice y sombreado por cara.
  - **Ruinas** (v0.10.2): la fortaleza derruida (ahora de piezas: abajo, «Las murallas») y la ciudad enterrada salen del kit de edificios, con la muralla de su región o las casas de ladrillo de adobe del desierto. Las fortalezas (v0.14.2): las grandes, con el torreón del homenaje de tres pisos y torres en ruinas de uno a tres pisos en las esquinas; las chicas, una torre sola con un pedazo de muralla (ver [ARQUITECTURA_EDAD_DEL_HIERRO.md](ARQUITECTURA_EDAD_DEL_HIERRO.md)). Las nueve de más se agregan al final de los sitios, con su propio azar, y después otras doce fortalezas y cuatro ciudades enterradas (v0.14.7, `place_more_ruins`): las partidas viejas valen (los sitios vistos pasan de 64: los de después, en `seen_sites_hi`). Después pasa el tiempo: cada columna pierde lo de arriba hasta una altura que da el ruido (lo alto cae primero y nada queda en el aire), lo caído se amontona al pie y crece el pasto, el musgo o la arena. Cada ruina es una de cuatro variantes, según donde esté.
  - **Asentamientos antiguos** (v0.14.0): los vestigios de un pueblo de otros tiempos, como en las excavaciones (Ras Ibn Hani, Elefantina). La planta (`src/sim/ancient.c`, de una semilla) es un palacio de cuartos alrededor de su patio y de tres a seis casas de dos a cinco cuartos, separadas por calles, en un cuadrado de 44 m. Los muros son de ladrillo sobre zócalo de piedra, y el tiempo dejó poco: casi todos a ras del suelo, con brechas y puertas, y de dos a cuatro tramos de pie (el muro en ruinas del inventario). De uno a tres por región (tres en la estepa, dos en el desierto y el altiplano, uno en el bosque y los fiordos), en un llano; se agregan después de los demás sitios, así que las partidas viejas valen. `--ir asentamiento`.
  - **Color por región:** arenisca en el desierto, liquen en el bosque y la costa.
  - **El ladrillo** (v0.14.2, `M_BRICK`): el mallador lo traba (`VoxGrid.brick`): cada ladrillo, dos celdas de un tono; cada hilada, corrida media pieza; la junta, más oscura abajo y al principio de cada ladrillo. De adobe en el desierto, cocido en lo demás. Lo llevan la ciudad enterrada, las fortalezas del desierto y los asentamientos antiguos.
  - **Los edificios de las ciudades, las aldeas y las tribus** salen del kit de la edad del hierro (`src/sim/buildkit.c`, v0.10.0): la yurta y la carreta-casa en la estepa (rehecha en la v0.14.1: la casilla de fieltro sobre la plataforma, la plataforma sobre los ejes y cuatro o seis ruedas de rayos de 1,25 m por fuera, sin tocarse), la casa de postes y paja en el bosque, la de piedra y adobe en el altiplano, la casa larga de turba en los fiordos y la de adobe con patio en el desierto; cada tipo y región con cuatro variantes (dos chicas, dos grandes), el palacio, los talleres, los graneros y el templo del fuego. De cerca (menos de 32 m), refinados; de lejos, simples. Ver [ARQUITECTURA_EDAD_DEL_HIERRO.md](ARQUITECTURA_EDAD_DEL_HIERRO.md). La muralla de las capitales (v0.10.2), con la puerta acodada y su antemuro, ya no sale del kit: es de piezas, muros y torres (abajo, «Las murallas»). En las ciudades y en las aldeas, cada edificio de una cultura que ya tiene su modelo va con él en lugar del kit (abajo, «Las ciudadelas»: los edificios, modelos).
  - **Claro:** alrededor de las estructuras y los campamentos no crecen árboles ni rocas.
- **Barrancos del altiplano:** son permafrost; sus paredes son hielo (seracs) todo el año. Un lago o un río no flota sobre un cañón: donde el suelo cae muy por debajo de su nivel, manda el agua de abajo.
- **Fogatas y hogueras** (`src/world/hearth.c`), a partir de fotos de fogatas reales:
  - corro de cantos grises de tamaños distintos, algunos tiznados, sobre ceniza y tierra quemada;
  - leños en tipi con la corteza abajo y la punta carbonizada, y dos troncos cruzados en el lecho;
  - brasas que laten y lenguas de llama en capas: roja por fuera, naranja, amarilla y un corazón casi blanco; tiemblan, se mecen y el viento las inclina;
  - chispas que suben girando, se enfrían (amarillo, naranja, rojo) y se apagan;
  - **humo:** pequeñas bocanadas oscuras que salen sobre las llamas y suben en hilera; el viento las inclina y, al subir, crecen, se aclaran y se desvanecen. De noche se oscurecen con el cielo;
  - la **hoguera** es la misma fogata al doble de tamaño: más piedras, más leños, llamas más altas y una columna de humo más larga. La capital también tiene una;
  - las tribus y las aldeas tienen la suya. Con la lluvia, todas quedan apagadas: sin llamas ni humo.

![Barrancos de permafrost](mundo/permafrost.png)

*Un cañón del altiplano en verano y en invierno: sus paredes son hielo todo el año, y el río corre en el fondo (antes un lago de arriba quedaba flotando sobre el barranco).*

![HUD](mundo/hud.png)

*El HUD: el minimapa (lo explorado muestra su geografía; lo demás, a oscuras), la placa de las constantes, la barra rápida 1-9 y 0 y los cuatro botones de combate (las acciones, en `Tab`). La cámara, cerca: `N` cambia de vista.*

![Cielo](mundo/cielo.png)

*El ocaso al oeste y la luna creciente al este, de noche.*

## El decorado de OpenGameArt

Los 41 modelos del paquete *FREE Remastered Meadows* (EmacEArt, CC0), adaptados a la estética del juego con
`tools/modelos/adaptar_oga.py`, se siembran en la capa 4, la dispersión. Las normas están en `src/sim/decor.c`:
región, agua, pendiente, nieve, tamaño y cuánto se entierra cada uno. La siembra está en `src/world/terrain.c`:
`seed_decor`, al armar cada trozo. Todo sale de la semilla y de la casilla, y cada trozo siembra lo suyo sin
mirar si los vecinos están cargados.

- **Lo natural, por casillas:**
  - crestas de roca de 77 y 112 m, en casillas de 96 m: altiplano y fiordos;
  - rocas, colinas y acantilados, en casillas de 24 m;
  - rocas bajas, árboles y arbustos, en casillas de 12 m.

  Cada casilla da una cosa o nada, con la chance de su modelo por región. Una casilla cede su lugar ante otra de
  una clase mayor que la pisaría y que también puede ir ahí.
- **El suelo bajo toda la huella:**
  - nada en el agua; lo seco, a más de 2 m sobre el agua;
  - los peñascos del pantano y el sauce muerto, solo junto al agua dulce, con un borde en el agua baja;
  - ni en el lecho de un río ni donde llega el glaciar;
  - la pendiente de su norma, y que no flote de un lado. Se entierra un poco.
- **Lo que siempre respeta:**
  - el campamento inicial (150 m) y el borde del mundo;
  - el cañón del desierto y el frente del glaciar (sus formaciones de voxeles);
  - el muro tras el canal;
  - los pueblos con sus campos y sus afueras, las estructuras, los campamentos y las cuevas;
  - los árboles: no pisa ninguno en el núcleo de su huella.
- **Al pie de los árboles del bosque:** hongos, ramas caídas y raíces, cinco por trozo como mucho.
- **Lo hecho por el hombre, solo donde tiene sentido (`decor_layout`):**
  - en las afueras de los pueblos: tramos de cerca a lo largo del borde de los campos, un carro, un banco,
    barriles y tablas;
  - junto a los campamentos de las tribus: un corral, un carro y barriles; desde la v0.22.0, adentro del corro, también
    dos monturas ensilladas y atadas, con sus modelos, de la raza de su región (en el desierto, a veces camellos);
  - alrededor de las ruinas: restos (tablas, una cerca caída, barriles, a veces un carro o un cofre);
  - un puente sobre un arroyo, a menos de 220 m de cada pueblo, fuera de sus campos y de los demás lugares:
    - desde la v0.18.10, el del usuario (`decor_bridge_creek`): el completo, de una pieza, con el arco sobre el cauce y
      sus rampas de piedra en las orillas; en una quebrada, las rampas arriba de cada orilla y los tramos entre ellas
      ([AGUA.md](AGUA.md), «Los puentes y el agua más ancha»);
    - hasta la v0.18.9, el de OpenGameArt (`decor_bridge`, v0.15.0, que el mundo ya no pone): de orilla alta a orilla
      alta, con el tablero en arco, escalado hasta 1,2 y estirado hasta 2,2 para cubrir la luz;
  - un puente largo sobre un río o un trenzado (`decor_bridge_long`, v0.18.10), uno por pueblo, y tres en el canal
    del bosque: las rampas de piedra, los tramos sobre pilas y el arco en el medio, con los modelos del usuario
    ([AGUA.md](AGUA.md), «Los puentes y el agua más ancha»);
  - árboles, rocas, formaciones y el resto del decorado esquivan los puentes (`near_bridge`), y un puente de arroyo que
    quede encima de otro no va;
  - un muelle en la orilla baja de un lago o del mar a menos de 400 m de un pueblo o campamento: la tarima en tierra
    y dos tramos sobre el agua.

El censo del mundo entero (`--censo-decorado`) dice cuántos hay de cada modelo y por qué se descarta cada candidato.
Para mirarlo: `--ir puente` (o `--ir puente-arroyo`), `--ir puente-largo`, `--ir puente-canal`, `--ir muelle` y
`--sin-decorado`, para comparar antes y después.

## El bosque desde arriba

Desde la v0.19.1, seis vistas aéreas del usuario (`arte/fuentes/mundo/bosque`, con su procedencia en `bosque.json`) son la referencia del
bioma del bosque: cómo cambia la densidad de la vegetación, los senderos, los claros de pasto y la forma del agua.

- **Rodales y claros** (`world_forest_open`, en `src/sim/world.c`): lo abierto del bosque, de 0 (un rodal cerrado) a
  1 (un claro). Sale de la semilla y no cambia con la estación:
  - los claros grandes, cada ~240 m, de un ruido suave torcido por otro (no salen redondos) y con un fleco fino que
    deshilacha su borde: los bordes tienen varios metros;
  - la vega de los ríos (de la orilla de cantos a unos cinco anchos del cauce) y la orilla de los lagos, abiertas,
    salvo en los tramos donde el bosque llega hasta el agua.

  En los tres mundos de la prueba (`test_bosque_claros`), un cuarto a un tercio del bosque queda en claros, más de la
  mitad en rodales cerrados, y la vega, abierta en siete de cada diez puntos.
- **Los árboles** (`tree_slot`, en `src/world/terrain.c`): en los rodales, uno en casi todos sus lugares, más grandes
  (las copas se tocan) y pinos casi todos; en los claros, sueltos o en grupitos (`flora_forest_trees`), con más arces
  (`flora_tree_kind_open`). De lejos, el bosque se tiñe de copas solo donde hay rodal.
- **El suelo:** bajo los rodales, las agujas a la sombra (más oscuras); en los claros, el pasto del prado, con su
  textura.
- **Lo bajo** (`flora_density_open`): en el rodal, helechos y poco pasto; en el claro, pasto, flores y hierbas como en
  un prado, con el color del prado y algunas matas y cantos sueltos más.
- **Los senderos** (`world_trail`): las curvas de nivel de dos ruidos torcidos de la semilla, una red que serpentea y
  se cruza cada ~80 m, de un metro y medio de ancho. Están marcados en los claros y la vega, y son tenues bajo los
  rodales. No pasan por el agua, las cuestas ni el lecho de cantos. Se ven como tierra pisada (en invierno, nieve
  pisada), y encima no crece nada: ni pasto ni matas ni árboles. Son locales, como lo demás: cada trozo los calcula
  solo, sin una red guardada. En la prueba (`test_bosque_senderos`), menos del 1 % del bosque es sendero.
- **El agua** (sin mover ríos ni lagos):
  - las playas de cantos de las curvas (`world_river_bank`): del lado de adentro, la playa de grava llega hasta cinco
    anchos del cauce; del lado de afuera, se angosta, y ahí queda la barranca (`river_turn`; `test_bosque_agua`);
  - más cantos en las orillas de los lagos y los ríos del bosque, y bloques grandes alrededor de la poza de cada
    cascada, en seco (`prop_slot`);
  - en invierno, el hielo de los lagos y los ríos con nieve encima, en manchas: asoma el hielo gris donde el viento
    la barrió (`mesh_water`).

## Las murallas

La muralla de cada capital se arma con las piezas del usuario (v0.19.0; `estructura.muralla.*`: sus mallas de
Hunyuan3D, pintadas desde sus imágenes y cortadas con `tools/modelos/murallas.py`), sobre la línea de la ciudadela de
su cultura (`src/sim/army.h`, `city_line_plan`: sus torres, sus tramos, sus puertas y, si lleva, sus antemuros; ver
«Las ciudadelas», abajo). La arma `muralla_capital` (`src/sim/murallas.c`) una sola vez, al cargar el mundo
(`Terrain.muralla`):

- **Por región:** la empalizada sobre su talud en la estepa y en el bosque; el muro de piedra con las cabezas de las
  vigas en el altiplano y los fiordos; el muro de adobe (los dos costados del portón de adobe) en el desierto. Las
  puertas, el portón de madera y piedra o el de adobe; en los fiordos, la torre de la puerta. Las torres de las
  esquinas y las de los antemuros (estas, a tres cuartos) también son modelos: la de adobe en el desierto; la de piedra
  en el altiplano (desde el 24 de diciembre de 2026, la malla mejorada del usuario, `hy3d-model_35`: redonda, en talud
  y con su terraza pareja, el hoyo del medio de su malla rellenado, y el parapeto un poco más fino por adentro); la
  redonda de piedra seca en los fiordos; la de madera sobre su zócalo de piedra en la estepa y el bosque. Nada de
  vóxeles.
- **Las piezas de los fiordos y de la estepa seca** (de las imágenes de Gemini del usuario y sus mallas de Hunyuan3D,
  pintadas y cortadas como las demás; [MODELOS_CIUDADES.md](MODELOS_CIUDADES.md)), como en sus vistas:
  - **la torre redonda**, almenada, con su terraza y su propia puerta (la de su malla) hacia adentro;
  - **el torreón**, redondo y de 12 m, en la torre de la línea de la capital opuesta a su puerta (la de suelo más alto
    de su tramo; `CityLine.keep`), hundido hasta lo más bajo de su planta. Su puerta, con su escalerita, sube a su
    terraza, a 10,6 m; ninguna casa cae encima (`house_free`, en `src/sim/city.c`);
  - **la torre de la puerta**, cuadrada y hueca: sus dos puertas se abren y se pasa por su medio, por el paso de 3 m
    (sus cuerpos chocan a los lados, de abajo arriba; arriba no se camina). Las hojas son las del portón de adobe, que
    caben en su arco. La guardia se para delante de ella, no adentro, y la calzada entra por su paso;
  - **las terrazas de adobe** de los fuertes de la estepa seca: dos atrás, una al lado de la otra, con su escalera ancha
    hacia la puerta. Se sube por ella (de a menos de 0,6 m) a lo de arriba, a 1,9 m; abajo, lo de arriba y las paredes de
    su escalera chocan, y arriba, su borde.
- **Las texturas:** cada pieza lleva su textura horneada (`lowres.py --textura`: 256 px, y 128 en las hojas de las
  puertas), sacada de su malla pintada con su atlas (xatlas): se ven las hiladas de la piedra, las vetas de la madera y
  el revoque del adobe. La luz del sol va horneada en el color de sus vértices, como en las demás estructuras.
- **Alisadas** (`lowres.py --alisar 0.25`, el pedido del usuario del 24 de diciembre de 2026), como los edificios de las
  ciudades: antes de bajarla, la malla se alisa conservando sus aristas (`alisar_aristas`: el filtro bilateral de
  normales). Lo rugoso de menos de 25 cm, como las piedras de un muro o los bultos de las mallas de Hunyuan, se aplana, y
  quedan las esquinas, las almenas, las puertas y los aleros. El relieve que se aplanó queda en la textura: la luz de la
  malla original sobre la de la alisada. La luz de los vértices va por esquina, suave en lo curvo (una torre redonda, un
  techo de pasto) y cortada en las aristas de más de 35°. Siguen sin alisar las hojas de los portones, que son tablas
  finas, y la escalera de madera y la terraza: sus escalones son lo que se camina, y alisada, el primer escalón medido
  de la terraza subía de 0,47 a 0,77 m (más que un paso, `MURALLA_ESCALON`).
- **Cada tramo** entre dos torres se llena con los muros (enteros o cortos) que menos se estiran, y su adarve sigue el
  suelo sin cortarse (`tramo`, desde el 24 de diciembre de 2026: antes cada pieza iba a nivel, al suelo más bajo de su
  huella, y en una ladera quedaban escalonadas, con el adarve cortado):
  - **en rampa:** en cada junta, el adarve va a la altura del suelo (el más bajo a lo ancho del muro), y cada pieza se
    inclina de una junta a la otra (la cizalla de su dibujo: sus caras de pie siguen de pie). Ninguna sube más de 20 %
    (`RAMPA_MAX`): si no, se baja su punta alta, que se entierra en la cuesta; y ninguna flota: se bajan sus juntas
    hasta que su base, a lo largo y a lo ancho, queda bajo el suelo. Junto a un portón, el adarve llega a la altura del
    suyo;
  - **la escalonada** de su cultura (la empalizada, la piedra o el adobe: su adarve sube en escalones de 3,6 a 4,6 m
    en sus 11 a 15 m), donde el suelo de un tramo sube (o baja) lo mismo que ella, con un quiebre a nivel en cada punta
    (o solo en la de arriba, o ninguno, si no caben): el quiebre de la empalizada, un descanso entre postes; el de la
    piedra y el del adobe, un machón, y el del adobe con su torrecita. Si en ningún lugar del tramo el suelo sube como
    ella (le faltaría inclinarse más de un tercio de lo que sube: `ACEPTA`), van los muros en rampa. Como las
    capitales y los fuertes están en lo más llano, es rara: en ocho mundos, tres, todas en los fiordos;
  - **la empalizada de ladera:** el muro de la empalizada que sube 4 % o más, con su adarve que sube hacia lo alto de
    su muro de piedra (enterrado en la cuesta);
  - la escalera del tramo sube al muro más llano cerca de su medio.
- **El hueco de las puertas** es el del portón: 3 m (`CITY_GATE_HALF`, 1,5). Las hojas van aparte: abiertas hacia
  adentro en paz, cerradas en guerra, ardiendo o quemadas.
- **El adarve se camina** (`muralla_adarve`, en `terrain_deck`): a 4,6 m en los muros de piedra y adobe y en los
  portones; a 2,9 m en el tablero de la empalizada. Se sube por las escaleras de madera de su cultura
  (`city_line_stair`): a lo largo del muro, por adentro, con el descanso al borde del adarve (de costado se pasa al
  muro); o, en el bosque, derechas hacia adentro, con el descanso contra el adarve (se pasa de frente; las dos barandas,
  enteras). Arriba no frena la línea de la muralla sino el parapeto de afuera (`muralla_obstaculos`, en
  `terrain_obstacles`); abajo chocan los muros, los cuerpos de los portones y las torres. Parte de la guarnición hace
  guardia en el adarve.
- **Las torres:** su puerta son las hojas de un portón, cerradas y de 2,2 m de alto: las del de adobe en las de adobe
  y de piedra; las del de madera en la de madera, en el vano de su zócalo. Las redondas de los fiordos y el torreón
  tienen la suya, la de su malla. F en la puerta sube a la terraza (o a la plataforma); F junto a la trampilla, baja.
  Los muros llegan hasta su cuerpo (`MurallaForma.cuerpo`, medido a la altura del adarve; en las redondas, su radio),
  sin rendija. Arriba se pisa un cuadrado: en las redondas (y en la de piedra), el que cabe en su terraza.
- **Los fuertes con su guarnición** (`SITE_FORT`, `place_garrison_forts`): dos en la estepa y uno en cada otra región,
  al final de los sitios y con su propio azar (lo de antes queda con sus índices). Su recinto (`muralla_sitio`), chico
  y al estilo de su región (abajo), con el portón adelante, sus escaleras y guardias en el adarve y a la puerta.
- **Las fortalezas derruidas** son el mismo recinto, roto (las chicas, una torre con un pedazo de muro): de los muros,
  unos cayeron y los demás se hunden e inclinan; las torres de madera se pudrieron y de las de piedra o adobe queda
  el muñón. No se caminan ni se suben.

## Las ciudadelas

Las capitales y los fuertes del mundo cambian de forma, de torres, de escaleras y de interior según su cultura y su
región (v0.20.0, `docs/PLAN_CIUDADELAS.md`), como las seis vistas aéreas del usuario (`arte/fuentes/mundo/ciudadelas`,
con su procedencia en `ciudadelas.json`). Cada capital tiene su línea (`CityLine`, `city_line_plan` en
`src/sim/army.c`): las torres en orden alrededor del centro, los tramos rectos entre ellas y en qué tramos van las
puertas. Sale del mundo, siempre igual para la misma semilla: lee el relieve y el agua sin cambiarlos, y queda adentro
de la huella de la capital (`WORLD_FOOT_CAPITAL`: ninguna torre a más de 47 m del centro), así que los lugares no se
mueven. Es convexa: de adentro a adentro se va derecho.

| Región | La ciudadela | Su línea |
|---|---|---|
| La estepa | el anillo de madera con su foso, las yurtas y el fogón (`estepa_anillo.jpg`) | el anillo de siempre: 12 torres a 42 m, cuatro puertas acodadas a 15, 105, 195 y 285 grados |
| El bosque | la empalizada ovalada de troncos (`bosque_empalizada.jpg`) | un óvalo de 10 torres, de 45 × 32 m, con el eje largo a lo largo de la ladera; dos puertas en las puntas del eje corto, sin antemuro |
| El altiplano | la fortaleza de piedra sobre la cresta (`altiplano_cresta.jpg`) | 12 torres que siguen lo alto (el muro va donde el suelo no cae más de 5 m desde el centro), alargada a lo largo del eje alto; una puerta en cada punta, con su antemuro |
| Los fiordos | la fortaleza de piedra en el promontorio (`fiordos_promontorio.jpg`) | 10 torres sobre lo alto, más redonda; una puerta, hacia donde sigue la tierra alta, y el torreón en una de las dos torres del tramo opuesto; en lo más llano de la costa (abajo) |
| El desierto | el doble recinto de adobe junto al oasis (`desierto_doble_recinto.jpg`) | el cuadrado de afuera, de 66 m, con 12 torres (las esquinas y dos junto a cada puerta), dos puertas en lados opuestos y el lado sin puerta hacia el agua más cercana; adentro, otro de 32 m con sus cuatro torres y dos puertas frente a las de afuera |

- **El asedio, con la línea de cada ciudad:** cruzar la muralla, las puertas (abiertas en paz, cerradas en guerra, que
  arden y quedan quemadas), las escalas (un bit por tramo, `City.ladders`), la antorcha, la trepa, la guardia de las
  puertas, la salida de la guarnición y el rodeo de los que caminan (`city_line_route`: un grafo chico con el camino de
  cada puerta, de puerta a puerta por adentro y una vuelta frente a las torres por afuera). Las funciones de antes
  (`city_wall_*`, `city_gate_*`, `city_route`) son las del anillo de la estepa (`city_line_ring`). El recinto de adentro
  del desierto no es la línea del asedio: sus puertas siempre están abiertas.
- **Las escaleras de cada cultura** (`city_line_stair`): en la estepa, una en cada tramo de muro; en el bosque, cuatro
  derechas hacia adentro; en el altiplano, cuatro; en los fiordos, tres; en el desierto, una junto a cada esquina y dos
  en el recinto de adentro.
- **El interior** (`city_layout`, que lee la línea): el palacio en el centro (en el desierto, en el recinto de adentro,
  mirando a su puerta); en la estepa, las casas en anillos y son yurtas, el modelo (`estructura.vivienda.yurta_comun`),
  con su puerta al centro y el fogón en la plaza; en las demás capitales, las casas van sueltas por el recinto (en el
  desierto, en fila entre los dos muros), lejos del muro, de sus escaleras, del palacio y de los barrios, y fuera de los
  caminos del centro a cada puerta. Crecen del centro hacia afuera con la gente. El templo del fuego queda en las
  aldeas (en las ciudadelas, entre sus casas sueltas, no cabe). Los campos y los corrales, afuera, como antes. Desde la
  v0.22.0, en cada corral, sus monturas con sus modelos (`draw_corral`): tres en las capitales (la mitad, caballos de
  guerra; en el desierto, camellos) y dos en las aldeas (la mitad, mulas y burros), quietas o pastando.
- **Los edificios, modelos** (`CITY_MODELS`, `draw_building` en `src/game/city_game.c`): en las capitales y en las
  aldeas, cada tipo de edificio de una cultura que ya tiene su modelo (de las imágenes de Gemini del usuario; ver
  [MODELOS_CIUDADES.md](MODELOS_CIUDADES.md)) va en lugar del kit de vóxeles, con su puerta hacia la calle y hundido
  hasta lo más bajo del suelo bajo sus esquinas (en una ladera se entierra del lado alto). Las casas: la yurta en la
  estepa (también en las aldeas), la cabaña de troncos en el bosque, la casa de piedra con techo de lajas en el
  altiplano y la casa larga de piedra con techo de pasto en los fiordos, cada una un poco más grande o más chica (de 0,92
  a 1,08, siempre igual) para que no salgan todas iguales. Los lotes se trazaron para las casas del kit, y algunos
  modelos son más grandes (la casa larga mide 11 m, y el anillo de una aldea pone una casa cada 9,8 m): cada casa de un
  modelo se achica lo justo para dejar 1 m hasta sus vecinas (`city_fit_houses`, en `src/sim/city.c`), y la que tendría
  que quedar a menos de 0,65 no va: en las aldeas, nunca; en las capitales del bosque, tampoco; en las del altiplano, una
  de cada 25, y en las de los fiordos, una de cada 6 (en seis mundos, con la gente de siempre). En las aldeas, la casa
  larga queda de 7,7 m y la de lajas, de 7,1. La carreta-casa de fieltro va entre las yurtas; el granero
  sobre postes en todas, salvo el desierto; el templo del fuego de piedra en las aldeas del altiplano; el salón del jarl
  y el palacio de adobe con patio, en el medio de su capital (la guardia del palacio, a su puerta); y el cuartel de adobe
  en el desierto. Lo demás sigue siendo del kit hasta que llegue su modelo: la casa de adobe del desierto, los palacios
  de la estepa, el bosque y el altiplano, la fundición y la carpintería, los cuarteles de madera y de piedra, los silos
  y el templo de adobe.
- **El foso** de la estepa y del bosque (`terrain_foso`, en `src/world/terrain.c`): una franja de tierra oscura de 3,5
  a 7,5 m afuera del muro, con su hueco delante de cada puerta (y de su antemuro). Es solo el color del suelo: el
  relieve no se cava.
- **Los fuertes,** chicos y al estilo de su región (`muralla_sitio`): en la estepa seca, el polígono de adobe de ocho
  torres con la puerta entre dos de ellas (`estepa_seca_terrazas.jpg`); en el bosque, el óvalo de empalizada de seis,
  con dos escaleras derechas; en el altiplano y en los fiordos, seis torres de piedra que se quiebran un poco; en el
  desierto, el cuadrado de adobe de siempre. Las fortalezas derruidas, lo mismo, roto.
- **Las capitales y los fuertes, en llano** (`flat_settle`, en `src/sim/world.c`; el pedido del usuario del 24 de
  diciembre de 2026): en una ladera, cada tramo de muralla queda a la altura de su suelo y la muralla sube en escalones,
  con el adarve cortado y huecos al pie. Cada capital va al lugar de menos desnivel bajo su huella (`world_relief`: de
  lo más bajo a lo más alto del suelo, en su centro y en tres anillos de 16 puntos) a menos de 600 m de donde cae
  (`WORLD_FLAT_CAPITAL`), con las demás reglas de los pueblos (`place_ok`) y, a la par, el más cerca (1 m de desnivel
  vale 500 m). Los fuertes con guarnición y las fortalezas derruidas, igual, a menos de 300 m (`WORLD_FLAT_FORT`, con
  su huella de 26 m). Se busca primero cada 40 m (los fuertes, cada 30) con el desnivel a grandes rasgos, y después
  cerca de los cuatro mejores. En ocho mundos de prueba (`test_ciudadelas_en_llano`), las capitales quedan con 2,8 m
  de desnivel como mucho bajo sus 100 m (antes, hasta 17,6) y los fuertes con 1,3 de media y 4,2 como mucho (antes,
  hasta 27). Lo que se siembra después se aparta de ellas con las reglas de siempre. Generar el mundo tarda unos
  0,3 s más. Donde igual queda desnivel, van a ir los tramos para las laderas ([MODELOS_CIUDADES.md](MODELOS_CIUDADES.md),
  sección 6), cuando lleguen sus modelos.
- **La capital de los fiordos, en la costa** (`fjord_cape`, en `src/sim/world.c`): no tierra adentro (las demás
  capitales siguen a más de 500 m del borde). De toda la costa de su región (de 200 a 530 m del borde del mundo: una
  pasada cada ~40 m y otra fina alrededor del mejor), el lugar con la huella en seco (`WORLD_FOOT_CAPITAL`), las demás
  reglas de los pueblos y el mar a 120 m del centro en al menos un cuarto de las direcciones (de 24); de esos, el más
  llano y, a la par, el más cerca de donde cayó. Hasta el 24 de diciembre de 2026 iba sobre un promontorio, como su
  vista (el mar a 90 m en el 40 % de las direcciones), pero la costa de los fiordos es abrupta: tenía de 23 a 34 m de
  desnivel bajo la muralla, y el promontorio más llano, de 11 a 27. El usuario la eligió en la costa y en llano: queda
  con 4 a 8 m (en toda la región, ningún lugar de 100 m tiene menos de 4). Si no hubiera ninguno, queda tierra adentro,
  en lo más llano cerca, como las demás.
- **La calzada de los fiordos:** de su única puerta hacia la tierra, 50 m de losas de piedra con su cordón a cada lado,
  hacia donde el suelo queda más alto (cada 3,5 m, sin entrar al agua). Va pegada al suelo como se dibuja: la capital
  sigue en tierra, así que no hace falta el puente de su vista.
- **La gente de las ciudades y de los fuertes** son los modelos de personajes, como la tropa
  (`src/sim/gente.h`): la gente de la ciudad en la plaza (tres que charlan en ronda y tres que van y vienen), el escriba
  del palacio, los labradores en los campos, la guardia del palacio, de las puertas y del adarve, y la de los fuertes,
  cada uno con la persona y los colores que le tocan por su id y su papel, de la región del lugar, y su clip (quieto,
  caminando al paso, charlando o carpiendo con la azada). La guardia lleva la lanza en la derecha. A más de 75 m (45 en
  Android), unos pocos píxeles, el cuerpo articulado de antes.
- **Lo que falta** espera los modelos del usuario: la lista, con un prompt para cada imagen y lo que ya llegó, en
  [MODELOS_CIUDADES.md](MODELOS_CIUDADES.md) (las escaleras de piedra y de adobe, la rampa sobre el foso, la casa de
  adobe y la del patio, la yurta del jefe, los palacios de la estepa, el bosque y el altiplano, la fundición, el
  cuartel y la carpintería de cada material que falta, los silos, el templo de adobe, las tinajas, el pozo, el aljibe y
  el espantapájaros).

## Los campos

Los campos de afuera de las capitales y las aldeas (`draw_field`, en `src/game/city_game.c`) son la tierra
arada en lomos y surcos que siguen el suelo como se dibuja (la altura de las celdas de 2 m del terreno, guardada una
vez por campo) y lo sembrado en hileras sobre cada lomo, de un cultivo de su región: mijo y trigo en la estepa, trigo y
lino en el bosque, cebada en el altiplano, cebada y lino en los fiordos, trigo y cebada en los oasis del desierto.

- **Con la estación:** brota en la primavera, crece y espiga en el verano (el lino, en flor azul), madura dorado en el
  otoño y desde el quinto día del otoño está segado: el rastrojo y las gavillas paradas en tresnales. En el invierno, la
  tierra desnuda con escarcha. La nieve cae en manchas, como la del pasto.
- **Arrasado:** tierra negra con ceniza y tallos quemados, hasta que se vuelve a sembrar.
- **De cerca y de lejos:** a menos de 30 m (18 en Android), cada mata (tres hojas anchas, más claras en la punta, y
  su espiga, que en la cebada y el mijo cuelga, dobladas por el viento); de lejos, el sembrado como un manto redondo
  sobre cada lomo, con manchas de color.
- **La linde, por región:** la pirca de piedra seca en el altiplano y los fiordos, la cerca de varas en el bosque y la
  acequia con su bordo de barro a lo largo de un costado en el desierto; en la estepa, el campo abierto. En uno de cada
  tres, mientras crece, un espantapájaros.
- **El pasto silvestre** no crece en la tierra arada: cada campo es un claro de la vegetación (un rectángulo,
  `VegClearing`).

Para verlos, `--ir campos` (el primero de la capital de la estepa) o `--ir campos-<región>`.

Para verlas desde arriba, `--ir ciudadela-<región>` (en el camino del centro a la primera puerta) y
`--ir fuerte-<región>` (en el medio del primer fuerte de esa región), con `--dron` y `--camara`.

## Las tierras quemadas

Una por región (`SITE_QUEMADA`, al final de los sitios del mundo: `place_quemadas`, en `src/sim/world.c`): una mancha de
300 a 600 m de ancho (en la estepa, hasta 420), lejos de las capitales, los pueblos, las tribus, las guaridas y el
campamento. Es un campo de batalla que arde para siempre. Todo sale de la semilla y del sitio (`src/sim/quemadas.c`): la
misma mancha, siempre igual.

- **El borde, a manchones** (`world_quemada`, como en las vistas del usuario, `arte/fuentes/mundo/quemadas`): quemada del
  todo hasta 0,7 de su radio menos 30 m; de ahí a 1,3 de su radio, una franja donde lo negro va y viene: lenguas que
  entran en lo sano y entrantes sanos (un ruido de unos 150 m), manchones torcidos de unos 40 m, manchas sueltas afuera e
  islas sin quemar adentro (de 10 a 20 m), con los bordes deshilachados. Alrededor de lo negro, lo chamuscado (de 0 a
  `QUEMADA_SECO`): el pasto seco y la tierra tostada. Pasado su alcance, nada. En el mapa, una mancha oscura con su orla.
- **El suelo:** en lo negro, la tierra negra y la ceniza, con brasas que titilan (cerca de la cámara, de una cuadrícula
  fija); los pedregales (`quemada_pedregal`: manchones de roca gris y tiznada de unos 50 m, con más piedras sueltas); y
  los senderos de tierra pisada (`QuemadaSendero`): el camino que cruza la mancha por la puerta de la muralla de afuera,
  de la fortaleza a pasado su borde, y los que van de la fortaleza al pueblo y al torreón (ninguno pisa una ruina).
- **La vegetación, seca o quemada:** en lo chamuscado, el pasto seco, como el de la transición al desierto
  (`FloraTuft.arid`), y algo más ralo; en lo negro, casi nada y carbonizado (`FloraTuft.quemada`); ni flores ni helechos.
  De los árboles del terreno (`quemada_arbol_terreno`): en lo quemado del todo, ninguno; en el filo de lo negro,
  carbonizados; en lo chamuscado, casi todos secos, sin hojas. Las rocas y las matas, tiznadas.
- **En el medio, la fortaleza derruida de su cultura** (`muralla_sitio`), tiznada, que arde.
- **El fuego, eterno:** catorce grietas de lava en abanico desde la fortaleza, que brillan también de noche, y hasta 56
  focos que no se apagan: en la fortaleza, en las carretas, a lo largo de las grietas y, hasta 20, en el frente que arde
  (en el filo de lo negro, con lo sano a unos pasos), con su humo y su luz de noche. Alrededor de quien está adentro, más
  cuanto más arde (`assets/efectos.tsv`): chispas que saltan del suelo, ceniza encendida que cae del cielo y el humo bajo;
  y el humo deja un velo tenue sobre lo que se ve (`qg_draw_niebla`).
- **Las ruinas,** los módulos del usuario (`estructura.quemada.*`; lo que choca de cada uno, en `src/sim/quemadas.inc`,
  de `tools/modelos/quemadas.py`), afuera del recinto del medio:
  - lo que queda de la muralla de afuera, en un arco: la puerta con su paso, los tramos rotos y una torre en cada punta;
  - el torreón, del otro lado;
  - el pueblo quemado: el cuartel y las casas;
  - varias aldeas y campamentos derruidos (de 4 a 6 grupos de 3 a 4 casas) por toda la mancha;
  - torres de vigía, torres altas y redondas, y tramos de muralla sueltos;
  - los campos (`mapa.quemada.campo_*`): discos de suelo con sus lanzas clavadas o sus muertos, hundidos hasta su suelo.

  Hasta 56 ruinas por mancha (en seis mundos, 44 o más en todas); ni sobre las grietas, ni sobre un sendero, ni en una
  ladera, ni donde empieza a rondar un bruto; lo tirado que caía debajo, se saca.
- **Lo tirado:** los caídos (los dos del usuario, `utileria.restos.*`, de la sangre fresca a lo carbonizado), lanzas
  clavadas en todos los ángulos, escudos, espadas, carretas rotas, estandartes y los troncos caídos del incendio, echados
  y carbonizados, con sus brasas. Además, **soldados caídos** con las cinco mallas de guerreros de la gente
  (`personaje.gente.p48` a `p51` y `p55`, `quemada_soldado_id`), quietos en catorce posturas (`quemada_postura`): los
  cuadros de `morir` mientras cae y queda tendido, `abatido` y `derribado` de rodillas o derrumbados y, desde la v0.27.1,
  las seis tendidas de las referencias del usuario (`yacer_*`; abajo, «Los naufragios»), cada una tres veces más seguida
  que las de antes: dos de cada tres soldados caen en una de ellas. El giro y el tinte los pone cada uno. Son decenas
  por mancha, además de los dos caídos del usuario. Desde la v0.27.0, uno de cada cuatro ya es un esqueleto
  (`quemada_cuerpo_esqueleto`, «Los naufragios»), tendido del todo.
- **Los árboles retorcidos:** los cinco árboles muertos del usuario (`mapa.quemada.*`), los únicos de lo quemado: tantos
  como lo boscosa que es su región (en una mancha de 200 m de radio, unos 100 en el bosque, 76 en los fiordos, 58 en el
  altiplano, 38 en la estepa y 26 en el desierto; hasta 256), en toda ella, también en sus manchones, a 5 m entre sí como
  mínimo, cada uno con su tronco que choca.
- **Quema:** pisar una grieta o un foco quema cada 0,7 s. El jugador nunca muere: antes de quedar con menos del 30 % de
  su vida, se desmaya y despierta al borde de la mancha (moral −3). Los de la tribu pueden morir.
- **Los brutos:** de 2 a 4 por mancha, gigantes de 2,7 m (los seis del usuario, `personaje.bruto.*`, con el esqueleto y
  los clips del cuerpo gigante).
  - Desde la v0.25.0, cada uno con una textura de 256 px como la de la gente (`tools/modelos/brutos.py`, `hornear`): la de
    su malla pintada por Hunyuan3D, con la luz de su imagen (la pintada salía un 20 a 25 % más oscura) y sin el humo de
    los hombros. Hasta la v0.23.0, un color plano por cara.
  - Rondan, persiguen a quien entra y nunca salen de lo quemado: el que va tras alguien que salió se planta en el borde.
  - Mucha vida (400) y golpes lentos y pesados; no huyen, no sangran y no se les gana la espalda.
  - Desde la v0.23.0, cada uno con su arma grande, a dos manos y a ×1,6 de su tamaño (`quemada_bruto_arma`,
    `QUEMADA_BRUTO_ESCALA`): la espada larga, el hacha, la maza o la alabarda. Pegan lo mismo que a puño, pero la
    espada, el hacha y la alabarda cortan, y la maza golpea. La parada no les hace nada: no se tambalean, no se abren
    y no sueltan el arma.
  - Al vencido lo levanta otra vez su rabia a los 10 minutos, si el jugador no está a menos de 60 m de donde empezó.
- **Los animales** las rodean y salen de ellas; los carroñeros (el lobo, el perro salvaje, la hiena y el coyote), con
  hambre, entran a comer de los caídos.

Para verlas: `--ir quemada-<región>` (adentro de su borde, mirando la fortaleza), `quemada-<región>-cerca` (a unos pasos
de ella), `quemada-<región>-bruto` (junto a donde empieza a rondar su primer bruto) y `quemada-<región>-ruina-<n>` (junto
a su ruina n), con `--dron` y `--camara`.

## Los naufragios

Desde la v0.27.0 (`place_wrecks`, al final de `world_generate`, con su propio azar: lo de antes queda igual). Son de 16 a
18 por mundo (`WRECKS_MAX`, 24), en la orilla del agua abierta:
- **el mar:** hasta 8, en la costa, de mar adentro hacia la tierra;
- **el canal del bosque:** hasta 3, en su orilla de adentro (la de afuera es el muro);
- **los lagos:** hasta 3;
- **los ríos:** hasta 4, sin los arroyos.

Un lago o un río es abierto si su agua llega al mar o al canal (`world_river_open`, `world_lake_open`): por la cadena de
sus tramos, de los ríos en que desemboca y del desborde de los lagos a los que llega. El cañón del desierto y el borde
del mundo no.

**Dónde queda cada uno:**
- en seco, a `WORLD_WRECK_DRY` (2,5 m) del agua alta: la orilla de la crecida más alta (`WORLD_WRECK_FLOOD`, 3 m, la de
  `world_footprint_dry`). Así está en seco todo el año, y en la estación seca el agua se retira de él;
- donde se llega (`world_clamp`), en llano y sin nieve de todo el año;
- lejos de todo: 300 m del campamento, 150 de los pueblos, 100 de las tribus, 80 de los lugares (de lo quemado, su
  alcance más 60), 50 de las cuevas y las guaridas, 60 de los muelles del canal y 450 de otro naufragio
  (`WORLD_WRECK_APART`);
- de lado a la orilla (hasta 25 grados), apoyado en su pendiente y un poco hundido en la arena (`src/game/naufragios_game.c`).

**La pieza** es una de las cuatro mallas del usuario, pintadas desde su imagen (`arte/fuentes/naufragios`;
`utileria.naufragio.*`): el casco partido con su roda, un tramo de casco con sus bancos, el pecio aplastado con su carga
o la pila de ánforas. En el mar van más las naves grandes; en el canal, los lagos y los ríos, las chicas. El casco y el
pecio llevan a veces su pila de ánforas a un extremo, del lado de la tierra.

**Lo que hay en cada uno** sale de su azar (`Wreck.seed`, `src/sim/naufragios.c`):
- **Sus esqueletos** (`naufragio_restos`): de 0 a 3, a 3 a 5,5 m de la pieza, del lado de la tierra y en seco. Uno de
  cada diez naufragios no tiene ninguno, y uno de cada cinco tiene los tres. En uno de cada tres, el primero yace sobre
  las tablas de la nave (`utileria.restos.esqueleto_tablas`, la malla del usuario).
- **Su botín** (`naufragio_botin`), que se toma con F y queda en la partida (`GameActions.naufragios`):
  - la plata: de 12 a 40 en el mar, de 6 a 20 en lo demás;
  - en el pecio, los lingotes de cobre de su carga (de 2 a 5, `utileria.material.lingote_cobre`, desde la v0.27.1); en
    los demás, a veces lingotes de cobre, estaño o bronce;
  - a veces una gema del agua: perlas o coral en el mar, ámbar en lo demás;
  - a veces una joya: el anillo, el brazalete, el collar o los aretes, de bronce, de plata o, una de cada ocho, de oro;
  - si hay muertos, a veces el casco y el sable de bronce de uno de ellos.

  Las armas y armaduras salen gastadas por el agua y la sal (al 60 %), y lo que no cabe queda en una bolsa a los pies.

El jugador que pasa a `NG_DESCUBRE` (45 m) de uno lo marca en su mapa (M).

**El esqueleto** (`personaje.restos.esqueleto`) es la malla del usuario: un guerrero con casco, coraza y grebas de
bronce, pintado desde su imagen. Lleva el esqueleto del cuerpo común, a su medida (`tools/modelos/brutos.py`, como los
brutos con el del gigante), y sus clips (`src/world/props.c`, `person_class`).

**Las posturas de los caídos** (desde la v0.27.1) salen de las ocho referencias del usuario (`arte/fuentes/restos`):
`tools/modelos/posturas.py` las hace clips quietos del cuerpo común y del de la mujer (`yacer_*`, en
[ANIMACIONES.md](ANIMACIONES.md)), ya apoyados en el suelo:
- seis tendidas: boca arriba con los brazos abiertos, con una rodilla levantada, con un brazo sobre la cabeza, boca abajo
  con los brazos abiertos, estirándose boca abajo como quien se arrastraba, y de costado, encogido;
- dos sentadas contra algo: recostado, con las piernas estiradas (`yacer_sentado`), y encogido, con las rodillas
  recogidas (`yacer_encogido`).

La de la referencia caída sobre un madero queda para más adelante: pide algo de medio metro donde apoyarse.

El esqueleto yace en una de las siete posturas de los restos (`restos_postura`): las seis tendidas y la del final de
`morir`, boca abajo. Las demás posturas de los caídos, a media caída o de rodillas, no son de un esqueleto. Las sentadas
van solo donde hay en qué apoyarse (`restos_sentada`): el preso de una celda y el sentado contra la pared de una cueva.

**Los restos en otros lugares:**
- **Las ruinas** (`restos_en_sitio`), en seco y sin nada encima:
  - la fortaleza derruida, de 3 a 6: en el patio y al pie de los muros, por fuera, donde no hay piezas
    (`muralla_obstaculos`, `muralla_adarve`);
  - la ciudad enterrada, de 2 a 4: afuera, porque la arena tapa sus calles;
  - el kurgan, 1 o 2: afuera del anillo de piedras;
  - el asentamiento antiguo, de 2 a 4: en sus cuartos, su patio y sus calles, a más de metro y medio de los muros de
    su planta (`ancient_plan`, con la misma variante que el dibujo: `bk_site_variant`).
- **Las tierras quemadas:** uno de cada cuatro soldados caídos (`quemada_cuerpo_esqueleto`).
- **Las cuevas** (desde la v0.27.1; el detalle, en [PLAN_CUEVAS_GRANDES.md](PLAN_CUEVAS_GRANDES.md), «Los esqueletos»):
  de uno a tres en el suelo de las abandonadas, el primero junto a lo que cayó del agujero de la bóveda, y en la mitad de
  ellas, uno más sentado contra la pared de una sala, con las piernas estiradas; a veces uno en las guaridas de las
  fieras; y el preso que murió en una celda vacía, sentado y encogido contra el muro, detrás de los barrotes.

**La vegetación los tapa, a propósito.** Los esqueletos, las tablas y las ánforas quedan sobre el suelo, y la hierba de su
celda crece alrededor como en cualquier otro lado (la capa 4 no sabe de ellos): en verano, el pasto alto y la stipa
tapan a veces a los tendidos, y en invierno, con la hierba baja o la nieve, se los ve desde lejos. Es lo que pasa con los
restos de verdad, y le da al mundo su realismo: hay que acercarse para encontrarlos.

Para verlos:
- `--ir naufragio`: el más cercano al campamento;
- `--ir naufragio-<n>`: el n de `World.wrecks`;
- `--ir naufragio-mar`, `-canal`, `-lago` o `-rio`: el más cercano de esa orilla;
- con `-cerca` al final, a 4 m en vez de 9;
- `--ir restos-fortaleza`, `restos-kurgan`, `restos-ciudad` o `restos-asentamiento`: a unos pasos del primer esqueleto
  de esa ruina.
- `--cueva abandonada:esqueleto` (o `animal:esqueleto`): ante el primer esqueleto del suelo de esa clase de cueva;
- `--cueva abandonada:esqueleto_celda` (o `forajidos:`, `tribu:`, `imperio:`): ante la primera celda con su preso
  muerto;
- `--cueva abandonada:esqueleto_sentado`: ante el sentado contra la pared, en la abandonada más cercana que lo tiene;
- `--ir quemada-<región>-caidos`: a unos pasos del soldado caído con más caídos alrededor (una refriega), mirándolo.

## Las colisiones

Sin física: círculos, cápsulas y cajas en el suelo. El jugador (y su montura) chocan con ellos; la tropa, la escolta y
los enemigos a pie **los rodean** con un camino (paso 6, `src/sim/nav.c` y `src/game/nav_game.c`: las mismas formas en
una grilla de 1 m, con A*) y se esquivan entre ellos. Cada cuadro mira los nueve trozos de alrededor. Desde el paso 4 de
`docs/PLAN_MOTOR_PRESTADO.md`, el jugador **barre y desliza**
(`src/sim/sweep.c`, la idea del CharacterVirtual de JoltPhysics):
- el paso no atraviesa nada, aunque vaya al galope (un metro por cuadro);
- al tocar algo, sigue a lo largo (hasta 3 rebotes por cuadro);
- de frente contra algo redondo, lo rodea; de frente contra una pared, se queda;
- si aparece metido en algo, sale por el lado más corto.

- **Lo que está en el suelo** (`terrain_obstacles`, `src/world/terrain.c`):
  - el tronco de los árboles;
  - las rocas de 60 cm o más (cada trozo anota las suyas al armarse);
  - el decorado que choca (`decor_collider`, `src/sim/decor.h`): un círculo para el tronco de los árboles, dos postes
    para el portal y el marco, y una cápsula a lo largo para lo demás (rocas, colinas, cercas, carros, bancos,
    barriles, cofres).

  Lo que no pasa de las rodillas (45 cm) se pisa: los hongos, las ramas, las raíces, las tablas y la cerca caída.
- **Las obras lo frenan** (`collide_player`, `src/main.c`): los edificios, las ruinas y las formaciones de vóxeles
  dibujados cerca (su ocupación, `voxs_solid_at`) y las estructuras del campamento. Solo se pueden preguntar punto
  por punto (`sweep_move_field`):
  - se miran a la altura de las rodillas y del pecho, el frente del cuerpo a un radio: derecho y a 50° de cada lado;
  - si el paso choca, la normal sale de lo que hay alrededor del punto tocado y sigue a lo largo de la pared; si por
    ahí tampoco pasa, se queda.
- **Lo que se camina** (`terrain_ground`): los muelles y la tarima son suelo para quien viene a su altura (hasta
  60 cm por debajo). Sobre ellos no se nada, y por debajo se puede pasar a nado.
  - Los puentes (v0.18.10: los largos, los del canal y los de los arroyos), también: sus rampas, sus tramos y su arco
    (`puente_tablero`).
  - Sus barandas frenan a quien va arriba, y sus pilas, a quien pasa abajo (`puente_obstaculos`).
  - La gente y los animales también los pisan (`terrain_deck`): ver [AGUA.md](AGUA.md), «Los puentes y el agua más
    ancha».
- **Las rocas se trepan** (v0.15.1): cada roca (las del trozo y el decorado de `decor_climbable`, de la cresta a la
  roca baja) es una cúpula sobre su huella, un círculo o una cápsula a lo largo del modelo. Frena solo la parte de la
  cúpula que pasa del alcance del jugador: 50 cm en el suelo (un paso) y 1,9 m en el aire (toma el borde al saltar).
  Lo demás es suelo (`terrain_ground`).
- **Los árboles chocan:** el tronco de los pinos y los demás árboles del trozo es un círculo de 0,3 m + 0,15 m por su
  escala.
- **Lo que crece se atraviesa** (v0.15.3): las hierbas, los pastos, las matas, la hierba alta del campamento
  (`mapa.vegetacion.*`) y el arbusto seco del decorado no chocan.
- **El campamento inicial choca** (v0.15.2, `collide_player`): el tronco de sus pinos, sus yurtas (a una yurta no se
  entra desde afuera), el fogón (círculos) y sus cosas de 50 cm o más (la caja de sus medidas, con su giro).
- **Las transiciones de lo que se ve** (v0.15.3, `world_region_weights_soft`): el suelo, la vegetación, las rocas, el
  decorado y la vista orbital usan pesos con el paso de la estepa de 520 m (festoneado con ruido) y 11° entre las
  regiones de afuera. El relieve, el agua y los lugares siguen con `world_region_weights` (140 m y 7°): suavizar el
  relieve movería el nivel de algunos lagos (el agua quedaría sobre la orilla) y los lugares de las partidas viejas.
  Hacia el bosque (v0.17.0), la transición es en manchas, en una franja de 840 m: bosquecillos que entran en la estepa
  y claros de estepa que entran en el bosque (de unos 60 m), cada vez más bosque hacia afuera. Hacia el desierto, lo
  que crece se seca (`flora_arid`).
- **Las rocas de cada región** (v0.15.2, `props_draw_item_biome`): cada roca del decorado se dibuja con la variante de
  la región de más peso donde está. La variante es la misma roca con la piedra de esa región y, en lo que mira arriba,
  lo que la cubre: liquen seco en la estepa, musgo en el bosque, nieve en el altiplano, liquen mojado en los fiordos y
  polvo de arena en el desierto (con vetas). Se arma al cargar la roca la primera vez, sin archivos nuevos.

En las capturas, la línea `Jugador: (x, y, z)` dice dónde terminó. Con `--caminar adelante` sirve para probar un
choque.

## Parámetros para afinar

Están todos en `src/sim/world.c`, salvo donde se indica otro archivo.

| Parámetro | Dónde | Efecto |
|---|---|---|
| `WORLD_RADIUS` | `world.h` | Radio medio de la tierra. |
| `world_edge_radius()` | borde | Lo fractal del borde: amplitud y octavas del ruido. |
| `STEPPE_R` y su ruido | arriba | Radio de la estepa central. |
| `SECTOR_ANGLE[]`, `SECTOR_HALF`, `SECTOR_BLEND` | arriba | El cuadrante de cada región y la transición entre ellas. |
| `ALTITUDE[]` | arriba | Altitud media de cada región. |
| `region_detail()` | relieve | Relieve propio de cada región. |
| `PEAK_RULES[]` | `world_generate` | Montañas por región: cuántas, alturas y radios. |
| `CANAL_E`, `CANAL_SWING`, `CANAL_HALF`, `CANAL_DEPTH` | arriba | El canal sigmoideo del bosque. |
| `SHORE_E`, `fjord_inlet()` | arriba | La costa y lo que entran los fiordos. |
| `WALL_E`, `GORGE_E` | arriba | El cañón y el muro de estratos del desierto; en `world_height`, sus promontorios, cárcavas, contrafuertes, macizos y agujas. |
| `ICE_E` | arriba | El muro de hielo del altiplano; en `world_height`, sus columnas, macizos, cumbres y agujas. |
| Las cordilleras de frontera | `world_generate` | Los cerros entre el altiplano y el desierto, y entre el altiplano y la costa. |
| `REGION_RAIN[]`, `GLACIER_MELT` | `make_water()` | Cuánto llueve en cada región y cuánto da el deshielo. |
| `FLOW_CREEK`, `FLOW_RIVER`, `FLOW_BRAID` | `make_water()` | Desde cuánta agua nace un arroyo, un río y un río trenzado. |
| `LAKE_MIN_DEPTH`, `LAKE_MIN_CELLS` | `make_water()` | Qué depresión es un lago. |
| `stream_meanders()`, `FALL_DROP`, `FALL_SLOPE` | `make_water()` | Los meandros y las cascadas. |
| `HYDRO_EPS`, `HYDRO_SIDE` | `src/sim/hydro.h` | La hidrología: cuánto sube el agua en lo llano y el tamaño de la grilla. |
| Oasis 3–4 | `world_generate` | Los oasis del desierto. |
| `tree_density()` | `src/world/terrain.c` | Árboles por región (bosque tupido: 0,62). |
| `ground_color()`, `ground_tex()` | `src/world/terrain.c` | Color y textura del suelo. |
| `FAR_CELLS`, `FAR_HAZE_NEAR` | `src/world/terrain.c` | Alcance del horizonte lejano y su bruma. |
| `STRATA[]`, `STRATA_ORDER[]`, `ICE_LAYERS[]`, `BAND_ROWS` | `src/world/terrain.c` | Los colores de los estratos y de las capas del hielo, por altura (de cerca y de lejos). |
| `place_more_forts()` | `world_generate` | Las fortalezas derruidas de más, por región. |
| `place_more_ruins()` | `world_generate` | Más fortalezas, en todas las regiones, y más ciudades enterradas, en el desierto (al final de todo). |
| `SKY_LUNAR_DAYS`, `arc_dir()` | `src/world/sky.*` | Fases de la luna y arco del sol. |
| `CLOUD_ABOVE_PLAIN`, `CLOUD_VIEW`, `CELL`, `VT_DIM`, `VOX_NEAR` | `src/world/clouds.*` | Altura de las nubes, alcance, celda de cada nube, tamaño de las rejillas y distancia de los voxeles. |
| `vox_cloud_shape()`, `vox_cloud_light()` | `src/sim/voxel.c` | Perfil y erosión de las nubes; extinción y ambiente de la luz. |
| `build_site()`, `build_building()` | `src/world/voxstruct.c` | Las estructuras, las torres y las murallas de voxeles. |
| `bk_build()`, `house()`, `palace()`, `seal()` | `src/sim/buildkit.c` | El kit de edificios: plantas, medidas, materiales y detalles de cada región; el relleno de lo de adentro. |
| `house_lot()`, `VOXS_KIT_NEAR` | `src/game/city_game.c`, `src/world/voxstruct.h` | Qué edificio y qué variante va en cada lote de casa; hasta dónde van refinados. |

## Cómo verlo

```bash
./build/estepa --semilla 42 --mapa-mundo mapa.png         # mapa general (1024 px; --mapa-tam N cambia el tamaño)
./build/estepa --semilla 42 --orbital 30 0.5              # vista orbital: grados alrededor e inclinación (0 de canto, 1 desde arriba)
./build/estepa --semilla 42 --ir muro --dia 11 --minuto 7 # a pie de un sitio (ver la lista abajo)
./build/estepa --ir estepa --dia 5 --minuto 18 --camara 0.06 --rumbo 90   # la luna al este, de noche
```

Sitios de `--ir`:
- **Regiones y paisaje:** estepa, meandro, arroyo, rapidos, bosque, canal, altiplano, trenzado, hielo, cumbre, fiordos, mar, desierto y muro; panorama-hielo y panorama-muro (los muros enteros, a 520 m del borde); arrecife, linde-bosque, linde-desierto y bosque-seco (v0.17.0: el arrecife y el mar hondo, la mitad de la transición de la estepa al bosque y al desierto, y la frontera seca del bosque con el desierto). Del bosque desde arriba: claro, sendero, lago-bosque y curva.
- **El agua:** lago (el más grande fuera del bosque), desborde (por donde sale su río) y cascada (la más grande tierra adentro).
- **Pueblos y fieras:** capital, aldea y guarida; `capital-<región>`, `aldea-<región>`, `plaza-<región>` (en la plaza, frente al palacio) y `palacio-<región>` (a 11 m de su puerta) para las de cada región (estepa, bosque, altiplano, fiordos o desierto); kanato (la plaza de la capital de la estepa), campos y `campos-<región>` (el primer campo de esa capital).
- **Tribus:** tribu (amiga), rival y neutral.
- **Estructuras:** kurgan, balbales, piedra, fortaleza, ciudad, petroglifos, caravasar, torre, ovoo, pozo y embarcadero.
- **Las ciudadelas:** `ciudadela-<región>` (en el camino del centro de la capital a su primera puerta: con `--dron`, desde
  arriba), `muralla-<región>`, `adarve-<región>` y `torre-<región>`; `torreon-fiordos` (en la puerta del torreón); fuerte
  (el primero), `fuerte-<región>` (en el medio del primero de esa región), `terrazas-estepa` (del lado de su puerta,
  mirando sus terrazas) y fortaleza; `casas-<región>` (en el medio de la primera aldea de esa región, mirando sus casas).
- **Fuegos:** fogata (la del campamento, de cerca) y hoguera (pone una junto a ella).
- **Las tierras quemadas:** `quemada-<región>`, `quemada-<región>-cerca`, `quemada-<región>-bruto` y
  `quemada-<región>-ruina-<n>`.

`--camara` fija la inclinación: 0,05 es casi de canto, con el cielo a la vista; 1,25 es desde arriba. `--rumbo` fija los grados: 0 sur, 90 este, 180 norte, 270 oeste. `--dron <m>` aleja la cámara (para ver una ciudad entera; con `--edificios`, la acerca o la aleja de las variantes), `--edificios tipo[:región]` muestra las variantes del kit de edificios y `--formaciones desierto|hielo|costa`, las de las formaciones del paisaje.

En el juego, **F5** abre la vista orbital (flechas: girar e inclinar).

### Mapas generales

| | |
|---|---|
| ![1206](mundo/mapa_1206.png) | ![42](mundo/mapa_42.png) |
| ![2024](mundo/mapa_2024.png) | ![31337](mundo/mapa_31337.png) |

![Fogatas](mundo/fogatas.png)

*Una hoguera junto a la fogata del campamento, de día y de noche (`--ir hoguera`).*

### Vista orbital

![Orbitales](mundo/orbitales.png)

### A pie

![A pie](mundo/a_pie.png)

*Estepa, meandro, arroyo · bosque, canal, altiplano · río trenzado, muro de hielo, cumbre entre las nubes · desierto, muro de estratos, mar · capital del bosque, tribu amiga, tribu rival · kurgán, caravasar, ovoo.*
