# Los modelos que faltan para las ciudades

Pedido del usuario (24 de diciembre de 2026): la lista de los modelos que faltan para las ciudades, para generar sus
imágenes en **Gemini** y, a partir de ellas, los modelos 3D en **Hunyuan**. Las capitales y las aldeas se armaban con
los kits de vóxeles (`src/sim/buildkit.c`), salvo las piezas de las murallas (los modelos del usuario, v0.19.0) y las
yurtas de la capital de la estepa (v0.20.0). Cada modelo de esta lista reemplaza un kit, o completa lo que su vista pide
(`arte/fuentes/mundo/ciudadelas/`, `docs/PLAN_CIUDADELAS.md`); los trece que ya llegaron están en «Lo que ya llegó»,
abajo, y los demás siguen con el kit.

Todos tienen su fila en `assets/inventario.tsv` (estado `pendiente`), con sus medidas y su presupuesto de triángulos:
`python3 tools/modelos/modelos.py estado <id>` los muestra. Los tramos de muralla para las laderas, también (abajo, 6).

## Cómo pedirlos

- **Una sola vista por imagen,** de tres cuartos desde el frente (la puerta o el lado de afuera hacia quien mira). Nunca
  la hoja de tres vistas: Hunyuan, como TRELLIS, arma un modelo por cada vista (`.claude/skills/modelos/SKILL.md`).
- **El objeto entero y solo,** sobre fondo gris claro liso, sin suelo, sin gente, sin texto. Formas claras y materiales
  mates: la tubería lo baja a low-poly con colores planos.
- **La época:** la Edad del Hierro de Eurasia, cada cultura con lo suyo (la estepa escita y xiongnu, la taiga del
  bosque, el altiplano de piedra, los fiordos, los oasis de adobe). Nada que imite a gente, marcas o juegos reales.
- **Traerlo,** con el enlace del GLB de Hunyuan (o el archivo), después de pintarlo desde su imagen (abajo, «Lo que ya
  llegó»): `python3 tools/modelos/modelos.py traer <id> --url "<enlace>" --fuente otro --girar 90 --textura 256
  --alisar 0.25` (los edificios, con su color igualado: `tools/modelos/ciudades.py`). `--alisar` es para la arquitectura:
  aplana lo rugoso de menos de 25 cm conservando las aristas, y el relieve que se aplana queda en la textura. El frente queda hacia **+X** (si la imagen era de
  frente, suele ser `--girar 90`); mirarlo con `./estepa --ver <id>`.
- **Las medidas** van como en el inventario: ancho (de lado a lado, visto de frente) × alto × largo (de frente a
  fondo), en metros. Son las de los kits que reemplazan, y el trazado no se mueve: si un modelo queda más grande que su
  lugar, el juego lo achica lo justo para que no pise a sus vecinas (`city_fit_houses`; [MUNDO.md](MUNDO.md), «Los
  edificios, modelos»).

Los prompts terminan todos igual; acá va entero cada uno, para copiar y pegar.

## Lo que ya llegó

El 24 de diciembre de 2026 el usuario subió trece imágenes de Gemini y sus mallas de Hunyuan3D, sin color
(hy3d-model_15 a 27). Cada malla se pintó desde su imagen con Hunyuan3D-2 Paint, en la CPU de este entorno
(`tools/modelos/hunyuan_pintar.py --murallas` y `--ciudades`), y entró al juego con su textura horneada de 256 px. Sus
fuentes, con su procedencia: `arte/fuentes/murallas` (`murallas.json`) y `arte/fuentes/ciudades` (`ciudades.json`).

| Modelo | Malla | Dónde va |
|---|---|---|
| `estructura.muralla.torre_redonda` | 15 | las torres de la capital y de los fuertes de los fiordos (`src/sim/murallas.c`) |
| `estructura.muralla.torreon_redondo` | 16 | en la torre de la línea de la capital de los fiordos opuesta a su puerta |
| `estructura.muralla.torre_puerta` | 17 | la puerta de la capital y de los fuertes de los fiordos: se pasa por su medio |
| `estructura.muralla.terraza_adobe` | 18 | dos en cada fuerte de la estepa seca, atrás, con su escalera hacia la puerta |
| `estructura.vivienda.cabana_troncos` | 19 | las casas del bosque |
| `estructura.vivienda.casa_piedra_lajas` | 20 | las casas del altiplano |
| `estructura.vivienda.casa_larga_piedra` | 21 | las casas de los fiordos |
| `estructura.vivienda.carro_yurta` | 22 | las carretas-casa de la estepa |
| `estructura.palacio.salon_jarl` | 23 | el palacio de la capital de los fiordos |
| `estructura.palacio.palacio_adobe` | 24 | el palacio de la capital del desierto |
| `estructura.almacen.granero_postes` | 25 | los graneros, salvo en el desierto |
| `estructura.templo.fuego_piedra` | 26 | el templo del fuego de las aldeas del altiplano |
| `estructura.taller.cuartel_adobe` | 27 | el cuartel de la capital del desierto |

