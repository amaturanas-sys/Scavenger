# Lo que tomamos de otros motores

El 15/12 el usuario pidió revisar nueve repositorios de GitHub para mejorar:
- las texturas y las animaciones de las personas;
- la textura del suelo y la geografía;
- el rendimiento del juego.

Los nueve: WickedEngine, Effekseer, JoltPhysics, Terrain3D, Material Maker, Recast/Detour, ozz-animation,
meshoptimizer y FastNoise Lite. La idea es tomar de ellos lo que sirva e incorporarlo al motor.

**Las reglas no cambian** (`docs/ARQUITECTURA.md`; las skills `estepa` y `mundo`):
- C11 y raylib 5.5, a 640x360: GL 3.3 en escritorio y GLES 2 y 3 en Android.
- `src/sim` es C puro, sin raylib, con sus pruebas en `tests/test_main.c`.
- Sin memoria por cuadro: arreglos fijos.
- El mundo sale de la semilla. Lo que cambie la altura, los ríos o los lugares cambia los mundos de las partidas
  guardadas.
- Todo shader va en GLSL 330 y en ES 100, con un respaldo sin shader.

Por eso, de casi todos se toma **la idea** (el algoritmo, escrito en C), no el código:
- siete son de C++;
- WickedEngine, además, no tiene GL ni GLES.

Pueden entrar tal cual:
- FastNoise Lite, un encabezado de C99;
- meshoptimizer, en la tubería de modelos (fuera del juego).

Lo marcado *(sin confirmar)* no se pudo comprobar en esta revisión. Algunas documentaciones no abrieron, como la de
ozz-animation.

## Lo hecho: las manchas de color de la gente

El usuario vio que las personas tenían manchas de colores que les arruinaban el diseño.

**La causa:**
- El juego tiñe cada capa de la textura con un color de la persona: la piel, el pelo, el tocado, dos ropas, el
  cuero, el metal y las pieles.
- La capa de cada texel salía de su propio color y de lo rugoso de la imagen.
- Una misma túnica quedaba partida texel por texel en ropa 1, ropa 2, cuero y pieles, y salía teñida a motas de
  rojo, amarillo y beige.

**El arreglo** (`capas_por_prendas`, en `tools/modelos/personajes.py`), las capas por prendas:
- el cuerpo, en regiones del mismo color sobre los vecinos en 3D de cada texel (Felzenszwalb y Huttenlocher, 2004);
- las regiones de color parecido forman una prenda, y la prenda entera es de una capa;
- el material (cuero, pieles o metal) va solo con mayoría; si no, es ropa.

Las 67 personas se rehicieron. El detalle está en `docs/PLAN_BIBLIOTECAS_Y_MONTURA.md`, «Lo hecho en la fase 3».

## Lo hecho: el shader del suelo (paso 1)

Las ideas de Terrain3D, en `src/world/terrain.c`. El detalle está en `docs/MUNDO.md`, «El suelo, el horizonte y el cielo».
- **El color por vértice:** el medio de los triángulos que tocan cada vértice, también los del chunk vecino, por una
  variación grande de ±6 %. Se acabó el damero de color de 2 m; la luz sigue por cara (el facetado).
- **La mezcla por alturas:** en el borde entre dos texturas gana, en cada píxel, la de más relieve. La frontera queda
  dentada al píxel y sin costura, también entre chunks.
- **Sin repetición:** cada textura se toma dos veces (girada un cuarto de vuelta, a 3/4 y corrida) y gana la de más
  relieve más una mancha de 40 m.
- **La roca por pendiente** ya iba por triángulo: las caras son planas, así que la pendiente de cada píxel es la de
  su cara. Ahora el borde de la roca también se mezcla por alturas.
- **Va en GLSL 330 y ES 100.** El CI busca las dos en el log, con OpenGL por software y con OpenGL ES 2.0. Sin shader,
  o con `--sin-shader`, el atlas va tal cual, como antes.

## Lo hecho: el fundido de los clips (paso 2)

Las ideas de ozz-animation, en C: las cuentas en `src/sim/pose.c`, con sus pruebas, y su uso en `src/world/props.c`.
- **Entre dos cuadros:** la pose sale de los dos cuadros vecinos del clip, mezclados. Las rotaciones van por el arco
  más corto (slerp); las posiciones y las escalas, en línea recta. Los clips que se repiten pasan del último cuadro al
  primero; los de una vez quedan quietos en el último.
- **El fundido:** al cambiar de clip, el nuevo se mezcla con el de antes durante 0,2 s (`POSE_FADE`), con una curva
  suave. El de antes sigue andando mientras se va. Un golpe que se repite con el mismo clip sale del final del
  anterior.
- **Sin estirar los huesos:** raylib guarda cada cuadro en el espacio del modelo. La mezcla se hace en el espacio de
  cada hueso, respecto de su padre, y después se vuelve a armar el esqueleto.
- **Todo lo que sigue al cuerpo usa la misma pose:**
  - las prendas y lo que va en la mano;
  - la pelvis del jinete en la silla;
  - la gente, que lleva los clips de su clase (`person_pose`).
- **El costo:** una mezcla de 56 huesos tarda unos 3 µs en escritorio. El cuerpo, cada prenda y cada arma de uno
  piden la misma pose una tras otra, así que se guarda la última y se calcula una sola vez.
- **Sin fundir:** los muertos, que quedan en su último cuadro, y la liebre, que elige el cuadro de cada salto
  (`anim_hop_frame`). Su track se arma a mano.

## Lo hecho: el costo de la piel (paso 3)

**Primero, medir** (`src/world/perf.c`):
- `--perf`, con `--screenshot` y `--frames N`, imprime al terminar los milisegundos de CPU por cuadro de cada parte,
  desde el cuadro 10:
  - la simulación, el suelo, los árboles, el decorado, la hierba, la gente, los lugares, la fauna y el agua;
  - la piel, con cuántas pieles hubo y sus vértices.
