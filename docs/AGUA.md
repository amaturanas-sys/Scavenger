# El agua: ríos, lagos, hielo y mar

El diseño del usuario (seis páginas a mano, noviembre de 2026), pasado a reglas del juego y repartido en cinco
fases. Ya están la **fase 1 (v0.11.0)**: el agua baja por donde debe y los lagos llenan sus depresiones; la
**fase 2 (v0.11.1)**: cada agua cambia con las estaciones (se seca, se hiela, el mar se congela en la costa y el
glaciar avanza y retrocede); la **fase 3 (v0.11.2)**: la tribu, los enemigos y los animales vadean, nadan y caen
al romperse el hielo, y con el picahielo se abre un agujero para pescar; la **fase 4 (v0.11.3)**: el agua tiene su
shader, con el vaivén de los lagos, la corriente de los ríos, las olas en la costa, la espuma y la bruma de las
cascadas; y la **fase 5 (v0.11.4)**: los bordes, con el muro de roca tras el canal del bosque y el mar abierto, donde
espera el tiburón. Están todas.

![El agua](mundo/agua.png)

*Un lago del altiplano · el desborde de un lago glaciar, por donde sale su río · una cascada en la estepa · un
río de meandros en la estepa · un río trenzado del deshielo · un arroyo junto al glaciar (`--ir lago`,
`desborde`, `cascada`, `meandro`, `trenzado`, `arroyo`).*

## El diseño, página por página

| Página | La regla | Estado |
|---|---|---|
| **1. El nivel del mar es la base** | Las alturas medias bajan del altiplano al desierto, la estepa, el bosque y la costa, hasta el mar. | **Hecho (v0.11.0).** Altiplano ~82 m, desierto ~61, estepa ~40, bosque ~33 y costa ~26 (las medias medidas, con su relieve; `ALTITUDE[]` en `src/sim/world.c`). |
| **2. Agua sobre el nivel del mar** | Los lagos están en las depresiones del altiplano, la estepa y el bosque. | **Hecho.** Cada depresión del relieve es un lago (también en la costa). El desierto solo tiene oasis. |
| **3. Aguas abajo y estaciones** | En verano el glaciar retrocede y los cauces se llenan, y los ríos alimentan los lagos. En invierno los cauces quedan secos (la «huella») y los lagos se hielan. | **Hecho (v0.11.1).** Los ríos del glaciar corren de mediados de la primavera a mediados del otoño; con helada se secan y queda su cauce de grava con unos charcos helados. La lengua del glaciar retrocede en verano. |
| **4. Cambios de altura** | El agua siempre necesita una superficie por donde deslizarse y siempre cae. Sin superficie, es una cascada. | **Hecho.** El nivel de un río nunca sube. Donde cae 3 m o más con una pendiente de más del 25 %, hay una cascada: una cortina de agua con espuma al pie. Desde la v0.11.3 la cortina baja y al pie hay bruma. |
| **El mundo: un disco de cinco biomas** | Cada bioma tiene su borde y, entre biomas, transiciones con cordilleras y ríos. A tiene muros de hielo. B tiene un gran canal con acantilados y ríos sinuosos, y del otro lado, paredes de roca. D tiene un cañón con un muro de estratos. F tiene la costa con fiordos y un mar accesible hasta un límite. | **Hecho.** Los bordes de A, B, D y F ya existían. Las **cordilleras** entre el altiplano y el desierto, y entre el altiplano y la costa, están hechas. Desde la v0.11.4, del otro lado del canal se alza un muro de roca de estratos levantados, y el mar se nada hasta la línea del tiburón. Tu croquis tiene la misma vecindad que el juego (A frente a B, D frente a F): no se movieron regiones. |
| **5. El invierno** | a) Los lagos se cubren de hielo, que se rompe (peligro) o se perfora para pescar. b) Unos ríos se hielan y otros se secan. c) Hay hielo en la costa y témpanos en el mar. d) Los glaciares retroceden en verano. | **Hecho.** a) Cada lago y cada río tiene su hielo, que se cruza y se rompe bajo el jugador, la tribu, los enemigos y los animales (`src/sim/hazards.h`, con rescate); con el picahielo se abre un agujero para pescar (v0.11.2). b, c y d: v0.11.1. |
| **6. Las texturas** | a) Vaivén en lagos y lagunas. b) Torrente en ríos y cascadas. c) Espuma en las orillas y donde el terreno o alguien toca el agua. d) Olas que entran y se retiran. | **Hecho (v0.11.3).** El shader del agua: el vaivén de los lagos, la corriente de los ríos por su cauce, el oleaje del mar con las olas que entran y se retiran, y la espuma de las orillas, las rocas, los rápidos y de quien está en el agua. |
| **7. La hondura** | En lo bajo se camina por el fondo, en lo hondo se nada, en invierno se camina sobre el hielo y el hielo se rompe. | **Hecho (v0.11.2).** El jugador, la tribu y los enemigos vadean hasta 1,2 m y nadan más hondo; cruzan un río a nado y rodean un lago. Los animales vadean según su tamaño y cruzan un río a nado si tienen prisa. Todos cruzan el hielo que aguanta y los cauces secos, y el hielo se rompe bajo todos. |
| **8. El trazado de los ríos** | Desde donde nace, el río baja por la cota más baja; los ríos se ramifican como raíces. | **Hecho.** Priority-Flood más la suma del agua (abajo). |
| **9. El agua necesita un contenedor** | El nivel de un lago es la altura de su punto de salida más bajo (el desborde), y de ahí sale su río. | **Hecho.** |

## La fase 1 (v0.11.0): el agua baja

Todo está en `src/sim/hydro.c` (la hidrología, genérica) y en `make_water()` de `src/sim/world.c` (el
mundo). Se calcula una vez por semilla, al generar el mundo: unos 110 a 150 ms en una PC.

1. **La grilla.** Son 288 × 288 celdas de 40 m, que cubren todo el mundo y algo de afuera. Cada celda tiene:
   - su altura sin agua (`world_land`), con la cuenca del lago del campamento;
   - qué es: tierra o una salida (el mar de los fiordos, el canal del bosque, el cañón del desierto o
     afuera del mundo);
   - cuánta agua recibe. La lluvia por región: bosque y costa 1, altiplano 0,75, estepa 0,55 y desierto 0
     (en el desierto no nace ningún río). El **deshielo** suma 14 en el pie del muro de hielo y sobre la nieve
     de todo el año.
2. **Priority-Flood** (Barnes, Lehman y Mulla, 2014; está en RichDEM, `github.com/r-barnes/richdem`). Desde
   las salidas se recorre el terreno de lo más bajo a lo más alto:
   - la celda que alcanza a otra es adonde corre el agua de esa otra;
   - en una depresión, el agua sube hasta su punto de desborde;
   - en lo llano, el agua sube 1 mm por celda, así que siempre corre.