Las piezas de las murallas se cortan y se miden con `tools/modelos/murallas.py` (`cortar`, `medidas` y, para
`src/sim/murallas.inc`, sin argumentos), como las demás. Los edificios, con `tools/modelos/ciudades.py --traer`: lleva el
color de cada pintada al de su imagen (en Lab, sin el fondo gris: Hunyuan3D-2 Paint las deja de 5 a 13 puntos de L más
oscuras), la gira con su frente a +X y la trae; en el juego entran por su id en `CITY_MODELS` (`src/game/city_game.c`).
La yurta común (que ya estaba) va ahora también en las aldeas de la estepa. La casa larga de piedra mide 11 m y la de
lajas, 8, y los lotes se trazaron para las del kit: cada casa se achica lo justo para dejar 1 m hasta sus vecinas
(`city_fit_houses`, `src/sim/city.c`), y en las aldeas quedan de 7,7 y 7,1 m; en una capital, la que tendría que quedar
a menos de 0,65 no va (una de cada seis en los fiordos).

---

## 1. Las piezas de las murallas que faltan

Van con las del usuario (`estructura.muralla.*`, `src/sim/murallas.c`): mismas alturas de adarve y de almenas.

### Torre redonda de piedra (los fiordos)
`estructura.muralla.torre_redonda` · 6.47 × 8.4 × 6.5 m · 1200 triángulos · reemplaza a la torre cuadrada de piedra en
la capital de los fiordos, como en su vista.
```
A single round defensive tower of dry-stacked grey stone from a Norse-style coastal fortress, about 8 meters tall and 6.5 meters wide, hollow top platform with a low crenellated parapet, a small wooden door at ground level facing the viewer, narrow arrow slits, moss and lichen on the stones, three-quarter front view, the whole tower visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Torreón redondo (los fiordos)
`estructura.muralla.torreon_redondo` · 12 × 14 × 12 m · 2000 triángulos · el torreón grande dentro de la ciudadela de
los fiordos (en su vista, el círculo grande junto a la muralla).
```
A single large round stone keep of a Norse-style coastal citadel, about 14 meters tall and 12 meters in diameter, thick dry-stone walls, a ring of battlements on top, a wooden door at the base with a short stone stair, a few small windows, turf and moss in the joints, three-quarter front view, the whole keep visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Torre de la puerta (los fiordos)
`estructura.muralla.torre_puerta` · 9 × 10 × 6 m · 1500 triángulos · la torre cuadrada con el portón por donde entra la
calzada de piedra de la capital de los fiordos.
```
A single square stone gatehouse tower of a Norse-style coastal fortress, about 10 meters tall and 9 meters wide, a large arched gateway through its base with heavy wooden double doors, a walkway with a crenellated parapet on top, dry-stacked grey stone with moss, three-quarter front view, the whole gatehouse visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Escalera de piedra (el altiplano y los fiordos)
`estructura.muralla.escalera_piedra` · 8.19 × 6.05 × 2.4 m · 1000 triángulos · la escalera larga contra el muro, como la
de madera de hoy, pero de piedra.
```
A single straight stone staircase built against the inside of a fortress wall, about 8 meters long and 6 meters high at the top landing, solid dry-stone masonry base, wide flat steps rising along its length to a small landing, no railing, grey weathered stone, three-quarter front view, the whole staircase visible, isolated, centered, plain light gray background, no wall behind it, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Escalera de adobe (el desierto y los fuertes de la estepa)
`estructura.muralla.escalera_adobe` · 8.19 × 5.3 × 2.4 m · 1000 triángulos · contra el muro de adobe, junto a las
esquinas.
```
A single straight staircase made of sun-dried mud brick (adobe), built against the inside of a desert fortress wall, about 8 meters long rising to a landing 5 meters high, plastered ochre mud surface with a few exposed bricks, worn steps, three-quarter front view, the whole staircase visible, isolated, centered, plain light gray background, no wall behind it, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Rampa de tablas sobre el foso (la estepa y el bosque)
`estructura.muralla.rampa_tablas` · 4 × 1 × 8 m · 300 triángulos · frente a cada puerta, sobre el foso de tierra.
```
A single short wooden plank bridge, 4 meters wide and 8 meters long, made of thick rough-hewn planks on log beams, low log handrails on both sides, slightly arched, weathered brown wood, three-quarter front view, the whole bridge visible, isolated, centered, plain light gray background, no water, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Terraza de adobe con su escalera (los fuertes de la estepa seca)
`estructura.muralla.terraza_adobe` · 8 × 2.6 × 4 m · 600 triángulos · la terraza con su muro de contención y una escalera
ancha, como en `estepa_seca_terrazas.jpg`.
```
A single rectangular raised terrace of sun-dried mud brick, 8 meters wide, 4 meters deep and 2.6 meters high, with a battered retaining wall and a wide staircase of mud-brick steps running up its front, flat packed-earth top, ochre plaster, three-quarter front view, the whole terrace visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

---

## 2. Las casas

Una por cultura; las de la estepa son las yurtas (ya están). Van en los lotes de casa de cada capital y de sus aldeas.

### Cabaña de troncos (el bosque) — ya estaba en el inventario
`estructura.vivienda.cabana_troncos` · 6 × 4 × 5 m · 300 triángulos.
```
A single small log cabin from an Iron Age taiga village, walls of round notched pine logs, steep gabled roof of wooden shingles with moss, a low plank door with a carved lintel facing the viewer, a small smoke hole, three-quarter front view, the whole cabin visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Casa de piedra con techo de lajas (el altiplano)
`estructura.vivienda.casa_piedra_lajas` · 8 × 4.5 × 7 m · 400 triángulos.
```
A single highland stone house, thick dry-stone walls of grey fieldstone, a low pitched roof covered with flat slate slabs weighed down by stones, a small wooden door and one small window facing the viewer, a woven wool hanging over the door, three-quarter front view, the whole house visible, isolated, centered, plain light gray background, no ground, no snow, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Casa larga de piedra con techo de pasto (los fiordos)
`estructura.vivienda.casa_larga_piedra` · 11 × 4.5 × 6 m · 500 triángulos · la de la ciudadela, con la puerta en el lado
largo (la casa larga de madera de 18 m, `estructura.vivienda.casa_larga`, queda para las aldeas).
```
A single Norse-style longhouse, low walls of dry-stacked stone and turf, a thick curved roof covered with green grass turf, 11 meters long, the long side facing the viewer with a small wooden door near one end, slightly bowed walls, three-quarter front view, the whole longhouse visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Casa de adobe (el desierto y los fuertes) — ya estaba en el inventario
`estructura.vivienda.casa_adobe` · 6 × 3.5 × 5 m · 250 triángulos.
```
A single small flat-roofed house of sun-dried mud brick from a Central Asian oasis town, smooth ochre plaster walls, wooden roof beams sticking out under the parapet, a small wooden door and a tiny window facing the viewer, a short ladder to the roof, three-quarter front view, the whole house visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Casa de adobe con patio (el desierto)
`estructura.vivienda.casa_adobe_patio` · 10 × 4 × 7 m · 500 triángulos · la casa grande de la capital del desierto, entre
los dos recintos.
```
A single oasis courtyard house of sun-dried mud brick, an L-shaped block of flat-roofed rooms around a small walled courtyard with a doorway facing the viewer, ochre plaster, wooden beam ends, a reed awning over part of the courtyard, three-quarter front view from slightly above, the whole house visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Carreta-casa (la estepa)
`estructura.vivienda.carro_yurta` · 3 × 2.8 × 6.8 m · 700 triángulos · la casilla de fieltro sobre ruedas, entre las
yurtas. Desde la v0.30.0 es la kibitka del usuario (`arte/fuentes/campamento`, `tools/modelos/campamento.py`), a 3 × 3.5 × 5
m y 1.600 triángulos.
```
A single nomad house-wagon of the Scythian steppe, a small domed felt yurt-like cabin mounted on a heavy wooden cart with four solid spoked wheels and a long draw pole toward the viewer, white and brown felt with red woven bands, three-quarter front view, the whole wagon visible, isolated, centered, plain light gray background, no animals, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Yurta del jefe (las aldeas de la estepa) — ya estaba en el inventario
`estructura.vivienda.yurta_jefe` · 7 × 3.4 × 7 m · 600 triángulos · la del jefe de cada aldea.
```
A single large Scythian chief's yurt, round wooden lattice walls covered in thick white felt with red and blue woven bands, a domed roof with a wooden crown ring and a horsehair standard on a pole beside the door, a carved wooden door facing the viewer, three-quarter front view, the whole yurt visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