- El panel de Ctrl+D (o `--diagnostico`) muestra lo mismo cada medio segundo, también en la tableta.
- **Lo que se vio** en el escritorio, con OpenGL por software:
  - la piel costaba de 4,3 a 6,9 ms por cuadro, porque cada vértice se movía tres veces: la posición y la normal de
    raylib, y la normal corregida;
  - el resto de la gente es dibujo. Con OpenGL por software, la CPU hace el trabajo de la GPU: en callgrind, llvmpipe
    se lleva el 55 % de la gente y la piel, el 6 %. El suelo, la hierba y los lugares también son dibujo. Cuánto
    cuestan de verdad lo dice el panel, en la tableta.

**Después, la piel en una pasada** (`src/sim/skin.c`, con sus pruebas), con la idea del remapeo de vértices de
meshoptimizer (`meshopt_generateVertexRemap`):
- al cargar, cada malla animada guarda sus posiciones únicas (con sus huesos) y sus pares posición-normal únicos. En
  las mallas cara por cara, cada posición se repite unas seis veces: la oveja tiene 15 000 vértices y 2502 posiciones;
- en cada piel, cada posición y cada normal única se mueve una vez y se copia a sus vértices. La normal se calcula solo
  con la luz en el shader;
- sale lo mismo que antes, cuenta por cuenta: comparado en unas 2600 pieles, la diferencia fue 0.

| Escena | La piel antes | Después | Lo calculado por cuadro |
|---|---|---|---|
| Una batalla (`--enemigos bandidos --vista cerca`) | 5,40 ms | 2,23 ms | de 463 000 a 104 000 |
| El rebaño (`--pos -12 17 --rumbo 319 --dron 7 --camara 0.55 --dia 10`) | 6,93 ms | 2,91 ms | de 607 000 a 141 000 |
| La capital (`--ir capital`) | 4,31 ms | 1,66 ms | de 384 000 a 73 000 |

**La piel de lo lejano** (hecha después, a pedido del usuario): las mallas animadas de un modelo tienen un solo buffer en
la GPU, que rehace cada uno que se dibuja con ese modelo. Ahora quien está a más de 30 m del ojo (`props_frame`)
guarda su piel en un lugar propio: una copia en la GPU de las mallas animadas de su modelo, de sus posiciones, normales,
textura, colores e índices. La rehace cada 2 cuadros, o cada 4 a más de 60 m, y entre medio dibuja la guardada:
- **los lugares:** 32 en un arreglo fijo, de a uno por personaje (su `AnimTrack`). Se arman cuando alguien lejos los
  pide por primera vez y se reusan. Con el mismo modelo la copia sirve tal cual; con otro, se rehace. Si no queda
  ninguno libre en el cuadro, la piel va como siempre;
- **las pieles se reparten:** cada lugar rehace la suya corrido según su número, para que no caigan todas en el mismo
  cuadro;
- **cuánto ocupa:** unos 36 bytes por vértice: 32 personas de 4400 vértices son 5 MB de la GPU;
- **cómo se ve:** la gente y los animales de lejos se mueven a 30 o 15 cuadros por segundo. A esa distancia no se
  nota, y en las capturas de la capital, el rebaño y la aldea no se ve ninguna diferencia;
- **cómo se mide:** `--perf` y el panel de Ctrl+D dicen las guardadas por cuadro (`guardadas`). La versión ES2 dibuja
  las copias igual (Mesa, GLES).

| Escena | La piel antes | Después | Pieles por cuadro: rehechas + guardadas |
|---|---|---|---|
| La capital (`--ir capital`) | 1,70 ms | 0,71 ms | de 31 a 10 + 21 |
| El rebaño (`--pos -12 17 --rumbo 319 --dron 7 --camara 0.55 --dia 10`) | 3,00 ms | 2,59 ms | de 46 a 30 + 16 |
| Una batalla (`--enemigos bandidos --vista cerca`) | 2,32 ms | 1,88 ms | de 39 a 26 + 13 |

**Lo que queda del paso 3**, para cuando el panel lo pida en la tableta:
- **la malla reducida para lo lejano:** con `simplify` de meshoptimizer, o con `fast_simplification`, que ya usa
  `lowres.py`, llevando los pesos de los huesos. Para Python, meshoptimizer solo está como fuente alfa, y ya la usa
  `tools/modelos/optimizar.py` (v0.31.0) para aligerar las mallas importadas; la malla de lejos sigue sin hacer;
- **la oveja y la liebre** tienen 5000 triángulos, como un caballo. Bajar su `tris_max` las aliviaría, pero eso lo
  decide el inventario.

## Lo hecho: barrer y deslizar (paso 4)

La idea del CharacterVirtual de JoltPhysics, en C y en la planta: `src/sim/sweep.c`, con sus pruebas. La usan las
colisiones del jugador y su montura (`collide_player`, `src/main.c`); el detalle está en `docs/MUNDO.md`, «Las
colisiones».
- **Barre:** el círculo del jugador va de donde estaba a donde quiere ir y se para en el primer toque. Al galope (un
  metro por cuadro) no atraviesa un tronco fino; antes se empujaba afuera después de moverse, y podía pasar al otro lado.
- **Desliza:** lo que le queda del paso sigue por la tangente de lo que tocó, hasta 3 rebotes por cuadro. Lo que lo
  haría volver para atrás (una esquina) lo para. De frente contra algo redondo lo rodea; de frente contra una pared,
  se queda.
- **Las formas** son las de antes:
  - los troncos y el fogón, círculos; las rocas y el decorado, círculos o cápsulas; las cosas del campamento, cajas
    con su giro (`terrain_obstacles`, `src/world/terrain.c`);
  - de cada roca frena solo lo que pasa del alcance (50 cm a pie, 1,9 m saltando); lo demás se trepa.
