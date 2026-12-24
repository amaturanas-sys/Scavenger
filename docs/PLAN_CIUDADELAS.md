# Plan: las ciudadelas del mundo, por cultura y región (v0.20.0)

Pedido del usuario (23 de diciembre de 2026), con seis vistas aéreas de referencia
(`arte/fuentes/mundo/ciudadelas/`, su procedencia en `ciudadelas.json`):

> «These top view aereal images are rendering of different citadels, with distinct cultural styles and biome. These
> must inform the new Citadel building mechanics for the Game. Pay special attention to the stairways, towers, wall
> guarding platforms and the interior of the fortifications.»

Lo que eligió el usuario:

- **Las del mundo:** las capitales y los fuertes que arma el mundo cambian de forma, torres, escaleras, adarves e
  interior según su cultura y su región. No son obras del jugador.
- **Cada región, con su vista:**

  | Región | La ciudadela | La vista |
  |---|---|---|
  | La estepa | el anillo de madera con su foso, las yurtas y el fogón en el medio | `estepa_anillo.jpg` |
  | El bosque | la empalizada ovalada de troncos con sus casas de troncos | `bosque_empalizada.jpg` |
  | El altiplano | la fortaleza de piedra sobre la cresta nevada | `altiplano_cresta.jpg` |
  | Los fiordos | la fortaleza de piedra en el promontorio, con torres redondas y paso elevado | `fiordos_promontorio.jpg` |
  | El desierto | el doble recinto de adobe junto al oasis | `desierto_doble_recinto.jpg` |
  | Los fuertes de la estepa seca | el fuerte de adobe con terrazas y tinajas | `estepa_seca_terrazas.jpg` |

- **El interior, con los modelos del usuario:** los manda como los de las murallas y entran a medida que llegan.
  Mientras tanto quedan las casas de hoy (los kits de vóxeles) y las yurtas, que ya son modelo. Llegaron trece (24 de
  diciembre de 2026, de imágenes de Gemini): las casas del bosque, del altiplano y de los fiordos, la carreta-casa, el
  salón del jarl, el palacio de adobe, el granero sobre postes, el templo del fuego de piedra, el cuartel de adobe y las
  cuatro piezas de abajo ([MODELOS_CIUDADES.md](MODELOS_CIUDADES.md), «Lo que ya llegó»).

Antes (v0.19.1) todas las capitales eran el mismo polígono de 12 torres a 42 m, con cuatro puertas acodadas a 15, 105,
195 y 285 grados y cuatro escaleras, y los fuertes, un cuadrado de cuatro torres.

**Dónde va (v0.20.0):** las cinco fases están hechas, con sus pruebas (`test_ciudadelas`, y `test_murallas` y
`test_murallas_fuertes` con los valores nuevos). Lo
que falta espera los modelos del usuario (abajo) o una decisión suya:
- el paso elevado de los fiordos: hecho después de la v0.20.0. El usuario pidió llevar la capital de los fiordos a la
  costa (24 de diciembre): va en la costa (`fjord_cape`, `src/sim/world.c`, con su prueba `test_capital_fiordos_costa`)
  y se llega por una calzada de losas (abajo, fase 3). Primero fue en un promontorio, como su vista; el mismo día el
  usuario pidió las ciudadelas y los fuertes en llano, y la eligió en lo más llano de la costa, sin promontorio
  (`flat_settle`, `test_ciudadelas_en_llano`; [MUNDO.md](MUNDO.md), «Las capitales y los fuertes, en llano»);
- las terrazas de los fuertes de la estepa seca, la torre redonda, el torreón y la torre de la puerta de los fiordos:
  hechos con sus modelos (24 de diciembre de 2026; `test_murallas_fiordos_terrazas`). Las tinajas, con el suyo.
- «La estepa seca» son los fuertes de la estepa (los dos de cada mundo).

---

## Fase 1. La línea de cada ciudadela (`src/sim/army.c`, con sus pruebas): hecha

- **La línea** (`CityWall`, en `src/sim/army.h`): las torres en orden, desde el centro, qué tramo lleva cada puerta y
  si las puertas llevan antemuro. Sale del mundo, siempre igual para la misma semilla (`city_line_plan`): de la
  región, del relieve (capa 2) y del agua (capa 3), sin cambiarlos.
  - **La estepa:** el anillo de hoy (12 torres a 42 m, cuatro puertas con su antemuro).
  - **El bosque:** un óvalo de 10 torres (45 × 32 m) con el eje largo a lo largo de la ladera, dos puertas en las
    puntas del eje corto y sin antemuro.
  - **El altiplano:** 12 torres que siguen lo alto del terreno (el muro va donde el suelo no cae más de unos metros
    desde el centro), alargado a lo largo de la cresta; dos puertas, en las puntas, con su antemuro.
  - **Los fiordos:** 10 torres que siguen lo alto del terreno, más redondo; una puerta, hacia donde se llega mejor.
  - **El desierto:** el recinto de afuera, cuadrado, de 12 torres (las esquinas y dos junto a cada puerta), con dos
    puertas en lados opuestos y el lado sin puerta hacia el agua más cercana.
  - Todo dentro de la huella de la capital (`WORLD_FOOT_CAPITAL`, 50 m): los lugares no se mueven.