---

## 3. Los palacios

El del medio de cada capital, en su lote de 13 × 14 m, con la puerta hacia la plaza.

### La orda del kan (la estepa)
`estructura.palacio.orda_kan` · 13 × 7 × 14 m · 1500 triángulos.
```
A single great royal yurt of a Scythian khan standing on a low square wooden platform with steps at the front, round felt walls in white with gold and red patterned bands, a high domed roof with a gilded crown ring, horsehair standards and a carved gilded door facing the viewer, three-quarter front view from slightly above, the whole palace visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### El salón de troncos (el bosque)
`estructura.palacio.salon_troncos` · 13 × 8.5 × 14 m · 1500 triángulos.
```
A single great hall of a taiga prince, built of massive horizontal pine logs, a tall steep gabled roof of wooden shingles with carved animal-head finials on the gable ends, a covered porch on carved posts in front of the main door facing the viewer, three-quarter front view from slightly above, the whole hall visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### La sala de columnas (el altiplano)
`estructura.palacio.salon_piedra` · 13 × 9 × 14 m · 1500 triángulos.
```
A single highland lord's hall of grey stone standing on a stone terrace with a wide front staircase, thick walls with small windows, a portico of squat stone columns at the entrance facing the viewer, a low roof of slate slabs, colorful woven banners by the door, three-quarter front view from slightly above, the whole hall visible, isolated, centered, plain light gray background, no ground, no snow, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### El salón del jarl (los fiordos)
`estructura.palacio.salon_jarl` · 13 × 8.5 × 14 m · 1500 triángulos.
```
A single Norse-style jarl's mead hall, low stone and timber walls, a tall curved roof covered with grass turf, carved dragon-head ridge ends, a large carved wooden door under a small porch facing the viewer, round shields hanging beside the door, three-quarter front view from slightly above, the whole hall visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### El palacio de adobe con patio (el desierto)
`estructura.palacio.palacio_adobe` · 13 × 7.5 × 14 m · 1800 triángulos.
```
A single oasis king's palace of sun-dried mud brick, a square block of flat-roofed halls around an inner courtyard, a monumental gateway with a tall arched portal and two small towers facing the viewer, a small dome over the throne hall, ochre plaster with carved wooden screens and blue-painted trim, three-quarter front view from slightly above, the whole palace visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

---

## 4. Los talleres: la fundición, el cuartel y la carpintería

Uno de cada por material: la madera (la estepa y el bosque), la piedra (el altiplano y los fiordos) y el adobe (el
desierto). Van en los tres barrios de cada capital.

### Fundición de madera
`estructura.taller.forja_madera` · 6 × 5 × 6.5 m · 800 triángulos.
```
A single Iron Age smithy under an open timber shed with a thatched roof, a clay bloomery furnace with a leather bellows, an anvil on a tree stump, a rack of tongs and hammers, a pile of charcoal, three-quarter front view, the whole smithy visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Fundición de piedra
`estructura.taller.forja_piedra` · 6 × 5 × 6.5 m · 800 triángulos.
```
A single Iron Age stone smithy, low dry-stone walls with an open front facing the viewer, a slate roof, a stone hearth with a tall stone chimney, a clay furnace and bellows inside, an anvil and tools on a bench, three-quarter front view, the whole smithy visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Fundición de adobe
`estructura.taller.forja_adobe` · 6 × 3.5 × 6.5 m · 800 triángulos.
```
A single oasis smithy of sun-dried mud brick, a walled yard with a reed-covered awning, a round clay furnace with a bellows, an anvil and quenching trough, stacked metal ingots, ochre plaster, three-quarter front view from slightly above, the whole smithy visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Cuartel de madera
`estructura.taller.cuartel_madera` · 10 × 4.5 × 6.5 m · 900 triángulos.
```
A single Iron Age barracks, a long low timber building with a thatched roof, the long side facing the viewer with a door in the middle, a rack of spears and round wooden shields along the front wall, three-quarter front view, the whole barracks visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Cuartel de piedra
`estructura.taller.cuartel_piedra` · 10.5 × 4 × 6.5 m · 900 triángulos.
```
A single long stone barracks, dry-stone walls, a low slate or turf roof, the long side facing the viewer with a heavy wooden door in the middle, a rack of spears and round shields by the door, three-quarter front view, the whole barracks visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Cuartel de adobe
`estructura.taller.cuartel_adobe` · 10 × 4 × 6 m · 900 triángulos.
```
A single long barracks of sun-dried mud brick from a desert oasis fortress, flat roof with a low parapet, the long side facing the viewer with an arched door in the middle, a spear rack and wicker shields along the wall, ochre plaster, three-quarter front view, the whole barracks visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Carpintería de madera
`estructura.taller.carpinteria_madera` · 6 × 4.5 × 6.5 m · 800 triángulos.
```
A single Iron Age carpenter's workshop, an open timber shed with a thatched roof, a sawhorse with a half-sawn log, stacked planks and logs, a spoked cart wheel leaning on a post, tools hanging on the back wall, three-quarter front view, the whole workshop visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Carpintería de piedra
`estructura.taller.carpinteria_piedra` · 6 × 4.5 × 6.5 m · 800 triángulos.
```
A single carpenter's workshop with low dry-stone walls and a timber roof covered with slate, an open front facing the viewer, a workbench, a sawhorse, stacked planks and a boat rib frame, three-quarter front view, the whole workshop visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Carpintería de adobe
`estructura.taller.carpinteria_adobe` · 6 × 3 × 6.5 m · 800 triángulos.
```
A single oasis carpenter's yard with mud-brick walls and a palm-frond awning on wooden posts, a workbench, a sawhorse, stacked poplar planks and a wooden plough, three-quarter front view from slightly above, the whole workshop visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