- **Las obras de vóxeles** solo se pueden preguntar punto por punto. Ahí mira el frente del cuerpo a un radio
  (derecho y a 50° de cada lado; con un solo punto, llegando en ángulo, el costado se metía en la pared). Al chocar,
  la normal sale de lo que hay alrededor del punto tocado. Reemplaza los rumbos girados de `obra_ahead`.
- **Lejos del centro:** a 5 km, un float va de a medio milímetro. Lo que ya está tocando (hasta 4 mm) y va hacia
  adentro cuenta como choque, y lo que toca queda a 2 mm. La prueba de la esquina corre también a 4,5 km.
- **Lo que no se hizo:** el límite de pendiente de Jolt. Cambiaría por dónde se puede ir (las agujas del altiplano,
  la costa de los fiordos), y eso es del diseño del juego, no del motor.

## Lo hecho: las partículas por datos (paso 5)

La idea de Effekseer, en C: cada efecto es una fila de `assets/efectos.tsv`, no código.
- **El núcleo** (`src/sim/particles.c`, con sus pruebas):
  - lee la tabla y dispara cada efecto en un cono, parejo sobre el casquete;
  - mueve las partículas con la gravedad, el freno del aire y el suelo: las que lo tocan se quedan (la sangre) o se
    arrastran (el polvo);
  - el aire frena hacia la velocidad del viento (`fx_set_wind`): lleva más a lo que frena más (las hojas, el polvo)
    que a lo pesado (la sangre). Con `vaiven`, van de lado a lado al caer, cada una a su ritmo; con `apagar`, se ven
    enteras y se vuelven transparentes solo al final de su vida (la hoja caída, la gota en el suelo);
  - usa un arreglo fijo de 512, sin memoria por cuadro: lo que no cabe no nace. El azar es suyo, de su semilla.
- **El dibujo** (`src/game/fx_game.c`):
  - todas juntas, después de lo opaco, como carteles que miran a la cámara y sin escribir la profundidad;
  - cada una es un disco blanco que se desvanece hacia el borde (una textura de 16 px, hecha al arrancar), teñido con
    su color. Con cuadrados lisos, el polvo parecía baldosas;
  - con `estela`, se estiran hacia atrás a lo largo de su velocidad. Las chispas, redondas, eran puntos de 2 px que
    no se veían; estiradas y doradas, se ven;
  - ninguna mide menos de 2,5 px en la imagen: de lejos, una hoja de 14 cm a 20 m quedaba en 3 px con el borde
    difuso, y no se veía;
  - la luz: afuera, el tinte de la noche las oscurece como a todo; en una cueva, cada una toma la luz de las llamas en
    su punto (`cs_shade`), y sin ella la sangre brillaba en lo oscuro. Al entrar o salir se borran: adentro es otro
    espacio.
- **Los efectos de hoy:**
  - **la sangre** (`sangre`): al herir con un golpe, una flecha o una jabalina, a personas y animales, también en las
    cuevas. Las gotas caen y quedan en el suelo unos 2 s;
  - **las chispas** (`chispas`): al parar un golpe, medio paso delante de quien para, a la altura del pecho;
  - **el polvo de los pasos** (`polvo`; `nieve` o `arena`, según el suelo): al correr, uno cada 1,1 m; al trote y al
    galope, de los cascos de atrás y de adelante, cada 1,4 m. Nada en el agua ni en las cuevas;
  - **el yunque** (`yunque`): al forjar lo que pide una estación (la forja móvil, los hornos o el taller), el jugador
    martilla con el clip `forjar`, que hasta ahora no se usaba. En cada golpe saltan las chispas y suena el martillo
    (`SND_MARTILLO`, que tampoco sonaba). El golpe es cuando la mano derecha baja al menos 12 cm y vuelve a subir, así
    va con el clip a cualquier ritmo (`hammer_watch`, `src/game/actions_game.c`);
  - **las esquirlas** (`esquirlas`): al picar una veta, con el mismo clip, salta la piedra con unas chispas del hierro;
  - **las hojas** (`hojas_arce`): los arces de otoño a menos de 24 m sueltan hojas (`terrain_shedding_trees`), más con
    viento y más de los cercanos, desde el borde de abajo de la copa. Caen con vaivén, el viento las lleva y quedan en
    el suelo hasta apagarse; a lo sumo 140 a la vez, para que el resto quede para la pelea. El sauce no suelta: es
    perenne, como el pino.
- **Para afinarlos:** se cambia la fila y se mira con `--efecto <nombre>` (`docs/GUIA_IA.md`, sección 7). La captura
  dice cuántas hay vivas (`Particulas: N vivas`).
- **Lo que no se hizo:**
  - los herreros de la tribu no martillan: solo el jugador;
  - el humo, la lluvia, las gotas y los murciélagos siguen escritos a mano. Andan bien, y pasarlos a la tabla no
    cambiaría nada que se vea.

## Lo hecho: los caminos (paso 6)

Las ideas de Recast/Detour y DetourCrowd, en C: el núcleo en `src/sim/nav.c`, con sus pruebas, y en el juego
`src/game/nav_game.c`.
- **La grilla:** 48 × 48 casillas de 1 m alrededor de quien camina, con lo que el jugador no atraviesa: los troncos, las
  rocas que no se trepan, el decorado, los árboles, las yurtas y la fogata del campamento inicial, y lo puesto que se
  alza. Son las mismas formas de las colisiones (paso 4), infladas por el radio de quien camina: una casilla se tapa si,
  parado en su centro, tocaría algo.
- **El camino:** A* con ocho vecinos, en diagonal sin cortar esquinas, en arreglos fijos. Después se tira como una
  cuerda: quedan solo las esquinas que no se ven en línea recta. Si la meta no se alcanza, el camino va hasta la casilla
  libre más cercana, y el último tramo (hasta 4 m) es derecho: así se llega a esconderse en una yurta. Si se parte
  pegado a un tronco, primero se sale por la casilla libre de al lado.