- **El asedio, con la línea de cada ciudad:** cruzar la muralla, las puertas y su estado, las escalas por tramo, el
  rodeo por las puertas (`city_route`), lo que choca (`city_wall_hit`) y quién está adentro. Las funciones de hoy
  quedan como las del anillo de la estepa (las usan sus pruebas).
- **El juego** (`src/game/city_game.c`) usa la línea de cada capital: la guardia de las puertas, las escalas, la
  antorcha, la trepa, la salida de la guarnición y lo que corta el paso.
- **Pruebas nuevas:** cada línea, cerrada y en orden; dentro de la huella; los muros en seco; desde afuera se llega
  adentro por cada puerta y no por el muro; el rodeo pasa por las puertas en todas las capitales de varios mundos.

## Fase 2. Las piezas de cada cultura (`src/sim/murallas.c`): hecha

- **Las torres y los muros** sobre la línea, de la región: la empalizada y las torres de madera en la estepa, el muro
  de piedra y las torres de madera en el bosque, la piedra en el altiplano y en los fiordos (las torres redondas,
  cuando llegue su modelo), el adobe en el desierto.
- **Las escaleras, por cultura** (la escalera de madera de hoy; las de piedra y de adobe, cuando lleguen sus modelos):
  - la estepa, una en cada tramo de muro, a lo largo del muro;
  - el bosque, derechas hacia adentro, en tramos alternados;
  - el altiplano y los fiordos, largas contra el muro, en algunos tramos;
  - el desierto, junto a las esquinas, en los dos recintos.
- **El desierto, el recinto de adentro:** un cuadrado más chico, con sus torres y dos puertas siempre abiertas, frente a
  las dos de afuera. Choca y se camina como el de afuera, pero no es la línea del asedio.
- **La prueba de las murallas** (`test_murallas`) pasa a contar lo de cada cultura: las torres, las puertas y las
  escaleras de su línea, con las mismas comprobaciones (las pruebas no se recortan: cambian sus valores).

## Fase 3. El interior y lo de afuera: hecha, menos el paso elevado

- **El trazado** (`city_layout`) lee la línea: las casas, adentro; los campos y los corrales, afuera.
  - La estepa: las yurtas en anillo alrededor del fogón de la plaza, y las casas en el anillo de afuera.
  - El bosque: las casas sueltas por el recinto, el salón en el medio y corrales cercados.
  - El altiplano y los fiordos: las casas a lo largo del eje largo.
  - El desierto: el palacio y los graneros en el recinto de adentro; las casas, entre los dos muros.
- **El foso** de la estepa y del bosque: una franja de tierra oscura afuera del muro, con su hueco frente a cada
  puerta (en el color del suelo, sin cavar el relieve).
- **El paso elevado** de los fiordos: la capital, en la costa (de toda la costa de su región, el lugar más llano con la
  huella en seco y el mar a 120 m en al menos un cuarto de las direcciones), y su calzada de piedra: 50 m de losas con
  su cordón, de la puerta hacia la tierra alta. La capital sigue en tierra, así que no hizo falta el puente: la calzada
  va pegada al suelo (`draw_causeway`, `src/game/city_game.c`).
- **El templo del fuego** queda en las aldeas: en las ciudadelas, entre las casas sueltas, no cabe (vuelve con su
  modelo).
- **Las formaciones de roca** (las del desierto, del altiplano y de la costa) ya no caen en los pueblos ni en sus
  campos, como los árboles.

## Fase 4. Los fuertes: hecha, con las terrazas

- **Los de la estepa seca** (los de la estepa): de adobe, un polígono de 8 a 10 torres sobre su loma, la puerta entre
  dos torres, y dos terrazas atrás con su escalera hacia la puerta (su modelo llegó el 24 de diciembre de 2026); las
  tinajas, cuando llegue el suyo.
- **Los de las demás regiones:** su recinto, al estilo de su capital y más chico. Las fortalezas derruidas, lo mismo,
  roto.

## Fase 5. Capturas, documentos y versión: hecha (v0.20.0)

- `--ir ciudadela-<región>` desde arriba, junto a cada vista; `docs/MUNDO.md` y `docs/CAPTURAS.md`; todas las pruebas
  de cero; la versión (v0.20.0) con el OK del usuario.

---

## Los modelos que faltan (los manda el usuario)

Para que cada ciudadela quede como su vista. La lista entera, con sus ids del inventario, sus medidas y un prompt para
cada imagen (Gemini) antes del 3D (Hunyuan), está en [MODELOS_CIUDADES.md](MODELOS_CIUDADES.md). Hasta que lleguen,
queda lo de hoy:

- ~~la torre redonda de piedra (los fiordos) y el torreón redondo~~: llegaron, con la torre de la puerta;
- las escaleras de piedra y de adobe;
- las casas: ~~de troncos (el bosque), la casa larga de piedra con techo de pasto (los fiordos), de piedra con techo de
  lajas (el altiplano)~~ (llegaron) y de adobe de techo plano (el desierto y los fuertes);
- el salón o palacio de cada cultura (llegaron el del jarl y el de adobe);
- el granero abovedado y el depósito con tinajas (llegó el granero sobre postes);
- el pozo o la cisterna redonda;
- ~~la terraza con su muro de contención y su escalera ancha~~: llegó;
- la rampa de tablas sobre el foso.
