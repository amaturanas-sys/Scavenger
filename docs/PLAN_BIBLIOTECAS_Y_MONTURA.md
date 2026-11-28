# Plan: las bibliotecas de animales y humanoides, y la montura que anda

**Estado: en espera.** Se ejecuta cuando se restablezca el conteo de tokens, por fases y en este orden. Cada fase deja
el juego compilando y la rama subida; la release, al cerrar cada bloque (ver «Orden y tamaño», al final).

Lo pidió el usuario el 28/11: actualizar la biblioteca de animales y la de humanoides con lo que subió a la rama
`cline/modelos-animales` (carpeta `IMPORTED`), y que la montura del jugador ande con su animación (hoy se desliza).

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

El inventario ya tiene `animal.ganado.oveja` y `animal.salvaje.liebre`, pero sin modelo: hoy se dibujan con cápsulas.
Las tres mallas nuevas cubren justo eso.

1. **Traerlas** a `arte/fuentes/animales/mejores/` con nombres cortos: `oveja.glb`, `oveja_2.glb` y `liebre.glb`.
2. **El color:** la rama no trae imágenes de ellas (la única es la del pez).
   - O una paleta por regiones con `tools/modelos/animales.py`:
     - la oveja, lana crema con la cara y las patas oscuras;
     - la liebre, parda grisácea con el vientre claro y las puntas de las orejas negras.
   - O una imagen de cada una, si el usuario la genera.
3. **El esqueleto y los clips,** con `tools/modelos/rigs.py` (marcas, warp de placas delgadas y pesos alisados), como los 17
   animales de la v0.17.3.
   - La oveja, con el rig del caballo (otro ungulado).
   - La liebre, con el de la hiena, y un clip de salto para su carrera (o el galope acelerado).
4. **Las medidas** y el `tris_max`, los del inventario. `oveja_2` es la variante de la mitad del rebaño (`animal_item`,
   `fauna_game.c:943`).
5. **Validar:**
   - `--ver animal.ganado.oveja` y `--ver animal.salvaje.liebre`;
   - el rebaño pastando y la liebre huyendo;
   - `modelos.py check`, `animaciones.py check` e `inventario.py check`.

## Fase 3. Los humanoides: 67 personas para los NPC

### Cómo está hoy
- **El inventario tiene 48 humanoides:** 13 cuerpos base, 5 personajes de la historia y 30 oficios (`personaje.npc.*`).
- **Solo 4 tienen malla:** `cuerpo_comun`, `cuerpo_mujer`, `cuerpo_gigante` y `protagonista`. Cada una trae sus 75 clips
  y pesa unos 1,7 MB.
- **Todos los NPC usan esos tres cuerpos:**
  - la tropa, el gigante, el común o el de mujer (`actions_game.c:1486`);
  - los enemigos, el común (`combat_game.c:3184`).

  El oficio solo cambia el color.
- **El equipo** (coraza, casco, botas y armas) se calza por cuerpo, con anclajes (`src/world/anclajes.inc` y
  `GEAR_BODY_IDS` en `src/world/props.c:105`).
- **Cada GLB carga sus propios clips** (`props.c:160`). 67 cuerpos con 75 clips cada uno serían unos 120 MB: no caben ni
  en el repo ni en Android.

### La idea
Cada persona nueva es una piel sobre el esqueleto de su clase (hombre, mujer, gigante o niño). Se calza sobre ese
esqueleto y usa los clips de la clase, que se cargan una sola vez.

### Pasos
1. **Traer y ordenar** en `arte/fuentes/personajes/`, con nombres cortos y numerados.
   - Cada malla se empareja con su imagen por la silueta: su vista de frente contra el recorte del verde, y gana la que
     más coincide.
   - Una ficha numerada muestra la malla, su imagen y el oficio propuesto.
   - **El usuario confirma la ficha** antes de seguir.
2. **La herramienta `tools/modelos/personajes.py`,** sobre `rigs.py` y `humanoide.py`:
   - **normalizar:** el frente de +Z a +X (el del juego), los pies en el origen y la altura de su clase y su oficio;
   - **calzarla sobre el esqueleto de su clase:**
     - marcas automáticas en la pose T: la coronilla, las manos, los pies, la entrepierna y los hombros; los codos y las
       rodillas, por proporción;
     - un warp de placas delgadas lleva el cuerpo de la clase a la persona, y sus pesos pasan a la malla nueva (los del
       punto más cercano, alisados);
     - las articulaciones de la clase **no cambian**: la persona se ajusta a las proporciones de la clase, y así los
       clips sirven sin deformarla;
     - antes, verificar la pose del cuerpo de la clase (T o A) y llevar la persona a esa pose;
   - **el color:**
     - el frente, proyectado desde su imagen (el recorte del verde);
     - la espalda, el color dominante de cada hueso, sin la cara en la nuca;
     - en una textura chica (256×512) o por vértice, según lo que admita el shader de modelos;
   - **normales a 40°,** como en `patron.py`, y el `tris_max` del inventario;
   - **el GLB, sin clips:** solo la malla, la piel y el esqueleto.