3. **La suma del agua.** Al revés del orden del llenado, cada celda pasa su agua (y su deshielo) a la de
   abajo. Es el mismo principio que usa mapgen4 (`github.com/redblobgames/mapgen4`) para sus ríos.
4. **Los lagos.** Son las celdas cubiertas, vecinas entre sí, cuyo desborde está a la misma altura (±25 cm).
   - Su nivel es el de su desborde.
   - Quedan los de 4 celdas o más, 1,5 m de hondo o más, redondos (no un barranco largo), fuera del desierto
     y lejos del campamento.
   - El lago es un círculo de orilla irregular: crece hasta tapar la depresión.
   - Su nivel queda 40 cm debajo de lo más bajo de su orilla, porque la grilla es gruesa y un bajo entre dos
     celdas no tiene que desbordarlo. El río de salida corta hasta el desborde.
   - **La cuenca contiene su agua** (v0.15.0, `world_height`):
     - el fondo baja bajo el nivel;
     - la orilla sube de ahí a una cresta 50 cm sobre el agua;
     - la cresta sigue 4 m más allá de donde llega su agua (`LAKE_CREST_M`) y después baja al terreno.

     Donde el terreno de afuera queda más bajo que el agua, se levanta. Así el agua no se sale de la cuenca, no
     cuelga sobre el suelo de afuera ni deja huecos en el borde.
   - **Ríos más bajos que el lago:** un río que pasa por la orilla con su agua más baja que la del lago no corta la
     cresta, y su cauce baja de ella en 10 m. El que sale al nivel del lago sí la corta.
   - **El fondo:** lleva el lecho de los ríos (la grava; en el desierto, arena), con `world_lake_bed`.
   - **La forma vieja, para poner los lugares:** mientras `world_generate` pone pueblos, tribus, sitios y cuevas,
     usa la orilla de la v0.14 (`World.shore_v14`). La cresta solo sube el suelo: todo cae donde caía y sigue en
     seco, y las partidas de antes no cambian.
5. **Los ríos.** Nacen donde se juntan al menos 450 celdas de lluvia.
   - El orden: primero el de más agua. Aguas arriba se sigue el brazo con más agua; los otros brazos son
     afluentes que terminan en el punto exacto de su río.
   - Del desborde de cada lago sale su río. El que entra a un lago termina adentro.
   - Si un arroyo chico no se traza (no hay lugar), el que le llegaba sigue por su cauce hasta un río trazado.
6. **Cómo se ven.** Puntos cada 20 m, las esquinas de la grilla redondeadas y la clase según la región y el
   agua:
   - **arroyo** (2 a 3,5 m), por debajo de 2600;
   - **trenzado** (30 a 80 m de lecho de grava), en el altiplano y la costa, desde 9000;
   - **tributario** (6 a 12 m), en el bosque;
   - **de meandros** (6 a 12 m), en lo demás.

   Los meandros van y vienen a los lados en lo llano, sin subir una loma. El nivel queda un poco bajo la orilla
   y nunca sube; no baja del mar ni del canal donde termina.
7. **Los tramos.** Cada río se parte en tramos de una clase y de hasta 96 puntos (`River`). Cada tramo
   guarda:
   - de dónde viene (`RIVER_FROM_RAIN`, `_GLACIER`, `_LAKE`);
   - dónde termina (el mar, el canal, el cañón, un lago, otro río o el tramo siguiente);
   - su agua (`flow`) y la parte que es deshielo (`melt`).
8. **Las cascadas** (`Waterfall`): donde el nivel cae 3 m o más con pendiente. Lo que se hunde en el lago o
   en el río donde termina no cuenta.

**En cada semilla** salen unos 25 a 30 lagos y 130 a 180 tramos de río, con 13 a 22 cascadas. El río más
grande nace del glaciar y llega al mar o al canal. Con esta grilla, `world_height` cuesta lo mismo que antes
(1,4 a 1,6 µs por punto).

**Las pruebas** (`tests/test_main.c`):
- `test_hydro_basics`: la hidrología sobre un terreno de prueba.
  - el agua nunca sube y nada se pierde;
  - el pozo es un lago con el nivel de su desborde, que es lo más bajo de su borde;
  - los valles se juntan;
  - del lago sale un río.
- `test_water_flows_down`: el agua de tres mundos.
  - cada lago tiene su nivel bajo su orilla y un río que sale por su desborde;
  - cada río llega a una salida;
  - el más grande lleva deshielo;
  - las cascadas caen de verdad;
  - hay lagos en la estepa, el bosque y el altiplano, y ninguno en el desierto.
- `test_world_regions_borders_and_sites`: el orden de las alturas, la boca de los tributarios en el canal y
  los tramos que siguen sin saltos.

**Las partidas guardadas.** La semilla es la misma, pero el agua cambió de lugar. Si al cargar el jugador
queda en agua honda, aparece en la orilla más cercana.

## La fase 2 (v0.11.1): las estaciones del agua

Todo es una función pura del clima de ese día (`src/sim/climate.h`) y del mundo: `world_water_now` en
`src/sim/world.c` dice el agua de un punto en una estación (`WaterSeason`), con su hielo, y el juego la consulta
en cada cuadro (`terrain_water`, `terrain_ice`). El agua «completa», la de los cauces llenos, sigue siendo
`world_water`: con ella se generan el mundo, los pueblos y la flora, y no se construye en un cauce aunque hoy
esté seco (`terrain_water_full`).

1. **El clima del agua** (`Climate`):
   - `melt`, el deshielo del glaciar que corre ahora: nada con helada, todo con calor;
   - `temp_late`, la temperatura de dos días antes: la que sienten los lagos grandes y los ríos grandes, que
     se enfrían y se entibian despacio;
   - `sea_ice` y `floes`, el hielo de la costa y los témpanos: siguen la temperatura de tres días antes (el mar
     es lo más lento). Los témpanos llegan antes que el hielo y se van después;
   - `glacier`, cuánto avanzó el frente del glaciar: lo más al empezar la primavera, lo menos al empezar el
     otoño (va detrás del frío).
2. **Los cauces** (`ChannelState`: con agua, seco o helado). Cada tramo corre la parte de su agua que no es
   deshielo, más el deshielo de ahora (`world_river_share`).
   - Con menos del 20 %, el cauce se seca: queda la grava (o los cantos rodados) con unos charcos en lo hondo,
     que se hielan antes que el río.
   - Con menos del 60 %, el nivel baja hacia lo hondo del cauce (en el trenzado, hasta sus canales). Cerca de su
     boca, un tramo baja con el agua que lo recibe, así no queda colgado sobre ella. El río que sale de un lago
     nunca queda más alto que el lago.
   - En el invierno se secan los ríos del glaciar (de 70 a 110 de los 130 a 160 tramos de cada semilla); los
     de la lluvia y los lagos se hielan. Los del glaciar corren de nuevo desde mediados de la primavera.
