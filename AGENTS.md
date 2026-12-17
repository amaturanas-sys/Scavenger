# SCAVENGERS THRIVE — instrucciones para Freebuff y Claude Code

Freebuff lee este archivo al empezar cada sesión, y Claude Code también: `CLAUDE.md` lo importa. Los dos hacen
el ciclo entero (implementar, verificar, fusionar y publicar) y se turnan: cualquiera sigue lo que dejó el
otro. Cline y Copilot tienen las mismas reglas en `.clinerules` y `.github/copilot-instructions.md`: el bloque
común es idéntico en los tres. El detalle (el flujo con sus comandos, cómo mirar el juego, lo que ya salió mal
y el estado del proyecto) está en `docs/GUIA_IA.md`.

**Lo primero de cada sesión:** `git fetch origin` y leer `docs/RELEVO.md` tal como está en `origin/main`
(`git show origin/main:docs/RELEVO.md`): cómo quedó todo, qué está a medias y qué sigue. Con el usuario, en
español, de tú y en pocas líneas.

<!-- reglas-comunes:inicio -->
<!-- Este bloque es igual en .clinerules, en .github/copilot-instructions.md y en AGENTS.md: se cambia
     en los tres a la vez (tools/ci/guardas.py lo comprueba). El detalle de todo está en docs/GUIA_IA.md. -->

## Cómo se reparte el trabajo
- **Cline y Copilot, en el Codespace, hacen la primera versión** de cada tarea: en su rama, con sus pruebas
  y su PR. **No** tocan `VERSION`, ni las novedades del `README.md`, ni `docs/ROADMAP.md`; **no** fusionan
  PRs y **no** publican releases. Al terminar, el PR queda listo con la sección «Para Claude» llena.
- **Claude Code y Freebuff hacen el ciclo entero y se turnan:** implementan; verifican y terminan lo del
  Codespace (leen el diff, corrigen, completan pruebas y documentos); suben la versión, fusionan y publican
  la release. Cualquiera de los dos sigue lo que dejó el otro: el relevo está en `docs/RELEVO.md`, que se
  lee al empezar y se pone al día al terminar. Trabaja uno por vez: el que diga el usuario.
- **La excepción de Cline y Copilot:** si el usuario te lo pide porque Claude Code no tiene tokens, haces la
  versión, el PR, la fusión y la release como dice `docs/GUIA_IA.md` (sección 4, «Sin Claude Code»), y el
  PR lo cuenta.
- Lee `docs/GUIA_IA.md` al empezar cada sesión. Ante una duda, o si la tarea choca con estas reglas,
  pregunta al usuario antes de seguir. Si la tarea es grande o ambigua, primero un plan corto (archivos,
  pruebas, documentos) y esperar su OK.

## Respetar lo que ya existe
- **Antes de escribir un sistema, búscalo** con `git grep` y extiéndelo. Nunca armes uno paralelo ni uno
  que «reemplace más adelante» al que hay: ya pasó con el campamento desde JSON, el `anim_system`, el
  campamento nodal y `src/entities/`, y todo eso rompió el CI o quedó sin usar.
- **Cambia solo lo que la tarea pide.** No reescribas archivos ni funciones que andan: el diff tiene que
  mostrar tus líneas, no un archivo rehecho. No borres código de otros sin decirlo en el PR.
- **Las pruebas solo crecen:** en `tests/test_main.c` agregas funciones nuevas con su `RUN`. Nunca
  borras, recortas, mueves ni comentas una prueba que existe. Si una falla, el error está en tu cambio.
- **Las herramientas compartidas no se cambian para que algo pase:** `tools/assets/`, `tools/save/`,
  `tools/modelos/`, `tools/ci/`, `.github/workflows/`, `.devcontainer/` y `CMakeLists.txt` (ahí solo
  agregas tu `.c`). Si una te frena, detente y pregunta.
- **Nada de marcadores:** ni archivos vacíos, ni modelos o texturas de mentira, ni carpetas nuevas en la
  raíz o en `src/` sin acordarlo.
- **Lo generado no se edita a mano:** `docs/INVENTARIO.md`, `docs/ANIMACIONES.md`,
  `src/game/save_schema.inc`, el atlas de íconos y el del suelo (de sus grafos de nodos,
  `arte/fuentes/texturas/terreno.json`) salen de sus scripts.
