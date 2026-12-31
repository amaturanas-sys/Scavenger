# Capturas: las pantallas del juego desde su menú

Todas a 640x360, la resolución real del juego (en pantalla se escala con píxeles nítidos). Se regeneran con:

```bash
tools/capturas.sh          # usa build/; necesita xvfb-run en Linux
```

Los menús usan **iconos** (siluetas del atlas [`assets/ui/iconos.png`](../assets/ui/iconos.png), editable: ver [ESTILO_VISUAL.md](ESTILO_VISUAL.md#iconos)). El nombre de cada botón aparece, discreto, en la **leyenda de la base de la pantalla** al pasar el ratón (o el dedo) por encima, o al elegirlo con el teclado.

## Entrada

| | |
|---|---|
| ![Título](capturas/01_titulo.png) | **Título** (`--menu`): nueva partida, cargar, instructivo, salir. Desde la v0.30.0, el video del usuario de fondo y, como en su imagen de referencia, la cima de la loma con la yurta, el armero, la fogata, piedras y hierbas, el caballo negro de perfil en el borde y el logo en 3D, con los botones al pie (`src/game/title_scene.c`). |
| ![Cargar](capturas/02_cargar.png) | **Cargar partida** (`--huecos`): tres huecos con minifoto, fecha, día y tribu. |
| ![Instructivo](capturas/03_instructivo.png) | **Instructivo** (`--instructivo`): láminas con las reglas; botones de página anterior, volver y siguiente. |

## En la partida

| | |
|---|---|
| ![Juego](capturas/04_juego.png) | **El juego**: la cámara cerca, detrás del personaje (`N`: media o lejos), el HUD compacto, la brújula, el clima y la salud. |
| ![Controles](capturas/05_controles.png) | **Controles** (F1, `--controles`). |
| ![Pausa](capturas/06_pausa.png) | **Pausa** (Esc, `--pausa`): continuar, guardar, cargar, instructivo, al título, salir. |
| ![Guardar](capturas/07_guardar.png) | **Guardar** (`--guardar`): la minifoto es la partida al pausar. |

## Menú de acciones (L): acciones, obras, fabricar, reparar

| | |
|---|---|
| ![Acciones](capturas/08_acciones.png) | **Acciones** (`--pestana 0`). |
| ![Obras](capturas/09_obras.png) | **Obras en grupo** (`--pestana 1`): las grises no se pueden aún (falta oficio o cuadrilla). |
| ![Fabricar](capturas/10_fabricar.png) | **Fabricar** (`--pestana 2`): punto turquesa = a mano; los ingredientes, como iconos con lo que tienes / lo que hace falta. |
| ![Reparar](capturas/11_reparar.png) | **Reparar** (`--pestana 3`): la barra al pie es el estado de la pieza. |

## Inventario y equipo

| | |
|---|---|
| ![Inventario](capturas/12_inventario.png) | **Inventario** (Tab, `--inventario`): dos columnas; arriba, los contenedores a mano (bolsillos, mochila, alforjas, carreta, campamento). |
| ![Equipo](capturas/13_equipo.png) | **Equipo** (P, `--equipo`): los nueve huecos de armadura alrededor de la figura y los tres amuletos; a la derecha, sus cifras y la salud. |

### El equipo puesto (v0.17.1)

El del patrón del usuario, en el cuerpo común (`assets/models/README.md`, «El equipo de los humanoides: el patrón»). Los cascos, cada uno en la cabeza del maniquí y de tres cuartos (`--ver armadura.casco.<nombre> --desde tres_cuartos`): el montaje, [`capturas/los_cascos.png`](capturas/los_cascos.png). Siete van donde los colocó el usuario en sus referencias (`arte/fuentes/patron/cascos_colocados.glb`); el culto, que no tiene referencia, con la regla que sale de ellas (`assets/models/README.md`, «Cascos»).

| | |
|---|---|
| ![Equipo guardado](capturas/equipo_guardado.png) | **Guardado** (`--ver personaje.base.cuerpo_comun --patron guardado`): la coraza y las botas con el cuerpo, el casco en la cabeza, el escudo, la aljaba y el arco a la espalda, y el sable y la daga al costado. |
| ![Equipo empuñado](capturas/equipo_empunado.png) | **Empuñado** (`--patron empunado`): el sable en la mano derecha y el escudo en el antebrazo. |
| ![Los cascos](capturas/los_cascos.png) | **Los ocho cascos**, puestos: el oro del padre, el fieltro, el culto y la máscara del culto (arriba); el laminar de cuero, el bronce, las escamas de hierro y la malla (abajo). |

## Combate y mundo

| | |
|---|---|
| ![Jinetes](capturas/14_jinetes.png) | **Jinetes bandidos** (`--enemigos jinetes`): sentados en la silla de su caballo estepario (v0.17.3). |
| ![Jinete](capturas/jinete.png) | **A caballo** (`--montado quieto --giro-camara 90`): el jugador sentado en la silla, con los pies en los estribos y las manos en las riendas (v0.17.3). |
| ![Al galope](capturas/jinete_galope.png) | **Al galope tendido** (`--montado galope --giro-camara 90 --vista media`): la montura anda con el clip de su velocidad, acelerado para que los cascos no patinen, y el jinete sube y baja con el lomo (v0.17.5). |
| ![El rebaño](capturas/rebano_ovejas.png) | **El rebaño de ovejas** (`--pos -12 17 --rumbo 319 --dron 7 --dia 10`): cada una con su pelaje, crema, crema clara, gris, parda o negra (`src/sim/coats.h`, v0.17.5). |
| ![La liebre salta](capturas/liebre_saltos.png) | **La liebre a saltos** (`--liebre paso --vista media --dia 10`, ocho cuadros seguidos): sentada en cuclillas, salta, cae sobre las manos y se vuelve a sentar; quieta mientras está sentada (v0.17.5). |
| ![La liebre huye](capturas/liebre_huida.png) | **La liebre huye** (`--liebre galope --vista media`, con nieve): blanca, al galope a saltos largos (v0.17.5). |
| ![La banda](capturas/gente_banda.png) | **Una banda de bandidos** (`--enemigos bandidos --vista cerca`, 110 cuadros): cada uno es una de las 67 personas, elegida por su papel y su región, con sus colores; sin nada encima, solo lo que empuña (v0.18.0). |
| ![Una persona](capturas/gente_persona.png) | **Una persona** (`--ver personaje.gente.p24 --patron empunado`): la malla de Hunyuan3D tal cual, con el esqueleto del maniquí y los clips de su clase, y la textura por partes: lo de frente, de su imagen; lo demás, de su pintada de Hunyuan3D-2 Paint (v0.18.1), cada texel de su propio triángulo (v0.25.0). |
| ![Botín](capturas/15_botin.png) | **Bolsas de botín** (`--botin`). |
| ![Galería](capturas/16_galeria.png) | **Galería de modelos** (`--galeria`): todos los objetos del inventario a escala. |

### Las manos

Los cuatro botones (`H J K L`, abajo a la derecha) según lo que está fuera; la espada y el escudo se guardan por separado (`1` y `2`, [PLAN_TACTICO_Y_CUEVAS.md](PLAN_TACTICO_Y_CUEVAS.md), A1). El montaje: [`capturas/las_manos.png`](capturas/las_manos.png).

| | |
|---|---|
| ![Escudo solo](capturas/manos_escudo.png) | **El escudo solo** (`--enemigos bandidos --manos escudo`): la espada al cinto; puñetazo, parry con el escudo, cubrirse y carga. |
| ![Espada sola](capturas/manos_espada.png) | **La espada sola** (`--manos espada`): el escudo a la espalda; golpe, parry, parar con el arma y patada. |
| ![Nada](capturas/manos_nada.png) | **Todo guardado** (`--manos nada`): puñetazo, la llave y patada; sin bloqueo. |
| ![Rehén](capturas/manos_rehen.png) | **Con un rehén** (`--enemigos bandidos --rehen`): `H` lo ejecuta, `J` lo empuja, `G` lo suelta. |

### La guardia, la lanza y el último aliento (v0.17.4)

Los arreglos del combate: la guardia que se sostiene y se cansa, la lanza ligera aparte del escudo (la casilla `5`) y lo que pasa al quedarse sin vida. El montaje: [`capturas/el_combate.png`](capturas/el_combate.png).

| | |
|---|---|
| ![Guardia](capturas/combate_guardia.png) | **La guardia** (`--tecla k 30 200`, `K` mantenida): el escudo en alto delante del pecho, de frente, mientras se sostiene la tecla. |
| ![Guardia rota](capturas/combate_guardia_rota.png) | **La guardia que cae** (`--aguante 0.01 --tecla k 21 400`): sin aguante el brazo cede, el escudo baja y `K` queda en gris hasta recobrar el aliento. |
| ![Estocada](capturas/combate_estocada.png) | **La estocada** (`--usar-casilla 5 20 --tecla h 60 2`): la lanza en la mano derecha, sin tocar el escudo, golpea de punta. |
| ![Apuntar](capturas/combate_apuntar.png) | **Arrojar la lanza** (`--usar-casilla 5 20 --tecla j 40 60`): mantener `J` la levanta sobre el hombro y apunta con la cámara; al soltar, vuela. |
| ![De rodillas](capturas/combate_rodillas.png) | **El último aliento** (`--ultimo-aliento rodillas`): de rodillas, con la cuenta para levantarse y el halo oscuro. |
| ![En pie](capturas/combate_en_pie.png) | **En pie, con la vista en túnel** (`--ultimo-aliento en_pie`): «último aliento» en la salud hasta sanar; si cae otra vez antes, muere. |

### La barra, el objetivo y la cobertura

El resto del sistema táctico ([PLAN_TACTICO_Y_CUEVAS.md](PLAN_TACTICO_Y_CUEVAS.md), A2 a A4):

| | |
|---|---|
| ![Barra](capturas/tactico_barra.png) | **La barra rápida desde el inventario** (`--inventario`): abajo, la fila de las diez casillas (`1` a `0`); un número, o un toque en la fila, pone ahí lo elegido. |
| ![Objetivo](capturas/tactico_objetivo.png) | **El objetivo** (`--enemigos bandidos --objetivo`, como pulsar `O`): el elegido lleva la barra de vida con marco dorado. |
| ![Cobertura](capturas/tactico_cobertura.png) | **A cubierto** (`--cubierto --enemigos bandidos`): `C` junto a una roca del mundo; «OCULTO» arriba y lo que se puede hacer al pie. |

## Las cuevas

Una por guarida ([PLAN_TACTICO_Y_CUEVAS.md](PLAN_TACTICO_Y_CUEVAS.md), B1 a B3, y [PLAN_CUEVAS_GRANDES.md](PLAN_CUEVAS_GRANDES.md)). Con `--ir boca-<tipo>` (afuera), `--explorar` (F en la boca) y
`--cueva tipo[:lugar]` (adentro; `--antorcha`, encendida; `--cueva-f`, como pulsar F). Los montajes:
[`capturas/las_cuevas.png`](capturas/las_cuevas.png), cada tipo por dentro,
[`capturas/cuevas_por_tipo.png`](capturas/cuevas_por_tipo.png), los detalles de adentro (C3 a C14),
[`capturas/cuevas_detalles.png`](capturas/cuevas_detalles.png), las cuevas vivas (D1 a D8),
[`capturas/cuevas_vivas.png`](capturas/cuevas_vivas.png), y las trampas y el escondite (D9 y D10),
[`capturas/cuevas_juego.png`](capturas/cuevas_juego.png).

| | |
|---|---|
| ![Boca de forajidos](capturas/cueva_boca_forajidos.png) | **La boca de un refugio de forajidos** (`--ir boca-forajidos`): la roca de voxeles con su arco y su túnel, las antorchas, la escalera al saliente y la estacada; sus guardias salen a pelear. |
| ![Boca de fieras](capturas/cueva_boca_fieras.png) | **La boca de una guarida de fieras** (`--ir boca-animal`): la roca sola, con su arco natural, el liquen y el pasto en lo alto, y las dos rocas bajas del umbral. |
| ![Boca del imperio](capturas/cueva_boca_imperio.png) | **La boca de un almacén del imperio** (`--ir boca-imperio`): el saliente de piedra con su baranda, los estandartes y la guardia imperial. |
| ![Boca de una tribu](capturas/cueva_boca_tribu.png) | **La boca de un refugio de una tribu** (`--ir boca-tribu`): la cortina de cuero corrida, el sol pintado sobre el arco y el bastidor con un cuero. |
| ![Boca abandonada](capturas/cueva_boca_abandonada.png) | **La boca de una cueva abandonada** (`--ir boca-abandonada`): en el desierto, la arenisca en estratos; la fachada de una civilización desaparecida (jambas, dintel, nichos y hornacina), la escalera rota y la reja caída a un costado. |
| ![Explorar](capturas/cueva_explorar.png) | **Junto a la boca, F explora** (`--ir boca-abandonada --caminar adelante`; con `--explorar`, como si se pulsara): el aviso «F: explorar la cueva». La cueva se carga aparte, con «Explorando la cueva...» en pantalla. |
| ![La escena de la entrada](capturas/cueva_escena.png) | **La escena de la entrada** (`--ir boca-abandonada --explorar`, v0.26.0): el jugador saca el sable y la antorcha y camina hacia la boca, que la cámara encuadra entera (la fachada, la escalera rota); abajo a la derecha, «Esc, Enter o F: saltar» (en táctil, «Toca la pantalla para saltar»): el salto va al fundido a negro. |
| ![Pasillo](capturas/cueva_pasillo.png) | **Un pasillo con sus vueltas** (`--cueva tribu:pasillo3 --antorcha`): de 10 m o más, alumbrado por la antorcha, en la roca ocre y lisa de la tribu; desde la v0.26.0 lo cava el caminante al azar, más alto (3,8 m) y enrevesado (en el minimapa). |
| ![Guarida](capturas/cueva_fieras.png) | **Adentro de una guarida de fieras** (`--cueva animal:nido --antorcha`): el nido con sus huevos, una osamenta con su cráneo y su costillar y los hongos que brillan, sobre la grava mojada. |
| ![Cisterna](capturas/cueva_habitada.png) | **La Cisterna de los forajidos** (`--cueva forajidos:0 --antorcha`): a lo lejos, la fogata con sus jergones y, en la pared, las antorchas en sus soportes; la sala, de unos 15 m de radio, se pierde en lo oscuro más allá de la luz. |
| ![Prisionero](capturas/cueva_prisionero.png) | **Un prisionero** (`--cueva forajidos:dialogo`): lo que dice, si se lo ve sincero, y romper las cadenas o dejarlo. |
| ![Rescate](capturas/cueva_rescate.png) | **Se une a la tribu** (`--cueva imperio:dialogo --cueva-f`): la tropa pasa de 7 a 8 y la celda queda abierta. |
| ![Traición](capturas/cueva_traicion.png) | **Te traiciona** (`--cueva forajidos:dialogo --cueva-f`): te golpea, te roba algo de lo que llevas (aquí, dos de agua hervida) y huye. |
| ![A oscuras](capturas/cueva_oscura.png) | **Una recámara a oscuras** (`--cueva abandonada:1`): sin antorcha se ve apenas alrededor. |
| ![Con la antorcha](capturas/cueva_antorcha.png) | **La misma, con la antorcha** (`--antorcha`): una estalagmita de voxeles y una roca del decorado. |
| ![Fieras](capturas/cueva_tipo_fieras.png) | **Una guarida de fieras por dentro** (`--cueva animal:poza --antorcha`): el lago de la Cisterna, con la luz fría que le cae encima del agujero de la bóveda, y los hongos que brillan; la caliza gris azulada y la bruma azul. |
| ![Racimos](capturas/cueva_tipo_fieras_racimo.png) | **Los racimos de estalagmitas** (`--cueva animal:estalagmitas --antorcha`): sobre su colada, junto a la pared. |
| ![Abandonada](capturas/cueva_tipo_abandonada.png) | **Una cueva abandonada** (`--cueva abandonada:claraboya --antorcha`): la luz del día entra por el agujero de la bóveda, con su polvo, sobre una columna rota; al lado, el derrumbe con musgo; las losas rotas, con musgo en las juntas y grava donde faltan, un charco, un fogón viejo, el botín y la niebla verde. |
| ![Forajidos](capturas/cueva_tipo_forajidos.png) | **Un refugio de forajidos** (`--cueva forajidos:jergon --antorcha`): los jergones de paja con su manta de lana gris alrededor de la fogata, la tierra con paja y, en la pared, las rayas de conteo. |
| ![Tribu](capturas/cueva_tipo_tribu.png) | **El refugio de una tribu** (`--cueva tribu:alfombra --antorcha`): las alfombras de fieltro junto al hogar, con su anillo de piedras sueltas, sobre la tierra roja; en la pared, los tapices y las antorchas. |
| ![Pinturas](capturas/cueva_tipo_tribu_pintura.png) | **Las pinturas de la tribu** (`--cueva tribu:pintura --antorcha`): manos en negativo y cazadores con un ciervo. |
| ![Imperio](capturas/cueva_tipo_imperio.png) | **El salón de un almacén del imperio** (`--cueva imperio:0 --antorcha --dron 9 --camara 0.35`): los braseros en ronda, las columnas y las losas en hiladas, entre muros de sillares. |
| ![Túnel](capturas/cueva_tipo_imperio_tunel.png) | **Un túnel labrado** (`--cueva imperio:pasillo2 --antorcha`): sillares, la bóveda de cañón de ladrillo y el suelo de losas en hiladas; más alto desde la v0.26.0. |
| ![Cofre](capturas/cueva_cofre.png) | **Un cofre** (`--cueva forajidos:cofre --antorcha --dron 3 --camara 0.35`): de vóxeles, de tablas con flejes y cerradura de hierro; F lo abre y queda con la tapa levantada contra el fondo, vacío. Al lado, una estalagmita y, en la pared, una antorcha. |
| ![Estalagmita](capturas/cueva_estalagmita.png) | **Una estalagmita** (`--cueva animal:estalagmita --antorcha --dron 3 --camara 0.25`): de calcita, en la caliza gris azulada de una guarida; detrás, otras y una columna. |
| ![Derrumbe](capturas/cueva_derrumbe.png) | **Un derrumbe** (`--cueva abandonada:derrumbe --antorcha --dron 5 --camara 0.3`): bloques y piedras caídos junto a la pared, con musgo encima; tapa el paso. |
| ![Fuente](capturas/cueva_fuente.png) | **Una fuente** (`--cueva animal:fuente --antorcha --dron 3 --camara 0.3`): la pila de roca contra la pared, mojada por dentro, y el hilo de agua que cae en arco de una grieta, con sus gotas y las ondas. |
| ![Lago](capturas/cueva_lago.png) | **El lago de una guarida** (`--cueva animal:lago --antorcha --dron 9 --camara 0.25`): en la Cisterna, la luz fría que baja del agujero de la bóveda y brilla en el agua; lo hondo, en el medio, no se camina; la orilla, sí. |
| ![Osamenta](capturas/cueva_osario.png) | **Una osamenta** (`--cueva animal:osamenta --antorcha --dron 3 --camara 0.3`): el cráneo, los huesos largos y el costillar de una presa, sobre la grava. |
| ![Antorcha de pared](capturas/cueva_antorcha_pared.png) | **Una antorcha de la pared** (`--cueva forajidos:antorcha_pared --antorcha --dron 2.5 --camara 0.15`): la planchuela de hierro clavada en la roca, el brazo con su aro, el palo y la cabeza envuelta en trapo, con su llama. |
| ![Celdas](capturas/cueva_celda.png) | **Las celdas del calabozo** (`--cueva forajidos:celda --antorcha --dron 3 --camara 0.25`): los barrotes y, detrás de cada una, el muro de piedras, las cadenas con sus argollas, la paja y los cuencos; adentro, los prisioneros, de rodillas (desde la v0.29.0, con las mallas de la gente). |
| ![Puerta](capturas/cueva_puerta.png) | **La puerta del calabozo** (`--cueva forajidos:puerta --antorcha --dron 7 --camara 0.15`): el marco de madera a los lados de la abertura y las dos hojas de tablas abiertas contra la roca, sin cerrar el paso; si hay fuego en la sala, su luz se ve entre las tablas. |
| ![Escalera](capturas/cueva_escalera.png) | **Una escalera del imperio** (`--cueva imperio:pasillo5 --antorcha`): en los pasillos de subida empinados, escalones de piedra con la huella de losas y la contrahuella más oscura, bajo la bóveda de ladrillo. |
| ![Arco](capturas/cueva_arco.png) | **El arco de una escalera** (`--cueva imperio:arco --antorcha --dron 3 --camara 0.2`): donde la escalera entra a una sala, las jambas con su imposta y el arco de medio punto de dovelas, con la clave que sobresale. |
| ![La boca desde adentro](capturas/cueva_boca_adentro.png) | **La boca vista desde adentro, de día** (`--cueva abandonada:boca --dron 6 --camara 0.45`): el hueco encandilado, con la forma de un arco natural; el resplandor se come sus bordes, los rayos bajan hasta el suelo del vestíbulo y el polvo flota en la luz. |
| ![La boca de noche](capturas/cueva_boca_adentro_noche.png) | **La boca de noche** (`--cueva abandonada:boca --minuto 18`): apenas el azul de la luna. |
| ![Gotas](capturas/cueva_gotas.png) | **El racimo de estalactitas** (`--cueva animal:racimo --antorcha --dron 4 --camara 0.2`): de la punta de cada una cae una gota cada tanto (D1), con su anillo al llegar al suelo. |
| ![Murciélagos](capturas/cueva_murcielagos.png) | **Un murciélago espantado** (`--cueva animal:murcielagos --antorcha`): con la antorcha cerca, la colonia de la bóveda de la Cisterna se echa a volar sobre el lago y la luz del agujero (D2); al rato vuelve a colgarse. |
| ![Pelea](capturas/cueva_pelea.png) | **La pelea junto al fuego** (`--cueva forajidos:fogata --antorcha --dron 6 --camara 0.35`): los forajidos que viven en la Cisterna pelean con el combate de siempre (D8); cuatro a la vez son demasiados: el jugador cae de rodillas, con su último aliento, y nadie lo remata. Sobre el fuego, el humo (D3). |
| ![Niebla](capturas/cueva_niebla.png) | **La niebla de una abandonada** (`--cueva abandonada:claraboya`): baja, verdosa, a ras del suelo de la Cisterna, bajo la luz del agujero (D3). |
| ![Lo verde](capturas/cueva_verde.png) | **Lo verde de la boca** (`--cueva animal:boca`): helechos al pie de la pared y raíces que cuelgan donde llega la luz de afuera (D4). |
| ![Veta](capturas/cueva_veta.png) | **Una veta de hierro** (`--cueva abandonada:veta --antorcha --dron 2.5 --camara 0.2`): con la antorcha cerca, sus puntos de mineral destellan, rojizos (D5). |
| ![Odre](capturas/cueva_odre.png) | **El odre en la fuente** (`--cueva animal:fuente --antorcha --usar-casilla 3 20`): «3: llenar el odre o beber (agua de la fuente, limpia)», y el odre se llena (D6). |
| ![Abrigo](capturas/cueva_abrigo.png) | **El abrigo de la roca** (`--dia 24 --cueva animal:1 --antorcha`): en invierno, bajo el minimapa, «adentro · 10 °C»; afuera hiela (D7). |
| ![Fiera](capturas/cueva_fiera.png) | **La fiera de la guarida** (`--cueva animal:fiera --antorcha`): un coyote, que dormía junto al nido; la antorcha lo despierta y viene por ti («!»). |
| ![Huye](capturas/cueva_huye.png) | **Huye malherida** (`--cueva animal:fiera --antorcha --renombre 10` y unos golpes): con renombre, la fiera herida huye de sala en sala hacia la boca (al fondo); vuelve al día siguiente. |
| ![Botín](capturas/cueva_botin.png) | **Sin renombre, a muerte** (`--cueva animal:nido --antorcha` y unos golpes): la fiera cae y deja su botín (carne y piel); «F: recoger el botín». Ganar el combate suma renombre. |
| ![Trampa](capturas/cueva_trampa.png) | **La losa que se hunde** (`--cueva imperio:trampa --antorcha --camara 0.75 --dron 2.4`): en un pasillo del imperio, con la antorcha, una losa más clara con su junta oscura ocupa la mitad del ancho; en la pared de su lado, los agujeros de los dardos. Por el otro lado se pasa, y «F: trabar la losa suelta con una piedra» (D9). |
| ![A oscuras](capturas/cueva_trampa_oscura.png) | **La misma, a oscuras** (sin `--antorcha`): no se ve nada; quien va por el medio la pisa. |
| ![Pisada](capturas/cueva_trampa_pisada.png) | **Pisada** (`--cueva imperio:trampa_encima --antorcha --camara 0.8 --dron 3`): los dardos quedan clavados en la otra pared y la pierna sangra («herido · sangra»). Disparada, la losa queda hundida y vacía, y así se guarda en la partida. |
| ![Escondite](capturas/cueva_escondite.png) | **La pared falsa** (`--cueva abandonada:escondite --antorcha --camara 0.3 --dron 3`): con la antorcha, la grieta en la roca de una recámara; el polvo se mete en ella y la llama se inclina hacia allá. «F: golpear la pared (el aire pasa por una grieta)»: suena hueca (D10). |
| ![Nicho](capturas/cueva_escondite_abierto.png) | **El nicho abierto** (lo mismo y F dos veces): la pared rota, con su borde de piedras y el escombro en el suelo; lo de adentro (plata, especias, provisiones, flechas, un arma, una armadura y un trozo de mapa) pasa a lo que llevas, y al rato «Lees el trozo de mapa: marca una ciudad enterrada a 590 m al oeste (M)». Abierto y vacío, así se guarda. |

## El mundo

Ver [MUNDO.md](MUNDO.md). Con `--ir lugar` y `--orbital`:

| | |
|---|---|
| ![Orbital](capturas/orbital_1206_30.png) | **Vista orbital** (F5, `--orbital 30 0.5`): el gran círculo con sus cinco regiones, el canal, el mar y el muro; las manchas negras, las tierras quemadas (v0.21.0); torres doradas: capitales; blancas: aldeas; rojas: guaridas; turquesa: el jugador. |
| ![Bosque](capturas/mundo_bosque.png) | **Bosque de coníferas** (`--ir bosque`): los pinos y los arces de voxeles (v0.14.1); con la cámara lejana, la copa que tapa al personaje no se dibuja. |
| ![Altiplano](capturas/mundo_altiplano.png) | **Altiplano glaciar** (`--ir altiplano`). |
| ![Mar](capturas/mundo_mar.png) | **Costa de fiordos y el mar** (`--ir mar`). |
| ![Arrecife](capturas/mundo_arrecife.png) | **El arrecife** (`--ir arrecife`, v0.17.0): junto a la playa, el agua clara deja ver el pasto marino y las algas; más allá, el mar hondo se oscurece como una niebla. |
| ![Linde del bosque](capturas/mundo_linde-bosque.png) | **De la estepa al bosque** (`--ir linde-bosque`, v0.17.0): en manchas, bosquecillos y claros. |
| ![Linde del desierto](capturas/mundo_linde-desierto.png) | **De la estepa al desierto** (`--ir linde-desierto`, v0.17.0): el pasto y las matas, secos, sin flores. |
| ![Bosque seco](capturas/mundo_bosque-seco.png) | **La frontera del bosque con el desierto** (`--ir bosque-seco`, v0.17.0): los árboles secos y muertos, sobre el suelo pajizo. |
| ![Muro](capturas/mundo_muro.png) | **El cañón y el muro del desierto** (`--ir muro`): los estratos de los badlands, en franjas que siguen la altura (v0.14.2). |
| ![Panorama del muro](capturas/mundo_panorama-muro.png) | **El muro del cañón entero** (`--ir panorama-muro`, a 520 m): promontorios, cárcavas en V y agujas en el filo; de lejos, las mismas franjas (la rampa de la malla lejana). |
| ![Hielo](capturas/mundo_hielo.png) | **El frente del glaciar** (`--ir hielo`): una pared casi a pique en columnas, con grietas azules y bloques de hielo caídos al pie (v0.14.2). |
| ![Panorama del hielo](capturas/mundo_panorama-hielo.png) | **El muro de hielo entero** (`--ir panorama-hielo`, a 520 m). |
| ![Canal](capturas/mundo_canal.png) | **El gran canal** (`--ir canal`). |
| ![Capital](capturas/mundo_capital.png) | **Una capital** (`--ir capital`): la del Principado de los Pinos Negros. |
| ![Aldea](capturas/mundo_aldea.png) | **Una aldea** del desierto (`--ir aldea`). |
| ![Guarida](capturas/mundo_guarida.png) | **Una guarida** (`--ir guarida`). |
| ![Lago](capturas/mundo_lago.png) | **Un lago** (`--ir lago`): el más grande fuera del bosque, del otro lado de su desborde ([AGUA.md](AGUA.md)). |
| ![Desborde](capturas/mundo_desborde.png) | **El desborde de un lago** (`--ir desborde`): por ahí sale su río. |
| ![Cascada](capturas/mundo_cascada.png) | **Una cascada** (`--ir cascada`): la más grande tierra adentro, desde abajo. |
| ![Lengua](capturas/mundo_lengua.png) | **El pie del glaciar** (`--ir lengua`): la morrena, lo más bajo junto al muro de hielo. |

### Las estaciones del agua

El mismo lugar en dos momentos del año ([AGUA.md](AGUA.md), fase 2), con `--dia` (la primavera empieza el día 1;
el verano, el 8; el otoño, el 15; el invierno, el 22):

| | |
|---|---|
| ![Meandro en otoño](capturas/estacion_meandro_otono.png) | **Un río del glaciar** (`--dia 17 --ir meandro`): todavía con agua. |
| ![Meandro seco](capturas/estacion_meandro_invierno.png) | **El mismo, seco** (`--dia 20`): con la helada, el glaciar no suelta agua y queda el cauce de cantos. |
| ![Lago en otoño](capturas/estacion_lago_otono.png) | **Un lago glaciar** (`--dia 21 --ir lago --dron 30`): los grandes se hielan después que los chicos. |
| ![Lago helado](capturas/estacion_lago_invierno.png) | **El mismo, helado** (`--dia 25`). |
| ![Mar en deshielo](capturas/estacion_mar_deshielo.png) | **El mar al romperse su hielo** (`--dia 5 --ir mar`): el hielo de la costa y los témpanos a la deriva. |
| ![Mar helado](capturas/estacion_mar_invierno.png) | **El mar helado en la costa** (`--dia 26`). |
| ![Lengua en primavera](capturas/estacion_lengua_primavera.png) | **La lengua del glaciar** (`--dia 6 --ir lengua`): cubre la morrena. |
| ![Lengua en verano](capturas/estacion_lengua_verano.png) | **La morrena en el verano** (`--dia 9`): el glaciar se retiró. |

### Hielo, nado y pesca

La tribu en el agua y la pesca en el hielo ([AGUA.md](AGUA.md), fase 3), con `--trampa`:

| | |
|---|---|
| ![Nado](capturas/agua_nado.png) | **La escolta cruza un río a nado** (`--dia 11 --ir meandro --trampa nado`): con la cabeza afuera, hacia el jugador en la orilla. |
| ![Orilla](capturas/agua_orilla.png) | **Y sale a la orilla** (el mismo, unos segundos después). |
| ![Hundido](capturas/agua_hundido.png) | **Un compañero rompió el hielo** (`--dia 25 --ir lago --trampa hundido`): espera, con la cabeza afuera, a que lo saquen (F). |
| ![Pesca](capturas/agua_pesca.png) | **El agujero para pescar** (`--dia 25 --ir lago --trampa agujero`): abierto con el picahielo sobre el lago helado. |

### Cómo se ve el agua

El shader del agua ([AGUA.md](AGUA.md), fase 4), en verano (`--dia 11`):

| | |
|---|---|
| ![Corriente](capturas/agua_corriente.png) | **La corriente de un río** (`--ir meandro --trampa nado`): la superficie avanza aguas abajo, y quien nada lleva su anillo de espuma. |
| ![Olas](capturas/agua_olas.png) | **Las olas del mar en las rocas** (`--ir mar --dron 6 --camara 0.45`): el oleaje, y la espuma que va y viene en la costa y el basalto. |
| ![Lago](capturas/agua_lago.png) | **Un lago glaciar** (`--ir desborde`): el vaivén, las ondas que se cruzan y la espuma fina de la orilla. |
| ![Rápidos](capturas/agua_rapidos.png) | **Los rápidos de un arroyo** (`--ir rapidos`): la corriente y la espuma en lo bajo, entre los cantos. |
| ![Cascada](capturas/agua_cascada.png) | **Una cascada de cerca** (`--ir cascada-pie`): la cortina que baja, la espuma y la bruma al pie. |
| ![Respaldo](capturas/agua_respaldo.png) | **El agua sin su shader** (`--sin-shader`): lo que queda si el teléfono no lo compila (las ondas y la malla de espuma de antes). |

### Las naves

La nave de cada embarcadero, con sus remeros y el pescador ([AGUA.md](AGUA.md), «Las naves»), en verano (`--dia 11`):

| | |
|---|---|
| ![Saliendo a remo](capturas/naves_remando.png) | **La nave de escudos sale del puerto** (`--minuto 1.2 --ir bote --vista media`): los remeros en dos filas, con los remos junto al casco. |
| ![De costado](capturas/naves_costado.png) | **De camino, de costado** (`--minuto 2.2 --ir bote-lado --vista media`): el jugador nada a su lado. |
| ![Pescando](capturas/naves_pesca.png) | **Pescando** (`--minuto 8 --ir bote-lado --vista media`): los remos quietos en el agua y la caña del pescador en la popa. |

En invierno (`--dia 26 --minuto 7`), con el mar helado, la nave queda varada en su amarre y abandonada
([AGUA.md](AGUA.md), «Las naves», v0.18.10):

| | |
|---|---|
| ![Varada, de atrás](capturas/naves_varada.png) | **Varada en el hielo** (`--ir bote --vista media`): en su amarre a mediodía, ladeada a un costado y sin remeros. |
| ![Varada, de costado](capturas/naves_varada_lado.png) | **De costado** (`--ir bote-lado --vista media`): el jugador camina sobre el mar helado junto al casco vacío. |

Las naves mercantes ([AGUA.md](AGUA.md), «Las naves mercantes», v0.18.11), en el mundo 1206: la del primer puerto llega
el día 8 con tres marineros, y la del primer muelle, el día 13 (desde que las capitales van a lo más llano, el 24/12):

| | |
|---|---|
| ![Llega](capturas/mercante_llega.png) | **Llega al alba** (`--dia 8 --minuto 0.75 --ir mercante --vista media`): entra remando desde mar abierto. |
| ![Amarrada](capturas/mercante_amarrada.png) | **Amarrada** (`--dia 8 --minuto 7 --ir mercante --vista media`): los remeros en descanso y el mercader al timón, con el embarcadero detrás. |
| ![El comercio](capturas/mercante_dialogo.png) | **El comercio en el puerto** (`--dia 8 --minuto 7 --comerciar puerto --vista media`): con la nave amarrada, lo de tierras lejanas y los marineros que buscan con quién seguir. |
| ![Contratar](capturas/mercante_marineros.png) | **Contratar un marinero** (`--dia 8 --minuto 7 --comerciar contratar --vista media`): el primero se une a la tribu por su plata, y quedan los otros dos. |
| ![El muelle](capturas/mercante_muelle.png) | **En un muelle** (`--dia 13 --minuto 7 --comerciar muelle --vista media`): la nave de carga, más chica, sin oro y sin marineros esa vez. |

### Los puentes y el agua más ancha

Los puentes largos sobre los ríos, los trenzados y el canal del bosque, y el de los arroyos, con los modelos del usuario
([AGUA.md](AGUA.md), «Los puentes y el agua más ancha»), en verano (`--dia 11 --minuto 7`, mundo 1206):

| | |
|---|---|
| ![De lado](capturas/puentes_lado.png) | **El puente entero, de lado** (`--ir puente-arco`): las rampas de piedra en las orillas, los tramos sobre las pilas y el arco en el medio. Cada pila, una sola: la alta, sobre sus cimientos hasta el agua. |
| ![Las pilas](capturas/puentes_pila.png) | **Las pilas, sin apilar** (`--ir puente-pila`): de tres cuartos desde el río, frente a la junta más honda. La pila alta se angosta hasta su viga, bajo los tramos, y abajo de su zócalo siguen derechos los cimientos de piedra, con su misma planta, hasta el fondo. |
| ![La escolta](capturas/puentes_escolta.png) | **La escolta lo cruza** (`--ir puente-tablero --escolta seguir --caminar adelante`, 200 cuadros): sube por la rampa y va por el tablero, entre las barandas. |
| ![El jinete](capturas/puentes_jinete.png) | **A caballo** (`--ir puente-tablero --montado trote --vista media`): la montura va sobre el tablero. |
| ![El del canal](capturas/puentes_canal.png) | **El puente del canal** (`--ir puente-canal`), sobre el canal ya más ancho, con el muro de roca enfrente. |
| ![Su cruce](capturas/puentes_canal_cruce.png) | **Se cruza hasta el pie del muro** (`--ir puente-canal-tablero --caminar adelante --vista media`, 1300 cuadros): la frontera invisible deja pasar por el tablero. |
| ![El de un arroyo](capturas/puentes_arroyo.png) | **El de un arroyo** (`--ir puente-arroyo --vista media`): el completo del usuario en lugar del de OpenGameArt, con sus rampas de piedra en las orillas y el arco sobre el cauce. |
| ![Cruzando el arroyo](capturas/puentes_arroyo_cruce.png) | **Cruzándolo** (`--ir puente-arroyo-tablero --caminar adelante --vista media`, 75 cuadros): en el medio del arco, entre las barandas, con el arroyo debajo. |

El meandro (`mundo_meandro.png`), el canal (`mundo_canal.png`) y el muro desde la orilla (`borde_muro_canal.png`) ya
salen con el agua más ancha.

### Las murallas de piezas

Las murallas de las capitales, los fuertes y las fortalezas derruidas, con las piezas del usuario ([MUNDO.md](MUNDO.md),
«Las murallas»), en verano (`--dia 11 --minuto 7`, mundo 1206):

| | |
|---|---|
| ![La estepa](capturas/murallas_estepa.png) | **La estepa** (`--ir muralla-estepa`): la empalizada sobre su talud, las torres de madera sobre su zócalo de piedra y la puerta con su antemuro. |
| ![El bosque](capturas/murallas_bosque.png) | **El bosque** (`--ir muralla-bosque`): la empalizada de troncos con sus torres de madera y, en el medio, el portón de madera y piedra. |
| ![El altiplano](capturas/murallas_altiplano.png) | **El altiplano** (`--ir muralla-altiplano`): el muro de piedra con las cabezas de las vigas y las torres de piedra, redondas y en talud (la malla mejorada del usuario), en el llano. |
| ![Los fiordos](capturas/murallas_fiordos.png) | **Los fiordos** (`--ir muralla-fiordos`): el muro de piedra con sus torres redondas y la torre de la puerta, hueca: se pasa por su medio, y la guardia espera delante. |
| ![El desierto](capturas/murallas_desierto.png) | **El desierto** (`--ir muralla-desierto`): el muro de adobe, el portón de adobe entre sus dos torres y, adentro, el recinto de adentro. |
| ![El adarve](capturas/murallas_adarve.png) | **El adarve** (`--ir adarve-bosque`): arriba de la empalizada, mirando hacia la torre de madera, con guardias y, al costado, la escalera que baja derecho hacia adentro. |
| ![La torre](capturas/murallas_torre.png) | **La puerta de una torre** (`--ir torre-desierto`): las hojas del portón de adobe, cerradas; «F: subir a la torre». |
| ![La torre de madera](capturas/murallas_torre_madera.png) | **La torre de madera** (`--ir torre-estepa`): su puerta, las hojas del portón de madera en el vano de su zócalo de piedra. |
| ![La torre de piedra](capturas/murallas_torre_piedra.png) | **La torre de piedra** (`--ir torre-altiplano`): la redonda del altiplano, con las hojas del portón de adobe en su cara de piedra. |
| ![La torre redonda](capturas/murallas_torre_redonda.png) | **La torre redonda** (`--ir torre-fiordos --dron 16 --camara 0.7`): la de los fiordos, de piedra seca, con su puerta («F: subir a la torre»), su terraza almenada arriba del adarve y un guardia en el muro. |
| ![El fuerte](capturas/murallas_fuerte.png) | **Un fuerte con su guarnición** (`--ir fuerte`): el de la estepa seca, de adobe, con sus ocho torres y sus guardias (sus terrazas, adentro: abajo, «Las ciudadelas»). |
| ![La ruina](capturas/murallas_ruina.png) | **Una fortaleza derruida** (`--ir fortaleza --dron 42`): la del bosque, en un claro entre los pinos (desde arriba, se ve un tramo de empalizada hundido e inclinado; las torres de madera se pudrieron). |
| ![La escalonada](capturas/murallas_escalonada.png) | **La escalonada** (`--semilla 31337 --ir escalonada-fiordos`): en la ladera de la capital de los fiordos, el muro de piedra sube de la torre redonda en rampa y, donde el suelo sube como ella, en la escalonada con sus quiebres: el adarve, sin cortes. |
| ![La empalizada de ladera](capturas/murallas_ladera.png) | **La empalizada de ladera** (`--ir ladera-estepa`): la empalizada entre dos torres de madera, que sube con el suelo. |

### Las tierras quemadas

Un campo de batalla que arde para siempre, una mancha por región ([MUNDO.md](MUNDO.md), «Las tierras quemadas»), en
verano (`--dia 11`, mundo 1206):

| | |
|---|---|
| ![La mancha](capturas/quemadas_mancha.png) | **La mancha de la estepa, desde arriba** (`--ir quemada-estepa --dron 90 --camara 1.0`): la tierra negra con sus brasas, las grietas de lava en abanico desde la fortaleza que arde (arriba), el camino de tierra pisada junto a una de ellas y, alrededor, las ruinas del usuario; abajo a la izquierda, el borde y el pasto. |
| ![El borde](capturas/quemadas_borde.png) | **Su borde, a manchones** (`--ir quemada-estepa --dron 170 --camara 1.4`): las lenguas negras que entran en el pasto, las manchas sueltas y las islas, con la orla chamuscada del pasto seco, como en las vistas del usuario. |
| ![De noche](capturas/quemadas_noche.png) | **De noche** (`--minuto 25 --ir quemada-estepa-cerca`): las grietas y los focos brillan, las brasas titilan en la ceniza y la fortaleza arde. |
| ![El pueblo](capturas/quemadas_pueblo.png) | **El pueblo quemado** (`--ir quemada-estepa-ruina-7`): el cuartel y las casas del usuario, tiznados, con un árbol retorcido entre ellos. |
| ![El torreón](capturas/quemadas_torreon.png) | **El torreón** (`--ir quemada-estepa-ruina-6`): el de varios pisos, roto de un lado. |
| ![Un campo](capturas/quemadas_campo.png) | **Un campo de caídos** (`--ir quemada-estepa-ruina-16`): al fondo, el disco del usuario con sus muertos, hundido hasta su suelo en el filo de lo negro, donde empieza el pasto seco; a la izquierda, una casa quemada, y detrás del jugador se acerca un bruto. |
| ![Un bruto](capturas/quemadas_bruto.png) | **Un bruto** (`--ir quemada-bosque-bruto`): sale al cruce, de 2,7 m, entre los árboles retorcidos, las piedras de un pedregal y las grietas, con su hacha grande (desde la v0.23.0) y su textura (desde la v0.25.0): el corte ya sangra en la barra del jugador. |
| ![Las brasas](capturas/quemadas_brasas.png) | **Las brasas, de noche** (`--minuto 25 --ir quemada-bosque-cerca --vista media`): la ceniza guarda brasas que titilan, saltan chispas, cae ceniza encendida y el humo deja su velo; alrededor, los árboles retorcidos del usuario. |

### Los naufragios y los restos

Desde la v0.27.0, en la orilla del agua abierta, con sus esqueletos y su botín ([MUNDO.md](MUNDO.md), «Los naufragios»),
en verano (`--dia 11 --minuto 7`, mundo 1206):

| | |
|---|---|
| ![En el canal](capturas/naufragio_canal.png) | **El casco partido, en la orilla del canal** (`--ir naufragio-10-cerca --giro-camara 180 --vista media`): con su roda y sus cuadernas, la pila de ánforas desparramada a un lado y dos esqueletos tendidos en el pasto, desde la v0.27.1 en las posturas de las referencias del usuario (uno boca arriba con los brazos abiertos). Abajo, lo que hace F. |
| ![En el mar](capturas/naufragio_mar.png) | **El pecio, en la costa de los fiordos** (`--ir naufragio-2 --giro-camara 30 --vista media`): la quilla y el fondo aplastados entre las rocas, sobre la playa negra. |
| ![Registrarlo](capturas/naufragio_registrar.png) | **Registrarlo** (`--ir naufragio-6-cerca --giro-camara 30 --vista media --tecla f 30`): F toma su botín (plata y coral rojo, en el mar) y lo deja registrado en la partida. Atrás, un esqueleto sobre la roca. |
| ![En el kurgan](capturas/restos_kurgan.png) | **Los restos de un kurgan** (`--ir restos-kurgan --giro-camara 30`): el esqueleto tendido junto al sendero, afuera del anillo de piedras. |
| ![En la ciudad enterrada](capturas/restos_ciudad.png) | **Los de la ciudad enterrada** (`--ir restos-ciudad --giro-camara 30`): en la arena, afuera de sus casas. |
| ![En una cueva abandonada](capturas/restos_cueva.png) | **En una cueva abandonada** (v0.27.1, `--cueva abandonada:esqueleto --antorcha --vista media`): en la Cisterna, bajo la luz del agujero de la bóveda, el que cayó por él tendido junto a lo que se derrumbó, con los brazos abiertos; atrás, a la izquierda, otro. |
| ![En su celda](capturas/restos_celda.png) | **El preso que murió en su celda** (v0.27.1, `--cueva abandonada:esqueleto_celda --antorcha --camara 0.7 --giro-camara -25 --vista cerca`): sentado y encogido contra el muro, con la cabeza caída sobre las rodillas, sobre la paja, detrás de los barrotes. La celda de al lado está vacía. |
| ![Sentado contra la pared](capturas/restos_sentado.png) | **El sentado contra la pared** (v0.27.1, `--cueva abandonada:esqueleto_sentado --antorcha --camara 0.5 --giro-camara -40 --vista cerca`): recostado contra la roca de una sala, con las piernas estiradas y abiertas y la cabeza caída, como en la referencia `sentado_madero` del usuario. Lo tiene la mitad de las cuevas abandonadas. |
| ![Los caídos](capturas/quemadas_caidos.png) | **Los soldados caídos de una refriega** (v0.27.1, `--ir quemada-estepa-caidos --vista media --giro-camara 25`): en el borde de la mancha de la estepa, tendidos como en las referencias del usuario: uno estirado boca abajo a la izquierda, dos con sus escudos a la derecha, y más atrás, entre las lanzas y los focos. |

### Las ciudadelas

Las capitales y los fuertes de cada cultura, desde arriba, con las seis vistas aéreas del usuario como referencia
([MUNDO.md](MUNDO.md), «Las ciudadelas»; el plan, en [PLAN_CIUDADELAS.md](PLAN_CIUDADELAS.md); las vistas, en
`arte/fuentes/mundo/ciudadelas`), en verano (`--dia 11 --minuto 7`, mundo 1206). Los edificios son los modelos de su
cultura donde ya llegaron (abajo, «Los edificios de las ciudades») y el kit de vóxeles donde no.

| | |
|---|---|
| ![La estepa](capturas/ciudadela_estepa.png) | **La estepa** (`--ir ciudadela-estepa --dron 95 --camara 1.4`): el anillo de empalizada de doce torres, con sus cuatro puertas acodadas y su foso; adentro, las yurtas en anillos alrededor del palacio y el fogón de la plaza. Como en [la vista del anillo](../arte/fuentes/mundo/ciudadelas/estepa_anillo.jpg). |
| ![El bosque](capturas/ciudadela_bosque.png) | **El bosque** (`--ir ciudadela-bosque`): la empalizada ovalada de diez torres, en el llano, con su foso y sus dos puertas; las casas sueltas alrededor del salón. Como en [la de troncos](../arte/fuentes/mundo/ciudadelas/bosque_empalizada.jpg). |
| ![El altiplano](capturas/ciudadela_altiplano.png) | **El altiplano** (`--ir ciudadela-altiplano`): la fortaleza de piedra alargada, en el llano, con sus torres redondas, un antemuro en cada punta y las casas de piedra a lo largo. Como en [la de la cresta](../arte/fuentes/mundo/ciudadelas/altiplano_cresta.jpg). |
| ![Los fiordos](capturas/ciudadela_fiordos.png) | **Los fiordos** (`--ir ciudadela-fiordos`): el recinto de piedra de diez torres redondas en lo más llano de su costa (el mar, a un costado), con el torreón en la del fondo y la torre de la puerta hacia la tierra; adentro, las casas largas de piedra con techo de pasto alrededor del salón del jarl. Como en [la del promontorio](../arte/fuentes/mundo/ciudadelas/fiordos_promontorio.jpg). |
| ![La capital de los fiordos, en la costa](capturas/ciudadela_fiordos_costa.png) | **La capital de los fiordos, desde afuera** (`--ir capital-fiordos`): la muralla de piedra con sus torres redondas, sobre la llanura de la costa, y sus campos. |
| ![La calzada de los fiordos](capturas/ciudadela_fiordos_calzada.png) | **La calzada** (`--ir muralla-fiordos --dron 30 --camara 1.1`): las losas de piedra con su cordón, de la torre de la puerta hacia la tierra, derecha entre los campos con su pirca. |
| ![El torreón de los fiordos](capturas/ciudadela_fiordos_torreon.png) | **El torreón** (`--ir torreon-fiordos --dron 14 --camara 0.55`): el torreón redondo, en una torre de la línea, con su puerta hacia adentro (F sube a su terraza), entre las casas largas. |
| ![El desierto](capturas/ciudadela_desierto.png) | **El desierto** (`--ir ciudadela-desierto`): el doble recinto de adobe: el cuadrado de afuera con sus dos puertas entre torres, el de adentro con el palacio, y entre los dos, en fila, las casas, los barrios y los graneros. Como en [el del oasis](../arte/fuentes/mundo/ciudadelas/desierto_doble_recinto.jpg). |
| ![Un fuerte de la estepa seca](capturas/ciudadela_fuerte_estepa.png) | **Un fuerte de la estepa seca** (`--ir fuerte-estepa --dron 45 --camara 1.25`): el polígono de adobe de ocho torres, con la puerta entre dos de ellas, dos escaleras y, atrás, sus dos terrazas. Las tinajas esperan su modelo. Como en [el de terrazas](../arte/fuentes/mundo/ciudadelas/estepa_seca_terrazas.jpg). |
| ![Las terrazas](capturas/ciudadela_fuerte_terrazas.png) | **Las terrazas** (`--ir terrazas-estepa --dron 14 --camara 0.8`): las dos terrazas de adobe con su escalera ancha hacia la puerta; se suben por ella. |
| ![Las escaleras del bosque](capturas/ciudadela_escaleras_bosque.png) | **Las escaleras del bosque** (`--ir fuerte-bosque --dron 24 --camara 0.7`): en el fuerte de empalizada, las escaleras que bajan derecho del adarve hacia adentro, con sus dos barandas. |

### Los edificios de las ciudades

Las casas, los palacios y lo demás que ya son modelos (de las imágenes de Gemini del usuario, pintados y con su color
igualado al de su imagen; [MUNDO.md](MUNDO.md), «Las ciudadelas», y [MODELOS_CIUDADES.md](MODELOS_CIUDADES.md)), en
verano (`--dia 11 --minuto 7`, mundo 1206): delante de la puerta de cada palacio (`--ir palacio-<región> --dron 14
--camara 0.5`; el de los fiordos, más grande, con `--dron 24 --camara 0.55`) y en el medio de una aldea de cada región
(`--ir casas-<región> --dron 14 --camara 0.5`). Cada casa de un modelo se achica lo justo para no pisar a sus vecinas.

| | |
|---|---|
| ![La capital de la estepa](capturas/ciudad_estepa.png) | **La estepa:** el palacio del kan (del kit) y las yurtas alrededor. |
| ![Una aldea de la estepa](capturas/aldea_estepa.png) | **Una aldea de la estepa:** las yurtas con su puerta al fogón y la carreta-casa de fieltro. |
| ![La capital del bosque](capturas/ciudad_bosque.png) | **El bosque:** el salón (del kit) y las cabañas de troncos. |
| ![Una aldea del bosque](capturas/aldea_bosque.png) | **Una aldea del bosque:** las cabañas de troncos alrededor del fogón. |
| ![La capital del altiplano](capturas/ciudad_altiplano.png) | **El altiplano:** la sala de columnas (del kit) y las casas de piedra con techo de lajas. |
| ![Una aldea del altiplano](capturas/aldea_altiplano.png) | **Una aldea del altiplano:** las casas de lajas y el templo del fuego de piedra, con su puerta al fogón. |
| ![La capital de los fiordos](capturas/ciudad_fiordos.png) | **Los fiordos:** el salón del jarl, con su techo de pasto y su porche, entre las casas largas de piedra, con su fogata delante; al fondo, la muralla. |
| ![Una aldea de los fiordos](capturas/aldea_fiordos.png) | **Una aldea de los fiordos:** las casas largas alrededor del fogón, de 7,7 m (el modelo mide 11: así caben en el anillo, con su hueco entre ellas). |
| ![La capital del desierto](capturas/ciudad_desierto.png) | **El desierto:** el palacio de adobe con su patio, en el recinto de adentro, detrás de su puerta. |
| ![Una aldea del desierto](capturas/aldea_desierto.png) | **Una aldea del desierto:** las casas de adobe y, atrás, su templo del fuego, todavía del kit. |

### La gente de las ciudades y los campos

La gente de las ciudades y de los fuertes, con los modelos de personajes, y los campos de afuera
([MUNDO.md](MUNDO.md), «Las ciudadelas» y «Los campos»), mundo 1206:

| | |
|---|---|
| ![La plaza del kanato](capturas/gente_plaza.png) | **La plaza** (`--ir kanato --dron 4 --camara 0.25`, verano): la gente de la ciudad, cada uno con su persona y sus colores (tres charlan en ronda y tres van y vienen), dos niños junto al fuego (desde la v0.29.0) y la guardia en la puerta del palacio. |
| ![La guardia de una puerta](capturas/gente_puerta.png) | **La guardia de una puerta** (`--ir muralla-bosque --dron 3 --camara 0.2`): dos soldados con la lanza en la derecha, a los lados del portón. |
| ![Los campos de la estepa](capturas/campos_estepa.png) | **La estepa** (`--ir campos-estepa`, verano): el campo abierto, en lomos y surcos, con los labradores carpiendo. |
| ![Los campos del bosque](capturas/campos_bosque.png) | **El bosque** (`--ir campos-bosque`): con su cerca de varas. |
| ![Los campos del altiplano](capturas/campos_altiplano.png) | **El altiplano** (`--ir campos-altiplano`): la cebada, con su pirca y un espantapájaros. |
| ![Los campos de los fiordos](capturas/campos_fiordos.png) | **Los fiordos** (`--ir campos-fiordos`): el lino en flor, azul, con su pirca. |
| ![Los campos del desierto](capturas/campos_desierto.png) | **El desierto** (`--ir campos-desierto`): el trigo del oasis, con su acequia y su bordo de barro. |
| ![El trigo maduro](capturas/campos_maduro.png) | **Maduro** (`--ir campos --dia 16`): el otoño, el sembrado dorado con sus espigas. |
| ![El rastrojo](capturas/campos_rastrojo.png) | **Segado** (`--ir campos --dia 19`): el rastrojo y las gavillas paradas en tresnales. |
| ![Arrasado](capturas/campos_arrasado.png) | **Arrasado** (`--ir campos --comerciar campos`): la tierra negra con ceniza y los tallos quemados, y la guardia que sale a defenderlos. |

### Las monturas y los corrales (v0.22.0)

Las monturas con sus modelos, comprarlas y los corrales del campamento ([GDD.md](GDD.md), «Fauna» y «Valor, comercio,
caravanas y saqueo»), mundo 1206, en verano:

| | |
|---|---|
| ![El corral de una capital](capturas/monturas_corral.png) | **El corral de una capital** (`--ir corral --dron 7 --camara 0.45`): sus tres caballos, quietos o pastando, de la raza de su región (la mitad, de guerra). |
| ![El corral del desierto](capturas/monturas_corral_desierto.png) | **En el desierto** (`--ir corral-desierto --dron 7 --camara 0.45`): camellos. |
| ![La caravana](capturas/monturas_caravana.png) | **La caravana** (`--comerciar caravana`): los camellos cargados, el mercader a pie y los jinetes de la escolta, con los modelos de los caballos y de las personas. |
| ![Las monturas en venta](capturas/monturas_mercado.png) | **Las monturas en venta** (`--comerciar monturas`): las del día en un campamento de una tribu, con su precio en plata, lo que corren y lo que cargan; atrás, las dos ensilladas y atadas del campamento. |
| ![La montura comprada](capturas/monturas_comprada.png) | **La comprada** (`--comerciar montura-comprada`): ya es de la tribu, con su silla, y sigue al jugador. |
| ![Los encerrados](capturas/corral_encerrados.png) | **El corral del campamento** (`--corral --pos -250 120 --rumbo 0 --tecla f 30 --camara 0.9`, 600 cuadros): con `F` en la tranquera, los seis animales que seguían al jugador entraron; adentro pastan y no salen. |

### Las armas de la gente (v0.23.0)

Los enemigos y la escolta con sus armas y escudos, la parada perfecta y los brutos armados ([GDD.md](GDD.md), «Salud,
heridas y combate»), mundo 1206, en verano, en la estepa abierta (`--pos 400 400 --rumbo 0`; la prueba `--armas`, en el
cuadro 6):

| | |
|---|---|
| ![En guardia](capturas/armas_pelea.png) | **En guardia** (`--armas pelea --vista media`): un bandido, un soldado y un infante pesado, de frente, con el arma en la mano y el escudo embrazado; el escudo de mimbre del jugador, con el modelo del de cuero mientras no llega el suyo. |
| ![El bruto armado](capturas/armas_bruto.png) | **El bruto armado** (`--armas bruto --giro-camara 60 --vista media`): el de bronce, con su alabarda a dos manos, a ×1,6 de su tamaño. |
| ![Las armas tiradas](capturas/armas_suelo.png) | **Las armas tiradas** (`--armas suelo --vista cerca --camara 1.0`): el escudo, de cara al cielo, y el sable, la lanza y la alabarda, tendidos sobre su canto; `F` los levanta. |
| ![La parada perfecta](capturas/armas_perfecta.png) | **La parada perfecta** (`--armas perfecta --vista media`, 12 cuadros): el jugador para el golpe del bandido a 40 ms de caer, y el bandido suelta el arma; le queda el escudo. |
| ![Desarmado](capturas/armas_desarmado.png) | **El jugador, desarmado** (`--armas desarmado --vista media`): el sable cayó a sus pies; la barra dice «solo escudo» y no lo empuña hasta recogerlo con `F`. |
| ![La escolta pelea](capturas/armas_escolta.png) | **La escolta pelea con las suyas** (`--escolta atacar --armas pelea --vista media`, 120 cuadros): cada uno con el arma de su oficio en la mano. |
| ![Lo guardado](capturas/armas_guardadas.png) | **En paz, guardadas** (`--escolta seguir --giro-camara 180 --vista cerca`): el escudo a la espalda y las armas al cinto. |

### Las texturas de la gente y los brutos (v0.25.0)

Las 68 personas rearmadas con la textura corregida y los seis brutos con su textura de 256 px
([PLAN_BIBLIOTECAS_Y_MONTURA.md](PLAN_BIBLIOTECAS_Y_MONTURA.md), «Lo hecho en la fase 3», y [MUNDO.md](MUNDO.md), «Las
tierras quemadas»). En la galería (`--ver`):

| | |
|---|---|
| ![La espalda de un manto](capturas/texturas_espalda.png) | **La espalda de un manto** (`--ver personaje.gente.p24 --desde atras --vista cerca`): cada texel, de su propio triángulo de la pintada; antes, el triángulo más cercano podía ser la cara de adentro del manto, y la espalda salía a manchas pardas. |
| ![Un bruto con su textura](capturas/texturas_bruto.png) | **Un bruto con su textura** (`--ver personaje.bruto.puas --desde tres_cuartos --vista cerca`): el de púas, con las escamas y las púas de su imagen, más claro (la pintada salía un 20 a 25 % más oscura) y sin el humo rosado de los hombros. Hasta la v0.23.0, un color plano por cara. |

### Las llamas y los cánidos (v0.26.0)

Lo de Freebuff, revisado: las llamas en gota de antorchas, lámparas y fogatas (`hearth_draw_flame`) y los cánidos que
cargan, saltan y se agarran ([GDD.md](GDD.md), «Fauna»):

| | |
|---|---|
| ![La fogata](capturas/llamas_fogata.png) | **La fogata de una tribu** (`--cueva tribu:fogata --antorcha --dron 5 --camara 0.3`): lenguas en gota por capas, de la roja de fuera al corazón casi blanco, que tiemblan; antes, conos y esferas. Desde la v0.30.0, sobre la fogata del usuario (`hearth_set_base`). |
| ![La antorcha](capturas/llamas_antorcha.png) | **La antorcha en la mano** (`--cueva abandonada:1 --antorcha`): la llama en gota sobre la cabeza de trapo; antes, una bola naranja. |
| ![El agarre](capturas/fauna_agarre.png) | **Un lobo te agarra** (`--enemigos lobos --vista media`, 100 cuadros): saltó desde menos de 4,6 m y quedó prendido; muerde cada 0,65 s («Un lobo te muerde agarrado: mordida en el antebrazo derecho»). El aviso: «K: cubrirte · H: apuñalarlo». Al jinete no se le agarra, y lo suelta si monta. |

### El protagonista por piezas (v0.28.0; ocho mudas desde la v0.31.0)

El jugador viste cada pieza (la cabeza, el torso, las piernas y los pies) con la muda de lo que lleva puesto
([assets/models/README.md](../assets/models/README.md), «El protagonista por piezas»), de frente
(`--vista cerca --giro-camara 160`, 70 cuadros) y de espaldas (`--giro-camara -20`). Desde la v0.31.0 son ocho mudas, de
las mallas del usuario de `arte/fuentes/protagonista_3`, y el torso sale de la combinación (`src/sim/mudas.c`). Desde la
v0.31.1, sus texturas salen de las imágenes del usuario con el flujo de la base que texturizó (Hunyuan3D-2.1; la skill
`modelos`, «Texturizar una malla»), bajadas al estilo del juego: bloques de 3 × 3 texeles y 24 colores por muda:

| | |
|---|---|
| ![La base](capturas/protagonista_base.png) | **La base** (`--desnudo`): el paño claro atado a la cintura sobre el calzón oscuro, descalzo, con el moño, las sienes rapadas y la franja negra pintada sobre los ojos, como en la imagen del usuario (`arte/fuentes/protagonista_2`). |
| ![La de cuero](capturas/protagonista_cuero.png) | **La muda de cuero** (`--desnudo --puesto vestimenta.cabeza.gorro_piel --puesto vestimenta.torso.tunica_lana --puesto vestimenta.pies.botas_piel`): la túnica de mangas cortas con la coraza de cuero encima (no hay malla de la túnica sola), el gorro de piel, los brazales, el cinturón, el pantalón pardo y las botas altas. |
| ![La de hierro](capturas/protagonista_hierro.png) | **La muda de hierro entera** (`--desnudo --puesto armadura.casco.escamas_hierro --puesto armadura.torso.escamas_hierro --puesto armadura.faldar.escamas_hierro --puesto armadura.grebas.escamas_hierro`): la malla nueva, con el casco de penacho, la coraza larga de láminas con el cuello de piel y las hombreras, el faldón y las grebas. |
| ![Una mezcla](capturas/protagonista_mezcla.png) | **Piezas de tres mudas** (`--desnudo --puesto vestimenta.cabeza.gorro_punta --puesto armadura.torso.escamas_hierro --puesto armadura.grebas.escamas_hierro`): la cabeza de la acolchada (el gorro puntiagudo), el torso y los pies de la de hierro y las piernas de la base. |
| ![Un casco rígido](capturas/protagonista_rigido.png) | **Un casco rígido** (`--desnudo --puesto armadura.casco.oro_padre`): el del padre, sobre la cabeza de la base y calzado en ella, sin el moño. |
| ![La base de espaldas](capturas/protagonista_espalda.png) | **La base de espaldas** (`--giro-camara -20 --desnudo`): los mismos colores que de frente, porque los dos lados salen del mismo pintor, que mira también la figura de espaldas de su hoja (`arte/fuentes/protagonista_3/imagenes/hoja_base.jpg`): la nuca rapada con el moño, la faja clara y el paño sobre el calzón oscuro. |
| ![La de hierro de espaldas](capturas/protagonista_espalda_hierro.png) | **La de hierro de espaldas** (`--giro-camara -20` y la muda de hierro entera): el penacho, el cuello de piel sobre los hombros y las escamas, como en su hoja. |
| ![La coraza sola](capturas/protagonista_coraza.png) | **La coraza de cuero sola** (`--manos nada --desnudo --puesto armadura.torso.laminar_cuero --puesto vestimenta.cabeza.gorro_piel`): sin ropa en el torso, la coraza va sobre los brazos desnudos, con el gorro de piel y el taparrabos de la base. |
| ![El torso desnudo](capturas/protagonista_brazales.png) | **Los brazales solos** (`--manos nada --desnudo --puesto armadura.brazales.laminar_cuero --puesto vestimenta.cabeza.gorro_piel`): el torso desnudo con los brazales de cuero y el cinturón con sus bolsas. |
| ![El peto de bronce](capturas/protagonista_bronce.png) | **El peto de fieltro solo** (`--manos nada --desnudo --puesto armadura.torso.fieltro`): el de láminas de bronce, sin mangas, sobre los brazos desnudos. |
| ![Las láminas sobre el abrigo](capturas/protagonista_laminas.png) | **Las escamas sobre el deel de invierno** (`--manos nada --desnudo --puesto armadura.torso.escamas_hierro --puesto vestimenta.torso.deel_invierno --puesto vestimenta.cabeza.gorro_punta`): las láminas de hierro con hombreras sobre el abrigo acolchado, con el gorro puntiagudo. |

### La gente con su cuerpo y los guerreros legendarios (v0.29.0)

Lo que faltaba de la fase 3 de [PLAN_BIBLIOTECAS_Y_MONTURA.md](PLAN_BIBLIOTECAS_Y_MONTURA.md): la gente de las tribus,
los presos, el carro de guerra y los niños, con las mallas de la gente; y los guerreros legendarios en el mundo, cada
uno con su fuego (mundo 1206, verano):

| | |
|---|---|
| ![La tribu](capturas/gente_tribu.png) | **La tribu** (`--ir tribu-cerca --dron 9 --camara 0.55`): alrededor del fogón, dos que conversan, el guardia que hace la ronda mirando afuera, dos niños y las monturas atadas. |
| ![Los niños de una plaza](capturas/gente_plaza_ninos.png) | **Los niños de una plaza** (`--ir plaza-estepa --dron 14 --camara 0.6`): dos, más chicos, junto al fuego de la plaza de la capital de la estepa. |
| ![El preso](capturas/gente_preso.png) | **Los presos** (`--cueva forajidos:celda --antorcha --vista cerca`): de rodillas en su celda, con las cadenas a las manos. |
| ![El carro de guerra](capturas/gente_carro.png) | **El carro de guerra** (`--asedio carro --vista cerca`): el auriga y el arquero, de pie en la caja. |
| ![El amigo](capturas/leyenda_amigo.png) | **El legendario amigo** (`--ir leyenda-amigo-cerca --dron 6 --camara 0.5`): espera junto a su fuego y mira al que se acerca. |
| ![Hablando con él](capturas/leyenda_hablar.png) | **Hablando con él** (`--ir leyenda-amigo --hablar leyenda --vista cerca`): su nombre, su sobrenombre y su historia, y el lugar en la tribu que se le ofrece. |
| ![El hostil](capturas/leyenda_hostil.png) | **El hostil** (`--ir leyenda-hostil-cerca --dron 6 --camara 0.5`): pelea al verte. |
| ![El neutral](capturas/leyenda_neutral.png) | **El neutral** (`--ir leyenda-neutral-cerca --dron 6 --camara 0.5`): ronda su fuego sin hacerte caso. |
| ![El vencido](capturas/leyenda_vencido.png) | **El vencido** (`--ir leyenda-11-cerca --leyenda-vencida 20 --dron 6 --camara 0.5`): abatido junto a su fuego; F le ofrece sumarse (este, Unegen, prefiere morir). |
| ![El que se sumó](capturas/leyenda_sumado.png) | **El que se sumó** (`--ir leyenda-amigo --hablar leyenda-sumar --dron 7 --camara 0.6`): Bayan, Piel de Oso, apaga su fuego y sigue al jugador. |

### El bosque desde arriba

El bosque con las seis vistas aéreas del usuario como referencia ([MUNDO.md](MUNDO.md), «El bosque desde arriba»;
las vistas, en `arte/fuentes/mundo/bosque`), mundo 1206:

| | |
|---|---|
| ![Desde arriba](capturas/bosque_arriba.png) | **Rodales y claros** (`--ir bosque --dron 300 --camara 1.3`): un claro grande entre rodales cerrados, con sus senderos. Antes, los árboles eran un sembrado parejo. |
| ![El borde de un claro](capturas/bosque_claro.png) | **El borde de un claro** (`--ir claro`): el prado con flores y árboles sueltos (más arces) junto al pinar tupido, con el suelo de agujas a la sombra. |
| ![Un sendero](capturas/bosque_sendero.png) | **Un sendero** (`--ir sendero`): la tierra pisada que serpentea por el claro, sin pasto encima. |
| ![El lago del bosque](capturas/bosque_lago.png) | **El lago del bosque** (`--ir lago-bosque`): su orilla abierta, de pasto, con los senderos que bajan al agua. Como en [la vista del lago](../arte/fuentes/mundo/bosque/lago.jpg). |
| ![El lago helado](capturas/bosque_lago_invierno.png) | **El lago en invierno** (`--ir lago-bosque --dia 25`): el hielo con nieve encima, en manchas, y los pinos nevados. Como en [la vista del lago helado](../arte/fuentes/mundo/bosque/lago_helado.jpg). |
| ![Una curva del río](capturas/bosque_curva.png) | **Una curva del río** (`--ir curva`): la playa de cantos del lado de adentro y la orilla angosta del de afuera. Como en [la de los ríos que se juntan](../arte/fuentes/mundo/bosque/rios_que_se_juntan.jpg). |

### Los bordes

El muro tras el canal del bosque y el mar abierto ([AGUA.md](AGUA.md), fase 5):

| | |
|---|---|
| ![Muro desde la orilla](capturas/borde_muro_canal.png) | **El muro de roca del otro lado del canal** (`--ir muro-canal`): estratos levantados, desde la orilla despejada. |
| ![Muro desde arriba](capturas/borde_muro_lejos.png) | **El mismo, desde arriba del bosque** (`--ir canal --dron 45`). |
| ![Tiburón](capturas/borde_tiburon.png) | **La aleta del tiburón** (`--ir mar --trampa tiburon`): da vueltas alrededor de quien nada mar adentro de su línea. |
| ![Playa](capturas/borde_playa.png) | **Despertar en la playa** (`--ir mar --trampa mordida`): herido y con secuelas («herido · secuelas»). |

## Los edificios de la edad del hierro

Ver [ARQUITECTURA_EDAD_DEL_HIERRO.md](ARQUITECTURA_EDAD_DEL_HIERRO.md). Con `--edificios tipo[:región]`
(una fila por región, las cuatro variantes de cada una) y `--ir plaza-<región> --dron 40 --camara 0.85`:

| | |
|---|---|
| ![Casas](capturas/kit_casa.png) | **Las casas** (`--edificios casa`): la yurta, la casa de postes y paja, la de piedra y adobe, la casa larga de turba y la de adobe con patio. |
| ![Palacios](capturas/kit_palacio.png) | **Los palacios** (`--edificios palacio`): la orda del kan, las salas largas y las salas de columnas. |
| ![Fundiciones](capturas/kit_fundicion.png) | **Las fundiciones** (`--edificios fundicion`): el horno de cuba bajo el cobertizo de cada región. |
| ![Cuarteles](capturas/kit_cuartel.png) | **Los cuarteles** (`--edificios cuartel`), con su armero de lanzas. |
| ![Carpinterías](capturas/kit_carpinteria.png) | **Las carpinterías** (`--edificios carpinteria`). |
| ![Graneros](capturas/kit_granero.png) | **Los graneros** (`--edificios granero`): sobre postes, o de adobe con silos. |
| ![Templos](capturas/kit_templo.png) | **Los templos del fuego** (`--edificios templo`), del desierto y el altiplano. |
| ![Carretas](capturas/kit_carreta.png) | **Las carretas-casa** de la estepa (`--edificios carreta`). |
| ![Murallas](capturas/kit_muralla.png) | **Los tramos de la muralla** (`--edificios muralla`): el terraplén con la empalizada, el *murus gallicus*, la piedra con contrafuertes, la piedra seca y la turba, el adobe sobre zócalo. |
| ![Torres](capturas/kit_torre.png) | **Las torres de la muralla** (`--edificios torre`). |
| ![Puertas](capturas/kit_puerta.png) | **Las puertas acodadas** (`--edificios puerta`): el antemuro, cerrado de un costado. |
| ![Asedio](capturas/asedio_puerta.png) | **La puerta acodada en el asedio** (`--asedio puerta`): desde el patio del antemuro, mirando la puerta. |
| ![Salida](capturas/asedio_salida.png) | **La guarnición sale** por la puerta acodada (`--asedio salida`). |
| ![Fortalezas](capturas/kit_fortaleza.png) | **Las fortalezas derruidas** (`--edificios fortaleza`): la muralla de cada región, comida desde arriba; las grandes, con el torreón de tres pisos y torres en ruinas en las esquinas; las chicas, una torre sola (v0.14.2). |
| ![Enterrada](capturas/kit_enterrada.png) | **La ciudad enterrada** del desierto (`--edificios enterrada`): las casas de ladrillo de adobe trabado, en dunas. |
| ![Ladrillo](capturas/kit_enterrada_cerca.png) | **El ladrillo de la ciudad enterrada, de cerca** (`--edificios enterrada --dron 24`): cada hilada corrida media pieza, la junta oscura. |
| ![Formaciones del desierto](capturas/formaciones_desierto.png) | **Las formaciones del desierto** (`--formaciones desierto`): farallones, hongos y arcos de arenisca y la creta. |
| ![Formaciones del hielo](capturas/formaciones_hielo.png) | **Las formaciones del hielo** (`--formaciones hielo`): los bloques caídos del glaciar y los témpanos. |
| ![Refugios](capturas/kit_refugio.png) | **El refugio de ramas y pieles** (`--edificios refugio`), una obra de la tribu. |
| ![Empalizadas](capturas/kit_empalizada.png) | **La empalizada** (`--edificios empalizada`). |
| ![Muros](capturas/kit_muro.png) | **El muro de piedra seca** (`--edificios muro`). |
| ![Hornos](capturas/kit_horno.png) | **El horno de cocina** (`--edificios horno`). |
| ![Fundición](capturas/kit_horno_fundicion.png) | **Los hornos de fundición** del bronce y del acero (`--edificios horno_fundicion`). |
| ![Atalayas](capturas/kit_atalaya.png) | **La atalaya** (`--edificios atalaya`). |
| ![Corrales](capturas/kit_corral.png) | **El corral** de cuerdas y estacas (`--edificios corral`). |
| ![Talleres](capturas/kit_taller.png) | **El taller del herrero** (`--edificios taller`). |
| ![Tiendas](capturas/kit_tienda.png) | **La tienda ligera y la choza de fieltro** (`--edificios tienda`). |
| ![Escombros](capturas/kit_escombros.png) | **Los escombros y el muro en ruinas** (`--edificios escombros`). |
| ![Cenizas](capturas/kit_cenizas.png) | **Las cenizas y la yurta quemada** (`--edificios cenizas`). |
| ![Asentamientos](capturas/kit_asentamiento.png) | **Los asentamientos antiguos**: las cuatro plantas de cada región, con los muros casi a ras del suelo (`--edificios asentamiento`; los tramos de pie, en el mundo: `--ir asentamiento`). |
| ![Estepa](capturas/kit_plaza_estepa.png) | **La capital del kanato** (`--ir plaza-estepa`). |
| ![Bosque](capturas/kit_plaza_bosque.png) | **La capital del bosque** (`--ir plaza-bosque`). |
| ![Altiplano](capturas/kit_plaza_altiplano.png) | **La capital del altiplano** (`--ir plaza-altiplano`). |
| ![Fiordos](capturas/kit_plaza_fiordos.png) | **La capital de los fiordos** (`--ir plaza-fiordos`). |
| ![Desierto](capturas/kit_plaza_desierto.png) | **La capital del desierto** (`--ir plaza-desierto`). |
