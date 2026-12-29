# Plan: las bibliotecas de animales y humanoides, y la montura que anda

**Estado: las fases 1 y 2 están hechas y publicadas en la v0.17.5 (29/11). De la 3, las 67 personas están armadas,
con la textura pintada por partes y la espalda de las hojas del usuario, y la tropa y los enemigos ya las llevan en el
juego (v0.18.0, 1/12; ver «Lo hecho en la fase 3»). Faltan los demás lugares donde se dibuja gente. Después sigue la
4.** Se ejecutan por
fases y en este orden. Cada fase deja el juego compilando y la rama subida; la release, al cerrar cada bloque (ver «Orden
y tamaño», al final).

Lo pidió el usuario el 28/11: actualizar la biblioteca de animales y la de humanoides con lo que subió a la rama
`cline/modelos-animales` (carpeta `IMPORTED`), y que la montura del jugador ande con su animación (hoy se desliza).
Después decidió el detalle:
- todos los NPC humanos, con estas mallas sin tocar y con variantes de color;
- el equipo, solo para el jugador;
- las paletas de las ovejas y las liebres, y la marcha de la liebre;
- los props, el cofre y los peces.

Está en las fases 2, 3 y 4.

## Lo que trae la rama `cline/modelos-animales`

Son tres commits (`7f02cf9`, `12c82ae` y `81c3bcf`) sobre `f2a8e15`, el de *Better animals* que ya entró en la v0.17.3:

| Carpeta | Qué hay |
|---|---|
| `IMPORTED/Better animals/Modelos/27_11/` | 3 mallas: una liebre (`hy3d-model(1).glb`) y dos ovejas (`hy3d-model.glb` y `white_mesh.glb`) |
| `IMPORTED/Better animals/Modelos/CLEAN3~1.PNG` | La imagen de un pez, sin malla |
| `IMPORTED/CHARACTERS/MODELS/{27_11,28_11,282_11}/` | 68 mallas: 67 personas en pose T y un cofre decorado (`27_11/hy3d-model.glb`) |
| `IMPORTED/CHARACTERS/IMAGES/{27_11,28_11,282_11}/` | 78 imágenes de referencia de las personas: 2720×1536, de frente, en pose T sobre fondo verde |
| `IMPORTED/Props/Modelos/27_11/` | 6 mallas: un sable, un hacha, un odre, una coraza de escamas, un casco con almófar y una espada recta |

Cómo son las mallas (medidas el 28/11):
- **Todas salen de Hunyuan3D:** 5000 triángulos y unos 2500 vértices.
- **Solo traen posiciones:** no tienen normales, UV, color, textura, esqueleto ni animaciones.
- **Escala y orientación:** vienen normalizadas a unos 1,96 de lado mayor, con el frente hacia +Z.
- **Las personas** están en pose T: su ancho iguala su alto.

Las personas (según las imágenes):
- nómadas de la estepa, hombres y mujeres;
- mujeres con túnicas;
- ancianos y sabios con manto;
- gente del desierto vestida de blanco;
- sectarios encapuchados;
- guerreros con armadura laminar o cota;
- guerreros con pieles de oso: los 4 de `282_11` y varios de `28_11`;
- niños.

Cómo retomar:
```sh
git fetch origin cline/modelos-animales
git archive --format=tar -o /tmp/imp.tar origin/cline/modelos-animales IMPORTED/CHARACTERS \
    "IMPORTED/Better animals/Modelos/27_11" IMPORTED/Props/Modelos/27_11
mkdir -p /tmp/imp
tar -xf /tmp/imp.tar -C /tmp/imp
```
(Un comando por línea, como piden las reglas del repo.)

## Fase 1. La montura que anda

Va primero porque es chica y no depende de las otras dos.

**Hecha el 29/11.** Lo que cambió respecto de lo planeado:
- **La regla:** `mount_follow` (`src/sim/riding.c`) recibe la posición, el rumbo y la velocidad del animal por puntero, y
  `mount_gait_rate`, el ritmo. Las velocidades naturales (0,75, 1 y 2,4 altos por segundo) quedaron en esa función, en
  la simulación y con su prueba, en vez de en `src/world/monturas.inc`.
- **El ritmo, acotado a [0,6, 2]** y no a [0,6, 1,6]: con 1,6, los cascos patinaban al galope con W.
- **Las velocidades reales son otras:** el caballo multiplica el paso del jugador por su `ride_speed` (2,4). Con sigilo
  va a unos 4 m/s (trote), con W a 8-10 (galope) y corriendo a 17-20 (galope tendido). El plan suponía 4 y 8,5. Con W,
  el galope a ritmo 2 calza con el suelo. Al galope tendido los cascos todavía resbalan un poco: el clip de galope da
  trancos de 2,4 m (dura 0,58 s), y a 17 m/s no alcanza ni al doble de ritmo.
  - **Pendiente:** un clip de galope tendido de zancada más larga, en `tools/modelos/rigs.py`.
- **Los jinetes enemigos** ya fijaban su velocidad (`e->speed`), así que no se deslizaban. Ahora su caballo también
  acompasa el clip (`draw_enemy_mount`).
- **La escolta de la caravana** sigue con caballos de cápsulas (`cb_draw_horse`): mueven las patas según la velocidad,
  así que no se deslizan. El caballo con silla y su gente pasan a la fase 3, con la caravana.
- **Para mirarlo:**
  - `--montado trote` (con sigilo) y `--montado galope`, y el jinete de prueba sigue derecho: con `--giro-camara 90` se
    ve de lado, andando;
  - `--secuencia K [cada]`: K fotos antes de la final;
  - la línea `Montura: <clip> a <v> m/s` al final de la captura;
  - la captura de docs `jinete_galope`.

**La causa** (verificada en el código):
- `src/game/actions_game.c:1305-1313` (`ga_after_player`): montado, el animal toma la posición y el rumbo del jugador,
  pero nadie le fija `a->speed`.
- `src/sim/animals.c:970`: `if (a->ridden) continue;`. La simulación no mueve al animal montado ni mide su velocidad (el
  comentario dice que la fija el jinete, y no la fija).
- `src/sim/anim_index.c:124` (`anim_quadruped`): montado, el clip se elige por `a->speed`. Queda congelada en la de antes
  de montar (casi siempre 0), así que sale `montado_idle` y el caballo se desliza quieto.
- **Además:**
  - Montado nunca usa `trotar`, aunque todas las monturas lo tienen (`docs/ANIMACIONES.md`).
  - El jinete anima con otra velocidad: `hs.mount_speed`, de 4,0 al paso y 8,5 al galope (`actions_game.c:1799`).