3. **El cuerpo del niño** (`personaje.base.cuerpo_nino`): una clase nueva con `humanoide.py`, el esqueleto común a la
   escala y las proporciones de un niño, con sus clips.
4. **El motor:**
   - **los clips prestados:** en `props.c`, un modelo puede tomar los clips de otro (`anim:<id de la clase>` en el
     inventario), y se cargan una vez. Se comprueba que el esqueleto coincida (huesos, orden y nombres); si no, se avisa
     y se usa el cuerpo de la clase;
   - **el cuerpo de cada NPC según su oficio:** `personaje.npc.<oficio>` y sus variantes `_2`, `_3`…
     - cada persona recibe siempre la misma (se elige por su id);
     - si falta el modelo, va el cuerpo de la clase;
     - vale para la tropa, los enemigos, la gente de los pueblos y los personajes de la historia;
   - **el equipo:** los anclajes son los de su clase. La ropa y la armadura ya vienen en la malla.
     - Con la marca `ropa:incluida` no se dibujan coraza, botas ni casco encima; sí las armas, el escudo y la aljaba.
     - **Lo decide el usuario.**
5. **El reparto propuesto,** a confirmar con la ficha:
   - los guerreros con pieles de oso: `cuerpo_gigante` y variantes de `guerrero_nomada`;
   - los encapuchados oscuros: `sacerdote_culto`, `fanatico` y `captor_culto`;
   - la armadura laminar o la cota: `lancero`, `oficial`, `mercenario` y `jinete_arquero`;
   - las túnicas blancas: `nomada_desierto` y `comerciante`;
   - los ancianos y sabios con manto: `anciano`, `chaman`, `curandero` y `rey`;
   - las mujeres: `cuerpo_mujer` y sus variantes, y `madre`;
   - los niños: `nino`;
   - el resto de los nómadas: `pastor`, `campesino`, `herrero`, `explorador`, `cazador_bosque`, `pescador_fiordo`,
     `bandido`, `refugiado`, `prisionero` y `obrero`.
6. **En tandas:**
   - primero, de 8 a 10 personas: una por clase y los oficios que más se ven (bandido, guerrero nómada, mujer, niño y
     sectario), para probar la herramienta y el motor;
   - después, el resto.
7. **Validar:**
   - `--ver` de cada una con sus clips: caminar, atacar, montar y morir;
   - una aldea y la tropa llenas;
   - el rendimiento en el PC, y el tamaño del APK y la memoria en Android;
   - las pruebas: `test_anim_index_*`, el emparejado de esqueletos y la elección del modelo por oficio.

## Fuera de lo pedido (opcional)
- Los 6 props de `IMPORTED/Props`, con `equipo.py`: el sable, el hacha, el odre, la coraza de escamas, el casco con
  almófar y la espada.
- El cofre decorado (`CHARACTERS/MODELS/27_11/hy3d-model.glb`), para `utileria.objeto.cofre`.
- El pez, si el usuario genera su malla.

## Lo que decide el usuario
1. La ficha del reparto: qué malla va a qué oficio.
2. La ropa de la malla, o el equipo del juego encima.
3. El color de la oveja y la liebre: una paleta o imágenes de referencia.
4. Si se quieren los props, el cofre y el pez.

## Orden y tamaño

| Fase | Tamaño | Versión |
|---|---|---|
| 1. La montura que anda | Chica | v0.17.5, con la fase 2 |
| 2. La oveja y la liebre | Chica | v0.17.5 |
| 3. Los humanoides | Grande, en tres tandas: la herramienta y la primera tanda; el motor (clips prestados, cuerpo por oficio y equipo); el resto | v0.18.0 |

**Cada fase cierra igual:**
- los chequeos: `sim_tests`, `guardas.py`, i18n, inventario, animaciones, íconos, esquema, modelos y las partidas de
  referencia;
- las capturas, miradas;
- los documentos: `README.md`, `docs/ROADMAP.md`, `docs/GUIA_IA.md` (sección 9), `docs/CAPTURAS.md` y
  `assets/models/README.md`;
- el PR, el CI, la fusión y la release.