3. **El hielo** de cada agua (`world_lake_ice`, `world_river_ice`; aguanta desde 0,5, `ICE_WALKABLE`):
   - **la altura:** 0,08 grados menos por metro sobre el campamento (más que en la realidad, para que se note);
   - **el tamaño:** un lago chico sigue el aire de hoy; uno grande, el de dos días antes. Los chicos (el del
     campamento, los oasis) se hielan de uno a tres días antes que los grandes, y los del altiplano antes que
     los de la costa;
   - **los ríos:** los arroyos y los charcos se hielan primero; los ríos grandes y el canal, al final.
4. **El mar** se hiela desde la orilla, donde es bajo (`world_sea_ice`): con más frío, más lejos (hasta 17 m
   de hondo), con el borde irregular. Mar adentro sigue abierto, y los témpanos flotan a la deriva. El hielo de
   la costa se camina y se rompe como el de un lago.
5. **El glaciar** (`world_glacier_reach`): su lengua avanza desde el pie del muro de hielo, en lóbulos, hasta
   unos 400 m al final del invierno, y retrocede en el verano. Deja una morrena de limo y grava, sin pasto ni
   árboles. Arriba, la nieve de todo el año sube y baja como antes (`Climate.snowline`).
6. **Cómo se ve:**
   - las mallas del agua de cada chunk se rehacen cuando la estación cambia lo suficiente (unos centímetros de
     crecida o un cuarto de grado). Lo que no cambia con la estación (qué agua llega a cada vértice,
     `WaterBodies`) se guarda al crear el chunk, así que rehacerlas cuesta menos de 0,1 ms por chunk;
   - cada vértice lleva el color de su agua mezclado con el de su hielo. El hielo que aguanta va en su propia
     malla, con la textura `assets/terrain/hielo.png` (placas con grietas, de `tools/assets/texturas_terreno.py`)
     y sin el brillo de las ondas;
   - las cascadas de un río seco desaparecen; las de uno helado son de hielo, sin espuma;
   - los témpanos del mar son placas de vóxeles (`VF_FLOE`) que salen con el frío y se mecen a la deriva;
   - el horizonte lejano usa la misma agua.
7. **En el juego:** el jugador, la tribu, los enemigos y los animales cruzan los cauces secos y el hielo que
   aguanta (y lo rompen como antes). Los peces no se ven ni se pescan donde el agua se fue. Las construcciones,
   los árboles del campamento y el pasto que puede quemarse miran el agua completa.

![Las estaciones del agua](mundo/estaciones.png)

*El mismo lugar en dos momentos del año: un río de meandros del glaciar en otoño y ya seco · un lago glaciar
antes y después de helarse · el mar al romperse su hielo en la primavera y helado en invierno · la lengua del
glaciar en la primavera y retirada en el verano (`--ir meandro`, `lago`, `mar`, `lengua`, con `--dia`).*

**Las pruebas** (`tests/test_main.c`, `test_water_seasons`):
- el clima del agua: el deshielo, el hielo del mar (después de los témpanos) y el glaciar, sin saltos;
- la estación llena es el agua de siempre (`world_water`), en todo el mundo;
- en verano todos los cauces llevan agua; en invierno los del glaciar se secan (sin agua o con charcos helados)
  y los de la lluvia y los lagos se hielan;
- en cada estación, ningún tramo sube ni queda más colgado sobre el agua que lo recibe que con los cauces llenos,
  y el río de un lago no queda más alto que el lago;
- los lagos: ninguno helado en verano, todos en el invierno; los altos se hielan antes que los bajos, y los chicos
  antes que los grandes;
- el mar se hiela junto a la costa y no mar adentro;
- el glaciar cubre siempre el pie del muro, más lejos solo en invierno, y nunca fuera del altiplano.

## La fase 3 (v0.11.2): hielo, nado y pesca

1. **Cómo está cada uno en el agua** (`hazard_water_step` en `src/sim/hazards.h`): hasta el tobillo (0,25 m) es
   suelo seco; hasta el pecho (`WADE_PERSON`, 1,2 m en la gente) se vadea al 55 % del paso; más hondo se nada al
   40 %; sobre el hielo que aguanta se camina.
2. **La tribu y los enemigos** (`terrain_wade_step` en `src/world/terrain.h`) vadean, y un agua honda pero
   angosta la cruzan a nado: un río, donde hay dónde hacer pie a menos de 40 m en esa dirección. Un lago o el mar
   los rodean, como antes. Nadando, la cabeza queda afuera (`terrain_body_y`) y nadie dispara (se pelea cuerpo a
   cuerpo). Los carros de guerra siguen sin entrar al agua honda.
3. **Los animales** (`src/sim/animals.c`) vadean según su tamaño (`species_wade`: de 0,3 a 1,2 m) y nadan más
   hondo, más lento. Un río lo cruzan a nado solo si tienen prisa: huyendo, cazando o siguiendo a la manada (los
   de tamaño mediano para arriba); pastando, lo rodean. Un lago o el mar los rodean siempre.
4. **El hielo se rompe bajo todos** (`hazard_ice_break_chance`, con su peso: `hazard_ice_load`):
   - **un animal** pesa según su tamaño: un caballo rompe el hielo delgado más del doble de veces que una cabra.
     El que cae forcejea de 8 a 14 s, perdiendo vida con el frío, y sale asustado por donde vino, o se ahoga;
   - **un enemigo** pesa más a caballo (el caballo sale nadando por su cuenta) y más en carro. Forcejea sin pelear
     (`EN_ICE`), helándose, unos 12 s, y sale y huye. Si lo abaten en el agua, se ahoga;
   - **de la tribu**, el que anda cerca del jugador: queda atrapado como la escolta, sin moverse y con la cabeza
     afuera (`Npc.sunk`), hasta que lo sacas (F junto a él, con el minijuego) o se ahoga.
5. **La pesca en el hielo** (`src/game/fauna_game.c`):
   - el **picahielo** (`utileria.herramienta.picahielo`, un objeto nuevo que va siempre en el equipo, como la
     pala) abre un agujero 1,6 m delante, sobre el hielo que aguanta de un agua de más de 1 m (Tab → Acciones,
     8 s). Hay hasta seis; se hielan de nuevo durante la noche, y quien pisa uno cae al agua;
   - junto a un agujero se pesca (10 s): acude el banco de peces más cercano bajo el hielo, hasta 30 m. Pica más
     cerca, con un banco grande y con una lanza en la mano (`hazard_ice_fish_chance`), y da una carne fresca;
   - los peces ahora viven también bajo el hielo.
6. **Las partidas** guardan quién está hundido (`Npc.sunk`, `Animal.sunk`) y los agujeros para pescar; las
   anteriores cargan sin ninguno.

![Hielo, nado y pesca](mundo/hielo_nado_pesca.png)