- **Barato:** antes de armar la grilla se barre la recta hasta 22 m contra los obstáculos. Si está libre, como en casi
  toda la estepa, no hay A*. Se arman a lo sumo 3 grillas por cuadro, y cada camino se pide de nuevo cuando la meta se
  corre más de 1,5 m, cada 2 s o al terminarlo. En una batalla en el campamento: 40 caminos con grilla y 10 derechos en
  191 cuadros; la simulación sigue en 0,9 ms por cuadro.
- **Esquivarse:** cada uno prueba velocidades alrededor de la que quiere (girada 25, 50, 75, 110 y 150 grados a cada
  lado, entera, a media velocidad o quieto). Se queda con la que menos se aparta de ella sin chocar en 1,5 s con los
  que se movieron en el cuadro anterior, contando que el otro hace la mitad del esquive (velocidades recíprocas). La
  derecha cuesta un poco menos que la izquierda, así dos que vienen de frente se cruzan. Nadie esquiva a quien va a
  pelear: si lo hiciera, no llegaría.
- **Quiénes:**
  - la tropa: a su casa, a sus tareas y a las obras (`npc_walk`);
  - la escolta, que sigue al jugador;
  - los guardias y los pobladores que corren a esconderse (`npc_step`);
  - los que van a pelear contra un enemigo o una fiera (`member_fight`);
  - los enemigos a pie y montados.

  El jugador se registra para que lo esquiven.
- **Lo que no se hizo:**
  - en las cuevas siguen el grafo de salas y pasillos (`cave_route`), sin camino por dentro de cada sala;
  - las formaciones marchan derecho a su lugar, todas juntas, y el carro de guerra gira a su manera;
  - los animales no usan los caminos: se mueven en `src/sim/animals.c`, sin el terreno;
  - las obras de vóxeles (las casas de las aldeas) no están en la grilla: a las murallas se llega por sus puertas
    (`ct_route`).
- **Para verlo:** la captura dice cuántos caminos se pidieron (`Caminos: N con la grilla, M derechos`).

## Lo hecho: el ruido nuevo (paso 7)

FastNoise Lite 1.1.1 entró tal cual, con su licencia, en `third_party/fastnoise/` (la carpeta nueva del código de otros:
`docs/FUENTES_ASSETS.md`). Lo compila un solo archivo, `src/world/fastnoise.c`, con `FNL_IMPL`, y CMake lo incluye como
de sistema (sus avisos no son nuestros). De lo que trae se usa OpenSimplex2 en fbm, con el dominio torcido antes de
muestrear (`fn_patches`): manchas que se estiran en vetas y lenguas, sin la rejilla que se le ve al ruido de valor.
- **Las manchas grandes del suelo** (`ground_macro`, `terrain.c`): el tono (±6 %, de unos 80 m) y cuál de las dos
  texturas sin repetición gana en el shader (de unos 40 m). Antes, `fbm2d`: manchas cuadradas, alineadas con su
  rejilla. El tono se calcula una vez, al armar el trozo (`Chunk.tone`), y no en cada cambio de estación. Se usa la
  mitad de la frecuencia de antes: el ruido de gradiente cambia de signo dentro de cada celda y, a la misma frecuencia,
  sus manchas salen de la mitad.
- **Los frentes de nubes** (`cell_front`, `clouds.c`): bandas torcidas de un par de kilómetros, que viajan con el viento.
  En un frente hay más nubes, y más grandes; entre dos, cielo limpio. Lo que cubre el cielo, en promedio, es el mismo:
  con la cobertura en 0,3, 1169 celdas de 3600 tienen nube (antes, 1140), pero juntas, en bancos, y no salpicadas
  parejo hasta el horizonte. Con el cielo casi limpio o casi cubierto, los frentes casi no cambian nada.
- **La roca de las cuevas** (`cave_scene.c`): los bultos de la pared, la bóveda y los pasillos de las naturales
  (`rock_noise`), las lenguas de musgo que suben por la pared (`wall_tone`) y los charcos del suelo (`floor_tone`). Se
  muestrean en el lugar de cada vértice, en 3D: la pared de una sala da la vuelta y empalma sola, y un bulto cruza las
  filas y las columnas. Antes, senos por columna y azar por vértice: una ondulación pareja con pinchos, el musgo en
  escalones de tres columnas y los charcos en un enrejado de senos. Cada cueva tiene los suyos; cargarla tarda unos
  2 ms más (de 13 a 15 ms la de fieras).
- **Lo que no se hizo:**
  - el mundo y las reglas (la altura, la flora, los lugares) siguen con `src/sim/noise.c`: FastNoise Lite no promete el
    mismo número en todas las plataformas, y otra altura cambiaría los mundos de las partidas guardadas;
  - las texturas de 128 px de las cuevas (`cave_look.c`) siguen con su ruido y su Worley propios: FastNoise Lite no se
    repite en mosaico, y una textura que no empalma deja una costura cada 4 a 6 m;
  - las ráfagas del pasto siguen con su ola lenta (`flora_sway`).
- **El costo:** el cuadro, igual (en la estepa nublada, 17,3 ms de dibujo por software antes y 17,7 después, dentro
  de lo que varía de una corrida a otra); el trozo del suelo, unos 6000 ruidos más al armarlo.
- **Para verlo:** `--ir estepa --dia 11 --minuto 7 --camara 1.2 --dron 90` (el suelo desde arriba);
  `--ir estepa --dia 25 --minuto 7 --camara 0.05 --vista lejos` (el cielo nublado); `--cueva abandonada:boca --antorcha
  --vista lejos` y `--cueva tribu:1 --antorcha --vista lejos` (la roca).

## Lo hecho: las texturas con nodos (paso 8)