**El arreglo:**
1. **Una regla pura** en `src/sim/riding.c/.h`: `mount_follow(Animal *a, float x, float z, float dt)`.
   - Mueve al animal y gira su rumbo como hoy.
   - Mide su velocidad: el desplazamiento entre `dt`, suavizado para que el clip no parpadee, y 0 si no se mueve.
   - `ga_after_player` recibe `dt` desde `main.c` y la usa.
2. **El clip montado** (`anim_quadruped`): `galopar` por encima de 6 m/s, `trotar` por encima de 2,8 y `caminar` por
   encima de 0,3; si no, `montado_idle`. El paso del jugador montado (4 m/s) es un trote.
3. **El ritmo del clip con la velocidad**, para que los cascos no patinen.
   - Es el tercer campo del `AnimTrack`, la velocidad de reproducción: la velocidad del animal dividida por la natural
     del clip, acotada entre 0,6 y 1,6.
   - La velocidad natural de cada marcha sale de los clips de referencia: el avance de los cascos por ciclo, medido con
     `tools/modelos/rigs.py`.
   - Va en una tabla, en `src/world/monturas.inc`.
4. **El jinete con la misma velocidad que el caballo:** `hs.mount_speed` pasa a ser la medida, en vez de los fijos de 4
   y 8,5. Su asiento ya sigue el clip del caballo (`fg_mount_seat`, `src/game/fauna_game.c:985`).
5. **Revisar** los jinetes enemigos y la escolta montada: si mueven el caballo sin fijarle la velocidad, tienen el mismo
   problema.

**Pruebas:**
- `test_riding_mount_follow`: la velocidad medida, 0 quieto y el suavizado.
- Casos en `test_anim_index_states`: montado quieto, al paso, al trote y al galope.

**Capturas:** `--montado quieto` y montado al paso y al galope, en secuencias de cuadros para ver que las patas cambian,
con el jinete subiendo y bajando con el lomo.

## Fase 2. Los animales: la oveja y la liebre

**Hecha el 29/11.** Lo que cambió respecto de lo planeado:
- **La oveja no era una especie:** el inventario tenía su id, pero la simulación no. Es `SPECIES_SHEEP`, al final del
  enum (los números de las partidas no se mueven): el rebaño del campamento, la lana al esquilarla, la leche y la carne.
- **Los colores no van en texturas:** cada cara guarda su capa (el vellón, la cara, las mejillas, las patas, los
  cuernos; en la liebre, el lomo, los costados, el vientre, las orejas y sus puntas, y la cara) en el alfa del color, y
  el shader de los modelos pinta cada capa con el pelaje de cada animal (`src/sim/coats.h`: cinco de oveja, dos de
  liebre). La gris se midió de nuevo sobre su borde con luz (`#b9aaa0`).
- **El pelaje elegido por el hueco** se mezcla (el final de murmur3): con solo multiplicar, los huecos seguidos de un
  rebaño repetían pelaje de a pares, y el rebaño inicial salía sin pardas ni negras.
- **La liebre se pinta blanca con nieve** (`coat_snowy`: la nieve del llano o la cercanía de la línea de nieve), no por
  la estación del calendario.
- **Sus clips salen de poses** (`LIEBRE_POSES` y `LIEBRE_CLIPS` en `rigs.py`): el ángulo de cada tramo de las patas en
  el mundo (así el pie plano es 0 aunque el lomo se incline) y los giros del cuello, la cabeza, las orejas y la cola
  desde los de reposo (sus huesos, los de la hiena, no siguen el eje de la malla). En cada cuadro, los pies que apoyan
  en las dos poses siguen en el suelo y ninguno lo atraviesa (los dedos, por la malla).
- **El cuerpo avanza a saltos** (`anim_hop_frame`, `src/sim/anim_index.h`): la simulación la mueve pareja; el juego la
  dibuja quieta mientras está sentada y el tramo entero en el aire. El salto dura lo mismo y mide 0,8 m (`HOP_STRIDE`):
  despacio, se queda más tiempo sentada. En promedio, el dibujo va donde la simulación (los golpes la alcanzan donde se
  la ve).
- **Los dedos largos seguían al hombro:** quedaban fuera del radio de la pata en `partes`, tomaban los pesos del tronco
  más cercano de la referencia (el brazo), y el pie se movía con el hombro. Ahora son de su pata. Pasaba también en el
  perro pastor; y las piezas que la reducción separó de la malla (sus dedos, trozos de las patas de la vaca y del burro
  2) toman los pesos del vértice más cercano de su misma pata (`pegar_sueltas`): sin eso, el alisado no las alcanzaba y
  flotaban junto a la mano. Se rehicieron los siete de la v0.17.3 que cambiaban (el perro pastor, la vaca, el burro 2, la
  gacela y tres caballos).

El inventario ya tiene `animal.ganado.oveja` y `animal.salvaje.liebre`, pero sin modelo: hoy se dibujan con cápsulas.
Las tres mallas nuevas cubren justo eso, y conservan sus 5000 triángulos.

1. **Traerlas** a `arte/fuentes/animales/mejores/` con nombres cortos: `oveja.glb`, `oveja_2.glb` y `liebre.glb`.
2. **El color, con variantes.** La referencia son las fotos que pasó el usuario el 28/11. No se suben al repo, porque
   tienen derechos de autor; se guardan las paletas medidas.

   | Oveja | Vellón | Cara | Patas |
   |---|---|---|---|
   | Crema | `#d6ac86` | `#d8b9a5` | `#b7845e` |
   | Crema clara | `#d3baae` | `#e2ccbb` | `#a28c69` |
   | Parda (*moorit*), con la cara blanca | `#9d572f` | blanca, `#a79690`, con los lados pardos (`#8b583a`) | `#38180a` |
   | Negra | casi negro: `#1a1310` a `#030102` | `#2a2427` | `#060403` |
   | Gris clara, con cuernos | a medir de nuevo: la muestra cayó en sombra | `#998f8e` | sin medir; los cuernos, `#d5a17b` |

   Cada oveja del rebaño tiene siempre la misma, elegida por su hueco en `ga->animals`; hay más cremas que negras.

   | Liebre | Lomo | Costados | Vientre y patas | Orejas | Cara |
   |---|---|---|---|---|---|
   | Verano | `#9a8362` | `#ebc5a0` | `#d8d7d1` | `#74614c`, con las puntas oscuras | `#77644c` |
   | Invierno | `#dbdbdc` | blancos, como el lomo | `#b8b0a4` | blancas, con las puntas `#655550` | `#c5c3c4` |

   - **El pelaje cambia con la estación,** como en la liebre ártica: blanca en invierno y con nieve, parda el resto del
     año (`climate.c`).
   - **Las texturas,** chicas y pixeladas, sin huecos ni negros (ver la fase 3).