- **Lo que escribes dice la verdad:** el PR, los commits y los documentos cuentan solo lo que el diff hace
  y está probado. Nada de carpetas, teclas o sistemas que no existen. Un commit que no subiste no es un
  punto de partida para nadie.

## Git
1. **Una tarea por rama, desde `main` al día:** `git fetch origin` y
   `git switch -c cline/<tarea> origin/main` (Copilot: `copilot/<tarea>`; Freebuff: `freebuff/<tarea>`).
   Claude Code trabaja en la rama `claude/…` que le da su sesión.
2. **Nunca trabajes en `main`, ni en la copia local:** todo commit va en tu rama.
   - Nunca subas a `main`, a `claude/*` (Claude Code, solo a la suya) ni a ramas ajenas. Para seguir lo que
     dejó otro, lo traes a tu rama: `git merge origin/<su rama>`.
   - Nunca `--force`, ni `rebase` de algo ya subido.
   - Nunca `gh pr merge` con `--admin` ni con `--auto`. Fusionan Claude Code o Freebuff: squash, con el CI
     verde (Cline y Copilot, solo con la excepción de arriba).
3. **Al terminar cada sesión, sube tu rama aunque falte algo:** `git push -u origin <tu rama>`. Lo que vive
   solo en el Codespace se pierde. A medias, el PR va como borrador (`gh pr create --draft`).
4. **Antes de cada push:**
   - `git fetch origin && git merge origin/main` (con conflictos, lo de `main` manda);
   - compilar de cero y correr todas las pruebas de abajo;
   - `git diff origin/main...HEAD --stat` lista solo archivos de tu tarea.
5. **El PR** sigue `.github/pull_request_template.md`. Si el CI queda rojo, lo arreglas en la misma rama;
   si no ves la causa, lo dices en el PR y paras.

## Pruebas antes de subir (lo mismo que el CI)
```bash
rm -rf build && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build
./build/sim_tests
python3 tools/ci/guardas.py
python3 tools/assets/i18n.py extraer && python3 tools/assets/i18n.py check
python3 tools/assets/inventario.py check && python3 tools/assets/inventario.py doc --verificar
python3 tools/assets/animaciones.py check && python3 tools/assets/animaciones.py doc --verificar
python3 tools/assets/iconos.py check
python3 tools/save/esquema.py check
python3 tools/modelos/modelos.py check && .venv/bin/python tools/modelos/test_modelos.py
cmake -E copy_directory assets build/assets
(cd build && xvfb-run -a ./estepa --probar-partidas ../tests/partidas)
```
- **`tools/ci/guardas.py`** frena lo que ya salió mal: pruebas borradas o recortadas, archivos vacíos,
  texto roto, tipos repetidos, enums que crecen por el medio, archivos sueltos. Sus errores se arreglan,
  no se esquivan.
- **Que compile no alcanza:** saca una captura del lugar que cambió (`docs/GUIA_IA.md`, sección 7) y
  mírala.
- **Cada salida se lee entera:** nunca `| head` ni `| tail` sobre la compilación o las pruebas. Solo la
  carpeta `build/`, de cero: una vieja no prueba nada.
- **Si algo falla, lo dices con el error exacto.** Nunca digas que algo anda sin la salida que lo muestra.

## El código (gcc, MSVC y el NDK de Android)
- **Las carpetas:** `src/sim/` es C puro, sin raylib, con las reglas y sus pruebas. `src/game/`,
  `src/world/` y `src/ui/` usan raylib. Ver `docs/ARQUITECTURA.md`.
- **C11 llano:** sin arreglos de largo variable, sin extensiones de GNU, sin `unistd.h` ni `dirent.h` en
  `src/` y sin `M_PI`.
- **Cero advertencias nuevas.** Los shaders, también en GLSL ES 100, con `precision highp float;` en el de
  vértices (en muchos móviles y en Mesa, `mediump` es de 16 bits y lo lejano del origen se deforma; el de raylib
  también va en `highp`, desde `CMakeLists.txt`) y un respaldo si no compila (ver `src/world/terrain.c`).
- **La memoria:** arreglos fijos (`*_MAX`) y estructuras planas. Nada se reserva ni se carga dentro del
  bucle de cuadros. Sin bibliotecas nuevas.
