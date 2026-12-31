# Guía para trabajar con IA en SCAVENGERS THRIVE

Para Cline y Copilot en el Codespace, y para Claude Code y Freebuff. Dice cómo se reparte el trabajo entre
ellos, el flujo de cada cambio con sus comandos, las reglas que no se rompen, las guardas que las hacen
cumplir, lo que ya salió mal y el estado del proyecto.

- **`.clinerules`** (Cline), **`.github/copilot-instructions.md`** (Copilot) y **`AGENTS.md`** (Freebuff; Claude
  Code lo importa desde `CLAUDE.md`) tienen las reglas en corto. Cada herramienta carga las suyas en cada sesión,
  y las tres comparten un bloque idéntico.
- **El relevo entre Claude Code y Freebuff** (cómo quedó todo, qué está a medias y qué sigue) está en
  [RELEVO.md](RELEVO.md).
- **Acá está el detalle.**
- **Al final**, el prompt maestro para empezar una sesión y las plantillas para pedir cada tarea y su
  verificación.

## 1. El proyecto en un minuto

- **El juego:** *SCAVENGERS THRIVE — THEY COME FROM THE STEPPES* (nombre interno `estepa`), en C11 con
  raylib 5.5, a 640 × 360. Corre en Windows y en Android (APK); se desarrolla en Linux.
- **Dónde va:**
  - la versión está en `VERSION`;
  - lo hecho y lo pendiente, en [ROADMAP.md](ROADMAP.md);
  - el plan vigente, en [PLAN_HERRAMIENTAS_IA.md](PLAN_HERRAMIENTAS_IA.md);
  - las novedades de cada versión, en el `README.md`.
- **Las carpetas:**
  - `src/sim/`: C puro, sin raylib. Todo lo que tiene reglas va acá y se prueba en `tests/test_main.c`.
  - `src/game/`: el juego (une la simulación con raylib: entrada, dibujo, diálogos).
  - `src/world/`: el dibujo del mundo (terreno, voxeles, vegetación, cuerpos, objetos sueltos).
  - `src/ui/`: la interfaz.
  - `src/entities/`: un andamiaje sin conectar (ver [ARQUITECTURA.md](ARQUITECTURA.md)).
  - `assets/`: el inventario (`inventario.tsv`), las traducciones (`i18n/en.tsv`), los modelos, los íconos.
  - `tools/`: los scripts de assets, partidas, modelos, Android, Windows, capturas y las guardas del CI
    (`tools/ci/guardas.py`).
  - `arte/`: lo que no va en el juego. Las fuentes que subió el usuario están en `arte/fuentes`, con la herramienta que
    lee cada una (`arte/fuentes/README.md`). Antes estaban en `IMPORTED/`, en una rama que ya no existe.
  - `tests/`: las pruebas del núcleo y las partidas de referencia (`tests/partidas/`).
  - `third_party/`: el código de otros, tal cual y con su licencia al lado (hoy, FastNoise Lite). No se edita: se
    cambia de versión entera, con su línea en `docs/FUENTES_ASSETS.md`.
  - `docs/`: la documentación, siempre en español.
- **Los documentos:**

| Documento | Qué tiene |
|---|---|
| `README.md` | Compilar, controles, el Codespace y las novedades de cada versión. |
| [GDD.md](GDD.md) | El diseño y las reglas de cada sistema, con los nombres de sus funciones. |
| [ARQUITECTURA.md](ARQUITECTURA.md) | Los módulos de cada carpeta y qué hace cada uno. |
| [MUNDO.md](MUNDO.md) | La generación del mundo, el terreno, la vegetación, el cielo. |
| [AGUA.md](AGUA.md) | El diseño del agua del usuario, página por página, y sus cinco fases: lo hecho y lo que sigue. |
| [PARTIDAS.md](PARTIDAS.md) | El formato de las partidas y cómo cambiar un struct que se guarda. |
| [ARQUITECTURA_EDAD_DEL_HIERRO.md](ARQUITECTURA_EDAD_DEL_HIERRO.md) | El kit de edificios: casas, palacios, murallas, ruinas, obras. |
| [INVENTARIO.md](INVENTARIO.md), [ANIMACIONES.md](ANIMACIONES.md) | Generados por sus scripts: no se editan a mano. |
| [PLAN_HERRAMIENTAS_IA.md](PLAN_HERRAMIENTAS_IA.md), [ROADMAP.md](ROADMAP.md) | El plan, su estado y lo que falta. |
| [CAPTURAS.md](CAPTURAS.md) | Las capturas de cada pantalla y cómo se sacan. |
| [FUENTES_ASSETS.md](FUENTES_ASSETS.md) | Fuentes de assets con licencia abierta, y qué revisar antes de traer uno. |
| [NARRATIVA.md](NARRATIVA.md), [ESTILO_VISUAL.md](ESTILO_VISUAL.md) | La historia y el estilo. |
| `.claude/skills/estepa`, `modelos`, `animaciones`, `mundo` | Las convenciones, las tuberías de modelos y animaciones, y las capas del mundo (sirven de guía para todas las IA). |

## 2. Cómo se reparte el trabajo

El Codespace hace la primera versión de cada cosa; Claude Code o Freebuff la verifican, la corrigen y la
publican. Así cada release sale revisada por quien conoce todo el proyecto, y nada se fusiona sin esa revisión.
Claude Code y Freebuff, además, implementan por su cuenta y se turnan (abajo, «El relevo»).

| Paso | Quién | Qué hace |
|---|---|---|
| 1. Pedir | El usuario | Le pasa la tarea a Cline o a Copilot con la plantilla de la sección 12 (o a Claude Code o a Freebuff, que la hacen entera). |
| 2. Implementar | Cline o Copilot, en el Codespace | Rama `cline/<tarea>` o `copilot/<tarea>`: el código, sus pruebas nuevas y el documento del sistema. Abre el PR con la sección «Para Claude» llena. No toca `VERSION`, ni las novedades del `README.md`, ni el `ROADMAP`. No fusiona. |
| 3. Verificar | Claude Code o Freebuff | Lee el diff entero, corre todo, mira capturas, corrige lo que esté mal y completa pruebas y documentos (sección 4). |
| 4. Publicar | Claude Code o Freebuff | Sube la versión, abre su PR con todo, lo fusiona con el CI verde, cierra el PR original y publica la release con el ZIP y el APK. |
| 5. Informar | Claude Code o Freebuff | Le cuenta al usuario qué encontró, qué corrigió y los enlaces, y pone al día [RELEVO.md](RELEVO.md). |

- **Por qué quien verifica abre su propio PR:** cada uno sube solo a su rama (`claude/…` o `freebuff/…`).
  Toma la rama del Codespace tal cual (con su historia y los `Co-authored-by`), le suma sus correcciones y
  abre el PR desde ahí. El PR original se cierra con el enlace al nuevo.
- **Cada error nuevo que encuentre la verificación** se vuelve una regla (en el bloque común) o una
  guarda (en `tools/ci/guardas.py`), para que no se repita.
- **Lo que Claude Code o Freebuff hagan solos** (una fase grande, un arreglo) sigue el mismo flujo, con su PR.
- **Sin Claude Code ni Freebuff,** el usuario hace los pasos 3 y 4 por su cuenta, o se los pide a Cline o a
  Copilot: sección 4, «Sin Claude Code».

### El relevo: Claude Code y Freebuff, por turnos

Claude Code (en la nube, en claude.ai/code) y Freebuff (en la terminal del Codespace) hacen lo mismo:
implementan, verifican, hacen commit y push, abren el PR, lo fusionan y publican la release. Cuando a uno se le
acaban los tokens, sigue el otro. Las reglas son las mismas para los dos: `AGENTS.md`, que Freebuff lee solo y
Claude Code importa desde `CLAUDE.md` (la guarda comprueba las dos cosas).

- **Uno por vez,** el que diga el usuario: nunca los dos a la vez, ni sobre la misma tarea.
- **El relevo es [RELEVO.md](RELEVO.md):** cómo quedó todo (la versión, lo que está a medias, lo que sigue) y
  un registro de cada turno, lo más nuevo arriba. Quien termina lo pone al día en su rama, antes de fusionar o
  de dejar algo a medias; quien empieza lo lee en `origin/main`, junto con los PR abiertos y las ramas subidas
  hace poco.
- **Las ramas:** Freebuff, `freebuff/<tarea>` desde `origin/main`; Claude Code, la `claude/…` que le da su
  sesión. Ninguno sube a la rama del otro: para seguir lo que el otro dejó a medias, lo trae a la suya
  (`git merge origin/<su rama>`), y el PR que queda es el de quien termina (el del otro se cierra con el
  enlace).
- **Mejor fusionar antes de pasar el turno:** con la tarea terminada y el OK del usuario, PR, CI verde y
  squash merge, y el próximo empieza desde `main`. A medias, el PR en borrador.
- **Los conflictos:** lo generado se vuelve a generar (`esquema.py`, `inventario.py doc`, `animaciones.py doc`,
  `i18n.py extraer`); en `RELEVO.md` quedan las líneas de los dos; en lo demás manda `main`.
- **La firma:** los commits de Freebuff terminan con la línea `Agente: Freebuff`; los de Claude Code, con sus
  líneas de atribución. El PR dice quién lo hizo («Lo hizo», en la plantilla).
- **Al volver,** cada uno lee lo que hizo el otro desde su último turno (el registro y `git log`) y corrige en
  su PR lo que vea mal.
- **Freebuff en el Codespace:** `setup.sh` lo instala (`npm install -g freebuff`, con el Node de
  `devcontainer.json`) y deja el pre-push; se abre con `freebuff` en la terminal, desde la carpeta del repo. Ahí
  tiene todo lo que piden las pruebas, y `gh` con sesión. Los pedidos de ejemplo, en la sección 12.
- **Las mismas skills y herramientas:** Freebuff carga solo las skills de `.claude/skills/`, y lo demás que usa
  Claude Code tiene su equivalente en `AGENTS.md` («Lo que usa Claude Code, en Freebuff»): la web, explorar el
  código, mirar las capturas y las referencias del Drive del usuario (con `gdown`, que también instala
  `setup.sh`). Los conectores de la cuenta de Claude (Drive, Higgsfield) no llegan a Freebuff.

## 3. El flujo en el Codespace

Cada paso evita un error que ya pasó (ver la sección 8). Freebuff, que también trabaja en el Codespace, sigue
estos pasos con su rama `freebuff/<tarea>` y además publica (sección 4).

1. **Entender antes de tocar:**
   - Leer el documento del sistema y su código. Buscar con `git grep` si ya existe algo que lo haga: se
     extiende lo que hay; no se arma un sistema paralelo.
   - Si la tarea es grande o ambigua, proponer al usuario un plan corto (archivos, pruebas, documentos) y
     esperar su OK.
2. **Rama nueva desde el `main` al día** (nunca en `main`, tampoco en la copia local):
   ```bash
   git fetch origin
   git switch -c cline/<tarea> origin/main    # Copilot: copilot/<tarea>; Freebuff: freebuff/<tarea>
   ```
3. **Implementar:**
   - Las reglas, en `src/sim/`, con sus pruebas nuevas al final de `tests/test_main.c` (una función
     `test_…` y su `RUN`).
   - El dibujo y la entrada, en `src/game/` o `src/world/`.
   - Los textos visibles, con `T()` o `N_()`.
   - Un `.c` nuevo, en `CMakeLists.txt`.
   - Solo lo que la tarea pide: el diff muestra tus líneas, no archivos rehechos.
4. **Probar todo** (lo mismo que corre el CI):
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
   - Si `i18n.py check` falla, falta traducir: `python3 tools/assets/i18n.py faltan` los lista y se
     traducen en `assets/i18n/en.tsv`.
   - Si cambió un struct que se guarda: `python3 tools/save/esquema.py` (ver PARTIDAS.md).
   - Sin `.venv` (un contenedor nuevo), la prueba de los modelos la pide una vez:
     `python3 -m venv .venv && .venv/bin/pip install -r tools/modelos/requirements.txt`.
   - Cada salida se lee entera, sin `| head` ni `| tail`.
5. **Mirar el juego** (sección 7): una captura del lugar que cambió, y abrir la imagen. Un juego que
   compila igual puede caerse en el primer cuadro.
6. **Documentar** el sistema que cambió (GDD, MUNDO, ARQUITECTURA…) y, si cambia lo que se ve, las
   capturas (`bash tools/capturas.sh build`). La versión y las novedades las escribe Claude.
