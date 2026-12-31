# SCAVENGERS THRIVE - THEY COME FROM THE STEPPES

*(nombre interno del proyecto: `estepa`)*

RPG de mundo abierto en 3D low-res, inspirado en las tribus nómadas de la estepa (hunos, mongoles), con elementos de *Outward* y *Freedom Fighters*. Lideras una tropa guerrillera: acampas, reclutas, delegas, juzgas, y cada decisión pesa en la moral de los tuyos y en tu relación con el reino al que rindes tributo.

**Plataformas:** Windows y Android · **Tecnología:** C11 + [raylib](https://www.raylib.com) 5.5

- Diseño: [docs/GDD.md](docs/GDD.md)
- Narrativa: [docs/NARRATIVA.md](docs/NARRATIVA.md)
- Roadmap: [docs/ROADMAP.md](docs/ROADMAP.md)
- Arquitectura: [docs/ARQUITECTURA.md](docs/ARQUITECTURA.md)
- Capturas de todas las pantallas: [docs/CAPTURAS.md](docs/CAPTURAS.md)
- Modelos editables en Nomad Sculpt (un GLB por objeto) y atlas de materiales para pintar: [arte/nomad/](arte/nomad/README.md) · iconos de los menús: [assets/ui/iconos.png](assets/ui/iconos.png) (ver [ESTILO_VISUAL.md](docs/ESTILO_VISUAL.md#iconos))
- Inventario de assets: [docs/INVENTARIO.md](docs/INVENTARIO.md) · animaciones: [docs/ANIMACIONES.md](docs/ANIMACIONES.md) · cómo importar modelos: [assets/models/README.md](assets/models/README.md)

## Compilar y jugar

Requisitos: CMake ≥ 3.20 y un compilador C (GCC, Clang o MSVC). raylib se descarga solo.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build      # tests del nucleo
./build/estepa              # Windows: build\Release\estepa.exe
```

En Linux hacen falta las cabeceras de X11/OpenGL:
`sudo apt install libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`

### En un Codespace

El repositorio trae su configuración (`.devcontainer/`): al crear el Codespace instala lo mismo que el
CI (las cabeceras de X11/OpenGL, Xvfb, cmake, ninja y el Python de la tubería de modelos en `.venv`),
compila de cero y corre las pruebas. Además deja listo lo de las skills de diseño: text-to-CAD en
`.venv-cad` (con Chromium para sus fotos), ImageMagick y Node para Kiln. Se vuelve a preparar con
`bash .devcontainer/setup.sh`.

Copilot (modo agente de VS Code) carga por su cuenta las skills de `.claude/skills/`, las mismas de
Claude Code. Para pulir lo que se ve, la skill `estetica` (`/estetica` en el chat) o el agente `pulir` del
selector de agentes; el detalle está en [docs/GUIA_IA.md](docs/GUIA_IA.md), sección 3.

Para trabajar con Cline (o cualquier IA) en el Codespace: las reglas están en `.clinerules` y el detalle,
con el prompt para empezar cada sesión y la plantilla para pedir tareas, en
[docs/GUIA_IA.md](docs/GUIA_IA.md). Si Cline no puede correr comandos («Command execution aborted»): en
Cline, Settings → Terminal Settings → *Terminal Execution Mode* en **Background Exec** (más en la guía,
sección 4).

Freebuff se turna con Claude Code: los dos implementan, hacen commit y push, abren el PR, lo fusionan y
publican la release, y uno sigue lo que dejó el otro. `setup.sh` lo instala; se abre con `freebuff` en la
terminal, desde la carpeta del repo. Sus reglas están en `AGENTS.md` (Claude Code las lee desde `CLAUDE.md`),
y el relevo entre los dos, en [docs/RELEVO.md](docs/RELEVO.md). Usa las mismas skills de `.claude/skills/`, y
lo demás que usa Claude Code tiene su equivalente en `AGENTS.md`.

Si el Codespace se rompe (no compila, quedó en una rama vieja o con conflictos):
- **Lo más simple:** borrarlo y crear uno nuevo desde `main` (Code → Codespaces → New codespace on main).
- **Sin borrarlo:** `Ctrl+Shift+P` → *Codespaces: Rebuild Container*. Después, en la terminal, se
  guarda lo que no esté subido y se vuelve a `main`:
  ```bash
  git stash -u                  # guarda lo que no esté subido (git stash list para verlo)
  git fetch origin
  git switch main
  git reset --hard origin/main  # la rama local, igual a la de GitHub
  bash .devcontainer/setup.sh
  ```

## Idioma / Language

Toda la interfaz está en **español o inglés**. Se cambia con el botón del globo (Idioma / Language) en el menú de entrada o en la pausa, y se recuerda entre partidas (`saves/ajustes.txt`).

*The whole interface is available in **Spanish or English**: use the globe button (Idioma / Language) on the title or pause menu. The choice is remembered.*

- En el código, cada texto visible se escribe en español dentro de `T("...")` (o `N_("...")` en tablas que se traducen al mostrarse): [src/sim/lang.h](src/sim/lang.h).
- Las traducciones están en [assets/i18n/en.tsv](assets/i18n/en.tsv): español, tabulador, inglés. Los nombres de los objetos salen del inventario.
- Flujo de trabajo:
  ```bash
  python3 tools/assets/i18n.py extraer   # añade los textos nuevos (sin traducir) y quita los que ya no se usan
  python3 tools/assets/i18n.py faltan    # lista lo que falta traducir
  python3 tools/assets/i18n.py check     # el CI falla si falta una traduccion o si un %d/%s no coincide
  ```

## Menú y partidas

Al abrir el juego aparece el **menú de entrada**: nueva partida, cargar partida, instructivo y salir. `Esc` (o el botón **Atrás**, o `Ctrl+P`) en la partida la pausa: continuar, guardar, cargar, instructivo, volver al título. Hay tres huecos de guardado, cada uno con su minifoto, la fecha en que se guardó, el día de juego y la tribu. `F1` (o `Ctrl+H`) muestra los controles sin salir de la partida.

Las partidas se guardan en `saves/` junto al ejecutable (en Android, en el almacenamiento interno de la app). Pruebas: `--menu`, `--instructivo`, `--huecos` abren el menú; `--autoguardar N` guarda en el hueco N al terminar una captura; `--cargar N` carga el hueco N al empezar; `--inventario` y `--equipo` abren esos menús.

Las versiones nuevas del juego cargan las partidas de las anteriores: cada bloque de la partida lleva el esquema de sus campos ([docs/PARTIDAS.md](docs/PARTIDAS.md)). `--probar-partidas tests/partidas` carga las partidas de referencia y verifica que den el estado esperado (CI). `--convertir-partida a.sav b.sav` reescribe una partida en el formato de hoy.

## Controles

| Acción | Teclado | Mando |
|---|---|---|
| Moverse | WASD / flechas | Stick izquierdo |
| Correr | Shift | LB |
| Sigilo; junto a un tronco, una roca o un muro, a cubierto | C (moverte o C otra vez te saca) | Click stick derecho |
| Agacharse (más bajo y lento) | X | — |
| Saltar | Espacio | A |
| Cámara | Q / E, clic derecho + arrastrar, rueda; N: cerca (de serie, sobre el hombro), a media distancia o lejos (Mayús+N, la anterior) | — |
| Marcar sitio de interés / de peligro | M / Shift+M | — |
| Menú de acciones, obras, fabricar y reparar | Tab (flechas + Enter; Q/E cambia de pestaña) | — |
| Empuñar / enfundar (barra rápida) | 1 a 9 y 0: cada casilla saca o guarda lo suyo (de serie, 1 la espada, 2 el escudo, 3 el odre); Mayús+número: a la otra mano; Alt+número: elegir qué va | — |
| Interactuar con las cosas: tomar, botín, pozo, horno, rescatar, animales, saquear; junto a la boca de una cueva, explorarla | F (Mayús+F: todo lo cercano, o sacrificar junto al ganado) | — |
| Hablar y comerciar: el guardián, el druida, el orfebre, los prisioneros, una tribu, una aldea, una capital, una caravana | Enter (la pista lo dice cuando hay alguien al alcance) | — |
| Lanzar lo que llevas en brazos | T | — |
| Agarrar por la espalda (rehén) | G | — |
| Escolta: llamar o despedir / órdenes | Y / Y+1 atacar, Y+2 defender, Y+3 seguir (o las casillas sobre la barra rápida) | — |
| Mochila (dejarla o recogerla) | Mayús+G | — |
| Ficha del gran guerrero | U | — |
| Montar / desmontar | R | — |
| Inventario (bolsillos, mochila, alforjas, carreta, campamento) | I (con algo elegido, un número, o un toque en la fila de abajo, lo pone en esa casilla de la barra) | — |
| Objetivo siguiente / anterior | O / Mayús+O; un clic corto, derecho / izquierdo (o un toque); Ctrl+E / Ctrl+Q; Ctrl sola: elegir o soltar | — |
| Entrar en una cueva | F junto a la boca: se carga aparte (adentro, F toma y enciende, y Enter habla con los prisioneros; se sale caminando por la boca) | — |
| Esconderse | agachado (X) tras rocas o matas; con sigilo (C) o agachado, en la hierba alta | — |
| Beber / llenar el odre | la casilla del odre en la barra rápida (3 de serie): si a tus odres les queda lugar, los llena mirando al agua, junto a un pozo o de un recipiente con agua a mano (el acopio, la carreta, las alforjas); si no, bebe | — |
| Tomar hierbas contra los espíritus del agua | B, sin heridas que vendar | — |
| Vista orbital del mundo | F5 o Ctrl+M (flechas: girar e inclinar) | — |
| Pausa / controles | Esc, Atrás o Ctrl+P / F1 o Ctrl+H | — |
| Diagnóstico (OpenGL, teclado, assets) | Ctrl+D | — |

Teclas de prueba de la política del campamento: `1` reclutar · `2` tomar prisionero · `3` ejecutar prisionero · `4` ejecutar integrante · `5` desterrar · `6` repartir botín · `7` liberar prisionero · `8` encontrar un gran guerrero · `U` ficha del último gran guerrero · `Enter` saltar al día siguiente · `Ctrl+N` adelantar dos minutos.

La escolta y la guardia:
- **La escolta** (`Y`): dos integrantes te acompañan y pelean con las mismas reglas que tú. Órdenes: `Y+1` atacar (van a tu objetivo o al enemigo más cercano), `Y+2` defender (se quedan a tu lado y paran a quien se te acerque), `Y+3` seguir sin pelear; también con las tres casillas que aparecen sobre la barra rápida. Heridos, se retiran detrás de ti. Los soldados pegan más fuerte.
- **La guardia:** los soldados que se quedan en el campamento rondan un anillo a 40-60 m (puntos que rotan), salen al encuentro de quien lo cruza y vuelven si alguien entra. De noche llevan antorcha.
- **Asaltos:** con el jugador cerca de un campamento, a veces una banda de bandidos o del culto va hacia él (más de noche). Los enemigos atacan a cualquiera de la tribu que vean; los que no pelean corren a esconderse en las yurtas, las tiendas y los refugios.

Pruebas: `--escolta [atacar|defender|seguir]`, `--guardias` (dos soldados de guardia), `--asalto`.

La tribu (`Enter` junto al guardián → **Pobladores**): la gente del campamento con su oficio, salud, ánimo y tarea. Elige a uno o dos y dales una tarea:
- **Salidas** (se van y no se los ve hasta que vuelven): buscar reclutas, explorar recursos (marcan en el mapa agua, pastos, campamentos rivales y ciudadelas) y cazar (carne, pieles, huesos, tendones y grasa, según la región y la estación).
- **En el campamento:** pastorear (el ganado come y bebe y da leche; con dos pastores se pierden menos animales) y guardia (un turno haciendo la ronda).
- Acompañados, y si saben el oficio, corren menos riesgo y rinden más. Al volver cuentan qué pasó: en el registro y en la ventana («Informes»).

Pruebas: `--pobladores` (la ventana abierta), `--tareas` (dos a cazar, uno a explorar, uno a pastorear y uno de guardia).

Peligros: `Y` escolta (dos integrantes te acompañan) · `F` junto a un compañero atrapado para rescatarlo · `J K L U I O` en el minijuego de rescate.

Menús: son **iconos**. Pasa el ratón por encima (o elige con las flechas) y su nombre aparece en la leyenda de la base de la pantalla; un clic elige y otro clic (o Enter) lo usa. En el inventario, `Q`/`E` cambia de contenedor y por el borde de la cuadrícula se pasa a la otra columna. En el equipo, el clic derecho (o `Supr`) quita la pieza.

Combate de cuatro botones, como en las hojas del sistema táctico (v0.12.0, [docs/PLAN_TACTICO_Y_CUEVAS.md](docs/PLAN_TACTICO_Y_CUEVAS.md)): las teclas o las cuatro casillas de abajo a la derecha, que se tocan en tableta. Lo que hace cada una depende de lo que tengas fuera: la espada (`1`), el escudo (`2`) o los dos; cada uno se guarda sin tocar al otro.

| En la mano | `H` | `J` | `K` | `L` |
|---|---|---|---|---|
| La espada sola | golpe | parry | parar con el arma | patada |
| El escudo solo (la espada enfundada) | puñetazo | parry con el escudo | cubrirse con el escudo | carga con escudo |
| La espada y el escudo | golpe | parry con la espada | cubrirse con el escudo | carga con escudo |
| La lanza ligera (con o sin el escudo) | estocada | arrojar la lanza | cubrirse con el escudo (sin él, parar con la lanza) | carga con escudo (sin él, patada) |

- **`H`, ataque:** golpe; tres seguidos, combo; mantener, golpe pesado. Con la lanza, de punta: el golpe y el pesado son estocadas (perforan la armadura). Con arco, ballesta u honda: mantener para tensar y soltar para disparar; con objetivo, la mira calcula sola la caída; sin él, la cámara alza la mira. Elegir el arco guarda solos la espada y el escudo.
- **`J`, parry:** justo antes del golpe enemigo, desvía o engancha el ataque en la ventana justa. **Con la lanza ligera en la mano, `J` la arroja:** mantener la pone en alto sobre el hombro y apunta (con objetivo, la caída se calcula sola); soltar la arroja, como una flecha. La mano queda vacía y la lanza queda clavada donde cae (`F` la recoge); en el agua honda se hunde.
- **`K`, bloqueo (mantener):** mientras lo mantienes, sostienes el escudo en alto, delante del pecho, y cubre el frente (`K`+`H`: golpe de escudo); sin él paras con el arma, que aguanta la mitad del golpe y cansa más. La guardia no dura para siempre: sostenerla gasta aguante y cada golpe parado gasta más, según su fuerza. Sin aguante el brazo cede: la guardia cae, quedas un momento sin ella y no vuelve hasta recobrar el aliento. Con arma a distancia, `K` la baja.
- **`L`, carga o patada:** con el escudo en el brazo, carga que empuja y tumba al primero que encuentra; sin él, patada (corriendo, con inercia).
- **Objetivo:** `O` pasa al enemigo siguiente (`Mayús+O`, al anterior; también `Ctrl+E` y `Ctrl+Q`); también se elige con un clic o un toque. Un anillo dorado lo marca y su barra se resalta; los golpes van a él y las flechas lo buscan. Se pierde a 25 m o si muere.
- **La espalda:** por detrás los enemigos solo te oyen (en sigilo o agachado casi nada). A menos de 2 m de la espalda de uno que no te vio (o aturdido) aparece una daga sobre él: `H` lo mata en silencio (solo lo oyen los que están a menos de 6 m) y `G` lo toma de rehén.
- **Rehén:** te cubres con él; los suyos no se acercan y no disparan si los tapa (si disparan, fallan más). Vas lento y con una sola mano. `G` lo toma o lo suelta, `H` lo ejecuta y `J` lo empuja; un golpe fuerte te lo quita.
- **Último aliento:** la primera vez que te quedas sin vida (por un golpe o por la sangre) caes de rodillas: nadie remata a quien está así, la vista se oscurece en los bordes y a los 10 s te levantas con un tercio de la vida, las heridas sin sangrar y, si la escolta está cerca, vendado. Mientras dura pegas un 35 % más fuerte, pero vas más lento, te cansas antes y ves como por un túnel. Se pasa al sanar (70 % de vida y de sangre). Si vuelves a quedarte sin vida antes de sanar, caes muerto: vuelves donde descansabas (el campamento o una vivienda de la tribu), tus huesos quedan donde caíste y la tribu pierde moral.
- **Abatidos:** las mazas, las patadas, los escudos y las heridas que no son mortales tumban sin matar. El abatido despierta a los 30-90 s, herido, y huye a avisar a los suyos. Junto a él, `F` lo toma prisionero y `H` lo remata (a la tribu le importa: los compasivos y los devotos lo reprueban, los sanguinarios lo celebran).
- **Además:** `B` vendar (a ti o a un compañero cercano) · `Mayús+V` encender la flecha junto a un fuego · `P` equipo · `I` inventario · `Tab` menú de acciones · `9` enemigos de prueba (`Shift+9` lobos, `Ctrl+9` culto, `Alt+9` arqueros, `Ctrl+Shift+9` jinetes).

Pruebas: `--tecla k 30 200 --giro-camara 270 --vista cerca` (la guardia, de lado), `--aguante 0.01 --tecla k 21 400` (la guardia que se cansa y cae, hacia el cuadro 60), `--usar-casilla 5 20 --tecla j 40 60` (la lanza en alto y arrojada; con `--enemigos bandidos --objetivo`, a un bandido), `--usar-casilla 5 20 --tecla h 60 2` (la estocada) y `--ultimo-aliento rodillas|en_pie|muerte`.

Combate montado: a caballo se golpea con el arma (`H`; mantener: pesado), con +0.9 m de alcance y la inercia del galope (hasta ×1.8); con lanza por encima de 6 m/s el golpe suele derribar; al galope arrollas a quien tengas delante. Los golpes enemigos a veces dan a tu montura y un derribo te tira del caballo. Los jinetes bandidos derribados pierden el caballo, que queda suelto para echarle el lazo.

A caballo (v0.7.1):
- **El rumbo:** el caballo va hacia donde lo llevas; el jinete puede girarse en la montura para apuntar.
- **Lanza en ristre (`L` con una lanza):** al galope (desde 5 m/s), el primero que tengas delante recibe la carrera entera: hasta ×2,5 de daño, y casi siempre cae (un escudo que la para la frena). Un golpe por carga.
- **Arco a caballo:** la carrera abre el tiro, y hacia atrás más: el **disparo parto**, alejándote al galope del que te persigue (con objetivo, `O`, apuntas solo; el aviso «¡Disparo parto!» sale si acierta). La monta (amuleto del caballo, tatuajes, joyas) y la puntería lo corrigen.
- **El cansancio:** el galope gasta el aguante del caballo (unos 45 s); al paso y quieto se repone. Su barra reemplaza a la tuya bajo el minimapa. Agotado no galopa hasta recobrar el 35 %. Con hambre o sed se cansa antes y corre menos.
- **Lo heredado:** cada caballo tiene su velocidad y su aguante (±25 %); al montar se ven («macho · velocidad +8 % · aguante +2 %»).
- **Cría:** una hembra y un macho adultos de la tribu, bien comidos, en el campamento: la hembra queda preñada y a los 3 días nace la cría, que hereda el promedio de sus padres con algo de azar. A los 4 días es adulta (antes no se ensilla, ni da leche). La mula y el elefante no se crían. Los informes del guardián lo cuentan.
- **Arqueros a caballo:** rodean a unos 24 m y tiran al galope; si te acercas a menos de 11 m, se alejan (tirando hacia atrás) y vuelven. Salen de las tribus rivales, con los jinetes y en la escolta de las caravanas.

Pruebas: `--montado lanza|pesada|parto|agotado|trote|galope` (sigue derecho; `--montado quieto`, sin moverse, y con `--giro-camara 90` la cámara de lado, para ver la silla, al jinete y las patas del caballo), `--cria` (con `--minuto 29.9`: nace una cría al amanecer), `--enemigos arqueros_caballo`.

Las armas de la estepa (v0.8.0):
- **Arco simple y arco compuesto reflejo:** el simple es el de siempre (el del equipo inicial). El reflejo tira más fuerte y es corto: a caballo tira como a pie, también el disparo parto. La empuñadura del arco toma el reflejo si lo tienes.
- **El arco reflejo, en tres etapas (L, Fabricar):** el alma de madera; el asta y el tendón, pegados con cola de hueso (huesos hervidos), que se cuelgan a secar 2 días en el acopio del campamento (el guardián avisa cuando están secos); y la cola de hueso y un tendón que lo terminan.
- **Sable de la estepa:** a caballo corta limpio, suma toda la carrera y nunca se traba. Las demás armas aprovechan la mitad, y al galope el hacha, la espada, la daga o la maza a veces se traban: el próximo golpe tarda más. La **akinakes**, la espada corta de los escitas, es rápida en los combos.
- **Lanza ligera y lanza pesada:** la ligera, a pie y a caballo. La pesada (4 m, a dos manos) solo sirve a caballo: en ristre (`L`) derriba casi siempre y rompe la formación, porque sigue en los que vienen detrás en la línea de la carga.
- **Sagaris:** el de pico perfora la armadura (la para como a una flecha); el de martillo aturde. Los dos enganchan el escudo en el golpe y en el parry.
- **Maza:** abate más de lo que mata, y en la cabeza el casco para la mitad.
- **Daga de anillo:** en la mano torpe pega como en la buena. Con ella en la mano, las llaves son más firmes, el rehén no se te suelta con cualquier golpe y la ejecución silenciosa solo se oye a 3 m.
- **Dónde se consiguen:**
  - las forja el herrero: akinakes, sagaris, maza y lanza pesada en el horno de bronce; la daga de anillo, en el de acero;
  - las venden las tribus (arco reflejo, sagaris, akinakes, daga de anillo y lanza pesada) y las aldeas (arco simple y maza);
  - del botín: los arqueros dejan el arco simple, y los arqueros a caballo, el arco reflejo y la daga de anillo.

La forja (v0.8.1):
- **El hierro:** vetas a cielo abierto en el altiplano (rocas herrumbradas) y hierro de pantano en las orillas de los lagos del bosque y de los fiordos (barro rojizo). Al pasar a unos 20 m quedan marcadas en el mapa (`M`), y los exploradores también las marcan. `F` junto a una veta pica el mineral: 2 cada vez (1 en el pantano), a lo que llevas o al acopio. El herrero lo funde en el horno de acero: 3 de mineral y 2 de carbón dan un hierro.
- **La forja móvil (fuelle y hogar):** la hace el herrero en el horno de acero (cuero, hierro y piedra). Sirve si está a mano: en los bolsillos, la mochila, las alforjas o la carreta cercanas, o en el acopio del campamento (en la migración, en la columna). Con ella, en cualquier sitio: puntas de flecha de hierro (6 por tanda; con leña y plumas, 8 flechas), cuchillos de hierro y sables de acero con una hoja comprada. Repara el metal como un horno (sigue haciendo falta un herrero y el metal).
- **El taller del herrero (`L` → Obras):** solo en un campamento grande, de 8 personas o más, y con herrero; el menú dice cuántos viven allí. En el taller se forjan el sable de acero wootz y la lanza de punta de acero, y se templa.
- **El temple:** del sable de acero, el sable wootz o la daga de anillo, con carbón. Si sale bien, filo duro y lomo flexible: pega un 15 % más. Si sale mal, el arma queda frágil: pega un 10 % más, pero puede quebrarse en el golpe (5 %; 12 % si te lo paran) y se pierde. Con un herrero en la tribu sale bien el 65 % de las veces, con dos el 80 %, y la destreza del clan suma (hasta el 95 %). La empuñadura del sable nunca toma uno frágil.
- **El comercio:** las caravanas traen acero wootz y la capital vende hojas de sable de acero.

Pruebas: `--ir veta|pantano`, `--ubicar taller` y `--forja`: la mochila grande con la forja móvil, hierro, carbón y un sable frágil empuñado. Pica la veta si estás junto a una (con `--ir veta`) y empieza las puntas de hierro; con `--enemigos`, el sable puede quebrarse.

Ciudades y reinos (v0.9.0):
- **Las ciudades crecen desde el centro:** en la capital, el palacio del rey o gran jefe (con su guardia y un escriba) y, alrededor, la fundición, el cuartel y la carpintería; después, los anillos de casas. Afuera, los campos con sus surcos y los corrales. El palacio y los barrios tienen el estilo de su región. Las aldeas tienen casas, campos y un corral. Con más gente aparecen más casas y más campos.
- **Los campos siguen la estación:** brotes en primavera, verdes en verano, trigo dorado y después rastrojo con gavillas en otoño, tierra desnuda en invierno. De día, los labradores carpen entre los surcos. Los campos arrasados se ven negros hasta que los resiembran.
- **Su economía, día a día:** cada asentamiento tiene gente, granero, tesoro, armería, soldados y mercenarios.
  - Los campos dan según la estación (la cosecha, en otoño), la región y la suerte del año. Cada alma come una ración por día.
  - Bien comidos y en paz, crecen; con hambre, la gente se va y crece el descontento.
  - Los escribas cobran impuestos para el tesoro (la capital tiene más: cobra más). El tesoro paga los talleres de armas y a los soldados.
  - Si sobra plata, contratan mercenarios, que acampan en tiendas junto a la puerta; si falta, se van.
- **El mercado (`F`):** con el granero vacío, la comida vale más (hasta ×1,6); con la armería llena, las armas valen menos. Su tesoro paga lo que le vendes: una aldea pobre no te compra mucho. El grano que les vendes va a su granero. «La ciudad» muestra cómo está: gente, granero, cosecha, tesoro, escribas, armería y guarnición.
- **Saquear sus campos (`F` en un campo):** te llevas el grano de las eras en sacos (12 en otoño; menos en las demás estaciones), y la tribu los come: un saco, diez raciones. La cosecha queda arrasada, sube su descontento y sale su guardia, de 2 a 6 soldados del reino con lanza, escudo de láminas y escamas. Los que caen se descuentan de su guarnición.
  - Les queda rencor, que se olvida despacio. Con mucho rencor, no comercian contigo.
  - Arrasados, sus campos no se pueden saquear de nuevo hasta la otra estación.
  - Si la ciudad es del kanato, el kan se entera.
- **El tributo:** la tribu rinde tributo al Kanato de Hierro. En su capital (la de la estepa), «Pagar el tributo» cuesta 4 de plata más 4 por cada integrante, una vez por estación, y sube la relación (+10). Si una estación pasa sin pagarlo, baja (−6), y lo cuenta el guardián del campamento inicial. Con la relación por el suelo, el kanato no comercia contigo.

Pruebas: `--ir kanato|campos`, `--comerciar ciudad|campos` (con `--ir kanato`: la página de la ciudad o el saqueo de sus campos) y `--dron <m>`, la cámara lejos para ver una ciudad entera.

Ejército y asedio (v0.9.1):
- **El ejército de los reinos:** infantes pesados con pavés, lanza y escamas de hierro, en formación cerrada que marcha junta; soldados, arqueros y ballesteros detrás; carros de guerra por los flancos. Lo que sale depende de la guarnición y del tesoro, que paga la campaña: una ciudad pobre manda poco, y sin plata no manda nadie.
  - **El pavés** para casi todas las flechas de frente: hay que flanquearlos. Con la mitad de sus filas caídas, la formación se rompe y cada uno pelea por su cuenta.
  - **El carro de guerra** (dos caballos, conductor y arquero) vuela en el llano y se arrastra en la cuesta y en el agua. Hace pasadas: su arquero tira al acercarse y arrolla a quien se le cruza. Derribado, vuelca y sus caballos quedan sueltos.
- **Las expediciones de castigo:** con la relación con el kanato en −40 (o con mucho rencor en una ciudad), sale un ejército contra tu campamento, si su tesoro lo paga. Si estás cerca lo ves llegar; si llega, saquea el acopio (comida, grano y plata) y se vuelve, y el enojo se calma. Si estás lejos, el guardián te lo cuenta.
- **La guerra:** con la relación por el suelo o con mucho rencor, la ciudad cierra su mercado y sus puertas. La muralla corta el paso, y su guarnición sale a pelear cuando te acercas.
- **El asedio:**
  - se entra trepando (la trepa, `L`), por una escala de asedio (se hace a mano con troncos y cuerda; `F` la apoya en la muralla y `F` sube) o quemando una puerta con flechas encendidas o con la antorcha (`F`);
  - un campamento de la tribu cerca de la ciudad la cerca: no entra grano. Las flechas encendidas que caen adentro queman su granero;
  - «Exigir la rendición» (en el palacio, o hablando con la guardia de una puerta): se rinde sin soldados, sin grano o en revuelta. «Pagar la paz» la vuelve a abrir.
- **La ciudad tomada** te paga tributo cada estación (al acopio del campamento inicial) y su fundición es tu taller: dentro de su muralla se forja y se templa como en el taller del herrero. Si tomas la capital del kanato, ya no le debes tributo.

Pruebas: `--asedio puerta|trepa|escala|fuego|quemada|salida|rendicion|tomada` (la capital del kanato en guerra), `--asedio expedicion` (la expedición de castigo contra el campamento), `--asedio ejercito|carro` (un ejército en formación, o un carro, delante) y `--asedio partida` (lo de la partida de referencia).

La vegetación (v0.9.2):
- **Pasto, stipa, flores, helechos y juncos** alrededor del jugador, del color del suelo de su región y su estación: verdes en primavera (con tulipanes y lirios en la estepa), la stipa con sus plumas plateadas en verano, secos y ocres en otoño, aplastados en invierno, con los tallos secos asomando en la nieve. Los juncos crecen en las orillas, con su espiga parda; los helechos, en el bosque.
- **El viento** los inclina y los mece en olas que cruzan el pasto; al pasar, a pie o a caballo, se apartan. No crecen en el agua honda, la roca, el lecho de los ríos, los pueblos y sus campos ni en los campamentos (pisoteados), y lo quemado reverdece de a poco.
- En Android se dibujan más cerca (18 m en vez de 26) para que no pese.

Pruebas: `--ir estepa --dia 10` (verano), `--dia 17` (otoño), `--dia 24` (invierno), `--ir meandro` (juncos) y `--montado lanza` (al galope por el pasto).

La tubería de modelos (v0.9.3):
- **De una imagen al juego:** la imagen va al espacio de TRELLIS.2 en Hugging Face (desde la tablet) y el GLB que sale entra con `python3 tools/modelos/modelos.py traer <id> --url <enlace> --girar 90`. Queda low-poly (bajo el `tris_max` del inventario), con colores planos y la luz del sol horneada, a escala y en la ruta de su id. Cline usa el mismo paso con `tools/fetch_pipeline_asset.py`.
- **Personas y animales** esperan su esqueleto (RigNet) y sus clips en `arte/modelos/para_riggear/`.
- **`--ver <id>`** muestra un objeto del inventario de cerca, con el jugador al lado.
- Guía: [assets/models/README.md](assets/models/README.md) y las skills `modelos` y `animaciones`; el plan: [docs/PLAN_HERRAMIENTAS_IA.md](docs/PLAN_HERRAMIENTAS_IA.md).

Los edificios de la edad del hierro (v0.10.0):
- **Cada región, su arquitectura**, de la investigación de [docs/ARQUITECTURA_EDAD_DEL_HIERRO.md](docs/ARQUITECTURA_EDAD_DEL_HIERRO.md): yurtas de fieltro y carretas-casa en la estepa (escitas y sakas); casas de postes con zarzo y paja en el bosque (Hallstatt y La Tène); piedra abajo y adobe arriba en el altiplano (Urartu); casas largas de turba en los fiordos; adobe con patio en el desierto (Bactria y Sogdiana).
- **Las ciudades, las aldeas y las tribus** se arman con el kit: el palacio (la orda del kan sobre su tarima, la sala larga con escudos o la sala de columnas sobre su terraza), la fundición con su horno de cuba, el cuartel, la carpintería, las casas (las grandes en la capital), los graneros, el templo del fuego (desierto y altiplano) y las carretas. Cada tipo tiene cuatro variantes por región, y la guardia del palacio se para a los lados de su puerta.
- **Más liviano:** lo de adentro, que no se ve, se rellena, y de lejos los edificios se dibujan con la mitad de detalle.

Pruebas: `--edificios tipo[:region]` (casa, palacio, fundicion, cuartel, carpinteria, granero, templo o carreta: las cuatro variantes de cada región), `--ir plaza-<region>`, `--ir capital-<region>` y `--ir aldea-<region>` (con `--dron 40 --camara 0.85`, desde arriba).

El mundo en seco (v0.10.1):
- **Nada en el agua:** ningún pueblo, tribu, estructura o guarida queda sobre un lago o dentro de él (ni sobre un río, el canal o el mar), mirando toda su huella: la capital con su muralla, la aldea con sus casas, el corro de la tribu.
- **Ni sobre el glaciar:** los pueblos y las tribus quedan por debajo de la nieve de todo el año. Tash-Dag, la capital del altiplano, ya no está sobre el hielo.
- Lo que no cumplía se corre al lugar válido más cercano; el resto del mundo, sus nombres y las partidas guardadas quedan igual.
- **Para Cline:** `.clinerules` explica cómo trabajar sin romper la compilación: ramas desde el `main` al día, traer `main` y compilar de cero antes de subir, C11 que compile en Linux, Windows y Android, los archivos nuevos en `CMakeLists.txt`, sin bibliotecas nuevas y con el CI en verde antes de fusionar.

La muralla, las ruinas y las obras con el kit (v0.10.2):
- **La muralla de las capitales**, al estilo de su región: el terraplén con la empalizada en la estepa, el *murus gallicus* en el bosque, piedra con contrafuertes en el altiplano, piedra seca y turba en los fiordos, adobe sobre zócalo en el desierto, con sus torres.
- **La puerta acodada:** delante de cada puerta, un antemuro cerrado de un costado. Se entra por la boca, a lo largo de la muralla, y se dobla hacia la puerta, bajo el adarve. El antemuro también corta el paso y las flechas; los enemigos y la guarnición lo rodean por el camino más corto.
- **Las ruinas:** la fortaleza derruida (con la muralla de su región) y la ciudad enterrada del desierto salen del kit: lo alto cae primero, lo caído se amontona al pie y las cubre el pasto, el musgo o la arena.
- **Las obras de la tribu** sin modelo se ven como son, a su medida: el refugio, la empalizada, el muro de piedra seca, los hornos, la atalaya, el corral, el taller del herrero, la tienda y la choza de fieltro, las casas, y lo que queda de ellas (escombros, cenizas, la yurta quemada).

Pruebas: `--edificios` con muralla, torre, puerta, fortaleza, enterrada, refugio, empalizada, muro, horno, horno_fundicion, atalaya, corral, taller, tienda, escombros o cenizas; `--ver <id>` (una obra de cerca); `--asedio puerta` y `--asedio salida`.

Una sola rama y más vida (v0.10.3):
- **Las tres ramas, en una:** `main` tiene todo. La rama que el Codespace había subido sobre la base vieja de Cline se unió sin perder su historia, y su cambio se pasó al código actual.
- **Más gente:** la capital arranca con 2500 a 3300 almas y la aldea con 300 a 450, con más tierra (4000 y 600); las casas y los campos crecen con ellas.
- **Más árboles:** en el bosque, los fiordos, las faldas del altiplano y junto al agua de la estepa; y el doble alrededor del campamento.
- **Más pasto:** el pasto, la stipa, las flores, los helechos y los juncos crecen más tupidos (hasta dos matas por m²), y en la PC se ven hasta 39 m (en Android, 18 m, para no perder cuadros).
- **El Codespace** se prepara solo (`.devcontainer/`): ver «En un Codespace», arriba.

Las casas y los campos por persona (v0.10.4 y v0.10.7):
- **Más casas y campos a la vista** con la misma gente: cada casa aloja 110 almas en la capital y 45 en la aldea (antes 150 y 70), y cada campo alimenta a 180 y 40 (antes 250 y 80). Los números están en `src/sim/city.h` (`CITY_MAX_ALMAS_*`).

El objetivo con Ctrl+Q y Ctrl+E (v0.10.5): en combate, `Ctrl+Q` pasa al enemigo anterior y `Ctrl+E` al siguiente, además de `Tab` y `Mayús+Tab` (desde la v0.12.0, `O` y `Mayús+O`). La v0.10.6 no cambió el juego (solo la documentación de la tubería de modelos de la v0.9.3).

Personajes con equipamiento, sin conectar (v0.10.8): `src/entities/` tiene la base de un sistema de personajes 3D con piezas de armadura en los huesos y texturas por material. Nada del juego lo usa todavía: espera los cuerpos riggeados y los modelos de cada pieza (ver `docs/ARQUITECTURA.md`).

Las texturas del protagonista, con el flujo del usuario (v0.31.1):
- **Las ocho mudas, pintadas de nuevo como la base que texturizó el usuario** (`arte/fuentes/protagonista_4`: su malla,
  pintada con Hunyuan3D-2.1 en Hugging Face desde su imagen), con menos resolución, como pide el mundo del juego:
  - **el albedo** (`tools/modelos/hunyuan_albedo.py`): el mismo pintor, ahora en la CPU de este entorno. Da el color de
    cada material sin la luz de la foto y de todos los lados a la vez. En la malla del usuario y desde su imagen queda a
    6 o 7 (CIELAB) de su textura en cada vista: la piel a 2, el pelo a 1. Las cuatro mudas con hoja de vistas copian de
    ella la espalda, y las cuatro cabezas que usa el juego se pintan además de cerca. El metal lleva parte de la luz de
    su imagen: su albedo es claro, y sin reflejos un casco de hierro se veía de yeso;
  - **la textura del juego** (`textura_de_albedo`): 256 px en bloques de 3 × 3 texeles y 24 colores por muda, 9 para la
    cabeza. Todo sale del albedo; en la v0.31.0, de cuatro fuentes (la foto de frente, la espalda de la hoja, otra
    pintada y los vecinos de cada texel) que no eran del mismo color. La base queda en cada zona a entre 2 y 7 de la
    textura del usuario. La piel de todas las mudas es la de la base: así casan las piezas en el cuello, la cintura y la
    rodilla.
- **Arreglado: las dos caras de la muda de hierro.** En la v0.31.0, su torso con otra cabeza (un gorro, o ninguno) dejaba
  ver media cara de más, y su casco sobre otro torso quedaba hundido: las hombreras y la piel de los hombros agrandaban
  el esqueleto un 9 %, y el corte del cuello caía en los ojos. La escala sale ahora de la altura del mentón
  (`escala_por_menton`), y los ocho quedan a menos de 2 cm.
- **El paso a paso,** para texturizar cualquier malla así, en la skill `modelos` («Texturizar una malla»).

El protagonista en ocho mudas, las mallas más livianas, el remate sin salto y la sombra de adentro de las yurtas (v0.31.0):
- **Ocho mudas del protagonista, de las seis mallas y las 21 imágenes nuevas del usuario** (`arte/fuentes/protagonista_3`,
  con su procedencia en `protagonista_3.json`), pintadas con Hunyuan3D-2 Paint desde su imagen de frente y armadas por
  `tools/modelos/protagonista.py` con el esqueleto de la base, cortadas en cabeza, torso, piernas y pies:
  - **mejoradas:** la de cuero, ahora la coraza de cuero sobre la túnica de mangas cortas con la cabeza del gorro de piel
    (de la malla del torso desnudo: el GLB lleva una textura por malla); la de hierro, la malla nueva con el cuello de
    piel, las hombreras, el casco con penacho y las grebas; la base y la acolchada, con la espalda de sus hojas de
    vistas nuevas;
  - **nuevas:** el torso desnudo con los brazales (`protagonista_desnudo`), el peto de bronce sin mangas
    (`protagonista_bronce`), la coraza de cuero sola (`protagonista_coraza`) y las láminas de hierro con hombreras sobre el
    abrigo acolchado (`protagonista_laminas`).
- **El juego elige cada pieza por combinación** (`src/sim/mudas.c`): la coraza de cuero sin nada en el torso es la coraza
  sola, con los brazos al aire, y sobre la túnica, la de cuero; el peto de fieltro sin ropa en el torso, el de bronce sin
  mangas; las escamas de hierro sobre el deel de invierno, las láminas sobre el abrigo acolchado; los brazales sin nada en
  el torso, el torso desnudo con sus brazales (bajo la ropa o una coraza no se ven). Así salen las combinaciones de las
  imágenes del usuario: la coraza con el gorro de piel y el taparrabos, la coraza sola, la coraza sobre la túnica, el gorro
  de piel con los brazales y el taparrabos, y las láminas con el gorro puntiagudo.
- **Las espaldas, de las cuatro hojas de vistas** (frente, tres cuartos, perfil, tres cuartos de atrás y espaldas): cada
  malla toma la de su muda o la de la muda que más se le parece, solo en lo que tienen en común (la coraza sola, la
  coraza sobre el cinturón, sin la falda de la túnica). Los brazos de las mallas nuevas, abiertos, se bajan como los de la
  hoja antes de proyectarla: el calce de la silueta sube de 0,46-0,63 a 0,83-0,85 (`brazos_como`, y `v0_espalda` y `v0_frente` en
  `tools/modelos/personajes.py`, que sigue igual para la gente). La figura que corta el borde de su franja se completa
  espejada; la de la acolchada, que la imagen corta, va a la escala de su alto y sin los brazos.
- **Pintado al estilo del juego** (`estilo_juego`): de cerca, el protagonista se veía como una foto sobre el mundo de
  píxeles. Su textura de 256 px va ahora de a bloques de 4 × 4 texeles (como una de 64 px), con 16 colores por muda, sin
  casi nada de la luz del render (se va por carta y por capa de color: el pelo negro y la franja pintada sobre los ojos
  quedan), sin el ruido de la foto (Kuwahara) y un 20 % más clara; la piel del torso desnudo y la del peto de bronce, la
  de la base.
- **Pendiente:** la túnica sola (las imágenes de la túnica con botas o descalzo): no hay malla de ella, y con la túnica se ve
  la coraza encima. Y los brazales bajo la ropa no se ven.
- **124 mallas recientes, optimizadas** con `tools/modelos/optimizar.py` (meshoptimizer): de 404 573 a 322 444
  triángulos (un 20 % menos) y de 505 218 a 364 721 vértices (un 28 % menos), y se ven igual:
  - **la gente** (63 de las 68 personas): solo se quitan vértices, con el error acotado en 4 mm; la cara, las manos y
    la ropa quedan como estaban;
  - **42 de lo quieto de `lowres`** (las murallas, los puentes, las naves, los naufragios, las casas, el armero, el
    granero, el cuartel de adobe y el muro del adarve de las tierras quemadas): se simplifica por posición, con el
    error en el 0,15 % de su tamaño (nunca más de 2 cm), y se vuelve a hornear como en `lowres` (la misma textura y la
    luz del sol). Cada vuelta mide de verdad cuánto se corrió la superficie y deja fijo lo que se corría de más: así
    queda el pico del muro de piedra, que meshoptimizer se comía;
  - **19 que no bajan al simplificar** (las armas y los escudos nuevos, la fogata, el torreón redondo, los palacios,
    el templo del fuego, la cabaña y diez ruinas de las tierras quemadas): soldadas (los vértices repetidos en uno,
    con índices) y ordenadas para la caché, sin perder nada.
- **Lo que no se toca:** lo que no gana al menos un 8 %, el protagonista, los cuerpos de clase, y los brutos, el
  esqueleto y los animales, que llevan la luz horneada cara por cara: el juego se la saca así (`model_light.c`), y con
  índices usaría la del vértice.
- **Más rápido donde hay murallas y gente** (OpenGL por software, `--perf`, el promedio de dos medidas): la plaza de la
  estepa, de 46,0 a 38,8 ms por cuadro (los lugares, de 25,2 a 19,3); la capital, de 48,0 a 43,0; el muelle, de 29,6 a
  26,1; la tribu, de 40,1 a 37,0. En las ocho escenas medidas, un 7 % menos.
- **Los `.inc` que se miden de las mallas,** rehechos con su script (`murallas.py`, `naves.py`, `puentes.py` y
  `quemadas.py`): las medidas se corren de 1 a 6 cm (el adarve de las murallas, el tablero del arco, las bancadas de
  las naves y el alcance de las ruinas).
- **El remate, sin salto:** el que muere en el suelo (rematado con H, derribado o el legendario que prefiere morir) ya
  no se levanta para volver a caer con el clip de morir, que dura 4,5 s y arranca de pie. Queda tendido: morir empieza
  en su último cuadro, fundido en 0,2 s desde la pose de abatido (`anim_switch_start`, `src/sim/anim_index.c`; lo usa
  el cambio de clip de `src/world/props.c`).
- **Adentro de las yurtas y la tienda, a la sombra:** por la puerta abierta y por el hueco bajo la pared (hasta 19 cm)
  ya no se ve el suelo claro de afuera. Cada una lleva un piso oscuro a ras del suelo (`src/sim/recinto.c`):
  - **un círculo** de 24 lados con el borde unos centímetros adentro de la pared, medida con rayos desde el centro:
    2 m en la yurta común, 3,05 m en la del jefe y 1,25 m en la tienda;
  - **pegado al suelo en cualquier pendiente:** copia los triángulos del suelo como se dibuja (la grilla del terreno,
    de 2 m, o la de la loma del título), partidos por la misma diagonal y recortados por el círculo, y se levanta
    4 cm más 4 mm cada 10 m de distancia, como la calzada de las ciudades. Ni flota ni se entierra;
  - **se arma una vez** por yurta y se guarda (96 lugares; lo que se deja de ver se rehace al volver), y se dibuja
    hasta 70 m: en el campamento del comienzo, las aldeas y ciudades de la estepa, la pantalla de inicio y la galería;
  - **las casas, los salones y los cuarteles** tienen la puerta pintada y no lo necesitan, y las yurtas de vóxeles de
    las tribus ya traen lo oscuro de adentro. Un recinto nuevo con abertura va en la tabla de `src/sim/recinto.c`.

Pruebas: en `tools/modelos/test_modelos.py`, `test_optimizar` y `test_protagonista_brazos` (y `test_protagonista_hoja` y
`test_protagonista_mudas`, para las hojas nuevas y las ocho mudas); en `tests/test_main.c`, `test_morir_desde_el_suelo`,
`test_recinto_piso` y `test_mudas_combinaciones`.

Los modelos del campamento y la pantalla de inicio (v0.30.0):
- **La pantalla de inicio, nueva** (`src/game/title_scene.c`): de fondo, el video del usuario (la estepa que arde junto
  al río) a 320 x 180 y 12 cuadros por segundo, con la trama ordenada del estilo del juego y la vuelta sin salto
  (`assets/ui/fondo_titulo.gif`); adelante, quieta, como en la imagen de referencia del usuario, la cima de una loma
  vista desde ella, con el paisaje abajo y a lo lejos: la yurta grande a la derecha; delante, el armero con la aljaba,
  dos lanzas, dos arcos y el escudo del umbo, y la fogata apagada; en el borde, un caballo negro ensillado, de perfil,
  que mira el río; piedras, matas en flor y arbustos. Arriba, el logo en 3D, que se mece despacio
  (`tools/modelos/titulo.py`), y los botones, al pie. Sin el video, el título de siempre.
- **Las yurtas, la tienda y la kibitka del usuario** (`arte/fuentes/campamento`), pintadas desde sus imágenes y traídas
  con `tools/modelos/campamento.py`: la yurta común (la del campamento, las tribus y las ciudades de la estepa; antes,
  la de Kiln), la del jefe con sus estandartes (nueva), la tienda de cueros (la tienda ligera) y la kibitka (la
  carreta-casa de las ciudades de la estepa, a 3 x 3,5 x 5 m).
- **La fogata del usuario:** el corro de piedras con los leños, en el campamento, las ciudades, las tribus, las
  leyendas y las cuevas, con sus llamas y su humo (`hearth_set_base`); la fogata que se coloca, con su llama.
- **El armero** (`estructura.campamento.armero`, nuevo): dos caballetes en A unidos por un travesaño con muescas.
- **El color de las pintadas:** Hunyuan3D-2 Paint las deja de 1,2 a 1,6 veces más oscuras que su imagen; cada canal se
  lleva al de la imagen (`campamento.ganancia`). Y `lowres --cascara`: en una malla con grosor, cada texel se hornea
  con lo que mira para su lado, y la cara de adentro de la pared de fieltro ya no mancha la de afuera.
- **La nieve del techo** de las yurtas del campamento, a la medida de la nueva.

Pruebas: en `tools/modelos/test_modelos.py`, `test_hornear_cascara`, `test_campamento` y `test_titulo`.

La gente con su cuerpo y los guerreros legendarios (v0.29.0):
- **La gente de las tribus:** alrededor de su fogón, dos que conversan, un guardia que hace la ronda mirando afuera y dos
  niños, con las mallas de la gente en lugar de las cápsulas (`ct_draw_camp_folk`).
- **Los presos de las cuevas:** de rodillas en su celda, con las cadenas a las manos (`draw_prisoner`, el clip `abatido`).
- **El carro de guerra:** el auriga y el arquero, de pie en la caja, como la gente de su reino.
- **Los niños a su escala:** a `GENTE_NINO_ESCALA` (`props_set_scale`), con las mallas generales o las de su región:
  dos en la plaza de cada ciudad y dos en cada tribu.
- **Los guerreros legendarios en el mundo** (`gente_leyendas`, `src/game/leyendas_game.c`): de 6 a 16 por mundo en seis
  semillas, cada uno con su fuego, en seco, fuera del desierto y lejos del campamento, de los pueblos y de las tribus,
  con piel de lobo (#60 a #63) o de oso (#64 a #67) y los colores de su imagen.
  - **El hostil** pelea al verte (`ENEMY_LEGEND`: más vida y más golpe que un infante pesado, y no huye).
  - **El neutral** ronda su fuego sin hacerle caso a nadie (`EN_CALM`) y pelea si lo atacan; la escolta y los guardias
    no lo atacan antes.
  - **El amigo** espera junto a su fuego; con Enter le ofreces un lugar en la tribu.
  - **Vencido (abatido),** F le ofrece sumarse: el que prefiere morir muere y deja su botín y la piel de su fiera; el
    otro se suma como gran guerrero, con nombre de hombre, el sobrenombre de su piel (Piel de Lobo, Piel de Oso) y su
    malla, a pie y a caballo (`gente_leyenda_campeon`, `Champion.persona`).
  - **Lo hecho con cada uno** queda en la partida (`GameActions.leyendas`): no vuelve, ni su fuego.
- **Para mirarlos:** `--ir tribu-cerca`, `--ir leyenda[-hostil|-neutral|-amigo|-<n>][-cerca]`, `--hablar leyenda` y
  `--leyenda-vencida <cuadro>` ([GUIA_IA.md](docs/GUIA_IA.md), sección 7).

- **El protagonista, mejorado** (lo que empezó Freebuff en el PR #234 con las referencias nuevas del usuario: la base y
  la muda de cuero, con el pantalón a la vista): la base y la de cuero llevan su pintada de Hunyuan3D-2 Paint, y la
  espalda de las cuatro mudas sale de la hoja de vistas del usuario (`arte/fuentes/protagonista_2/imagenes/
  hoja_vistas.webp`), con el color calibrado contra el frente; antes era la imagen de frente espejada. Lo que cuelga de
  la cintura se reparte entre la cadera y los dos muslos solo entre las piernas y sobre la rodilla
  (`protagonista.faldones`): el muslo, el pantalón, los gemelos y los talones ya no se estiran en puntas al patear,
  correr o montar.

Pruebas: `test_gente_leyendas_mundo`, nueva (la lista de cuatro mundos, sus reglas, el enemigo nuevo y el gran guerrero
de cada legendario); en `tools/modelos/test_modelos.py`, `test_protagonista_faldon` y `test_protagonista_hoja`.

El protagonista por piezas (v0.28.0):
- **El protagonista nuevo:** las cuatro mallas y las cuatro imágenes que pasó el usuario (`arte/fuentes/protagonista`),
  pintadas desde su imagen y armadas con un solo esqueleto: la base (el taparrabos, descalzo, con el moño y la franja
  negra pintada sobre los ojos) y las mudas de cuero, acolchada y de hierro (`tools/modelos/protagonista.py`).
- **Por piezas:** cada muda se corta en la cabeza, el torso, las piernas y los pies, a la misma altura en las cuatro y
  con los bordes tapados, así que cualquier pieza calza con cualquier otra: 256 combinaciones
  (`protagonista.py ficha` las dibuja).
- **Se ve lo que lleva puesto:** cada pieza sale de la muda de lo que lleva el jugador (`src/sim/mudas.c`), con la
  armadura antes que la ropa:
  - la cabeza: el casco de escamas de hierro (la de hierro), el gorro de piel (la de cuero) y el gorro puntiagudo (la
    acolchada). Los demás cascos van sobre la cabeza de la base, sin el moño, calzados en la cabeza nueva;
  - el torso: las corazas de cuero, de fieltro y de escamas de hierro; el deel y las túnicas visten también las piernas;
  - las piernas: los faldares de cuero, de fieltro y de escamas de hierro;
  - los pies: las botas y las grebas (las grebas, antes que las botas), y las botas de piel y de fieltro.

  La coraza del culto va aparte, sobre el cuerpo.
- **Solo el jugador:** la tropa y la gente siguen con sus 68 personas.
- **A caballo:** se sienta en la silla con la misma holgura de antes (`jinete.HOLGURA`).
- **Para mirarlo:** `--desnudo` y `--puesto <id>` ([GUIA_IA.md](docs/GUIA_IA.md), sección 7).

Pruebas: `test_mudas_por_lo_puesto`, nueva; `test_protagonista_partir`, `test_protagonista_tapar`,
`test_protagonista_mudas`, `test_jinete_holgura` y `test_humanoide_no_pisa_al_protagonista` en
`tools/modelos/test_modelos.py`.

Los restos en las cuevas, las posturas de los caídos y el lingote de cobre (v0.27.1):
- **Las posturas de los caídos, de las referencias del usuario:** las ocho imágenes que pasó (`arte/fuentes/restos`) son
  ahora clips quietos del cuerpo común y del de la mujer, ya apoyados en el suelo (`tools/modelos/posturas.py`,
  `yacer_*`): seis tendidas (boca arriba con los brazos abiertos, con una rodilla levantada o con un brazo sobre la
  cabeza; boca abajo con los brazos abiertos o estirándose como quien se arrastraba; de costado, encogido) y dos
  sentadas contra algo (recostado, con las piernas estiradas, y encogido). La del que cae sobre un madero queda para más
  adelante.
- **Los esqueletos** yacen en las seis tendidas y en la del final de `morir` (`restos_postura`): en los naufragios, las
  ruinas, las cuevas y las tierras quemadas.
- **Los soldados caídos de las tierras quemadas** suman las seis tendidas a las ocho de antes, cada una tres veces más
  seguida: dos de cada tres caen en una de ellas (`quemada_postura`). Para verlos, `--ir quemada-<región>-caidos`.
- **Esqueletos en las cuevas:** de uno a tres en el suelo de las cuevas abandonadas, el primero junto a lo que se derrumbó
  bajo el agujero de la bóveda (quien cayó por él), y a veces el de un cazador en las guaridas de las fieras
  (`CDEC_SKELETON`, al final del decorado: lo de antes no se mueve). En la mitad de las abandonadas, uno más, sentado
  contra la pared de una sala con las piernas estiradas (`CDEC_SKELETON_SEATED`).
- **El preso que murió en su celda:** en las celdas vacías (seis de cada diez en las abandonadas, tres de cada diez en
  las habitadas), sentado y encogido contra el muro, detrás de los barrotes (`cave_cell_remains`,
  `ng_draw_esqueleto_sentado`).
- **El lingote de cobre** (`utileria.material.lingote_cobre`): se funde en el horno de bronce con dos de mineral y uno de
  carbón (`CRAFT_SMELT_COPPER`), vale 11 (el mineral, 4) y es la carga de los pecios, en lugar del mineral.
- **La veta en el mapa:** al encontrar una veta de hierro, su marca quedaba sin poner si ya había otra marca cualquiera
  en el mapa (`forge_update` pasaba la hora como radio). Ya se pone, salvo que haya otra a menos de 60 m.
- **La hierba tapa los restos, a propósito:** en verano, el pasto alto esconde a veces a los esqueletos tendidos; en
  invierno se los ve de lejos (`docs/MUNDO.md`, «Los naufragios»).

Pruebas: `test_lingote_cobre`, `test_cuevas_esqueletos`, `test_cuevas_esqueleto_sentado` y `test_posturas_caidos`, nuevas;
`test_posturas` en `tools/modelos/test_modelos.py`.

Los naufragios y los restos (v0.27.0):
- **Los naufragios:** de 16 a 18 por mundo, varados en la orilla del mar, del canal del bosque y de los lagos y ríos que
  desaguan en ellos (`world_river_open`, `world_lake_open`), en seco con el agua alta, lejos de la gente y entre sí
  (`place_wrecks`). Son las cuatro mallas del usuario, pintadas desde su imagen: el casco partido, un tramo de casco, el
  pecio con su carga y la pila de ánforas, apoyadas en la pendiente de la orilla (`src/game/naufragios_game.c`).
- **Sus muertos:** el esqueleto con armadura del usuario, riggeado con el esqueleto del cuerpo común
  (`tools/modelos/brutos.py`) y tendido con las posturas de los caídos: de 0 a 3 junto a cada naufragio, del lado de la
  tierra; a veces, el del usuario sobre las tablas de la nave.
- **Su botín:** al verlo queda en el mapa, y F lo registra una vez (`GameActions.naufragios`, en la partida): plata (más
  en el mar), el cobre de la carga, perlas, coral o ámbar, joyas de bronce, plata u oro y, a veces, el casco y el sable de
  bronce de un muerto (`naufragio_botin`).
- **Los restos en otros lugares:** esqueletos en la fortaleza derruida, la ciudad enterrada, el kurgan y el asentamiento
  antiguo, sin nada encima (`restos_en_sitio`), y uno de cada cuatro caídos de las tierras quemadas.
- **El equipo nuevo del usuario:** el escudo de mimbre (el de los nómadas), el pavés (el de los soldados del imperio) y
  la guja, pintados desde sus imágenes (`tools/modelos/patron.py`).

Pruebas: `test_naufragios_mundo`, `test_naufragios_restos_botin` y `test_restos_ruinas`, nuevas.

Lo de Freebuff, revisado (v0.26.0):
- **Las llamas en gota:** las antorchas, las lámparas, la punta de las flechas encendidas, las puertas que arden y las
  fogatas dejan las esferas y los conos: lenguas en gota por capas, de la roja de fuera al corazón casi blanco, que
  tiemblan y se doblan con el viento (`hearth_draw_flame`; PR #226 de Freebuff). No cuestan más: con `--perf` en
  `--incendio`, el dibujo pasa de 30,7 a 28,4 ms.
- **Las cuevas, más hondas y enrevesadas:** cada pasillo lo cava un caminante al azar que va hacia su destino; los
  pasillos tienen 3,8 m de alto (antes 2,8), las salas 12 (antes 9) y la Cisterna baja de 26 a 36 m (antes de 18 a 26;
  `build_walker`, PR #224).
- **La lámina de los ríos:** donde el río pasa a ras del suelo (un banco de grava del trenzado), una cara fina de agua
  lo continúa (`world_river_film`, PR #223).
- **Los cánidos:** el lobo, el perro asilvestrado, el coyote y la hiena cargan en zigzag, saltan desde 4,6 m y se
  agarran: muerden cada 0,65 s hasta que mueren o caes; `K` cubre (el mordisco queda en el 35 %) y, con `K`, `H` los
  apuñala. Escoltan al comandante enemigo más cercano, rondan el mundo en manada y, con ventisca o tormenta, los animales
  se guarecen en cuevas, bajo rocas y árboles; los de la tribu duermen de día junto a su cuenco (PR #227).
- **Lo que arregló la revisión:** la escena de la entrada a la cueva se salta (Esc, Enter, F, un clic o un toque) y
  encuadra la boca entera; la flotación mide lo hundido en cada subpaso; el cánido que escolta no ataca a los otros
  enemigos; nadie se agarra a un jinete (lo muerden al paso, y sueltan al que monta); el peligro despierta al que duerme
  junto a su cuenco; y no se entra a una cueva con un animal agarrado.

Pruebas: `test_cave_cine_skip` y `test_animals_canid_escort_rider_wake`, nuevas; de Freebuff, `test_river_film`,
`test_cave_walker`, `test_animals_canid_grapple`, `test_animals_canid_sleep_escort_howl` y
`test_animals_pack_roam_and_shelter`.

Las texturas de la gente y los brutos (v0.25.0):
- **La gente, sin manchas:** las 68 personas, rearmadas sin volver a pintarlas. Lo que no se ve de frente sale de su
  pintada, cada texel de su propio triángulo: antes, del triángulo más cercano, que podía ser la cara de adentro del
  manto, y las espaldas claras salían a manchas pardas (de #22 a #24). Las manos llevan el tono de la piel de la cara.
- **La piel, solo donde va:** la cara, el cuello y las manos, y el pecho y los brazos de los que los llevan al aire (#60,
  #64, #66 y #67). El velo de #27, la túnica de #56 y la camisa de #68, del tono de la cara, ya no se tiñen como piel.
- **Los brutos, con textura:** los seis, con una de 256 px como la de la gente (antes, un color plano por cara), con la
  luz de su imagen (la pintada salía un 20 a 25 % más oscura) y sin el humo rosado de los hombros del de púas. El de
  bronce vuelve a su alto de 2,68 m: cada vez que se rearmaba quedaba más bajo.
- **La ficha de las 80 figuras:** las personas, los brutos, los caídos, los cuerpos base y el protagonista, de frente,
  de lado y de espaldas, antes y después, para revisar las texturas.
- **Con ella, lo de Freebuff después de la v0.24.0:**
  - la física del agua (PR #222; ver [AGUA.md](docs/AGUA.md), «La física del agua»): la corriente de los ríos arrastra
    aguas abajo a quien vadea o nada (hasta 1,4 m/s), la misma que mueve la textura del agua; las naves flotan con
    cuatro marcas y se mecen, cabecean y se escoran con las olas; la cortina de las cascadas llega al agua que las
    recibe, sin rendijas;
  - la escena de la entrada a la cueva (PR #225): al explorar una boca, el jugador desenfunda la espada, enciende la
    antorcha y se acerca con cautela, de costado, hasta que el negro da paso a la cueva.

Pruebas: `test_personajes_tela_delgada`, `test_personajes_gemelas`, `test_personajes_piel_de_manos`,
`test_rigs_escribir_textura`, `test_brutos_quitar_humo` y `test_brutos_hornear`, nuevas, en
`tools/modelos/test_modelos.py`; de Freebuff, `test_water_current`, `test_buoyancy_equilibrium`,
`test_waterfall_no_gap` y `test_cave_cine_entry`, en `sim_tests`, y `--ir boca-abandonada --explorar`.

El agua estilizada (v0.24.0):
- **La hondura tiñe el agua:** clara y transparente junto a la orilla, con el lecho a la vista, y teal oscuro y opaca
  en lo hondo; el mar conserva su color por hondura (`sea_tint`).
- **Las caústicas:** dos capas cruzan despacio sobre el lecho en lo bajo, en ríos, lagos y mar; el hielo las apaga.
- **Las cascadas, con su espuma:** la cortina es azul y traslúcida, con jirones verticales de espuma en dos capas que
  bajan más rápido cuanto más alta es la caída; en la cresta, una banda de espuma en la cortina y un óvalo de espuma
  sobre el agua antes del borde; al pie, una banda corta, un óvalo de espuma texturada sobre el agua y anillos blancos
  anchos que se abren aguas abajo. La cascada helada sigue quieta, sin espuma ni anillos.
- **Lo de siempre sigue:** la espuma de las orillas, las rocas, los rápidos y de quien está en el agua; el shader va
  en GLSL ES 100 en Android y tiene su respaldo sin shader (`--sin-shader`). Sin cambios en la simulación ni en las
  partidas guardadas.

Pruebas: `--ir meandro --trampa nado`, `--ir desborde`, `--ir mar --dron 6`, `--ir rapidos`, `--ir cascada-pie`
(semilla 522315, 38,1 m de caída) y `--sin-shader`.

Las armas de la gente (v0.23.0):
- **Las armas a la vista:** los enemigos y los de la tribu llevan sus armas y sus escudos con sus modelos. En paz,
  guardados (el arma al cinto o, la larga, cruzada a la espalda; el escudo y el arco, a la espalda); al pelear, el arma
  en la mano y el escudo embrazado. La tribu, según su oficio: los grandes guerreros, la guja; los soldados, el sable o
  la lanza con escudo; la guardia, la lanza con escudo; el lugarteniente, la espada larga con escudo; los cazadores,
  los exploradores y los constructores, el hacha; el herrero, la maza; el pastor, la lanza; los demás, la daga. Lo que
  todavía no tiene modelo (el escudo de mimbre, el pavés, la guja) se ve como su pariente (el de cuero, el de láminas,
  la alabarda), también en las manos del jugador.
- **La parada perfecta:** en los últimos 75 ms antes del golpe (el rombo, blanco y más grande), la parada además
  desarma: el arma del rival sale despedida y, pasado el tambaleo, va a recogerla o pelea a puño.
- **Los rivales también paran:** los soldados, la infantería pesada, los bandidos, el culto y, poco, los arqueros paran
  a veces tu golpe y te dejan abierto; si lo paran muy bien, se te cae el arma, que queda a tus pies hasta que la
  recojas con F. La escolta y los enemigos se paran y se desarman entre ellos igual.
- **Los brutos, armados:** con la espada larga, el hacha, la maza o la alabarda, a dos manos y a ×1,6 de su tamaño;
  cortan (la maza golpea), y la parada no les hace nada: su golpe entra y quedas expuesto.
- **Las armas tiradas:** se ven tendidas en el suelo, y F levanta también las largas: la lanza, la guja y la alabarda
  van atadas a la mochila o a las alforjas, y la pica y la lanza pesada, en brazos.

Pruebas: `--armas pelea|bruto|suelo|perfecta|lanza|desarmado`; `test_parada_calidad`, `test_paradas_npc`,
`test_armas_gente` y `test_armas_largas`, nuevas, en `sim_tests`.

Las monturas y los corrales (v0.22.0):
- **Las monturas, con sus modelos:** en los corrales de las capitales (tres) y de las aldeas (dos), atadas en los
  campamentos de las tribus, en las caravanas (los camellos cargados y los caballos de la escolta, con sus jinetes), en
  los carros de guerra y bajo los de la tribu que parten a caballo. Cada lugar, con las razas de su región: el caballo
  estepario (tres pelajes), el de guerra, el camello bactriano, el dromedario, la mula y el burro.
- **Comprarlas:** la opción «Monturas» del diálogo, en los campamentos de las tribus, las aldeas, las capitales, los
  caravasares y las caravanas: de 1 a 4 por día, por plata, según la región (el caballo, barato en la estepa; el
  camello, en el desierto). Llegan mansas y ensilladas, y te siguen.
- **Los corrales del campamento:** con F en la tranquera, las monturas y el ganado que te siguen entran (hasta 12); con
  F otra vez, o Mayús+F, salen. Adentro pastan, beben del bebedero, no se alejan y los depredadores no los cazan. La
  cerca choca y la tranquera se cruza.
- **Un arreglo:** el animal domado con el lazo o con carne tiene su casa en el campamento más cercano (antes, siempre
  en el inicial).
- **Lo del PR #218 (de Freebuff):** las tierras quemadas más densas (el doble de grietas, hasta 56 focos y 56 ruinas,
  con aldeas y campamentos derruidos; hasta 256 árboles retorcidos y más troncos caídos) y los soldados caídos, con las
  mallas de los guerreros de la gente en ocho posturas quietas.

Pruebas: `--ir corral` y `--ir corral-<región>`, `--comerciar caravana`, `--comerciar monturas` y
`--comerciar montura-comprada`, y `--corral`; `test_monturas_razas`, `test_monturas_mercado`, `test_corrales_cerca` y
`test_corrales_encierro`, nuevas, en `sim_tests`.

Las tierras quemadas (v0.21.0), el bioma nuevo, con los modelos del usuario:
- **Una por región:** un campo de batalla que arde para siempre. La tierra negra y la ceniza, que guarda brasas que
  titilan, con sus pedregales y sus senderos de tierra pisada; grietas de lava que brillan de noche, y la fortaleza
  derruida de su cultura ardiendo en el medio. Alrededor, las ruinas del usuario (la puerta y los tramos de la muralla de
  afuera, el torreón, el pueblo quemado y sus torres) y sus campos de lanzas y de muertos.
- **El borde, a manchones,** como en las vistas del usuario: lenguas negras que entran en lo sano, manchas sueltas e
  islas sin quemar, con la orla del pasto seco y la tierra tostada.
- **Nada verde:** el pasto, seco o quemado; adentro, solo los cinco árboles retorcidos del usuario, tantos como lo
  boscosa que es la región; en lo chamuscado, los árboles del terreno, secos.
- **El fuego eterno:** focos que no se apagan, también en el frente que arde; chispas que saltan del suelo, ceniza
  encendida que cae del cielo y el humo, que deja su velo.
- **Pisar las brasas quema:** el jugador se desmaya antes de morir y despierta al borde; los de la tribu pueden morir.
- **Los brutos:** gigantes muertos y poseídos de 2,7 m (los seis del usuario, con el esqueleto y los clips del cuerpo
  gigante) que rondan cada mancha, persiguen a quien entra y nunca salen de lo quemado. Mucha vida, golpes lentos y
  pesados; su rabia los levanta otra vez.
- **Los caídos y lo tirado:** los muertos del usuario, de la sangre fresca a lo carbonizado, lanzas clavadas en todos
  los ángulos, escudos, espadas, carretas rotas, estandartes y los troncos caídos del incendio, con sus brasas.
- **Los animales** rodean las tierras quemadas; los carroñeros (el lobo, el perro salvaje, la hiena y el coyote), con
  hambre, entran a comer de los caídos.
- **Lo del PR #216:** las murallas en las laderas (rampas, escalonadas y quiebres, con el adarve que sube), las capitales
  y los fuertes en el lugar más llano, la arquitectura alisada (lo rugoso, en la textura) y los modelos de las ciudades
  del usuario (las torres y el torreón de los fiordos, las terrazas de la estepa seca, las casas, los palacios, el
  granero, el templo y el cuartel).

Pruebas: `--ir quemada-<región>` (y `-cerca`, `-bruto`, `-ruina-<n>`); `test_quemadas`, `test_quemadas_quema`,
`test_quemadas_brutos`, `test_quemadas_ruinas`, `test_quemadas_fauna`, `test_quemadas_borde`, `test_quemadas_arboles`,
`test_quemadas_pasto`, `test_quemadas_senderos` y `test_quemadas_frente`, nuevas, en `sim_tests`.

Las ciudades por dentro y por fuera (v0.20.1):
- **La gente de las ciudades, con los modelos de personajes:** la de la plaza (unos charlan en ronda y otros van y
  vienen), el escriba del palacio, los labradores de los campos y la guardia del palacio, de las puertas, del adarve y
  de los fuertes, cada uno con su persona, sus colores y lo que hace; la guardia, con la lanza en la mano.
- **Los campos, rehechos:** la tierra arada en lomos y surcos que siguen el suelo, con el cultivo de cada región (mijo,
  trigo, cebada o lino) que brota, espiga, madura y se siega, con sus gavillas en tresnales; arrasados, negros. Cada uno
  con la linde de su región (la pirca, la cerca de varas o la acequia), algún espantapájaros y sin pasto silvestre
  adentro.
- **La capital de los fiordos, en la costa:** en un promontorio entre dos fiordos, con el mar alrededor, como su vista,
  y una calzada de piedra desde su puerta.
- **La lista de los modelos que faltan** para las ciudades, cada uno con su prompt para generar su imagen:
  `docs/MODELOS_CIUDADES.md`.

Pruebas: `--ir campos-<región>`, `--ir capital-fiordos` y `test_capital_fiordos_costa`, nueva, en `sim_tests`.

Las ciudadelas del mundo (v0.20.0), con las seis vistas aéreas de ciudadelas del usuario como referencia:
- **Cada capital, la de su cultura:** en la estepa, el anillo de madera de doce torres con su foso, las yurtas (el
  modelo) en anillos y el fogón de la plaza; en el bosque, la empalizada ovalada de troncos a lo largo de la ladera,
  con su foso y las casas sueltas; en el altiplano, la fortaleza de piedra alargada sobre lo alto, con un antemuro en
  cada punta; en los fiordos, el recinto de piedra con torres de piedra; en el desierto, el doble recinto de adobe, con
  el palacio en el de adentro y las casas, los barrios y los graneros entre los dos muros. Ninguna se mueve de lugar.
- **Las escaleras de cada cultura:** una en cada tramo de muro en la estepa; derechas hacia adentro en el bosque; en
  algunos tramos en el altiplano y los fiordos; junto a cada esquina en el desierto.
- **El asedio, con la muralla de cada capital:** las puertas, las escalas, la antorcha, la trepa, la guardia, la
  salida de la guarnición y el rodeo de los soldados siguen la forma de cada una.
- **Los fuertes, al estilo de su región:** el octógono de adobe de la estepa seca con la puerta entre dos torres, el
  óvalo de empalizada del bosque, los de piedra del altiplano y los fiordos y el cuadrado de adobe del desierto. Las
  fortalezas derruidas, lo mismo, roto.
- **De paso:** el templo del fuego queda en las aldeas; las rocas ya no caen dentro de los pueblos.
- **Las pruebas:** `test_ciudadelas`, nueva, y `test_murallas` y `test_murallas_fuertes` con los valores de cada
  cultura, en `sim_tests`.

Pruebas: `--ir ciudadela-<región>` y `--ir fuerte-<región>`, con `--dron 95 --camara 1.4`. Lo que falta (la torre
redonda, las casas y los salones de cada cultura, las terrazas y las tinajas) espera los modelos del usuario: ver
`docs/PLAN_CIUDADELAS.md`.

El bosque desde arriba (v0.19.1), con las seis vistas aéreas del usuario como referencia:
- **Rodales y claros:** el bosque deja de ser un sembrado parejo. Hay pinares tupidos, con el suelo de agujas a la
  sombra, y claros de pasto con flores, matas y árboles sueltos o en grupitos (más arces). Los claros grandes salen
  cada ~240 m, de bordes desparejos, y la vega de los ríos y la orilla de los lagos quedan abiertas.
- **Senderos de tierra:** una red que serpentea por los claros y se cruza, sin pasto encima; en invierno, marcados en
  la nieve.
- **El agua:** playas de cantos del lado de adentro de las curvas de los ríos, más cantos en las orillas, bloques
  alrededor de las pozas de las cascadas y, en invierno, el hielo de los lagos con nieve encima.
- **Las pruebas:** `test_bosque_claros`, `test_bosque_senderos` y `test_bosque_agua` en `sim_tests`.

Pruebas: `--ir claro`, `--ir sendero`, `--ir lago-bosque` y `--ir curva`, con `--dron 60` a `300` y `--camara 1.2`.

Las murallas de piezas, los fuertes y las fortalezas derruidas (v0.19.0):
- **Las murallas del usuario:** las de las cinco capitales se arman con las piezas de sus modelos, sin vóxeles: la
  empalizada sobre su talud en la estepa, el muro de piedra con las cabezas de las vigas en el bosque, el altiplano y
  los fiordos, y el de adobe en el desierto, con el portón de madera y piedra o el de adobe. Las torres: la de madera
  sobre su zócalo de piedra (estepa, bosque y fiordos), la de piedra (altiplano) y la de adobe (desierto).
- **Texturas más realistas:** cada pieza lleva su textura horneada de 256 px, con las hiladas de la piedra, las vetas
  de la madera y el revoque del adobe, sin dejar de ser de baja resolución.
- **El adarve se camina:** se sube por las escaleras de madera y se anda por arriba del muro, con parte de la guarnición
  de guardia. Las puertas tienen 3 m de hueco y sus hojas se abren en paz y se cierran en guerra.
- **Las torres se suben:** F en su puerta lleva a lo alto; F junto a la trampilla, abajo.
- **Fuertes con su guarnición:** dos en la estepa y uno en cada otra región, con cuatro torres, su portón, su escalera
  y guardias arriba y a la puerta. Las fortalezas derruidas son el mismo recinto, roto: muros hundidos e inclinados,
  muñones de torres y nada que se suba.
- **Las pruebas:** `test_murallas` y `test_murallas_fuertes` en `sim_tests`; `test_murallas`, `test_murallas_vano` y
  `test_convertir_textura` en `tools/modelos/test_modelos.py`.

Pruebas: `--ir muralla-<región>`, `--ir adarve-<región>`, `--ir torre-<región>`, `--ir fuerte` y `--ir fortaleza`.

La pila alta y los cimientos (v0.18.12):
- **La pila alta del usuario:** una pila de piedra más alta, con su viga de madera, pintada con el color de su imagen.
- **Las pilas no se apilan:** en cada junta de un puente va una sola pila, sin estirar: la de antes si llega al suelo
  (enterrada lo que sobra); si no, la alta, y si tampoco llega al fondo, debajo de ella los cimientos de piedra, uno
  sobre otro. El cimiento es una sección del fuste de la pila alta, derecha y con la planta de su zócalo, así la pila
  apoya pareja encima.
- **Los mismos puentes:** en 40 mundos de prueba salen los mismos 464 cruces que antes; solo cambian sus pilas.
- **Las pruebas:** `test_puentes_pilas` (y `test_puentes_largos`, que ahora exige que no haya pilas apiladas) en
  `sim_tests`, y `test_puentes_cimiento` en `tools/modelos/test_modelos.py`.

Pruebas: `--ir puente-pila` (de tres cuartos desde el río, frente a la junta más honda) y
`--ver estructura.puente.pila_alta` o `estructura.puente.cimiento`.

Los puertos y las naves mercantes (v0.18.11):
- **Las naves mercantes:** cada 3 días llega una a cada puerto de la costa, y cada 5 a cada muelle del mar, de los lagos
  y del canal (la de carga, más chica). Entra remando al alba, queda amarrada esa noche junto a la nave del lugar, con el
  mercader al timón, y se va a la mañana siguiente. Con el amarre helado, no viene.
- **El comercio en el puerto:** Enter junto al embarcadero o al muelle. El puerto vende siempre ámbar, perlas, coral y
  pieles; con la nave amarrada, también seda, especias, vino y oro (en un muelle, sin el oro).
- **Contratar marineros:** cada nave trae marineros que buscan con quién seguir, de 1 a 3 en un puerto (de 40 a 70 de
  plata) y de 0 a 1 en un muelle (de 30 a 50), a veces con un rasgo. El contratado se une a la tribu y va contigo; la
  partida recuerda lo contratado de cada visita.
- **Las pruebas:** `probar_mercantes` en `navega_tests` (las mercantes, su calendario y sus marineros) y
  `test_mercados_del_agua` en `sim_tests`.

Pruebas: `--ir mercante --dia 8` (con `--minuto 0.75`, llega; con `--minuto 7`, amarrada) y `--comerciar puerto`,
`marineros`, `contratar` o `muelle`.

Los puentes del usuario, los ríos más anchos y las naves en el hielo (v0.18.10):
- **Los puentes del usuario:** el puente completo (dos rampas de piedra y un arco de madera), el tramo recto y la pila,
  pintados con el color de sus imágenes. De ellos salen todos los puentes del mundo:
  - **sobre los ríos y los trenzados,** uno junto a cada pueblo que tenga uno a menos de 320 m: una rampa en cada
    orilla, tramos sobre pilas (apiladas si una no alcanza) y el arco en el medio, de 2,5 a 8 m sobre el agua;
  - **en el canal del bosque,** tres, que se cruzan hasta el pie del muro;
  - **sobre los arroyos,** en lugar del de OpenGameArt: el completo, estirado lo justo para cubrir el cauce, o en una
    quebrada las rampas arriba de cada orilla y un tramo entre ellas. En los ocho mundos de prueba, en 40 de 160
    pueblos (el de OpenGameArt iba en 38).
- **Se cruzan:** el jugador a pie y a caballo, la gente (la tropa, la escolta, los enemigos y los jinetes) y los
  animales van por el tablero; las barandas no dejan caerse por el costado, y la gente que va al otro lado de un río
  con puente sube por su rampa.
- **Los ríos y el canal más anchos:** los meandros y los tributarios, 1,5 veces más anchos lejos de los lugares; el
  canal del bosque, de 60 a 90 m. Los pueblos y los demás lugares quedan donde estaban.
- **Las naves en el hielo:** cuando el hielo cubre la costa, el lago, el río o el canal de su amarre, la nave queda
  varada y abandonada: encallada en el hielo, ladeada y sin remeros ni pescador. Con el deshielo vuelve a salir.
- **Las pruebas:** `test_puentes_largos`, `test_rios_anchos` y `test_puentes_arroyo` en `sim_tests`,
  `probar_varadas` en `navega_tests` y `test_puentes` en la tubería de modelos.

Pruebas: `--ir puente-largo`, `puente-tablero`, `puente-arco`, `puente-canal`, `puente-canal-tablero`, `puente-arroyo`
y `puente-arroyo-tablero`; las naves varadas, `--ir bote --dia 26`.

Las naves y sus remeros (v0.18.9):
- **Una nave por embarcadero, según el lugar:** la de escudos en los puertos de los pueblos, la larga en los muelles del
  mar y la de carga en los de los lagos y el canal: los modelos del usuario, pintados desde sus imágenes. Queda amarrada
  con el casco entero en el agua y, en un puerto, con la proa hacia afuera.
- **Los remeros:** van en dos filas, junto a la borda, y reman con el remo de pala casi de pie y la pala en el agua.
  - El pescador va al timón. En el destino saca la caña, y los remeros descansan con el remo en el agua.
  - De noche, la nave queda amarrada y vacía.
- **La nave flota en el agua de la estación:** con la crecida de primavera, o sobre el hielo.
- **La prueba:** `navega_tests` (213 comprobaciones) mira que las naves de los puertos y de los muelles del canal
  queden con el casco entero en el agua, y `test_modelos.py`, que el remo vaya casi de pie, por fuera de la borda.

Pruebas: `--ir bote` y `--ir bote-lado` (de atrás o de costado, donde esté la nave a esa hora).

Los botes y la gente que navega (v0.18.8):
- **Un bote en cada embarcadero:** en los sitios `SITE_HARBOR` de la costa y en los muelles de lagos, mar y canal, un bote
  flota junto a la punta del muelle. En el canal del bosque, cuatro muelles fijos repartidos en la orilla interior
  (`world_canal_piers`) se suman a los de los pueblos y las tribus.
- **Los pescadores:** de día salen en el bote a pescar y vuelven al anochecer. En el mar van al arrecife más cercano
  frente al amarre (fondo de 0,5 m a `FLORA_REEF_DEPTH`); en el lago y el canal, a lo hondo de su agua. El camino es
  por agua: el bote no cruza la tierra. De noche esperan en el muelle.
- **La prueba:** `navega_tests` (120 comprobaciones) recorre los embarcaderos del mar, un muelle de lago y los cuatro
  muelles del canal, y comprueba el bote, el camino, la pesca y la espera en el muelle.

Pruebas: `--ir embarcadero` y `--ir muelle`.

El choque de aceros, los golpes a caballo y la caída del jinete (v0.18.7):
- **El choque de aceros:** a pie, si los dos golpean a la vez (`H` cuando al golpe del rival le quedan 0,25 s o menos,
  la misma ventana del parry), las hojas se encuentran: un destello, chispas entre los dos y el tañido del acero.
  Nadie se hiere y el golpe del rival no cae; los dos rebotan, y el pesado se impone al ligero (el otro se tambalea,
  sin herida). En esa ventana, `J` gana y `H` empata. La tropa choca igual con quien va a por ella.
- **Los golpes a caballo, según el arma:** las piernas siguen en los estribos y del torso para arriba va el golpe: el
  tajo del sable o la espada, de costado; la estocada de la lanza; la lanza en ristre (`L`), horizontal a la cadera;
  la carga al galope con el sable en alto; la lanza ligera en alto y arrojada; el arco tendido (también los arqueros a
  caballo); y el golpe que se recibe, sin dejar la silla. Las caderas van con el caballo y el pecho se gira hacia el
  blanco: el jinete ya no gira el cuerpo entero, piernas incluidas.
- **La caída del jinete:** herido de muerte, abatido o derribado, sale de la silla de costado y cae con la carrera del
  galope; muerto, muere cayendo; vivo, queda de rodillas o en el suelo. Su caballo se encabrita sin él y después queda
  suelto; el botín, donde cae el cuerpo. El jugador también cae de la silla en su último aliento.
- **Las chispas y la sangre** de un golpe a quien va montado salen a la altura de su cuerpo, no a la de uno a pie.
- **Las partidas:** el bloque de combate pasa a la versión 2 (la cara de cada enemigo, `look`); las de antes cargan
  igual.

Pruebas: `--choque --giro-camara 80 --vista media` (los dos golpean a la vez), `--montado quieto --tecla h 20
--giro-camara 90` (el tajo a caballo), `--montado lanza --giro-camara 90` (la lanza en ristre) y `--pos 400 400 --rumbo 0
--caida 40 --giro-camara 35 --vista media` (el jinete que cae).

Lo que tomamos de otros motores, las trampas y los escondites (v0.18.6):
- **Las trampas de los pasillos** (D9 de `docs/PLAN_CUEVAS_GRANDES.md`): en los pasillos del imperio y de las
  abandonadas, una losa que se hunde ocupa la mitad del ancho. Con la antorcha se ve (más clara, con su junta y los
  agujeros de los dardos en la pared) y se pasa por el costado, o `F` la traba con una piedra; a oscuras se la pisa, y
  los dardos hieren y hacen sangrar. Trabada o disparada, así queda en la partida.
- **Los escondites** (D10): en las abandonadas, las del imperio y las de los forajidos, una pared falsa en una recámara,
  donde el polvo se mete y la llama se inclina. `F` la golpea (suena hueca) y la rompe: el nicho trae plata, especias,
  provisiones, flechas, un arma, una armadura y un trozo de mapa, que al leerlo marca en el mapa un lugar que no se
  conocía. Vacío, así queda en la partida.
- **Los sonidos de adentro** (D11): el eco de los pasos, las gotas, el aleteo de los murciélagos y los dardos.
- **La gente, sin manchas de color:** las capas de color de cada persona siguen sus prendas, y ya no salen parches de
  otro color en la ropa.
- **Lo que tomamos de otros motores** (`docs/PLAN_MOTOR_PRESTADO.md`; nueve repositorios revisados, sus ideas en C y,
  de FastNoise Lite, el código, en `third_party/`):
  - **el suelo:** su shader mezcla cada textura con la del vecino por alturas y la toma dos veces para que no se repita
    (Terrain3D); cada textura es un grafo de nodos, un mapa de alturas que se ilumina (Material Maker,
    `arte/fuentes/texturas/terreno.json`); y sus manchas grandes, en vetas (FastNoise Lite);
  - **la animación:** los clips se funden y se dibuja la pose entre dos cuadros (ozz-animation); la piel va en una
    pasada y, lejos, cada 2 o 4 cuadros (meshoptimizer); los pies de la gente pisan la ladera con la IK de dos huesos y
    las colas de los animales se mecen con resorte (ozz-animation y WickedEngine);
  - **moverse:** el jugador barre y desliza contra troncos, rocas y obras (JoltPhysics); la tropa, la escolta y los
    enemigos rodean lo que hay (A* en una grilla) y se esquivan entre ellos (Recast/Detour);
  - **los efectos:** la sangre, las chispas, el polvo, el yunque del herrero, las esquirlas de la veta y las hojas de
    los arces de otoño son filas de `assets/efectos.tsv` (Effekseer);
  - **el cielo y las cuevas:** las nubes van en frentes, con cielo limpio entre ellos, y la roca, el musgo y los charcos
    de las cuevas siguen el lugar (FastNoise Lite);
  - **la medida:** `--perf` y el panel de Ctrl+D dicen lo que tarda cada parte del cuadro.

Pruebas: `--cueva imperio:trampa --antorcha` (y sin la antorcha), `--cueva abandonada:escondite --antorcha`, `--pos 114
-1.5 --rumbo 37 --vista media --camara 0.2` (los pies en una ladera), `--ir estepa --dia 25 --minuto 7 --camara 0.05
--vista lejos` (los frentes de nubes), `--enemigos bandidos` (los caminos) y `--perf`.

Las cuevas vivas: el agua, el abrigo y el combate adentro (v0.18.5), las tareas D1 a D8 de `docs/PLAN_CUEVAS_GRANDES.md`:
- **Lo que se mueve:** las gotas que caen de las estalactitas, con su anillo en el suelo o en el agua; los murciélagos de
  la bóveda de la Cisterna, que la antorcha espanta (revolotean y al rato vuelven a colgarse); el humo de las llamas, que
  sube y se junta bajo la bóveda, y la niebla baja de las salas hondas, que se abre alrededor del jugador.
- **La luz:** lo verde de la boca (helechos, musgo, raíces y enredaderas donde llega la luz de afuera) y las vetas que
  destellan con la antorcha, rojizas las de hierro y verdes las de cobre. Y la luz de la boca ya no lava la imagen al
  entrar.
- **El agua y el abrigo:** frente a una fuente o en la orilla del lago, la casilla del odre lo llena o bebe (la fuente da
  agua limpia; la del lago, cruda). Adentro no hay viento, ni lluvia, ni sol: el aire es el de la roca (10 °C en la
  estepa, más fresco en el altiplano y más tibio en el desierto) y se entibia junto a las llamas; bajo el minimapa dice
  «adentro · 10 °C», y el calor del cuerpo no baja.
- **El combate adentro:** los que viven allí pelean con el combate de siempre: la fiera de la guarida, de su especie, que
  duerme junto al nido hasta que la despiertan la antorcha, el ruido o un golpe; y en las habitadas, los de alrededor del
  fuego (uno de ellos tira) y el guardia de las celdas. Persiguen y huyen de sala en sala por los pasillos, y lo que
  sueltan queda en bolsas que se recogen con `F`.
- **El renombre:** los combates ganados y la racha (que se corta al caer) se guardan. Sin renombre, adentro pelean a
  muerte; con él, malheridos, huyen por la boca y vuelven al día siguiente. Los muertos no vuelven.
- **Sin Claude Code:** si el usuario lo pide porque Claude Code no tiene tokens, Cline, Copilot o Freebuff pueden subir
  la versión, abrir el PR, fusionarlo y publicar (`docs/GUIA_IA.md`, sección 4).

Pruebas: `--cueva animal:fiera --antorcha` (con `--renombre 10`, la fiera malherida huye), `--cueva forajidos:fogata
--antorcha`, `--cueva animal:fuente --usar-casilla 3`, `--cueva animal:murcielagos --antorcha` y `--dia 24 --cueva
animal:1`. Las capturas, en `docs/CAPTURAS.md` (`cuevas_vivas.png`).

Las cuevas por dentro, con sus detalles (v0.18.4), las tareas C3 a C16 de `docs/PLAN_CUEVAS_GRANDES.md`:
- **Los suelos de cada tipo:** la tierra roja de la tribu, las losas rotas de las abandonadas (con musgo en las juntas y
  grava donde faltan) y las losas labradas del imperio; los jergones de los forajidos y el fogón de la tribu, con su
  anillo de piedras.
- **Lo que se toma y lo que se ve:** los cofres de vóxeles, cerrados y abiertos (con su tapa levantada), según el tipo;
  los cantos rodados, los bloques caídos, las lajas y los derrumbes; las fuentes, con su pila y el hilo de agua que cae
  de una grieta; el lago de las guaridas, con lo hondo que no se camina, la luz que le cae encima y su reflejo; los
  cráneos, los huesos y los costillares; las antorchas de la pared, en su soporte de hierro; y las celdas, con su muro,
  las cadenas, la paja, los cuencos y la bola.
- **La puerta del calabozo:** el marco y las hojas de tablas abiertas contra la roca, sin cerrar el paso; si hay fuego
  en la sala, su luz se ve entre las tablas.
- **Las escaleras del imperio:** en los pasillos de subida empinados, escalones de piedra (se camina la rampa: el pie no
  queda a más de medio escalón) y, donde entran a una sala, un arco labrado de dovelas.
- **La boca vista desde adentro:** de día, encandilada, con la forma de un arco, los rayos que bajan hasta el suelo y el
  polvo en la luz; de noche, apenas el azul de la luna.
- **El diagnóstico (Ctrl+D):** adentro de una cueva, los trozos, los triángulos y los modelos que se dibujan, para medir
  en la tableta. Con OpenGL por software, los cuadros por segundo no cambian más que el ruido.

Pruebas: `--cueva forajidos:puerta --antorcha --dron 7 --camara 0.15`, `--cueva imperio:pasillo5 --antorcha` y
`--cueva abandonada:boca`. Las capturas, en `docs/CAPTURAS.md` (`cuevas_detalles.png`).

Las cinco fieras de bajo polígono, pintadas de todos lados (v0.18.3), como el lobo_2 de la v0.18.2: el coyote, el
jabalí, el tigre, el oso polar y el perro salvaje (las mallas de `arte/modelos/para_riggear`, rehechas en vóxeles), cada
una desde la vista de costado de su hoja de tres vistas, espejada. Antes eran un beige o un pardo parejos:
- **El coyote:** su hoja es la del lobo, y desde ella salía como el lobo_2. Se pinta desde su imagen de
  `arte/fuentes/animales/imagenes` (`animales.IMAGEN_PROPIA`): leonado, con el lomo más oscuro, el pecho claro y la
  punta de la cola oscura.
- **El tigre**, naranja, con el vientre claro y las rayas en manchas oscuras; **el perro salvaje**, con el lomo gris
  oscuro y las patas claras; **el jabalí**, pardo.
- **El oso polar:** Hunyuan3D-2 Paint lo pinta caqui. Su pintada se lleva a los colores de su hoja (`animales.CALIBRAR`,
  con `personajes.calibrar_pintada`, como las personas) y queda blanco crema.

Pruebas: `--ver animal.salvaje.tigre` y `--ver animal.salvaje.coyote`.

Los caballos y los lobos, pintados de todos lados (v0.18.2), como las personas y los animales de la v0.18.1:
- **Los cuatro caballos y el lobo** (los de `rigs.py` que tomaban el color de su malla de bajo polígono de
  `arte/modelos/para_riggear`, llevado por su caja): Hunyuan3D-2 Paint los pinta desde la vista de costado de la hoja de
  tres vistas de esa malla (`arte/referencias`). Las colas, que salían claras, son negras u oscuras como en las
  referencias, con la crin negra y las patas oscuras.
- **El lobo_2** (de bajo polígono, rehecho en vóxeles): cada vértice de su malla en vóxeles toma el color de su pintada,
  hecha sobre su malla de `para_riggear` desde su hoja (espejada: esa malla mira a +X). Antes cada uno llevaba el medio
  de la cara más cercana, y con unas 500 caras quedaba un pardo parejo; ahora tiene el lomo oscuro y el pecho y las
  patas claros.

Pruebas: `--ver animal.montura.caballo_guerra` y `--ver animal.salvaje.lobo_2`.

Las personas y los animales, pintados de todos lados (v0.18.1), con el método en [docs/PLAN_BIBLIOTECAS_Y_MONTURA.md](docs/PLAN_BIBLIOTECAS_Y_MONTURA.md) (fase 3, «La textura, por partes»):
- **El turntable, sin servicios de afuera:** [Hunyuan3D-2 Paint](https://github.com/Tencent-Hunyuan/Hunyuan3D-2)
  genera, desde la imagen de frente, las vistas de alrededor (el frente, los costados, la espalda, arriba y abajo) sobre
  la geometría de cada malla, y las hornea en una textura. `tools/modelos/hunyuan_pintar.py` lo corre en la CPU, sin
  CUDA, en unos dos minutos y cuarto por malla. Las pintadas quedan en `arte/fuentes/personajes/pintadas` y
  `arte/fuentes/animales/pintadas`.
- **Las 67 personas:** lo que se ve de frente sigue saliendo de su imagen; lo demás (los costados, la espalda, la
  cabeza por detrás), de su pintada, en vez de la hoja de espaldas. Sus colores se llevan a los de la imagen por el
  brillo y por grupos de color. Lo que ninguna vista vio (bajo un manto, el forro) se pinta como antes, y las manos
  también, porque la pintada las deja rosadas.
- **Veinte animales:** los que salieron de una imagen (los diez de la ficha de `animales.py` y los diez de `rigs.py`:
  burros, camellos, elefante, buey, vaca, hiena, zorro y gacela) toman de su pintada el color de todos lados, en vez de
  proyectar la imagen de costado. El yak perdió la franja blanca del lomo, el elefante tiene los colmillos blancos y el
  zorro, la cola naranja con la punta blanca.

Pruebas: `--ver personaje.gente.p10` (las mangas crema, de frente y de espaldas) y `--ver animal.salvaje.zorro`.

Las 67 personas de la estepa (v0.18.0), la fase 3 de [docs/PLAN_BIBLIOTECAS_Y_MONTURA.md](docs/PLAN_BIBLIOTECAS_Y_MONTURA.md):
- **Cada NPC, una persona:** la tropa y los enemigos ya no llevan el cuerpo de su clase, sino una de las 67 personas de
  `IMPORTED/CHARACTERS` (en `arte/fuentes/personajes`). Se elige por el oficio, el sexo y la región de donde sale
  (`gente_cuerpo`, `src/sim/gente.c`): la gente del desierto y la de los glaciares del altiplano tienen las suyas; los
  comerciantes quedan para las caravanas y los legendarios, para más adelante. Cada uno lleva siempre la misma, con sus
  colores (`src/sim/gente_capas.inc`).
- **La malla, tal cual:** cada persona conserva los triángulos de su malla de Hunyuan3D. `tools/modelos/personajes.py`
  le pone el esqueleto del maniquí a su medida y sus pesos, y el juego la mueve con los clips de su clase.
- **La textura por partes:** la imagen de frente, pixelada y como pinceladas, y la espalda de las hojas que pasó el
  usuario. Lo que no se ve en ninguna lleva el color de lo visto de la misma pieza a la misma altura.
- **Nada encima:** las NPC no llevan casco, coraza, botas ni aljaba, solo lo que empuñan al pelear
  (`ga_draw_wielded`). El equipo por partes queda para el jugador.
- **Lo que cuelga sigue al cuerpo:** los mantos, los caftanes y las túnicas se mueven con la cadera y las piernas (el
  ruedo salía volando al lanzar la lanza), y los triángulos sueltos de la mano a la cadera o al otro brazo quedan sin
  área.

Pruebas: `--ver personaje.gente.p05 --patron empunado` (o `guardado`): una persona animada con los clips de su clase, de
frente y de espaldas. `--enemigos bandidos`: una banda delante del jugador, cada uno con su persona y sus colores.

La montura que anda, las ovejas y la liebre (v0.17.5), con el plan en [docs/PLAN_BIBLIOTECAS_Y_MONTURA.md](docs/PLAN_BIBLIOTECAS_Y_MONTURA.md):
- **La marcha de la montura:** antes se deslizaba con el clip de quieta, porque nadie le medía la velocidad. Ahora la
  mide al seguirte (`mount_follow`, `src/sim/riding.h`) y anda con el clip que le toca. El caballo multiplica tu paso
  por 2,4: con sigilo trota (unos 4 m/s), con W galopa (de 8 a 10) y corriendo va al galope tendido (de 17 a 20).
- **Los cascos no patinan:** el clip se acelera con la velocidad, hasta el doble. La velocidad natural de cada marcha
  sale del caballo de referencia, por el avance de sus cascos: 0,75, 1 y 2,4 altos por segundo al paso, al trote y al
  galope. Al galope tendido todavía resbalan un poco; para eso haría falta un clip de zancada más larga.
- **El jinete sube y baja con el lomo** en cada marcha, y los jinetes enemigos acompasan su caballo igual.
- **Las ovejas:** una especie nueva, el rebaño del campamento junto a las cabras. Se esquilan (dan lana), se ordeñan y
  dan carne. Son dos modelos, con cuernos y sin ellos, de `IMPORTED/Better animals/Modelos/27_11`.
- **Cada animal, su pelaje:** las ovejas son crema, crema clara, grises, pardas o negras, como en la foto de referencia.
  El color va por capas de la malla (el vellón, la cara, las mejillas, las patas y los cuernos) y el juego las pinta
  con el pelaje de cada una (`src/sim/coats.h`). La liebre es parda en verano y blanca con nieve.
- **La liebre salta:** se sienta en cuclillas (las patas traseras dobladas y el pie entero en el suelo), empuja, vuela,
  cae sobre las manos y se vuelve a sentar. El salto mide siempre lo mismo; si va despacio, se queda más tiempo
  sentada (`anim_hop_frame`, `src/sim/anim_index.h`). Al huir galopa a saltos largos. Sus clips salen de poses
  (`LIEBRE_POSES` en `tools/modelos/rigs.py`), sobre el esqueleto de la hiena, y ningún pie atraviesa el suelo.
- **Los dedos ya no siguen al hombro:** `rigs.py` daba a las puntas de los dedos largos los pesos del brazo, porque
  quedaban fuera del radio de la pata. Ahora son de su pata. Y las piezas que la reducción separó de la malla (los dedos
  del perro pastor, trozos de las patas de la vaca) se mueven pegadas a su pata en vez de flotar al lado. Con eso se
  rehicieron el perro pastor, la vaca, el burro 2, la gacela y tres de los caballos.

Pruebas: `--montado trote|agotado|galope --giro-camara 90 --vista media` (de lado: con sigilo, sin correr y al galope
tendido). `--secuencia 8 2` con `--screenshot` guarda además ocho fotos antes de la final, una cada dos cuadros
(`<foto>_00.png`...), para ver las patas cambiar. Al terminar, la captura dice el clip y la velocidad de la montura
(«Montura: galopar a 17.31 m/s»). `--liebre paso|galope --vista media`: una liebre cruza de lado delante de la cámara,
saltando o huyendo (con `--dia 10`, de verano).

Los arreglos del combate (v0.17.4): lo que el usuario pidió arreglar antes de seguir.
- **El odre:** su casilla lo llena frente al agua, un pozo o un recipiente con agua a mano (el acopio, la carreta, las
  alforjas), y `F` sobre un odre en el suelo lo guarda en la mochila (antes quedaba en la mano, para lanzarlo).
- **La guardia (`K`):** mientras la mantienes, el escudo en alto delante del pecho, de frente. Cansa: sostenerla gasta
  aguante y cada golpe parado más, según su fuerza; sin aguante el brazo cede, la guardia cae y `K` queda en gris
  hasta recobrar el aliento.
- **La lanza ligera, aparte del escudo:** es su propia casilla (la 5) y va en la mano derecha sin tocar el escudo (la 2).
  Golpea de punta, también el golpe pesado, y perfora la armadura. `J` la arroja: mantener la pone en alto sobre el
  hombro y apunta; soltar la lanza. Queda clavada donde cae y `F` la recoge.
- **El último aliento:** la primera vez que te quedas sin vida caes de rodillas 10 s; te levantas pegando más fuerte,
  más lento, cansándote antes y con la vista en túnel hasta sanar. Si caes otra vez antes, mueres.
- **Las poses de las armas,** con el reposo de cada cuerpo: la lanza apunta adelante y el escudo mira al frente (antes
  se torcían hasta 30 grados). Una página nueva del instructivo lo explica todo.

Pruebas: las del apartado del combate (más arriba: `--aguante`, `--ultimo-aliento`, `--usar-casilla 5 20 --tecla j 40 60`).

Los animales de *Better animals* y el jinete en la silla (v0.17.3): las mallas y los rigs que subió el usuario a
`IMPORTED/Better animals/Modelos`, y su referencia del jinete (`IMPORTED/References 3d`).
- **17 modelos nuevos:** los cuatro caballos, los dos burros, el camello bactriano, el dromedario, el elefante, el buey,
  la vaca, el perro pastor, el lobo, el oso, la hiena, el zorro y la gacela (`arte/fuentes/animales/mejores`). Cada uno
  lleva el esqueleto y los clips del caballo o de la hiena de referencia (`arte/fuentes/animales/rigs`), llevados a su
  cuerpo (`tools/modelos/rigs.py`).
- **Pastar:** el cuello baja hasta que la boca toca el suelo, sin abrir las patas de adelante.
- **La silla de montar:** la de la referencia, con sus estribos. Va donde la referencia la pone: a un 64 % del camino
  de las patas de atrás a las de adelante (`tools/modelos/jinete.py`). Cada montura lleva su hueso `asiento`; en el
  camello bactriano, entre las gibas.
- **El jinete, sentado en ella:**
  - la pelvis en el asiento, que sube y baja con el lomo en cada clip;
  - los pies en los estribos y las manos adelante, en las riendas;
  - la cámara sigue la altura del asiento (en el elefante, más arriba).
- **Los jinetes bandidos, también:** montan el caballo estepario con su silla (antes, uno de cápsulas), al paso, al
  trote o al galope según su velocidad, y van sentados como el jugador.

Pruebas: `--montado quieto --giro-camara 90` (quieto y de lado) y `--enemigos jinetes`.

Los cascos donde los colocó el usuario (v0.17.2): siete cascos, colocados a mano sobre el cuerpo
(`IMPORTED/References 3d`, pasados a `arte/fuentes/patron/cascos_colocados.glb`), van en el juego en el lugar exacto
(`tools/modelos/patron.py`; el patrón y los pasos para un casco nuevo, en `assets/models/README.md`, «Cascos»).
- **El patrón de los colocados:**
  - derechos (solo dos, inclinados 5°);
  - el alto y el ancho a la misma escala, y el fondo estirado de 0 a 25 % para que el hueco de la banda quede parejo;
  - apoyados en la cabeza: la piel entra de 1 a 4,5 mm en el grosor del casco y nunca asoma;
  - el borde de adelante, de 4 a 8 mm sobre las cejas.
- **Sin referencia, la regla:** el casco del culto se calza con ese patrón:
  - de frente por su simetría;
  - el fondo estirado hasta que la banda quede pareja;
  - el borde 6 mm sobre las cejas;
  - la escala menor con la que se apoya.
- **En cada cuerpo:** la mujer, el gigante y el protagonista llevan el casco escalado según los ejes de su cabeza
  (fondo, alto y ancho), con el mismo apoyo que en el cuerpo común (`GEAR_HEAD` y `GEAR_HELMET_FIT`). Lo verifica
  `patron.py cascos`.
- **Los triángulos justos:** de 1.400 (el bronce) a 3.400 (el culto), el mínimo con el que el casco no pierde su forma
  ni sus detalles.

El equipo de los humanoides (v0.17.1): el del patrón que armó el usuario (`arte/fuentes/patron`), puesto en el
jugador, la tropa y los enemigos por `tools/modelos/patron.py` (el detalle, en `assets/models/README.md`).
- **Lo que se lleva puesto:** las corazas y las botas se mueven con el cuerpo (sus huesos y sus pesos, una versión
  para cada cuerpo: el común, la mujer, el gigante y el protagonista), a 5 mm de la piel como mínimo. El casco, las
  armas, los escudos, la aljaba y la antorcha siguen a su hueso: guardados (el escudo, la aljaba y el arco a la
  espalda; el sable y la daga al costado) o en la mano (el escudo, en el antebrazo).
- **Los cascos, en la cabeza:** apoyados en el cráneo y no en el aire, derechos, con el borde de adelante justo
  arriba de las cejas y a 2 a 5 mm de la cabeza, sin que el cráneo asome, en los cuatro cuerpos (cada casco, a su
  escala en cada cabeza). Con 1.800 triángulos (el del padre, 2.400): la banda de la frente, los nervios con
  remaches, el águila, las carrilleras caladas y el rollo de piel del gorro de fieltro, que ahora va derecho.
- **La luz de los modelos:** un shader (GLSL 330 y ES 100, con respaldo sin shader) ilumina a las personas, los
  animales y su equipo con el cielo, el suelo y el sol de cada momento, con las normales siguiendo a la piel.
- **Más triángulos y sin manchas:** los cuerpos, de 2.400 a 4.000 triángulos (el común y la mujer 2.400, el gigante
  3.000, el protagonista 4.000), y el equipo con los suyos, sin agujeros ni púas; las texturas, sin manchas claras ni
  triángulos negros; el oso polar, centrado.
- Para verlo: `--ver armadura.casco.<nombre> --desde frente` (o `tres_cuartos`, `lado`, `atras`; `--cuerpo <id>`
  para otro cuerpo) y `--ver personaje.base.cuerpo_comun --patron guardado` (o `empunado`).

El mar y las transiciones (v0.17.0):
- **El nivel del mar, en todo el mundo:** el mar llega a todo lo que queda bajo el nivel del mar y se alcanza desde mar
  abierto; una cuenca bajo el nivel del mar que el relieve aísla queda seca. El canal del bosque entra al mar a su
  nivel, sin escalón ni zanja seca. Bajo el nivel del mar no nace nada de tierra (ni árboles, ni rocas, ni el decorado,
  ni los animales que no nadan): bajo el agua, lo del fondo; en una cuenca seca, juncos.
- **El arrecife y el mar hondo:** junto a la playa de los fiordos, el agua es clara y deja ver el pasto marino (hasta
  4,5 m de hondo) y las algas (hasta 7 m), que se mecen con la resaca; más allá, el mar se oscurece como una niebla y
  no deja ver el fondo.
- **Hacia el desierto, todo seco:** donde el desierto ya pesa, el pasto, las hierbas, las matas y el suelo están secos
  todo el año, sin flores ni helechos, y los árboles, secos o muertos (junto al agua no: los oasis siguen verdes).
- **Hacia el bosque, en manchas:** bosquecillos que entran en la estepa y claros que entran en el bosque, en una franja
  más ancha.
- Para verlo: `--ir arrecife`, `--ir linde-bosque`, `--ir linde-desierto` y `--ir bosque-seco` (`docs/MUNDO.md`).

El sonido (v0.16.0): sin música, el ambiente natural y lo que suena en cada lugar del mapa.
- **El ambiente, en bucle:** el viento (más en lo abierto y con viento fuerte; el bosque lo frena), el bosque de día y
  de noche, la lluvia, la tormenta, el río, la cascada, el mar, la cueva y el fuego. Cuánto suena cada uno lo decide
  `amb_mix` (`src/sim/sonido.c`, con sus pruebas) según dónde está el jugador y qué tiempo hace: el río que corre (ni
  seco ni helado; el de poca agua, más bajo), el pie de la cascada, el mar sin helar, la fogata, la hoguera o la
  antorcha más cercanas, el bosque o el campo abierto, la hora y el clima. Adentro de una cueva, solo la cueva y sus
  fuegos. El río, la cascada y el mar suenan del lado en que están.
- **Lo que pasa:** los pasos al ritmo de la animación, según lo que se pisa (tierra, piedra, agua o madera de un
  puente) y más bajos en sigilo; las brazadas al nadar; aves de día y sin lluvia (pájaros y grajillas en el bosque,
  cuervos en lo abierto); los golpes (el arma que corta el aire, la que da, la que paran, el escudo, el puño, la
  patada, el parry), el arco y la flecha que se clava, y el quejido del jugador. Con la distancia bajan y suenan del
  lado en que pasan (`src/game/audio_game.c`).
- **El volumen,** en el menú del título y en el de pausa (el ícono del altavoz): 0, 25, 50, 75 o 100 %, guardado en
  `ajustes.txt`. Sin dispositivo de audio, el juego sigue en silencio.
- **Los sonidos,** elegidos de los paquetes subidos a `IMPORTED/Sound/SFX` (los de origen, en `arte/fuentes/sonidos`) y convertidos por `tools/sonido/sonidos.py`
  (mono, 22 050 Hz, Vorbis, nivelados, y los bucles sin costura): 55 archivos, 2,2 MB en `assets/sonidos`, con sus
  créditos en `assets/sonidos/CREDITOS.md`.

Las animaciones de la Universal Animation Library y el cuerpo de mujer (v0.15.11):
- **UAL1 y UAL2 de Quaternius** (CC0, `IMPORTED/Humanoid/Animaciones`), llevadas al esqueleto del juego como el paso
  y la carrera de la v0.15.8 (`--ual` y `DE_UAL` en `tools/modelos/humanoide.py`), para los clips que tenían uno
  prestado: llevar (Walk_Carry), hablar (Idle_Talking), lanzar, el lazo y la trepa (OverhandThrow), forjar
  (TreeChopping), la estocada de lanza (Sword_Dash, antes un puñetazo), el remate del combo (Sword_Regular_C),
  construir, agacharse a trabajar y curar (Fixing_Kneeling, solo la parte de rodillas), encender, ensillar y cocinar
  (Interact).
- **El cuerpo de mujer** (`personaje.base.cuerpo_mujer`, 1,60 m): el maniquí femenino de UAL2, con los pesos de su rig
  y su reposo, su paso y su carrera de la misma biblioteca. Las mujeres de la tribu lo llevan: las que tienen nombre
  de mujer (`troop_name_is_woman` en `src/sim/troop.c`, con su prueba: Borte, Temulun, Altani, Khulan...); los
  grandes guerreros, el gigante.
- **Los GLB, un cuarto más livianos:** los canales de un clip comparten sus tiempos (el protagonista, de 2,0 a 1,6 MB).

Los animales que faltaban (v0.15.10):
- **Doce cuadrúpedos más,** los de `arte/modelos/para_riggear` (`tools/modelos/animales.py --para-riggear`): el caballo
  estepario y sus dos variantes, el caballo de guerra, el lobo y su variante, la vaca, el coyote, el jabalí, el oso
  polar, el perro salvaje y el tigre, con su esqueleto y los clips que les tocan (`assets/animaciones.tsv`).
- **Rehechos en vóxeles** (`en_voxeles`): con tan pocas caras las patas no se doblaban (al galopar salían aletas). En
  la vaca, los caballos estepario y de guerra, el jabalí y el lobo, la hoja de tres vistas traía las patas de atrás
  escalonadas y el volumen de las dos vistas las cruzó en cuatro: quedan las de más volumen. Las patas de un lado,
  separadas de las del otro (el tigre las traía pegadas). El color, el de su textura.
- **Pastar, en todos:** la cabeza baja casi vertical (no 25° más que el cuello: la del caballo quedaba mirando al
  pecho), y el lomo, la cruz y las gibas, detrás de donde arranca el cuello, no se mueven con él (`clips` y `pesos`).

Los golpes sin astillas (v0.15.9):
- **El cuerpo, cerrado:** la reducción a su tope de triángulos ya no quita los lados largos (los de un muslo o un
  antebrazo, hasta un quinto del alto), solo los puentes de una punta del cuerpo a otra (más de un tercio), ni deja
  restos sueltos. Antes, el cuerpo riggeado quedaba con agujeros y el antebrazo, en tiras que en los golpes se veían
  como astillas en la mano (y en las pantorrillas). Los tres cuerpos, sin bordes abiertos y en una sola pieza.
- **Las articulaciones del maniquí,** en las del esqueleto de la malla (estaban a 11–15 cm): la piel gira alrededor
  de donde se pintaron sus pesos (`reducir` y `armar` en `tools/modelos/humanoide.py`).

El cuerpo humano riggeado (v0.15.8):
- **La malla nueva** (`IMPORTED/Humanoid/rigged-model.glb`, ya riggeada con un esqueleto de 22 huesos de Mixamo) es el
  cuerpo común, el del protagonista y el del gigante.
- **Sus pesos**, los del rig y no los automáticos: cada vértice de la malla reducida toma los del más cercano de la
  original, llevados a los huesos del maniquí (`MIXAMO` en `tools/modelos/humanoide.py`).
- **Sus animaciones** de reposo, caminar y correr (Idle, Walk y Sprint), llevadas a los huesos del maniquí: cada
  hueso gira en el mundo lo mismo que su par de Mixamo desde la pose T, y la pelvis sube y baja sin avanzar
  (`de_la_malla`). Las otras 69 (los ataques, el escudo, la patada, la monta, el nado...), las de la biblioteca.

Los animales, con su cuerpo y sus animaciones (v0.15.7):
- **Veinte modelos** de `IMPORTED/Animals/Models`, revisados en una ficha numerada y puestos en su lugar: el leopardo
  de las nieves, el íbice (y una variante), la hiena, el puma, el ciervo y la cierva, el camello bactriano (y una
  variante), el dromedario, el yak, la cabra, el buey, la gacela, la mula, el zorro, el reno (salvaje y de tiro), el
  elefante de guerra, el oso y el perro pastor. Antes, los animales eran cápsulas.
- **La malla:** sin las piezas sueltas de la reconstrucción, alisada y reducida a su tope de triángulos, de frente a +X
  y a la medida del inventario. **El color**, el de la imagen de referencia de la que salió cada uno, proyectada de
  costado (el leopardo trae su textura; el oso y el perro, sin imagen, uno liso).
- **El esqueleto**, donde está cada parte en la malla (las cuatro patas bajo el vientre, la columna, el cuello, la
  cabeza con sus cuernos o astas y la cola), con pesos automáticos, y **los clips** del rig cuadrupedo que le tocan
  (caminar, trotar, galopar, pastar, acechar, comer_presa, atacar, morir...), armados con poses:
  `tools/modelos/animales.py`.
- **En el juego:** cada animal empieza su clip desde el principio (el ataque, entero; muerto, cae una vez y queda), y
  la mitad de los íbices y de los camellos bactrianos lleva la variante (`animal_item` en `fauna_game.c`).

Las animaciones de las personas, revisadas (v0.15.6):
- **El frente:** el cuerpo estándar miraba a su derecha al caminar; ahora mira hacia donde va (los modelos animados,
  como todos, miran a +X: el juego los dibuja girados `yaw - PI/2`).
- **El ritmo:** los clips iban a la mitad de su velocidad (raylib muestrea los GLB cada 17 ms y el juego los leía a
  30 cuadros por segundo).
- **Los golpes completos:** cada personaje lleva el arranque de su clip (`AnimTrack`): un ataque, una patada o una carga
  empiezan en su primer cuadro y, si no se repiten (`anim_loops`, la columna bucle de `assets/animaciones.tsv`), quedan
  en el último (morir ya no se repite). Un golpe (`anim_is_stroke`) se acelera o se frena para caber entero en lo que
  el juego le da: 0,4 s el tajo del jugador, la guardia y el tajo de un enemigo; los clips duran de 0,5 a 2 s.
- **Las animaciones que faltaban:** la patada (de la guardia, la rodilla arriba y la pierna extendida al frente), el
  jinete a horcajadas y la caída, armadas con poses en `tools/modelos/humanoide.py`.

El cuerpo gigante y las cuevas y ruinas en el mapa (v0.15.5):
- **El cuerpo gigante:** los grandes guerreros de la tropa (`personaje.base.cuerpo_gigante`, de 2,3 m) llevan el mismo
  cuerpo, con su esqueleto y sus animaciones (1430 triángulos, `tools/modelos/humanoide.py`).
- **El mapa (F5 o Ctrl+M):** muestra las guaridas y cuevas (conos rojos, más grandes que antes), las ruinas (pardas) y las
  estructuras en uso (grises), con una leyenda. Antes las ruinas no se dibujaban y las cuevas apenas se veían.

El cuerpo humano estándar (v0.15.4):
- **Un cuerpo con esqueleto y animaciones** para el jugador (`personaje.narrativo.protagonista`), la tropa y los NPC
  sin modelo propio (`personaje.base.cuerpo_comun`). Sale de `IMPORTED/Humanoid` (hoy, `arte/fuentes/humanoide`):
  la malla en pose T (`sample_*.glb`) y el esqueleto con sus 50 clips (`exported-model.glb`), unidos con
  `tools/modelos/humanoide.py` (pesos automáticos, 1112 y 1968 triángulos, los clips con los nombres del juego).
- **Lo que se lleva** va en los huesos de las manos: el arma en la derecha, el escudo en el antebrazo izquierdo.
- **La tropa y los enemigos**, el mismo maniquí teñido del color de su oficio o de su bando.

Las transiciones entre regiones, el suelo del bosque y el árbol viejo derecho (v0.15.3):
- **Las hierbas, los pastos y las matas se atraviesan:** la hierba alta, las matas del campamento y el arbusto seco ya
  no chocan; chocan los troncos, las rocas y las obras.
- **Las transiciones entre regiones:** el suelo, la vegetación, las rocas y el decorado pasan de la estepa a las
  regiones de afuera en unos 520 m (eran 140), con lenguas de una región que entran en la otra; entre las de afuera,
  11° a cada lado (eran 7°). El relieve, el agua y los lugares siguen igual (`world_region_weights_soft`).
- **El suelo del bosque:** hasta 16 hongos, ramas y raíces por trozo (eran 5), con el triple de chance al pie de cada
  árbol; los hongos, en corros de dos a cuatro.
- **El árbol viejo:** el eje de su tronco tortuoso, vertical (estaba inclinado unos 33°).

Las rocas de cada región, la estepa de pasto y el campamento que choca (v0.15.2):
- **Las rocas:** cinco variantes, una por región. En la estepa, piedra gris con liquen seco; en el bosque, gris oscura
  con musgo; en el altiplano, gris fría con nieve; en los fiordos, pizarra oscura con liquen; en el desierto, arenisca
  ocre con vetas y polvo de arena.
- **El árbol viejo:** estaba invertido; ahora tiene las raíces gruesas abajo, 70 cm metidas en el suelo.
- **La estepa:** un tercio de los árboles de antes, con predominio de las hierbas y los pastos. Las rocas, pocas, salvo
  cerca de los ríos y los lagos.
- **El campamento:** sus pinos, sus yurtas, el fogón y sus cosas ya no se atraviesan.

Las rocas que se trepan y la vegetación por suelo (v0.15.1):
- **Las rocas:** las 15 rocas, crestas, acantilados y colinas de OpenGameArt están cerradas por todos lados y llevan
  bloques de vóxeles (`tools/modelos/rocas_oga.py`), con el tono de la región donde están. Se caminan: un paso de
  hasta 50 cm se sube andando; más alto, solo saltando, si al saltar se alcanza el borde (hasta 1,9 m sobre los pies).
- **La vegetación:** en la estepa predominan el pasto, las hierbas y los arbustos chicos, y los árboles aumentan de
  forma exponencial hacia el bosque y las colinas de los fiordos. En el desierto, el suelo de arcilla (agrietado)
  tiene algunos árboles y arbustos secos y pasto seco; en la arena son muy raros.
- **Los árboles:** el gran árbol seco está de pie (estaba tumbado), los sauces no pierden la hoja en invierno, y los
  pinos y los demás árboles chocan.

El decorado, las cuencas, los puentes y las colisiones (v0.15.0):
- **El decorado de OpenGameArt:** 41 modelos del paquete *FREE Remastered Meadows* (EmacEArt, CC0), con el color y la
  escala del juego, sembrados con normas: crestas de roca en el altiplano y los fiordos, rocas, colinas, acantilados,
  árboles y arbustos por región, hongos, ramas y raíces al pie de los árboles del bosque, cercas, carros, bancos y
  barriles en las afueras de los pueblos, un corral junto a los campamentos, restos alrededor de las ruinas y muelles
  en la orilla de lagos y del mar.
- **Los lagos:** la cuenca contiene su agua, con una orilla que sale del agua y el fondo de grava de los ríos; el agua
  ya no cuelga sobre el suelo de afuera ni deja huecos en el borde.
- **Los puentes:** cruzan el arroyo de orilla alta a orilla alta, con las dos puntas en tierra y el tablero de 1,8 a
  8 m sobre el agua. Se caminan: sobre el puente y los muelles no se nada.
- **Las colisiones:** los troncos, las rocas, el decorado, los edificios, las ruinas y las formaciones de voxeles ya
  no se atraviesan; contra una pared, el jugador se desliza.
- **El cuerpo de la tropa:** vuelve a ser el cuerpo animado (un cuerpo base sin esqueleto la mostraba quieta).
- **El niño,** a la medida de su cuerpo base.

Las partidas de antes cargan igual: los lugares siguen donde estaban.

La estepa más tupida y más ruinas (v0.14.7):
- **La estepa:** más pasto, stipa, hierbas y flores (unas 3,4 matas por m², eran 2,5); el pasto se ve hasta 48 m (24 m
  en Android; eran 39 y 18), y a lo lejos van menos matas pero más anchas. Los arbustos crecen en manchas, tupidas en
  unas y ralas entre ellas, y en la llanura hay bosquecillos de pinos.
- **Las ruinas:** en cada mundo hay 26 fortalezas derruidas, en todas las regiones (eran 14), y 6 ciudades enterradas
  en el desierto (eran 2). Van al final de la lista de sitios, con su propio azar: en las partidas viejas, lo que ya
  estaba queda igual, y las nuevas aparecen para descubrir.

Lo lejano en Android (v0.14.6): en muchos teléfonos (con GPU Mali o PowerVR), lo que estaba lejos del campamento se
deformaba o no se veía: las personas, el decorado de las bocas de las cuevas, las llamas y el terreno; en la orilla del
mundo, ni el jugador. El shader por defecto de raylib para OpenGL ES 2 hacía las cuentas de cada vértice en `mediump`,
que en esos teléfonos es de 16 bits; ahora van en `highp` (lo cambia `CMakeLists.txt` al configurar), y también las del
agua.

Las bocas de las cuevas como sus referencias (v0.14.5), con otras 20 imágenes de Perchance del usuario (cuatro por tipo;
el detalle, en [docs/PLAN_TACTICO_Y_CUEVAS.md](docs/PLAN_TACTICO_Y_CUEVAS.md#b1--la-boca-y-la-planta)):
- **La roca:** un montículo de peñascos de distinto tono, con la grieta oscura entre uno y otro, liquen y pasto encima;
  la de una tribu, de piedra ocre. Las antorchas, con las llamas de los fogones.
- **La guarida de fieras:** cráneos con cuernos, huesos y piedras sueltas.
- **La cueva abandonada:** el arco de dovelas de la fachada, con una caída, musgo y las losas rotas del frente.
- **El refugio de forajidos:** estacadas de palos aguzados a los dos lados, cajas, un tonel y un camino de tierra.
- **El refugio de una tribu:** el sol rojo con sus rayos, la tela colgada de una vara, vasijas y un camino de piedras.
- **El almacén del imperio:** un pórtico con su arco y un balcón con columnas y baranda, la plataforma con escalones,
  una plaza de losas y los estandartes en sus mástiles.

Las cuevas como sus referencias (v0.14.4), con las 20 imágenes de Perchance del usuario (cuatro por tipo; lo que se
tomó, en [docs/PLAN_CUEVAS_GRANDES.md](docs/PLAN_CUEVAS_GRANDES.md#lo-que-se-tomó-de-las-referencias-de-perchance)):
- **En todas:** la roca en facetas, como el low poly de las imágenes, y el decorado con sombra en cada cara (antes, de un
  solo color). En las cuevas frías, el fuego alumbra más blanco y la roca sigue de su color.
- **La guarida de fieras:** el lago oscuro con el reflejo de la luz que baja, rayos fríos y enredaderas en el agujero,
  y las columnas y los racimos de calcita azulada.
- **La cueva abandonada:** rayos verdes de bordes suaves, columnas talladas en pie o rotas, con musgo y un tambor caído,
  y musgo sobre los bloques del derrumbe.
- **El refugio de forajidos:** marcos de madera contra la roca, antorchas de pared que la alumbran, jergones claros
  sobre bastidores bajos y palotes y monigotes al carbón más grandes.
- **El refugio de una tribu:** más luz y una bruma dorada, el friso grande de ciervos y cazadores con manos rojas, el
  fogón con su anillo alto de piedras, tapices de fieltro y postes pintados del suelo a la bóveda.
- **El almacén del imperio:** piedra gris en vez de parda, columnas sueltas y adosadas de sillares, braseros que
  alumbran cerca y el óculo con su anillo de piedra.
- **Con `--cueva tipo:lugar`**, también `columna_rota`, `marco`, `antorcha_pared`, `tapiz` y `poste`.

Las cuevas por dentro, según quién vive en ellas (v0.14.3), con el plan de [docs/PLAN_CUEVAS_GRANDES.md](docs/PLAN_CUEVAS_GRANDES.md#1b-el-plan-de-cada-tipo-v0143-hecho):
- **Cada tipo tiene su forma, su roca, su luz y su decorado**, armados con el orden de WorldClaw (el plan, la forma, lo
  de cada sala y la revisión mirando capturas):
  - **la guarida de fieras:** caliza gris azulada y mojada, con entrantes; en la Cisterna, un lago oscuro, columnas
    naturales y racimos de estalactitas y estalagmitas; huesos y hongos que brillan en lo oscuro; una bruma azul;
  - **la cueva abandonada:** roca con grietas y musgo y una niebla verde; la luz del día entra por un agujero de la
    bóveda sobre el derrumbe; escombro, cajas rotas y columnas caídas;
  - **el refugio de forajidos:** roca picada a mano y tiznada arriba; jergones alrededor del fuego, cajas, sacos y
    puntales; rayas de conteo al carbón en la pared;
  - **el refugio de una tribu:** roca ocre gastada y tierra roja; alfombras de fieltro alrededor del hogar, lámparas
    de barro, bastidores con pieles, vasijas y postes pintados; manos en negativo y cazadores en las paredes;
  - **el almacén del imperio:** salas labradas de lados rectos, de sillares, con cornisa, cúpula de ladrillo y pilastras;
    suelo de losas; túneles con bóveda de cañón; braseros en ronda, estelas sobre su tortuga, lámparas colgadas,
    columnas con capitel y la mercancía en filas.
- **Las texturas se pintan al entrar** (roca, sillares, ladrillo, losas, grava, tierra): no hay archivos nuevos.
- **Con `--cueva tipo:lugar`** se mira cada pieza: `racimo`, `poza`, `claraboya`, `jergon`, `alfombra`, `brasero`,
  `estela`, `pilastra`...

Los muros del borde y las ruinas (v0.14.2):
- **El muro del cañón del desierto:** sus estratos de las fotos de los badlands pintados (rojo óxido, crema, ocre,
  salmón, blanco y malva) en franjas horizontales que siguen la altura, sin estirarse ni correrse; acantilados sobre
  taludes, con promontorios, cárcavas en V que entran en la pared, contrafuertes y agujas en el filo de arriba, más
  alto en los macizos (de 132 a 188 m), como los acantilados de los mapas de WorldClaw. De lejos, las mismas franjas.
- **El muro de hielo del altiplano:** un frente casi a pique de 56 a 112 m en columnas (tubos de órgano) coronadas de
  agujas, con sus grietas de azul hondo y las capas del hielo; detrás, el hielo sube hasta el borde. Al pie, unos
  bloques de hielo caídos (antes, un caos de cubos con ruido).
- **Las rocas del desierto:** torres y farallones de arenisca color óxido en capas, con estrías, grietas y una cueva al
  pie; hongos de roca; arcos naturales; creta blanca lisa; y cantos de arenisca en bloques (antes, discos chatos).
- **Las fortalezas derruidas:** catorce por mundo (eran cinco); las grandes, con un torreón de tres pisos (entrepisos
  de vigas a medio caer, ventanas, escalera) y torres en ruinas de uno a tres pisos en las esquinas; las chicas, una
  torre sola con un pedazo de muralla.
- **El ladrillo:** los muros de la ciudad enterrada, de las fortalezas del desierto y de los asentamientos antiguos van
  en ladrillo trabado (cada hilada corrida media pieza, la junta oscura), de cerca y de lejos; la arena de las dunas,
  sin el ruido de celda a celda.

El paisaje de voxeles (v0.14.1):
- **Los árboles, de voxeles:** los pinos del paisaje y los del campamento son el pino de voxeles del inventario. Junto a
  los lagos y los ríos crecen sauces llorones, sobre todo en el bosque y la costa, y en el bosque hay arces, menos que
  pinos. Cambian con el año: en otoño el arce se pone rojo y naranja y el sauce amarillo; al caer la hoja quedan
  pelados; en invierno, los pinos nevados. De cerca, con todo su detalle; de lejos, con menos. Con la cámara lejana en
  el bosque, la copa que tapa al personaje no se dibuja.
- **Más hierbas en la estepa y más pasto en el bosque:** hasta tres matas por m²; entre el pasto y la stipa de la
  estepa, el ajenjo, el tomillo y la salvia, con sus espigas moradas cuando la stipa echa sus plumas.
- **Sin cajas junto a los campamentos:** la hierba alta del escondite, las hierbas curativas y el arbusto, con las hojas
  de la vegetación (se mecen con el viento); las rocas, el pedernal, el montón de piedras, el barro, la leña, el
  caldero, el odre y el arrecife de coral, de voxeles. El cofre espera un modelo animado (se abre y se cierra).
- **Los carros, a la escala de la gente:** el carro de la yunta, con ruedas de 1,3 m y el piso de la caja a 1 m (antes,
  ruedas de 2 m y el piso a 1,5 m); la carreta de mercancías, con ruedas de 1 m.
- **La carreta-casa de las tribus, rehecha:** la casilla de fieltro va sobre la plataforma, la plataforma sobre los ejes
  y las ruedas de rayos, de 1,25 m, por fuera y sin tocarse; adelante, la lanza con el yugo.

La cámara cerca, `F` y `Enter` (v0.14.0):
- **La cámara, cerca:** de serie va detrás del personaje, a la altura de su cabeza: se lo ve de la cabeza a las rodillas,
  y adelante el paisaje. `N` pasa a media distancia y a lejos (`Mayús+N`, la anterior); la vista elegida queda para la
  próxima partida. A caballo sube y se aleja. Con una yurta, una casa, una muralla o una ruina detrás, sube por encima o
  se acerca en vez de meterse adentro. Para las pruebas, `--vista cerca|media|lejos`.
- **`F` para las cosas, `Enter` para la gente:** `F` toma, recoge botín, saca agua, usa el horno, rescata, atiende a los
  animales, saquea y explora una cueva; `Enter` habla con el guardián, el druida, el orfebre y los prisioneros, y
  comercia. Con alguien al alcance, la pista lo dice; `F` junto a alguien avisa que es con `Enter`.
- **Sin la columna de acciones:** lo que tenía está en `Tab`, en la barra rápida o en su tecla. Beber y llenar el odre
  van en su casilla (`3`); las hierbas contra la fiebre del agua, en `B` cuando no hay heridas que vendar.
- **El arma en la mano:** sigue al antebrazo (con su modelo, si lo tiene); guardada, cuelga del cinto, y el escudo
  guardado va a la espalda.

Las estructuras de voxeles y los modelos (v0.14.0):
- **Voxeles desde las hojas del usuario** (`tools/voxeles`): tres vistas, un splat de Idol o un GLB, a `.vox`, que el
  juego lee (`--vox`). Armados a mano, con la distribución y el color de su hoja: el templo del culto, la forja
  portátil, la piedra-ciervo y sus dos estelas, la atalaya de madera, el muro en ruinas, la carreta, el carro de la
  yunta, la puerta fortificada de 24 m, el pino, el roble y el sauce llorón. Las caras planas se juntan en rectángulos
  (el templo pasa de 16 708 a 4646 triángulos).
- **Los asentamientos antiguos:** los vestigios de pueblos de otros tiempos, como en las excavaciones: un palacio con su
  patio y casas de dos a cinco cuartos separadas por calles, con los muros casi a ras del suelo y unos pocos tramos de
  pie. Aparecen solos en el mundo, de uno a tres por región (`--ir asentamiento`, `--edificios asentamiento`).
- **Personas, animales y armas al estilo PS2** (`tools/modelos/piezas.py`): pocas caras y la textura de su hoja. Los
  animales, al tamaño de los ejemplares más grandes de su especie.

Las cuevas grandes (v0.14.0), la base del plan de [docs/PLAN_CUEVAS_GRANDES.md](docs/PLAN_CUEVAS_GRANDES.md):
- **Explorar:** junto a la boca, `F` (o un toque en el aviso). La cueva se carga aparte, con «Explorando la cueva...» en
  pantalla, y se entra; al salir caminando por la boca, se libera. Mientras tanto el mundo de afuera ni se mueve ni se
  dibuja.
- **Más grandes y más altas:** las recámaras, de 6,5 a 9,5 m de radio, y la Cisterna Magna, de 13 a 17. Sobre todo el
  suelo, el techo está a más de tres personas: la pared sube recta hasta 6 m (la Cisterna, 12) y la bóveda, hasta 9 (18).
- **Pasillos largos y con vueltas:** de 10 m o más (los de la boca, hasta unos 70) y con hasta tres vueltas. La bajada a la
  Cisterna sigue recta, empinada y sin vuelta.
- **De voxeles:** las estalactitas, más largas; las estalagmitas, de calcita con sus anillos; y las rocas sueltas de cada
  sala (las grandes, junto a la pared, tapan el paso).
- **Las partidas de antes** cargan igual: cada objeto de cada cueva es el mismo, y lo que ya tomaste sigue tomado.
- **Los controles de combate, otros:** `H` ataque, `J` parry, `K` bloqueo y `L` carga o patada; `I` el inventario, `Tab` el
  menú de acciones y `Mayús+V` encender la flecha. El clic ya no golpea: un clic corto (o un toque), izquierdo o derecho,
  cambia de objetivo como `Ctrl+Q`/`Ctrl+E` (arrastrar la cámara no cuenta), y `Ctrl` sola lo elige o lo suelta. La primera
  tecla en una tableta con teclado ya cuenta.
- **Los materiales de la roca:** estratos, facetas, la base húmeda de las paredes y la grava del suelo, que cambian sala por sala.

Lo que sigue (los voxeles de las columnas, los cofres, las fuentes y el lago; los huesos, las antorchas, las pinturas, las
celdas, los túneles labrados y la boca vista desde adentro, según las referencias del usuario) está en el plan, en
tareas para Copilot.

Pruebas: `--explorar` (F en la boca más cercana) y, en `--cueva`, `pasilloN`, `estalactita`, `estalagmita`, `huesos` y
`roca`.

Las bocas de las cuevas (v0.13.1), la fase B1 pulida ([docs/PLAN_TACTICO_Y_CUEVAS.md](docs/PLAN_TACTICO_Y_CUEVAS.md)):
- **La roca, de voxeles:** cada boca es un risco de la piedra de su región, con su arco natural, el túnel hueco detrás y
  dos rocas bajas en el umbral, que se rodean. En el desierto es arenisca en estratos; en el altiplano, granito; en el
  resto, piedra con liquen y pasto en lo alto. En una ladera, su cimiento no deja nada en el aire.
- **De afuera se ve de quién es:**
  - las habitadas tienen una escalera que sube a un saliente (el del imperio, de piedra y con baranda);
  - la tribu, un bastidor con un cuero;
  - los forajidos, una estacada a los dos lados;
  - las abandonadas, una escalera rota y la fachada de una civilización desaparecida: jambas y dintel de sillares,
    nichos, una hornacina y la reja oxidada, caída a un costado.

  Todo está fuera del paso: se sigue entrando caminando por la boca.
- **Las partidas de antes** cargan igual: no cambia nada de lo que se guarda.
- **Copilot en el Codespace:** el agente `pulir` (en el selector de agentes) y las instrucciones de lo que se ve
  (`.github/instructions/arte.instructions.md`) lo llevan a las skills de `.claude/skills/`.

Pruebas: `--ir boca-<tipo>-ladera` (la boca de ese tipo con más desnivel) y `--ir boca-<tipo>-lado` (de costado).

El sistema táctico y las cuevas (v0.13.0), el resto de las hojas ([docs/PLAN_TACTICO_Y_CUEVAS.md](docs/PLAN_TACTICO_Y_CUEVAS.md)):
- **La barra rápida, de 10 casillas** (`1` a `9` y `0`): con el inventario abierto (`Tab`), un número (o un toque en la fila
  de abajo) pone lo elegido en esa casilla. El odre bebe o, junto al agua o a un pozo, se llena; el lazo va al animal
  elegido; el gancho y la montura, también desde la barra.
- **El objetivo:** enemigos y animales salvajes, con `O`, `Ctrl+Q`/`Ctrl+E` o un toque sobre la silueta. Con arco, el clic
  cambia de objetivo y mantenerlo 1 s lo suelta. El personaje lo mira siempre y se pierde a los 25 m o tras 6 s sin verlo.
- **Descubrirte lleva tiempo:** un enemigo tarda 5 s de día, 7 de noche y 3 con la antorcha (menos de cerca); mientras, un
  «?» sobre él; al reconocerte, «!».
- **A cubierto:** `C` junto a un tronco, una roca, una peña o una ruina te pega a él y no te ven desde el otro lado; con el
  arco, `H` te asoma, disparas y vuelves.
- **Las cuevas:** cada guarida tiene la suya (de fieras, abandonada, de forajidos, de una tribu o un almacén del imperio).
  Se entra caminando por la boca: un vestíbulo, la bajada que no se sube a la Cisterna Magna y el anillo de recámaras
  por donde se sale. Adentro está oscuro: la antorcha y las de las paredes alumbran. `F` toma lo que hay (cofres, ánforas,
  armas, botín, vetas, huesos, nidos), enciende las antorchas y las fogatas, muestra las pinturas y libera a los
  prisioneros, que se unen a la tribu o te traicionan. Las habitadas tienen guardias que salen a la boca una vez por día.
- **Las partidas de antes** cargan igual: la décima casilla vacía y las cuevas sin tocar. Guardada adentro de una cueva,
  la partida aparece en la boca.

Pruebas: `--cubierto`, `--objetivo`, `--ir boca-forajidos` y `--cueva forajidos:0 --antorcha` (ver la «Captura automática»).

Las manos (v0.12.0, que no se publicó sola: sale con la v0.13.0), la primera fase del sistema táctico de las hojas ([docs/PLAN_TACTICO_Y_CUEVAS.md](docs/PLAN_TACTICO_Y_CUEVAS.md)):
- **Las teclas de las hojas:** `H` ataque, `I` parry, `J` bloqueo, `K` carga o patada. `Tab` abre el inventario, `L` el menú de acciones y `O` elige el objetivo (`Mayús+O`, el anterior). Desde la v0.14.0 son otras: `J` parry, `K` bloqueo, `L` carga o patada, `I` inventario y `Tab` acciones.
- **La espada y el escudo, por separado:** de serie, `1` la espada (otra vez, la enfundas), `2` el escudo (al brazo o a la espalda) y `3` el odre; cada uno se guarda sin tocar al otro. Los cuatro botones cambian con lo que tengas fuera: con el escudo solo, puñetazo, parry con el escudo (lo desvía y lo aturde con el canto), cubrirse y carga. Elegir el arco guarda solos la espada y el escudo.
- **Por la espalda y con un rehén:** `H` mata en silencio, `H` ejecuta al rehén e `I` lo empuja; `H` remata a un abatido.
- **Las partidas de antes** cargan igual y conservan su barra rápida: su casilla «sable y escudo» enfunda los dos, y `Alt+número` la cambia.

Pruebas: `--manos escudo|espada|nada` (la espada enfundada con el escudo en el brazo, el escudo a la espalda, o todo guardado).

Los bordes (v0.11.4), la fase 5 y última del diseño del agua ([docs/AGUA.md](docs/AGUA.md)):
- **Un muro de roca tras el canal del bosque:** del otro lado del canal se alza un muro de estratos levantados, de unos 120 m, en grises y ocres. Se ve desde la orilla, que quedó despejada, y desde lejos; no se alcanza.
- **El mar abierto:** en la costa se nada hasta una línea mar adentro. Más allá aparece una aleta que da vueltas cada vez más cerca: si no vuelves hacia la orilla, el tiburón muerde.
- **El jugador nunca muere:** tras la mordida, la pantalla se funde a negro y despiertas en la playa, herido en un muslo y con **secuelas**.
- **Las secuelas:** menos velocidad, y el aguante rinde menos (correr cansa más y se recupera más despacio). No se curan solas: el **curandero** las trata de a poco mientras estás en el campamento, y el **druida** las cura de una vez («Curar mis secuelas», por dos hierbas y una miel).

Pruebas: `--ir muro-canal` (el muro desde la orilla), `--ir mar --trampa tiburon` (la aleta) y `--ir mar --trampa mordida` (despertar en la playa con secuelas).

Cómo se ve el agua (v0.11.3), la fase 4 del diseño del agua ([docs/AGUA.md](docs/AGUA.md)):
- **El agua tiene su shader**, en la PC y en Android (GLSL 330 y GLSL ES 100, del mismo código). Si un teléfono no lo compila, el agua se ve como antes.
- **Los lagos se mecen:** el agua sube y baja unos centímetros, dos ondas se cruzan a la deriva y brillan donde coinciden.
- **Los ríos corren por su cauce:** la superficie avanza aguas abajo, más rápido en lo empinado y en los arroyos, y más lento con poca agua.
- **El mar trae olas:** el oleaje de alta mar y, en la costa, las olas que suben y se retiran con su línea de espuma.
- **La espuma:** en las orillas, en las rocas del agua (los cantos de los ríos, el basalto y los farallones del mar, los témpanos) y en los rápidos; y alrededor de quien vadea o nada: tú, la tribu, los enemigos y los animales.
- **Las cascadas:** la cortina baja, y al pie se levanta una bruma que se desvanece.
- **El CI prueba el shader de Android:** compila el juego para OpenGL ES 2.0 y lo dibuja con Mesa en cada PR.

Pruebas: `--ir cascada-pie` (la cascada de cerca), `--ir rapidos`, `--ir mar --dron 6`, `--ir meandro --trampa nado` (la espuma de quien nada) y `--sin-shader` (el agua de antes, como si el shader no compilara).

Hielo, nado y pesca (v0.11.2), la fase 3 del diseño del agua ([docs/AGUA.md](docs/AGUA.md)):
- **La tribu y los enemigos nadan:** vadean hasta el pecho y, más hondo, cruzan un río a nado (un lago o el mar los rodean, como antes). Nadando van más lento, con la cabeza afuera, y nadie dispara (cuerpo a cuerpo, sí). Los carros de guerra no entran al agua honda.
- **Los animales también:** cada uno vadea según su tamaño y nada más hondo. Un río lo cruzan a nado si huyen, cazan o siguen a la manada; pastando, lo rodean.
- **El hielo se rompe bajo todos:** un caballo rompe el hielo delgado más del doble de veces que una cabra. El animal que cae forcejea y sale asustado, o se ahoga. El enemigo que cae pierde el caballo, forcejea sin pelear, helándose, y sale huyendo (si lo abaten en el agua, se ahoga). El de la tribu que cae cerca de ti espera con la cabeza afuera a que lo saques (`F`, con el minijuego).
- **La pesca en el hielo:** con el **picahielo**, un objeto nuevo que va siempre en el equipo (también en las partidas guardadas), se abre un agujero delante (`L` → Acciones), sobre el hielo de un lago o un río hondo. Junto al agujero se pesca: acuden los peces de cerca, y con una lanza en la mano pican más. Los agujeros se hielan de nuevo durante la noche, y quien pisa uno cae al agua.

Pruebas: `--ir meandro --trampa nado` (la escolta cruza el río a nado hacia ti); `--dia 25 --ir lago` con `--trampa agujero` (sobre el hielo, junto a un agujero para pescar) o `--trampa hundido` (un compañero que rompió el hielo espera a que lo saques).

Las estaciones del agua (v0.11.1), la fase 2 del diseño del agua ([docs/AGUA.md](docs/AGUA.md)):
- **Los ríos del glaciar se secan con la helada:** corren de mediados de la primavera a mediados del otoño. En invierno queda su cauce de grava o de cantos, con unos charcos helados, y se cruza a pie. Los de la lluvia y los que salen de un lago no se secan: se hielan. Con poca agua, el nivel baja hacia lo hondo del cauce, y las cascadas de un río seco desaparecen.
- **Cada lago y cada río tiene su hielo:** los chicos (el lago del campamento, los oasis, los arroyos, los charcos) y los altos se hielan primero; los lagos grandes, los ríos grandes y el canal, de uno a tres días después, y se deshielan también después. El hielo que aguanta se ve blanco y con grietas, y se rompe bajo el jugador como antes.
- **El mar se hiela en la costa** al final del invierno, desde donde es bajo, y en la primavera se rompe en témpanos que flotan a la deriva. Mar adentro sigue abierto.
- **El glaciar avanza y retrocede:** su lengua cubre la morrena al pie del muro de hielo al final del invierno y se retira en el verano. La morrena no tiene pasto ni árboles.
- **Para construir** cuenta el agua de los cauces llenos: no se levanta nada en un cauce seco ni sobre el hielo.

Pruebas: `--ir lengua` (el pie del glaciar) y `--ir cascada-helada` (la cascada de un río que no se seca), con `--dia` para la estación (de 1 a 28: la primavera empieza el día 1, el invierno el 22).

El agua baja (v0.11.0), la fase 1 del diseño del agua ([docs/AGUA.md](docs/AGUA.md)):
- **Las alturas del diseño:** de mayor a menor, el altiplano, el desierto, la estepa, el bosque y la costa. Entre el altiplano y el desierto, y entre el altiplano y la costa, dos cordilleras.
- **Los ríos bajan por donde baja el agua:** nacen del deshielo del glaciar y de las lluvias, siguen la cota más baja y se juntan como raíces hasta el canal del bosque, el mar de los fiordos o el cañón del desierto. Trenzados en el altiplano y la costa, de meandros en la estepa, tributarios en el bosque, arroyos en todas partes. En el desierto no nace ninguno.
- **Cada lago llena una depresión** hasta su punto de desborde, y de ahí sale su río (en la estepa, el bosque, el altiplano y la costa; el desierto solo tiene oasis). Hay siempre uno cerca del campamento, que queda en una loma: el agua lo rodea.
- **Cascadas** donde el agua cae sin pendiente: una cortina de agua con espuma al pie (en invierno, helada).
- **Cómo se hace:** Priority-Flood (Barnes, 2014) y la suma del agua sobre una grilla de 40 m, en `src/sim/hydro.c`, con sus pruebas. Cada río sabe de dónde viene (la lluvia, el glaciar o un lago) y cuánto de su agua es deshielo: en la fase 2, los del glaciar se secarán en invierno.
- **Las partidas guardadas** cargan con el agua nueva; si el jugador quedó en agua honda, aparece en la orilla.

Pruebas: `--ir lago`, `--ir desborde`, `--ir cascada`, `--ir meandro`, `--ir trenzado`, `--ir arroyo` y `--semilla N --mapa-mundo mapa.png`.

La verificación (v0.10.9):
- **El combate, arreglado:** `Ctrl+Q` y `Ctrl+E` cambian de objetivo y `Q`/`E` solas vuelven a ser solo de la cámara (en la v0.10.5 hacían las dos cosas a la vez). El parry vuelve a subir suave, el desvío y el gancho al escudo recuperan su pose, y los guerreros de la tribu ya no levantan un parry en medio de su golpe.
- **Cline, Copilot y Claude Code:** el Codespace hace la primera versión de cada tarea, en su rama y con su PR; Claude Code la verifica, la corrige, la fusiona y publica la release. Las dos IA del Codespace tienen las mismas reglas (`.clinerules` y `.github/copilot-instructions.md`), y el PR trae la sección «Para Claude». Todo en `docs/GUIA_IA.md`.
- **Las guardas del CI** (`tools/ci/guardas.py`): frenan pruebas borradas o recortadas, archivos vacíos o falsos en `assets/`, texto roto, tipos repetidos, enums que crecen por el medio, archivos sueltos y versiones sin novedades. En el Codespace, el pre-push (`.githooks/`) además impide subir a `main` o a `claude/*`.
- **El Codespace roto, a salvo:** lo que tenía sin subir (el VAT de Copilot, el campamento nodal y el comienzo del agua) quedó en la rama `cline/rescate-codespace`, de archivo; `main` no se tocó.

Fabricar y reparar (`L`, pestañas Fabricar y Reparar): a mano, flechas (leña + plumas + pedernal → 5), virotes, piedras de honda, cuerda de tendones, ungüento (hierbas + miel), coraza de cuero y botas de fieltro, y lo de los oficios (más abajo, «Oficios, comercio y saqueo»); lo forjado pide herrero y horno. Los ingredientes se recolectan: matas de hierbas y pedernal en el campo (`F`), plumas de las aves y hueso y tendones de los demás animales al despiezarlos (`F`). Reparar: fieltro y cuero con pieles (sin pieles, se untan con grasa: devuelve menos); bronce, hierro y acero con herrero, horno (o la forja móvil) y metal.

Botín: los enemigos abatidos dejan una bolsa (su arma, su escudo, flechas, comida, a veces un amuleto y piezas de su armadura con el desgaste que tengan); `F` junto a ella guarda lo que quepa.

Mochilas:
- **Tamaños:** pequeña (15 kg, 12 huecos), mediana (25 kg, 18) o grande (40 kg, 28). La grande frena aun vacía.
- **`Mayús+G`:** deja la mochila (en la carreta o en el lomo de una mula, burro, camello, caballo o buey ensillado si están al lado; si no, en el suelo) y la recoge. Sin ella vas más ligero para pelear.
- **`U` sobre una mochila en el inventario:** cambias de mochila (lo que llevas tiene que caber).
- **La escolta lleva mochila:** las de quien esté a tu lado aparecen como contenedores en el inventario. Al disolver un campamento, la gente carga lo que quepa.

Animales de la tribu:
- **Comen.** Los herbívoros pastan solos si hay pasto. Con nieve hay que darles forraje: `F` corta hierba alta y los pastores lo juntan cada día.
- **Los carnívoros** comen carne o cazan presas cercanas cuando tienen hambre.
- **`F`** da de comer al animal hambriento que tengas al lado. Los pastores alimentan, con el acopio, a los que están en su campamento.
- **El hambre:** sobre la cabeza aparece un cuenco. Con mucha hambre adelgazan y al final se van y vuelven a ser salvajes.

Campamentos:
- **Fundar:** al levantar una tienda (`L`, «Instalar tienda») o un refugio lejos (más de 70 m) de los demás campamentos, nace uno nuevo. Hay que nombrar guardián a alguien de la escolta, que se queda a administrarlo.
- **Lo propio de cada campamento:** su acopio y su gente. Las obras las levantan los del lugar; fuera de todo campamento, la escolta.
- **Ubicar una obra:** al elegirla (`L` → Obras, o el guardián), la cámara sube sobre el campamento. La obra sigue al puntero, al dedo o a `WASD`; `Q`/`E` la giran, `Mayús` la alinea a una rejilla de 2 m. Verde: el sitio vale; rojo: no, y abajo dice por qué (fuera del campamento, en el agua, demasiado empinado o encima de algo). `Enter` o un clic sobre ella la coloca; `Esc` cancela sin gastar. Las cercas y los muros se marcan de un extremo al otro y se levantan por tramos de 4 m. Prueba: `--ubicar refugio|empalizada|muro|hoguera|totem|horno|bronce|acero|torre|corral|adobe|cabana|choza|taller`.
- **El guardián (`Enter` junto a él):**
  - ordenar obras con el acopio del campamento;
  - elegir quién sale de escolta;
  - reclutar gente nueva: alguien sale a buscarla con comida;
  - capacitar en un oficio: soldado, herrero, druida, orfebre, pastor, cazador o explorador;
  - ver el estado (gente, tareas, acopio y lo que vale en plata);
  - migrar: llevar el campamento a otro sitio;
  - disolver el campamento.
- **Tareas:** gastan recursos y ocupan gente. Avanzan más rápido con más gente sin tarea (hasta ×2) y mucho más con un maestro del oficio (+60 % cada uno).
- **Disolver:** se queman las estructuras (y las yurtas del campamento inicial). Lo del acopio se carga en la carreta y en las alforjas que estén cerca; lo que no cabe se pierde. La gente sigue al jugador.
- **El campamento inicial:** su guardián es el lugarteniente.

Migrar (v0.7.2):
- **Levantar el campamento (el guardián, «Migrar»):** desarman las yurtas, las tiendas y las chozas de fieltro y las cargan con el acopio. Las demás obras (pozos, hornos, corrales, cercas) quedan donde estaban.
- **La columna:** la gente del campamento te sigue como escolta, y el rebaño también, desde más lejos (hasta 60 m) y aunque estés quieto. Los que estaban de salida vuelven a la columna; los que despaches allí la alcanzan.
- **En marcha:** el acopio va con la columna. Lo usas desde el inventario, y de él comen la escolta y la columna. Si te desmayas, la columna te atiende ahí mismo. Si muere toda la columna, la caravana se pierde con su carga.
- **Plantarlo:** `Enter` junto al guardián, en un sitio seco y llano a más de 70 m de los demás campamentos. Las viviendas se arman en corro alrededor de un fogón, con la puerta hacia él, y la gente y el rebaño se quedan. Si es el campamento inicial, el fuego de la tribu pasa a ser ese fogón: ahí te llevan si te desmayas.
- **Los pastos de cada estación:** el pasto rinde según la región y la estación. La estepa rinde en primavera (y algo en otoño), las montañas en verano y el desierto en invierno. Con buen pasto, cada pastor junta 1 o 2 de forraje por día; con poco, el ganado del campamento pasa hambre. Al cambiar la estación, el guardián avisa en sus informes si conviene migrar.

Pruebas: `--hablar guardian`, `--fundar`, `--migrar marcha|plantar` (`plantar`: lo lleva 170 m y lo planta).

Oficios, comercio y saqueo:
- **Los oficios trabajan cada día** lo que sobra del acopio de su campamento, una tanda por persona y guardando una reserva: el cazador curte pieles (cuero) y talla puntas de hueso; el pastor hace fieltro con pieles de cabra; el constructor labra madera y hace adobe; el cocinero, velas de sebo; el curandero, ungüento; el orfebre, peines. Lo que hicieron sale en los informes del campamento.
- **Fabricar a mano (`L`, Fabricar):** cuero (2 pieles), silla de montar, brida, alforjas, aljaba, casco, brazales y grebas laminares de cuero; puntas y flechas de hueso, peine, piezas de arco (hueso y tendón) y el arco compuesto; velas, antorchas, queso seco, fieltro, madera labrada y adobe.
- **Obras duraderas:** casa de adobe, cabaña de troncos y choza de fieltro. Abrigan a más gente que un refugio y se desgastan menos (el adobe, como la piedra).
- **El valor:** todo se mide en plata, la moneda (50 g la unidad). El estado del guardián y el inventario dicen cuánto vale el acopio, y la leyenda de cada objeto, cuánto vale uno.
- **Comerciar (`Enter`):** junto a una tribu amiga o neutral, una aldea, una capital, un caravasar o una caravana (abajo aparece «Enter: comerciar con...»). Vendes lo que llevas encima, en las alforjas, en la carreta o en las mochilas de la escolta (`Mayús`: todo de una vez) y compras lo suyo (`Mayús`: cinco). Cada mercado vende lo propio y lo de su región; lo que abunda en la región vale menos (×0,7) y lo que escasea, más (×1,5). Te pagan el 80 % del valor y te cobran el 125 %.
- **Caravanas:** van y vuelven, al paso de los camellos, entre cada caravasar y la capital más cercana, con dos jinetes de escolta; se detienen a comerciar. **Asaltarla** baja 10 la relación con el reino: su escolta (dos jinetes, un bandido y un arquero) pelea y, vencida, la carga queda en el suelo (seda, especias, vino, plata, oro y una turquesa). La caravana vuelve a salir de su caravasar a los dos días.
- **Saquear:** un campamento rival cuyos guerreros ya salieron al paso se saquea con `F` junto a su fuego si no queda nadie en pie a 40 m: cuero, fieltro, carne seca, pieles y plata. Se rearma al alejarte 600 m.

Pruebas: `--comerciar raiz|vender|comprar|ciudad|cerca` (el mercado más cercano: con `--ir aldea`, `--ir tribu`...), `--comerciar caravana|asaltar|saquear|campos`.

Órdenes a la escolta (`Mayús+Y`):
- **Despachar:** marcas quiénes salen y eliges el destino: un campamento o un sitio marcado en el mapa (`M`). Al menos uno tiene que conocerlo (haber estado allí). Cuantos más lo conozcan, menos riesgo; también influyen la distancia, el tamaño del grupo y la noche.
- **El viaje:** parten a pie o a caballo, como iban contigo, y se pierden en el horizonte. Aparecen en el destino al llegar, pero solo sabes cómo les fue cuando vas allí: si hubo un percance, algunos llegan heridos y otros no llegan.
- **Mensajero:** lleva el pedido a un campamento que conozca y vuelve con refuerzos (la gente libre de allí, no el guardián). Tarda la ida y la vuelta hasta donde estés.
- **La gente aprende los sitios** por donde pasa y conoce su campamento.

Pruebas: `--ordenes`, `--despachar`.

Ropa y clima:
- **`P`, pestaña Ropa:** cinco capas (cabeza, cuello y cara, cuerpo, capa o abrigo, pies). Cada prenda abriga, da sombra contra el sol, frena la lluvia y algunas pesan.
- **Frío:** pieles y abrigos de oso, reno, lobo, tigre, puma, hiena o lana de cabra, gorros de piel y botas de piel de reno.
- **Sol y calor:** sombrero de ala ancha, pañuelo del desierto, túnica de seda blanca y manto blanco. El desierto quema de día (hasta +11°) y hiela de noche. Con calor te sofocas (más lento); con golpe de calor te desmayas y la tribu te lleva a la sombra. La sombra de las yurtas y el agua refrescan.
- **Escarmiento:** las pieles de depredador espantan. Al verte de cerca, el enemigo puede echarse atrás, y herido huye antes (los fanáticos casi no se inmutan).
- **Fabricar (`L`, a mano):** con las pieles del despiece (los depredadores, el reno y la cabra dan su piel), la lana de cabra (los pastores esquilan cada día) y la seda del botín de bandidos y jinetes.
- **La tribu se cambia sola** según el tiempo, con la ropa de su mochila y, en su campamento, la del acopio. Sin ropa adecuada pasa frío o calor (un copo o un sol sobre la cabeza) y baja la moral.

Prueba: `--ropa`.

El mundo ([MUNDO.md](docs/MUNDO.md)):
- **Una gran tierra casi redonda (4,8 km de radio, de borde fractal) con cinco regiones fijas:** la estepa en el centro (allí acampa la tribu), rodeada de ríos de meandros; el bosque de coníferas, muy tupido, al noroeste; el desierto al noreste; el altiplano glaciar al sureste; la costa de fiordos al suroeste. Cada una tiene su altitud media: la costa, la más baja; el altiplano, el más alto.
- **El borde:** el mar tras los fiordos, un gran cañón y un muro de estratos en el desierto, un muro de hielo en el altiplano y un canal sinuoso en el bosque, del que salen ríos tributarios. Del altiplano bajan ríos trenzados por lechos de grava. No se puede salir.
- **Texturas del suelo** low-res inspiradas en fotos de la estepa y del Altai (matas, pasto alto, tundra, grava, nieve, estratos, hielo), cada una un grafo de nodos a la manera de Material Maker (alturas que se iluminan): `arte/fuentes/texturas/terreno.json` y `tools/assets/nodos.py`.
- **El cielo:** el sol sale por el este y se pone por el oeste; la luna cambia de fase (14 días) y las estrellas giran alrededor del polo. Las nubes van a una altura fija y el viento las lleva; las cumbres altas las atraviesan y quedan envueltas (dentro de una nube, niebla). A lo lejos se ve el horizonte: montañas, muros y mar a ~2,4 km.
- **Cada partida nueva es otro mundo:** cambian los ríos, los lagos, las montañas, las fronteras entre regiones, los pueblos y las guaridas, siempre con las mismas reglas.
- **Reinos vecinos:** uno por región, con su capital amurallada y sus aldeas al estilo de la región; al llegar quedan en el mapa.
- **Guaridas:** de las fieras de cada región; cerca aparecen sus dueños.
- **Tribus nómadas:** las rivales salen al paso, las neutrales observan y las amigables te señalan sitios en el mapa.
- **Estructuras:** kurganes, balbales, piedras de ciervos, fortalezas, ciudades enterradas, caravasares, torres, ovoos, pozos y embarcaderos; al verlas quedan en el mapa.
- **Más vida:** arroyos, rocas, matas y flores; los animales rodean los lagos y beben desde la orilla.
- **Agua:** una malla continua con el nivel en cada vértice: los ríos bajan en pendiente, sin escalones ni huecos en la orilla; textura de ondas y espuma en rompientes y rápidos.
- **Pozos:** junto a un pozo (o la fuente de un caravasar) se bebe (N) y se llena el odre (L) con agua limpia, sin hervir.
- **Paisajes de cada región:** playas de arena volcánica negra con roqueríos de basalto, farallones y espuma en los fiordos; lechos de cantos rodados y rápidos en los ríos; farallones en estratos, torres de arenisca y creta blanca en el desierto; seracs y témpanos en el glaciar.
- **Voxeles:** las nubes son volúmenes de voxeles al modo de Nubis (perfil y erosión por ruido, luz del sol horneada) y las estructuras y casas son modelos de voxeles; las ruinas, erosionadas.
- **`F5` o `Ctrl+M`:** vista orbital del mundo entero (flechas: girar e inclinar).

Pruebas: `--semilla N` fija el mundo; `--ir lugar` lleva a `estepa`, `meandro`, `arroyo`, `bosque`, `canal`, `altiplano`, `trenzado`, `hielo`, `cumbre`, `fiordos`, `mar`, `desierto`, `muro`, `capital`, `aldea`, `guarida`, `tribu`, `rival`, `neutral` o a una estructura (`kurgan`, `caravasar`, `ovoo`…); `--camara inclinación` y `--rumbo grados` orientan la cámara; `--orbital [grados] [inclinación]`; `--mapa-mundo archivo.png` (con `--mapa-tam N`).

El agua:
- **La sed** baja con el tiempo, más con calor y corriendo. Con sed vas más lento y te cansas; con la sed a cero te desmayas y la tribu te lleva al campamento a beber.
- **La casilla del odre** (`3` de serie) **bebe** lo más seguro que tengas a mano: agua hervida, agua con vino, airag, cerveza, leche, vino y, al final, agua cruda. Si a tus odres les queda lugar, los llena en la orilla mirando al agua, junto a un pozo o de un recipiente con agua a mano (el acopio del campamento, la carreta, las alforjas: primero la hervida); llenos (o sin odre), bebes de allí. Cuenta solo lo que llevas encima: el agua del acopio no llena tus odres. Un odre del suelo, con `F`, va a la mochila.
- **Espíritus malditos:** el agua que corre por los suelos (ríos, lagos) puede traerlos, más con calor. Se incuban uno o dos minutos y luego dan fiebre: más lento, más sed, te cansas. Se van solos en unos minutos (antes descansando); las hierbas (`B`, sin heridas que vendar) los cortan.
- **Hervir el agua los elimina** (`L`, «Hervir agua», junto a un fuego, una leña). El alcohol también: la cerveza, el vino, el airag y el agua con vino son seguros. «Llenar el odre» en la orilla da agua cruda (3 tragos por odre).
- **El exceso de alcohol** emborracha: torpe (menos daño y peor puntería), fatigado y te tambaleas al andar. Se pasa con el tiempo.
- **Fabricar:** agua con vino (2 de agua y 1 de vino), airag (2 de leche) y cerveza de pan. El vino y la cerveza también salen del botín de jinetes y bandidos.
- **La tribu bebe cada día** del acopio. Si falta, del río cercano: hervida si hay leña (una cada cuatro); si no, cruda, y a algunos les caen los espíritus (fiebre: baja la vida y el ánimo). Sin agua cerca, pasan sed.
- **Los animales de la tribu beben** solos junto al agua. Con sed, una gota sobre la cabeza: llévalos al agua o dales de beber (`F` con agua); los pastores les dan del acopio. Con mucha sed se van.

Tatuajes, joyas y nivel:
- **Nivel:** subes peleando, cazando, fabricando, construyendo y domando.
- **Tatuajes:** `Enter` junto al druida (Ulagan, en el campamento).
  - Son permanentes: eliges motivo (lobo, ciervo, grifo, tamga, olas), grado (I, II, III; el III se bifurca en dos ramas que se excluyen) y zona del cuerpo.
  - La zona cambia a qué atributo va el bonus y cuánto pesa.
  - Tinta: carbón y hierbas (y miel en el tercer grado).
- **Joyas:** el orfebre (Altani, `Enter`) hace anillos (dos por mano), brazaletes, collar, aretes y hebilla.
  - Se hacen con metal (bronce, plata, oro: la potencia) y una piedra (el efecto).
  - Sin encantar no hacen nada: el druida las encanta con un efecto pasivo (un atributo) o activo (una habilidad), por hierbas y miel.
- **Piedras y metales:**
  - rompe rocas a golpes (la maza y el golpe pesado parten mejor);
  - `F` en los arrecifes de coral de los lagos;
  - cava trincheras;
  - criba en la orilla (`L`, «Cribar en el agua»);
  - el lingote de bronce sale del horno de bronce.
- **Habilidades activas:** `F2`, `F3`, `F4` (o `Ctrl+1`, `Ctrl+2`, `Ctrl+3`).
- **Menú de equipo (`P`):** pestañas Armadura, Joyas y Tatuajes (`Q`/`E`).

Pruebas: `--hablar druida|orfebre`, `--joyas`, `--tatuajes`.

Fauna: lazo (menú) para domar monturas o atar un depredador debilitado · `F` dar de comer al atado, despiezar un cadáver u ordeñar · `Mayús+F` sacrificar ganado · caminar cerca del ganado lo pastorea · golpear hacia el agua (o una flecha) pesca · `F` en una colmena con la antorcha encendida: miel. Prueba: `--lago` arranca en la orilla de un lago.

Al reclutar o tomar prisioneros, a veces aparece un gran guerrero por azar.

## Android

El port de Android ofrece la misma experiencia que en PC y **requiere teclado físico** (tablets o Chromebooks con teclado; ratón o mando opcionales). Si no hay teclado conectado, el juego se pausa con un aviso.

Los assets van en la raíz del AssetManager del APK (`aapt2 -A assets`): en Android `platform_asset_path()` quita el prefijo `assets/` (si no, no carga ninguna imagen ni modelo) y las partidas, minifotos y ajustes se leen y escriben con `fopen` en el almacenamiento interno.

Con teclados de tablet que no traen `Esc` ni teclas F, cada atajo tiene su alternativa con `Ctrl` (ver Controles); arriba, junto al minimapa, hay dos botones táctiles (pausa y controles), y abajo a la derecha, los cuatro botones de combate. Si la tablet no informa su teclado, basta pulsar una tecla o tocar el aviso para jugar igual. `Ctrl+D` abre el diagnóstico: versión de OpenGL, teclado detectado, última tecla recibida y assets que no cargaron (también en `adb logcat -s raylib`). Pruebas: `--tactil` muestra los botones en escritorio y `--diagnostico` abre el panel.

```bash
# Requiere Android SDK + NDK (ANDROID_SDK_ROOT, ANDROID_NDK_ROOT), CMake, Ninja y Java.
tools/android/build_apk.sh build-android/estepa.apk
adb install -r build-android/estepa.apk
```

El CI publica el APK como artefacto `estepa-android`.

**Releases:** al subir una etiqueta `vX.Y.Z` (o desde Actions → Release → Run workflow, con la versión de `VERSION`), `.github/workflows/release.yml` compila y publica en GitHub Releases el APK firmado y el zip de Windows. Las notas salen de `tools/release/notas.md`. Si el repo tiene en sus secrets una clave propia (`ESTEPA_KEYSTORE_B64`, `ESTEPA_KEYSTORE_PASS`, `ESTEPA_KEY_ALIAS`), firma con ella; si no, con la de desarrollo.

### Actualizaciones
Cada versión nueva **se instala encima de la anterior**, sin desinstalar y conservando los datos:
- Todos los builds se firman con la misma clave de desarrollo (`android/estepa-dev.keystore`); el script verifica la huella del certificado (`android/dev-cert.sha256`) en cada build.
- El `versionCode` es automático (minutos desde 1970), así que cada build supera a la anterior.
- La versión aparece en el HUD: `ESTEPA v0.1.0 (build N)`. Para cambiar la versión legible, edita el archivo `VERSION`.

La clave de desarrollo es solo para builds de prueba. Para publicar en Google Play se usará una clave de release guardada en los *secrets* de GitHub (`ESTEPA_KEYSTORE`, `ESTEPA_KEYSTORE_PASS`, `ESTEPA_KEY_ALIAS`).

## Captura automática

```bash
./build/estepa --screenshot captura.png --frames 60
./build/estepa --screenshot aviso.png --frames 60 --sin-teclado   # simula Android sin teclado
./build/estepa --galeria                                           # galería del inventario de assets
./build/estepa --dia 25 --minuto 14                                # noche de pleno invierno
./build/estepa --dia 23 --ir altiplano                             # glaciares en invierno
./build/estepa --dia 25 --lago --trampa rescate                    # minijuego: sacar a un compañero del hielo
./build/estepa --semilla 42 --mapa-mundo mapa.png                  # mapa general del mundo 42
./build/estepa --orbital 30 0.5                                    # vista orbital (grados, inclinación)
./build/estepa --pos 60 40 --enemigos bandidos --heridas            # combate y heridas
./build/estepa --enemigos bandidos --objetivo --tactil             # objetivo elegido (anillo) y botones táctiles
./build/estepa --agachado --camara 0.2                             # agachado (X), de perfil
./build/estepa --enemigos bandidos --espalda                       # a la espalda de un bandido (la daga)
./build/estepa --enemigos bandidos --rehen                         # con un bandido de rehén
./build/estepa --cubierto --enemigos bandidos                      # a cubierto junto a una roca (C)
./build/estepa --ir boca-forajidos                                 # la boca de un refugio de forajidos (y sus guardias)
./build/estepa --ir boca-abandonada-ladera --dron 7                # la abandonada con más desnivel, desde arriba (con -lado al final, de costado)
./build/estepa --ir boca-abandonada --explorar                     # F en la boca: «Explorando la cueva...» y adentro
./build/estepa --cueva tribu:pasillo3 --antorcha                   # a la mitad de un pasillo, con sus vueltas
./build/estepa --cueva forajidos:dialogo --antorcha                # adentro, ante un prisionero (--cueva-f: romper las cadenas)
./build/estepa --vista media                                       # la cámara a media distancia (cerca, media o lejos; N en el juego)
./build/estepa --ir asentamiento --vista lejos                     # los vestigios de un asentamiento antiguo
./build/estepa --edificios asentamiento                            # sus cuatro variantes de planta en cada región
```