- **Un `.c` nuevo** va en `CMakeLists.txt`. Un tipo vive en un solo header.
- **Renombrar o quitar algo:** `git grep` todos sus usos y arreglarlos en el mismo commit.
- **raylib:** nunca un `Material` en `{ 0 }` en `DrawMesh` (`LoadMaterialDefault()` una vez), y
  `LoadShaderFromMemory(vs, fs)` con el de vértices primero.
- **El mundo** (relieve, agua, regiones, vegetación, lugares y estaciones): antes de tocarlo, lee
  `.claude/skills/mundo/SKILL.md`. Va por capas, y cada capa lee las de abajo sin cambiarlas: la vegetación
  no toca el relieve y un pueblo no desvía un río. La estación cambia cómo se ve algo, no dónde está.

## Los datos
- **Los textos:** todo lo visible pasa por `T("...")` o `N_("...")` y se traduce en `assets/i18n/en.tsv`
  (`i18n.py faltan` lista lo que falta). Documentos, comentarios y mensajes, en español y en UTF-8.
- **Los enums crecen al final,** justo antes de su `_COUNT`: las partidas guardan números.
- **Las partidas:** un campo nuevo de un struct que se guarda empieza en cero. Después se corre
  `python3 tools/save/esquema.py` (ver `docs/PARTIDAS.md`).
- **Inventario e íconos:** los objetos nuevos van en `assets/inventario.tsv` y después `inventario.py doc`.
  Los íconos, con `iconos.py generar`.

## Modelos 3D: TRELLIS.2 + RigNet + GRAIL → el juego (`tools/modelos`)
**Paso 0, la imagen de referencia: Perchance**, por defecto. Los prompts y las pautas están en
`.claude/skills/modelos/SKILL.md`, paso 2.
- **Hay dos clases de imagen:**
  - la hoja de tres vistas (frente | lado | espalda), para `piezas.py` o los voxeles;
  - **una sola vista**, para TRELLIS.2. Con la hoja, TRELLIS hace un modelo por cada vista: así salieron los tres
    lobos en una malla del PR #164.
- **Para guardarla** en `arte/referencias/<ID>/`, con su procedencia:
  `python3 tools/fetch_perchance_ref.py <ID> --url "<enlace>" --vista hoja|unica --prompt "<prompt>"` (o
  `--archivo`).
- **Sin envoltorios no oficiales de Perchance** (`eeemoon/perchance`, `afrozthalam/perchance-api`).

Cuando el usuario pase la URL de un `.glb`:
1. **Nunca** le pidas que baje o vuelva a subir archivos desde la tablet.
2. **El id:** `python3 tools/modelos/modelos.py estado` (lo pendiente) o `inventario.py faltan <categoría>`.
3. **Traerlo:** `python3 tools/modelos/modelos.py traer <ID> --url "<URL>" --fuente trellis2 --girar 90`.
   Deja el modelo al estilo del juego (low-poly, colores planos, la medida del inventario, el frente a +X
   y el origen en la base). Lo marca `importado` y anota su procedencia en
   `arte/modelos/models_manifest.json`.
4. **Mirarlo:** desde `build/`, `xvfb-run -a ./estepa --ver <ID> --frames 40 --screenshot ver.png`. Si el
   frente no mira a la cámara, `traer` otra vez con otro `--girar` y `--reemplazar`.
5. **Subirlo** como cualquier tarea: el GLB, `assets/inventario.tsv`, `docs/INVENTARIO.md` (generado) y el
   manifiesto, en su rama y con su PR.

Además:
- **La ruta sale del id:** `assets/models/<categoría>/<sub>/<nombre>.glb`. Las categorías son las de
  `tools/assets/inventario.py`: no se inventan otras (como `personajes`, en plural).
- **Personas, animales y mecanismos** llevan esqueleto y los clips obligatorios de `docs/ANIMACIONES.md`.
  El riggeado entra con `traer <ID> --archivo <archivo> --riggeado`.
- **Sin código C** para registrar un modelo o un clip: el motor los carga por nombre (`src/world/props.c`).
- **`python3 tools/modelos/modelos.py check`** tiene que pasar (triángulos, medida, base y texturas).