De Material Maker se tomó la idea, no la aplicación: es de Godot y dibuja en la GPU, y en el Codespace, en el CI y en
este entorno no hay ni una cosa ni la otra. Cada textura del suelo es un grafo de nodos escrito en
`arte/fuentes/texturas/terreno.json`, y `tools/assets/nodos.py` (numpy y Pillow, el Python de `.venv`) lo dibuja y arma
el atlas (`assets/terrain/texturas.png`) con su guía.
- **Los nodos:** ruido de Perlin en fbm, celdas de Voronoi (la distancia, el borde, el valor de cada una), piedras
  (cúpulas, conos o mesetas sueltas, alargadas y giradas), ondas (seno, triángulo y duna), torcer (deforma el dominio),
  mezclar, niveles, umbral, invertir, pliegue (crestas), franjas (las capas de los estratos), relieve y cavidad. Todos
  son periódicos: la celda empalma sola, sin costura.
- **Alturas que se iluminan,** como los nodos de normal y oclusión de Material Maker: cada textura arma un mapa de
  alturas (las matas, los cantos, las ondas de la arena, las placas del barro, las grietas de la roca) y lo ilumina
  desde arriba a la izquierda, con lo hondo más oscuro. Así el brillo sigue a la altura, y el shader del suelo, que
  mezcla dos texturas por su brillo (paso 1), deja la piedra sobre la junta y la cresta sobre la hondonada.
- **Para que se lea a 640×360:** se dibuja a 4 veces la celda (128 px) y se promedia, y después se estira para que use
  todo el gris de la textura y se reduce a 10-14 grises. Antes, muchas llevaban un grano al azar en cada pixel (sal y
  pimienta) que no se repetía igual en ninguna parte del mundo y no tenía forma.
- **Las 16:** las matas de la estepa, el pasto alto, el suelo del bosque (humus y agujas), la tundra (grava y liquen),
  el musgo de la costa (cojines y guijarros), la arena (dunas que suben despacio y caen de golpe), los estratos, la
  grava trenzada (canales claros que se tuercen), la nieve (sastrugi y alguna grieta), la roca (crestas y fisuras), el
  barro cuarteado (placas abombadas), el muro de hielo, la arena volcánica, los cantos rodados, los seracs (con el azul
  de sus grietas, en un degradado de colores) y el blanco. El orden de las celdas lo fija el juego.
- **Las herramientas:** `nodos.py terreno` (el atlas y la guía), `nodos.py ver <nombre> <png>` (una sola, repetida 3×3
  a ×8) y `nodos.py check` (que el atlas sea el de los grafos). `texturas_terreno.py` queda para el agua, el hielo y
  la espuma. El atlas ya no se edita a mano: se cambia su grafo.
- **Lo que no se hizo:** las texturas de las cuevas (`cave_look.c`) siguen con su pintor en C: se pintan al cargar
  cada cueva, con la semilla de su tipo y de su región, y se ajustaron a las referencias de cada tipo en la v0.18.4.
  Pasarlas a grafos (con un nodo de ladrillos para la sillería y las losas) queda para cuando haya que tocarlas.
- **Para verlo:** la guía (`assets/terrain/texturas_guia.png`); en el juego, `--ir desierto`, `--ir altiplano`,
  `--ir trenzado` o `--ir mar`, con `--dia 11 --minuto 7 --vista media`.

## Lo hecho: los pies en el suelo y las colas (paso 9)

Las ideas de ozz-animation (IKTwoBoneJob) y de WickedEngine (los huesos con resorte), en C: el núcleo en
`src/sim/ik.c`, con sus pruebas, y en el juego `pose_post` (`src/world/props.c`). Van sobre la pose del clip, en la
que comparten el cuerpo, lo puesto (las botas, la coraza) y lo empuñado: todo sigue a la pierna o a la cola.
- **Los pies de la gente** (los esqueletos con `thigh`, `calf` y `foot` de cada lado):
  - el suelo bajo cada pie se mide con el que da el juego en cada cuadro (`props_set_ground`): afuera, el terreno;
    adentro de una cueva, su piso (con sus rampas y escalones);
  - si el suelo de un pie está más bajo que el del centro, la pelvis baja eso (el cuerpo entero, también las manos y
    lo que llevan); después cada pierna lleva su pie a su suelo: la rodilla se dobla en el plano en que ya estaba (o
    hacia adelante, si estaba derecha) y la cadera gira para que el pie llegue. La planta queda con el giro del clip;
  - a lo sumo 45 cm por pie. Si quien camina no está parado en el suelo (en la silla, saltando, nadando, sobre un
    tablero), los pies van como en el clip. Lo mismo a más de 30 m del ojo, donde no se nota;
  - la gente de la ficha (`personaje.gente.pNN`) toma la pose de su clase con la IK ya puesta, a su medida.
- **Las colas** de los animales (los tres esqueletos: `tail_1` a `tail_leaf`, `Tail_Base` a `Tail_Tip`, `cola` a
  `cola_punta`): cada punta busca donde la pone el clip con un resorte (80/s²) y un freno (7/s) contra lo que se mueve
  respecto del cuerpo, y cuelga un poco (3 m/s²). Al trote parejo va como en el clip; al arrancar, frenar, girar o
  saltar, se mece con retraso. Los huesos no se estiran: cada punta queda a su largo de la de arriba. Un paso por cuadro
  aunque la pose se pida varias veces (el cuerpo, la silla); en pasos de 1/60 s; arranca de nuevo tras un salto de más
  de 2 m o un cuadro de más de 0,25 s. Hasta 40 m del ojo, 48 a la vez.
- **El costo:** en una pelea en la ladera (`--enemigos bandidos`), la gente costó 6,9 ms antes y 6,7 después (dentro
  de lo que varía de una corrida a otra).
- **Lo que no se hizo:** las patas de los animales siguen el clip (cuatro patas, otros nombres de huesos); las orejas y
  las crines no tienen resorte; la planta no se inclina con la ladera.