---

## 5. Los graneros, el templo y lo demás

### Granero sobre postes (la estepa, el bosque, el altiplano y los fiordos)
`estructura.almacen.granero_postes` · 2.2 × 4 × 3 m · 400 triángulos.
```
A single small raised granary of timber, a wooden storehouse on four tall posts with flat stone caps against rats, plank walls, a steep thatched roof, a small door with a notched log ladder facing the viewer, three-quarter front view, the whole granary visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Granero de silos abovedados (el desierto)
`estructura.almacen.granero_silos` · 5.5 × 3.2 × 4 m · 500 triángulos.
```
A single oasis granary of sun-dried mud brick, a row of three domed beehive-shaped grain silos joined by a low wall, small hatches near the top reached by short ladders, ochre plaster, three-quarter front view, the whole granary visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Templo del fuego de piedra (las aldeas del altiplano)
`estructura.templo.fuego_piedra` · 7 × 5.5 × 8 m · 1200 triángulos.
```
A single small Iron Age fire temple of grey stone, cross-shaped plan, a square central chamber with a stepped roof and an opening for the smoke, a stone fire altar visible through the arched door facing the viewer, colorful prayer banners on a pole, three-quarter front view from slightly above, the whole temple visible, isolated, centered, plain light gray background, no ground, no snow, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Templo del fuego de adobe (las aldeas del desierto)
`estructura.templo.fuego_adobe` · 7 × 6 × 8 m · 1200 triángulos.
```
A single small Zoroastrian-style fire temple of sun-dried mud brick from a Central Asian oasis, cross-shaped plan with four arched porches, a square central chamber under a small dome, a stone fire altar seen through the front arch facing the viewer, ochre plaster, three-quarter front view from slightly above, the whole temple visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Las tinajas (los fuertes de la estepa seca y el desierto)
`estructura.almacen.tinajas` · 2.4 × 1.3 × 2.4 m · 300 triángulos.
```
A single group of five large clay storage jars for grain and water, terracotta amphora-like pithoi of different sizes standing together, two with wooden lids, one half buried, earthy red-brown clay, three-quarter front view, the whole group visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### El pozo (todas las culturas)
`estructura.almacen.pozo` · 2.2 × 2.6 × 2.2 m · 300 triángulos.
```
A single round village well, a low ring wall of fieldstones, a wooden frame with a crossbar and a rope winch, a wooden bucket on the rim, three-quarter front view, the whole well visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### El aljibe (el desierto y la estepa seca)
`estructura.almacen.aljibe` · 4 × 2.5 × 4 m · 400 triángulos.
```
A single desert water cistern of sun-dried mud brick, a low round domed structure over an underground reservoir, a small arched opening with steps going down facing the viewer, two small wind vents on the dome, ochre plaster, three-quarter front view from slightly above, the whole cistern visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### El espantapájaros (los campos)
`estructura.campo.espantapajaros` · 1.5 × 2 × 0.4 m · 200 triángulos · hoy se dibuja con formas sueltas
(`src/game/city_game.c`).
```
A single field scarecrow, a wooden pole with a crossbar for arms, an old patched woolen tunic and a rope belt, a head of tied straw bundle with a wide straw hat, straw sticking out of the sleeves, three-quarter front view, the whole scarecrow visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