## Al terminar
- **En el PR,** llena la sección «Para Claude»: qué hiciste, qué falta, cómo lo probaste (con números),
  dónde mirar y tus dudas. Si lo hicieron Claude Code o Freebuff, es para el otro cuando vuelva.
- **Claude Code y Freebuff** ponen al día `docs/RELEVO.md` (cómo queda todo y una línea en el registro) en
  su rama, antes de fusionar o de dejar algo a medias.
- **Al usuario,** en español y en pocas líneas: lo que cambió, el enlace del PR y lo pendiente. Lo que no
  se pudo, con el error exacto.
<!-- reglas-comunes:fin -->

## El relevo entre Claude Code y Freebuff
- **Uno por vez, el que diga el usuario.** Si `docs/RELEVO.md`, un PR abierto o una rama reciente muestran
  trabajo del otro a medias, no empiezas otra cosa encima sin preguntar.
- **Al empezar:**
  1. `git fetch origin --prune` y `docs/RELEVO.md` de `origin/main`.
  2. Lo que quedó a medias: los PR abiertos (`gh pr list`; Claude Code, en la nube:
     `gh api "repos/{owner}/{repo}/pulls"`) y las ramas subidas hace poco
     (`git for-each-ref --sort=-committerdate --count=6 --format='%(committerdate:short) %(refname:short)' refs/remotes/origin`).
     El relevo de esa rama dice dónde quedó: `git show origin/<su rama>:docs/RELEVO.md`. Ante la duda,
     pregúntale al usuario.
  3. Lo que hizo el otro desde tu último turno: el registro del relevo y `git log origin/main`. Si ves algo
     mal, lo dices y lo corriges en tu PR.
  4. Tu rama, desde `origin/main` (arriba, «Git»). Para seguir lo que el otro dejó a medias, lo traes:
     `git merge origin/<su rama>`.
- **Al terminar** (la tarea, la sesión o los tokens):
  1. Commit y push de tu rama, aunque falte algo.
  2. `docs/RELEVO.md` al día, en tu rama: «Ahora» (la versión, lo que queda abierto y lo que sigue) y una
     línea nueva arriba en el «Registro» (la fecha, quién, la rama o el PR, lo hecho y lo pendiente).
  3. Terminado y con el OK del usuario: el PR, el CI verde y el squash merge (abajo). A medias: el PR en
     borrador, para que el otro lo encuentre; si el usuario no quiere PR, la rama y lo que falta van en tu
     mensaje final.
- **El PR que queda es el de quien termina:** si sigues algo a medias del otro, abres tu PR y cierras el
  suyo con un comentario que enlaza el tuyo.
- **Los conflictos al traer `main` o la rama del otro:**
  - lo generado se vuelve a generar, no se mezcla a mano: `python3 tools/save/esquema.py`,
    `python3 tools/assets/inventario.py doc`, `python3 tools/assets/animaciones.py doc` y
    `python3 tools/assets/i18n.py extraer`;
  - en `docs/RELEVO.md` quedan las líneas de los dos en el registro;
  - en lo demás manda `main`, y el trabajo nuevo de tu tarea se acomoda encima.

## El PR, la fusión y la release
1. **El PR a `main`,** con `.github/pull_request_template.md`, un título en español y, al final del cuerpo,
   quién lo hizo. Freebuff: `gh pr create --base main --title "…" --body-file <archivo>` (`--draft` si está
   a medias).
2. **El CI:** `gh pr checks <número> --watch`. Si queda rojo, se arregla en la misma rama.
3. **La fusión,** con el CI verde y el OK del usuario: `gh pr merge <número> --squash`. Nunca `--admin` ni
   `--auto`, y nunca un push a `main`. La rama del PR se borra sola al fusionar.
4. **La versión y la release, cuando el usuario las pide,** en el PR de la tarea o en uno propio:
   - `VERSION`;
   - la sección «… (vX.Y.Z)» del `README.md`, con la versión exacta (la guarda la busca);
   - su línea en `docs/ROADMAP.md` y la sección 9 de `docs/GUIA_IA.md`;
   - `tools/release/notas.md`: las novedades nuevas arriba; las de la versión anterior pasan a
     «De la vX.Y.Z»;
   - fusionado el PR, la release sobre `main`: `gh workflow run release.yml --ref main` (o la etiqueta:
     `git tag vX.Y.Z origin/main` y `git push origin vX.Y.Z`). Al terminar el workflow, la release tiene que
     traer el APK y el ZIP de Windows (`gh release view vX.Y.Z`).