*La escolta cruza un río a nado y sale a la orilla · un compañero que rompió el hielo espera a que lo saquen ·
el agujero para pescar en el lago helado (`--ir meandro --trampa nado`; `--dia 25 --ir lago`, con
`--trampa hundido` y `--trampa agujero`).*

**Las pruebas** (`tests/test_main.c`):
- `test_animals_swim_and_ice`: un ciervo que pasta no cruza el río; el que huye lo cruza a nado, más lento; un
  lago grande no se cruza; un caballo rompe el hielo delgado más del doble de veces que una cabra; el que cayó no
  se mueve; el débil se ahoga y el fuerte sale;
- `test_animals_keep_out_of_lakes`: sin prisa, ningún animal entra más hondo de lo que vadea;
- `test_hazards_cold_mud_ice`: cómo se está en el agua (en seco, vadeando, nadando o sobre el hielo) y su paso; la
  pesca: sin peces o muy lejos no pica, la lanza y un banco grande ayudan, y nunca es segura;
- `test_action_catalog`: el agujero pide el picahielo.

## La fase 4 (v0.11.3): cómo se ve el agua

El agua tiene su shader (`src/world/terrain.c`): GLSL 330 en la PC y GLSL ES 100 en Android, del mismo código
(solo cambian las palabras de cada versión). Si no compila, el agua se dibuja como antes (las ondas que
respiran y la malla de espuma); `--sin-shader` lo muestra.

1. **Lo que sabe cada vértice del agua** (se arma con la malla de cada chunk: no cuesta nada por cuadro):
   - la hondura: el agua sobre el suelo (bajo la orilla, negativa);
   - la corriente: en los ríos, aguas abajo por su cauce (`world_river_flow`), más rápida en lo empinado y en los
     arroyos, y más lenta con poca agua; en los lagos y el mar, una deriva leve;
   - qué agua es (lago, río o mar) y su hielo, que calma las olas y la espuma;
   - la espuma de las rocas (los cantos del cauce, el basalto y los farallones del mar, los témpanos de los
     lagos) y la de los rápidos, en lo bajo de los ríos con cantos.
2. **El vaivén de los lagos:** el agua sube y baja unos centímetros y dos ondas se cruzan a la deriva, con
   rachas que la aclaran y brillos donde coinciden las crestas.
3. **La corriente de los ríos:** la textura avanza con el agua siguiendo el cauce, sin estirarse (dos fases que
   se turnan: un *flow map*).
4. **El mar:** el oleaje de alta mar y, en la orilla, las olas que entran y se retiran: el agua sube por la costa
   y baja, con una línea de espuma que va y viene. No llegan a toda la costa a la vez.
5. **La espuma:**
   - en las orillas: fina en los lagos y los ríos, la rompiente en el mar;
   - en las rocas y en los rápidos;
   - alrededor de quien está en el agua: el jugador, la tribu, los enemigos y los animales que vadean o nadan
     (hasta ocho, los más cercanos, `wg_ripples`), un anillo que se abre y se cierra, más fuerte si se mueven;
   - hecha de jirones de burbujas (`assets/terrain/espuma.png`, de `tools/assets/texturas_terreno.py`).
6. **Las cascadas:** la cortina es azul y traslúcida, con jirones de espuma (`assets/terrain/espuma.png`) estirados
   a lo alto en dos capas que bajan más rápido cuanto más alta es la caída; en la cresta, una banda de espuma en la
   cortina y un óvalo de espuma sobre el agua antes del borde; al pie, una banda corta, un óvalo de espuma texturada
   sobre el agua y unos anillos blancos anchos que se abren y se van aguas abajo. Además de la espuma, una bruma de
   motas blandas que suben, se abren y se desvanecen, más en las caídas altas y anchas. Helada, la cortina queda
   quieta, sin espuma ni bruma.
7. **El agua estilizada** (en el shader del agua y sin simulación): la hondura tiñe el agua —clara y transparente
   junto a la orilla, con el lecho a la vista; teal oscuro y opaca en lo hondo— y, en lo bajo, dos capas de
   caústicas cruzan despacio sobre el lecho (con el tiempo que vuelve a empezar cada 120 s, sin saltos). El
   mar conserva su color por hondura (`sea_tint`) y el hielo apaga las caústicas, la espuma y las olas. La espuma
   de la orilla, las rocas, los rápidos y de quien está en el agua sigue jirones que laten.
8. **Para Android:**
   - las cuentas van respecto de un origen cerca del jugador (el chunk donde está), así los números entran en
     `mediump`. Las ondas caben justas en 48 m y el tiempo de los vértices vuelve a empezar cada 120 s: al
     cambiar de chunk o de vuelta, nada salta;
   - el de vértices va en `highp`, como el shader por defecto de raylib (`CMakeLists.txt`): las mallas van en
     coordenadas del mundo, y en muchos móviles (y en Mesa) `mediump` es de 16 bits, que lejos del origen las
     deforma;
   - el CI compila el juego para OpenGL ES 2.0 y lo dibuja con Mesa: el shader de Android se prueba en cada PR.

![Cómo se ve el agua](mundo/como_se_ve_el_agua.png)

*La corriente del río, con la espuma de quien nada · las olas del mar en las rocas · un lago glaciar por su
desborde · los rápidos de un arroyo · la cascada de cerca, con su bruma · el agua sin su shader (`--ir meandro
--trampa nado`; `--ir mar --dron 6`; `--ir desborde`; `--ir rapidos`; `--ir cascada-pie`; `--sin-shader`).*

**Las pruebas:**
- `test_river_flow` (`tests/test_main.c`): en cada trecho de cada río la corriente va aguas abajo, a lo largo del
  trecho, y el agua nunca sube;
- el CI: el shader carga en GLSL 330 y en GLSL ES 100 (el log dice «el agua con su shader»).

## La fase 5 (v0.11.4): los bordes

1. **El muro tras el canal del bosque** (`land` y `world_forest_wall` en `src/sim/world.c`): unos 20 m más allá de
   la orilla de afuera del canal, la roca sube en ocho estratos hasta unos 120 m. Las capas suben y bajan a lo
   largo del muro (estratos levantados), en grises y ocres, sin árboles; se ve también desde lejos. No se
   alcanza: la frontera invisible sigue en la orilla de adentro, y esa orilla quedó despejada (sin árboles a
   14 m del agua, `world_canal_near`) para que se vea. Los ríos, los lagos y las cascadas no cambiaron.
2. **El mar abierto** (`world_open_sea`): en la costa de los fiordos se nada hasta la **línea del tiburón**, a
   140 m del borde del mundo (`WORLD_SHARK_E`, unos 60 a 160 m mar adentro de la costa). Los fiordos que entran
   tierra adentro quedan lejos de ella.