---

## 6. Los tramos de muralla para las laderas

Pedido del usuario (24 de diciembre de 2026, con dos capturas): en una ladera, cada tramo de muralla queda a la altura
de su suelo y la muralla sube en escalones. El adarve se corta entre un tramo y el siguiente, y al pie quedan huecos o
piezas enterradas. Las capitales y los fuertes van a lo más llano que haya cerca, pero en los fiordos y en el altiplano
siempre queda desnivel: en la región de los fiordos, ningún lugar de 94 m tiene menos de 4 m. Estas piezas suben de un
tramo llano a otro más alto sin cortar el adarve, y llegan hasta el suelo.

Son para las tres familias de muro que hay: la empalizada (la estepa y el bosque), el muro de piedra (el altiplano y
los fiordos) y el muro de adobe (el desierto y los fuertes de la estepa seca). De cada una, cuatro piezas:
- **La pendiente:** sube un cuarto de su largo (14°). El adarve es una rampa pareja.
- **La escalonada:** sube la mitad de su largo (27°). El adarve es una escalera, con un descanso en cada punta.
- **El quiebre:** un machón corto, donde un tramo llano se junta con uno en pendiente, o dos pendientes distintas. Tapa
  la junta y deja un descanso a la altura del adarve.
- **El zócalo:** un bloque de cimiento con la cara de afuera en talud. Va debajo del muro donde el suelo baja, y se
  apila hacia abajo, como los cimientos de las pilas de los puentes.