3. **El esqueleto y los clips,** con `tools/modelos/rigs.py` (marcas, warp de placas delgadas y pesos alisados), como los 17
   animales de la v0.17.3. La malla no se toca: el warp solo ubica el esqueleto y pasa los pesos.
   - **La oveja,** con el rig del caballo (otro ungulado) y sus clips.
   - **La liebre, con clips propios,** sintetizados en la herramienta sobre el rig de la hiena (como `_guardia` o
     `_estocada` en `humanoide.py`):
     - quieta, sentada: las patas traseras en cuclillas (el muslo hacia adelante y el pie apoyado entero) y las
       delanteras derechas;
     - al moverse, la secuencia «sentada → salto o zancada hacia adelante → sentada»: las traseras empujan, el cuerpo
       se estira, cae sobre las delanteras y las traseras vuelven a cuclillas;
     - huyendo, los saltos más largos y seguidos.
4. **Las medidas** y el `tris_max`, los del inventario, que deben admitir sus 5000 triángulos. `oveja_2` es la variante
   de la mitad del rebaño (`animal_item`, `fauna_game.c:943`).
5. **Validar:**
   - `--ver animal.ganado.oveja` y `--ver animal.salvaje.liebre`, también en invierno;
   - el rebaño pastando, con sus colores, y la liebre saltando y huyendo;
   - `modelos.py check`, `animaciones.py check` e `inventario.py check`.

## Fase 3. Los humanoides: 67 personas para todos los NPC

### Lo que decidió el usuario (28/11)
- **Todos los humanos que no son el jugador** usan estas mallas: la tropa, los enemigos, la caravana, los ciudadanos, los
  campesinos, los prisioneros y los demás.
- **El jugador es el único con el equipo configurado:** el cuerpo del protagonista con las corazas, los cascos, las botas y
  las armas de la v0.17.1 y la v0.17.2. Los NPC ya traen la ropa en su malla.
- **Las mallas no se tocan:** conservan sus 5000 triángulos y su forma, para no perder detalles críticos. Nada de reducir
  ni de deformar.
- **Las texturas,** chicas y pixeladas, sin huecos ni negros.
- **Variantes de color:** la ropa y el tono de piel cambian, para que el mundo parezca más variado con las mismas mallas.
- **Personajes especiales:** no aparecen en cualquier lado, solo en su papel o en su región. Cuáles son lo dijo el
  usuario el 29/11 (ver «El reparto», en los pasos).