3. **El tiburón** (`src/game/hazards_game.c`):
   - nadando mar adentro de la línea, a los 2,5 s aparece una aleta gris, con su estela, que da vueltas
     alrededor, cada vez más cerca y más rápido (y un aviso: vuelve hacia la orilla);
   - si vuelves hacia la costa, se aleja;
   - si sigues ahí, a los 11 s muerde. El jugador nunca muere: la pantalla se funde a negro y despierta en la
     playa más cercana hacia tierra adentro (nunca dentro de una roca), con una mordida en el muslo cerrada por
     la sal (no sangra), al menos un tercio de vida y **secuelas**.
4. **Las secuelas** (`Health.sequela`, `src/sim/health.h`): cada mordida suma la mitad (hasta todas). Con todas,
   un cuarto menos de velocidad y el aguante rinde poco más de la mitad: correr y saltar cansan más y se
   recupera más despacio. La vida del jugador lo dice: «herido · secuelas». **No se curan solas**: ni el descanso
   ni los días las bajan. Las curan:
   - **el curandero** del campamento, de a poco, mientras estás en el campamento (unas secuelas completas, en
     90 s);
   - **el druida**, de una vez: «Curar mis secuelas» en su diálogo (F junto a él), por dos hierbas y una miel.
5. **Las partidas** guardan las secuelas de cada uno (las anteriores cargan sin ninguna).

![Los bordes](mundo/los_bordes.png)

*El muro de roca del otro lado del canal, desde la orilla y desde arriba · la aleta del tiburón alrededor de quien
nada mar adentro · despierta en la playa, herido y con secuelas (`--ir muro-canal`; `--ir canal --dron 45`;
`--ir mar --trampa tiburon`; `--ir mar --trampa mordida`).*

**Las pruebas** (`tests/test_main.c`, `test_borders_and_sequelae`, en tres semillas):
- el mar abierto está mar adentro de la línea y solo en la costa; hasta la línea se llega nadando;
- el muro sube más de 70 m sobre el agua del canal, en escalones, y a lo largo sube y baja; del lado de adentro no
  hay muro, y la frontera deja al jugador ahí;
- las secuelas suman hasta todas, frenan y cansan, no se van con los días (ni con curandero), el curandero las cura
  de a poco y el druida de una vez.

## La v0.17.0: el nivel del mar

El nivel del mar (0 m) es el mismo en todo el mundo y es el límite de lo de tierra:

1. **El mar es lo que se alcanza desde mar abierto** (`World.ocean`, `make_ocean` en `src/sim/world.c`): al final de
   la generación, una grilla polar de la costa (celdas de 8 m: 3776 alrededor y 168 hacia adentro, 1344 m) marca las
   celdas bajas (alguna esquina bajo el nivel del mar, con la altura que se dibuja, `world_height`) y el mar entra
   desde el borde por ellas, también de esquina a esquina. Solo se mide lo que toca al mar: unos 40 000 puntos, de 60 a
   80 ms. Hay mar donde el suelo queda bajo +1 m y alguna celda vecina es mar.
   - **Una cuenca bajo el nivel del mar que el relieve aísla queda seca:** el nivel del mar es transversal, pero un
     área sin entrada no se inunda.
   - Antes, el mar era todo lo que quedaba bajo +1 m en la costa de los fiordos, con el relieve de antes del cauce:
     quedaban zanjas secas bajo el nivel del mar abiertas al mar (el fondo, poblado como tierra: pinos a −1 m) y mar en
     pozos sin entrada. En seis semillas, ahora no queda fondo seco abierto al mar.
2. **El canal del bosque llega al mar:** hacia los fiordos lleva agua en todo su cauce (antes, solo donde el bosque
   pesaba más de la mitad, y el resto del cauce era una zanja seca bajo el nivel del mar) y, donde entra a la costa,
   baja al nivel del mar y se vuelve mar (`WaterBodies.canal_sea`): no crece aparte con la primavera ni se hiela
   aparte, y no queda escalón entre su agua y la del mar. Hacia el desierto, su cauce se va secando como antes (lo de
   más allá es el cañón).
3. **Los lugares no se mueven** (`World.water_v16`): mientras `world_generate` los pone, el agua es la de antes; las
   partidas viejas los encuentran donde estaban.
4. **Una sola regla para lo de tierra** (`world_submerged`, `src/sim/world.h`): donde el suelo queda bajo el nivel del
   mar, o el agua llega cerca, no nacen árboles, rocas, matas, el decorado seco, la flora de tierra ni los animales que
   no nadan. Bajo el nivel del mar, aunque esté seco, solo juncos.
5. **El arrecife y el mar hondo** (`sea_tint` en `src/world/terrain.c`): el agua del mar toma el color y la opacidad
   de su hondura, en la malla cercana y en la lejana, con el shader y sin él: hasta 0,5 m, clara y turquesa (se ven el
   pasto marino y las algas del arrecife, `FLORA_SEAGRASS` y `FLORA_KELP`); a 6 m, el azul de antes; desde 14 m, un
   azul casi negro y opaco, como una niebla: el fondo del mar hondo no se ve. Frente a la playa, el fondo baja a −7 m
   en 20 a 40 m y después hasta −22 m: el arrecife es esa franja.

**Las pruebas** (`tests/test_main.c`, `test_sea_level`): la junta del canal con la costa de los fiordos de la semilla
31337 sin fondo seco abierto al mar ni mar en pozos (con el agua de la v0.16, 5504 y 8080 m²); el canal entra al mar a
su nivel, también crecido; la máscara sale igual de la semilla; a lo largo de la costa, lo marino solo en el mar y en
la franja del arrecife. `test_world_dry` sigue mirando que nada quede en el agua con las reglas nuevas.

**Hecho** (v0.18.8): los botes y la gente que navega en el mar, los lagos y el canal ([ROADMAP.md](ROADMAP.md), [README.md](../README.md)).

### Las naves

Los modelos del PR #207 reemplazan al bote de cajas (que queda si falta el modelo):
- **Una nave por embarcadero, según el lugar** (`navega_nave`, `src/sim/navega.c`):
  - la de escudos, en los puertos de los pueblos (`SITE_HARBOR`);
  - la larga, en los muelles del mar;
  - la de carga, en los de los lagos y el canal.
- **Su forma** sale del GLB (`tools/modelos/naves.py` escribe `src/sim/naves.inc`): el largo, la manga, el calado, los
  bancos de los remeros (de a pares, lo más cerca de la borda que se pueda) y el del timonel.
- **Amarrada con el casco entero en el agua** (`casco_cabe`):
  - en un muelle, al costado, atravesada frente a su punta o más allá;
  - en un puerto, con la proa hacia afuera;
  - si no cabe entera, como antes: el medio en el agua.
- **En el juego flota en el agua de la estación** (`src/game/botes_game.c`), con la crecida o el hielo
  (`terrain_water`); `navega` la pone en la del cauce lleno.