Además de lo de arriba («Cómo pedirlos»):
- **Con la imagen del tramo llano adjunta en Gemini,** como referencia: `arte/fuentes/murallas/imagenes/empalizada.jpg`,
  `muro_piedra.jpg` o `puerta_adobe.jpg`, según la familia. El prompt la nombra («the attached level wall section»), y
  así salen con las mismas piedras, maderas, colores y proporciones.
- **Vistas desde adentro,** del lado del adarve, de tres cuartos y un poco desde arriba, con el muro subiendo de
  izquierda a derecha: se ve el adarve entero, que es lo que el juego mide para caminar arriba. Basta una mano: el juego
  la refleja para los tramos que bajan.
- **Las dos puntas, cortadas a plomo** y con el mismo corte que el tramo llano: así se juntan con él sin costura.
- **El pie sigue la pendiente,** sin plataforma ni suelo debajo.

**Lo que llegó** (el mismo 24 de diciembre, de imágenes de Gemini y mallas de Hunyuan3D: `arte/fuentes/murallas`, con su
procedencia en `murallas.json`): la empalizada en pendiente, las tres escalonadas y los tres quiebres, y de paso dos
mallas mejoradas, la de la empalizada (`hy3d-model_36`) y la de la torre de piedra (`hy3d-model_35`, ahora redonda). Ya
van en el juego (`docs/MUNDO.md`, «Las murallas», «Cada tramo»): la escalonada donde el suelo sube como ella, con sus
quiebres, y la empalizada de ladera; en lo demás, los muros llanos en rampa. Faltan las mallas de la pendiente de piedra
y la de adobe y las de los zócalos: de la pendiente de piedra, la de adobe y los zócalos de la empalizada y de la piedra
llegaron las imágenes (`arte/fuentes/murallas/imagenes`); del zócalo de adobe, nada. Sin zócalos, una pieza que flotaría
se baja y se entierra del lado alto.