### La ficha
- **Las hojas:** `docs/plan_personajes/ficha_personas_1.png` (#01 a #35) y `ficha_personas_2.png` (#36 a #67). Cada
  persona aparece de frente (+Z) y de espalda (-Z).
- **La numeración** sigue la carpeta y el número de archivo (la tabla, al final). Con esos números, el usuario indicó el
  29/11 los personajes especiales y los restringidos a una región (ver «El reparto», en los pasos).
- **El emparejado de cada malla con su imagen** (`python3 tools/modelos/personajes.py candidatas <carpeta CHARACTERS>`):
  - **el primer intento** (28/11) falló por las máscaras: en las imágenes con croma menta, no verde puro, el fondo
    quedaba dentro de la silueta, y esas imágenes ganaban en muchas mallas (una, en 16);
  - **ahora** (29/11) el fondo se estima en cada imagen. La silueta de cada malla, de frente, se compara con la de cada
    imagen de su carpeta de fecha: la intersección sobre la unión da de 0,78 a 0,96 en la propuesta;
  - **uno a uno:** cada imagen, de a lo sumo una malla. Sobran 11 imágenes, variantes de las mismas personas;
  - **la ficha de las candidatas** (`docs/plan_personajes/ficha_candidatas_1.png` a `_4.png`): cada malla de frente,
    con luz para ver el relieve, y tres imágenes. La A es la propuesta. Las letras de cada número, con su imagen, están
    en `docs/plan_personajes/candidatas.json`;
  - **el usuario eligió el 29/11:** las 67 propuestas (A) son correctas.
- **Lo que mostró la ficha:** además de #37 a #39, son mujeres #02 y #03 (trenzas y gorro en punta) y #15, #16 y #17
  (coraza de láminas; la malla del #16 tiene las dos trenzas de su imagen). Con la elección del usuario, van a los
  papeles de mujer.

### Dónde se dibuja gente hoy

| Dónde | Qué | Con qué |
|---|---|---|
| `actions_game.c:1486-1523` | La tropa | `cuerpo_comun`, `cuerpo_mujer` o `cuerpo_gigante`; si falta, cápsulas (`body_draw`) |
| `actions_game.c:1785-1814` | El jugador | `protagonista`, con el equipo (se queda así) |
| `combat_game.c:3184` y `:3235` | Los enemigos: bandidos, el culto, el imperio y los jinetes | `cuerpo_comun`; si falta, cápsulas |
| `combat_game.c:3149-3151` | Los dos del carro de guerra | Cápsulas |
| `trade_game.c:691-720` | La caravana: los mercaderes y la escolta | Cápsulas (`draw_person`) |
| `city_game.c:675` | Los guardias de las ciudades | Cápsulas |
| `world_game.c:663-667` | La gente de las tribus, alrededor del fogón | Cápsulas |
| `cave_props.c:127` | Los prisioneros de las cuevas | Cápsulas (`draw_prisoner`) |

- **Todos pasan a las mallas nuevas,** según su oficio.
- **La gente que hoy no se dibuja** (los ciudadanos en las calles, los campesinos en los campos) se agrega con el mismo
  sistema.

### Los pasos
1. **Traer y ordenar** en `arte/fuentes/personajes/`, con los números de la ficha (`p01.glb` a `p67.glb`) y sus imágenes.
2. **Emparejar cada malla con su imagen,** con la ficha de las 3 candidatas que confirma el usuario.
3. **La herramienta `tools/modelos/personajes.py`:**
   - **la orientación:** el frente pasa de +Z a +X (el del juego), los pies van al origen y la altura es la de su oficio.
     Una escala uniforme es la única transformación;
   - **el orden de los vértices:** los mantos y las capas tienen triángulos con el lado invertido (las manchas negras de
     la ficha, de #22 a #32).
     - Se corrige el orden, sin cambiar la cantidad de triángulos.
     - Esas mallas se dibujan sin descartar las caras traseras;
   - **un esqueleto propio para cada malla:**
     - el de su clase (hombre, mujer, gigante o niño), llevado a la malla con marcas automáticas en la pose T y un warp de
       placas delgadas;
     - el warp solo ubica las articulaciones y pasa los pesos del cuerpo de la clase. La malla queda igual;
   - **la textura:**
     - UV propias, en una textura chica (de 128×256 a 256×256) con el filtro al más cercano: pixelada;
     - el frente, proyectado desde su imagen;
     - lo que no se ve de frente, del color de su región: la espalda sin la cara, y los costados, del color de los
       vecinos;
     - los bordes, rellenos: ni huecos ni negros;
   - **las variantes de color:**
     - la textura guarda la capa de cada píxel (piel, pelo, tocado, ropa 1, ropa 2, cuero, metal o pieles) y su luz. El
       tocado es el turbante, la capucha o el gorro;
     - el shader de modelos pinta cada capa con la paleta de esa persona, elegida por su id: tonos de piel y tintes de la
       época (lana cruda, rubia, índigo, ocre, gualda y negro);
     - en GLSL 330 y ES 100, y si el shader falta, la textura tal cual;
   - **el GLB:** la malla, la piel y el esqueleto, sin clips.
4. **El motor:**
   - **los clips compartidos, con retarget:**
     - los 75 clips de cada clase se cargan una vez y se guardan como rotaciones locales;
     - cada persona arma sus huesos con esas rotaciones y sus propias longitudes (`src/world/retarget.c`: arreglos fijos
       y sin memoria por cuadro);
     - así los cuerpos no se deforman y los clips no se repiten: 67 cuerpos con clips propios serían unos 120 MB;
   - **el cuerpo de cada NPC según su oficio:**
     - `personaje.npc.<oficio>` tiene su lista de mallas y variantes;
     - cada persona recibe siempre la misma, elegida por su id;
     - los especiales, solo en su papel;
   - **sin equipo encima:** las armas, sí, en las manos de la malla; la coraza, el casco, las botas y la aljaba, solo en
     el jugador.
5. **El reparto,** que decidió el usuario el 29/11: grupos de mallas con sus reglas de aparición.

   | Mallas | Quiénes | Regla |
   |---|---|---|
   | #18 a #21 | Bandidos y asesinos, fuera del desierto | Exclusivas: nadie más las usa. La exclusión va en un solo sentido: fuera del desierto, los bandidos también pueden usar las generales |
   | #22 a #25 | Los comerciantes de las caravanas | Exclusivas |
   | #26 a #36 | La gente del desierto (`REGION_DESERT`), en todos sus oficios | Solo en el desierto. Los bandidos del desierto usan solo estas, con el turbante negro o rojo |
   | #41 a #44 | La gente de los glaciares del altiplano (`REGION_HIGHLAND`), en varios oficios | Solo allí |
   | #60 a #63 | Guerreros legendarios con piel de lobo | Especiales: hostiles, neutrales o amigos |
   | #64 a #67 | Guerreros legendarios con piel de oso | Especiales: hostiles, neutrales o amigos |
   | #01 a #17, #37 a #40 y #45 a #59 | El resto de los oficios, en todo el mundo | Generales. Las mujeres (#02, #03, #15 a #17 y #37 a #39) van a los papeles de mujer |

   - **En el inventario,** cada malla lleva sus marcas:
     - `solo:` con los oficios que la pueden usar; sin la marca, la usa cualquiera;
     - `region:` con dónde aparece;
     - `leyenda:lobo` o `leyenda:oso`.
   - **La elección es una regla pura** (`src/sim/gente.c`, con sus pruebas; escrita el 29/11, `test_gente`).
     - Para un NPC del oficio R en la región G, las candidatas son las mallas no legendarias que cumplen dos cosas: no
       tienen `solo:` o lo tienen con R, y no tienen `region:` o la tienen con G.
     - La malla y la paleta se eligen por el id de la persona: siempre las mismas.
     - **Lo que decidí yo, y el usuario puede cambiar:**
       - donde hay mallas de la región (el desierto y los glaciares), la gente lleva esas, no las generales;
       - las mallas propias de un papel (las de bandidos, las de comerciantes) salen la mitad de las veces, y las
         generales la otra mitad: si no, con cuatro propias entre treinta y tantas generales, casi no se verían;
       - si no hay malla del sexo de la persona en su región (en el desierto no hay mujeres), lleva una general de su
         sexo. Los bandidos del desierto, en cambio, siempre la del desierto (lo pidió el usuario);
       - los colores: la piel y el pelo según la región; la ropa y el tocado con los tintes de la época (los bandidos,
         apagados: lana cruda, ocre y negro; el culto, negro y rubia). Uno de cada cuatro lleva los colores de su imagen;
       - los legendarios: uno cada 17 celdas de 512 m, más o menos (6 %). Los de piel de lobo, en la estepa, el bosque,
         el altiplano y los fiordos; los de piel de oso, en el bosque, el altiplano y los fiordos; ninguno en el desierto.
         Hostiles el 40 %, neutrales el 35 % y amigos el 25 %;
       - vencido, un legendario prefiere morir el 35 % de las veces.
   - **Los niños** (decidido el 29/11) usan las mallas generales a menor escala; en el desierto y en los glaciares, las
     de su región.
     - Nunca usan las de bandidos (#18 a #21) ni las de guerreros.
     - Las de guerreros son las legendarias (#60 a #67) y las que tienen casco o armadura: en la ficha, #48 a #51 y
       #55, con la marca `guerrero`. El usuario puede corregir esta lista.
   - **Los bandidos del desierto** solo usan la ropa del desierto (#26 a #36), nunca #18 a #21 (decidido el 29/11). La
     capa del tocado (ver «las variantes de color») toma el negro o el rojo en su paleta: el turbante.
   - **Los asesinos** no existen hoy como tipo de enemigo; los bandidos son `ENEMY_BANDIT`, `ENEMY_ARCHER`, `ENEMY_RIDER`
     y `ENEMY_HORSE_ARCHER` (`src/sim/combat.h`). Si se agregan, usan #18 a #21.
   - **Los guerreros legendarios** son encuentros raros en el mundo, decididos por la semilla y la celda (sin azar
     compartido). Su actitud sale en cada encuentro:
     - hostil: pelea, más fuerte que un guerrero común;
     - neutral: sigue su camino, y pelea si lo atacan;
     - amigo: se puede hablar con él (`Enter`).

     Cómo se suman a la tropa (decidido el 29/11):
     - el amigo, hablando con él;
     - el hostil o el neutral, si se lo vence en combate: abatido, no muerto, se le ofrece sumarse;
     - el vencido puede aceptar o «preferir morir». Es una regla pura con su probabilidad, en `src/sim/gente.c` y con sus
       pruebas;
     - se reusan el abatido de los enemigos (`EN_DOWN`) y el ingreso a la tropa.
6. **En tandas:**
   - primero, de 8 a 10 personas (una por clase y los oficios que más se ven), para probar la herramienta, el retarget y
     el shader;
   - después, el resto.
7. **Validar:**
   - `--ver` de cada una con sus clips: caminar, atacar, montar y morir;
   - la caravana, una ciudad, una tribu, una cueva con prisioneros y una batalla;
   - el rendimiento en el PC, y la memoria y el tamaño del APK en Android;
   - las pruebas: el retarget, la paleta por id y la elección por oficio.

### Lo hecho en la fase 3 (las 67: la primera tanda el 30/11 y las otras 57 el 1/12)
`python3 tools/modelos/personajes.py armar <números>` arma cada persona en `assets/models/personaje/gente/pNN.glb`, con su
fila en el inventario y sus capas en `src/sim/gente_capas.inc` (generado: no se edita a mano). Cada una se anota al
terminarla, con una traba de archivo, así que se pueden armar varias tandas en paralelo (las 67, en cuatro, unos 25
minutos); si una falla, sigue con las demás y al final dice cuáles. El inventario y las capas se escriben de una vez (a
un temporal y después se reemplazan) y se leen con la traba puesta: #05 falló una vez al leer el inventario mientras
otra tanda lo reescribía.
- **La medida:**
  - el hombro, por el borde de arriba de los brazos abiertos (las mangas anchas y los mantos cuelgan, pero el borde de
    arriba sigue al brazo);
  - el esqueleto entero, a la estatura de su clase: 1,70 m el hombre y 1,60 m la mujer (la del inventario). En las
    personas sin tocado, el borde del hombro queda al 83,5 % de la estatura;
  - una piel de oso sobre los hombros sube ese borde al 88-95 % de la altura de la malla (en una persona va del 80 al
    85): #64, #65 y #67 salían achicadas (#67, 1,49 m). Sobre el 86 %, el borde se lee en los antebrazos;
  - lo que llevan sobre la cabeza las hace más altas: las 67 miden de 1,59 a 1,82 m.
- **El esqueleto y los pesos:** el del maniquí, llevado a la pose T de la malla (los brazos hasta sus muñecas y las piernas
  hasta sus tobillos), con los pesos por partes y suavizados. La malla, la de Hunyuan3D tal cual (5000 triángulos).
  - **Las membranas:** algunas mallas traen triángulos largos y finos de la mano a la cadera, al ruedo del manto o al
    otro brazo (en #22, #29, #32, #46, #56 y otras; en la imagen no hay nada). Se reconocen por ser seis veces más
    largos que las caras de sus vértices, o agujas (de alto, menos de una décima de su largo) aunque alrededor las caras
    sean grandes: la de la mano al muslo de #32, con el brazo arriba, era un hilo de metro y medio. Las que van de un
    brazo al otro (tres en #60, de un metro), siempre. Siguen en la malla,
    con la misma cantidad de triángulos, pero con tres vértices propios en el de su brazo: sin área, no se ven en
    ninguna pose;
  - **los pesos, solo de huesos cercanos:** el suavizado sobre la malla pasaba por esas membranas la pelvis, la nuca o
    el otro brazo a la punta de los dedos, que con los brazos abajo salía como una espina (un metro de ancho). Cada
    vértice se queda con los huesos que tiene a menos de 0,25 de la altura (o del doble de su hueso más cercano).
- **Lo que cuelga de los brazos** en la pose T (las mangas anchas, un manto echado sobre ellos: #24 y #30):
  - en el reposo, con los brazos abajo, cuelga derecho de donde toca el brazo, sin bajar de la altura que tenía ni
    subir por encima de donde toca (lo de cerca de la muñeca quedaba flotando a la altura del hombro);
  - lleva el peso del brazo, menos cuanto más abajo (nada a 0,4 de la altura), y el resto, el de los dos huesos del
    cuerpo que le quedan más cerca en el reposo (la cadera, la espalda o la pierna, como el ruedo de una túnica). Con
    el peso del pecho y al menos un 30 % del brazo, el ruedo de un manto que llega al suelo salía volando metro y medio
    al lanzar la lanza, al derribar o al girar el torso (en 27 de las 67: los mantos de oso, los caftanes, las túnicas
    del desierto); con los huesos de cerca, a lo sumo se estira lo que en cualquier falda entre las piernas;
  - antes giraba con el brazo y quedaba como un faldón a los costados de la cadera. #30 pasó de 0,86 a 0,71 m de ancho.
- **La textura, por partes** (lo pidió el usuario el 30/11: identificar las partes por su volumen y pintarlas con la imagen
  de referencia, pixeladas y como pinceladas, para que se vean bien desde todos lados):
  - **las partes:** cada región del cuerpo, por el hueso que más pesa: la cabeza, el torso, cada brazo y cada pierna;
  - **las UV, a mano y sin bibliotecas:**
    - cada región es un cilindro alrededor de su hueso, abierto en dos (el frente y la espalda, con la costura en los
      costados), más sus tapas (la coronilla, los hombros, las suelas);
    - lo que se tapa dentro de una carta (un faldón sobre el pantalón) va a otra;
    - las cartas se empaquetan por su forma en 256×256: la cabeza, 1,6 veces más densa, y el frente, 1,25;
  - **lo que se ve de frente,** de la imagen pintada (Kuwahara), tres píxeles adentro de la silueta: ni el fondo ni el
    borde se cuelan;
  - **todo lo demás, de su pintada** (desde el 5/12; lo pidió el usuario: el turntable de las imágenes de frente, en
    este mismo entorno y sin servicios de afuera):
    - [Hunyuan3D-2 Paint](https://github.com/Tencent-Hunyuan/Hunyuan3D-2), con la Tencent Hunyuan 3D 2.0 Community
      License, como las mallas (no rige en la Unión Europea, el Reino Unido ni Corea del Sur). Desde la imagen de frente
      genera las vistas de alrededor (frente, costados, espalda, arriba y abajo) sobre la geometría de la misma malla, y
      las hornea en una textura;
    - `tools/modelos/hunyuan_pintar.py` lo corre en la CPU, en su entorno `.venv-pintar`
      (`tools/modelos/requirements-pintar.txt`). Baja el código en un commit fijo y lo adapta: sin CUDA, en bfloat16,
      con las vistas a 1024 y su rasterizador CUDA hecho en PyTorch, con las mismas cuentas. Cada persona tarda unos
      dos minutos y cuarto (las 67, unas dos horas y media, en cuatro núcleos);
    - deja `arte/fuentes/personajes/pintadas/pNN.glb`: la misma malla, con su UV y la textura en JPEG de 1024. Al
      armar, cada texel cae en su lugar (la transformación se busca entre las 48 que llevan los ejes a los ejes, con la
      escala y el traslado de sus cajas). Sus colores se llevan a los de la imagen por lo que se ve en las dos
      (`calibrar_pintada`): el brillo, a la mediana de la imagen y con el contraste de su brillo, el mismo en los tres
      canales (por canal, un color lejos de la mediana cambiaba de matiz: las mangas crema de #10 salían verdes); y cada
      color, por grupos: los de la pintada vistos de frente, en diez grupos, cada uno corrido hasta lo que muestra la
      imagen en esos mismos texels (el chaleco que la pintada hizo verde y la imagen negro, #54);
    - cada texel lee la pintada en su propio triángulo (desde la v0.25.0, `gemelas`): la pintada es la misma malla, así
      que cada cara tiene su gemela, con los mismos tres puntos, y el texel toma sus mismas baricéntricas. Antes se
      buscaba el triángulo de centro más cercano, que podía ser otro: un pliegue, el pelo que cae sobre la espalda o la
      cara de adentro del manto, a milímetros. Dejaba manchas pardas en las espaldas claras (de #22 a #24). Lo que no
      tiene gemela (las membranas) busca el más cercano de cara al mismo lado (`color_pintado` con normales);
    - de la pintada se toma solo lo que vio alguna de sus seis vistas (a lo largo de los ejes, de cara a menos de 75
      grados y sin nada delante, como hornea Hunyuan3D-2: `visto_pintada`). Lo demás (el cuerpo bajo un manto, el
      forro, el fondo de los pliegues) su pipeline lo rellena con lo de al lado, a manchas grises y pardas; acá se pinta
      como lo que no se ve. Las manos tampoco: las pinta más rosadas que la piel de la imagen, y salen de lo que se ve
      de ellas de frente. Desde la v0.25.0 llevan el matiz y la saturación de la piel de la cara, con su propio brillo:
      en la imagen también salen más rosadas;
    - con pintada, la hoja de espaldas no se usa: queda para quien no la tenga;
    - los animales que salieron de una imagen, igual: los diez de `FICHA` con imagen (`tools/modelos/animales.py`) y
      los diez de `MEJORES` que toman el color de una imagen (`tools/modelos/rigs.py`: los dos burros, los dos
      camellos, el elefante, el buey, la vaca, la hiena, el zorro y la gacela; los de pelaje, no: su color lo pone el
      juego). `hunyuan_pintar.py --animales` pinta los que aún no tienen pintada (`--solo hiena vaca`, algunos) y deja
      `arte/fuentes/animales/pintadas/<su malla>.glb`; los dos toman de ahí el color de cada vértice, de todos lados, en
      vez de proyectar su imagen de costado (lo que ninguna vista vio, del 4 al 13 % de los vértices, del vértice visto
      más cercano). Sobre un croma verde (la hiena y la vaca), la imagen va sin el verde que derrama en el pelo
      (`sin_verde`): la cola de la hiena salía verde por debajo. El 5 y el 6/12, los veinte, en unos 50 minutos: el yak
      sin la franja blanca de la espalda, el ciervo y el reno con su mancha clara de atrás, el elefante con los colmillos
      blancos, el zorro con la cola naranja y la punta blanca, los burros con la borla oscura de la cola;
    - los cuatro caballos y el lobo de `MEJORES`, que no tienen imagen propia (tomaban el color de su malla de
      `arte/modelos/para_riggear`, llevado por su caja), se pintan desde la vista de costado de la hoja de tres vistas
      de esa malla (`arte/referencias/<id>`, la de vista «lado» en `referencias.json`: `lado_de`), que mira a la
      izquierda como las imágenes de Hunyuan3D. Con su pintada, `rigs.py` toma el color de ahí. El 6/12, en unos 12
      minutos: las colas negras u oscuras (salían claras), la crin negra y las patas oscuras, y el lobo con el lomo más
      oscuro y la punta de la cola negra;
    - las mallas de bajo polígono de `arte/modelos/para_riggear` (las de `animales.PARA_RIGGEAR`, rehechas en vóxeles):
      cada vértice de la malla en vóxeles toma el color de su textura en el punto más cercano de la original (antes, el
      medio de la cara original más cercana: con unas 500 caras, un pardo parejo), o el de su pintada si la tiene. La
      pintada se hace sobre esa misma malla desde la vista de costado de su hoja, espejada: esas mallas miran a +X y
      Hunyuan3D-2 Paint las ve con la cabeza a la derecha (`hunyuan_pintar.py --animales` las pinta y
      `animales.py --para-riggear` las rearma). El 6/12, las seis:
      - el lobo_2: el lomo oscuro, el pecho y la garganta claros y las patas claras;
      - el coyote, desde su imagen de `arte/fuentes/animales/imagenes` (`animales.IMAGEN_PROPIA`): su hoja es la del
        lobo, y desde ella salía como el lobo_2. Queda leonado, con el lomo más oscuro, el pecho claro y la punta de la
        cola oscura;
      - el jabalí, pardo (algo más cálido que el pardo grisáceo de su hoja); el tigre, naranja, con el vientre claro y
        las rayas en manchas oscuras (con 700 triángulos no dan para más); el perro salvaje, con el lomo gris oscuro,
        las patas claras y la punta de la cola oscura;
      - el oso polar, con su pintada llevada a los colores de su textura, los de su hoja (`animales.CALIBRAR`, con
        `personajes.calibrar_pintada`, como las personas): Hunyuan3D-2 Paint lo pintaba caqui. En los demás, la
        calibración borraba lo que gana la pintada (las rayas del tigre, el lomo del lobo_2);
  - **lo que se ve de espaldas** (desde el 1/12), de las espaldas que pasó el usuario:
    - son dos hojas de 8 × 5 celdas, hechas con ChatGPT desde las imágenes de frente
      (`arte/fuentes/personajes/espaldas/hoja_1.png` y `hoja_2.png`). No son exactas: la pose y las medidas cambian un
      poco, y los rótulos están mal copiados;
    - las celdas siguen el orden de las imágenes de IMAGES (por carpeta y nombre: 27_11, 282_11, 28_11). La primera hoja
      trae las 40 primeras; la segunda, las otras 38 y dos de relleno. Se comprobó persona por persona contra su frente;
    - `python3 tools/modelos/personajes.py espaldas <carpeta CHARACTERS> <hoja 1> <hoja 2>` recorta la de cada persona
      en `imagenes/pNN_espalda.png`, con su máscara: el naranja del fondo afuera, también el encerrado entre un manto y
      el cuerpo. `personas.json` anota la hoja y la celda;
    - **cómo se proyecta:**
      - la malla, vista de atrás y espejada, se deforma por tramos hasta la silueta de la hoja: la coronilla, el borde
        de los brazos, los costados del torso y los pies; en los brazos, también el borde de arriba, columna por
        columna. Se queda la deformación que mejor calza (en la primera tanda, de 0,76 a 0,91 de intersección sobre
        unión);
      - lo que mira hacia atrás y nada tapa toma el color pintado de la hoja, ampliada cuatro veces, si cae sobre la
        persona de la hoja (a lo sumo a dos píxeles). Donde la malla lleva tela y la hoja muestra fondo (el hueco junto
        a un manto), se pinta como lo que no se ve: el borde no se estira;
      - **sus colores**, corridos hasta la mediana de la ropa vista de frente en la misma región, y con el matiz y la
        saturación acercados un 70 % a los del más parecido de su paleta de 12; su luz queda, así que los pliegues y las
        sombras siguen siendo sombras. En la cabeza, sin correr la mediana: de frente mezcla el turbante, el pelo y la
        barba, y de atrás suele ser una sola cosa (el turbante de #24 salía marrón). La espalda conserva su dibujo (la
        franja del caftán, la faja, el manto, la capucha), con los colores de la imagen:
        - ChatGPT aclara u oscurece: la piel de lobo de #61 salía casi del color de la piel;
        - y tiñe de naranja, con el reflejo del fondo, las telas claras y el cuero: el manto blanco de #30 salía rosado
          y una bota, roja;
        - el contraste no se iguala: la faja oscura del frente de #30, que la espalda no tiene, volvía manchas los
          pliegues del manto;
      - la piel de atrás (las manos, un brazo desnudo) queda como en la hoja, si tiene el tono de la cara;
      - lo rugoso (pieles, metal) y la capa de color, de lo visto de frente de su mismo color: la hoja es chica para
        medirlo;
    - **la nuca:** si la de la hoja no se parece al pelo ni al tocado de frente, sobre la boca (a más de 60 en RGB), es
      que ChatGPT le puso otra cabeza: una capucha o un casco que la malla no tiene (#33, #45, #46, #51). Entonces la
      cabeza se pinta desde los lados. Con 45, el turbante de #29 y #31 o el gorro de piel de #43 vistos desde atrás
      (entre 46 y 56, por la luz de la hoja) también se pintaban de los lados, y #31 quedaba con la nuca parda bajo un
      turbante blanco;
  - **lo que no se ve** (los costados, arriba, y la espalda de quien no tiene hoja): el color de lo visto de la misma
    región, de frente o de espaldas, a la misma altura a lo largo de su hueso y del lado más cercano alrededor de él, con
    un temblor de pincel.
    - La faja da la vuelta; el frente abierto de un abrigo, no.
    - La nuca toma el pelo o el tocado de los costados, nunca la cara.
  - **el estilo:** una paleta de 40 colores por persona y el filtro al más cercano: pixelado.
- **Las capas de color:**
  - el alfa de cada texel guarda su capa: 254 la piel, 253 el pelo… 247 las pieles; 255, ninguna. Las capas son piel,
    pelo, tocado, ropa 1 y 2, cuero, metal y pieles;
  - la piel, del tono de la cara (o de las manos, si la cara va tapada o su mancha es otra cosa: `PIEL_DE_MANOS`, los
    del desierto con velo, #40 con su máscara, #56 con su gorro dorado y #68 con el cuello de su camisa): el matiz, la
    saturación y el brillo cerca de los suyos. En la cara, con más margen: la frente iluminada y la mejilla en sombra
    también son piel; las cejas y la barba, pelo;
  - y solo donde va (desde la v0.25.0, `zona_piel`): la cara de frente y de los lados (`CARA_LADOS`, sin las orejas ni la
    nuca), de la frente (`CARA_FRENTE`) para abajo, el cuello y las manos. El cuerpo, solo en los que lo llevan al aire
    (`PIEL_CUERPO`: el pecho con correas de #60 y los torsos de #64, #66 y #67, bajo la piel de oso). Hasta la v0.23.0
    podía ir en cualquier parte lisa, y un manto, un velo o una túnica del tono de la cara salían piel: el manto claro
    de #27, la túnica dorada de #56 y la camisa crema de #68;
  - el tocado, lo de la cabeza que se aleja del cráneo; el metal y las pieles, por lo rugoso de la imagen;
  - **por prendas** (desde el 15/12, `capas_por_prendas`). El juego tiñe cada capa de un color, así que una prenda
    partida en capas salía a manchas: el manto de #22, de rojo, amarillo y beige texel por texel. Lo de arriba es
    solo el voto de cada texel; la capa la decide la prenda:
    - el cuerpo se parte en regiones del mismo color sobre los vecinos en 3D de cada texel (Felzenszwalb y
      Huttenlocher, 2004). En el atlas, una prenda queda partida en cartas chicas. No se cruza de la piel a lo demás
      ni de la cabeza al cuerpo;
    - las regiones de color parecido son una prenda (ninguna a más de ΔE 15 de otra, en Lab): las dos mangas, el
      ruedo y el pecho del mismo abrigo van juntos;
    - la prenda es de cuero, pieles o metal si lo vota la mitad de sus texeles; si no, es ropa. En un abrigo pardo,
      los votos van por tercios, y el material salía al azar de un pedazo a otro;
    - las prendas de ropa van en dos colores si son bien distintas (ΔE 15): la ropa 1 y la ropa 2;
    - en la cabeza, cada región es pelo, tocado o metal. Si un quinto de la región es tocado, toda la región es
      tocado: el gorro entero;
    - la piel que no toca la cabeza ni las manos (la túnica naranja de #22) es ropa, salvo en `PIEL_CUERPO`: las correas
      de #60 parten su pecho en manchas sueltas;
  - el shader de modelos (`src/world/model_light.c`) multiplica cada capa por el color de la persona (`gente_colores`)
    sobre el medio de su textura (`gente_base`). En GLSL ES 100, con una cadena de si; sin shader, los de su imagen.
- **El motor** (`src/world/props.c`):
  - una persona no trae clips: lleva los de su clase (el cuerpo común o el de la mujer) a su medida;
    - cada hueso gira lo que gira el de la clase desde su reposo, y sus articulaciones siguen sus propios largos;
    - la cadera se corre a la escala de su altura, como `posar` de `personajes.py`;
  - la pose va en un clip de un cuadro, en arreglos fijos, sin memoria por cuadro;
  - `props_bone_point` (el jinete en la silla) y los anclajes (el arma en la mano, el escudo y el arco) siguen sus
    huesos;
  - **nada puesto encima de ninguna NPC** (lo pidió el usuario el 1/12: los cascos solo van en el jugador, que se viste
    por partes):
    - ni coraza, ni casco, ni botas, ni aljaba;
    - las armas, sí (desde la v0.23.0; lo pidió el usuario el 25/12): los de la tropa y los enemigos llevan su arma y su
      escudo en la mano al pelear y guardados en paz, el arma al cinto o, la larga, cruzada a la espalda, y el escudo a
      la espalda (`ga_draw_npc_gear`). La gente de las ciudades y de las tribus sigue con lo suyo (la guardia, con la
      lanza en la mano);
    - vale para la gente, para los cuerpos de clase que todavía la reemplazan (los gigantes, o si falta el modelo) y
      para las cápsulas. Su armadura sigue contando en la pelea, pero no se dibuja;
  - `ga_person` elige la persona de cada uno con `gente_cuerpo`. Las 67 están armadas; si a la que le toca le falta el
    modelo (un archivo que no está), otra elección válida que lo tenga; si ninguna, el cuerpo de la clase, como antes;
  - **la tropa:** cada integrante, por su id, su oficio y su sexo; es gente de la estepa;
  - **los enemigos:** por su papel y la región de donde salieron. El id sale de su casa y su hueco: siempre el mismo.
- **Hecho en la v0.29.0** (lo que faltaba de esta fase):
  - **las tribus:** alrededor de su fogón, dos que conversan, un guardia que hace la ronda mirando afuera y dos niños
    (`ct_draw_camp_folk`, `src/game/city_game.c`). Las caravanas y las ciudades ya iban con cuerpo;
  - **los presos de las cuevas:** de rodillas (el clip `abatido`), con las cadenas a las manos (`draw_prisoner`,
    `src/game/cave_props.c`);
  - **el carro de guerra:** el auriga y el arquero, de pie en la caja, como la gente de su reino;
  - **los niños**, a `GENTE_NINO_ESCALA` (`props_set_scale`, `ga_child`): dos en la plaza de cada ciudad y dos en cada
    tribu;
  - **los legendarios en el mundo** (`gente_leyendas`, `src/game/leyendas_game.c`): de 6 a 16 por mundo en seis
    semillas, cada uno con su fuego, en seco, fuera del desierto y lejos del campamento, de los pueblos y de las
    tribus.
    - El hostil y el neutral son enemigos nuevos (`ENEMY_LEGEND`), con su malla y los colores de su imagen. El
      neutral (`EN_CALM`) ronda su fuego y pelea si lo atacan; la escolta y los guardias no lo atacan antes.
    - Abatido, F le ofrece sumarse: el que prefiere morir muere (y deja su botín y la piel de su fiera); el otro se
      suma como gran guerrero, con nombre de hombre, el sobrenombre de su piel y su malla (`Champion.persona`).
    - El amigo espera junto a su fuego y, con Enter, se le ofrece un lugar en la tribu.
    - Lo hecho con cada uno queda en la partida (`GameActions.leyendas`).
- **Lo que falta:** los asesinos, que todavía no existen como enemigos (usarían #18 a #21).

## Fase 4. Los props, el cofre y los peces

El usuario decidió el 28/11 que todo entra al juego:

- **El cofre** (`CHARACTERS/MODELS/27_11/hy3d-model.glb`):
  - es `utileria.objeto.cofre`;
  - es la carga de los camellos de las caravanas: en `draw_camel` (`trade_game.c:654`), hoy van un fardo a cada costado y
    otro entre las jorobas.
- **Las armas y las armaduras** de `IMPORTED/Props/Modelos/27_11`: el sable, el hacha, la espada recta, la coraza de
  escamas, el casco con almófar y el odre.
  - Entran con ids nuevos en el inventario, para que haya más variedad.
  - Pasan por `equipo.py` y `patron.py`; las armaduras se calzan en el jugador.
  - Conservan sus triángulos.
- **Los peces:**
  - la imagen del pez (`IMPORTED/Better animals/Modelos/CLEAN3~1.PNG`), recortada del fondo negro, es la textura de los
    peces;
  - los cardúmenes (`SWARM_FISH`, `fauna_game.c`) se dibujan con peces texturados que nadan juntos;
  - como hoy, no se ven bajo el hielo.

## Lo que decide el usuario
1. **La imagen de cada malla:** decidida el 29/11, todas las A de la ficha de las candidatas
   (`docs/plan_personajes/ficha_candidatas_*.png`).
2. **La lista de mallas de guerreros** (#48 a #51 y #55, más las legendarias), que los niños no usan: el usuario puede
   corregirla.

Decidido el 29/11 (ver «El reparto», en la fase 3):
- los personajes especiales y los restringidos a una región;
- los niños, con mallas generales a menor escala, sin las de bandidos ni las de guerreros;
- los legendarios se suman a la tropa: los amigos, hablando con ellos; los hostiles y los neutrales, si se los vence (y
  pueden preferir morir);
- los bandidos del desierto, solo con la ropa del desierto.

Ya decidido (28/11):
- la ropa viene en la malla y el equipo es solo para el jugador;
- todas las mallas se usan, con variantes de color;
- las paletas de las ovejas y las liebres salen de sus fotos;
- los props, el cofre y el pez entran al juego.

## Orden y tamaño

| Fase | Tamaño | Versión |
|---|---|---|
| 1. La montura que anda | Chica | v0.17.5, con la fase 2 |
| 2. La oveja y la liebre | Media: la liebre necesita clips propios | v0.17.5 |
| 3. Los humanoides | Grande, en tres tandas: la herramienta y el shader de paletas con la primera tanda; el retarget y el cuerpo por oficio; el resto, en todos los lugares | v0.18.0 |
| 4. Los props, el cofre y los peces | Media | v0.18.x |

**Cada fase cierra igual:**
- los chequeos: `sim_tests`, `guardas.py`, i18n, inventario, animaciones, íconos, esquema, modelos y las partidas de
  referencia;
- las capturas, miradas;
- los documentos: `README.md`, `docs/ROADMAP.md`, `docs/GUIA_IA.md` (sección 9), `docs/CAPTURAS.md` y
  `assets/models/README.md`;
- el PR, el CI, la fusión y la release.

## La numeración de la ficha

Las mallas están en `IMPORTED/CHARACTERS/MODELS/` de la rama `cline/modelos-animales`.

| Números | Archivos |
|---|---|
| #01 a #39 | `27_11/hy3d-model(1).glb` a `(39)`: el #N es el `(N)` |
| #40 | `27_11/white_mesh.glb` |
| #41 | `28_11/hy3d-model.glb` |
| #42 a #63 | `28_11/hy3d-model(1).glb` a `(22)`: el #N es el `(N−41)` |
| #64 | `282_11/hy3d-model.glb` |
| #65 a #67 | `282_11/hy3d-model(1).glb` a `(3)`: el #N es el `(N−64)` |

`27_11/hy3d-model.glb` es el cofre y queda fuera de la numeración.

Lo que se ve en la ficha:
- **Mujeres:** #37, #38 y #39; por sus imágenes, que eligió el usuario, también #02, #03, #15, #16 y #17.
- **Con casco:** #48 a #51 y #55.
- **Abrigo de piel:** #44.
- **Capucha:** #41 y #43.
- **Con mantos o capas largas:** de #22 a #33.
- **Guerreros legendarios:** con piel de lobo, #60 a #63; con piel de oso, #64 a #67.
- **Gorros de ala o de piel:** #05 a #08, #13 y #14.