- **Los remeros** (la persona 68) van sentados en dos filas y reman con `remar_der` y `remar_izq`
  (`tools/modelos/humanoide.py`, `sintetizar_remar`).
  - El remo de pala (`utileria.herramienta.remo`) se apoya en la mano de abajo, con la dirección de las dos manos.
  - Queda abierto hacia el agua entre 12° y 28°: cada cuerpo tiene otros brazos que el maniquí del clip.
  - Desde un banco alto (la nave de escudos), se estira a lo largo del asta hasta que la pala se hunde.
- **El pescador va al timón**, con el remo quieto en el agua; en el destino, con la caña. Al pescar, los remeros
  descansan con la pala en el agua.
- **De noche**, la nave queda amarrada y vacía, y el pescador espera de pie en el muelle.
- **Con el hielo** (v0.18.10, `navega_varar`): cuando el agua del amarre se hiela hasta aguantar (`NAVEGA_HIELO`, el
  `ICE_WALKABLE` de 0,5; en el juego, `terrain_ice`), la nave queda varada y abandonada a cualquier hora.
  - **Varada:** en su amarre, encallada en el hielo (la quilla 12 cm más arriba y sin vaivén), torcida hasta 11°,
    ladeada de 7° a 13° a un costado y con la proa de 2° a 5° arriba. Cada nave a su manera, de su semilla.
  - **Abandonada:** sin los remeros ni el pescador, que tampoco espera en el muelle.
  - **Con el deshielo** sale de nuevo. Pasa en el mar de la costa, en los lagos, en los ríos y en el canal, cada agua
    a su tiempo: en el mundo 1206, el mar del primer puerto aguanta el día 26 y todavía no el 22.
- **Para mirarlo:** `--ir bote` y `--ir bote-lado` ([GUIA_IA.md](GUIA_IA.md), sección 7); en invierno, con `--dia 26`.

### Las naves mercantes (v0.18.11)

Los puertos y las naves que llegan a ellos son lugares de intercambio y de reclutas nuevos (`src/sim/navega.c`, la
lógica; `src/game/botes_game.c`, el dibujo; `src/game/trade_game.c`, el comercio):
- **Dónde:** cada puerto (`SITE_HARBOR`) y cada muelle del mar, de los lagos y del canal, con su nave de siempre. Los
  marineros contratados de cada visita quedan anotados con la clave de su amarre (`navega_clave`), que sale de dónde
  está y es la misma aunque el muelle se vuelva a sembrar.
- **La nave** (`navega_mercante`):
  - en un puerto, la nave larga; en un muelle, la de carga, más chica;
  - amarra junto a la nave del lugar, al costado o en fila, con el casco entero en el agua, sin pisar el muelle ni a la
    otra nave;
  - llega por la misma agua desde lo más lejos que encuentra, hasta 90 m, en un abanico hacia su proa.
- **Cuándo** (`navega_mercante_estado`): cada 3 días en un puerto y cada 5 en un muelle, desde un día que sale de la
  semilla del mundo y del amarre.
  - **Llega:** desde el alba, remando, en el 12 % de la luz del día; al final gira hasta quedar como amarra.
  - **Amarrada:** esa noche, con los remeros en descanso y el mercader (de la gente de las caravanas) al timón.
  - **Se va:** a la mañana siguiente, desde el 6 % de la luz, por donde vino.
  - **Con el amarre helado** no viene (`terrain_ice`, como las naves varadas).
- **El comercio:** con Enter a 10 m del embarcadero o del muelle (`bg_puerto_cerca`).
  - El puerto solo (`MARKET_PUERTO`) vende lo del mar (ámbar, perlas, coral y pieles) y lo de su región.
  - Con la nave amarrada, también lo de tierras lejanas: seda, especias, vino y oro (`MARKET_NAVE`); en un muelle, sin
    el oro (`MARKET_NAVE_CHICA`).
- **Los marineros** (`navega_marineros`), en la opción «Contratar marineros» del diálogo con la nave:
  - de 1 a 3 en un puerto, por 40 a 70 de plata cada uno, y de 0 a 1 en un muelle, por 30 a 50;
  - cada uno con su nombre, de las costas y los ríos de donde vienen las naves, y a veces un rasgo;
  - contratado, se une a la tribu y va con el jugador, como un prisionero rescatado;
  - lo contratado de las últimas 8 visitas se guarda en la partida (`GameActions.nave_visita` y `nave_contratados`): la
    misma visita no lo vuelve a ofrecer.
- **En el mundo 1206**, la mercante del primer puerto llega los días 2, 5, 8, 11… (el 8, con 3 marineros), y la del
  primer muelle, los días 2, 7, 12…
- **Las pruebas:**
  - `probar_mercantes` (`tests/test_navega.c`): las 17 amarras de tres mundos (los puertos y los muelles del canal)
    tienen su mercante, sin encimarse con la nave del lugar ni con el muelle y con la ruta por agua; el calendario de 30
    días; los marineros de cada visita;
  - `test_mercados_del_agua` (`tests/test_main.c`): lo que vende cada mercado del agua.
- **Para mirarlo:**
  - `--ir mercante`: la del primer puerto, desde el agua de su ruta. Con `--dia 8 --minuto 0.75`, llega; con
    `--minuto 7`, amarrada.
  - `--comerciar puerto`, `marineros`, `contratar` (contrata al primero) y `muelle`: el diálogo del primer puerto o
    del primer muelle, con 200 de plata.
  - ([GUIA_IA.md](GUIA_IA.md), sección 7; [CAPTURAS.md](CAPTURAS.md), «Las naves y sus remeros».)

## Los puentes y el agua más ancha (v0.18.10)

Los modelos del usuario (`arte/fuentes/puentes`; `puentes.json` dice de dónde sale cada uno) son el puente completo
(dos rampas de piedra y un arco de madera), el tramo recto, la pila y la pila alta, que subió después. Del completo se
cortan la rampa y el arco, y de la pila alta, el cimiento (`tools/modelos/puentes.py cortar`): con el tramo y las dos
pilas son los siete módulos `estructura.puente.*`. `puentes.py` mide de cada GLB lo que se camina, el alto del tablero a
lo largo y su medio ancho, y el tope de los soportes (`src/sim/puentes.inc`, generado).

- **El completo va en los arroyos** (abajo, «Los arroyos»): su arco no pasa de 4 m, y los ríos que cruzan los puentes
  largos tienen 12 m de agua o más.
- **El color:** Hunyuan pintó las mallas más oscuras que sus imágenes, y lo que no veía, en manchas color oliva.
  `puentes.py cortar` lleva la textura de cada módulo, en Lab, a la media y el desvío de la imagen de su material: la
  piedra de la rampa, a la de la pila; la madera del arco, a la del tramo; la pila alta y su cimiento, a la de su propia
  imagen (las dos pilas quedan con la misma luz: L 46).