### Empalizada en pendiente (la estepa y el bosque)
`estructura.muralla.empalizada_pendiente` · 8.4 × 6.8 × 3.7 m · 1000 triángulos · sube 2,1 m en sus 8,4.
```
A single sloped section of an Iron Age earth-and-timber rampart wall built up a hillside, in exactly the same style, materials and proportions as the attached level wall section: 8.4 meters long and 3.7 meters deep, the whole section rising evenly by 2.1 meters from its lower left end to its upper right end; an earthen bank faced with fitted fieldstones on the outer side, a continuous wooden plank walkway along the top that ramps up smoothly with the slope (no steps), a palisade of sharpened vertical logs along the outer edge whose pointed tops follow the slope, a simple wooden handrail along the inner edge, timber posts and braces under the inner side of the walkway, the bottom of the bank following the same slope; both ends cut clean and vertical with exactly the same cross-section as the level section, so it joins a level section at each end; three-quarter view from the inner walkway side and slightly above, the whole section visible, isolated, centered, plain light gray background, no ground, no hillside, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Empalizada escalonada (la estepa y el bosque)
`estructura.muralla.empalizada_escalonada` · 8.4 × 8.9 × 3.7 m · 1200 triángulos · sube 4,2 m en sus 8,4.
```
A single steep section of an Iron Age earth-and-timber rampart wall climbing a hillside, in exactly the same style, materials and proportions as the attached level wall section: 8.4 meters long and 3.7 meters deep, the whole section rising by 4.2 meters from its lower left end to its upper right end; an earthen bank faced with fitted fieldstones on the outer side, the walkway along the top built as a broad wooden staircase of plank steps with a short level landing at each end, a palisade of sharpened vertical logs along the outer edge whose tops step up in groups with the stairs, a wooden handrail along the inner edge, timber posts and braces under the inner side, the bottom of the bank following the slope in steps; both ends cut clean and vertical with exactly the same cross-section as the level section, so it joins a level section at each end; three-quarter view from the inner walkway side and slightly above, the whole section visible, isolated, centered, plain light gray background, no ground, no hillside, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Descanso de la empalizada (la estepa y el bosque)
`estructura.muralla.empalizada_quiebre` · 2.5 × 5.7 × 4.2 m · 500 triángulos · el quiebre: entre un tramo llano y uno en
pendiente.
```
A single joint platform for an Iron Age earth-and-timber rampart wall, in exactly the same style and materials as the attached level wall section: a square block 2.5 meters wide and 4.2 meters deep, a stone-faced earthen base with a flat plank landing on top at the height of the walkway, four thick corner posts rising one meter above the palisade, the palisade of sharpened logs wrapping its outer side, open on the left and right where the wall sections join it, meant to sit where a level wall section meets a sloped one; three-quarter view from the inner side and slightly above, the whole block visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Zócalo de la empalizada (la estepa y el bosque)
`estructura.muralla.empalizada_zocalo` · 8.4 × 2.5 × 4 m · 400 triángulos · debajo de la empalizada donde el suelo baja.
```
A single footing block for an Iron Age earth-and-timber rampart wall, in exactly the same style and materials as the stone-faced bank of the attached level wall section: 8.4 meters long, 2.5 meters high and 4 meters deep, a solid bank of packed earth faced with fitted fieldstones on its battered outer face, a flat top on which the wall stands, vertical ends, meant to be placed under the wall where the hillside drops away and stacked downward when needed; three-quarter front view of its outer face, the whole block visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Muro de piedra en pendiente (el altiplano y los fiordos)
`estructura.muralla.muro_piedra_pendiente` · 8.4 × 7.8 × 2.6 m · 900 triángulos · sube 2,1 m en sus 8,4.
```
A single sloped section of an Iron Age dry-stone fortress wall built up a hillside, in exactly the same style, materials and proportions as the attached level wall section: 8.4 meters long and 2.6 meters thick, the whole section rising evenly by 2.1 meters from its lower left end to its upper right end; grey stone masonry with rows of protruding square timber beam ends, a walkway on top between two low stone parapets capped with timber beams, the walkway, both parapets and their timber caps all ramping up smoothly with the slope (no steps), the stone courses level with small steps where they meet the sloped top, the bottom resting on a stepped stone footing that follows the slope; both ends cut clean and vertical with exactly the same cross-section as the level section, so it joins a level section at each end; three-quarter view from the inner walkway side and slightly above, the whole section visible, isolated, centered, plain light gray background, no ground, no hillside, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Muro de piedra escalonado (el altiplano y los fiordos)
`estructura.muralla.muro_piedra_escalonado` · 8.4 × 9.9 × 2.6 m · 1200 triángulos · sube 4,2 m en sus 8,4.
```
A single steep section of an Iron Age dry-stone fortress wall climbing a hillside, in exactly the same style, materials and proportions as the attached level wall section: 8.4 meters long and 2.6 meters thick, the whole section rising by 4.2 meters from its lower left end to its upper right end; grey stone masonry with rows of protruding square timber beam ends, the walkway on top built as a stone staircase of broad steps with a short level landing at each end, the two low stone parapets and their timber caps stepping up in short level runs beside the stairs, the bottom resting on a stepped stone footing that follows the slope; both ends cut clean and vertical with exactly the same cross-section as the level section, so it joins a level section at each end; three-quarter view from the inner walkway side and slightly above, the whole section visible, isolated, centered, plain light gray background, no ground, no hillside, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Machón del muro de piedra (el altiplano y los fiordos)
`estructura.muralla.muro_piedra_quiebre` · 2.6 × 6.7 × 3.6 m · 500 triángulos · el quiebre: entre un tramo llano y uno en
pendiente.
```
A single square stone buttress pier for an Iron Age dry-stone fortress wall, in exactly the same style and materials as the attached level wall section: 2.6 meters wide along the wall and 3.6 meters deep, projecting half a meter beyond both faces of the wall, rising one meter above the parapets, with a small flat landing through its top at the height of the walkway, open on the left and right where the wall sections join it, timber beam ends and a timber cap like the wall, meant to sit where a level wall section meets a sloped one; three-quarter view from the inner side and slightly above, the whole block visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Zócalo del muro de piedra (el altiplano y los fiordos)
`estructura.muralla.muro_piedra_zocalo` · 8.4 × 2.5 × 3.2 m · 400 triángulos · debajo del muro donde el suelo baja.
```
A single footing block for an Iron Age dry-stone fortress wall, in exactly the same style and materials as the attached level wall section: 8.4 meters long, 2.5 meters high, 3.2 meters deep at the bottom narrowing to 2.8 meters at the top, large rough grey stones in level courses with a battered outer face, a flat top on which the wall stands, vertical ends, meant to be placed under the wall where the hillside drops away and stacked downward when needed; three-quarter front view of its outer face, the whole block visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Muro de adobe en pendiente (el desierto y los fuertes de la estepa seca)
`estructura.muralla.muro_adobe_pendiente` · 4.8 × 6.4 × 2.6 m · 700 triángulos · sube 1,2 m en sus 4,8.
```
A single sloped section of an Iron Age mud-brick (adobe) fortress wall built up a hillside, in exactly the same style, materials and proportions as the attached wall section, without its gate: 4.8 meters long and 2.6 meters thick, the whole section rising evenly by 1.2 meters from its lower left end to its upper right end; ochre plastered mud brick with shallow vertical pilasters, a crest of upright stepped merlons that step up one by one following the slope, a walkway behind them that ramps up smoothly (no steps), a grey stone socle at the base that steps up along the slope; both ends cut clean and vertical with exactly the same cross-section as the level section, so it joins a level section at each end; three-quarter view from the inner walkway side and slightly above, the whole section visible, isolated, centered, plain light gray background, no ground, no hillside, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Muro de adobe escalonado (el desierto y los fuertes de la estepa seca)
`estructura.muralla.muro_adobe_escalonado` · 4.8 × 7.6 × 2.6 m · 900 triángulos · sube 2,4 m en sus 4,8.
```
A single steep section of an Iron Age mud-brick (adobe) fortress wall climbing a hillside, in exactly the same style, materials and proportions as the attached wall section, without its gate: 4.8 meters long and 2.6 meters thick, the whole section rising by 2.4 meters from its lower left end to its upper right end; ochre plastered mud brick with shallow vertical pilasters, the walkway behind the parapet built as a staircase of mud-brick steps with a short level landing at each end, the crest of upright stepped merlons stepping up with the stairs, a grey stone socle at the base stepping up along the slope; both ends cut clean and vertical with exactly the same cross-section as the level section, so it joins a level section at each end; three-quarter view from the inner walkway side and slightly above, the whole section visible, isolated, centered, plain light gray background, no ground, no hillside, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Machón del muro de adobe (el desierto y los fuertes de la estepa seca)
`estructura.muralla.muro_adobe_quiebre` · 2.4 × 6.2 × 3.4 m · 500 triángulos · el quiebre: entre un tramo llano y uno en
pendiente.
```
A single square buttress pier for an Iron Age mud-brick (adobe) fortress wall, in exactly the same style and materials as the attached wall section, without its gate: 2.4 meters wide along the wall and 3.4 meters deep, projecting 0.4 meters beyond both faces of the wall, rising one meter above the merlons with its own crown of stepped merlons, a small flat landing through its top at the height of the walkway, open on the left and right where the wall sections join it, a grey stone socle at its base, meant to sit where a level wall section meets a sloped one; three-quarter view from the inner side and slightly above, the whole block visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

### Zócalo del muro de adobe (el desierto y los fuertes de la estepa seca)
`estructura.muralla.muro_adobe_zocalo` · 4.8 × 2 × 3 m · 300 triángulos · debajo del muro de adobe donde el suelo baja.
```
A single footing block of grey fieldstone for an Iron Age mud-brick (adobe) fortress wall, in exactly the same style and materials as the stone socle of the attached wall section: 4.8 meters long, 2 meters high and 3 meters deep, rough grey stones in level courses with a battered outer face, a flat top on which the adobe wall stands, vertical ends, meant to be placed under the wall where the hillside drops away and stacked downward when needed; three-quarter front view of its outer face, the whole block visible, isolated, centered, plain light gray background, no ground, no other objects, no people, no text, soft even daylight, clean readable shapes, matte materials
```

---

## Qué falta en el juego cuando lleguen

Los modelos entran por su id, sin código para registrarlos (`src/world/props.c`). Para que la ciudad los use en lugar de
los kits, alcanza con poner su id en `CITY_MODELS` (`src/game/city_game.c`), en su tipo del kit y su región: la casa,
el palacio y los talleres de cada cultura, el granero y el templo. Las piezas de las murallas nuevas van en
`src/sim/murallas.c` (su módulo al final de `MurallaModulo`, su corte en `tools/modelos/murallas.py` y su
`MurallaForma`, generada, como las demás).

Los tramos para las laderas (arriba, 6) ya se arman por el perfil de su suelo (`tramo`, en `src/sim/murallas.c`): los
muros en rampa de junta a junta y, donde el suelo sube como ella, la escalonada (reflejada, si baja) con su quiebre en
cada punta; la empalizada de ladera donde la empalizada sube. El adarve sigue de punta a punta (`muralla_adarve`, con
la rampa o los escalones de cada pieza, medidos de su GLB). Cuando lleguen, la pendiente de piedra y la de adobe irían
como la empalizada de ladera (en los muros de su cultura que suben), y los zócalos, debajo de las piezas que hoy se
entierran.