- **Para verlo:** `--pos 114 -1.5 --rumbo 37 --vista media --camara 0.2` (la semilla 1206, de través en una ladera de
  17°: el pie de arriba sube con la rodilla doblada, el de abajo se estira y la pelvis baja); las colas, con
  `--montado galope --giro-camara 90 --vista media --frames 70 --secuencia 8 3`.

## Lo hecho después: las capas por hueso (v0.18.7)

El BlendingJob de ozz-animation con un peso por hueso, en C (`pose_layer`, `src/sim/pose.c`, con su prueba): sobre la
pose de un clip, la de otro en los huesos que se piden. Es lo que faltaba para golpear a caballo sin clips nuevos: las
piernas siguen en los estribos (`jinete_*`) y del torso para arriba (`spine_01` y lo que cuelga de él) va el golpe a pie
según el arma (`anim_rider_layer`: el tajo, la estocada, la lanza en ristre, la lanza ligera, el arco).
- La raíz de la capa (la columna) toma el giro del otro clip en el espacio del modelo: el torso del tajo mira donde
  miraba aunque las caderas estén quietas en la silla. El resto, desde su padre ya armado, con su giro y su largo.
- En el juego, `props_track_layer` (`src/world/props.c`): la capa entra en 0,08 s y sale en 0,2, cabe entera en la
  ventana del golpe o queda quieta en una fracción del clip (la lanza en ristre es la estocada antes de empujar).
- Y el giro del torso (`AnimTrack.twist`, repartido en `spine_01` a `spine_03`): las caderas van con el caballo y el
  pecho hacia el blanco (`rider_twist`, `src/sim/riding.h`); antes giraba el cuerpo entero, piernas incluidas.

## Cómo está hoy

| | Hoy | Dónde | Lo que le falta |
|---|---|---|---|
| El suelo | Un atlas de 4x4 texturas de 32 px, cada una un grafo de nodos: alturas que se iluminan (paso 8). Cada triángulo lleva una, según su región, su altura y su pendiente, y su shader la mezcla por alturas con la del vecino y la toma dos veces, para que no se repita (paso 1). El color va por vértice, promediado; la luz, por cara | `src/world/terrain.c`: `ground_tex`, `paint_chunk`, `build_chunk`, `GROUND_GLSL_FS`; `arte/fuentes/texturas/terreno.json`, `tools/assets/nodos.py` | Lo lejano es una sola malla, sin niveles intermedios |
| El ruido | El mundo y las reglas, con ruido de valor y fbm; las crestas se hacen a mano. Lo que solo se ve (las manchas del suelo, las nubes, la roca de las cuevas), con FastNoise Lite: OpenSimplex2 con el dominio torcido (paso 7) | `src/sim/noise.c`: `noise2d`, `fbm2d`; las crestas, en `region_detail` (`world.c`). `src/world/fastnoise.c` y `third_party/fastnoise/` | Las texturas de 128 px de las cuevas siguen con su ruido y su Worley periódicos (`cave_look.c`): FastNoise Lite no se repite en mosaico |
| La animación | Dibuja la pose de en medio entre dos cuadros y funde los clips en 0,2 s (paso 2). La piel se calcula en la CPU, por cada persona dibujada, en una pasada sobre las posiciones y normales únicas; lejos, cada 2 o 4 cuadros, con la guardada entre medio (paso 3) | `src/sim/pose.c`, `src/sim/skin.c`, `src/sim/ik.c`; `src/world/props.c`: `clip_pose`, `track_pose`, `pose_post`, `animate`, `skin_mesh`, `person_pose`, `far_slot` | No tiene capas (la parte de arriba de un clip con la de abajo de otro). Los pies de la gente pisan la ladera y las colas se mecen (paso 9); las patas de los animales siguen el clip |
| Los efectos | La sangre, las chispas de los golpes y del yunque, las esquirlas de la veta, el polvo de los pasos y las hojas de otoño son filas de una tabla, con su viento (paso 5). El humo, las chispas del fogón, la lluvia, las gotas y los murciélagos siguen escritos a mano, en arreglos fijos | `src/sim/particles.c`, `src/game/fx_game.c`, `assets/efectos.tsv`; `hearth.c`, `weather.c`, `cave_scene.c`, `swarms.c` | Los herreros de la tribu no martillan |
| Los caminos | La tropa, la escolta y los enemigos rodean troncos, rocas, decorado, yurtas y lo puesto (A* en una grilla de 1 m) y se esquivan entre sí y con el jugador (paso 6). Del agua honda se sale probando 8 rumbos | `src/sim/nav.c`, `src/game/nav_game.c`; `npc_walk` (`actions_game.c`), `move_towards` (`animals.c`). Grafos chicos: `city_route` y `cave_route` | Los animales van derecho; en las cuevas, sin camino por dentro de cada sala; las casas de vóxeles no están en la grilla |
| Los choques | El jugador barre y desliza contra círculos, cápsulas y cajas, y contra las obras de vóxeles punto por punto (paso 4) | `collide_player` (`main.c`), `terrain_obstacles`, `src/sim/sweep.c` | No hay límite de pendiente. Los demás (la tropa, los animales) no chocan |
| El costo de dibujo | Los árboles tienen 3 niveles de detalle y los edificios de vóxeles, 2. La gente y los animales van siempre enteros | `trees.c`, `voxstruct.c`. `lowres.py` reduce cada modelo una sola vez, al importarlo | No hay niveles de detalle de personas y animales, ni instancias (`DrawMeshInstanced`), ni recorte general por la cámara |

## Los nueve, uno por uno

