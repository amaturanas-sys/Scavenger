# El relevo entre Claude Code y Freebuff

Claude Code y Freebuff se turnan en el proyecto: cualquiera de los dos implementa, verifica, fusiona y publica, y
sigue lo que dejó el otro. Este archivo es el relevo: lo lee quien empieza y lo pone al día quien termina, en su
rama, antes de fusionar o de dejar algo a medias. Las reglas están en `AGENTS.md` («El relevo entre Claude Code y
Freebuff»), y el detalle, en [GUIA_IA.md](GUIA_IA.md), sección 2.

## Ahora

- **La versión:** v0.18.9, las naves y sus remeros (PR #208); su release (con el APK y el ZIP de Windows) se publica
  al fusionarlo. La v0.18.8 (los botes de Freebuff) no tuvo release propia: va en la v0.18.9.
- **En `main`:** la v0.18.9 y este relevo.
- **El turno:** Claude Code, con los puentes del usuario. Lo decidido con el usuario:
  - **Los módulos:** el puente completo (rampas de piedra y arco de madera), la pila de piedra con su viga y el tramo
    recto con baranda, ya pintados en `arte/fuentes/puentes`. El arco solo y las rampas se cortan del completo.
  - **Dónde:** puentes largos sobre los ríos de 6-12 m, los trenzados y el canal del bosque. Los arroyos siguen con el
    puente de siempre.
  - **El agua:** los ríos y el canal, más anchos, en el mismo PR.
  - **El tablero:** lo pisan el jugador, el jinete, la gente y los animales.
- **Lo que sigue** (de [ROADMAP.md](ROADMAP.md); elige el usuario):
  - la gente en todos los lugares, los props y los cardúmenes (lo que falta de las fases 3 y 4 de
    [PLAN_BIBLIOTECAS_Y_MONTURA.md](PLAN_BIBLIOTECAS_Y_MONTURA.md)), y un galope de zancada más larga;
  - lo que queda de las hojas: las bestias terribles (el tipo B de cueva), la comida desde la barra, y el gancho
    en las torres con la cuerda como tirolesa.

## Cómo se pasa el turno

1. **Quien termina** sube su rama, pone al día «Ahora» y agrega su línea arriba en el «Registro», en esa misma
   rama. Si terminó (y el usuario da el OK): el PR, el CI verde y el squash merge. Si quedó a medias: el PR en
   borrador.
2. **Quien empieza** lee este archivo en `origin/main`, los PR abiertos y las ramas subidas hace poco. Si algo
   quedó a medias, lo trae a su rama (`git merge origin/<su rama>`) y sigue: el PR que queda es el suyo, y el del
   otro se cierra con el enlace.
3. **Uno por vez:** nunca los dos a la vez, ni sobre la misma tarea.

## Registro

Lo más nuevo arriba. Una línea por turno: la fecha, quién, la rama o el PR, lo hecho y lo pendiente.

- **2026-12-22 · Claude Code · PR #208 (`claude/scavenger-meal-prep-3f4kri`):** la v0.18.9, con la release que pidió
  el usuario (que incluye los botes de la v0.18.8).
- **2026-12-22 · Claude Code · PR #208 (`claude/scavenger-meal-prep-3f4kri`):** las naves del PR #207 sobre los botes de la
  v0.18.8. Las tres naves, el remo y el remero (la persona 68), pintados con Hunyuan desde sus imágenes e importados;
  `tools/modelos/naves.py` mide de cada GLB los bancos, el timón y el calado (`src/sim/naves.inc`); `navega` amarra
  la nave con el casco entero en el agua y la elige por lugar; el clip `remar_der`/`remar_izq` en los cuatro cuerpos;
  el dibujo de la nave con su gente en `src/game/botes_game.c` (llamado desde `main.c`, ya no desde `death_game.c`),
  flotando en el agua de la estación. Pruebas: `test_gente_remero`, las naves en `tests/test_navega.c` y
  `test_remar_remo_de_pie`. Pendiente: el OK para fusionar y, después, los puentes.
- **2026-12-21 · Freebuff · PR #206 (`freebuff/los-botes`):** los botes y la gente que navega, versión v0.18.8: un
  bote en cada embarcadero de la costa (`SITE_HARBOR` y los muelles de lagos, mar y canal) y pescadores que salen al
  arrecife o a lo hondo del agua de día y vuelven al muelle al anochecer (`src/sim/navega.c`, el dibujo en
  `src/game/botes_game.c` y `tests/test_navega.c`). El canal: `find_pier` acepta `WATER_CANAL`, `world_canal_piers` pone
  cuatro muelles repartidos en la orilla interior del canal y la prueba cubre esos muelles; el amarre usa la punta de
  tierra del muelle. CI verde y fusionado. Pendiente: la release v0.18.8, si el usuario la pide.

- **2026-12-17 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** el relevo con Freebuff. `AGENTS.md` (las
  reglas de Freebuff, con el bloque común de Cline y Copilot), `CLAUDE.md` (las importa para Claude Code), este
  archivo, la guarda del bloque común en los tres y la de `CLAUDE.md`, Freebuff en el Codespace (`setup.sh`) y la
  guía al día. Después, lo que usa Claude Code, en Freebuff: las 25 skills de `.claude/skills/` cargan con las
  reglas de su cargador (comprobado con sus mismas bibliotecas) y la guarda `skills` lo mantiene; la tabla de
  equivalentes en `AGENTS.md` (la web, el código, las capturas, `gh`) y `gdown` para el Drive del usuario.
  Pendiente: nada.
- **2026-12-17 · Claude Code · PR #204:** la v0.18.7 publicada, con el APK y el ZIP de Windows.