- **Dónde** (`decor_bridge_long` y `decor_bridge_canal`, `src/sim/decor.c`):
  - uno por pueblo sobre el río o el trenzado más cercano, a menos de 320 m: el cruce más corto, lejos de los
    pueblos, los demás lugares y los muelles del canal. Si dos pueblos dan con el mismo, va uno solo;
  - tres en el canal del bosque, que no tiene pueblos cerca: cada uno a mitad de camino entre dos de sus muelles.
    Llevan a la franja al pie del muro: la frontera invisible deja pasar por el tablero y por una placita de 10 m del
    otro lado (`puente_paso` y `terrain_clamp`);
  - en las ocho semillas de prueba: 33 de 160 pueblos (de unos 40 con un río grande cerca) y 23 de los 24 tramos del
    canal. Se busca todo una vez al cargar el mundo, en menos de 0,1 s.
- **Cómo se arma** (`armar`):
  - una rampa en cada orilla, donde el suelo ya está seco, que sube hacia el agua; la mitad baja puede quedar
    enterrada en la cuesta, y desde su punta se sube del suelo;
  - el tablero, parejo, a la altura de la orilla más alta, de 2,5 a 8 m sobre toda el agua de abajo (la crecida sube
    los ríos 1,5 m); la rampa de la otra orilla se corre hacia afuera hasta donde apoya a esa altura;
  - entre las rampas, tramos estirados de 0,7 a 1,5 veces su largo, y el arco en el medio si caben tramos a los dos
    lados;
  - bajo cada junta, una sola pila, del fondo a los tramos (abajo, «Las pilas, sin apilar»). Hasta la pila alta, se
    estiraba hasta 1,6 veces y, si no alcanzaba, iban varias una sobre otra.
- **Las pilas, sin apilar** (v0.18.12, `soporte`, en `src/sim/decor.c`; lo pidió el usuario con la pila alta). En cada junta va
  una sola pila, sin estirar, con su tope en la base de los tramos. Se elige según el suelo más bajo de su planta:
  - la pila (2,92 m) si llega a ese suelo; lo que sobra queda enterrado;
  - si no, la pila alta (3,68 m), y si tampoco llega, debajo de ella los cimientos, uno sobre otro, hasta pasar del
    suelo; el último queda enterrado menos que su alto.
  - **El cimiento** (1,32 m) es una banda del fuste de la pila alta, justo arriba de su zócalo (`puentes.py cortar`).
    El fuste se angosta hacia arriba; en cada alto, sus bordes (la envolvente de sus cortes) se llevan a los de la
    planta del zócalo. Así uno calza sobre otro y la pila alta apoya pareja encima: 3,66 × 1,30 m, la planta de las
    dos pilas. Lleva tapas arriba y abajo.
  - **Lo que frena:** el cimiento no se camina ni frena solo. Tiene la planta de la pila alta, y la pila alta frena a
    quien pasa abajo a cualquier alto bajo su tope.
  - **En los tres mundos de prueba** (los de `test_puentes_pilas`): 66 pilas bajas, 181 altas y 359 cimientos, en 25
    de sus 39 puentes. Antes eran 367 pilas, muchas apiladas.
  - **En 40 mundos:** los mismos 464 cruces que con las pilas apiladas, con hasta 125 piezas por puente
    (`PUENTE_PIEZAS_MAX`, 320).
- **Quién lo pisa:**
  - el jugador, a pie y montado (`terrain_ground`);
  - la gente (la tropa, la escolta, los enemigos y los jinetes): sus pies (`terrain_body_y`) y su paso
    (`terrain_wade_step`, `terrain_deck_step`) saben a qué altura van, y sobre el tablero caminan en seco y no se bajan
    por un costado;
  - las barandas frenan a quien va arriba, y las pilas (con sus cimientos) a quien pasa abajo (`puente_obstaculos`, en
    `terrain_obstacles`);
  - la gente que va a cruzar un río con puente largo, o que sigue a alguien que va por él, sube por la rampa
    (`terrain_bridge_waypoint`, en `ng_step`);
  - los animales suben por la rampa y van por el tablero: la fauna avisa cuál mueve (`fauna_update_each`), y el agua
    de abajo no cuenta para el que va arriba. La montura va a la altura de su jinete. No buscan el puente: van derecho
    a su meta, como siempre.
- **Los ríos más anchos** (`widen_rivers`, al final de `world_generate`): ya puestos los lugares (que no se mueven),
  los meandros y los tributarios pasan a ser 1,5 veces más anchos. Cerca de un lugar (con sus campos), donde la orilla
  nueva llegaría a su huella, quedan como antes, y en 150 m pasan al ancho nuevo. Los arroyos y los trenzados (de 60 a
  160 m de lecho) quedan igual. Cada punto de un río tiene su ancho (`River.wide`), y las cascadas, el de su río.
- **El canal más ancho:** 30 m más hacia afuera, de 60 a 90 m de agua. Su orilla de adentro y sus muelles quedan donde
  estaban, y la de afuera y el muro de enfrente se alejan 30 m. Hacia los fiordos, donde el canal se vuelve mar, vuelve
  de a poco al ancho de antes: así el mar no deja pozos secos en la junta.
- **Con el agua de la v0.16** (`World.water_v16`, mientras se ponen los lugares), todo queda como antes.
- **Los arroyos** (`decor_bridge_creek`): el puente de cada pueblo sobre un arroyo, a menos de 220 m, que hasta la
  v0.18.9 era el de OpenGameArt (`decor_bridge`, que el mundo ya no pone), es ahora del mismo diseño:
  - **Con las orillas bajas, el completo,** de una pieza: el arco sobre el cauce y las dos rampas de piedra en las
    orillas, que apoyan como las de los puentes largos.
    - Los cauces de los arroyos tienen de 5 a 7 m de agua, y el hueco entre los estribos del completo, 4 m: la cara de
      adentro de cada estribo puede pisar el borde del agua, hasta 0,8 m de hondo, y ahí el hueco bajo su base queda bajo
      el agua.
    - Se estira a lo largo, de 1 a 1,5 veces (`PUENTE_ARROYO_ESTIRA`), lo justo para que los estribos no queden en lo
      hondo.
    - Sus vigas quedan a 1 m o más sobre el agua, y el suelo de debajo del arco no llega a ellas.
  - **En una quebrada** (el arroyo 3 a 6 m más abajo que las orillas), donde el completo no alcanza: las rampas arriba
    de cada orilla y los tramos entre ellas, de hasta 16 m de luz, como un puente largo.
  - **Cuál:** el completo menos estirado y más cerca del pueblo; si no hay, el de módulos más corto.
  - **En las ocho semillas de prueba:** 40 de 160 pueblos (22 con el completo y 18 con módulos); el de OpenGameArt iba
    en 38.
  - **Se pisa y se cruza como los largos:** el jugador, el jinete, la gente y los animales; la gente que cruza el arroyo
    a menos de 60 m del puente sube por él. El completo es de piedra en sus rampas y de tablas en el arco
    (`terrain_ground_kind`).
  - **Van en `Terrain.puente`,** desde `TERRAIN_PUENTES_ARROYO`, después de los largos y los del canal. Uno que quede a
    menos de 8 m de otro puente no va.