7. **Antes de subir, traer `main` y repetir el paso 4:**
   ```bash
   git fetch origin && git merge origin/main   # con conflictos, lo de main manda
   ```
   `git diff origin/main...HEAD --stat` tiene que listar solo los archivos de la tarea.
8. **Commit, push y PR:**
   ```bash
   git add <los archivos de la tarea> && git commit -m "Lo que cambia: en una línea, en español"
   git push -u origin cline/<tarea>
   gh pr create --base main --title "..." --body-file <el cuerpo con la plantilla>   # --draft si falta algo
   ```
   - El mensaje y el PR dicen lo que hace el diff de verdad, con los números.
   - La sección «Para Claude» de la plantilla, llena: qué está hecho, qué falta, dónde mirar.
   - Al terminar la sesión, la rama siempre subida, aunque falte (como borrador).
9. **El CI:** se mira una vez con `gh pr checks <número>`; si queda rojo, se arregla en la misma rama.
   Cline y Copilot nunca `gh pr merge`: fusionan Claude Code o Freebuff.
10. **Informar al usuario** (sección 10), con el enlace del PR.

### Las skills en el Codespace (para pulir lo que se ve)

Las skills del proyecto están en `.claude/skills/`. Se usan en el Codespace para refinar lo estético sin
gastar a Claude, y el flujo de arriba no cambia: rama, PR, y Claude verifica y fusiona.

| Quién | Cómo las usa |
|---|---|
| Copilot (modo agente de VS Code, con el harness Local o el de Copilot, y el agente que abre PRs) | Las carga por su cuenta desde `.claude/skills/` (también lee `.github/skills/` y `.agents/skills/`). Entra la que corresponde por su descripción, la que se pide con `/` (`/estetica`) o la que se nombra en el pedido. |
| Claude Code | Las carga por su cuenta. |
| Freebuff | Las carga por su cuenta desde `.claude/skills/` (también lee `.agents/skills/`): entra la que corresponde por su descripción, o la que se pide con `/skill:<nombre>`. Lo que Claude Code hace con otras herramientas (la web, explorar el código, mirar capturas, el Drive del usuario) tiene su equivalente en `AGENTS.md`, «Lo que usa Claude Code, en Freebuff». |
| Cline | Se le pide que lea el `SKILL.md` de la que haga falta. |

- **Para lo que se ve, la skill `estetica`:**
  - el ciclo mirar → cambiar → volver a mirar, con el antes y el después lado a lado;
  - qué herramienta va para cada cosa: text-to-CAD (skill `cad`), la tubería de modelos (`modelos`), Kiln,
    Nomad, las animaciones (`animaciones`), los íconos, las texturas, las nubes y el logo.
- **El entorno lo deja `.devcontainer/setup.sh`:**
  - text-to-CAD en `.venv-cad`, con Chromium y sus bibliotecas para las fotos;
  - ImageMagick (`montage`);
  - Node 22 para Kiln, que viene de `devcontainer.json`.

  `devcontainer.json` también instala la extensión de Copilot Chat y activa `chat.useAgentSkills`, que hace
  falta en las versiones de VS Code donde las skills todavía son experimentales. Un Codespace creado antes de
  este cambio lo toma con *Codespaces: Rebuild Container*. Si solo falta text-to-CAD, alcanza con
  `python3 tools/assets/cad.py instalar`.
- **El agente `pulir`** (`.github/agents/pulir.agent.md`): se elige en el selector de agentes del chat de
  Copilot. Trae cargadas `estepa` y `estetica` y sigue el ciclo hasta el PR, sin tocar `VERSION` ni fusionar.
  Cuando Copilot toca modelos, texturas, íconos o cómo se dibuja el mundo, entra solo
  `.github/instructions/arte.instructions.md`, con las medidas y lo que no se hace.
- **Un pedido de ejemplo:** «Usa la skill estetica: saca fotos de `estructura.vivienda.yurta_comun` con
  `cad.py foto` y en el juego con `--ver`, compárala con su medida del inventario y con el estilo de
  `assets/models/README.md`, y propón qué pulir antes de tocar nada».
- **Lo que solo existe en Claude Code** (los agentes `gamedev-*`, `/gamedev`) no está para Copilot ni para
  Cline. VS Code puede mostrar esos agentes en su selector, porque lee `.claude/agents/`: no se usan.

## 4. La verificación de Claude Code (o de Freebuff)

Lo que hacen Claude Code o Freebuff con cada PR del Codespace, antes de publicar (con su propio trabajo, desde
el paso 3):

1. **Traer la rama** y crear la suya encima: `git fetch origin <rama>` y
   `git switch -c claude/<…> FETCH_HEAD` (Freebuff: `freebuff/<…>`; Claude Code en la nube, en la rama de su
   sesión: `git merge FETCH_HEAD`).
2. **Leer el diff entero** contra `main`, no solo el resumen del PR. Mirar sobre todo:
   - que haga lo que el PR dice, y nada que no diga (archivos rehechos, código ajeno borrado);
   - que no arme un sistema paralelo, ni deje andamiajes sin conectar ni marcadores;
   - las reglas de la sección 5: la arquitectura, los enums, las partidas, `T()`, la memoria por cuadro;
   - que cada regla nueva tenga su prueba y que ninguna prueba se haya aflojado;
   - que los documentos digan la verdad (teclas, carpetas, números).
3. **Correr todo de cero** (sección 3, paso 4), las guardas y las partidas de referencia, y **mirar** las
   capturas del lugar que cambió (también de noche, en invierno o donde la regla lo pida).
4. **Corregir** en su rama lo que esté mal y completar lo que falte: pruebas, documentos, traducciones.
5. **Versión y novedades:** `VERSION`, la sección «… (vX.Y.Z)» del `README.md`, la línea del
   `docs/ROADMAP.md`, la sección 9 de esta guía y `tools/release/notas.md` (las notas de la release: las
   novedades nuevas arriba, y las de la versión anterior pasan a «De la vX.Y.Z»).
6. **PR propio, CI verde, squash merge** y cerrar el PR original con el enlace al nuevo. `docs/RELEVO.md`, al
   día en el mismo PR.
7. **La release:** `gh workflow run release.yml --ref main` (o Actions → Release → Run workflow, o la
   etiqueta: `git tag vX.Y.Z origin/main` y `git push origin vX.Y.Z`), y comprobar que tenga el ZIP de
   Windows y el APK.
8. **Informar** al usuario: qué encontró, qué corrigió, los enlaces y lo pendiente.

### Sin Claude Code: el PR y la release los hace el usuario

Mientras Claude Code espera sus tokens, Freebuff sigue con el ciclo entero (sección 2, «El relevo»). Si tampoco
está Freebuff, el usuario publica por su cuenta o se lo pide a Cline o a Copilot (la excepción de sus reglas). Es
la misma lista de arriba:

1. **La rama:** una propia, desde `origin/main`: `git switch -c cline/<tarea> origin/main` (o `copilot/…`,
   `freebuff/…`). Si lo último de Claude todavía no está en `main` (una rama `claude/…` con commits que su PR no
   fusionó), se sigue encima de ella, `git switch -c cline/<tarea> origin/claude/<su rama>`, y el PR sale de la
   propia. A `claude/*` no se sube (`.githooks/pre-push`).
2. **Probar todo de cero** (sección 3, paso 4), con las guardas y las partidas de referencia, y mirar las capturas.
3. **Versión y novedades:** `VERSION`, la sección «… (vX.Y.Z)» del `README.md` (con la versión exacta: la guarda la
   busca), la línea del `docs/ROADMAP.md`, la sección 9 de esta guía y `tools/release/notas.md`.
4. **El PR** a `main` con `.github/pull_request_template.md` y, con el CI verde, **squash merge**.
5. **La release:** Actions → Release → Run workflow sobre `main` (o `gh workflow run release.yml --ref main`, o la
   etiqueta: `git tag vX.Y.Z origin/main` y `git push origin vX.Y.Z`). Comprobar que tenga el APK y el ZIP de Windows.
6. **El PR dice quién lo hizo y qué quedó sin revisar:** cuando Claude Code o Freebuff vuelven, lo leen y corrigen
   en un PR propio, y anotan el turno en `docs/RELEVO.md`.

### El entorno de Claude Code en la nube

El script del entorno (en claude.ai, fuera del repo) prepara cada contenedor nuevo:

- **`.venv`** con `tools/modelos/requirements.txt`, para las pruebas de modelos y de voxeles.
- **rtk, a prueba** ([rtk-ai/rtk](https://github.com/rtk-ai/rtk) v1.2.0, edición Apache-2.0, sin telemetría). Un hook
  antes de cada Bash (`.claude/settings.local.json`, fuera de git) reescribe `git`, `grep`, `ls`, `find`, `cat`,
  `head`, `tail` y `gcc`, entre otros, a su versión compacta (`rtk git status`…). Su configuración, en
  `~/.config/rtk/config.toml`.
  - **Lo que cambia:** `git diff` cambia las cabeceras (`diff --git`, `---`, `+++`) por un resumen; `ls`, sin
    fechas; `grep` con más de 25 aciertos por archivo (o 200 en total) sale recortado, con las líneas largas
    cortadas en «...» y el aviso `+N more … rtk recall <id>`.
  - **Lo que no cambia (probado):** los errores de compilación (también uno de 28 KB), las líneas `FALLO` de
    `sim_tests`, `cat`, `head` y `tail` de código, y los códigos de salida. No pasan por rtk `cmake --build`,
    `sim_tests`, `wc` ni los comandos que escriben a un archivo (`> x.patch`, `cat > f <<'EOF'`).
  - **La salida cruda:** `RTK_DISABLED=1 <comando>`; lo oculto, `rtk recall <id>`. **El ahorro:** `rtk gain` (se
    pierde con el contenedor).
  - **Se quita** si un error de compilación o un `FALLO` llega recortado: borrar el hook de
    `.claude/settings.local.json` y la parte de rtk del script del entorno, y avisar al usuario.

## 5. Reglas que no se rompen

**Respetar lo que ya existe:**
- Antes de escribir un sistema se busca con `git grep` y se extiende. Nunca uno paralelo ni uno que
  «reemplace más adelante» al que hay.
- Se cambia solo lo que la tarea pide; no se reescriben archivos ni funciones que andan.
- Las pruebas solo crecen: se agregan, nunca se borran, recortan, mueven ni comentan. Si un sistema entero
  se quita, sus pruebas van a `tests/retiradas.txt` con el motivo, y lo aprueba Claude.
- Las herramientas compartidas (`tools/assets/`, `tools/save/`, `tools/modelos/`, `tools/ci/`, el CI,
  `.devcontainer/`, `CMakeLists.txt` salvo para agregar un `.c`) no se cambian para que algo pase.
- Nada de marcadores: ni archivos vacíos, ni modelos de mentira, ni carpetas nuevas sin acordarlas.
- Los documentos, el PR y los commits dicen solo lo que el diff hace y está probado.

**El código** (CI compila con gcc en Linux, MSVC en Windows y el NDK en Android):
- **C11 llano:**
  - sin arreglos de largo variable (MSVC no los tiene);
  - sin extensiones de GNU (`typeof`, `__attribute__`, sentencias como expresión);
  - sin `unistd.h` ni `dirent.h` en `src/`;
  - sin `M_PI` (usar las constantes `PI` del código).
- **Cero advertencias nuevas** (`-Wall -Wextra -Wpedantic`, `/W4`).
- **Los shaders** también en GLSL ES 100, con `precision highp float;` en el de vértices (en muchos móviles, como
  los de GPU Mali o PowerVR, y en Mesa, `mediump` es de 16 bits: lo que va en coordenadas del mundo se deforma lejos
  del origen; el de raylib también va en `highp`, lo cambia `CMakeLists.txt`) y un respaldo si no compila. El CI los compila y
  dibuja también con OpenGL ES 2.0 (`-DOPENGL_VERSION="ES 2.0"`; ver el del agua, `src/world/terrain.c`).
- **La memoria:** arreglos fijos (`*_MAX`) y estructuras planas; nada se reserva por cuadro y no hay ECS
  genérico.
- **Sin bibliotecas externas nuevas** (cJSON ni ninguna): la compilación solo baja raylib. Si hace falta
  una, se pregunta.
- **raylib:**
  - nunca un `Material` hecho con `{ 0 }` en `DrawMesh` (se cae en el primer cuadro);
  - `LoadShaderFromMemory(vs, fs)` lleva el de vértices primero;
  - nada se carga dentro del bucle de cuadros.
- **Un tipo vive en un solo header.** Antes de renombrar o quitar algo (una función, un campo, un
  archivo): `git grep` todos sus usos y arreglarlos en el mismo commit.

**Los datos:**
- **Los textos:** todo lo visible pasa por `T("...")` o `N_("...")`, y se traduce en `assets/i18n/en.tsv`.
  Todo lo escrito, en español y en UTF-8.
- **Los enums crecen al final** (justo antes de su `_COUNT`): se guardan como números.
- **Las partidas:**
  - al cambiar un struct que se guarda: `python3 tools/save/esquema.py`;
  - un campo nuevo empieza en cero en las partidas viejas; si no puede, se sube la versión del bloque y
    se migra en `migrate()`;
  - un arreglo puede crecer; para achicarlo hace falta migrar. Ver PARTIDAS.md.
- **El inventario:** los objetos nuevos van en `assets/inventario.tsv` (después, `inventario.py doc`); los
  íconos se generan con `iconos.py generar`. Las categorías son las que ya existen.
- **Los modelos 3D** entran solo con `tools/modelos/modelos.py traer`, nunca a mano: cada id tiene una
  ruta fija.
- **Los generados no se editan a mano:** `src/game/save_schema.inc`, `docs/INVENTARIO.md`,
  `docs/ANIMACIONES.md`, el atlas de íconos y el del suelo (`assets/terrain/texturas.png`: sale de los grafos de
  `arte/fuentes/texturas/terreno.json` con `tools/assets/nodos.py terreno`).

**Git:**
- Ramas `cline/<tarea>` o `copilot/<tarea>` desde `origin/main`, una tarea por rama, nunca en `main`.
- Nunca se sube a `main`, a `claude/*` ni a la rama de otro. Nunca `--force`, ni `rebase` de algo ya
  subido. Si el push es rechazado: `git fetch` y `git merge origin/main`.
- Al terminar la sesión, la rama se sube aunque falte algo.
- Solo Claude fusiona (squash, borrando la rama) y publica. Nunca `--admin` ni `--auto`.

**Las versiones** (las suben Claude Code o Freebuff al publicar): `X.Y.Z`.
- Sube la Z en cada PR que cambia el juego (código, assets, reglas); la Y, en una fase o un sistema grande.
- Lo que solo toca documentos o configuración no sube la versión ni publica.

## 6. Las guardas automáticas

`tools/ci/guardas.py` corre en el CI de cada PR (en el paso de Linux, que es obligatorio para fusionar) y
antes de cada push en el Codespace (`.githooks/pre-push`). Cada guarda nació de un error de la sección 8:

| Guarda | Frena | El error que la originó |
|---|---|---|
| `lugar`, `basura` | Archivos sueltos en la raíz, carpetas nuevas en la raíz o en `src/`, registros, caches de Python. | `ASSETS_MANIFEST.md`, `build_log.txt`, `campamento.json`. |
| `vacio`, `formato` | Archivos vacíos en `assets/`, `arte/` o `android/`; un `.glb` o `.png` que no lo es. | 82 GLB y PNG de 0 bytes presentados como modelos. |
| `texto` | Texto roto por la codificación. | El «×» de «9 slots × 6» escrito como los bytes `\xc2\x97`. |
| `cmake` | Un `.c` de `src/` que no se compila. | `vat_example.c`. |
| `tipos` | El mismo tipo o enumerador en dos headers. | `ChannelState`; `BoneIndex` en `src/entities/`. |
| `reglas` | Que el bloque común de Cline, de Copilot y de Freebuff (`AGENTS.md`) no sea idéntico, o que `CLAUDE.md` no importe `AGENTS.md`. | — |
| `skills` | Una skill de `.claude/skills/` o `.agents/skills/` que Freebuff no cargaría: la carpeta con un nombre no válido, sin frontmatter, con el `name` distinto de la carpeta o sin `description`. | — (Freebuff la salta sin avisar). |
| `pruebas` | Pruebas borradas o recortadas, un `RUN` repetido, quitado o sin su función. | Mil líneas menos en `tests/test_main.c`. |
| `enums` | Un enum que crece por el medio o pierde valores. | `KA_TARGET_LEFT` antes de `KA_MARK`. |
| `version` | `VERSION` sin su sección en el `README.md` o el `ROADMAP`, o sin cambios del juego. | La v0.10.6, solo de documentos; la v0.10.8, sin novedades. |

- **A mano:** `python3 tools/ci/guardas.py` compara con el punto donde la rama salió de `origin/main` y mira
  también lo que aún no se commiteó.
- **Los errores** se arreglan; nunca se esquiva una guarda. Los avisos (herramientas tocadas, reglas sin
  prueba, una prueba sin `RUN`) no frenan, pero Claude Code o Freebuff los revisan.
- **El pre-push** también impide subir a `main` o a `claude/*`. En el Codespace lo activa
  `.devcontainer/setup.sh`; en uno anterior, o en otra copia donde trabaje Freebuff, una vez:
  `git config core.hooksPath .githooks`.

## 7. Cómo mirar el juego sin pantalla

Desde `build/` (antes, `cmake -E copy_directory ../assets assets`), con `xvfb-run -a` delante:

| Para ver | Comando |
|---|---|
| El arranque | `./estepa --frames 60 --screenshot shot.png` |
| Un lugar del mundo | `--ir estepa`, `bosque`, `altiplano`, `desierto`, `mar`, `capital`, `aldea`, `fortaleza`, `ciudad`, `plaza-<región>`, `palacio-<región>`, `casas-<región>`, `campos-<región>`… (con `--dia 11 --minuto 7` es verano al mediodía; `--camara`, `--dron 40` desde arriba; `--vista cerca\|media\|lejos`) |
| El agua | `--ir lago`, `desborde`, `cascada`, `meandro`, `trenzado`, `arroyo`, `rapidos` |
| El decorado de OpenGameArt | `--ir muelle` (el primero, de pueblo en pueblo; `--ir puente`, el puente de un arroyo, que desde la v0.18.10 es el del usuario); `--sin-decorado`, para comparar antes y después; `--censo-decorado`: cuántos hay de cada modelo en el mundo entero y por qué se descarta cada candidato (`docs/MUNDO.md`) |
| Las naves y sus remeros | `--ir bote` (la nave del primer puerto, de atrás) o `--ir bote-lado` (de costado, desde el agua), donde esté a esa hora: con `--minuto 0.8`, sale a remo; con `--minuto 1.6`, va de camino; con `--minuto 6`, pesca (los remos quietos y la caña); con `--minuto 20`, amarrada y sin gente; con `--dia 26`, varada en el mar helado, ladeada y sin nadie. Con `--vista media`. La nave de un muelle, con `--ir muelle` (`docs/AGUA.md`, «Las naves») |
| Las monturas y los corrales | `--ir corral` (a 9 m del primer corral de la capital de la estepa, mirándolo: sus tres monturas) o `--ir corral-<región>`; `--comerciar caravana` (la caravana, con sus camellos y la escolta a caballo); `--comerciar monturas` (las monturas en venta en una tribu) y `--comerciar montura-comprada` (compra la primera: queda a tu lado, ensillada); `--corral`: un corral delante del jugador, con la tranquera hacia él, y seis animales de la tribu que lo siguen (con `--tecla f 30`, entran; con otra `F`, salen; con `--pos -250 120 --rumbo 0`, en un llano sin nada alrededor). Con `--dia 11 --minuto 7` (`docs/GDD.md`, «Fauna») |
| Las naves mercantes | `--ir mercante` (la del primer puerto, desde el agua de su ruta: con `--dia 8 --minuto 0.75`, llega; con `--minuto 7`, amarrada); el comercio en el puerto, con `--comerciar puerto` (con la nave, el día 8; sin ella, el 9), `--comerciar marineros` (la lista para contratar), `--comerciar contratar` (contrata al primero) y `--comerciar muelle` (el primer muelle: con la nave, los días 8 y 13). Con `--vista media` (`docs/AGUA.md`, «Las naves mercantes») |
| El bosque desde arriba | `--ir claro` (el borde de un claro), `--ir sendero` (un sendero en un claro), `--ir lago-bosque` (la orilla del lago del bosque) y `--ir curva` (la curva de río más cerrada del bosque), con `--dron 60` a `300` y `--camara 1.2` para verlo desde arriba. Ver `docs/MUNDO.md`, «El bosque desde arriba». |
| Las murallas de piezas | `--ir muralla-<región>` (afuera, frente a la primera puerta y su antemuro), `--ir adarve-<región>` (arriba del muro de la primera escalera, mirando hacia la torre más cercana) `--ir torre-<región>` (en la puerta de la tercera torre: F sube) y `--ir torreon-fiordos` (en la puerta del torreón), `--ir escalonada-<región>` y `--ir ladera-<región>` (a 20 m, de frente, la primera escalonada o empalizada de ladera de su muralla, si la hay: la escalonada, en los fiordos de `--semilla 31337`), con la región como en `capital-<región>`; `--ir terrazas-estepa` (las terrazas de un fuerte de la estepa seca) y `--ir casas-<región>` (en el medio de una aldea, mirando sus casas); `--ir fuerte` y `--ir fortaleza` (un fuerte con su guarnición y una fortaleza derruida). Ver `docs/MUNDO.md`, «Las murallas». |
| Las tierras quemadas | `--ir quemada-<región>` (adentro de su borde, mirando la fortaleza que arde en el medio), `--ir quemada-<región>-cerca` (a unos pasos de ella), `--ir quemada-<región>-bruto` (junto a donde empieza a rondar su primer bruto: entra al combate y te persigue), `--ir quemada-<región>-ruina-<n>` (junto a su ruina n) y `--ir quemada-<región>-caidos` (a unos pasos del soldado caído con más caídos alrededor: las posturas de la v0.27.1), con la región como en `capital-<región>`; de noche, con `--dia 11 --minuto 25` (las grietas brillan; en verano, a los 18 minutos todavía es de día); desde arriba, `--dron 40 --camara 1.0`. Ver `docs/MUNDO.md`, «Las tierras quemadas». |
| Los naufragios y los restos | `--ir naufragio` (el más cercano al campamento), `--ir naufragio-<n>` (el n de `World.wrecks`) o `--ir naufragio-mar`, `-canal`, `-lago` o `-rio` (el más cercano de esa orilla), desde la tierra a 9 m (con `-cerca` al final, a 4); con `--giro-camara 180 --vista media`, la pieza, sus ánforas y sus esqueletos; con `--tecla f 30`, lo registra. Los esqueletos de las ruinas, con `--ir restos-fortaleza`, `restos-kurgan`, `restos-ciudad` o `restos-asentamiento` (a unos pasos del primero, del lado de afuera); los de las cuevas, con `--cueva abandonada:esqueleto` (el primero del suelo), `--cueva abandonada:esqueleto_celda` (el preso muerto en su celda) y `--cueva abandonada:esqueleto_sentado` (el sentado contra la pared de una sala), con `--antorcha`. Ver `docs/MUNDO.md`, «Los naufragios». |
| Las ciudadelas | `--ir ciudadela-<región>` (en el camino del centro de la capital a su primera puerta) y `--ir fuerte-<región>` (en el medio del primer fuerte de esa región), con `--dron 95 --camara 1.4` para verlas desde arriba. Ver `docs/MUNDO.md`, «Las ciudadelas». |
| Los puentes largos | `--ir puente-largo` (el primero sobre un río, de costado desde la primera orilla), `--ir puente-arco` (nadando a su costado, el puente entero), `--ir puente-pila` (nadando, de tres cuartos frente a la junta más honda: la pila alta sobre sus cimientos), `--ir puente-tablero` (al pie de su primera rampa, mirando a lo largo: con `--caminar adelante`, se cruza; con `--escolta seguir`, la escolta detrás; con `--montado trote`, a caballo), `--ir puente-canal` y `--ir puente-canal-tablero` (el primero del canal del bosque: con `--caminar adelante`, hasta el pie del muro), `--ir puente-arroyo` (el primero sobre un arroyo, el completo o el de módulos, desde su primera orilla) y `--ir puente-arroyo-tablero` (al pie de su primera rampa: con `--caminar adelante`, se cruza). Con `--vista media` (`docs/AGUA.md`, «Los puentes y el agua más ancha») |
| Las colisiones | `--pos x z --rumbo g --caminar adelante --frames N`: la captura dice dónde terminó el jugador (`Jugador: (x, y, z)`, y si nada o vadea); con el binario de antes, el mismo camino lo atraviesa (`docs/MUNDO.md`, «Las colisiones») |
| El kit de edificios | `--edificios casa` (o `palacio`, `muralla`, `puerta`, `fortaleza`, `refugio`… ; `:región` para una sola fila; `--dron 24` para verlas de cerca) |
| Las formaciones del paisaje | `--formaciones desierto` (o `hielo`, `costa`): las cuatro variantes de cada una |
| Los muros del borde, enteros | `--ir panorama-hielo` o `panorama-muro` (a 520 m del borde, con `--camara 0.06 --vista lejos`); de cerca, `--ir hielo`, `muro`, `lengua` |
| Un objeto de cerca | `--ver <id del inventario>` (`--desde frente\|tres_cuartos\|lado\|atras` cambia la cámara) |
| Un casco puesto | `--ver armadura.casco.<nombre> --desde frente` (o `tres_cuartos`, `lado`, `atras`): en la cabeza del maniquí (el cuerpo común, con la pose idle), en su anclaje `GEAR_HEAD`; `--cuerpo personaje.base.cuerpo_mujer` (o `_gigante`, `personaje.narrativo.protagonista`) para otro cuerpo. Que no flote, que no esté inclinado y que la piel gris no asome por el casco |
| El equipo del patrón puesto | `--ver personaje.base.cuerpo_comun --patron guardado` (o `empunado`; `--patron-atras`, de espaldas): el cuerpo con el equipo de `arte/fuentes/patron`, junto al de la galería. Con un animal (`--ver animal.salvaje.lobo --patron guardado`), una copia animada, con la luz del shader, al lado de la de la galería (`assets/models/README.md`, «El equipo de los humanoides») |
| El jugador por piezas | `--desnudo` (sin armadura ni ropa) y `--puesto <id>` (una armadura o una prenda del inventario; hasta ocho), en el cuadro 2: cada pieza del jugador (la cabeza, el torso, las piernas y los pies) sale de la muda de lo que lleva puesto (`src/sim/mudas.c`). De frente, con `--vista cerca --giro-camara 160 --frames 70`: `--desnudo` (la base), `--desnudo --puesto armadura.casco.escamas_hierro --puesto armadura.torso.escamas_hierro --puesto armadura.faldar.escamas_hierro --puesto armadura.grebas.escamas_hierro` (la de hierro entera) o `--desnudo --puesto armadura.casco.oro_padre` (un casco rígido sobre la cabeza de la base, sin el moño); las mudas por combinación, `--desnudo --puesto armadura.torso.laminar_cuero` (la coraza sola), `--puesto armadura.brazales.laminar_cuero` (el torso desnudo con los brazales) o `--puesto armadura.torso.escamas_hierro --puesto vestimenta.torso.deel_invierno` (las láminas sobre el abrigo). De cuerpo entero y sin armas en las manos, `--manos nada --vista media`. Las 512 combinaciones que arma el juego, sin el juego: `python3 tools/modelos/protagonista.py ficha ficha.png` |
| Una persona de la gente | `--ver personaje.gente.p05 --patron empunado` (o `guardado`): animada con los clips de su clase, con el arma y el escudo en las manos (guardado, nada: las NPC no llevan nada encima, ni casco ni aljaba) y la textura pintada por partes, de frente y de espaldas (`tools/modelos/personajes.py`); la de la galería, quieta. Con `--enemigos bandidos`, una banda delante del jugador, cada uno con su persona y sus colores (`docs/PLAN_BIBLIOTECAS_Y_MONTURA.md`, «Lo hecho en la fase 3») |
| La gente de las tribus, los presos, el carro y los niños | `--ir tribu-cerca` (la tribu amiga, a 11 m de su fogón del lado de su gente, en el hueco entre dos yurtas, mirándolo: dos que conversan, el guardia que hace la ronda y dos niños; con `--dron 9 --camara 0.55`, desde arriba); los niños de las plazas, con `--ir plaza-estepa --dron 14 --camara 0.6`; el preso de rodillas, encadenado por las manos, con `--cueva forajidos:celda --antorcha` (o `tribu:celda`); el auriga y el arquero del carro de guerra, con `--asedio carro --frames 30` |
| Los guerreros legendarios | `--ir leyenda` (el más cercano al campamento), `--ir leyenda-hostil`, `-neutral` o `-amigo` (el más cercano de esa actitud) o `--ir leyenda-<n>` (el n de `gente_leyendas`), a 12 m de su fuego (con `-cerca` al final, a 5), mirándolo; mejor con `--dron 6 --camara 0.5`. `--hablar leyenda`: frente al amigo más cercano, hablándole (`leyenda-sumar`: acepta, y se suma). `--leyenda-vencida <cuadro>`: el legendario cercano cae abatido, con el jugador al lado; con `--tecla f <cuadro + 8>`, F le ofrece sumarse. En la semilla 1206, el 11 (Unegen) prefiere morir |
| A caballo | `--montado quieto`: el jugador en la silla de su caballo, quieto, con los pies en los estribos. Con `lanza`, `pesada`, `parto` o `galope`, al galope tendido (17-20 m/s); con `agotado`, sin correr (galopa a 8-10 m/s); con `trote`, con sigilo (trota a unos 4 m/s). `--giro-camara 90` gira la cámara esos grados alrededor del jinete, que sigue derecho: con 90, de lado, se ven la silla, el asiento, las piernas y las patas del caballo (mejor con `--vista media`). La captura dice el clip y la velocidad de la montura (`Montura: galopar a 17.31 m/s`) |
| Lo que tarda cada parte | `--perf` con `--screenshot` y `--frames N` (N de 60 para arriba): al terminar, la línea `Rendimiento:` da los ms de CPU por cuadro, desde el cuadro 10, de la simulación, el suelo, los árboles, el decorado, la hierba, la gente, los lugares, la fauna, el agua y la piel (con cuántas pieles y vértices, y cuántas se dibujaron guardadas, sin rehacerlas, por estar lejos). En el juego, el panel de Ctrl+D (o `--diagnostico`) da lo mismo cada medio segundo. Con OpenGL por software, el dibujo cuenta como CPU: lo que vale es la piel y la simulación, o el panel en la tableta (`docs/PLAN_MOTOR_PRESTADO.md`, paso 3) |
| Una animación, cuadro a cuadro | `--secuencia K [cada]` con `--screenshot foto.png --frames N`: además de la final, K fotos antes, una cada `cada` cuadros (`foto_00.png`...). Con `montage foto_0*.png -tile 4x2 ...` se ve si las patas cambian (`--montado galope --giro-camara 90 --vista media --frames 70 --secuencia 8 2`) |
| Las partículas | `--efecto <nombre>` (una fila de `assets/efectos.tsv`: `sangre`, `chispas`, `polvo`, `nieve`, `arena`, `yunque`, `esquirlas`, `hojas_arce`): lo dispara 2 m delante del jugador y 1 m a su derecha, a la altura del pecho, cada 15 cuadros desde el 20. Con `--vista cerca --frames 52 --secuencia 8 1` se lo ve nacer, volar y apagarse. La captura dice cuántas hay vivas (`Particulas: N vivas`). En el juego: la sangre y las chispas, con `--enemigos bandidos` (y `--tecla k 60 90`, la guardia); el polvo, con `--montado galope --giro-camara 90 --vista media --dia 10`; el yunque, con `--forja --vista cerca --giro-camara 90 --frames 80` (martilla las puntas); las esquirlas, con `--ir veta --forja`; las hojas, con `--ir bosque --dia 18` (otoño: días 15 a 21) (`docs/PLAN_MOTOR_PRESTADO.md`, paso 5) |
| Los pies en la ladera y las colas | `--pos 114 -1.5 --rumbo 37 --vista media --camara 0.2` (semilla 1206): el jugador de través en una ladera de 17°, el pie de arriba con la rodilla doblada, el de abajo estirado y la pelvis más baja (con el binario de antes, un pie flota y el otro se hunde); las colas, con `--montado galope --giro-camara 90 --vista media --frames 70 --secuencia 8 3` (`docs/PLAN_MOTOR_PRESTADO.md`, paso 9) |
| Los caminos | La captura dice cuántos se pidieron: `Caminos: N con la grilla, M derechos` (la recta libre no arma la grilla). En una pelea en el campamento, `--enemigos bandidos`: los bandidos y la tropa rodean las yurtas y la fogata, y se esquivan; con `--pos 300 300`, el jugador solo, lo rodean y llegan a pegarle. La escolta entre los troncos: `--ir bosque --escolta seguir --caminar adelante` (`docs/PLAN_MOTOR_PRESTADO.md`, paso 6) |
| La liebre a saltos | `--liebre paso` (o `galope`) con `--vista media`: una liebre cruza de lado entre la cámara y el jugador, a 1,2 m/s (se sienta y salta: `anim_hop_frame`) o a 8 m/s (huye). Con `--dia 10`, de verano (parda); sin él, con la nieve del arranque (blanca). Para verla saltar, `--frames 150 --secuencia 16 4` y los recortes de la franja de abajo (`montage "foto_[01][0-9].png[640x110+0+195]" ...`) |
| El rebaño de ovejas | `--pos -12 17 --rumbo 319 --dron 7 --camara 0.55 --dia 10`: el rebaño del campamento desde arriba, cada oveja con su pelaje (`src/sim/coats.h`) |
| El asedio | `--asedio puerta`, `fuego`, `salida`, `quemada`, `tomada`… |
| Combate | `--enemigos bandidos`, `culto`, `lobos`, `arqueros` |
| El sistema táctico | `--manos escudo` (`espada`, `nada`), `--rehen`, `--objetivo`, `--cubierto`, `--inventario` (la fila de la barra) |
| Teclas y casillas | `--tecla h\|j\|k\|l\|f\|t <cuadro> [cuadros]`: pulsa la tecla en ese cuadro y la mantiene esos cuadros (`--tecla k 30 200`, la guardia en alto); `--usar-casilla N [cuadro]`: toca la casilla N de la barra (`--usar-casilla 5 20`, la lanza en la mano; con `--tecla j 40 60`, la apunta y la arroja). A pie, `--giro-camara <grados>` gira al jugador en el cuadro 6 (180: de frente; 90 y 270: de lado) para ver la guardia o la estocada; `--vista cerca` |
| La guardia que se cansa | `--aguante 0.01 --tecla k 21 400`: el aguante casi vacío en el cuadro 20 y `K` sostenida desde el 21; al medio segundo la guardia cae («Se te cansa el brazo...», el clip `guardia_rota`) y `K` queda gris hasta recobrar el aliento (1,8 s). El juego avanza con el tiempo de cada cuadro: con `--frames 60 --screenshot`, la captura la muestra caída a cualquier ritmo entre 20 y 60 fps |
| El último aliento | `--ultimo-aliento rodillas` (de rodillas, con la cuenta y el halo oscuro), `en_pie` (levantado, con el halo de túnel) o `muerte` (cae muerto y vuelve donde descansaba), en el cuadro 20. A caballo (`--montado galope --pos 400 400 --rumbo 0 --giro-camara 90 --vista media --frames 52 --secuencia 10 3`), cae de la silla de costado y el caballo sigue |
| El choque de aceros | `--choque --giro-camara 80 --vista media`: un bandido con su sable a un paso va a por el jugador, que saca el suyo y golpea cuando al golpe del bandido le faltan 0,12 s; la foto sale sola dos cuadros después de las chispas (no hace falta `--frames` justo). El mensaje dice «¡Los aceros chocan!» (`src/sim/melee.h`, `melee_clash`) |
| Los golpes a caballo | Del torso para arriba, según el arma (`anim_rider_layer`): el tajo, `--montado quieto --tecla h 20 --giro-camara 90 --vista media --frames 34 --secuencia 6 2`; la lanza en ristre y la estocada de la carga, `--montado lanza --giro-camara 90 --vista media --frames 40 --secuencia 8 3`; el sable en alto al galope, `--montado galope --enemigos bandidos --giro-camara 90 --frames 70 --secuencia 4 10`; los arqueros a caballo con el arco tendido y el torso hacia el jugador, `--pos 400 400 --enemigos arqueros_caballo --vista lejos --frames 220` |
| Las armas de la gente | `--armas <caso>`, en el cuadro 6, con `--pos 400 400 --rumbo 0 --dia 11 --minuto 7` (la estepa abierta): `pelea` (un bandido, un soldado y un infante pesado en guardia a 3 m, con sus armas y escudos en la mano); `bruto` (el bruto del modelo 3 con su alabarda a ×1,6, a dos manos); `suelo --camara 1.1` (un sable, una lanza, un escudo y una alabarda tendidos delante); `perfecta` (un bandido a 1,4 m cuyo golpe el jugador para a 40 ms de caer: «¡Parada perfecta! El bandido suelta el arma.»; con `--frames 90`, va a recogerla); `lanza` (una lanza a 1 m: con `--tecla f 20`, «Tomaste: Lanza ligera.»); `desarmado` (el sable se le cae al jugador: «Tu arma cae al suelo (F para recogerla).», y la barra dice «solo escudo»; con `--tecla f 20`, lo recoge). La escolta con las suyas: `--escolta atacar --armas pelea` (en la mano) y `--escolta seguir --giro-camara 180 --vista cerca` (guardadas). Ver `docs/GDD.md`, «Salud, heridas y combate» |
| La caída del jinete | `--caida <cuadro>`: un jinete viene al galope desde 16 m y en ese cuadro cae herido de muerte; su caballo se encabrita sin él y después queda suelto. Mejor en la estepa abierta: `--pos 400 400 --rumbo 0 --caida 40 --giro-camara 35 --vista media --frames 84 --secuencia 10 4` |
| Las cuevas | `--ir boca-forajidos` (`animal`, `abandonada`, `tribu`, `imperio`): la boca, afuera (`boca-<tipo>-ladera`: la de ese tipo con más desnivel; con `-lado` al final, desde un costado); `--cueva forajidos:0 --antorcha`: adentro (lugar: una sala o `boca`, `pasilloN`, `celda`, `dialogo`, `nido`, `cofre`, `fogata`, `estalagmita`, `huesos`, `roca`…); `--cueva-f` pulsa F; `--explorar`: F en la boca más cercana (carga la cueva); `--caminar adelante` (o `atras`). La línea `CUEVA` de la consola dice lo que pesa cada cueva cargada |
| El sonido | Cualquier captura (`--screenshot`) dice en la consola lo que suena (`Sonido: viento 0.36, rio 0.35 (el rio a 29 m...)`) y cuántas veces se pidió cada sonido suelto (`Sonidos sueltos: paso_tierra_1 x9...`), aun sin tarjeta de sonido. Con `--ir cascada`, `meandro`, `bosque`, `mar` o `--cueva forajidos:fogata`; la noche, la lluvia o la tormenta, con `--dia` y `--minuto`; los pasos, con `--caminar adelante` (en una cueva, con su eco); las gotas y los murciélagos, con `--cueva animal:racimo --antorcha`; la trampa, con `--cueva imperio:trampa --caminar adelante`. Los sonidos se rehacen con `python3 tools/sonido/sonidos.py <IMPORTED/Sound/SFX>` (los sintetizados, sin los paquetes: `--solo gota_1,gota_2,gota_3,aleteo`) |
| La galería de assets | `--galeria` |
| El mapa del mundo | `--semilla 42 --mapa-mundo mapa.png` |
| Las partidas de referencia | `--probar-partidas ../tests/partidas` |

- **Más opciones:** la lista completa está arriba de `src/main.c` y en el README («Captura automática»).
- **Las capturas de la documentación:** `bash tools/capturas.sh build` las rehace todas (unos 4
  minutos); se suben las que cambiaron.

### Si Cline no puede correr comandos

Si los comandos fallan con «Command execution aborted», no muestran salida o aparece «Shell Integration
Unavailable», la falla está en cómo Cline usa la terminal de VS Code, no en el proyecto. Repetir el
comando no sirve: Cline corta la tarea a las 6 llamadas iguales. Se arregla así, en este orden:
1. **En Cline:** el engranaje (Settings) → *Terminal Settings* → *Terminal Execution Mode* en
   **Background Exec**. Los comandos corren en un proceso aparte, sin la integración de la terminal. Es el
   arreglo que la documentación de Cline propone primero.
2. **Si sigue,** en las mismas opciones:
   - *Default Terminal Profile* en **bash** (el Codespace ya la trae por defecto desde
     `.devcontainer/devcontainer.json`);
   - *Shell integration timeout* en **10** segundos;
   - *Enable aggressive terminal reuse* apagado.
3. **Recargar la ventana:** `Ctrl+Shift+P` → *Developer: Reload Window*.
4. **Si tampoco anda a mano en una terminal nueva** (`` Ctrl+` ``): el Codespace está mal. Primero
   *Codespaces: Rebuild Container*; si no alcanza, crear uno nuevo desde `main`.

Mientras tanto, Cline puede leer archivos y ver si existen con sus herramientas de leer y listar
archivos, sin la terminal. Los comandos, de a uno: cadenas largas con `&&` son lo primero que se
traba.

## 8. Lo que ya salió mal (y no tiene que repetirse)

- **PR #114 y #115: el CI quedó rojo y el juego se caía.**
  - Qué pasó:
    - las ramas estaban atrasadas respecto de `main`;
    - se agregaron cJSON y un `anim_system` (una biblioteca y un sistema paralelos a los que había);
    - la vegetación se caía en el primer cuadro (`Material` en cero);
    - había modelos fuera de su ruta.
  - Se rescató lo bueno y se reescribió (v0.9.1, v0.9.2).
  - Reglas que salieron de ahí: ramas desde el `main` al día, compilar de cero, sin bibliotecas
    nuevas, extender lo que existe.
- **v0.10.3: el repositorio quedó dividido en tres ramas.**
  - Un push desde un Codespace viejo reemplazó la rama de Claude con el código de la v0.9.0.
  - Se unió sin perder historia.
  - Reglas que salieron de ahí: nunca `--force`, nunca a ramas ajenas, el Codespace se rehace desde
    `main` en vez de remendarlo, y el pre-push que impide subir a `main` o a `claude/*`.
- **Un commit que decía otra cosa que su diff.** «Increase population and vegetation density»
  anunciaba «más casas y campos por persona», pero sus números hacían lo contrario. Antes de escribir el
  mensaje se verifican los números.
- **Números cambiados sin sus pruebas ni sus documentos.** Cambiar una regla obliga a actualizar su
  prueba y el GDD en el mismo PR.
- **v0.10.5 a v0.10.8: cinco versiones sin verificar** (lo encontró la revisión de la v0.10.9):
  - el cambio de objetivo quedó en Q/E solas, que también giran la cámara: en combate, cada Q o E hacía
    las dos cosas (el README decía Ctrl+Q y Ctrl+E);
  - unas líneas pisaban la pose suave del parry, rompían las del desvío y el gancho, y hacían que los
    guerreros de la tribu levantaran un parry en medio de su golpe;
  - campos que nadie leía, `KA_TARGET_*` metidos en medio de su enum y declaraciones repetidas en
    `city.h`;
  - la v0.10.6 subió la versión solo con documentos, y la v0.10.7 anunció carpetas
    (`assets/referencia/`, `assets/videos/`) que no existían;
  - `src/entities/` (v0.10.8) quedó sin conectar, con dos advertencias y sus tipos repetidos en dos
    headers, y sus novedades llegaron en otro PR que editó a mano `docs/INVENTARIO.md` (CI rojo);
  - ninguna de esas versiones tuvo pruebas nuevas ni release.
- **v0.10.9: el Codespace se rompió con tres tareas mezcladas en `main`.**
  - Qué pasó:
    - el VAT (de Copilot), un campamento nodal y el comienzo del agua quedaron en el `main` local, sin
      rama y sin subir;
    - `tests/test_main.c` perdió unas mil líneas (siete pruebas borradas, otra recortada, `RUN`
      repetidos) y no enlazaba;
    - `ChannelState` estaba en dos headers;
    - 82 GLB y PNG vacíos en `assets/models/personajes/` (una categoría inventada, en plural);
    - `inventario.py` cambiado para aceptar esas rutas (rompía la de cada objeto con `_` en el nombre);
    - un `.vscode/settings.json` cortado a la mitad, `build/` y `build-vscode/` mezclados, y salidas de la
      compilación pasadas por `head`;
    - un reporte que llamó «punto estable» a un commit que nunca se había subido ni pasado el CI.
  - Se rescató todo en la rama `cline/rescate-codespace` (queda de archivo, sin fusionar) y `main` no se
    tocó.
  - Lo que salió de ahí: el reparto de la sección 2 (el Codespace implementa y Claude verifica), las
    guardas de la sección 6, subir la rama al terminar cada sesión, las pruebas que solo crecen y las
    herramientas compartidas que no se cambian para que algo pase.
- **v0.13.0: seis PR apilados (#139 a #144) que decían «Hecho» de lo que eran números.**
  - Qué pasó:
    - las cuevas (B1 a B3) declaraban restos, prisioneros, cofres y riesgo de traición que el jugador nunca
      veía ni usaba; el interior se dibujaba afuera, sobre el terreno, y no se recorría; el anillo de
      recámaras se armaba alrededor de la boca y no había salida (la única unión era la bajada sin vuelta);
    - la cobertura (A4) volvía a cubrir en el sitio viejo después de disparar lejos de él, y solo contaba
      objetos puestos, no los árboles y las rocas del mundo;
    - el objetivo (A3) elegía también a los animales de la tribu y se perdía al instante sin línea de
      visión; los 5 / 7 / 3 s eran iguales a 1 m que a 20 m;
    - la barra (A2) llenaba el odre al instante, saltándose la acción, y la columna «Beber» llenaba en vez
      de beber;
    - el plan los daba por hechos («el gancho sube como una tirolesa»: no existía).
  - Se revisaron y corrigieron en la rama del #138, con pruebas y capturas, y salieron juntos.
  - Lo que salió de ahí: «Hecho» quiere decir que se ve o se usa en el juego, con su captura y su prueba;
    un dato que nadie lee no se declara.

## 9. Estado actual y qué sigue

*(Lo actualiza quien publica cada versión, Claude Code o Freebuff: la versión, lo último y lo que sigue. El día a
día entre una versión y otra, lo que quedó a medias y de quién es el turno, en [RELEVO.md](RELEVO.md).)*

- **Versión:** 0.30.0: los modelos del campamento y la pantalla de inicio (en «Hecho», con las de la 0.18.5 a la 0.29.0). La 0.25.0: las texturas de la gente y los brutos. La 0.24.0: el agua estilizada. La 0.23.0: las armas de la gente. La 0.18.4: las cuevas por dentro, con sus detalles (C3 a C16 de `docs/PLAN_CUEVAS_GRANDES.md`): los suelos
  de cada tipo, los cofres de vóxeles, las rocas y los derrumbes, las fuentes, el lago, los huesos, las antorchas de
  la pared, las celdas, la puerta del calabozo, las escaleras del imperio con su arco, la boca vista desde adentro y
  las cifras de la escena en el diagnóstico. De la 0.15.1 a la 0.18.3, en «Hecho». La 0.15.0: el decorado, las cuencas, los puentes y las colisiones: los 41 modelos de OpenGameArt
  elegidos, adaptados (`tools/modelos/adaptar_oga.py`) y sembrados con normas (`src/sim/decor.c`); las cuencas de los
  lagos con su cresta y el lecho de los ríos (los lugares se ponen con la orilla de antes: `World.shore_v14`); los
  puentes de orilla alta a orilla alta (`decor_bridge`), que se caminan; las colisiones del jugador, sin física
  (`docs/MUNDO.md`, «Las colisiones»). Antes, la 0.14.7: la estepa más tupida y más ruinas: más pasto, stipa, hierbas y flores (unas 3,4 matas por
  m²), el pasto hasta 48 m (24 m en Android) con menos matas pero más anchas a lo lejos, los arbustos en manchas y
  bosquecillos de pinos en la llanura; 26 fortalezas derruidas por mundo (eran 14) y 6 ciudades enterradas (eran 2),
  al final de los sitios (`SITES_MAX` 128; los vistos de después de 64, en `seen_sites_hi`). Antes, la 0.14.6: lo lejano en Android: el vértice de los shaders de OpenGL ES 2 en `highp` (el de raylib,
  desde `CMakeLists.txt`, y el del agua); con `mediump`, de 16 bits en muchos móviles, lo que estaba lejos del origen
  se deformaba o no se veía. Antes, la 0.14.5: las bocas de las cuevas como sus referencias: otras 20 imágenes de
  Perchance del usuario
  ([PLAN_TACTICO_Y_CUEVAS.md](PLAN_TACTICO_Y_CUEVAS.md), B1): la roca en montículo de peñascos (ocre la de una tribu),
  las antorchas con llamas y lo de cada tipo (cráneos; el arco y el musgo de la abandonada; las estacadas de los
  forajidos; el sol y la tela de la tribu; el pórtico con balcón, la plaza y los estandartes del imperio). Las piezas con
  sombra por cara, en `src/world/shapes.c`. Antes, la 0.14.4: las cuevas como sus referencias: las 20 imágenes de
  Perchance del usuario, puestas junto a
  capturas de las mismas salas ([PLAN_CUEVAS_GRANDES.md](PLAN_CUEVAS_GRANDES.md), sección 1b): la roca en facetas y el
  decorado con sombra por cara; la paleta y la bruma de las imágenes; el fuego más blanco en las cuevas frías; rayos
  de luz de bordes suaves; columnas en ruinas, marcos de madera, antorchas de pared, tapices y postes; el fogón de la
  tribu con su anillo de piedras y las pinturas grandes. Antes, la 0.14.3: las cuevas por dentro, según quién vive en
  ellas (sección 1b): con el orden de WorldClaw, cada tipo tiene su forma (el karst de las fieras, la roca gastada de la
  tribu, la picada de los forajidos y las salas labradas del imperio, en polígonos con cornisa y cúpula), sus texturas
  pintadas al entrar, su luz de fondo y su bruma, y su decorado por sala (`PLAN_*` en `src/sim/caves.c`, `KIND_LOOK`
  en `src/game/cave_look.c`); los prompts de Perchance de cada tipo, para que el usuario genere las referencias. Con
  ella sale la 0.14.2: los muros del borde (el cañón en estratos y el frente del glaciar en columnas, como los mapas
  de WorldClaw), las rocas del desierto, las fortalezas con su torreón y el ladrillo trabado. Antes, la 0.14.1: el
  paisaje de voxeles: los árboles del mundo con sus `.vox` (el pino; los sauces junto al
  agua; los arces del bosque), con su detalle según la distancia y sus estaciones (`src/world/trees.c`); más hierbas
  en la estepa y más pasto en el bosque; sin cajas junto a los campamentos (las matas con las hojas de la vegetación;
  las rocas, el pedernal, las piedras, el barro, la leña, el caldero, el odre y el coral, de voxeles); los carros a la
  escala de la gente y la carreta-casa rehecha. Antes, la 0.14.0: las cuevas grandes, la base ([PLAN_CUEVAS_GRANDES.md](PLAN_CUEVAS_GRANDES.md)): salas
  y Cisterna más grandes y altas (el techo a más de tres personas), pasillos largos y con vueltas; junto a la boca,
  F explora y la cueva se carga aparte; la roca, en mallas con la luz por vértice solo en lo cercano; las
  estalactitas, las estalagmitas y las rocas, de voxeles. Además: los controles de combate nuevos (#154 y #157);
  los voxeles desde las hojas del usuario (`tools/voxeles`) y las estructuras armadas a mano con su hoja; las
  personas, los animales y las armas al estilo PS2 (#161); los asentamientos antiguos (`src/sim/ancient.c`); y la
  cámara cerca, detrás y a la altura de la cabeza (`N` cambia de vista, `src/sim/camview.c`), con `F` para las cosas,
  `Enter` para hablar y comerciar, y sin la columna de acciones del HUD. Las partidas viejas siguen valiendo.
- **Hecho:**
  - el plan grande (fases 0 a 8b);
  - las tuberías de modelos y animaciones (v0.9.3);
  - la parte B, los edificios: el kit, las murallas con la puerta acodada, las ruinas y las obras (v0.10.0 a
    v0.10.2);
  - las casas y los campos por persona (v0.10.4 y v0.10.7: 110 y 45 almas por casa, 180 y 40 por campo);
  - la verificación de la v0.10.9: el reparto Codespace → Claude, las reglas comunes y las guardas;
  - el agua, las cinco fases (v0.11.0 a v0.11.4);
  - el sistema táctico y las cuevas: de A1 a B3 (v0.13.0).
  - las bocas de las cuevas, de voxeles, con lo de cada tipo (v0.13.1);
  - las cuevas grandes: la base; los voxeles desde las hojas; los modelos al estilo PS2; los asentamientos
    antiguos; la cámara cerca con `F` y `Enter` (v0.14.0);
  - el paisaje de voxeles: los árboles, la vegetación más tupida, los recolectables con modelo, los carros a escala
    y la carreta-casa (v0.14.1);
  - los muros del borde, las rocas del desierto, las fortalezas y el ladrillo (v0.14.2);
  - las cuevas por dentro según su tipo, con las tareas C1, C2, C9 y C11 del plan y parte de C4, C6, C7, C15 y C16
    (v0.14.3);
  - las cuevas como sus referencias de Perchance (v0.14.4);
  - las bocas de las cuevas como sus referencias (v0.14.5);
  - lo lejano en Android: el vértice de los shaders de OpenGL ES 2 en `highp` (v0.14.6);
  - la estepa más tupida y más ruinas para encontrar (v0.14.7);
  - el decorado de OpenGameArt, las cuencas de los lagos, los puentes y las colisiones (v0.15.0);
  - las rocas que se trepan, el desierto de arcilla, los árboles de la estepa y los sauces perennes (v0.15.1);
  - las rocas de cada región, la estepa de pasto y el campamento que choca (v0.15.2);
  - las transiciones entre regiones, el suelo del bosque, las hierbas que se atraviesan y el árbol viejo derecho
    (v0.15.3);
  - el cuerpo humano estándar, con esqueleto y animaciones (v0.15.4);
  - el cuerpo gigante, con el mismo modelo, y las cuevas y ruinas en el mapa (v0.15.5);
  - las animaciones de las personas, revisadas: el frente, el ritmo, los golpes completos y la patada (v0.15.6);
  - los animales, con su cuerpo, su esqueleto y sus clips: `tools/modelos/animales.py` (v0.15.7);
  - el cuerpo humano riggeado: la malla de `rigged-model.glb` con los pesos de su rig de Mixamo, y su reposo, su paso y
    su carrera (v0.15.8);
  - los golpes sin astillas: los cuerpos cerrados y en una pieza tras la reducción (v0.15.9);
  - los animales que faltaban: los caballos, los lobos y los demás cuadrúpedos de `para_riggear`, rehechos en vóxeles,
    y el cuello al pastar (v0.15.10);
  - las animaciones de la Universal Animation Library y el cuerpo de mujer, para las mujeres de la tribu (v0.15.11);
  - el sonido: el ambiente natural y los sonidos del mapa, sin música (v0.16.0);
  - el mar por conexión, el arrecife con pasto marino y algas, el mar hondo como niebla, la transición al desierto seca
    y la del bosque en manchas (v0.17.0);
  - el equipo de los humanoides: el del patrón del usuario, con los cascos calzados sobre el cráneo y el shader de
    modelos (v0.17.1);
  - los cascos donde los colocó el usuario en sus referencias, y la regla para los que no tienen (v0.17.2);
  - los 17 animales de *Better animals* con los rigs de referencia del usuario, y la silla y el jinete sentado en ella,
    desde su referencia del jinete, también para los jinetes enemigos (v0.17.3);
  - los arreglos del combate: el odre que se llena con su casilla, la guardia que se cansa, la lanza aparte del escudo
    que golpea de punta y se arroja con `J`, el último aliento y la muerte (v0.17.4);
  - la montura que anda con el clip de su velocidad; las ovejas, especie nueva, con cinco pelajes; la liebre, parda o
    blanca, sentada en cuclillas y a saltos (v0.17.5, las fases 1 y 2 de
    [PLAN_BIBLIOTECAS_Y_MONTURA.md](PLAN_BIBLIOTECAS_Y_MONTURA.md));
  - las 67 personas de `IMPORTED/CHARACTERS` para la tropa y los enemigos, con sus mallas tal cual, armadas y pintadas
    por partes con `tools/modelos/personajes.py`, elegidas por oficio, sexo y región (`src/sim/gente.c`) y sin nada
    encima (v0.18.0, la fase 3);
  - las personas y los animales, pintados de todos lados con Hunyuan3D-2 Paint en la CPU: las 67 personas (lo que no
    se ve de frente) y los veinte animales que salieron de una imagen (v0.18.1);
  - los cuatro caballos y los dos lobos, pintados desde la vista de costado de su hoja de tres vistas (v0.18.2);
  - las cinco fieras de bajo polígono de `para_riggear` (el coyote, el jabalí, el tigre, el oso polar y el perro
    salvaje), pintadas igual (v0.18.3);
  - las cuevas por dentro, con sus detalles (v0.18.4): los suelos de cada tipo, los cofres, las rocas y los derrumbes,
    las fuentes, el lago, los huesos, las antorchas de la pared, las celdas, la puerta del calabozo, las escaleras del
    imperio con su arco, la boca vista desde adentro y las cifras de la escena en el diagnóstico;
  - las cuevas vivas (v0.18.5): las gotas, los murciélagos, el humo y la niebla, lo verde de la boca, las vetas que
    destellan, el agua de adentro para el odre, el aire de la roca que abriga y el combate adentro con el renombre; y
    la excepción para publicar sin Claude Code (sección 4);
  - lo que tomamos de otros motores, las trampas y los escondites (v0.18.6): las losas que se hunden y las paredes
    falsas con su nicho y su trozo de mapa (guardadas en la partida), los sonidos de adentro, la gente sin manchas de
    color, y los nueve pasos de [PLAN_MOTOR_PRESTADO.md](PLAN_MOTOR_PRESTADO.md) (el suelo, la animación, moverse, los
    caminos, las partículas, el ruido de FastNoise Lite, las texturas con nodos, los pies y las colas);
  - el choque de aceros, los golpes a caballo y la caída del jinete (v0.18.7): los dos golpes a la vez chocan sin herir
    (`melee_clash`, con chispas y el tañido del acero); a caballo, del torso para arriba el golpe según el arma, con las
    capas por hueso (`pose_layer`, `anim_rider_layer`) y el pecho girado hacia el blanco (`rider_twist`); y el jinete
    que cae de la silla mientras su caballo se encabrita (`rider_fall`), también el jugador en su último aliento;
  - los botes y la gente que navega (v0.18.8): un bote en cada embarcadero del mar, los lagos y el canal (con cuatro
    muelles fijos en la orilla interior del canal, `world_canal_piers`) y pescadores que salen en bote al arrecife o a
    lo hondo del agua de día y vuelven al muelle al anochecer (`src/sim/navega.c`, `src/game/botes_game.c`);
  - las naves y sus remeros (v0.18.9): las tres naves del usuario, una por embarcadero según el lugar, con el casco
    entero en el agua y en el agua de la estación; los remeros en dos filas con `remar_der`/`remar_izq` y el remo de
    pala apoyado en la mano de abajo; el pescador al timón, con la caña al pescar (`tools/modelos/naves.py`,
    `src/game/botes_game.c`; para mirarlo, `--ir bote` y `--ir bote-lado`);
  - los puentes del usuario, los ríos más anchos y las naves en el hielo (v0.18.10): el completo y sus módulos (la
    rampa y el arco, cortados del completo; la pila y el tramo recto) sobre los ríos, los trenzados, el canal y los
    arroyos (el completo en lugar del de OpenGameArt, o rampas y tramos en una quebrada), con los ríos y el canal más
    anchos y el tablero para el jugador, el jinete, la gente y los animales; con el hielo, las naves varadas y
    abandonadas en su amarre (`navega_varar`) ([AGUA.md](AGUA.md), «Los puentes y el agua más ancha» y «Las naves»);
  - los puertos y las naves mercantes (v0.18.11): cada pocos días llega una nave mercante a cada puerto y a cada muelle;
    el puerto vende lo del mar, la nave suma lo de tierras lejanas y trae marineros que se contratan con plata y se unen
    a la tribu (`navega_mercante`, `navega_marineros`, `src/game/trade_game.c`; [AGUA.md](AGUA.md), «Las naves
    mercantes»);
  - la pila alta y los cimientos (v0.18.12): la pila alta del usuario y el cimiento cortado de su fuste; en cada junta
    de un puente, una sola pila, sin estirar, y debajo de la alta los cimientos hasta el fondo (`soporte`;
    [AGUA.md](AGUA.md), «Las pilas, sin apilar»);
  - las murallas de piezas (v0.19.0): las de las capitales, los fuertes con su guarnición (`SITE_FORT`) y las
    fortalezas derruidas, con los modelos del usuario y sin vóxeles; el adarve y las escaleras se caminan, las torres
    se suben con F y cada pieza lleva su textura horneada (`muralla_capital`, `muralla_sitio`, `lowres.py --textura`;
    [MUNDO.md](MUNDO.md), «Las murallas»);
  - el bosque desde arriba (v0.19.1): rodales y claros, senderos de tierra y el agua de las vistas aéreas del usuario
    (`world_forest_open`, `world_trail`, `world_river_bank`; [MUNDO.md](MUNDO.md), «El bosque desde arriba»);
  - las ciudadelas del mundo (v0.20.0): la línea de cada capital por cultura y región, con el asedio por ciudad, las
    escaleras y el interior de cada cultura, el foso y los fuertes de cada región (`CityLine` en `src/sim/army.c`,
    `muralla_capital` y `muralla_sitio`; [MUNDO.md](MUNDO.md), «Las ciudadelas»; [PLAN_CIUDADELAS.md](PLAN_CIUDADELAS.md));
  - las ciudades por dentro y por fuera (v0.20.1): la gente con los modelos de personajes, los campos rehechos y la
    capital de los fiordos en la costa, con su calzada (`folk`, `guard` y `draw_field` en `src/game/city_game.c`,
    `fjord_cape` en `src/sim/world.c`; [MUNDO.md](MUNDO.md), «Las ciudadelas» y «Los campos»; la lista de los modelos
    que faltan, en [MODELOS_CIUDADES.md](MODELOS_CIUDADES.md));
  - las tierras quemadas (v0.21.0): una mancha por región que arde para siempre, con el borde a manchones, nada verde
    (solo los árboles retorcidos del usuario), brasas, pedregales y senderos, el fuego eterno con sus chispas, su ceniza
    y su humo, sus ruinas, sus campos, sus caídos y sus brutos, la quemadura, y los animales que la rodean o comen de
    sus muertos (`src/sim/quemadas.c`,
    `src/game/quemadas_game.c`, `ENEMY_BRUTE`; [MUNDO.md](MUNDO.md), «Las tierras quemadas»); con ella, las murallas en
    las laderas, las capitales en llano, la arquitectura alisada y los modelos de las ciudades del PR #216;
  - las monturas y los corrales (v0.22.0): las monturas con sus modelos y sus razas en las ciudades, las tribus, las
    caravanas, los carros y los jinetes que parten; comprarlas por plata (la opción «Monturas»); y los corrales del
    campamento, que guardan a los animales de la tribu de los depredadores y de deambular (`MountBreed`,
    `market_mounts`, `AnimalPen`, `fg_set_pens`; [GDD.md](GDD.md), «Fauna» y «Valor, comercio, caravanas y saqueo»);
    con ella, lo del PR #218: las tierras quemadas más densas y los soldados caídos en sus posturas;
  - las armas de la gente (v0.23.0): los enemigos y los de la tribu con sus armas y sus escudos a la vista (guardados en
    paz, en la mano al pelear), la parada perfecta que desarma (también al jugador), las paradas de los enemigos y de la
    escolta, el arma que cae y se recoge, y los brutos con sus armas grandes, a los que la parada no les hace nada
    (`melee_parry_quality`, `melee_npc_parry`, `squad_arms`, `quemada_bruto_arma`, `ga_draw_npc_gear`; [GDD.md](GDD.md),
    «Salud, heridas y combate»);
  - el agua estilizada (v0.24.0): en el shader del agua (`src/world/terrain.c`) la hondura teñida (turquesa claro junto
    a la orilla y teal oscuro en lo hondo, con el `sea_tint` del mar) y sus dos capas de caústicas; las cascadas con la
    cortina azul traslúcida y jirones verticales de espuma, banda y óvalo de espuma en la cresta, espuma texturada al
    pie y anillos blancos anchos (`terrain_draw_water`, `terrain_draw_falls`, `WATER_GLSL_FS`; [AGUA.md](AGUA.md),
    «La fase 4»);
  - las texturas de la gente y los brutos (v0.25.0): las 68 personas rearmadas sin volver a pintarlas, con lo que no se
    ve de frente leído en su propio triángulo de la pintada, las manos del tono de la cara y la piel solo donde va; los
    seis brutos con su textura de 256 px, con la luz de su imagen y sin el humo de los hombros (`gemelas`,
    `zona_piel`, `brutos.hornear`, `quitar_humo`; [PLAN_BIBLIOTECAS_Y_MONTURA.md](PLAN_BIBLIOTECAS_Y_MONTURA.md), «Lo
    hecho en la fase 3», y [MUNDO.md](MUNDO.md), «Las tierras quemadas»); con ella, lo de Freebuff: la física del agua
    (`corriente.c`, `flotacion.c`, `world_fall_curtain`; [AGUA.md](AGUA.md), «La física del agua»; PR #222) y la
    escena de la entrada a la cueva (`cave_cine.c`; [PLAN_CUEVAS_GRANDES.md](PLAN_CUEVAS_GRANDES.md); PR #225);
  - lo de Freebuff, revisado (v0.26.0): las llamas en gota (`hearth_draw_flame`; PR #226), los pasillos del caminante al
    azar (`build_walker`; PR #224), la lámina de los ríos (`world_river_film`; PR #223) y los cánidos que cargan, saltan
    y se agarran, las manadas y el refugio con tiempo duro (PR #227; [GDD.md](GDD.md), «Fauna»), con los arreglos de la
    revisión: la escena de la cueva se salta y encuadra la boca (`cave_cine_skip`), la flotación mide lo hundido en cada
    subpaso, la escolta no ataca a los suyos, nadie se agarra al jinete (`FaunaHuman.mounted`) y el peligro despierta
    al que duerme (`ANIMAL_SLEEP_SENSE`);
  - los naufragios y los restos (v0.27.0): de 16 a 18 naufragios por mundo en la orilla del agua abierta, en seco con el
    agua alta (`place_wrecks`, `world_river_open`, `world_lake_open`; [MUNDO.md](MUNDO.md), «Los naufragios»), con las
    piezas del usuario pintadas (`utileria.naufragio.*`), sus esqueletos (`personaje.restos.esqueleto`, con el esqueleto
    del cuerpo común: `brutos.py`, `person_class`) y su botín, que F registra una vez (`naufragio_botin`,
    `GameActions.naufragios`; `src/game/naufragios_game.c`); los esqueletos de las ruinas (`restos_en_sitio`) y de las
    tierras quemadas (`quemada_cuerpo_esqueleto`); y el escudo de mimbre, el pavés y la guja del usuario (`patron.py`);
  - los restos en las cuevas, las posturas de los caídos y el lingote de cobre (v0.27.1): esqueletos en el suelo de las
    abandonadas y de algunas guaridas (`CDEC_SKELETON`, al final de `cave_decor`), uno sentado contra la pared en la
    mitad de las abandonadas (`CDEC_SKELETON_SEATED`) y el preso que murió en su celda vacía, sentado y encogido
    (`cave_cell_remains`; [PLAN_CUEVAS_GRANDES.md](PLAN_CUEVAS_GRANDES.md), sección 7); las posturas de las ocho
    referencias del usuario (`arte/fuentes/restos`), hechas clips quietos del cuerpo común por `tools/modelos/posturas.py`
    (`yacer_*`), para los restos (`restos_postura`, `restos_sentada`) y los soldados de las tierras quemadas
    (`quemada_postura`); el lingote de cobre (`utileria.material.lingote_cobre`), que se funde en el horno de bronce
    (`CRAFT_SMELT_COPPER`) y que cargan los pecios; la marca de la veta en el mapa, que con otra marca cualquiera no se
    ponía (`forge_update`); y la hierba alta que tapa los restos, a propósito ([MUNDO.md](MUNDO.md), «Los naufragios»);
  - el protagonista por piezas (v0.28.0): las cuatro mallas y las cuatro imágenes del usuario
    (`arte/fuentes/protagonista`), pintadas y armadas con un solo esqueleto en cuatro mudas (la base, la de cuero, la
    acolchada y la de hierro), cortadas en cabeza, torso, piernas y pies con los bordes tapados
    (`tools/modelos/protagonista.py`: 256 combinaciones). El jugador viste cada pieza con la muda de lo que lleva
    puesto (`src/sim/mudas.c`, `props_set_mesh_mask`): los cascos, las corazas, los faldares, las botas y las grebas de
    cuero, fieltro y hierro, y la ropa. Los demás cascos van rígidos sobre la cabeza de la base, sin el moño, calzados
    en la cabeza nueva (`anclajes.inc`); la coraza del culto, aparte. La holgura del jinete queda fija
    (`jinete.HOLGURA`), y `humanoide.py` no rehace al protagonista ([assets/models/README.md](../assets/models/README.md),
    «El protagonista por piezas»);
  - la gente con su cuerpo y los legendarios (v0.29.0, lo que faltaba de la fase 3 de
    [PLAN_BIBLIOTECAS_Y_MONTURA.md](PLAN_BIBLIOTECAS_Y_MONTURA.md)): la gente de las tribus alrededor de su fogón
    (`ct_draw_camp_folk`), los presos de las cuevas de rodillas y encadenados, el auriga y el arquero del carro de
    guerra, y los niños a su escala (`props_set_scale`, `ga_child`) en las plazas y en las tribus. Y los guerreros
    legendarios en el mundo (`gente_leyendas`, `src/game/leyendas_game.c`), cada uno con su fuego: el hostil pelea, el
    neutral (`EN_CALM`) ronda su fuego y pelea si lo atacan, y el amigo se suma hablándole (Enter). Al hostil o al
    neutral vencido, F le ofrece sumarse: se suma como gran guerrero con su malla (`Champion.persona`) o prefiere
    morir. Lo hecho con cada uno queda en la partida (`GameActions.leyendas`);
  - los modelos del campamento y la pantalla de inicio (v0.30.0): la pantalla de inicio con el video del usuario de
    fondo (`assets/ui/fondo_titulo.gif`: 320 x 180 a 12 cuadros por segundo, cada cuadro como índices de su paleta),
    la cima de una loma vista desde ella, como en la imagen de referencia del usuario (la yurta, el armero con armas,
    la fogata, piedras y hierbas, y un caballo negro ensillado de perfil en el borde), y el logo en 3D
    (`src/game/title_scene.c`, `tools/modelos/titulo.py`); las yurtas común y del jefe, la tienda de cueros, la kibitka,
    la fogata y el armero del usuario (`arte/fuentes/campamento`, `tools/modelos/campamento.py`: el color llevado al de
    su imagen y `lowres --cascara`), y la fogata del usuario en todos los fuegos (`hearth_set_base`);
  - el protagonista en ocho mudas y las mallas más livianas (v0.31.0): las seis mallas y las 21 imágenes nuevas del
    usuario (`arte/fuentes/protagonista_3`), pintadas con Hunyuan3D-2 Paint y armadas en ocho mudas
    (`tools/modelos/protagonista.py`): la de cuero, la coraza sobre la túnica con la cabeza del gorro de piel de la del
    torso desnudo (dos texturas en el GLB, `PIEZAS_DE`); la de hierro, nueva; y el torso desnudo con los brazales, el
    peto de bronce sin mangas, la coraza sola y las láminas sobre el abrigo acolchado. Las espaldas, de las cuatro hojas
    de vistas (`figuras_de_hoja`, `completar`), con los brazos de cada malla bajados como en la hoja (`brazos_como`;
    `v0_espalda` y `v0_frente` en `personajes.textura`) y solo en lo que la malla y la hoja tienen en común (`ZONAS`).
    El juego elige el torso por combinación (`src/sim/mudas.c`: la coraza de cuero sin ropa debajo, el peto de fieltro
    solo, las escamas sobre el deel de invierno, los brazales solos). Falta la túnica sola: no hay malla de ella.
    La textura de las ocho, al estilo del juego (`estilo_juego`): de a bloques de 4 × 4 texeles y 16 colores por
    muda, sin la luz del render, con el pelo negro y la franja de los ojos.
    Las mallas más livianas: las 124 mallas recientes que ganaban, optimizadas con
    `tools/modelos/optimizar.py` (meshoptimizer; skill `modelos`, «Optimizar lo importado»): un 20 % menos de
    triángulos y un 28 % menos de vértices, con el error acotado (4 mm en la gente; el 0,15 % del tamaño, nunca más de
    2 cm, en lo quieto, que se vuelve a hornear) y medido de verdad. Los brutos, el esqueleto y los animales, sin tocar.
    Y el que muere en el suelo queda tendido: morir empieza en su último cuadro (`anim_switch_start`). Y adentro de
    las yurtas y la tienda, a la sombra: un piso oscuro que copia los triángulos del suelo como se dibuja, en cualquier
    pendiente (`src/sim/recinto.c`, `props_set_floor` y `props_draw_floor` en `src/world/props.c`);
  - las texturas del protagonista, con el flujo de la base que texturizó el usuario (v0.31.1; `arte/fuentes/protagonista_4`;
    el paso a paso, en la skill `modelos`, «Texturizar una malla»): el albedo de Hunyuan3D-2.1 Paint, sin la luz de la
    imagen y de todos los lados (`tools/modelos/hunyuan_albedo.py`, en la CPU; las cuatro cabezas que usa el juego,
    además, de cerca), bajado al estilo del juego (`textura_de_albedo` en `tools/modelos/protagonista.py`: bloques de
    3 × 3 texeles, 24 colores por muda y la piel de la base). El flujo de antes (la foto, la hoja y `estilo_juego`) queda
    para una muda que no tenga su pintada. Y la escala de cada malla sale de su mentón (`escala_por_menton`): en la de
    hierro, el corte del cuello caía en los ojos;
- **En archivo, sin fusionar** (rama `cline/rescate-codespace`):
  - el VAT de Copilot: un renderer y sus shaders sin conectar, sin herramienta que hornee las texturas y
    con modelos vacíos;
  - el campamento nodal: descartado por el usuario (duplicaba el campamento);
  - los cauces por estación: los rehizo la fase 2 del agua (v0.11.1).
- **Lo que sigue:**
  - **Lo que falta de la fase 3 y la 4 de [PLAN_BIBLIOTECAS_Y_MONTURA.md](PLAN_BIBLIOTECAS_Y_MONTURA.md):** los
    asesinos (que todavía no existen como enemigos); los props como armas y armaduras, el cofre en los camellos y el
    pez en los cardúmenes.
  - **Lo que queda de las cuevas grandes** ([PLAN_CUEVAS_GRANDES.md](PLAN_CUEVAS_GRANDES.md), sección 6): la segunda
    tanda salió en la v0.18.6 (D9, las trampas; D10, los escondites con su trozo de mapa; D11, los sonidos de adentro;
    D12, sus capturas y documentos). Falta el gruñido de la fiera, que espera un sonido que suba el usuario, y comparar
    cada tipo con las referencias de Perchance cuando el usuario las genere.
  - **Lo que queda de las hojas** ([PLAN_TACTICO_Y_CUEVAS.md](PLAN_TACTICO_Y_CUEVAS.md)): las bestias
    terribles (el tipo B de cueva), la comida desde la barra (cuando el jugador tenga hambre) y el gancho en
    las torres con la cuerda como tirolesa.
  - **Lo que espera material del usuario** (PLAN_HERRAMIENTAS_IA.md): las imágenes de la D.2 y los
    cuerpos riggeados y los videos de la C.1.
  - **Lo que se toma de otros motores** ([PLAN_MOTOR_PRESTADO.md](PLAN_MOTOR_PRESTADO.md)): nueve repositorios
    revisados el 15/12, con el orden propuesto:
    - el shader del suelo (Terrain3D);
    - el fundido de los clips (ozz-animation);
    - el costo de la piel (meshoptimizer);
    - el barrido y deslizamiento (Jolt), las partículas por datos (Effekseer) y los caminos (Recast/Detour).

    Ya están hechas las capas de color por prendas (sin manchas), el paso 1, el shader del suelo (`docs/MUNDO.md`),
    el paso 2, el fundido de los clips (`src/sim/pose.c`), el paso 3, la medida (`--perf` y Ctrl+D) y la piel en
    una pasada (`src/sim/skin.c`), el paso 4, moverse barriendo y deslizando (`src/sim/sweep.c`), y el paso 5, las
    partículas por datos (`src/sim/particles.c` y `assets/efectos.tsv`: la sangre, las chispas, el polvo, el yunque, las
    esquirlas de la veta y las hojas de otoño, con su viento). Del paso 3 ya está también la piel de lo lejano (cada 2 o
    4 cuadros, con la guardada entre medio: `props_frame`); falta la malla reducida. El paso 6, los caminos
    (`src/sim/nav.c` y `src/game/nav_game.c`: A* en una grilla y esquivarse), está hecho afuera; faltan las salas de las
    cuevas y los animales. El paso 7, el ruido de lo que se ve con FastNoise Lite (`third_party/fastnoise/` y
    `src/world/fastnoise.c`: las manchas del suelo, los frentes de nubes y la roca de las cuevas), está hecho, y del
    paso 8 las texturas del suelo con nodos (`arte/fuentes/texturas/terreno.json` y `tools/assets/nodos.py`; las de
    las cuevas siguen con su pintor en C), y el paso 9, los pies de la gente en la ladera y las colas con resorte
    (`src/sim/ik.c` y `pose_post` en `src/world/props.c`). Con eso sale la v0.18.6. Después, las capas por hueso
    del BlendingJob de ozz-animation (`pose_layer`), con las que se golpea a caballo (v0.18.7). Después, los botes y la
    gente que navega (v0.18.8), las naves con sus remeros (v0.18.9), los puentes del usuario con las naves en el hielo
    (v0.18.10), los puertos con las naves mercantes (v0.18.11), la pila alta con sus cimientos (v0.18.12), las
    murallas de piezas (v0.19.0), el bosque desde arriba (v0.19.1), las ciudadelas del mundo (v0.20.0), las ciudades
    por dentro y por fuera (v0.20.1), las tierras quemadas (v0.21.0), las monturas y los corrales (v0.22.0), las armas
    de la gente (v0.23.0), el agua estilizada (v0.24.0), las texturas de la gente y los brutos (v0.25.0), lo de
    Freebuff, revisado (v0.26.0), los naufragios y los restos (v0.27.0), los restos en las cuevas con las posturas de los
    caídos y el lingote de cobre (v0.27.1), el protagonista por piezas (v0.28.0), la gente con su cuerpo y los
    legendarios (v0.29.0), los modelos del campamento con la pantalla de inicio (v0.30.0), el protagonista en ocho
    mudas con las mallas más livianas, el remate sin salto y la sombra de adentro de las yurtas (v0.31.0) y las texturas
    del protagonista con el flujo del usuario (v0.31.1).

## 10. Cómo informar al usuario

- Siempre en español y en pocas líneas.
- Qué cambió, cómo se probó (con números: comprobaciones, caminatas, capturas), el enlace del PR y, si hubo
  versión, el de la release. Lo pendiente o lo que hay que decidir.
- Si algo no se pudo hacer, decirlo claro, con el error y lo que hace falta.
- **Antes de algo que no se deshace** (borrar ramas o archivos del usuario, reescribir historia,
  publicar), preguntar.
- **Los resúmenes de cada versión** van en el `README.md` y en el `ROADMAP`, no en esta guía.

## 11. El prompt maestro

Para la primera sesión de Cline o de Copilot en un Codespace nuevo (o cuando haya que retomar todo). Se
copia entero:

```text
Vas a continuar el desarrollo de SCAVENGERS THRIVE (C11 + raylib, Windows y Android) en este
Codespace. Trabajamos en español. Tú haces la primera versión de cada tarea, en tu rama y con su PR;
Claude Code o Freebuff la verifican, la corrigen, la fusionan y publican la release (docs/GUIA_IA.md,
sección 2).

Antes de tocar nada:
1. Lee completos, en este orden: tus reglas (.clinerules o .github/copilot-instructions.md),
   docs/GUIA_IA.md, README.md (sobre todo las novedades de cada versión), docs/ROADMAP.md y
   docs/PLAN_HERRAMIENTAS_IA.md. Para cada tarea, lee además el documento de su sistema
   (docs/GDD.md, docs/ARQUITECTURA.md, docs/MUNDO.md, docs/PARTIDAS.md...) y
   .claude/skills/estepa/SKILL.md.
2. Revisa el entorno y dime qué encontraste (los comandos de a uno, sin encadenarlos con &&; si uno
   se aborta o no muestra salida, no lo repitas: lee la sección 7 de docs/GUIA_IA.md y avísame):
   - git status: limpio; git fetch origin; en main y al día con origin/main (sin commits propios);
   - git config core.hooksPath (tiene que decir .githooks; si no, córrelo: git config core.hooksPath .githooks);
   - que gh esté instalado y autenticado (gh auth status); si no, corre bash .devcontainer/setup.sh;
   - rm -rf build, cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release, cmake --build build y
     ./build/sim_tests (lee la salida entera);
   - python3 tools/ci/guardas.py (0 errores);
   - una captura: cmake -E copy_directory assets build/assets y, desde build/,
     xvfb-run -a ./estepa --frames 60 --screenshot shot.png; mírala y dime qué se ve.
3. Resúmeme en pocas líneas la versión y lo que propones hacer después. No cambies nada hasta que te
   diga qué tarea hacer.

En cada tarea, sin excepciones:
- Sigue la sección 3 de docs/GUIA_IA.md: rama cline/<tarea> (o copilot/<tarea>) desde origin/main;
  solo lo que la tarea pide; pruebas nuevas al final de tests/test_main.c; todas las pruebas, las
  guardas y una captura que mires; el documento del sistema; PR con la sección «Para Claude» llena.
- No toques VERSION, ni las novedades del README, ni el ROADMAP. No fusiones ni publiques: eso lo hacen
  Claude Code o Freebuff al verificar.
- Nunca trabajes en main. Nunca --force, --admin ni --auto. Nunca borres, recortes ni aflojes una
  prueba. Nunca cambies una herramienta compartida para que algo pase. Nunca armes un sistema paralelo
  a uno que ya existe (búscalo con git grep). Nunca subas archivos vacíos ni marcadores.
- Si la tarea es grande o ambigua, primero proponme un plan corto (archivos, pruebas, documentos) y
  espera mi OK. Si algo falla y no ves la causa, para y pregúntame.
- Al terminar la sesión, tu rama siempre subida (aunque falte: el PR como borrador). Infórmame en
  pocas líneas: qué cambió, cómo lo probaste (con números), el enlace del PR y lo pendiente.
```

## 12. Plantillas

**Para pedir una tarea al Codespace** (Cline o Copilot):

```text
Tarea: <lo que quieres, con el detalle que tengas: qué, dónde y por qué>.

Sigue tus reglas y docs/GUIA_IA.md. Antes de escribir código, dime en pocas líneas qué vas a
cambiar (archivos, pruebas y documentos) y espera mi OK. Al final, la rama subida y el PR con la
sección «Para Claude» llena.
```

Para los modelos 3D alcanza con pasar la URL del `.glb` (de TRELLIS.2 o RigNet en Hugging Face): las
reglas dicen qué hacer con ella.

**Para pedir la verificación a Claude Code o a Freebuff:**

```text
Verifica el PR #<número> (<lo que debía hacer, en una línea>). Si está bien o lo corriges, publícalo
con su versión y su release.
```

**Para empezar una sesión de Freebuff** (en la terminal del Codespace, desde la carpeta del repo: `freebuff`):

```text
Sigue AGENTS.md. Lee docs/RELEVO.md en origin/main, mira los PR abiertos y dime en pocas líneas dónde
quedamos. Tarea: <lo que quieres>. Antes de escribir código, dime qué vas a cambiar (archivos, pruebas
y documentos) y espera mi OK. Al terminar: el PR con la plantilla, el CI verde y el squash merge, con
docs/RELEVO.md al día.
```

**Para que Claude Code siga donde quedó Freebuff** (o al revés, cambiando el nombre):

```text
Lee docs/RELEVO.md y sigue donde quedó Freebuff: <la tarea, o «lo que quedó a medias»>.
```

## 13. Para el dueño del repositorio

Los ajustes de GitHub que hacen que ni una IA ni un descuido puedan romper `main`:
- **Settings → Rules → Rulesets** (o *Branches → Add branch protection rule*) para `main`:
  - *Require a pull request before merging*, sin pedir aprobaciones: hay un solo dueño.
  - *Require status checks to pass*, con «Linux (tests + build + captura)», «Windows (tests + build)»
    y «Android (APK arm64)». Las guardas corren dentro del de Linux.
  - *Block force pushes*.
  - *Bypass list* vacía: así nadie, ni con permisos de administrador (`gh pr merge --admin`), fusiona con
    el CI en rojo.
- **Settings → General → Pull Requests → Automatically delete head branches:** cada rama se borra sola al
  fusionar su PR, y queda solo `main` (más la de archivo, `cline/rescate-codespace`).
- **Freebuff necesita `gh` con permiso para fusionar y lanzar la release.** En el Codespace, `gh` usa el token
  del Codespace (`gh auth status` lo muestra). Si `gh pr merge` o `gh workflow run` dicen que falta un permiso:
  en esa terminal, `unset GITHUB_TOKEN` y `gh auth login` con tu cuenta, y `freebuff` desde ahí. La release
  también sale con la etiqueta (`git push origin vX.Y.Z`), que solo pide poder subir al repositorio.