## Los commits
- En español: una línea con lo que cambia y, abajo, el porqué y los números.
- Dicen quién los hizo: Freebuff termina el mensaje con la línea `Agente: Freebuff`; Claude Code, con sus
  líneas de atribución. Las líneas que agregue cada herramienta se dejan.
- Solo los archivos de la tarea (`git add <archivos>`, no `git add -A`): ni `build/`, ni capturas de prueba,
  ni archivos sueltos en la raíz.

## Solo para Freebuff
- **Dónde correrlo:** en la terminal del Codespace, en la carpeta del repo: `freebuff`. Ahí está todo lo que
  piden las pruebas (el compilador, Xvfb, `.venv`) y `gh` con sesión. `.devcontainer/setup.sh` lo instala;
  si falta, `npm install -g freebuff`.
- **Una vez por copia del repo:** `git config core.hooksPath .githooks` (el pre-push no deja subir a `main`
  ni a `claude/*`). En el Codespace ya lo hace `setup.sh`.
- **`gh auth status`** tiene que mostrar una sesión. Si un comando de `gh` dice que falta un permiso, se lo
  dices al usuario con el error exacto (`docs/GUIA_IA.md`, sección 13).
- **Las capturas se miran** (`docs/GUIA_IA.md`, sección 7). Si no puedes ver imágenes, pides al usuario que
  abra el PNG: nunca digas que algo se ve bien sin que alguien lo haya mirado.
- **Las skills y las herramientas** son las de Claude Code, con sus equivalentes (abajo).

## Lo que usa Claude Code, en Freebuff
Las skills son las mismas: Freebuff carga solas las 25 de `.claude/skills/` (y las de `.agents/skills/`, si
las hubiera), igual que Claude Code y Copilot. Se las ofrece al modelo por su descripción, y cada una es
también un comando: `/skill:<nombre>`. La guarda `skills` (`tools/ci/guardas.py`) comprueba que todas carguen.

| En Claude Code | En Freebuff |
|---|---|
| Las skills del proyecto: `estepa` (siempre), `mundo`, `estetica`, `modelos`, `animaciones` y `cad` | Las mismas: entran solas o con `/skill:<nombre>`. |
| Las de terceros: C/C++, pruebas, depuración, revisión, diseño de juego y Blender (`.claude/skills/THIRD_PARTY.md`) | Las mismas. |
| Buscar y leer en la web (WebSearch y el agente web-fetch) | `web_search` y `read_url`. |
| Explorar el código (el agente Explore) | Sus subagentes de búsqueda de archivos, que entran solos. |
| Mirar una captura (leer el PNG) | `read_files` con la ruta del PNG, con un modelo que vea imágenes (Solar Pro y Solar Mini son solo texto). Si no puedes, se la pides al usuario. |
| GitHub (`gh`) | `gh`, con la sesión del Codespace. |
| Google Drive (las referencias del usuario) | El conector es de la cuenta de Claude y no llega a Freebuff. El usuario comparte la carpeta o el archivo («cualquier persona con el enlace») y se baja con `.venv/bin/gdown --folder "<enlace>" -O arte/referencias/<id>/` (un archivo solo, sin `--folder`). |
| Higgsfield | También es un conector de la cuenta de Claude, y el juego no lo usa: no hace falta. |
| Los agentes `gamedev-*` y `/gamedev` | Son de Claude Code: Freebuff tiene sus propios subagentes. |

- **Las rutas de las skills:** Freebuff le dice al modelo que `scripts/`, `references/` y `assets/` van desde la
  carpeta de la skill. Vale para las de terceros, que traen `references/` y `scripts/`. En las del proyecto,
  `assets/`, `tools/` y `docs/` van desde la raíz del repo: `assets/inventario.tsv`, no
  `.claude/skills/<skill>/assets/…`.
- **Lo que una skill pide de Claude Code** (el tool `Skill`, el agente Explore, `TodoWrite`) se hace con lo
  de la tabla. Las herramientas del repo (`tools/…`, el juego con `--screenshot`) son las mismas.