- **Las pruebas:**
  - en `tests/test_main.c`, `test_puentes_largos` (las formas, los cruces de tres mundos, el paso del canal, las
    barandas y las pilas, nunca una sobre otra), `test_rios_anchos`, `test_puentes_arroyo` (los de los arroyos, en
    tantos pueblos como el de OpenGameArt o más) y `test_puentes_pilas` (una sola pila por junta, la alta solo donde la
    baja no llega, los cimientos pegados hasta pasar del suelo, el lugar de sobra para las piezas y lo que frena);
  - en `tools/modelos/test_modelos.py`, `test_puentes` (`puentes.inc` al día y la igualación del color) y
    `test_puentes_cimiento` (el corte del cimiento, derecho y con la planta del zócalo).
- **Para mirarlo:** `--ir puente-largo`, `puente-tablero`, `puente-arco`, `puente-pila`, `puente-canal`,
  `puente-canal-tablero`, `puente-arroyo` y `puente-arroyo-tablero` (`--ir puente` también va al de un arroyo), y
  `--ver estructura.puente.pila_alta` o `estructura.puente.cimiento` ([GUIA_IA.md](GUIA_IA.md), sección 7;
  [CAPTURAS.md](CAPTURAS.md), «Los puentes»).

## La física del agua: corrientes y flotación

Los sistemas nuevos en `src/sim/` (C puro, sin raylib y con arreglos fijos) salen de las instrucciones del usuario
sobre la física del agua (diciembre de 2026): la **corriente** que arrastra a lo que está en el agua, la
**flotación** de los cuerpos rígidos y la **lámina** que continúa un río por encima del terreno.

1. **La corriente** (`src/sim/corriente.h`, `corriente_en` y `corriente_en_punto`):
   - en los ríos, aguas abajo por su cauce (`world_river_flow`), más rápida en lo empinado y en los arroyos y más
     lenta con poca agua y en lo bajo; como mucho, `CORRIENTE_MAX` (1,4 m/s);
   - en los lagos, el canal y el mar, la deriva leve del viento (0,11 y 0,2 m/s);
   - un cauce seco (un charco) o helado (el hielo que aguanta) no corre, y en tierra firme no hay corriente;
   - **es la misma para el shader y para la física**: la textura del agua (`mesh_water`, `src/world/terrain.c`) se
     mueve con ella, y `terrain_water_push` arrastra aguas abajo al jugador, a la tribu y a los enemigos cuando
     vadean (a la mitad) o nadan (enteros). En seco, sobre el hielo o sobre un puente o un muelle, no los mueve.
2. **La flotación** (`src/sim/flotacion.h`): un cuerpo flotante (`Flota`) es una caja con su eslora, manga, puntal y
   masa. Se hunden cuatro marcas (las esquinas de la planta) y cada una empuja hacia arriba lo que se hunde
   (Arquímedes: densidad × g × área × lo sumergido, así lo que pesa más se hunde más y lo que flote queda en su
   calado). Las marcas de proa y popa dan el cabeceo; las de estribor y babor, la escora. El agua la frena (una
   fracción de la amortiguación crítica), la corriente la arrastra y, cuando queda quieta, se duerme: no gasta nada
   hasta que la superficie cambia.
   - **Las naves** (`flotar_nave` y `bg_agua` en `src/game/botes_game.c`) flotan con ella: la superficie es la del
     agua de la estación más las olas chicas que mueve el shader (`flota_ola`: 0,035 m en lagos y ríos, 0,10 m en el
     mar), así la nave se mece, cabecea y se escora con el agua, y los remeros y el pescador siguen su postura
     (`en_nave`). Varada en el hielo, sigue torcida como antes.
3. **Las cascadas, sin rendijas** (`world_fall_curtain` en `src/sim/world.h`): la cortina tapa toda la caída, de la
   cresta al pie, y su punta de abajo llega al agua que la recibe (o pasa de ella), también en crecida y cuando la
   recibe un lago o el mar. La usan el dibujo (`terrain_draw_falls`, `src/world/terrain.c`) y su prueba.
4. **La lámina del río sobre el terreno** (`world_river_film` en `src/sim/world.h`; `mesh_water` en
   `src/world/terrain.c`): donde el río pasa por una loma o un banco de grava sin hondura, el agua queda a ras del
   suelo y la malla no la dibuja. Ahora una cara fina la continúa:
   - **cuándo:** donde hay un río con agua (no seco ni helado que aguante) y el suelo queda entre 0 y
     `RIVER_FILM_GAP` (15 cm) sobre el agua. Los bancos de grava del trenzado quedan 12 cm sobre su nivel base: con
     el cauce lleno (sin crecida) o al bajar el agua, la lámina los cubre mientras el agua no quede a más de 15 cm;
     los bancos más altos (20 cm o más), lo hondo y la tierra firme no; con la crecida, el agua los tapa y no hace
     falta;
   - **cómo:** la celda que la malla descartaba (`avg <= lowest`) se dibuja si alguna esquina lleva lámina: esa
     esquina sube a 5 cm sobre el suelo (`RIVER_FILM_LIFT`) y las demás siguen su agua; así la lámina también
     cose la orilla de un banco con la malla honda de al lado;
   - **cómo se ve:** la hondura que se pasa al shader es como mínimo `RIVER_FILM_DEPTH` (25 cm): agua baja y
     traslúcida, con las caústicas y la textura de la corriente encima del lecho y sin espuma de orilla. La
     corriente es la misma del río (`corriente_en`), así que la textura sigue su camino de un lado al otro;
   - **solo es el dibujo:** la física, el vadear y la corriente no cambian. Sin el shader, la lámina se ve con el
     color del río, como el resto de la malla.

**Las pruebas** (`tests/test_main.c`):
- `test_water_current`: en cada tramo de río (tres mundos) la corriente va aguas abajo y no pasa de `CORRIENTE_MAX`;
  un cauce helado o seco no corre; los lagos solo tienen la deriva leve; en tierra firme no hay;
- `test_river_film`: en tres mundos y con los cauces llenos, donde el río pasa a ras del suelo (los bancos de grava
  del trenzado) hay lámina y su nivel es el del agua; en lo hondo, en los bancos de más de 15 cm y en un cauce seco o
  helado, no;
- `test_buoyancy_equilibrium`: una caja de 8 × 2,5 m y 6 t queda a flote en su calado (0,3 m) sin oscilaciones que
  crezcan, duerme quieta y despierta si el agua sube 0,2 m; una superficie ladeada la escora con ella (0,01 rad);
  desde el aire o del fondo queda a flote, sin NaN, también con pasos de 0,1 s; la corriente la arrastra a la
  velocidad del agua;
- `test_waterfall_no_gap`: en tres mundos y en verano, cada cascada con agua tiene su cortina de la cresta al pie y
  su pie llega al agua que la recibe o pasa de ella.