### Terrain3D (MIT; Godot, C++ y GLSL)
- **Qué se toma:** las ideas de su shader del suelo, en un shader nuestro (GLSL 330 y ES 100):
  - **la mezcla por alturas:** en el borde entre dos texturas gana la de más relieve en cada punto, no un degradé.
    La grava asoma entre las juntas y la hierba tapa lo bajo. El peso es `exp2(nitidez · log2(peso + alto))`;
  - **el auto-shader:** la roca, por la pendiente de la normal en cada píxel, no por triángulo;
  - **sin repetición** (detiling): cada celda de la textura, girada y corrida por un hash y mezclada en sus bordes, y
    una segunda escala para lo lejano;
  - **la variación macro:** un ruido grande que aclara u oscurece el suelo.
- **Cuidado:** GLES 2 (ES 100) no tiene arreglos de texturas ni `textureGrad`.
  - El atlas sigue siendo un atlas, con el borde de cada celda, como hoy.
  - Sigue sin mipmaps: el filtro al más cercano es el estilo.
- **Lo que no se toma:** su malla (un clipmap con geomorfismo). La nuestra va por trozos de 48 m; un nivel intermedio
  de detalle puede venir más adelante.
- **Prioridad:** alta. Es lo que más se ve.

### ozz-animation (MIT; C++17)
- **Qué es:** un motor de animación sin dibujo. Muestrea, mezcla y hace IK de dos huesos y de mira (la IK, *sin
  confirmar*).
- **Qué se toma:** las ideas, en C, en `props.c`:
  - **interpolar** entre los dos cuadros vecinos. Hoy salta al más cercano: a 59 cuadros por segundo casi no se nota,
    pero sí en los clips estirados (los golpes) y en cámara lenta;
  - **fundir** al cambiar de clip: de 0,15 a 0,25 s, mezclando las rotaciones de los dos;
  - **la IK de dos huesos** para los pies en la pendiente, y la mira de la cabeza (más adelante).
- **Por qué no el código:**
  - es C++17, sin API de C;
  - nuestra gente comparte los clips de su clase, a su medida (`person_pose`), y ozz no hace eso solo.
- **Prioridad:** alta para el fundido; media para la IK.

### meshoptimizer (MIT; C y C++, con gltfpack)
- **Qué se toma:** en la tubería de modelos (Python, fuera del juego):
  - `simplify` con atributos: un segundo nivel de detalle de cada persona y cada animal, con un tercio de los
    triángulos;
  - ordenar los vértices para la caché.
- **Cómo:** gltfpack (`-si`) como programa aparte, o su módulo de Python *(sin confirmar)*.
  - La compresión (`-c`) no se usa: raylib no la lee *(sin confirmar)*.
  - Ordenar para menos sobredibujo rinde poco en las GPU por mosaicos de los teléfonos.
- **En el juego:**
  - a más de cierta distancia, la malla reducida;
  - la piel se calcula menos seguido (ver «El rendimiento»).
- **Prioridad:** alta, con el rendimiento.

### FastNoise Lite (MIT; un encabezado de C99)
- **Qué se toma:** el código: `C/FastNoiseLite.h`, con `#define FNL_IMPL` en un solo `.c`. Trae:
  - OpenSimplex2 y celular (Worley);
  - fbm, crestas y ping-pong;
  - deformación del dominio.
- **Para qué:** lo nuevo que no es el mundo:
  - las texturas de las cuevas, en vez del Worley propio de `cave_look.c`;
  - las nubes y el viento;
  - las texturas generadas del suelo;
  - el detalle del shader nuevo.
- **Lo que no:** cambiar `world_height` ni la dispersión de la flora, porque cambiaría los mundos de las partidas
  guardadas. Si algún día cambia la geografía, va con una versión de mundo (`docs/PARTIDAS.md`) y su prueba.
- **Cuidado:** no promete el mismo resultado en todas las plataformas (coma flotante) *(sin confirmar)*. Lo que se
  guarda o decide reglas sigue con `noise.c`.
- **Prioridad:** media.

### Material Maker (MIT; una aplicación de Godot)
- **Qué se toma:** la herramienta, fuera del juego, para hacer con nodos las texturas del suelo y de las cuevas
  (tierra, grava, losas, roca) y exportarlas a PNG.
- **Cómo:**
  - el archivo `.ptex` va a `arte/fuentes/`;
  - el PNG va al atlas (`assets/terrain/texturas.png`), a 32 px por celda y con la paleta del juego
    (`docs/ESTILO_VISUAL.md`);
  - `tools/assets/texturas_terreno.py` sigue para lo que hace hoy.
- **Prioridad:** media. Va con el shader nuevo del suelo.
- **Cómo quedó (paso 8):** sin la aplicación (pide Godot y GPU): sus ideas, en `tools/assets/nodos.py`, con los grafos
  en JSON (`arte/fuentes/texturas/terreno.json`). Ver «Lo hecho: las texturas con nodos».

### Recast/Detour (zlib; C++98)
- **Qué es:**
  - Recast arma una malla de navegación a partir de la geometría;
  - Detour busca caminos en ella;
  - DetourCrowd hace que muchos agentes se esquiven entre sí;
  - DetourTileCache maneja obstáculos que se mueven.
- **Qué se toma:**
  - **en las cuevas:** pasillos y salas ya forman un grafo (`cave_route`). Falta un camino por dentro de cada sala,
    armado una vez por cueva, en memoria fija;
  - **afuera:** un A* en C sobre una grilla gruesa alrededor de cada pueblo (casas, muros, árboles), con lo esencial
    de DetourCrowd: cada uno esquiva a los demás con velocidades recíprocas (RVO). Hecho en el paso 6, alrededor de
    quien camina y sin las casas de vóxeles («Lo hecho: los caminos»).
- **Por qué no el código, por ahora:**
  - es C++98, sin API de C;
  - el mundo es enorme y se genera por trozos.

  Si los caminos en C no alcanzan, Detour entra como un módulo de C++ aparte (el NDK de Android lo compila).
- **Prioridad:** media. Toca la jugabilidad: tropas, bandidos y animales que rodean los obstáculos.

