# El relevo entre Claude Code y Freebuff

Claude Code y Freebuff se turnan en el proyecto: cualquiera de los dos implementa, verifica, fusiona y publica, y
sigue lo que dejó el otro. Este archivo es el relevo: lo lee quien empieza y lo pone al día quien termina, en su
rama, antes de fusionar o de dejar algo a medias. Las reglas están en `AGENTS.md` («El relevo entre Claude Code y
Freebuff»), y el detalle, en [GUIA_IA.md](GUIA_IA.md), sección 2.

## Ahora

- **La versión:** v0.31.1, las texturas del protagonista con el flujo del usuario (lo pidió el 31/12, con su base
  texturizada con Hunyuan3D-2.1 en Hugging Face y la imagen de la que salió: «tomes como referencia este modelo, la
  textura y en base a ello establezcas un flujo de trabajo más exacto para re-texturizar los demás meshes», con menos
  resolución; desde `claude/scavenger-meal-prep-3f4kri`), con su PR y su release, con el OK del usuario:
  - La referencia, en `arte/fuentes/protagonista_4`. El paso a paso, en la skill `modelos`, «Texturizar una malla».
  - `tools/modelos/hunyuan_albedo.py` corre el mismo pintor en la CPU (13 GB de memoria, unos 10 minutos por malla): el
    albedo, sin la luz de la imagen y de todos los lados. En la malla del usuario da los colores de la suya (6 o 7 en
    CIELAB por vista). Ojo: la atención a la imagen de Tencent mezcla los valores del albedo y los del mapa metálico
    entre sus cabezas; sin los segundos, los colores salen pálidos (el cambio `salen`, en `CPU`).
  - El metal (los grises claros del albedo) toma tres cuartos de la luz que tiene en la imagen, por zonas (`grises`,
    `test_albedo_grises`): su albedo es claro, y sin reflejos el hierro se veía de yeso.
  - Las cuatro mudas con hoja de vistas llevan también su figura de espaldas, y las cuatro cabezas que usa el juego
    (`CABEZAS`) se pintan además de cerca (`<muda>_cabeza.glb`). Su pintada vale también para lo que mueve el tronco sobre
    el corte del cuello, como la solapa de un gorro (`caras_de_cabeza`).
  - `textura_de_albedo` (en `protagonista.py`) lo baja al juego: 256 px, bloques de 3 × 3 texeles, 24 colores por muda (9
    de la cabeza), la piel de todas en la de la base, y de un solo color las caras que el atlas deja de canto o tapa con
    otra. Lo prueban `test_albedo_hornear`, `test_protagonista_bloques` y `test_protagonista_albedo`.
  - `textura_de_imagenes` (el flujo de la v0.31.0: la foto, la hoja y `estilo_juego`) queda para una muda que todavía no
    tenga su pintada. `hunyuan_pintar.py` ya no pinta al protagonista.
  - **Un error de la v0.31.0, arreglado:** el corte del cuello de la muda de hierro caía en los ojos. Con otra cabeza se
    veían dos caras, y su casco sobre otro torso quedaba hundido. La escala de cada malla salía del borde de los hombros,
    que suben las hombreras y la piel; ahora, de la altura del mentón (`escala_por_menton`, `test_protagonista_menton`).
    La piel de los hombros queda con el torso (`HOMBRERA`, en `cortar`).
  - La gente (las 68 personas) sigue con el flujo de antes (`personajes.textura`, Hunyuan3D-2 Paint).

  Antes, la v0.31.0, el protagonista en ocho mudas, las mallas más livianas, el remate sin salto y la sombra de adentro
  de las yurtas (lo pidió el usuario el 30/12: «Optimize recently added meshes... Then, resume your tasks», después que
  adentro de las yurtas no se vea el suelo, en cualquier pendiente, y después seis mallas de Hunyuan3D y 21 imágenes para
  mejorar al protagonista; desde `claude/scavenger-meal-prep-3f4kri`), fusionada por el usuario (PR #236) y publicada (la
  release v0.31.0, con el APK y el ZIP de Windows):
  - el protagonista en ocho mudas (el usuario eligió «Ocho mudas»): las seis mallas y las 21 imágenes, en
    `arte/fuentes/protagonista_3` con su procedencia (`protagonista_3.json`), pintadas con Hunyuan3D-2 Paint
    (`hunyuan_pintar.py --protagonista`) y armadas por `tools/modelos/protagonista.py armar`:
    - la de cuero es ahora la coraza sobre la túnica (malla 23) con la cabeza del gorro de piel de la del torso desnudo
      (malla 20; `PIEZAS_DE`, `juntar`: el GLB lleva una textura por malla, dos materiales); la de hierro, la malla 25,
      con el frente de la figura de su hoja; y cuatro nuevas: el torso desnudo, el peto de bronce, la coraza sola y las
      láminas sobre el abrigo (`MUDA_DESNUDO` a `MUDA_LAMINAS`, al final del enum);
    - las espaldas, de las cuatro hojas de vistas (`figuras_de_hoja`, `completar`, `espalda_de_hoja`) y solo en lo que
      la malla y la hoja tienen en común (`ZONAS`, `CINTURA`, `RUEDO`); las mallas nuevas abren los brazos y las hojas
      los bajan: `brazos_como` los baja hasta que la silueta calza (de 0,46-0,63 a 0,83-0,85), y `personajes.textura`
      proyecta con esa pose (`v0_espalda`, `v0_frente`, `caja_espalda`; sin ellos, igual que antes para la gente). La
      hoja acolchada sale cortada por el borde de la imagen y con el brazo de la figura de al lado encima: va a la
      escala de su alto y sin los brazos;
    - el juego elige el torso por combinación (`src/sim/mudas.c`, `test_mudas_combinaciones`): la coraza de cuero sin
      ropa en el torso, la coraza sola; el peto de fieltro, el de bronce; las escamas sobre el deel de invierno, las
      láminas; los brazales sin nada en el torso, el torso desnudo (rango 1, bajo la ropa: los brazales no tienen
      modelo y bajo la ropa no se ven);
    - falta la túnica sola: no hay malla de ella (las imágenes de la túnica con botas o descalzo); con la túnica se ve la
      coraza encima;
    - pintado al estilo del juego (lo pidió el usuario: «The look is very off. Try painting the meshes again, in a
      lesser resolution texture style»): `estilo_juego` en `protagonista.py`, después de `personajes.textura`. Los
      texeles van de a bloques de 4 × 4 (como una textura de 64 px), con 16 colores por muda. La luz del render se va
      por carta y por capa: hacia la mediana de cada capa en su carta, así el pelo negro y el cuero que salió piel
      quedan como son. Pasa Kuwahara, los bloques sueltos se limpian, todo queda un 20 % más claro, y la piel va a la
      de la base donde la paleta tiene colores de piel (hoy, el torso desnudo y el bronce). La franja negra de los
      ojos es pintura de guerra de las imágenes, y queda. Lo prueba `test_protagonista_estilo`;
  - `tools/modelos/optimizar.py` (meshoptimizer; la skill `modelos`, «Optimizar lo importado») suelda los vértices
    repetidos, simplifica con el error acotado y medido de verdad, y ordena para la caché. El error es de 4 mm en la
    gente; en lo quieto, que se vuelve a hornear, el 0,15 % de la diagonal (nunca más de 2 cm). Lo que se corre más
    del doble queda fijo en la vuelta siguiente;
  - 124 de las 164 mallas desde el 20/12, de 404 573 a 322 444 triángulos y de 505 218 a 364 721 vértices. Con
    `--perf` (software), la plaza de la estepa baja de 46,0 a 38,8 ms por cuadro y la capital, de 48,0 a 43,0;
  - los `.inc` de murallas, naves, puentes y quemadas, rehechos (de 1 a 6 cm);
  - no se tocan:
    - los brutos, el esqueleto y los animales, que llevan la luz horneada cara por cara: `model_light.c` se la saca
      por cara solo sin índices;
    - el protagonista y los cuerpos de clase;
    - lo que gana menos del 8 %;
  - el remate sin salto, lo que quedaba de la v0.29.0: el que muere en el suelo (rematado con H, derribado o el
    legendario que prefiere morir) ya no se levanta con el clip de morir (4,5 s, de pie). Morir empieza en su último
    cuadro, fundido desde la pose de abatido (`anim_switch_start`, `test_morir_desde_el_suelo`);
  - adentro de las yurtas y la tienda, a la sombra: por la puerta y por el hueco bajo la pared (hasta 19 cm) se veía el
    pasto claro de afuera. Ahora llevan un piso oscuro (`src/sim/recinto.c`, `test_recinto_piso`): un círculo de 24
    lados un poco adentro de la pared (2 m en la común, 3,05 en la del jefe y 1,25 en la tienda, medidos con rayos), que
    copia los triángulos del suelo como se dibuja (la grilla de 2 m del terreno, o la de la loma del título) y así sigue
    cualquier pendiente. `props.c` lo arma una vez por yurta (96 lugares) y lo dibuja hasta 70 m de la cámara de la
    escena (`props_set_floor`, que fijan `main.c` y la pantalla de inicio). Lo ponen solos `props_draw_item` y
    `props_draw_item_matrix`; el campamento del comienzo y la galería, que dibujan su modelo por su cuenta, llaman a
    `props_draw_floor`. En la galería, una roca del terreno asoma adentro de la yurta común: la galería no aparta las
    rocas (en el juego, los lugares sí);
  - queda medirlo en la tableta (Ctrl+D). Los brutos y los animales se podrían aligerar rehorneando su color por
    vértice.

  Antes, la v0.30.0, los modelos del campamento y la pantalla de inicio (lo pidió el usuario el 29/12, después de
  la v0.29.0: seis mallas de Hunyuan3D con sus imágenes de Gemini, la malla del armero y el video de fondo; desde
  `claude/scavenger-meal-prep-3f4kri`), fusionada con el OK del usuario (PR #235) y publicada (la release v0.30.0, con
  el APK y el ZIP de Windows):
  - la pantalla de inicio (`src/game/title_scene.c`): el video del usuario de fondo (`assets/ui/fondo_titulo.gif`,
    320 x 180 a 12 cuadros por segundo, cada cuadro como índices de su paleta: 6 MB) y, como en la imagen de referencia
    del usuario (`arte/fuentes/titulo/imagenes/escena_referencia.webp`), la cima de una loma vista desde ella: la yurta
    grande, el armero con la aljaba, dos lanzas, dos arcos y el escudo del umbo, la fogata, piedras y hierbas, y un
    caballo negro ensillado de perfil en el borde (el estepario, teñido; la silla, con `fg_draw_saddle_item`). Los
    botones del título van al pie con la escena. Y el logo en 3D que se mece (`tools/modelos/titulo.py`,
    `assets/ui/logo.glb`). Sin el video, el título de siempre;
  - las yurtas común y del jefe, la tienda de cueros (la tienda ligera), la kibitka (la carreta-casa de las ciudades de
    la estepa: `ciudades.py` ya no trae la suya), la fogata y el armero (nuevo), traídos con
    `tools/modelos/campamento.py`: el color de cada pintada llevado al de su imagen (la ganancia del percentil 90) y
    `lowres --cascara` (cada texel, de lo que mira para su lado). Lo de tela y cuero, sin alisar;
  - la fogata del usuario en todos los fuegos de `hearth.c` (`hearth_set_base`), y la nieve del techo del campamento a
    la medida de la yurta nueva;
  - queda: `vehiculo.tierra.kibitka` sigue pendiente (no lo usa el código); la vista de perfil de la hoja del
    protagonista y el retrato del guerrero de hierro, solo como referencia.

  Antes, la v0.29.0, la gente con su cuerpo y los guerreros legendarios (lo pidió el usuario el 29/12: «carry on
  with peoples», lo que faltaba de la fase 3 de [PLAN_BIBLIOTECAS_Y_MONTURA.md](PLAN_BIBLIOTECAS_Y_MONTURA.md); desde
  `claude/scavenger-meal-prep-3f4kri`), con su PR (#233) y su release:
  - la gente de las tribus alrededor de su fogón (`ct_draw_camp_folk`), los presos de las cuevas de rodillas y
    encadenados (`draw_prisoner`), el auriga y el arquero del carro de guerra (`draw_chariot`) y los niños a su escala
    (`props_set_scale`, `ga_child`) en las plazas y en las tribus;
  - los guerreros legendarios (`gente_leyendas`, `src/game/leyendas_game.c`): de 6 a 16 por mundo, cada uno con su fuego.
    El hostil y el neutral son un enemigo nuevo (`ENEMY_LEGEND`; el neutral, `EN_CALM`); el amigo se suma con Enter; al
    vencido, F le ofrece sumarse, y el que se suma es un gran guerrero con su malla (`Champion.persona`). Lo hecho con
    cada uno, en `GameActions.leyendas`;
  - el salto de abatido a `morir` (el clip arranca de pie) ya pasaba al rematar con H a cualquier abatido; con el
    legendario que prefiere morir pasaba lo mismo. Lo arregla la v0.31.0.

  Antes, la v0.28.0, el protagonista por piezas (lo pidió el usuario el 28/12, con sus cuatro mallas y sus cuatro
  imágenes), con su PR y su release:
  - las cuatro mudas (la base, la de cuero, la acolchada y la de hierro), pintadas desde su imagen, armadas con un solo
    esqueleto y cortadas en cabeza, torso, piernas y pies con los bordes tapados (`tools/modelos/protagonista.py`); la
    ficha de las 256 combinaciones sale con `protagonista.py ficha <png>`;
  - el jugador viste cada pieza con la muda de lo que lleva puesto (`src/sim/mudas.c`, `props_set_mesh_mask`). El
    usuario eligió eso, que sea solo el jugador (la tropa y la gente siguen con sus 68 personas) y las armaduras: los
    cascos, los petos, las botas y las grebas. Los faldares, que no eligió, van a las piernas de su muda; si no los
    quiere, se sacan de la tabla de `mudas.c`;
  - los cascos rígidos, calzados en la cabeza nueva (`anclajes.inc`) y sin el moño; la coraza del culto, aparte; las
    corazas y las botas `@protagonista`, rehechas con `patron.py hacer`;
  - la holgura del jinete, fija en `jinete.py` (`HOLGURA` y `PELVIS`, las del protagonista de antes: el taparrabos nuevo
    tapa la entrepierna y no deja medirla); `humanoide.py` se niega a rehacer al protagonista.

  Antes, la v0.27.1, los restos en las cuevas, las posturas de los caídos y el lingote de cobre, con su PR y su release:
  las posturas de las ocho referencias del usuario (`yacer_*`), los esqueletos de las cuevas y de las celdas, el lingote
  de cobre y la marca de la veta en el mapa.
  Antes, la v0.27.0, los naufragios y los restos (desde `claude/scavenger-meal-prep-3f4kri`), con su PR y su release:
  de 16 a 18 naufragios por mundo en la orilla del agua abierta, con las piezas, el esqueleto y el escudo de mimbre, el
  pavés y la guja del usuario. Antes, la
  v0.26.0, lo de Freebuff revisado (desde `claude/scavenger-meal-prep-3f4kri`), con su PR y su release: trae los PR
  #223, #224, #226 y #227 de Freebuff, que se cierran con un comentario que lo enlaza. Antes, la
  v0.25.0, las texturas de la gente y los brutos (la parte 3 del pedido del 25/12, desde
  `claude/scavenger-meal-prep-3f4kri`), con su PR y su release; con ella salen la física del agua (#222) y la escena de
  la entrada a la cueva (#225) de Freebuff, fusionadas el 27/12. Antes, la v0.24.0, el agua estilizada (PR #219, de
  Freebuff), publicada el 26/12 con el APK y el ZIP de Windows, y la v0.23.0 (las armas de la gente, la segunda de las tres partes del pedido del 25/12, desde
  `claude/scavenger-meal-prep-3f4kri`) y la v0.22.0 (las monturas y los corrales, PR #220, con lo del PR #218 de
  Freebuff), publicadas el 26/12 con su release.
- **El protagonista con las referencias nuevas (Freebuff, 29/12, PR #234; seguido por Claude Code en el PR de la
  v0.29.0, desde `claude/scavenger-meal-prep-3f4kri`):** el usuario pasó dos imágenes y dos mallas para mejorar el diseño
  del personaje (la base, con el paño claro a la cintura, y la muda de cuero, con el chaleco sin mangas y el pantalón a la
  vista), y Freebuff rehízo con ellas la base y la de cuero. Claude Code trajo su rama y lo mejoró:
  - **las espaldas:** la base y la de cuero llevan su pintada de Hunyuan3D-2 Paint (`protagonista_2/pintadas/`), y la
    espalda de las cuatro mudas sale de la hoja de vistas que pasó el usuario después (`protagonista_2/imagenes/
    hoja_vistas.webp`, con el frente en pose A y el retrato del guerrero de hierro). Antes, la espalda era la imagen de
    frente espejada: el paño y la franja de los ojos en la espalda y la nuca. `personajes.textura` deja que una espalda
    exacta (`ESPALDA_EXACTA`) pinte sobre la pintada, y `protagonista.py` calibra su color contra el frente
    (`calibrar`). La variante 1 de la hoja es la muda de cuero vieja, con túnica: en la de cuero solo pinta el gorro y
    las piernas bajo la túnica (`zona_cuero`);
  - **el faldón:** `faldones` repartía entre la cadera y los dos muslos todo lo que quedaba a más de 10 cm del eje de la
    pierna, y eso agarraba el muslo grueso, el pantalón ancho, los gemelos y los talones: al patear, correr o montar se
    estiraban en puntas (también en la v0.28.0). Ahora solo lo de entre las piernas (`FALDON_ENTRE`) y sobre la rodilla
    (`FALDON_RODILLA`): de 494 a 933 vértices de faldón por muda, ahora de 172 a 303;
  - las pruebas nuevas `test_protagonista_faldon` y `test_protagonista_hoja` (`test_modelos.py`), y las capturas
    `protagonista_espalda` y `protagonista_espalda_hierro`. El PR #234 se cierra con un comentario que enlaza el de la
    v0.29.0.
- **Sigue:** lo que pida el usuario. De los planes, lo que queda abierto en [ROADMAP.md](ROADMAP.md):
  - los props y los cardúmenes (las armas y armaduras nuevas, el cofre como carga de los camellos, el pez de los
    cardúmenes; un galope de zancada más larga) y los asesinos, que todavía no existen como enemigos;
  - lo que queda de las hojas: las bestias terribles (el tipo B de cueva), la comida desde la barra, el gancho en las
    torres y la cuerda como tirolesa;
  - trepar árboles y rocas sin trepa (la fase 2);
  - lo que espera al usuario: el gruñido de la fiera de las cuevas (D11, un sonido que suba él) y los modelos de la
    lista de las ciudades ([MODELOS_CIUDADES.md](MODELOS_CIUDADES.md)).
- **La revisión de lo último de Freebuff (Claude Code, 28/12, pedida por el usuario):**
  - **lo fusionado:** el agua estilizada (#219) se ve bien; en la física del agua (#222), `flota_paso` medía lo hundido
    una sola vez por paso y ahora lo vuelve a medir en cada subpaso (el arrastre de la corriente, también); la escena de
    la entrada a la cueva (#225) cortaba la boca por el borde: la cámara mira más adelante cuanto más le falta al
    jugador para el umbral (`CAVE_CINE_CAM_TOWARD`) y queda a 6,2 m, y se salta con Esc, Enter, F, un clic o un toque
    (`cave_cine_skip`, con su aviso abajo a la derecha); prueba nueva, `test_cave_cine_skip`;
  - **lo abierto:** la lámina (#223) y los pasillos del caminante (#224) pasan sus pruebas y se ven bien (los pasillos
    más altos y con más vueltas; `cueva_pasillo` y `cueva_tipo_imperio_tunel`, rehechas); las llamas en gota (#226)
    se ven mucho mejor y no cuestan más (con `--perf` en `--incendio`: el dibujo, 30,7 ms antes y 28,4 después); en la
    fauna (#227), tres fallos arreglados: el cánido que escolta a un comandante atacaba a los otros enemigos; un lobo
    podía agarrarse a un jinete y quedar pegado al caballo (`FaunaHuman.mounted`: al jinete se lo muerde al paso y el
    agarre se suelta si monta); y `ANIMAL_SLEEP_SENSE` estaba sin usar (ahora el peligro despierta al que duerme junto
    a su cuenco). Además, no se entra a una cueva con un animal agarrado. Prueba nueva:
    `test_animals_canid_escort_rider_wake`; las capturas, en [CAPTURAS.md](CAPTURAS.md), «Las llamas y los cánidos».
- **La escena de la entrada a la cueva (Freebuff, PR #225, fusionado el 27/12; sale con la v0.25.0):** al pulsar F en la boca de cualquier
  cueva, a cualquier hora, se juega la escena antes de cargar la cueva (`src/sim/cave_cine.h/.c`: las fases y sus
  tiempos, la espada y la antorcha en cada mano, el paso delante de la boca al umbral y el negro; `src/game/cave_game.c`:
  la camara de costado y algo inclinada hacia la entrada, los clips `desenfundar`, `encender` y `acechar`, el negro y el
  fade-in adentro; `ga_set_forced_clip` en `src/game/actions_game.c` para el clip fijo del cuerpo). El mundo y el HUD
  esperan mientras dura, sin entrada del jugador. Prueba nueva: `test_cave_cine_entry`.
- **La física del agua (Freebuff, PR #222, fusionado el 27/12; sale con la v0.25.0), según las instrucciones del
  usuario:** `src/sim/corriente.h`
  (la corriente de los ríos y la deriva del viento, la misma que mueve la textura del agua; arrastra al jugador, a la
  tribu y a los enemigos al vadear o nadar), `src/sim/flotacion.h` (flotación multi-marca: Arquímedes, cabeceo,
  escora, amortiguación, el arrastre de la corriente y el sueño; las naves se mecen con las olas del shader) y
  `world_fall_curtain` (la cortina de las cascadas llega al agua que las recibe, sin rendijas). Pruebas nuevas:
  `test_water_current`, `test_buoyancy_equilibrium` y `test_waterfall_no_gap`. Los sistemas de agua de bloques y de
  malla gruesa de las instrucciones (CA, SWE por tuberías, chunks) no aplican: el mundo es analítico y no corre
  agua en tiempo real.
- **El pedido del 25/12, en tres partes** (animales → combate → texturas; un PR y una versión por parte, con la fusión
  y la release de cada una con el CI verde). Lo que contestó el usuario a las cuatro preguntas:
  1. el jugador también puede quedar desarmado si un enemigo le para bien el golpe;
  2. los brutos no son afectados por la parada (no se tambalean, no se abren y no sueltan el arma; su golpe entra como
     si la parada fuera a destiempo, y el rombo dorado no se enciende con ellos);
  3. los modelos que faltan (el escudo de mimbre `escudo.mano.mimbre`, el pavés `escudo.grande.paves` y la guja
     `arma.larga.guja`) los genera él con los prompts que le pasé; mientras, los NPC usan las armas que tienen modelo;
  4. un PR y una versión por parte.
- **Lo de la v0.22.0: las monturas y los corrales** (la parte 1; ver [GDD.md](GDD.md), «Fauna» y «Valor, comercio,
  caravanas y saqueo»):
  - **las razas** (`MountBreed`, `breed_def`, `mount_breed_for` en `src/sim/animals.c`): el caballo estepario (tres),
    el de guerra, el camello bactriano (dos), el dromedario, la mula y el burro (dos), cada una con su modelo del
    inventario; la del lugar sale de su id (la misma siempre): las caravanas en camellos, la mitad de guerra en las
    capitales y los ejércitos, la mitad mulas y burros en las aldeas, camellos en el desierto;
  - **las monturas con sus modelos** (`fg_draw_deco_mount`, con su AnimTrack por id, y `ga_draw_rider`, el jinete con
    la pelvis en el asiento): en los corrales de las ciudades (`draw_corral`), atadas en las tribus (`draw_tribe`), en
    las caravanas (los camellos, el mercader con su persona y la escolta a caballo), en los carros de guerra
    (`draw_chariot`) y bajo los de la tribu que parten a caballo (`trv_draw_world`); las cápsulas quedan de respaldo;
  - **comprarlas** (`market_mounts`, `mount_price` en `src/sim/trade.c`; la opción «Monturas» en
    `src/game/trade_game.c`): de 1 a 4 por día en las tribus, las aldeas, las capitales, los caravasares y las
    caravanas; la comprada sale mansa y ensillada (`Animal.breed`), con la casa en el campamento más cercano, y la
    misma visita no la vuelve a ofrecer (`GameActions.monturas_visita` y `monturas_vendidas`);
  - **los corrales** (`AnimalPen`, `Animal.penned`, `animal_pen_*` en `src/sim/animals.c`; `fg_set_pens` y la
    tranquera en `src/game/fauna_game.c`): los del campamento, leídos de los props en cada cuadro; F en la tranquera
    encierra a las monturas y al ganado que andan con el jugador (hasta 12), que rodean la cerca y entran por ella;
    F otra vez (o Mayús+F) los saca. Adentro pastan, beben, no siguen al jugador ni huyen y los cazadores no los cazan
    (`pick_target`, `target_valid`). La cerca choca con el jugador, tramo a tramo (`animal_pen_walls`, en
    `collide_player`), y deja de ser una obra para la cámara; la tranquera se cruza. Montar uno lo saca; el que se
    vuelve salvaje salta la cerca; sin el corral, quedan sueltos;
  - **un arreglo:** el lazo y la carne le daban al domado la casa del campamento inicial; ahora, la del más cercano
    (`fg_home_camp`);
  - **las pruebas:** `test_monturas_razas`, `test_monturas_mercado`, `test_corrales_cerca` y `test_corrales_encierro`,
    nuevas (las de la fauna llevan los dos campos nuevos de `FaunaCtx`); `--ir corral` y `corral-<región>`,
    `--comerciar monturas` y `montura-comprada`, y `--corral`; las capturas `monturas_*` y `corral_encerrados`, nuevas,
    y `mundo_caravasar`, rehecha (se ve un jinete de la escolta);
  - **Falta:** la gente de las tribus y la tripulación de los carros siguen siendo cápsulas (no se pidió); los
    animales no chocan con la cerca de afuera (rodean el corral para entrar, y adentro no salen).
- **Lo de la v0.23.0: las armas de la gente** (la parte 2; ver [GDD.md](GDD.md), «Salud, heridas y combate», y
  [MUNDO.md](MUNDO.md), «Las tierras quemadas»):
  - **las armas a la vista** (`ga_draw_npc_gear`, en `src/game/actions_game.c`): los enemigos y los de la tribu, en paz,
    con todo guardado (el arma al cinto o, la larga, cruzada a la espalda; el escudo y el arco, a la espalda) y, al
    pelear, con el arma en la mano (la lanza, de punta) y el escudo embrazado. La tribu, según su oficio y su id
    (`squad_arms`, en `src/sim/squad.c`); los enemigos, las de su tipo (`EnemyDef`). Lo que no tiene modelo se ve con su
    suplente (`inv_stand_in`, `ga_gear_shown`): el mimbre como el cuero, el pavés como el de láminas, la guja como la
    alabarda, los sables y las lanzas de metal como los de siempre, y lo mismo en las manos del jugador;
  - **la parada perfecta** (`melee_parry_quality`, `melee_parry_perfect`, `PARRY_PERFECT` 0,7: los últimos 75 ms):
    desarma, sea cual sea la parada; el rombo, blanco y ×1,5. El arma sale despedida 2,2 m atrás y a un costado
    (`drop_away`), y el desarmado, pasado el tambaleo, va a recogerla si está a menos de 8 m (`REARM_RANGE`);
  - **las paradas de la gente** (`melee_npc_parry`, `enemy_parry_skill`; la destreza de la tribu, en `squad_arms`):
    el enemigo para tu golpe de arma con un 70 % de su destreza (`PARRY_VS_PLAYER`) y, con calidad de 0,9 o más, te
    lo hace soltar (`player_drop_weapon`: cae a tus pies, la barra no lo empuña hasta recogerlo con F o tener otro,
    `GameActions.pl_dropped`); la escolta y los enemigos se paran entre ellos y, con 0,8 o más, desarman
    (`Npc.disarmed`; pasada la pelea, el de la tribu la recoge o saca otra). El escudo de la escolta se levanta el 40 %
    de las veces contra el golpe que le llega;
  - **los brutos** (`quemada_bruto_arma`, `QUEMADA_BRUTO_ESCALA` 1,6): la espada larga, el hacha, la maza o la
    alabarda, a dos manos; el mismo daño (30), pero cortan (la maza golpea). La parada no les hace nada
    (`player_parry`: quedas expuesto, como a destiempo), el rombo no se enciende (`cb_parry_cue`), la tribu no los
    para y ellos no paran;
  - **las armas tiradas** (`draw_lying`, en `src/world/props.c`): tendidas, el arma sobre su canto y el escudo de cara
    al cielo; F levanta las armas y los escudos de hasta 5 m (`item_takeable`), y los de hasta 3 m van atados a la
    mochila o a las alforjas aunque pasen de su medida (`item_strapped`); la pica y la lanza pesada, en brazos;
  - **las pruebas:** `test_parada_calidad`, `test_paradas_npc`, `test_armas_gente` y `test_armas_largas`, nuevas;
    `--armas pelea|bruto|suelo|perfecta|lanza|desarmado`; las capturas `armas_*`, nuevas, y `quemadas_bruto`,
    rehecha (el bruto, con su hacha);
  - **un arreglo de los documentos:** en el README, la sección de la v0.22.0 había quedado en medio de la de la
    v0.21.0 (entre sus puntos y sus pruebas); va arriba, con sus pruebas;
  - **Falta:** los modelos del escudo de mimbre, el pavés y la guja (los genera el usuario con los prompts que le
    pasé; cuando lleguen, se ven solos: el suplente es solo para lo que no tiene modelo); la gente de las ciudades y de
    las tribus sigue con lo de antes (la guardia, con la lanza en la mano).
- **Lo de la v0.25.0: las texturas de la gente y los brutos** (la parte 3; ver
  [PLAN_BIBLIOTECAS_Y_MONTURA.md](PLAN_BIBLIOTECAS_Y_MONTURA.md), «Lo hecho en la fase 3», y [MUNDO.md](MUNDO.md),
  «Las tierras quemadas»):
  - **la ficha de las 80 figuras** (las 68 personas, los 6 brutos, los 2 caídos, los 3 cuerpos base y el protagonista),
    de frente, de lado y de espaldas, antes y después, con su referencia, y la de las capas de color de las personas;
    se le mandó al usuario en PDF (no está en el repo);
  - **la gente** (`tools/modelos/personajes.py`; las 68, rearmadas sin volver a pintar): lo que no se ve de frente lee
    la pintada en su propio triángulo (`gemelas`; lo que no tiene gemela, del más cercano de cara al mismo lado:
    `color_pintado` con normales), así las espaldas claras ya no salen a manchas pardas (de #22 a #24); las manos, con
    el matiz y la saturación de la piel de la cara; la piel, solo en la cara, el cuello y las manos (`zona_piel`), y el
    cuerpo en `PIEL_CUERPO` (#60, #64, #66 y #67); el tono, de las manos en `PIEL_DE_MANOS` (los de cara tapada, #56 y
    #68). El velo de #27, la túnica de #56 y la camisa de #68 ya no son piel;
  - **los brutos** (`tools/modelos/brutos.py`): una textura de 256 px como la de la gente (`hornear`: el atlas de
    xatlas, la pintada leída con normales y la luz de su imagen por el mismo factor en los tres canales; la pintada
    salía un 20 a 25 % más oscura), sin el humo de los hombros texel por texel (`quitar_humo`), y la luz del sol en el
    color de los vértices, que el juego quita (`rigs.escribir` con textura). El alto, 2,7 m fijo (`ALTO`): leído del
    inventario, el de bronce bajaba en cada armado (2,68 a 2,62 m); vuelve a 2,68 y los seis salen idénticos;
  - **los triángulos rotos:** las agujas de las manos (86, de 55 cm a 1,3 m, en ocho mallas) ya las deja sin área
    `membranas`, y las mallas fuente tienen el orden de sus caras consistente (dar vuelta las que parecían invertidas
    lo rompía: eran pliegues). No hizo falta tocarlos;
  - **las pruebas:** seis nuevas en `tools/modelos/test_modelos.py` (56/56); las capturas `texturas_espalda` y
    `texturas_bruto`, nuevas, y `gente_persona`, `quemadas_bruto` y `armas_bruto`, rehechas;
  - **Falta:** el chaleco de #54 sigue verdoso por detrás (la pintada lo hizo así y la calibración no lo alcanza); las
    rayas pardas de la espalda de #26 son de la pintura de Hunyuan3D.
- **Lo de la v0.21.0: las tierras quemadas,** el bioma que pidió el usuario el 24/12 (lo que eligió: una mancha por
  región, el fuego que quema, los brutos con sus modelos y, antes, las laderas; ver [MUNDO.md](MUNDO.md), «Las tierras
  quemadas»):
  - **las manchas** (`SITE_QUEMADA`, `place_quemadas` en `src/sim/world.c`; `src/sim/quemadas.c`): una por región, de
    300 a 600 m, lejos de los pueblos y del campamento, con la fortaleza derruida de su cultura ardiendo en el medio;
    siete grietas de lava, hasta 40 focos que no se apagan y la quemadura (el jugador se desmaya y despierta al borde;
    los de la tribu pueden morir);
  - **lo que pidió el usuario el 25/12, con una vista de referencia más** (borde caótico, vegetación seca, suelo
    chamuscado, fuego eterno):
    - el borde a manchones (`world_quemada`): quemado del todo hasta 0,7 r − 30 m y, hasta 1,3 r, lenguas, manchones,
      manchas sueltas e islas, con la orla de lo chamuscado (`QUEMADA_SECO`: el pasto seco, la tierra tostada);
    - nada verde: el pasto seco (`FloraTuft.arid`) o carbonizado (`FloraTuft.quemada`); los árboles del terreno
      (`quemada_arbol_terreno`), ninguno en lo quemado del todo (`QUEMADA_SIN_ARBOLES`), carbonizados o secos en el
      borde; adentro, solo los retorcidos del usuario, según lo boscosa que es la región (hasta 64; el `Terrain` guarda
      sus troncos);
    - el suelo: las brasas de la ceniza (`qg_draw_glow`), los pedregales (`quemada_pedregal`, `A_ROCKY` en
      `src/world/terrain.c`), los senderos (`QuemadaSendero`: el camino por la puerta, al pueblo y al torreón; el
      `Terrain` los guarda para el color del suelo) y los troncos caídos (`QCOSA_TRONCO`, con sus brasas);
    - el fuego: hasta 16 focos en el frente que arde (`frente`), chispas que saltan del suelo, ceniza encendida que cae
      y el humo bajo (`ambiente`, tres efectos nuevos en `assets/efectos.tsv`) y el velo del humo (`qg_draw_niebla`);
  - **los módulos del usuario:** dieciséis mallas de Hunyuan3D con sus imágenes y, después, cuatro árboles con las
    suyas de Gemini (`arte/fuentes/quemadas`, con `quemadas.json`: qué imagen va con cada malla, por lo que se ve),
    pintados (`hunyuan_pintar.py --quemadas`) e importados (`tools/modelos/quemadas.py traer`, nuevo): once ruinas
    (`estructura.quemada.*`: la puerta, tres tramos de muro, el torreón, el cuartel, dos casas y tres torres), cuatro
    campos y cinco árboles (`mapa.quemada.*`). `quemadas.py` mide lo que choca de cada uno a la altura del cuerpo y lo
    escribe en `src/sim/quemadas.inc` (generado): la puerta, dos cajas con su paso libre; los árboles, su tronco; los
    campos, nada (se pisan, hundidos hasta su suelo). `ruinas()` los arma afuera del recinto: el arco de la muralla de
    afuera con la puerta en el medio y una torre en cada punta, el torreón del otro lado, el pueblo quemado, una torre
    de vigía y los campos; ni sobre las grietas, ni sobre un sendero, ni en ladera, ni donde ronda un bruto (en seis
    mundos, 30 manchas: la puerta en todas y todas con 8 ruinas o más). El `Terrain` guarda solo lo que choca y los
    senderos (`QuemadaChoques`), no las manchas enteras; pesa 926.608 bytes y ya no vive en la pila de `main()` (es
    `static`: la pila del hilo del juego es de 1 MB en Windows y en Android);
  - **los caídos y lo tirado:** los dos caídos del usuario (`utileria.restos.*`), de la sangre fresca a lo carbonizado,
    lanzas clavadas en todos los ángulos, escudos, espadas, carretas volcadas y estandartes de jirones;
  - **los brutos** (`ENEMY_BRUTE`, al final de `EnemyKind`; los seis del usuario, `personaje.bruto.*`, con los clips del
    cuerpo gigante, `src/world/props.c`): de 2 a 4 por mancha, 400 de vida y 30 de daño con un golpe lento; no huyen,
    no sangran y no se les gana la espalda; nunca salen de la mancha (`quemada_atar`); el vencido vuelve a los 10
    minutos, lejos del jugador. Lo que le falta para volver no se guarda en la partida: al abrir el juego, todos de pie;
  - **los animales:** los que no son carroñeros rodean las manchas y salen de ellas (`FaunaCtx.burnt`); los carroñeros
    (el lobo, el perro salvaje, la hiena y el coyote), con hambre, comen de los caídos (`FaunaCtx.carrion`);
  - **las pruebas:** `test_quemadas`, `test_quemadas_quema`, `test_quemadas_brutos`, `test_quemadas_ruinas`,
    `test_quemadas_fauna`, `test_quemadas_borde`, `test_quemadas_arboles`, `test_quemadas_pasto`,
    `test_quemadas_senderos` y `test_quemadas_frente`, nuevas; `--ir quemada-<región>` (y `-cerca`, `-bruto` y
    `-ruina-<n>`); las capturas `quemadas_*`, nuevas;
  - **Falta:** el tronco roto perdió en su malla la copa del árbol inclinado de su imagen (si el usuario manda otra); no
    hay zorro en el juego, así que no está entre los carroñeros; los caídos son los dos modelos del usuario (los
    soldados de la gente, en la rama nueva de abajo).
- **El agua estilizada (2026-12-26, `freebuff/agua-estilizada`):** en el shader del agua (`src/world/terrain.c`): la
  hondura mezcla de un turquesa claro y transparente en la orilla (se ve el lecho) a un teal oscuro y opaco en lo hondo
  (el mar conserva su `sea_tint`), dos capas de caústicas cruzan despacio en lo bajo y la espuma sigue jirones que laten;
  las cascadas tienen la cortina azul y traslúcida con jirones verticales de espuma en dos capas, banda y óvalo de
  espuma en la cresta, banda corta y óvalo de espuma texturada al pie, y anillos blancos anchos que se abren aguas
  abajo. En la cascada alta de la semilla 522315 (38,1 m de caída, `--ir cascada-pie`) se revisaron y ajustaron la
  cortina, la espuma de la cresta, la del pie y los anillos; también se revisaron la cascada ancha de la semilla
  142203 y la baja de la semilla 1206. Sin cambios en la simulación ni en las partidas guardadas. **Hecho:** PR #219
  fusionado en `main` con el CI en verde (Linux, Windows y Android), la v0.24.0 publicada con su release (el APK y el ZIP
  de Windows) y las capturas revisadas (el shader carga en GLSL 330 y GLSL ES 100).
- **Tierras quemadas más densas (PR #218, sale con la v0.22.0):** catorce grietas de lava (antes siete), hasta
  56 focos y hasta 56 ruinas por mancha (antes 24), aldeas y campamentos derruidos, torres y tramos sueltos; hasta 256
  árboles retorcidos (antes 64), a 5 m entre sí, y más troncos caídos; más refriegas, caídos y equipo tirado. Los
  `QCOSA_CUERPO` son ahora soldados con las cinco mallas de guerreros de la gente (`personaje.gente.p48` a `p51` y
  `p55`, en `quemada_soldado_id`), quietos en ocho posturas de los clips `morir`, `abatido` y `derribado`
  (`quemada_postura`), dibujados con `props_draw_item_track` (`src/game/quemadas_game.c`); los dos caídos del usuario
  siguen. Pruebas: `test_quemadas_cuerpos`, nueva, y umbrales de densidad en `test_quemadas_ruinas` y
  `test_quemadas_arboles`; `sim_tests` pasa. **Hecho:** PR #218 subido a `freebuff/f4f667bf17671bfd309433e3` con el CI en verde (Linux, Windows y Android; Linux compiló el juego e hizo las capturas) y las capturas de las tierras quemadas revisadas (densidad y soldados caídos en posturas, sin problemas visuales); no hay versión todavía.
- **Lo del PR #216** (fusionado el 24/12; sale con la v0.21.0): los trece modelos de las ciudades que subió el usuario el 24/12 (imágenes de Gemini y sus mallas de Hunyuan3D, sin color; ver
  [MODELOS_CIUDADES.md](MODELOS_CIUDADES.md), «Lo que ya llegó»). Cada malla, pintada desde su imagen con Hunyuan3D-2
  Paint (`hunyuan_pintar.py --murallas` y `--ciudades`, nuevo) e importada con su textura de 256 px (los edificios,
  con su color igualado al de su imagen: `tools/modelos/ciudades.py --traer`, nuevo):
  - **las piezas de muralla** (`tools/modelos/murallas.py`, que ahora descarta el fondo gris de las imágenes de Gemini
    al igualar el color; `src/sim/murallas.inc`, regenerado): en los fiordos, la torre redonda, la torre de la puerta
    (hueca: se pasa por su medio, con las hojas del portón de adobe; la guardia, delante) y, en la capital, el torreón
    en una torre de su línea (`CityLine.keep`, en `src/sim/army.c`; sin casas encima, `house_free`); en los fuertes de
    la estepa seca, dos terrazas de adobe que se suben por su escalera. Ver [MUNDO.md](MUNDO.md), «Las murallas»;
  - **los edificios** (`CITY_MODELS` y `draw_building`, en `src/game/city_game.c`): las casas del bosque, del altiplano
    y de los fiordos, la yurta (ahora también en las aldeas de la estepa), la carreta-casa, el granero sobre postes,
    el templo del fuego de piedra, el salón del jarl, el palacio de adobe y el cuartel de adobe, en lugar del kit. Cada
    casa de un modelo se achica lo justo para no pisar a sus vecinas, con 1 m entre ellas (`city_fit_houses`, en
    `src/sim/city.c`, con la caja de cada modelo: `props_model_box`): la casa larga de los fiordos, de 11 m, en el anillo
    de una aldea (una casa cada 9,8 m) se tocaba con las de al lado. Ver [MUNDO.md](MUNDO.md), «Las ciudadelas»;
  - **las pruebas:** `test_murallas_fiordos_terrazas` y `test_ciudades_casas_caben`, nuevas; `test_murallas` y
    `test_murallas_fuertes` cuentan las torres y las puertas con `muralla_es_torre` y `muralla_es_puerta`, con la pieza
    de cada región (las mismas comprobaciones). `--ir torreon-fiordos`, `terrazas-estepa`, `casas-<región>` y
    `palacio-<región>`; las capturas `ciudad_*`, `aldea_*`, `murallas_torre_redonda`, `ciudadela_fiordos_torreon` y
    `ciudadela_fuerte_terrazas`, nuevas;
  - **los tramos de muralla para las laderas** (lo pidió el usuario el 24/12, con dos capturas de murallas
    escalonadas en una pendiente: el adarve cortado y huecos al pie): primero, doce prompts de Gemini, tres familias
    (empalizada, piedra y adobe) de cuatro piezas (en pendiente, escalonada, el quiebre y el zócalo), en
    [MODELOS_CIUDADES.md](MODELOS_CIUDADES.md), «6. Los tramos de muralla para las laderas», con sus doce filas en
    `assets/inventario.tsv`. Después llegaron siete mallas (la empalizada en pendiente, las tres escalonadas y los tres
    quiebres: `arte/fuentes/murallas`, pintadas e importadas) y dos mejoradas: la empalizada y la torre de piedra, ahora
    redonda (su terraza, con el hoyo del medio rellenado y el parapeto 12 cm más fino por adentro, para el cuadrado de
    más de 3 m de lado que pide `test_murallas`). Cada tramo entre dos torres sigue el suelo (`tramo`, en
    `src/sim/murallas.c`): los muros en rampa de junta a junta (hasta 20 %: si no, se entierra la punta alta), la
    escalonada con sus quiebres donde el suelo sube como ella (en ocho mundos, tres, en los fiordos) y la empalizada de
    ladera donde la empalizada sube 4 % o más; ninguna pieza flota y el adarve no se corta. El dibujo inclina cada pieza
    (una cizalla, `draw_pieces` en `src/game/city_game.c`) y refleja las que bajan. Prueba nueva: `test_murallas_laderas`
    (en ocho mundos, 2116 muros y 1180 juntas sin escalón; ninguno flota más de 0,12 m; la rampa más fuerte, 21 %);
    `--ir escalonada-<región>` y `ladera-<región>`; las capturas `murallas_escalonada` y `murallas_ladera`, nuevas. Ver
    [MUNDO.md](MUNDO.md), «Las murallas»;
  - **las capitales y los fuertes, en llano** (el otro pedido del 24/12): `flat_settle` (`src/sim/world.c`) busca,
    cerca de donde cayó cada uno, el lugar de menos desnivel bajo su huella (`world_relief`): a menos de 600 m las
    capitales y de 300 m los fuertes y las fortalezas derruidas. La de los fiordos, en lo más llano de la costa, sin
    promontorio (lo eligió el usuario): el mar a 120 m en un cuarto de las direcciones. En ocho mundos, las capitales
    quedan con 2,8 m de desnivel como mucho (antes, hasta 17,6; la de los fiordos, de 4 a 8, antes de 23 a 34) y los
    fuertes, con 1,3 de media y 4,2 como mucho (antes, hasta 27). Generar el mundo tarda unos 0,3 s más. Prueba nueva:
    `test_ciudadelas_en_llano`; `test_capital_fiordos_costa`, con la regla nueva (la misma comprobación). Una junta de
    puente que caía justo en el borde de su tramo, con 2 cm de holgura (`PUENTE_JUNTA`, `src/sim/decor.c`). Ver
    [MUNDO.md](MUNDO.md), «Las ciudadelas»;
  - **la arquitectura, alisada** (el tercer pedido del 24/12: lo rugoso de la piedra, en la textura):
    `lowres.py --alisar 0.25` (`modelos.py traer --alisar R`) aplana lo rugoso de menos de 25 cm y conserva las aristas
    (`alisar_aristas`, el filtro bilateral de normales); el relieve que aplanó queda horneado en la textura, y la luz va
    por esquina, cortada en las aristas de más de 35°. Así, las piezas de muralla y los nueve edificios
    (`ciudades.py`); sin alisar, las hojas de los portones, la escalera de madera y la terraza (alisada, su primer
    escalón subía de 0,47 a 0,77 m). Los puentes, sin tocar. `test_alisar_aristas`, nueva en `test_modelos.py`. Ver
    [MUNDO.md](MUNDO.md), «Las murallas»;
  - **las fuentes del bioma de las tierras quemadas** (el bioma fue en su propio PR, después de este, como eligió el
    usuario: arriba): sus ocho vistas (`arte/fuentes/mundo/quemadas`) y las siete mallas de Hunyuan3D y
    siete imágenes de Gemini de los brutos y de los caídos (`arte/fuentes/quemadas`, con `quemadas.json`: qué imagen
    va con cada malla, por lo que se ve). Lo que eligió: manchas por región, cada una sobre la suya; el fuego quema (al
    jugador no lo mata); los brutos con su esqueleto y sus clips; los caídos, con variantes de color, y limpiar los
    bultos que dejó el humo de los hombros en las mallas;
  - **Falta:** los modelos que siguen en la lista; de las laderas, la pendiente de piedra y la de adobe y los zócalos
    (llegaron sus imágenes, sin malla; del zócalo de adobe, nada); alisar los puentes, si el usuario quiere.
- **Lo de la v0.20.1** (lo pidió el usuario el 24/12; ver [MUNDO.md](MUNDO.md), «Las ciudadelas» y «Los campos»):
  - **la gente de las ciudades y de los fuertes, con los modelos de personajes** (`src/game/city_game.c`: `folk`,
    `guard`): la persona y los colores de cada uno salen de su id y su papel (`ga_person`, como la tropa), con su clip
    (quieto, caminando al paso de 0,9 m/s del clip, charlando, carpiendo con su azada) y la lanza de la guardia en la
    mano. Cada uno guarda su clip en un lugar propio por su id (`FOLK_SLOTS`). A más de 75 m (45 en Android), el cuerpo
    articulado. Costo medido con el GL por software del contenedor (`--perf`, la plaza del kanato): los lugares, de 20 a
    28 ms por cuadro, y la piel, de 0,9 a 2,9 ms;
  - **los campos, rehechos** (las «aras» que el usuario veía como figuras verdes): lomos y surcos que siguen el suelo
    como se dibuja, un cultivo por región con su estación (brotes, espiga, maduro, rastrojo con tresnales, invierno),
    arrasado, la linde de cada región (pirca, cerca, acequia), un espantapájaros en uno de cada tres; el pasto silvestre
    no crece adentro (`VegClearing` admite un rectángulo; `ct_field_clearings`). `--ir campos-<región>`;
  - **la capital de los fiordos, en la costa** (`fjord_cape`, `src/sim/world.c`): en un promontorio de la costa de su
    región (desde el 24/12, en lo más llano de la costa: arriba), con su calzada de losas (`draw_causeway`). Arma el mundo en ~0,2 s en vez de ~0,15 s. Prueba nueva:
    `test_capital_fiordos_costa`;
  - **la lista de los modelos que faltan** para las ciudades, con un prompt de Gemini para cada uno:
    [MODELOS_CIUDADES.md](MODELOS_CIUDADES.md), y sus 33 filas nuevas en `assets/inventario.tsv` (pendientes);
  - **Falta:** los modelos de la lista, cuando lleguen (y decirle a la ciudad que los use en lugar de los kits).
- **Lo de la v0.20.0: las ciudadelas del mundo,** por cultura y región ([PLAN_CIUDADELAS.md](PLAN_CIUDADELAS.md); ver
  [MUNDO.md](MUNDO.md), «Las ciudadelas»):
  - cada capital, su línea (`CityLine`, `city_line_plan` en `src/sim/army.c`): el anillo de la estepa (el de antes), el
    óvalo del bosque, la cresta del altiplano, el promontorio de los fiordos y el doble recinto del desierto. El asedio
    entero usa la línea de cada ciudad (`city_line_*`); las funciones de antes son las del anillo;
  - las piezas, por cultura (`src/sim/murallas.c`): la empalizada en la estepa y el bosque, la piedra (con torres de
    piedra) en el altiplano y los fiordos, el adobe en el desierto (con su recinto de adentro); las escaleras de cada
    cultura (`city_line_stair`), las del bosque derechas hacia adentro (`MurallaPieza.variante` 1);
  - el interior (`city_layout`): yurtas (el modelo) en la estepa; casas sueltas en las demás, en fila entre los dos
    muros en el desierto; el templo del fuego, solo en las aldeas; el foso de la estepa y del bosque (color del suelo,
    `terrain_foso`); las rocas ya no caen en los pueblos;
  - los fuertes, de su región (`muralla_sitio`): el octógono de adobe en la estepa seca, el óvalo de empalizada en el
    bosque, seis torres de piedra en el altiplano y los fiordos, el cuadrado en el desierto;
  - las pruebas: `test_ciudadelas`, nueva; `test_murallas` y `test_murallas_fuertes`, con los valores de la regla
    nueva (las mismas comprobaciones). `--ir ciudadela-<región>` y `fuerte-<región>`; las capturas `ciudadela_*` y las
    de las murallas, rehechas.
  - **Falta:** los modelos del usuario (la lista, en [MODELOS_CIUDADES.md](MODELOS_CIUDADES.md)): entran a medida que
    lleguen. El paso elevado de los fiordos salió en la v0.20.1 (arriba).
- **Lo de la v0.19.0: las murallas modulares del usuario.** Subió 8 mallas de Hunyuan3D (sin color) y 9 imágenes (en
  `arte/fuentes/murallas`, con su procedencia en `murallas.json`). Siete son distintas (`hy3d-model_7` y
  `hy3d-model_8` son el mismo archivo; la `hy3d-model_11`, la torre de madera, llegó después); faltan las mallas de la
  torre redonda de piedra y de la escalera de piedra y adobe. Lo que decidió el usuario:
  - **Dónde:** las murallas de las capitales (sin tocar lo que ya anda: puertas, antemuro, escalas, trepa, asedio y
    guarnición), fuertes nuevos con guarnición en cada región y las fortalezas derruidas, armadas con las piezas.
  - **Solo modelos:** la mezcla de vóxeles y modelos en las murallas «se ve rara»; nada de torres de vóxeles. La
    escalera de madera, en todas las regiones.
  - **Las texturas:** más realistas, aunque de baja resolución.
  - **El adarve:** se camina subiendo por las escaleras, el jugador y parte de la guarnición, de guardia arriba.
  - **Las torres:** se entra por su puerta con F, como a una cueva, y se sube a lo alto.
- **Lo hecho de las murallas** (ver [MUNDO.md](MUNDO.md), «Las murallas»):
  - las siete mallas, pintadas con Hunyuan (`hunyuan_pintar.py --murallas`) y cortadas en dieciséis módulos
    (`tools/modelos/murallas.py`: muros enteros y cortos, los portones con su hueco de 3 m y sus hojas aparte, las tres
    torres y la escalera), importados y medidos en `src/sim/murallas.inc`;
  - las torres, todas modelos: la de adobe en el desierto, la de piedra en el altiplano (la malla de la de adobe,
    pintada desde la imagen de la torre redonda) y la de madera en las demás (girada 180°, con el vano de su puerta en
    el zócalo: `murallas.vano`). Su puerta, las hojas de un portón de 2,2 m; los muros llegan a su cuerpo
    (`MurallaForma.cuerpo`). El kit de vóxeles (`src/sim/buildkit.c`) quedó como estaba;
  - cada módulo con su textura horneada de 256 px (128 en las hojas): `lowres.py --textura` (`modelos.py traer
    --textura N`), con el atlas de xatlas (nuevo en `tools/modelos/requirements.txt`) y la luz en el color de los
    vértices;
  - las cinco capitales, de piezas por región (`muralla_capital`, en `src/sim/murallas.c`), con el adarve y las
    escaleras que se caminan, los guardias arriba y las torres con F (sube a la terraza; la trampilla, baja);
  - `CITY_GATE_HALF`, de 3 a 1,5 m (el hueco del portón). `--ir muralla-<región>`, `adarve-<región>`,
    `torre-<región>`, `fuerte` y `fortaleza`;
  - los fuertes con su guarnición (`SITE_FORT`, al final de los sitios con su azar: dos en la estepa y uno en cada
    otra región) y las fortalezas derruidas, de piezas rotas (`muralla_sitio`);
  - las pruebas: `test_murallas` y `test_murallas_fuertes` (y las dos del orden de los sitios, al día: los fuertes van
    después de las ruinas) en `sim_tests`; `test_murallas`, `test_murallas_vano` y `test_convertir_textura` en
    `test_modelos.py`.
- **Lo que falta de las murallas,** si el usuario lo pide: que la guarnición de los fuertes pelee en guerra (hoy hace
  guardia), las mallas de la torre redonda y de la escalera de piedra, y las casas de adentro de las capitales, que
  siguen de vóxeles (no hay modelos de ellas).
- **Lo de la v0.19.1: el bosque desde arriba,**
  con las seis vistas aéreas del usuario como referencia (`arte/fuentes/mundo/bosque`; ver [MUNDO.md](MUNDO.md), «El
  bosque desde arriba»):
  - rodales cerrados y claros de pasto (`world_forest_open`): los árboles, tupidos en los rodales y sueltos en los
    claros; el suelo de agujas a la sombra o el prado; helechos o pasto y flores;
  - senderos de tierra (`world_trail`): curvas de nivel de dos ruidos, locales, sin una red guardada;
  - el agua: playas de cantos del lado de adentro de las curvas, cantos en las orillas, bloques junto a las
    cascadas y el hielo nevado en invierno. Los ríos y los lagos no se movieron;
  - `--ir claro`, `sendero`, `lago-bosque` y `curva`; `test_bosque_claros`, `test_bosque_senderos` y
    `test_bosque_agua`, nuevas.
  - Lo que no se hizo: las cascadas en escalones de roca (cambia el relieve) y ríos más sinuosos (movería los
    puentes y los lugares).
- **Las ciudadelas, lo que pidió el usuario:** desde sus seis vistas aéreas (`arte/fuentes/mundo/ciudadelas`), con
  atención a las escaleras, las torres, los adarves y el interior. Lo que decidió:
  - **Cuáles:** las del mundo (las capitales y los fuertes), no una que construya la tribu.
  - **Por región:** en la estepa, el anillo de madera con foso, yurtas y fogón en el medio; en el bosque, la
    empalizada ovalada de troncos con sus casas de troncos; en el altiplano, la de piedra sobre la cresta nevada; en
    los fiordos, la de piedra en el promontorio, con torres redondas y paso elevado; en el desierto, el doble recinto
    de adobe junto al oasis. La de adobe con terrazas y tinajas, para los fuertes de la estepa seca.
  - **El interior:** con los modelos que mande el usuario, a medida que lleguen; mientras tanto, las casas de hoy (las
    yurtas ya son modelo).
- **Lo de la v0.18.12** (lo pidió el usuario: «Supports must not be stacked»): la pila alta y el cimiento cortado de su
  fuste; en cada junta de un puente, una sola pila, sin estirar, y debajo de la alta los cimientos hasta el fondo
  (`soporte`, en `src/sim/decor.c`).
- **Lo de la v0.18.11** (decidido con el usuario):
  - **Las naves:** mercantes de visita, cada 3 días en un puerto y cada 5 en un muelle (`navega_mercante`).
  - **Los reclutas:** marineros contratados con plata (`navega_marineros`, «Contratar marineros» en
    `src/game/trade_game.c`), guardados por visita (`GameActions.nave_visita` y `nave_contratados`).
  - **Los puertos:** los embarcaderos de la costa y también los muelles del mar, los lagos y el canal (con naves más
    chicas y menos que ofrecer).
  - **El mercado:** lo del mar siempre (`MARKET_PUERTO`); con la nave amarrada, lo de tierras lejanas (`MARKET_NAVE` y
    `MARKET_NAVE_CHICA`).
  - **Pendiente, si el usuario quiere:** que los animales busquen el puente para cruzar, y ensanchar los trenzados.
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

- **2026-12-31 · Claude Code · `claude/scavenger-meal-prep-3f4kri` (la v0.31.1):** el usuario fusionó el PR #236 y publicó la v0.31.0 el 30/12, y pidió, con su base texturizada con Hunyuan3D-2.1 en Hugging Face y la imagen de la que salió, un flujo más exacto para texturizar las demás mallas, con menos resolución que la suya. Guarda la referencia en `arte/fuentes/protagonista_4`; hace `tools/modelos/hunyuan_albedo.py` (el mismo pintor en la CPU, medido contra su textura) y con él pinta las ocho mudas y, de cerca, las cuatro cabezas que usa el juego; `protagonista.py` saca de ahí la textura del juego (`textura_de_albedo`). De paso arregla un error de la v0.31.0: el corte del cuello de la muda de hierro caía en los ojos, y con otra cabeza se veían dos caras (`escala_por_menton`). Suma cinco pruebas a `test_modelos.py`, rehace las 11 capturas del protagonista y pone al día los documentos (el paso a paso, en la skill `modelos`, «Texturizar una malla»). Con el OK del usuario, va a `main` en su PR y se publica. Pendiente: la gente (68 personas) sigue con el flujo de antes; con este serían unas 11 horas de pintura en la CPU, si el usuario lo pide.
- **2026-12-30 · Claude Code · `claude/scavenger-meal-prep-3f4kri` (el PR #236, de la v0.31.0):** lo pidió el usuario: el protagonista se veía «very off», y que lo pinte de nuevo con una textura de menos resolución, más acorde al juego. Prueba en el juego siete variantes: bloques de 4, 6 y 8; paleta por capa o común; regiones planas. Elige bloques de 4 × 4 y 16 colores por muda, y lo hace `estilo_juego` en `tools/modelos/protagonista.py`: la luz del render se va por carta y capa, pasa Kuwahara, se limpian los bloques sueltos, un 20 % más clara, y la piel va a la de la base donde la paleta la tiene. Suma `test_protagonista_estilo`, rehace las ocho mudas y las 11 capturas del protagonista, y pone al día los documentos. Ojo: para comparar variantes en el juego, la carpeta necesita una copia del ejecutable, no un enlace, porque los assets se leen junto al ejecutable real (`platform_asset_path`). Pendiente: el OK del usuario para fusionar y publicar la v0.31.0.
- **2026-12-30 · Claude Code · `claude/scavenger-meal-prep-3f4kri` (el PR #236, ahora de la v0.31.0):** lo pidió el usuario: seis mallas de Hunyuan3D y 21 imágenes para mejorar al protagonista; eligió ocho mudas y todo en el PR #236. Guarda las fuentes en `arte/fuentes/protagonista_3` con su procedencia, las pinta con Hunyuan3D-2 Paint y rehace `tools/modelos/protagonista.py` (ocho mudas, la de cuero con dos mallas, las espaldas de las cuatro hojas con los brazos bajados como en ellas: `brazos_como`, y `v0_espalda`, `v0_frente` y `caja_espalda` en `personajes.textura`); `src/sim/mudas.c` elige el torso por combinación (`test_mudas_combinaciones`); cuatro filas nuevas en el inventario. Las pruebas de `test_modelos.py` de las hojas y las mudas pasan a las hojas nuevas y a las ocho (`test_protagonista_hoja`, `test_protagonista_mudas`; la de la hoja vieja se reemplaza: la hoja vieja ya no se usa) y se suma `test_protagonista_brazos`. Falta la túnica sola (no hay malla) y el OK del usuario para fusionar y publicar.
- **2026-12-30 · Claude Code · `claude/scavenger-meal-prep-3f4kri` (el PR #236, de la v0.30.1):** lo pidió el usuario: que adentro de las yurtas no se vea el suelo, en cualquier pendiente. Hace `src/sim/recinto.c` (el piso oscuro de adentro: el círculo recortado por los triángulos del suelo como se dibuja) con `test_recinto_piso` (en una ladera y en dos suelos de matas, a 0,2 mm de su triángulo y sin huecos), y lo dibuja `props.c` en las yurtas común y del jefe y en la tienda. Las capturas de antes y después (el campamento del comienzo, la aldea de la estepa, la pantalla de inicio y la galería): la puerta, oscura. Pendiente: el OK del usuario para fusionar y publicar.
- **2026-12-30 · Claude Code · `claude/scavenger-meal-prep-3f4kri` (el PR #236, de la v0.30.1):** lo pidió el usuario: optimizar las mallas recientes sin perder detalle. Hace `tools/modelos/optimizar.py` (meshoptimizer, con el error medido de verdad y la vuelta que fija lo que se corre de más) y lo pasa por las 164 mallas desde el 20/12: escribe 124 (−20 % de triángulos, −28 % de vértices). Rehace los `.inc`, suma `test_optimizar`, la versión 0.30.1 y sus documentos. La verificación completa, en verde, y las capturas de antes y después, iguales. Después retoma lo pendiente: el remate sin salto (el que muere en el suelo queda tendido; `test_morir_desde_el_suelo`, y la secuencia del legendario 11 antes y después). Pendiente: el OK del usuario para fusionar y publicar, y medirlo en la tableta.
- **2026-12-30 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** con el OK del usuario, fusiona el PR #235 (squash, 73e236e) y publica la release v0.30.0, con el APK y el ZIP de Windows. Pendiente de esta tarea: nada; lo que queda abierto, en «Ahora».
- **2026-12-29 · Claude Code · `claude/scavenger-meal-prep-3f4kri` (el PR #235, de la v0.30.0):** la pantalla de inicio rehecha como pidió el usuario, con su imagen de referencia: la cámara en la cima (el borde de la meseta, más cerca detrás del caballo), la yurta y el armero cerca y grandes, el armero con la aljaba, dos lanzas, dos arcos y el escudo del umbo, la fogata y la leña, piedras y hierbas (las de la vegetación), y el caballo negro ensillado de perfil, mirando el río (`fg_draw_saddle_item`, nuevo). Con la escena, los botones del título bajan al pie y el lema queda bajo el logo (`title_menu.c`). Pendiente: el OK del usuario para fusionar y publicar.
- **2026-12-29 · Claude Code · `claude/scavenger-meal-prep-3f4kri` (el PR de la v0.30.0):** con el OK del usuario, fusiona el PR #233 y publica la v0.29.0; después, los modelos del campamento (las yurtas común y del jefe, la tienda de cueros, la kibitka, la fogata y el armero del usuario, pintados y traídos con `campamento.py`; `lowres --cascara`; la fogata en todos los fuegos con `hearth_set_base`) y la pantalla de inicio que pidió el usuario con su video (`title_scene.c`: el video de fondo, la loma con la yurta, el armero con armas y el caballo negro, y el logo en 3D). Pruebas: `test_hornear_cascara`, `test_campamento` y `test_titulo`. Pendiente: el OK del usuario para fusionar y publicar.
- **2026-12-29 · Claude Code · `claude/scavenger-meal-prep-3f4kri` (el PR de la v0.29.0):** trae la rama de Freebuff (PR #234, que se cierra enlazándolo) y mejora al protagonista: la pintada de Hunyuan3D-2 Paint de la base y la de cuero, la espalda de las cuatro mudas desde la hoja de vistas del usuario (con el color calibrado contra el frente; en la de cuero, el gorro y las piernas), y el faldón solo entre las piernas y sobre la rodilla (antes el muslo, los gemelos y los talones se estiraban en puntas al patear, correr o montar). Dos pruebas nuevas en `test_modelos.py` y dos capturas de espaldas. Pendiente: el OK del usuario para fusionar y publicar la v0.29.0, y su OK al plan de los seis modelos nuevos que pasó (la fogata, las dos yurtas, la tienda de cueros, la kibitka y el logo en 3D de la pantalla de inicio), ya pintados con Hunyuan3D-2 Paint fuera del repo.
- **2026-12-29 · Freebuff · `freebuff/protagonista-referencias`:** las referencias nuevas del protagonista que pasó el usuario (la base, con el paño claro a la cintura, y la muda de cuero, con el chaleco sin mangas sobre los brazos desnudos) en `arte/fuentes/protagonista_2/`, y el protagonista rehecho con ellas: la base y la muda de cuero salen de ahí (textura de su imagen de frente y espalda espejada, sin pintada), la acolchada y la de hierro siguen de `arte/fuentes/protagonista/`; `protagonista.py armar` rehace los cuatro GLB, `patron.py hacer` los seis `@protagonista` y `anclajes.inc`, y las capturas `protagonista_base`, `_hierro`, `_mezcla`, `_rigido` se rehacen con la nueva `protagonista_cuero`. `guardas.py`: 0 errores (1 aviso, `tools/modelos/protagonista.py`). Pendiente: el OK del usuario para fusionar y publicar.
- **2026-12-29 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la gente con su cuerpo y los guerreros legendarios (v0.29.0), después de fusionar y publicar la v0.28.0 (PR #232) con el OK del usuario. La gente de las tribus (dos que conversan, el guardia y dos niños), los presos de las cuevas de rodillas y encadenados, el auriga y el arquero del carro de guerra, y los niños a su escala en las plazas y en las tribus. Los legendarios: `gente_leyendas` (de 6 a 16 por mundo en seis semillas, con nombres distintos; armar la lista cuesta de 1,4 a 11 ms, una vez por mundo), `ENEMY_LEGEND` y `EN_CALM` al final de sus enums, `src/game/leyendas_game.c` (el fuego, el amigo con Enter, F al vencido) y, en la partida, `GameActions.leyendas` y `Champion.persona`. Para mirarlos, `--ir leyenda[-hostil|-neutral|-amigo|-<n>][-cerca]`, `--hablar leyenda[-sumar]` y `--leyenda-vencida <cuadro>`. Prueba nueva: `test_gente_leyendas_mundo`. Pendiente: el OK del usuario para fusionar y publicar.
- **2026-12-29 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** el protagonista por piezas, con las cuatro mallas y las cuatro imágenes del usuario (v0.28.0). `tools/modelos/protagonista.py` las pinta, las arma con un solo esqueleto y las corta en cabeza, torso, piernas y pies, a la misma altura y con los bordes tapados (256 combinaciones). El jugador viste cada pieza con la muda de lo que lleva (`src/sim/mudas.c`). Los cascos rígidos y las corazas y botas `@protagonista` salen de nuevo con `patron.py`. `jinete.py` queda con la holgura fija y `humanoide.py` ya no pisa al protagonista. Pruebas: `test_mudas_por_lo_puesto` y cinco en `test_modelos.py`. Pendiente: el OK del usuario para fusionar y publicar.
- **2026-12-28 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** las posturas de los caídos, con las ocho referencias que pasó el usuario (v0.27.1, en el mismo PR y la misma release, como pidió): `tools/modelos/posturas.py` hace ocho clips quietos del cuerpo común y del de la mujer (`yacer_*`: seis tendidas y dos sentadas, ya apoyados en el suelo; la del que cae sobre un madero queda para más adelante); los esqueletos yacen en las seis tendidas y en la del final de `morir` (`restos_postura`); los soldados de las tierras quemadas suman las seis (1109 de 1623 con las semillas 1206, 7 y 42); el preso de la celda, ahora sentado y encogido contra el muro (tendido no cabía); uno sentado contra la pared en la mitad de las abandonadas (131 de 263 con cuarenta semillas, `CDEC_SKELETON_SEATED`); los lugares `--ir quemada-<región>-caidos` y `--cueva abandonada:esqueleto_sentado`, las capturas `restos_sentado` y `quemadas_caidos`, y las de los restos, rehechas. Pruebas nuevas: `test_cuevas_esqueleto_sentado`, `test_posturas_caidos` y `test_posturas` (`tools/modelos/test_modelos.py`). Sigue: lo de «Ahora».
- **2026-12-28 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** lo que quedó afuera de los naufragios, decidido por el usuario (v0.27.1): esqueletos en el suelo de las cuevas abandonadas (el primero junto al derrumbe bajo el agujero; las 15 de las semillas 1206, 7 y 42 tienen) y de algunas guaridas (19 de 61), y el preso que murió en su celda vacía (20 de 32 celdas vacías en las abandonadas, 18 de 53 en las habitadas), tendidos con su medio en su lugar (`ng_draw_esqueleto_tendido`); el lingote de cobre (vale 11, se funde en el horno de bronce con 2 de mineral y 1 de carbón, y lo cargan los pecios); la marca de la veta en el mapa, arreglada; la hierba que tapa los restos, documentada como a propósito; y las tareas C1 a C16 de las cuevas, marcadas como hechas en el ROADMAP. Pruebas nuevas: `test_lingote_cobre` y `test_cuevas_esqueletos`. Sigue: lo de «Ahora».
- **2026-12-28 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** los naufragios y los restos, pedido del usuario con sus mallas y sus imágenes (v0.27.0). Las nueve mallas y diez imágenes, en `arte/fuentes/naufragios` y `arte/fuentes/props` con su procedencia; pintadas con `hunyuan_pintar.py --naufragios`. El escudo de mimbre, el pavés y la guja (enderezada), con `patron.py`. El esqueleto, con el del cuerpo común (`brutos.py esqueleto`, `person_class`), tendido solo en las cinco posturas de los caídos del todo (`RESTOS_POSTURAS`). Los naufragios (`place_wrecks`, `world_river_open`, `world_lake_open`): de 16 a 18 por mundo, en seco con el agua alta (`WORLD_WRECK_FLOOD`), con sus esqueletos, sus ánforas y su botín, que F registra una vez (`naufragios_game.c`, `GameActions.naufragios`); los restos de las ruinas, sin nada encima (`restos_en_sitio`, `bk_site_variant`), y uno de cada cuatro caídos de las tierras quemadas. Pruebas nuevas: `test_naufragios_mundo`, `test_naufragios_restos_botin` y `test_restos_ruinas`. Las capturas, en CAPTURAS.md. Queda para decidir: los restos en las cuevas.
- **2026-12-28 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la revisión de lo último de Freebuff, pedida por el usuario: trae sus PR #223, #224, #226 y #227 y los arregla y completa. La escena de la cueva (#225) se salta (Esc, Enter, F, clic o toque; `cave_cine_skip`) y encuadra la boca entera; la flotación (#222) vuelve a medir lo hundido en cada subpaso; en la fauna (#227), la escolta ya no ataca a los demás enemigos, nadie se agarra a un jinete (`FaunaHuman.mounted`) y el peligro despierta al que duerme junto a su cuenco (`ANIMAL_SLEEP_SENSE`); no se entra a la cueva con un animal agarrado. Pruebas nuevas: `test_cave_cine_skip` y `test_animals_canid_escort_rider_wake`; capturas nuevas (`cueva_escena`, `llamas_fogata`, `llamas_antorcha`, `fauna_agarre`) y dos rehechas. Con el OK del usuario: el PR, la v0.26.0 y su release, y los cuatro PR de Freebuff cerrados con un comentario que lo enlaza. **Falta:** la lámina no se ve en `--ir trenzado` (ahí no hay celdas a ras): mirarla en un banco de grava en verano.
- **2026-12-28 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la parte 3 del pedido del 25/12, las texturas: la ficha de las 80 figuras antes y después (en PDF, al usuario); las 68 personas rearmadas sin volver a pintar, con lo de atrás leído en su propio triángulo de la pintada, las manos del tono de la cara y la piel solo donde va; los seis brutos con su textura de 256 px, con la luz de su imagen y sin el humo de los hombros, y el de bronce otra vez de 2,68 m. Con la v0.25.0 y su release, que llevan también la física del agua (#222) y la escena de la cueva (#225) de Freebuff. Sigue: revisar y mejorar lo último de Freebuff (los PR #223, #224, #226 y #227 y lo fusionado), que pidió el usuario el 28/12.
- **2026-12-28 · Freebuff · `freebuff/fauna-combate`:** lo que pidio el usuario despues del primer PR: solo los canidos domesticados y las fieras domadas de tierra duermen junto a su cuenco (`animal_sleeps_at_bowl`); los canidos salvajes (ferales) y demas predatores sociales cazan y rondan el mundo en manada (rumbos de 25–110 m, hambre 0,35; los solitarios siguen territoriales); con ventisca o tormenta (`climate_harsh`), los animales de tierra (tambien los de la tribu lejos del jugador) se guarecen en cuevas, rocas y bajo arboles (`MODE_SHELTER`, `terrain_shelter_near`, `FaunaCtx.harsh`/`FaunaCtx.shelter`). Pruebas: `test_animals_canid_sleep_escort_howl` al dia y nueva `test_animals_pack_roam_and_shelter`. **Falta:** el CI y el OK del usuario para fusionar el PR.
- **2026-12-27 · Freebuff · `freebuff/llamas-fuego`:** las antorchas, lámparas, flechas encendidas, puertas en llamas y fogatas dejan las esferas y los conos y usan `hearth_draw_flame` (`src/world/hearth.c`): lenguas en gota por capas, de la roja de fuera al corazón casi blanco, que tiemblan y se doblan con el viento o la corriente; la antorcha del jugador y la de los guardias de noche (`src/game/actions_game.c`), las lámparas del imperio (`src/game/cave_props.c`) y de barro (`src/game/cave_scene.c`), la punta de las flechas encendidas (`src/game/combat_game.c`), las puertas y techos que arden (`src/game/city_game.c`) y los incendios (`src/game/disasters_game.c`); las fogatas y antorchas de pared ya usaban la cola de `hearth.c` y ahora también pasan por las lenguas en gota. Compila y las pruebas de simulación y `guardas.py` pasan; capturas miradas (antorcha en la cueva y de noche, entrada a la cueva, antorcha de pared, lámpara, brasero, fogata de campamento y de cueva). **Falta:** el PR y su CI; sigue: lo de «Ahora».
- **2026-12-27 · Freebuff · `freebuff/cueva-entrada`:** la escena de la entrada a la cueva, pedida por el usuario: al entrar a cualquier cueva, a cualquier hora, desde un costado y algo inclinada hacia la boca, el jugador desenfunda la espada con una mano, enciende la antorcha con la otra y se acerca con cautela hasta el umbral; el cuadro se funde a negro y ahi carga la cueva, con un fade-in adentro. Los tiempos y las manos en `src/sim/cave_cine.c` (prueba `test_cave_cine_entry`); la camara, los clips y el negro en `src/game/cave_game.c` y `src/main.c`; el clip fijo del cuerpo con `ga_set_forced_clip` en `src/game/actions_game.c`. **Falta:** el CI (Linux, Windows y Android), revisar las capturas de la escena (dia y noche, y los cinco tipos de cueva) y la fusion con el OK del usuario. Sigue: lo de «Ahora».
- **2026-12-27 · Freebuff · `freebuff/cuevas-caminante`:** los túneles del caminante al azar (`build_walker` en `src/sim/caves.c`): cada pasillo no-bajada lo cava un caminante sesgado al destino, con los tramos rectos de salida y llegada de todos los pasillos reservados (`CavePlan`), y la planta queda más honda (`CAVE_DEPTH_MIN` 26 a 36 m) y más alta (`CAVE_ROOM_HEIGHT` 12, `CAVE_WALL_HEIGHT` 8, `CAVE_CORRIDOR_HEIGHT` 3,8, `CAVE_VEST_HEIGHT` 4,4); la huella de los objetos de la v0.13 no cambia. Prueba nueva: `test_cave_walker`. Falta: el CI, revisar las capturas y la fusión con el OK del usuario.
- **2026-12-27 · Freebuff · `freebuff/agua-lamina`:** la lámina de los ríos sobre el terreno: `world_river_film` (`src/sim/world.h`, hasta 15 cm del suelo al agua: los bancos de grava del trenzado quedan 12 cm) y `mesh_water` (`src/world/terrain.c`) dibuja la celda que descartaba como una cara a 5 cm del suelo, con el color y la corriente del río, y con 25 cm de hondura mínima en el shader (agua baja traslúcida, con caústicas, sin espuma de orilla). Prueba nueva: `test_river_film`. **Falta:** el CI, revisar la captura del trenzado en verano y el OK del usuario para el PR y la fusión. Sigue: la parte 3 del pedido del 25/12, las texturas (v0.25.0), y los tres modelos que genera el usuario.
- **2026-12-26 · Freebuff · `freebuff/agua-fisica`:** la física del agua según las instrucciones del usuario (física del agua en `src/sim/`, sin raylib): la corriente (`corriente.c`, hasta 1,4 m/s aguas abajo por el cauce, la deriva leve del viento en lagos y mar, quieta en lo seco y en lo helado; la usa también la textura del shader) arrastra al jugador, a la tribu y a los enemigos al vadear o nadar; la flotación multi-marca (`flotacion.c`: Arquímedes por cuatro marcas, cabeceo, escora, amortiguación, sueño y arrastre) hace mecerse a las naves con las olas del shader; la cortina de las cascadas (`world_fall_curtain`) llega al agua que las recibe, sin rendijas. Pruebas nuevas en `tests/test_main.c`: `test_water_current`, `test_buoyancy_equilibrium` y `test_waterfall_no_gap` (sim_tests compila sin avisos con `-Wall -Wextra -Wpedantic` y pasa en local). **Falta:** el CI (Linux, Windows y Android), revisar las capturas del agua en el CI o en el PC y la fusión con el OK del usuario. Sigue: la parte 3 del pedido del 25/12, las texturas (v0.25.0), y los tres modelos que genera el usuario.

- **2026-12-26 · Freebuff · `freebuff/agua-estilizada` (#219):** el agua estilizada: en el shader del agua (`src/world/terrain.c`) la hondura mezcla de un turquesa claro y transparente en la orilla al teal oscuro y opaco en lo hondo (el mar conserva su `sea_tint`), dos capas de caústicas cruzan despacio en lo bajo (el hielo las apaga) y las cascadas tienen la cortina azul y traslúcida con jirones verticales de espuma en dos capas, banda y óvalo de espuma en la cresta, banda corta y óvalo de espuma texturada al pie, y anillos blancos anchos que se abren aguas abajo (la helada, quieta y sin espuma ni anillos). Revisado con GLSL 330 y GLSL ES 100 y capturas de `--ir meandro`, `desborde`, `mar`, `rapidos`, `cascada-pie` (semilla 522315) y `--sin-shader`. Con la v0.24.0 y su release, que pidió el usuario. Sigue: la parte 3 del pedido del 25/12, las texturas (v0.25.0), y los tres modelos que genera el usuario.
- **2026-12-26 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la parte 2 del pedido del 25/12, las armas de la gente: los enemigos y la tribu con sus armas y sus escudos a la vista (guardados en paz, en la mano al pelear; la tribu, según su oficio), con el suplente de lo que no tiene modelo (también en las manos del jugador); la parada perfecta, que desarma; los enemigos y la escolta que paran y desarman, también al jugador, y el arma que cae y se recoge; los brutos con sus armas grandes, a los que la parada no les hace nada; las armas largas que se levantan con F. Con la v0.23.0 y su release. Falta: la parte 3 (las texturas) y los tres modelos que genera el usuario, en «Ahora».
- **2026-12-26 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la parte 1 del pedido del 25/12, las monturas y los corrales: las monturas con sus modelos y sus razas en las ciudades, las tribus, las caravanas, los carros y los jinetes que parten; comprarlas por plata en las tribus, las aldeas, las capitales, los caravasares y las caravanas; los corrales del campamento (F en la tranquera encierra o saca; adentro pastan, beben, no se alejan y no los cazan; la cerca choca); y la casa del domado en el campamento más cercano. Con la v0.22.0 y su release. Falta: las partes 2 (el combate) y 3 (las texturas), en «Ahora».
- **2026-12-26 · Freebuff · `freebuff/agua-estilizada`:** el agua estilizada según las instrucciones del usuario: en el shader del agua (`src/world/terrain.c`) la hondura mezcla de un turquesa claro y transparente en la orilla a un teal oscuro y opaco en lo hondo, con dos capas de caústicas que cruzan despacio en lo bajo y la espuma de siempre; las cascadas tienen la cortina azul y traslúcida con jirones verticales de espuma en dos capas, banda y óvalo de espuma en la cresta, banda corta y óvalo de espuma texturada al pie, y anillos blancos anchos que se abren aguas abajo. En la cascada alta de la semilla 522315 (38,1 m de caída, `--ir cascada-pie`) se revisaron y ajustaron la cortina, la espuma de la cresta, la del pie y los anillos; también se revisaron la cascada ancha de la semilla 142203 y la baja de la semilla 1206. `terrain.c` compila sin avisos y el shader pasa GLSL 330 y GLSL ES 100 (glslang). **Hecho:** PR #219 subido a `freebuff/agua-estilizada` con el CI en verde (Linux, Windows y Android) y las capturas revisadas (GLSL 330 y GLSL ES 100); no hay versión todavía.
- **2026-12-25 · Freebuff · `freebuff/f4f667bf17671bfd309433e3`:** las tierras quemadas más densas: catorce grietas, hasta 56 focos y hasta 56 ruinas (con aldeas y campamentos derruidos, torres y tramos sueltos), hasta 256 árboles retorcidos a 5 m y más troncos, refriegas y equipo tirado. Los `QCOSA_CUERPO` pasan a soldados con las cinco mallas de guerreros de la gente en ocho posturas quietas (`quemada_soldado_id`, `quemada_postura`, `props_draw_item_track`); siguen los dos caídos del usuario. `test_quemadas_cuerpos`, nueva, y umbrales de `test_quemadas_ruinas` y `test_quemadas_arboles`; `sim_tests`: 2.539.299 comprobaciones, 0 fallos; guardas: 0 errores. Falta: subir la rama, abrir el PR, ver el CI y mirar las capturas del juego.
- **2026-12-25 · Claude Code · `claude/scavenger-meal-prep-3f4kri` (#217):** las tierras quemadas, el bioma nuevo: una mancha por región que arde para siempre, con la fortaleza derruida en el medio, las grietas de lava, los focos y la quemadura; los dieciséis módulos y los cuatro árboles del usuario, pintados e importados (`tools/modelos/quemadas.py`, `src/sim/quemadas.inc`) y armados alrededor (la muralla de afuera con su puerta, el torreón, el pueblo, las torres y los campos); los caídos y lo tirado; los brutos (`ENEMY_BRUTE`) atados a su mancha; los animales que la rodean y los carroñeros que comen de los caídos. Después, lo que pidió el 25/12: el borde a manchones, nada verde (solo los árboles retorcidos), las brasas, los pedregales, los senderos y los troncos caídos, y el fuego eterno con sus chispas, su ceniza y su humo. Con el PR #216 (fusionado), la v0.21.0 y su release, que pidió el usuario. Falta: lo de «Ahora».
- **2026-12-24 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** los tramos de muralla para las laderas, con las siete mallas que llegaron (las escalonadas, los quiebres y la empalizada de ladera) y dos mejoradas (la empalizada y la torre de piedra, redonda): cada tramo sigue el suelo (`tramo`: rampas de hasta 20 %, la escalonada donde el suelo sube como ella, nada flota, el adarve sin cortes; `test_murallas_laderas`). Guardadas, sin usar, las fuentes del bioma de las tierras quemadas (vistas, brutos y caídos). Falta: la fusión, la versión y la release, con el OK del usuario; las pendientes de piedra y de adobe y los zócalos, cuando lleguen sus mallas; el bioma, en su PR.
- **2026-12-24 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** lo que pidió el usuario después: los prompts de Gemini de los tramos de muralla para las laderas (doce, en `docs/MODELOS_CIUDADES.md`, sección 6), las capitales y los fuertes en el lugar más llano (`flat_settle`; la de los fiordos, en lo más llano de la costa, sin promontorio) y la arquitectura alisada (`lowres.py --alisar`). Con los trece modelos, en un solo PR a `main`. Falta: la fusión, la versión y la release, con el OK del usuario; los tramos de las laderas, cuando lleguen.
- **2026-12-24 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** los trece modelos de las ciudades del usuario (Gemini y Hunyuan3D), pintados e importados: la torre redonda, el torreón y la torre de la puerta de los fiordos, las terrazas de los fuertes de la estepa seca, y las casas, la carreta, el granero, el templo, dos palacios y el cuartel en lugar del kit, cada casa achicada para caber en su lote, sin PR. Falta: el PR y la versión, con el OK del usuario; los demás modelos de la lista.

- **2026-12-24 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la v0.20.1, las ciudades por dentro y por fuera, con el PR y la release que pidió el usuario. Sigue: los modelos de la lista (`docs/MODELOS_CIUDADES.md`), cuando lleguen.
- **2026-12-24 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la gente de las ciudades con los modelos de personajes, los campos rehechos (surcos, cultivos por región y estación, lindes), la capital de los fiordos en la costa con su calzada y la lista de los modelos que faltan (`docs/MODELOS_CIUDADES.md`), sin PR. Falta: el PR y la versión, con el OK del usuario; los modelos de la lista.
- **2026-12-23 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la v0.20.0, las ciudadelas del mundo, con el PR y la release que pidió el usuario. Sigue: los modelos del usuario para el interior y la pregunta del paso elevado de los fiordos.
- **2026-12-23 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** las ciudadelas del mundo por cultura y región (las líneas, el asedio por ciudad, las piezas y las escaleras de cada cultura, el interior, el foso y los fuertes), sin PR. Falta: el paso elevado de los fiordos y los modelos del usuario; el PR y la v0.20.0, con su OK.
- **2026-12-23 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la v0.19.1, el bosque desde arriba, con el PR y la release que pidió el usuario. Sigue: las ciudadelas del mundo, por región (decidido con el usuario).
- **2026-12-23 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** el bosque desde arriba (rodales y claros, senderos, playas de cantos, hielo nevado), sin PR todavía. Sigue: el plan de las ciudadelas.
- **2026-12-23 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la v0.19.0, las murallas de piezas, con el PR y la release que pidió el usuario. Sigue: el bosque, desde sus vistas aéreas.
- **2026-12-23 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** las murallas, solo de modelos: la torre de madera del usuario (en la estepa, el bosque y los fiordos, con el vano de su puerta en el zócalo), la de piedra (en el altiplano) y ninguna de vóxeles; las dieciséis piezas con su textura horneada de 256 px (`lowres.py --textura`). Falta el PR; después, las vistas aéreas del bosque.
- **2026-12-22 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** las murallas de piezas en las cinco capitales (los catorce módulos del usuario, el adarve y las escaleras que se caminan, los guardias arriba y las torres con F), los fuertes con su guarnición y las fortalezas derruidas, rotas; capturas en `docs/capturas/murallas_*`. Falta el PR.
- **2026-12-22 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la v0.18.12, con el PR y la release que pidió el
  usuario. Pendiente: las murallas modulares (arriba, «Lo siguiente»).

- **2026-12-22 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la pila alta del usuario y las pilas sin apilar.
  La malla y su imagen en `arte/fuentes/puentes` (pintada con `hunyuan_pintar.py --puentes --solo pila_alta`); de
  ella, con `puentes.py cortar`, la pila alta y el cimiento, importados con la `--escala` de la pila. En
  `src/sim/decor.c`, `soporte`: una sola pila por junta, y los cimientos debajo de la alta hasta el fondo. En 40
  mundos, los mismos 464 cruces que antes. Pendiente: el OK para el PR y la release.

- **2026-12-22 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** la v0.18.11, con el PR y la release que pidió el
  usuario.
- **2026-12-22 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** los puertos y las naves mercantes. En `navega.c`,
  la mercante de cada amarre (dónde amarra, de dónde llega, su calendario) y sus marineros; en `trade.c`, los mercados
  del agua; en `botes_game.c`, su dibujo (llega remando, amarra con el mercader al timón y se va) y `bg_puerto_cerca`; en
  `trade_game.c`, el comercio en el puerto y el muelle y «Contratar marineros». Pruebas: `probar_mercantes`
  (`navega_tests`) y `test_mercados_del_agua`. `--ir mercante` y `--comerciar puerto|marineros|contratar|muelle`.
  Pendiente: el OK para el PR.
- **2026-12-22 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** lo que pidió el usuario después: el puente de
  los arroyos, del mismo diseño en lugar del de OpenGameArt (`decor_bridge_creek`: el completo, de una pieza, o rampas
  y tramos en una quebrada; en `Terrain.puente` desde `TERRAIN_PUENTES_ARROYO`, con `--ir puente-arroyo` y
  `puente-arroyo-tablero`), y las naves varadas y abandonadas cuando el hielo ocupa su amarre (`navega_varar`, en
  `botes_game.c` y en `--ir bote`). Pruebas: `test_puentes_arroyo` y `probar_varadas` (en `navega_tests`). Con la
  v0.18.10, su PR y su release.
- **2026-12-22 · Claude Code · `claude/scavenger-meal-prep-3f4kri`:** los puentes del usuario. Los cinco módulos
  `estructura.puente.*` (la rampa y el arco cortados del completo, con el color igualado a sus imágenes:
  `tools/modelos/puentes.py`, que también escribe `src/sim/puentes.inc`); los puentes largos sobre los ríos, los
  trenzados y el canal (`decor_bridge_long`, `decor_bridge_canal`, en `src/sim/decor.c`), dibujados pieza por pieza y
  caminados por todos (`terrain_deck`, las barandas en `terrain_obstacles`, `terrain_bridge_waypoint` para la gente,
  `fauna_update_each` para los animales); los ríos y el canal más anchos sin mover los lugares (`widen_rivers`,
  `River.wide`). Pruebas: `test_puentes_largos`, `test_rios_anchos` y `test_puentes`. Corregido: la v0.18.8 sí tuvo
  su release (el relevo de la v0.18.9 decía que no). Pendiente: el OK para fusionar.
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