### JoltPhysics (MIT; C++17)
- **Qué se toma:** la idea de su personaje virtual (CharacterVirtual), moverse barriendo y deslizando (collide and
  slide):
  - hasta 3 rebotes por cuadro;
  - sube escalones bajos;
  - no sube pendientes de más de cierto ángulo;
  - no atraviesa nada aunque vaya rápido.
- **Cómo:** en C, en `src/sim/` y con sus pruebas, sobre las formas que ya hay:
  - los círculos de los troncos y las rocas;
  - las cajas de las casas y los muros;
  - la altura del suelo.

  Reemplaza el empuje de `terrain_collide` y los rumbos girados de `obra_ahead` (hecho en el paso 4: «Lo hecho:
  barrer y deslizar»).
- **Por qué no el código:**
  - es C++17;
  - una física completa sobra para lo que el juego necesita.

  Hay versiones con API de C (joltc, JoltC) por si algún día hace falta: carros, cuerpos que caen.
- **Prioridad:** media.

### Effekseer (MIT; C++, con su editor)
- **Qué se toma:** la idea de que los efectos sean datos y no código:
  - un emisor dice cuántas partículas, de dónde, a qué velocidad, y su color y su tamaño al nacer y al morir;
  - un núcleo sin dibujo las mueve, y un dibujante aparte las dibuja.
- **Cómo:** un sistema de partículas en C (un arreglo fijo, sin memoria por cuadro), con los emisores en una tabla
  (`assets/efectos.tsv`):
  - la sangre al herir;
  - el polvo de los pasos y de los cascos;
  - las chispas en el yunque y en los golpes;
  - las hojas.

  Se dibujan todas juntas, como carteles que miran a la cámara (hecho en el paso 5: «Lo hecho: las partículas por
  datos»).
- **Por qué no el código:**
  - es C++;
  - su soporte de GLES y Android *(sin confirmar)*.
- **Prioridad:** media.

### WickedEngine (MIT; C++17; DX12, Vulkan y Metal)
- **No entra:** no tiene GL ni GLES.
- **Ideas para más adelante:**
  - los huesos con resorte: capas, mantos, pelo largo y colas;
  - el redireccionado humanoide (ya lo hacemos a mano en `person_pose`);
  - su generador de terreno, con erosión;
  - las tareas en varios hilos;
  - el recorte por oclusión.
- **Prioridad:** baja: son ideas.

## El rendimiento

Lo más caro, según el código (el paso 3 midió la piel: «Lo hecho: el costo de la piel»):
- **la piel de cada persona y cada animal,** calculada en la CPU en cada cuadro (`animate`), con la subida de los
  vértices. Desde el paso 3, en una pasada y sin repetir posiciones;
- la hierba, rehecha en cada cuadro (`vegetation_draw`);
- cada objeto, dibujado uno por uno, sin instancias.

Lo que se propone, en orden:
1. **Medir primero** (hecho: `--perf` y el panel de Ctrl+D). Falta medir en Android, con el panel.
2. **La piel, menos seguido lejos** (hecho: «La piel de lo lejano», en el paso 3):
   - a más de 30 m, cada 2 cuadros;
   - a más de 60 m, cada 4 cuadros. Falta la malla reducida (meshoptimizer).
3. **La piel en la GPU,** con respaldo en la CPU:
   - raylib 5.5 la trae: `UpdateModelAnimationBones` y el uniforme `boneMatrices` del shader (está en `rmodels.c`);
   - en ES 2, los 56 huesos (224 vectores) pueden no entrar en los uniformes: el mínimo garantizado es 128.
4. **Instancias** para la hierba y los decorados repetidos, donde GLES las permita.

## El orden

| Paso | Qué | De dónde | Prioridad |
|---|---|---|---|
| 1 | El shader del suelo: mezcla por alturas, roca por pendiente, sin repetición, variación macro (hecho) | Terrain3D | alta |
| 2 | Fundir los clips e interpolar los cuadros (hecho) | ozz-animation | alta |
| 3 | Medir, y bajar el costo de la piel: cada N cuadros lejos, malla reducida (hecho: la medida, la piel en una pasada y la de lejos, menos seguido; falta la malla reducida) | meshoptimizer | alta |
| 4 | Moverse barriendo y deslizando (hecho) | JoltPhysics | media |
| 5 | Partículas por datos: sangre, polvo, chispas, yunque y hojas (hecho) | Effekseer | media |
| 6 | Caminos: A* y esquivarse (hecho afuera; faltan las salas de las cuevas y los animales) | Recast/Detour | media |
| 7 | Ruido nuevo para las cuevas, las nubes y las manchas del suelo (hecho; las texturas de mosaico siguen con su ruido periódico) | FastNoise Lite | media |
| 8 | Las texturas del suelo y las cuevas, con nodos (hecho el suelo; las cuevas siguen con su pintor en C) | Material Maker | media |
| 9 | La IK de los pies y los huesos con resorte (hecho: los pies de la gente y las colas de los animales) | ozz-animation, WickedEngine | baja |

Cada paso va en su propio commit, con:
- las capturas de antes y después (`docs/CAPTURAS.md`);
- si toca `src/sim`, sus pruebas.

## Lo que decide el usuario
- **¿C++ en el juego?** Detour, Jolt, ozz y Effekseer solo entrarían tal cual con un módulo de C++. CMake y el NDK
  de Android lo compilan, pero el juego deja de ser solo C. Mientras no se pida, todo va en C.
- **¿Cambiar la geografía?** La erosión, unos ríos más naturales u otro ruido en la altura cambian los mundos de las
  partidas que ya existen. Van con una versión de mundo y su migración.

## Créditos y licencias
- **Si entra código:**
  - va a `third_party/<nombre>/`, con su licencia (MIT o zlib);
  - lleva su línea en `docs/FUENTES_ASSETS.md`.
- **Si entra una idea:** el comentario del código dice de dónde viene, como `capas_por_prendas` cita a Felzenszwalb y
  Huttenlocher.
