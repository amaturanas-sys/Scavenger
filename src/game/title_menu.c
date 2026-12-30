#include "game/title_menu.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game/input.h"
#include "game/settings.h"
#include "platform.h"
#include "sim/lang.h"
#include "ui/icons.h"
#include "ui/theme.h"

static const char *PLATE_FILES[MENU_PLATES] = {
    "assets/ui/lamina_reno.png",  "assets/ui/lamina_combate.png", "assets/ui/lamina_tigre.png",
    "assets/ui/lamina_grifo.png", "assets/ui/lamina_lobo.png",    "assets/ui/lamina_aguila.png",
    "assets/ui/lamina_tigre_dragon.png",
};

static const char *TITLE_ITEMS[] = { N_("Nueva partida"), N_("Cargar partida"), N_("Instructivo"), N_("Idioma"), N_("Sonido"), N_("Salir") };
static const IconId TITLE_ICONS[] = { ICON_NUEVA, ICON_CARGAR, ICON_INSTRUCTIVO, ICON_IDIOMA, ICON_SONIDO, ICON_SALIR };
static const char *TITLE_HINTS[] = { N_("Una tribu nueva en la estepa"), N_("Las partidas guardadas, con su foto y su fecha"),
                                     N_("Controles y reglas del juego"), NULL, NULL, N_("Cerrar el juego") };
static const IconId PAUSE_ICONS[] = { ICON_CONTINUAR, ICON_GUARDAR, ICON_CARGAR, ICON_INSTRUCTIVO, ICON_TITULO, ICON_IDIOMA, ICON_SONIDO, ICON_SALIR };
static const char *PAUSE_HINTS[] = { N_("Volver al juego (Esc)"), N_("En uno de los tres huecos, con una foto de este momento"),
                                     N_("Volver a una partida guardada"), N_("Controles y reglas del juego"),
                                     N_("Dejar la partida (lo no guardado se pierde)"), NULL, NULL, N_("Cerrar el juego") };
static const char *PAUSE_ITEMS[] = { N_("Continuar"), N_("Guardar partida"), N_("Cargar partida"), N_("Instructivo"), N_("Salir al título"),
                                     N_("Idioma"), N_("Sonido"), N_("Salir del juego") };
#define TITLE_COUNT 6
#define PAUSE_COUNT 8
#define TITLE_LANG 3 // el boton del idioma (sin pista: dice el idioma actual)
#define PAUSE_LANG 5
#define TITLE_SOUND 4 // el del volumen (sin pista: dice el volumen actual)
#define PAUSE_SOUND 6
// Con la escena de la pantalla de inicio (title_scene.c): la fila de botones, al pie (sobre la leyenda); el lema, bajo el
// logo; y lo oscuro de abajo, desde la fila.
#define TITLE_SCENE_ROW_Y 288
#define TITLE_SCENE_MOTTO_Y 150
#define TITLE_SCENE_SHADE_Y 270

// Laminas del instructivo: un titulo, la lamina que la ilustra y sus lineas.
typedef struct {
    const char *title;
    int plate;
    const char *lines[12];
} HelpPage;

static const HelpPage PAGES[] = {
    { N_("La estepa"), 0,
      { N_("Guías una tropa nómada por la estepa: caza, construye, pelea y sobrevive a las estaciones. Un día dura 30 minutos; en invierno las noches son largas."),
        "",
        N_("WASD mover · Shift correr · C sigilo o cobertura · X agacharse (tras rocas, matas o hierba alta te ocultas)"),
        N_("Espacio saltar (o levantarse) · Q/E o arrastrar con el clic derecho: girar la cámara · N: la cámara cerca, a media distancia o lejos (la rueda acerca y aleja) · M marcar el mapa"),
        N_("F, con las cosas: tomar y recoger botín, el pozo y el horno, rescatar y atender a los animales · Enter, con la gente: hablar y comerciar"),
        N_("Esc, Atrás o Ctrl+P: menú (guardar, cargar) · F1 o Ctrl+H: controles en el juego"),
        N_("Los menús son iconos: pasa el ratón (o elige con las flechas) y su nombre aparece abajo; clic o Enter para usarlos."),
        "",
        N_("Abatido, tu escolta te levanta. Si mueres (desangrado o sin socorro), vuelves a tu último lugar de descanso (campamento o tienda) y tus huesos quedan donde caíste. Tus compañeros mueren para siempre.") } },
    { N_("La tribu y el campamento"), 6,
      { N_("Tab: acciones, obras, fabricar y reparar (Q/E cambia de pestaña) · I: inventario"),
        N_("Una tienda o un refugio lejos de los demás campamentos funda uno nuevo: nombra guardián a alguien de tu escolta."),
        N_("Enter junto al guardián: obras, escolta, pobladores (sus tareas), capacitar en un oficio, estado, migrar y disolver el campamento."),
        N_("Migrar: cargan yurtas, tiendas, chozas y el acopio, y te siguen con el rebaño; Enter junto al guardián lo planta donde quieras."),
        N_("El pasto sigue a las estaciones: la estepa en primavera y otoño, las montañas en verano, el desierto en invierno. Sin pasto, el ganado pasa hambre."),
        N_("Y: dos integrantes te escoltan · Mayús+Y: despachar o mandar un mensajero · U: ficha del gran guerrero"),
        N_("La tribu come carne fresca y leche antes que la seca; con hambre baja la moral."),
        "",
        N_("La moral y la lealtad deciden si la tribu se rebela."),
        N_("Reclutar, liberar o ejecutar prisioneros cambia la relación con el reino.") } },
    { N_("Las obras"), 0,
      { N_("Tab, Obras (o el guardián, Enter) elige una obra: la cámara sube sobre el campamento."),
        N_("Mueve la obra con el puntero, el dedo o WASD; Q/E la giran; Mayús (o la casilla) la alinea a una rejilla de 2 m."),
        N_("Verde: el sitio vale. Rojo: fuera del campamento, en el agua, demasiado empinado o encima de algo (abajo dice qué)."),
        N_("Enter, un clic sobre la obra o la casilla de aceptar la coloca y paga el acopio; Esc cancela sin gastar nada."),
        N_("Cercas y muros: marca un extremo y después el otro. Se levantan por tramos de 4 m, uno tras otro."),
        "",
        N_("Construyen los del campamento que no tienen tarea; el que sabe el oficio trabaja el doble."),
        N_("Las estructuras se desgastan: la tribu las repara con troncos cada día. Sin mantenimiento, la lluvia torrencial las derrumba.") } },
    { N_("Los pobladores y sus tareas"), 6,
      { N_("F junto al guardián, Pobladores: la gente del campamento con su oficio, salud, ánimo y lo que hace. Elige a uno o dos y «Dar una tarea»."),
        N_("Buscar reclutas, explorar y cazar son salidas: se van, no se los ve, y vuelven a los pocos minutos con su suerte. De noche es más peligroso."),
        N_("Acompañados corren menos riesgo y rinden más, y también el que sabe el oficio (explorador, cazador, pastor, soldado o guardia): el número en la casilla dice cuántos lo saben."),
        "",
        N_("Explorar: marcan en tu mapa (M) agua, pastos junto a los ríos, campamentos rivales y ciudadelas, y aprenden el camino para que los despaches allí (Mayús+Y)."),
        N_("Cazar: carne, pieles, huesos, tendones y grasa, según la región y la estación (en invierno escasea; en otoño hay más grasa)."),
        N_("Pastorear: sacan el ganado a comer y a beber cerca del campamento y vuelven con leche. Con dos pastores se pierden menos animales ante las fieras."),
        N_("Guardia: un turno haciendo la ronda del campamento, como los soldados."),
        "",
        N_("Al volver cuentan qué pasó: en el registro y en la ventana (Informes).") } },
    { N_("Oficios y comercio"), 6,
      { N_("Cada día, los del campamento con oficio trabajan lo que sobra del acopio: el cazador curte pieles y talla puntas de hueso, el pastor hace fieltro, el constructor labra madera y hace adobe, el cocinero velas de sebo, el curandero ungüento y el orfebre peines."),
        N_("Con eso se fabrica (Tab, Fabricar): sillas, bridas, alforjas, aljabas, armadura laminar de cuero y el arco compuesto. Y se construye más duradero: casa de adobe, cabaña de troncos, choza de fieltro."),
        "",
        N_("Todo vale plata: el guardián (Estado) y el inventario dicen cuánto vale el acopio."),
        N_("F junto a una tribu amiga o neutral, una aldea, una capital, un caravasar o una caravana: vende lo que llevas (encima, en las alforjas, en la carreta) y compra lo suyo. Lo que abunda en la región vale menos; lo que escasea, más."),
        N_("Las caravanas van y vuelven entre cada caravasar y la capital más cercana. Si la asaltas, su escolta pelea; vencida, la carga queda en el suelo, y el reino se entera."),
        N_("Un campamento rival cuyos guerreros ya salieron a tu encuentro se saquea con F, si no queda nadie en pie alrededor.") } },
    { N_("Ciudades y reinos"), 6,
      { N_("Cada reino tiene su capital amurallada y sus aldeas. Viven de sus campos: la cosecha, en otoño; en invierno, el granero. En paz y bien comidas, crecen."),
        N_("En la capital, el palacio y, alrededor, la fundición, el cuartel y la carpintería. Afuera, los campos y los corrales."),
        N_("Los escribas cobran impuestos para el tesoro, que paga a los soldados. Con plata de sobra contratan mercenarios; sin paga, se van."),
        "",
        N_("Su mercado (F): con el granero vacío, la comida vale más; con la armería llena, las armas, menos. Su tesoro paga lo que vendes. «La ciudad» dice cómo está."),
        N_("F en un campo: lo saqueas (sacos de grano, que la tribu come) y sale su guardia. Les queda rencor: con mucho, no comercian contigo."),
        N_("El tributo al Kanato de Hierro se paga en su capital, una vez por estación. Si una estación pasa sin pagarlo, la relación baja.") } },
    { N_("Ejército y asedio"), 6,
      { N_("Los reinos tienen ejército: infantes pesados con pavés en formación cerrada, soldados, arqueros, ballesteros y carros de guerra, rápidos en el llano y lentos en la cuesta o en el agua."),
        N_("El pavés para casi todas las flechas de frente: flanquéalos. Con la mitad de sus filas caídas, la formación se rompe."),
        N_("Con la relación con el kanato en -40 (o mucho rencor en una ciudad) sale una expedición de castigo contra tu campamento, si su tesoro la paga."),
        "",
        N_("En guerra, la ciudad cierra sus puertas y su guarnición sale a pelear. Se entra trepando (la trepa, L), por una escala (F la apoya) o quemando una puerta: flechas encendidas o la antorcha (F)."),
        N_("Un campamento de la tribu cerca la deja sin grano; las flechas encendidas que caen adentro queman su granero."),
        N_("Sin soldados, sin grano o en revuelta, exígele la rendición (F en la puerta o en el palacio): te paga tributo y su fundición es tu taller.") } },
    { N_("Combate cuerpo a cuerpo"), 1,
      { N_("Cuatro botones (teclas o las casillas de abajo a la derecha): H ataque, J parry, K bloqueo, L carga o patada. Lo que hacen depende de lo que tengas fuera: la espada, la lanza, el escudo o el arma y el escudo."),
        N_("H: golpe; tres seguidos: combo · mantener: golpe pesado (rompe guardias)"),
        N_("K mantener: el escudo en alto cubre el frente (K + H: golpe de escudo); sin escudo paras con el arma (aguanta la mitad). Cansa, más con cada golpe: sin aguante la guardia cae hasta recobrar el aliento."),
        N_("J justo antes del golpe enemigo (el rombo dorado destella): hacha o guja le arrancan el escudo; manos o daga, llave y derribo; las demás desvían; solo con el escudo (la espada enfundada) lo desvías y lo aturdes con el canto. A destiempo quedas expuesto."),
        N_("L: con el escudo en el brazo, carga que empuja; sin él, patada (corriendo, con inercia: tumba aun con escudo)"),
        N_("O: el objetivo siguiente (Mayús+O, el anterior); clic izquierdo/derecho recorren como Ctrl+Q/Ctrl+E; Ctrl inicia o suelta la selección."),
        N_("A caballo: H golpe con más alcance y la inercia del galope; la lanza derriba; al galope arrollas. Un derribo te tira del caballo.") } },
    { N_("La guardia, la lanza y el último aliento"), 1,
      { N_("K mantenida: el escudo en alto, delante del pecho. Cansa, y cada golpe parado más, según su fuerza: sin aguante la guardia cae y K queda en gris hasta recobrar el aliento."),
        N_("La lanza ligera va aparte del escudo (5 la lanza, 2 el escudo). H con ella: estocadas de punta, que perforan la armadura."),
        N_("J con la lanza: mantener la pone en alto, sobre el hombro, y apunta (con objetivo, la caída se calcula sola); soltar la arroja. Queda clavada donde cae y F la recoge; en el agua honda se hunde."),
        "",
        N_("Último aliento: la primera vez que te quedas sin vida caes de rodillas; nadie te remata y la vista se oscurece en los bordes. A los 10 s te levantas con un tercio de la vida y las heridas sin sangrar (si la escolta está cerca, te venda)."),
        N_("Mientras dura pegas un 35 por ciento más fuerte, pero vas más lento, te cansas antes y ves como por un túnel. Se pasa al sanar: con el 70 por ciento de la vida y de la sangre."),
        N_("Si vuelves a caer antes de sanar, mueres: vuelves donde descansabas y tus huesos quedan donde caíste.") } },
    { N_("Armas, aguante y heridas"), 1,
      {       N_("1 a 9 y 0: la barra rápida. De serie, 1 la espada (otra vez: la enfundas), 2 el escudo (al brazo o a la espalda), 3 el odre y 5 la lanza; cada uno se guarda sin tocar al otro · Mayús+número: a la otra mano · Alt+número o vacía: elegir qué va · en el inventario (I), un número pone ahí lo elegido"),
        N_("Correr, saltar y golpear gastan aguante (la barra de abajo a la derecha): agotado, no corres hasta recobrar el aliento."),
        N_("B venda heridas con hierbas (o ungüento); sin heridas, las hierbas bajan la fiebre del agua · P equipo y heridas · I inventario"),
        N_("Mayús+G deja la mochila en el suelo, en la carreta o en un animal de carga (más ligero para pelear) y la recoge · U en el inventario: cambiar de mochila"),
        N_("Los enemigos abatidos dejan una bolsa de botín: F la recoge (lo que no cabe se queda)."),
        N_("Cada zona del cuerpo recibe distinto daño: cabeza y cuello son letales.") } },
    { N_("La escolta y la guardia"), 6,
      { N_("Y llama a dos integrantes de escolta (Y otra vez: vuelven al campamento). Pelean a tu lado con las mismas reglas que tú."),
        N_("Órdenes (Y+1, Y+2, Y+3, o las casillas sobre la barra rápida): atacar, defender o seguir."),
        N_("Atacar: van a tu objetivo (O) o al enemigo más cercano. Defender: se quedan a tu lado y paran a quien se te acerque. Seguir: no pelean."),
        N_("Heridos, se retiran detrás de ti; abatidos, B los levanta. Los soldados pegan más fuerte."),
        "",
        N_("Los soldados que se quedan en el campamento hacen la guardia: rondan un anillo a 40-60 m, salen al encuentro de quien lo cruce y vuelven si alguien entra. De noche llevan antorcha. El guardián (Enter) capacita soldados."),
        N_("A veces una banda asalta el campamento, más de noche: los que no pelean corren a esconderse en las yurtas y las tiendas.") } },
    { N_("La espalda, rehenes y abatidos"), 4,
      { N_("Por detrás solo te oyen: en sigilo o agachado te acercas sin que te noten; caminando o corriendo, te oyen antes."),
        N_("Un enemigo tarda en reconocerte: 5 s de día, 7 de noche, 3 si llevas la antorcha (de cerca, menos); mientras, un «?» sobre él. C junto a un tronco, una roca o una ruina te cubre: desde el otro lado no te ve."),
        N_("A menos de 2 m por la espalda de uno que no te vio (o aturdido), una daga aparece sobre él:"),
        N_("H lo mata en silencio: solo lo oyen los que están a menos de 6 m."),
        N_("G lo agarra de rehén: te cubres con él, los suyos no se acercan ni disparan si los tapa (y si disparan, fallan más). Vas lento y con una sola mano. G lo suelta, H lo ejecuta, J lo empuja y cae aturdido; un golpe fuerte te lo quita."),
        N_("Las mazas, las patadas y los escudos tumban sin matar, y también una herida que no es mortal: el enemigo queda abatido en el suelo. A los 30-90 s despierta, herido, y huye a avisar a los suyos."),
        N_("Junto a un abatido: F lo toma prisionero (lo que lleva queda en el suelo); H lo remata. A la tribu le importa: los compasivos y los devotos lo reprueban, los sanguinarios lo celebran.") } },
    { N_("Arcos, flechas y armaduras"), 5,
      {       N_("Arco, ballesta u honda: mantén H (o el botón) para tensar y suelta para disparar. Con objetivo, la mira se calcula sola; sin él, la cámara alza la mira: la curva amarilla muestra dónde caerá. K baja el arma."),
      N_("Los clics izquierdo y derecho cambian de objetivo. A cubierto (C), H te asoma: disparas y vuelves."),
      N_("Mayús+V junto a un fuego enciende la flecha: quema y prende lo que toca."),
        "",
        N_("La armadura va por piezas (casco, gorjal, coraza, hombreras, brazales, guantes, faldar, grebas, botas). Cada material para distinto el corte, el golpe y la flecha, y se gasta con los impactos."),
        "",
        N_("Fabricar a mano: flechas (leña, plumas, pedernal), cuerda (tendones), ungüento (hierbas y miel), coraza y botas (pieles). Lo forjado pide herrero y horno."),
        N_("Reparar: el cuero y el fieltro con pieles (sin pieles, se untan con grasa); el bronce y el hierro, herrero, horno (o la forja móvil) y metal.") } },
    { N_("A caballo"), 1,
      { N_("R monta y desmonta; Mayús galopa. El caballo va hacia donde lo llevas, y tú puedes girarte en la montura."),
        N_("H golpea con más alcance y la inercia del galope; al galope arrollas a quien tengas delante."),
        N_("Lanza en ristre: con una lanza, K la baja. Al galope, el primero que tengas delante recibe todo el peso de la carrera y casi siempre cae."),
        N_("Arco a caballo: la carrera abre el tiro, y más hacia atrás (el disparo parto, alejándote al galope). La monta lo corrige; con objetivo (O) apuntas solo."),
        "",
        N_("El caballo se cansa al galope: su barra reemplaza a la tuya. Agotado no galopa hasta recobrar el aliento; con hambre o sed se cansa antes y corre menos."),
        N_("Cría: una hembra y un macho de la tribu, bien comidos, en el campamento. A los 3 días nace la cría, que hereda la velocidad y el aguante de sus padres; a los 4 es adulta. La mula no se cría."),
        N_("Arqueros a caballo: rodean y tiran; si te acercas, se alejan al galope y vuelven. Persíguelos a caballo o devuélveles las flechas.") } },
    { N_("Las armas de la estepa"), 5,
      { N_("Arco simple o arco compuesto reflejo: el reflejo tira más fuerte y, a caballo, como a pie (también el disparo parto)."),
        N_("El reflejo se hace en tres etapas (Tab, Fabricar): el alma de madera; el asta y el tendón con cola de hueso, que secan dos días colgados en el acopio; y la cola que lo termina."),
        N_("Sable de la estepa: a caballo corta limpio y suma la carrera; el hacha, la espada y la maza se traban al galope. La akinakes, la espada corta de los escitas, es rápida."),
        N_("Lanza ligera, a pie y a caballo. Lanza pesada: solo a caballo; en ristre (K) derriba y rompe la formación."),
        N_("Sagaris: el de pico perfora la armadura, el de martillo aturde; los dos enganchan el escudo. La maza abate más de lo que mata, y el casco la para la mitad."),
        N_("Daga de anillo: en la mano torpe pega como en la buena; llaves más firmes, el rehén no se te suelta con cualquier golpe y la ejecución apenas se oye."),
        N_("Las forja el herrero en los hornos de bronce y de acero; las tribus las venden.") } },
    { N_("La forja"), 5,
      { N_("Hierro: vetas a cielo abierto en el altiplano y hierro de pantano en las orillas de los lagos del bosque y de los fiordos. Al pasar cerca quedan en tu mapa (M); los exploradores también las marcan."),
        N_("F junto a una veta: picas el mineral (2 cada vez; en el pantano, 1). El herrero lo funde en el horno de acero, con carbón."),
        "",
        N_("Forja móvil (se hace en el horno de acero): a mano en la mochila, las alforjas, la carreta o el acopio, también en la marcha. Repara el metal y hace puntas de flecha de hierro, cuchillos y sables con una hoja de acero."),
        N_("Taller del herrero (Tab, Obras): solo en un campamento grande, de 8 personas o más, y con herrero. Forja el sable wootz y la lanza de punta de acero, y templa."),
        N_("Templar: filo duro y lomo flexible, el arma pega más. Si sale mal, queda frágil y se quiebra en un golpe (más si te lo paran). Sale mejor con más herreros (hasta dos) y la destreza del clan."),
        "",
        N_("Las caravanas traen acero wootz; la capital vende hojas de sable de acero.") } },
    { N_("Tatuajes y joyas"), 2,
      { N_("Subes de nivel peleando, cazando, fabricando, construyendo y domando."),
        N_("Tatuajes (para siempre): habla (F) con el druida, elige motivo y zona. Lobo, ciervo, grifo, tamga y olas suben en tres grados; el tercero se bifurca y elegir una rama cierra la otra. La zona del cuerpo cambia a qué va el bonus."),
        "",
        N_("Joyas (cambiables): el orfebre (F) hace anillos (dos por mano), brazaletes, collar, aretes y hebilla con metal y una piedra; el druida las encanta con un efecto pasivo o activo."),
        N_("Piedras: rompe rocas a golpes, F en los corales del lago, cava trincheras o criba en la orilla (Tab)."),
        N_("F2, F3, F4 (o Ctrl+1, 2, 3): habilidades activas · P equipo: armadura, joyas y tatuajes (Q/E)") } },
    { N_("Fauna y caza"), 4,
      { N_("Monturas (caballo, mula, burro, buey, camello, elefante): lazo y silla; R monta y desmonta."),
        N_("Lobos, perros, tigres, pumas, halcones y cuervos: debilítalos peleando, échales el lazo y dales carne (F) para domarlos."),
        N_("Osos, hienas, coyotes y jabalíes: siempre hostiles."),
        N_("F despieza un cadáver, ordeña la cabra · Mayús+F sacrifica el ganado."),
        N_("Camina cerca del ganado para llevarlo (pastoreo)."),
        N_("Los animales de la tribu comen: los herbívoros pastan solos si hay pasto; con nieve, forraje (F corta hierba alta). Los carnívoros, carne o cazan. F les da de comer; los pastores lo hacen en el campamento."),
        N_("Golpea hacia el agua o tira una flecha para pescar."),
        N_("Abejas: con la antorcha encendida, el humo las calma y F toma la miel.") } },
    { N_("Las cuevas"), 4,
      { N_("Cada guarida tiene su cueva: de fieras, abandonada, de forajidos, de una tribu o un almacén del imperio. Junto a la boca, F la explora (se carga aparte); se sale caminando por la boca."),
        N_("Las habitadas tienen guardias: salen a la boca una vez por día y, mientras sigan en pie, no te dejan entrar."),
        N_("Adentro está oscuro: enciende la antorcha (la barra rápida). Afuera el mundo espera; el reloj y la sed siguen."),
        N_("La bajada a la Cisterna Magna es empinada y no se sube: se sale por las recámaras del anillo."),
        N_("F: tomar lo que hay (cofres, ánforas, armas, botín, vetas, huesos, nidos), encender antorchas y fogatas con la tuya y mirar las pinturas."),
        N_("Los prisioneros: Enter habla con ellos. Liberados, se unen a la tribu con su oficio, o te traicionan: te golpean, te roban y huyen.") } },
    { N_("Clima y peligros"), 3,
      { N_("El frío baja tu calor: busca el fuego y las yurtas; la ropa mojada enfría."),
        N_("Los lagos helados se cruzan, pero el hielo puede romperse."),
        N_("Socavones de nieve y arena movediza aparecen cada día en otro lugar."),
        N_("Al caer: pulsa la serie de teclas (J K L U I O) a tiempo."),
        "",
        N_("En verano el pasto seco arde: los incendios corren con el viento."),
        N_("Los rayos caen sobre lo alto durante las tormentas."),
        N_("La lluvia apaga todo fuego: antorchas, fogatas, hornos y flechas."),
        N_("Serpientes, escorpiones, arañas y avispas envenenan: véndate (B).") } },
    { N_("Ropa y calor"), 3,
      { N_("P equipo, pestaña Ropa: cabeza, cuello y cara, cuerpo, capa o abrigo y pies. Cada prenda abriga, da sombra o frena la lluvia."),
        N_("Contra el frío, pieles y abrigos: oso, reno, lobo, tigre, cabra. Contra el sol, sombrero, pañuelo del desierto, túnica de seda blanca y manto blanco."),
        N_("El desierto quema de día y hiela de noche. Con calor te sofocas: busca sombra (las yurtas) o el agua; con golpe de calor te desmayas."),
        N_("Las pieles de depredador (lobo, oso, tigre, puma, hiena) dan escarmiento: el enemigo se espanta o huye antes."),
        "",
        N_("Se fabrican a mano (Tab, Fabricar) con las pieles del despiece, la lana de las cabras y las ovejas (los pastores las esquilan) y la seda del botín."),
        N_("La tribu se cambia sola según el tiempo con la ropa de su mochila y del acopio; sin ropa adecuada pasa frío o calor y baja la moral.") } },
    { N_("El mundo"), 0,
      { N_("Una gran tierra casi redonda con cinco regiones: la estepa en el centro, rodeada de ríos que serpentean; el bosque al noroeste, el desierto al noreste, el altiplano al sureste y los fiordos al suroeste."),
        N_("Cada región tiene su altura: la costa, la más baja; el altiplano, el más alto. Hace más frío cuanto más alto."),
        N_("El borde: los fiordos dan al mar, el desierto termina en un cañón y un muro de estratos, el altiplano en un muro de hielo y el bosque en un canal sinuoso del que salen ríos."),
        N_("Cada partida nueva cambia los ríos, los lagos, las montañas y dónde están los pueblos y las guaridas."),
        "",
        N_("Cada región tiene su reino, sus aldeas y su capital amurallada, sus fieras y sus tribus nómadas: rivales, neutrales o amigas. Ruinas y estructuras quedan en el mapa al verlas."),
        N_("F5 o Ctrl+M: vista orbital del mundo entero (flechas para girar e inclinar). El sol, la luna y las estrellas cruzan el cielo; el viento lleva las nubes y las cumbres altas quedan entre ellas.") } },
    { N_("El agua"), 4,
      { N_("3, el odre de la barra rápida, bebe lo más seguro que tengas; en la orilla o junto a un pozo lo llena, y lleno, bebes de allí. Con calor da más sed; sin agua te desmayas."),
        N_("El agua que corre por los suelos puede traer espíritus malditos: al rato, fiebre (más lento, más sed). B, sin heridas que vendar: hierbas."),
        N_("Hervirla los echa (Tab, Hervir agua, junto a un fuego). El alcohol también: cerveza, vino, airag y agua con vino son seguros."),
        N_("Beber de más emborracha: torpe con las armas, cansado y te tambaleas."),
        "",
        N_("El odre lleno en la orilla trae agua cruda (3 tragos por odre); el del pozo, limpia. Fabricar: agua con vino, airag y cerveza de pan."),
        N_("La tribu bebe del acopio o del río cercano (hervida si hay leña). Los animales beben junto al agua; F con agua les da de beber.") } },
};
#define PAGE_COUNT ((int)(sizeof(PAGES) / sizeof(PAGES[0])))

static Texture2D load_tex(const char *rel) {
    Texture2D t = { 0 };
    const char *path = platform_asset_path(rel);
    if (platform_asset_exists(path)) t = LoadTexture(path);
    // El logo se achica mucho (de 320 a ~170 px): con filtro bilineal no se pixela mal.
    if (t.id) SetTextureFilter(t, strstr(rel, "logo") ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_POINT);
    platform_note_asset(rel, t.id != 0);
    return t;
}

void menu_init(TitleMenu *m) {
    memset(m, 0, sizeof(*m));
    m->background = load_tex("assets/ui/fondo_titulo.png");
    m->emblem = load_tex("assets/ui/logo.png"); // el logo: el lobo y el tigre en su placa de bronce
    for (int i = 0; i < MENU_PLATES; i++) m->plates[i] = load_tex(PLATE_FILES[i]);
}

void menu_unload(TitleMenu *m) {
    if (m->slots_loaded) save_list_unload(m->slots);
    if (m->background.id) UnloadTexture(m->background);
    if (m->emblem.id) UnloadTexture(m->emblem);
    for (int i = 0; i < MENU_PLATES; i++)
        if (m->plates[i].id) UnloadTexture(m->plates[i]);
}

static void refresh_slots(TitleMenu *m) {
    if (m->slots_loaded) save_list_unload(m->slots);
    save_list(m->slots);
    m->slots_loaded = true;
}

void menu_open(TitleMenu *m, MenuScreen s) {
    if (s == MENU_LOAD || s == MENU_SAVE || s == MENU_HELP) m->back = m->screen == MENU_PAUSE ? MENU_PAUSE : MENU_TITLE;
    m->screen = s;
    m->cursor = 0;
    m->page = 0;
    m->slot = -1;
    if (s == MENU_LOAD || s == MENU_SAVE) refresh_slots(m);
}

bool menu_visible(const TitleMenu *m) { return m->screen != MENU_HIDDEN; }

void menu_message(TitleMenu *m, const char *text) {
    snprintf(m->message, sizeof(m->message), "%s", text);
    m->message_timer = 4.0f;
}

static int item_count(const TitleMenu *m) {
    switch (m->screen) {
    case MENU_TITLE: return TITLE_COUNT;
    case MENU_PAUSE: return PAUSE_COUNT;
    case MENU_LOAD:
    case MENU_SAVE: return SAVE_SLOTS;
    default: return 1;
    }
}

// ------------------------------------------------------------------ disposicion (dibujo y raton)
static Rectangle item_rect(const TitleMenu *m, int i, int n) {
    const int s = 44, gap = 12, total = n * s + (n - 1) * gap;
    // En el titulo, bajo el lema; con la escena (title_scene.c), al pie, para no tapar el caballo ni la puerta de la yurta.
    int y = m->screen != MENU_TITLE ? 150 : m->scene ? TITLE_SCENE_ROW_Y : 214;
    return (Rectangle){ (float)((m->w - total) / 2 + i * (s + gap)), (float)y, (float)s, (float)s };
}

static Rectangle slot_rect(const TitleMenu *m, int s) {
    const int pw = 380, ph = 84;
    return (Rectangle){ (float)((m->w - pw) / 2), (float)(56 + s * (ph + 6)), (float)pw, (float)ph };
}

// Botones del instructivo: pagina anterior, volver, pagina siguiente.
static Rectangle help_rect(const TitleMenu *m, int k) {
    return (Rectangle){ (float)(m->w / 2 - 50 + k * 36), (float)(m->h - 60), 28, 28 };
}

MenuAction menu_update(TitleMenu *m, float dt) {
    m->time += dt;
    m->message_timer = fmaxf(0.0f, m->message_timer - dt);
    if (m->screen == MENU_HIDDEN) return MENU_NONE;
    int n = item_count(m);
    bool row = m->screen == MENU_TITLE || m->screen == MENU_PAUSE; // los botones van en fila
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S) || (row && (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D))))
        m->cursor = (m->cursor + 1) % n, m->slot = -1;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W) || (row && (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))))
        m->cursor = (m->cursor + n - 1) % n, m->slot = -1;
    bool enter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
    if (enter) input_use_enter(); // el Enter que entra a la partida no habla con quien este cerca (KA_TALK)
    bool back = input_pressed(IN_BACK);
    // Raton o dedo: pasar por encima elige; pulsar, entra.
    if (m->w > 0 && (row || m->screen == MENU_LOAD || m->screen == MENU_SAVE)) {
        for (int i = 0; i < n; i++) {
            Rectangle r = row ? item_rect(m, i, n) : slot_rect(m, i);
            if (ui_pointer_moved() && ui_hover(r) && m->cursor != i) m->cursor = i, m->slot = -1;
            if (ui_click(r)) m->cursor = i, enter = true;
        }
    }
    bool page_prev = false, page_next = false;
    if (m->w > 0 && m->screen == MENU_HELP) {
        page_prev = ui_click(help_rect(m, 0));
        back = back || ui_click(help_rect(m, 1));
        page_next = ui_click(help_rect(m, 2));
    }
    switch (m->screen) {
    case MENU_TITLE:
        if (!enter) return MENU_NONE;
        if (m->cursor == 0) return MENU_NEW_GAME;
        if (m->cursor == TITLE_LANG) return MENU_LANG;
        if (m->cursor == TITLE_SOUND) return MENU_SOUND;
        if (m->cursor == 1) menu_open(m, MENU_LOAD);
        else if (m->cursor == 2) menu_open(m, MENU_HELP);
        else return MENU_QUIT;
        return MENU_NONE;
    case MENU_PAUSE:
        if (back) return MENU_CONTINUE;
        if (!enter) return MENU_NONE;
        switch (m->cursor) {
        case 0: return MENU_CONTINUE;
        case 1: menu_open(m, MENU_SAVE); return MENU_NONE;
        case 2: menu_open(m, MENU_LOAD); return MENU_NONE;
        case 3: menu_open(m, MENU_HELP); return MENU_NONE;
        case 4: return MENU_TO_TITLE;
        case PAUSE_LANG: return MENU_LANG;
        case PAUSE_SOUND: return MENU_SOUND;
        default: return MENU_QUIT;
        }
    case MENU_LOAD:
    case MENU_SAVE: {
        if (back) { // vuelve al menu, con el cursor en la opcion de la que vino
            bool saving = m->screen == MENU_SAVE;
            MenuScreen to = m->back;
            menu_open(m, to);
            m->cursor = to == MENU_PAUSE ? (saving ? 1 : 2) : 1;
            return MENU_NONE;
        }
        if (!enter) return MENU_NONE;
        const SaveInfo *si = &m->slots[m->cursor];
        if (m->screen == MENU_LOAD) {
            if (!si->used) menu_message(m, T("Ese hueco está vacío."));
            else if (!si->compatible) menu_message(m, T("Esa partida es de otra versión del juego."));
            else return m->slot = m->cursor, MENU_LOAD_SLOT;
            return MENU_NONE;
        }
        // Guardar: sobre un hueco ocupado hay que confirmar (segundo Enter).
        if (si->used && m->slot != m->cursor) {
            m->slot = m->cursor;
            menu_message(m, T("Ese hueco tiene una partida: Enter otra vez para sobrescribirla."));
            return MENU_NONE;
        }
        m->slot = m->cursor;
        return MENU_SAVE_SLOT;
    }
    case MENU_HELP:
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || enter || page_next) m->page = (m->page + 1) % PAGE_COUNT;
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || page_prev) m->page = (m->page + PAGE_COUNT - 1) % PAGE_COUNT;
        if (back) {
            MenuScreen to = m->back;
            menu_open(m, to);
            m->cursor = to == MENU_PAUSE ? 3 : 2;
        }
        return MENU_NONE;
    default: return MENU_NONE;
    }
}

// ------------------------------------------------------------------ ornamentos
// Espiral de la orfebreria de la estepa (como los rizos de las placas).
static void draw_spiral(float cx, float cy, float r, Color c) {
    Vector2 prev = { cx, cy };
    for (int i = 1; i <= 22; i++) {
        float t = (float)i / 22.0f, a = t * 2.6f * PI;
        Vector2 p = { cx + cosf(a) * r * t, cy + sinf(a) * r * t };
        DrawLineEx(prev, p, 1.0f, c);
        prev = p;
    }
}

// Friso: triangulos escalonados y espirales alternos, como el borde de los escudos.
static void draw_frieze(float x, float y, float w, float h, Color c, Color dark) {
    DrawRectangle((int)x, (int)y, (int)w, (int)h, dark);
    DrawRectangleLines((int)x, (int)y, (int)w, (int)h, c);
    float step = h * 1.6f;
    for (float px = x + 2.0f; px + step <= x + w; px += step) {
        bool tri = (int)((px - x) / step) % 2 == 0;
        if (tri) {
            DrawTriangle((Vector2){ px + step * 0.5f, y + 2.0f }, (Vector2){ px + 2.0f, y + h - 2.0f },
                         (Vector2){ px + step - 2.0f, y + h - 2.0f }, c);
        } else {
            draw_spiral(px + step * 0.5f, y + h * 0.5f, h * 0.42f, c);
        }
    }
}

static void draw_frame(int w, int h, float alpha) {
    Color gold = Fade(UI_GOLD, alpha), dark = Fade((Color){ 30, 20, 12, 255 }, alpha * 0.85f);
    draw_frieze(0, 0, (float)w, 12, gold, dark);
    draw_frieze(0, (float)h - 12, (float)w, 12, gold, dark);
    // Esquinas: una turquesa engastada en un circulo de oro.
    int cx[2] = { 10, w - 10 }, cy[2] = { 6, h - 6 };
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            DrawCircle(cx[i], cy[j], 7, gold);
            DrawCircle(cx[i], cy[j], 4, Fade(UI_TURQUOISE, alpha));
        }
}

static void draw_plate(Texture2D t, Rectangle r) {
    DrawRectangleRec((Rectangle){ r.x - 3, r.y - 3, r.width + 6, r.height + 6 }, UI_GOLD_DARK);
    DrawRectangleLinesEx((Rectangle){ r.x - 3, r.y - 3, r.width + 6, r.height + 6 }, 1, UI_GOLD);
    if (t.id) DrawTexturePro(t, (Rectangle){ 0, 0, (float)t.width, (float)t.height }, r, (Vector2){ 0, 0 }, 0.0f, WHITE);
    else DrawRectangleRec(r, UI_VELVET);
}

// Una lamina recortada para que llene el rectangulo sin deformarse.
static void draw_plate_fill(Texture2D t, Rectangle r) {
    if (!t.id) {
        draw_plate(t, r);
        return;
    }
    float sa = (float)t.width / (float)t.height, ra = r.width / r.height;
    Rectangle src = { 0, 0, (float)t.width, (float)t.height };
    if (sa > ra) src.width = t.height * ra, src.x = (t.width - src.width) * 0.5f;
    else src.height = t.width / ra, src.y = (t.height - src.height) * 0.5f;
    DrawRectangleRec((Rectangle){ r.x - 3, r.y - 3, r.width + 6, r.height + 6 }, UI_GOLD_DARK);
    DrawRectangleLinesEx((Rectangle){ r.x - 3, r.y - 3, r.width + 6, r.height + 6 }, 1, UI_GOLD);
    DrawTexturePro(t, src, r, (Vector2){ 0, 0 }, 0.0f, WHITE);
}

// El volumen general, dicho: «75 %» o «en silencio».
static const char *volume_text(int v) { return v ? TextFormat("%d %%", v) : T("en silencio"); }

// Fila de botones de icono; el elegido (teclado o raton) dice su nombre en la leyenda.
static void draw_items(const TitleMenu *m, const char **items, const IconId *icons, const char **hints, int n) {
    for (int i = 0; i < n; i++) {
        Rectangle r = item_rect(m, i, n);
        bool sel = i == m->cursor;
        if (sel) { // un brillo de turquesa bajo el elegido
            float k = 0.5f + 0.5f * sinf(m->time * 3.0f);
            DrawRectangle((int)r.x + 6, (int)(r.y + r.height) + 4, (int)r.width - 12, 2, Fade(UI_TURQUOISE, 0.5f + 0.5f * k));
        }
        ui_tile(r, icons[i], sel, true);
        if (icons[i] == ICON_IDIOMA) { // el codigo del idioma, en la esquina
            ui_tile_badge(r, lang_code(lang_get()), UI_TURQ_LIGHT);
            if (sel) ui_legend_default(T("Idioma"), TextFormat("%s -> %s", lang_name(lang_get()), lang_name((Lang)((lang_get() + 1) % LANG_COUNT))));
        } else if (icons[i] == ICON_SONIDO) { // el volumen, en una barra al pie
            int v = settings_volume_percent();
            ui_tile_bar(r, (float)v / 100.0f, UI_TURQ_LIGHT);
            if (sel) ui_legend_default(T("Sonido"), TextFormat("%s -> %s", volume_text(v), volume_text(v >= 100 ? 0 : v + 25)));
        } else if (sel) {
            ui_legend_default(T(items[i]), T(hints[i]));
        }
    }
}

// Tres huecos: la minifoto manda; al lado, solo la fecha y el dia. El resto, en la leyenda.
static void draw_slots(TitleMenu *m, int w, int h) {
    bool saving = m->screen == MENU_SAVE;
    ui_icon(saving ? ICON_GUARDAR : ICON_CARGAR, (float)(w / 2 - 16), 14, 32, UI_GOLD_LIGHT);
    for (int s = 0; s < SAVE_SLOTS; s++) {
        const SaveInfo *si = &m->slots[s];
        Rectangle r = slot_rect(m, s);
        int x = (int)r.x, y = (int)r.y, ph = (int)r.height;
        bool sel = s == m->cursor;
        ui_panel(r, sel ? UI_METAL_GOLD : UI_METAL_SILVER);
        Rectangle th = { (float)(x + UI_PANEL_INSET + 2), (float)(y + UI_PANEL_INSET), 110, (float)(ph - 2 * UI_PANEL_INSET) };
        if (si->used && si->thumb.id) draw_plate_fill(si->thumb, th);
        else draw_plate_fill(m->plates[(s + 2) % MENU_PLATES], th); // hueco vacio: una lamina
        int tx = (int)(th.x + th.width + 12), ty = y + UI_PANEL_INSET + 6;
        ui_text(TextFormat("%d", s + 1), (int)(r.x + r.width) - UI_PANEL_INSET - 12, ty, 20, sel ? UI_GOLD_LIGHT : UI_GOLD_DARK);
        if (!si->used) {
            ui_icon(ICON_FALTA, (float)tx, (float)ty + 8, 16, UI_BONE_DIM);
        } else {
            ui_text(save_date_text(si->saved_at), tx, ty, 10, sel ? UI_BONE : UI_BONE_DIM);
            ui_icon(ICON_TIEMPO, (float)tx, (float)ty + 18, 16, UI_GOLD);
            ui_text(TextFormat("%d", si->day), tx + 20, ty + 21, 10, UI_BONE);
            ui_icon(si->compatible ? ICON_TRIBU : ICON_FALTA, (float)tx + 60, (float)ty + 18, 16, si->compatible ? UI_TURQUOISE : UI_CARNELIAN);
            if (si->compatible) ui_text(TextFormat("%d", si->tribe), tx + 80, ty + 21, 10, UI_BONE);
        }
        if (sel) {
            DrawRectangleLinesEx((Rectangle){ r.x + 3, r.y + 3, r.width - 6, r.height - 6 }, 1, UI_TURQUOISE);
            const char *what = TextFormat(T("%s el hueco %d"), saving ? T("Guardar en") : T("Cargar"), s + 1);
            if (!si->used) ui_legend_default(what, saving ? T("Vacío") : T("Vacío: no hay partida"));
            else if (!si->compatible) ui_legend_default(what, T("Partida de otra versión del juego"));
            else ui_legend_default(what, TextFormat(T("Día %d · %s · tribu de %d"), si->day, si->place, si->tribe));
        }
    }
    (void)h;
}

static void draw_help(const TitleMenu *m, int w, int h) {
    const HelpPage *pg = &PAGES[m->page];
    ui_panel((Rectangle){ 20, 24, (float)(w - 40), (float)(h - 56) }, UI_METAL_GOLD);
    ui_text(T(pg->title), 40, 40, 20, UI_GOLD_LIGHT);
    ui_text(TextFormat("%d / %d", m->page + 1, PAGE_COUNT), w - 80, 46, 10, UI_BONE_DIM);
    ui_divider(40, 64, w - 80, UI_METAL_GOLD);
    // La lamina entera, centrada en su marco (sin deformarla).
    Texture2D pl = m->plates[pg->plate];
    float pw = 150.0f, ph = pl.id ? pw * (float)pl.height / (float)pl.width : 100.0f;
    if (ph > 200.0f) ph = 200.0f, pw = pl.id ? ph * (float)pl.width / (float)pl.height : 150.0f;
    draw_plate(pl, (Rectangle){ 44 + (150 - pw) / 2, 80 + (200 - ph) / 2, pw, ph });
    int y = 80;
    for (int i = 0; i < 12 && pg->lines[i]; i++) {
        if (pg->lines[i][0]) y += ui_text_wrapped(T(pg->lines[i]), 210, y, w - 260, 10, UI_BONE);
        else y += 8;
    }
    // Pagina anterior, volver y siguiente.
    static const char *names[3] = { N_("Página anterior"), N_("Volver"), N_("Página siguiente") };
    for (int k = 0; k < 3; k++) {
        Rectangle r = help_rect(m, k);
        bool hover = ui_tile(r, k == 1 ? ICON_TITULO : ICON_CONTINUAR, false, true);
        if (k == 0) { // la flecha de la izquierda, en espejo, encima del boton
            DrawRectangle((int)r.x + 1, (int)r.y + 1, (int)r.width - 2, (int)r.height - 2, hover ? (Color){ 70, 50, 34, 236 } : UI_LEATHER);
            ui_icon_ex(ICON_CONTINUAR, r.x + 6, r.y + 6, 16, hover ? UI_BONE : UI_GOLD, true);
        }
        if (hover) ui_legend(T(names[k]), k == 1 ? "Esc" : T("A / D o flechas"));
    }
}

void menu_draw_controls(int x, int y, int w, int h) {
    ui_panel((Rectangle){ (float)x, (float)y, (float)w, (float)h }, UI_METAL_GOLD);
    static const char *cols[2][9] = {
        { N_("WASD mover · Shift correr"), N_("C sigilo o cobertura · X agacharse"), N_("Espacio saltar · Q/E cámara"),         N_("H golpe (mantén: pesado)"),
        N_("J parry · K bloqueo"), N_("L carga o patada · Ctrl objetivo"), N_("I inventario · Y+1-3 escolta"), N_("1 espada · 2 escudo · 3 odre"),
          N_("B vendar · Mayús+V encender") },
        { N_("Tab acciones/fabricar"), N_("F tomar/animales · Enter hablar"), N_("I inventario · P equipo"), N_("R montar · T lanzar · Y escolta"),
          N_("G agarrar · Mayús+G mochila"), N_("M mapa · N cámara · U ficha"), N_("Esc/Atrás/Ctrl+P menú"), N_("F1/Ctrl+H cerrar esta ayuda"),
          N_("F5/Ctrl+M vista orbital") },
    };
    ui_text(T("Controles"), x + UI_PANEL_INSET + 2, y + UI_PANEL_INSET, 10, UI_GOLD_LIGHT);
    for (int c = 0; c < 2; c++)
        for (int i = 0; i < 9; i++)
            ui_text(T(cols[c][i]), x + UI_PANEL_INSET + 2 + c * (w / 2), y + UI_PANEL_INSET + 16 + i * 12, 10, UI_BONE);
}

void menu_draw(TitleMenu *m, bool in_game, const char *version, int w, int h) {
    if (m->screen == MENU_HIDDEN) return;
    m->w = w, m->h = h;
    // Fondo: las estelas en la estepa (o la partida oscurecida, en la pausa).
    if (in_game) {
        DrawRectangle(0, 0, w, h, (Color){ 10, 7, 5, 190 });
    } else if (m->scene) { // el video y la loma (title_scene.c), ya dibujados: abajo, un poco mas oscuro para leer
        DrawRectangleGradientV(0, TITLE_SCENE_SHADE_Y, w, h - TITLE_SCENE_SHADE_Y, (Color){ 10, 7, 5, 0 }, (Color){ 10, 7, 5, 150 });
    } else if (m->background.id) {
        float drift = sinf(m->time * 0.05f) * 6.0f; // la camara respira apenas
        DrawTexturePro(m->background, (Rectangle){ 8.0f + drift, 4, (float)m->background.width - 16, (float)m->background.height - 8 },
                       (Rectangle){ 0, 0, (float)w, (float)h }, (Vector2){ 0, 0 }, 0.0f, WHITE);
        DrawRectangleGradientV(0, 0, w, h, (Color){ 10, 7, 5, 60 }, (Color){ 10, 7, 5, 200 });
    } else {
        ClearBackground(UI_VELVET);
    }
    draw_frame(w, h, 1.0f);
    switch (m->screen) {
    case MENU_TITLE:
    case MENU_PAUSE: {
        bool title = m->screen == MENU_TITLE;
        if (m->emblem.id && !(title && m->scene_logo)) { // el logo (con el nombre del juego), con un brillo que va y viene
            float k = 0.9f + 0.1f * sinf(m->time * 1.3f);
            Color tint = { (unsigned char)(255 * k), (unsigned char)(255 * k), (unsigned char)(245 * k), 255 };
            float ew = title ? 168.0f : 96.0f, eh = ew * (float)m->emblem.height / (float)m->emblem.width;
            DrawTexturePro(m->emblem, (Rectangle){ 0, 0, (float)m->emblem.width, (float)m->emblem.height },
                           (Rectangle){ w / 2.0f - ew / 2.0f, title ? 14.0f : 18.0f, ew, eh }, (Vector2){ 0, 0 }, 0.0f, tint);
        }
        // El nombre del juego va en el logo; sin logo, en letras (no se traduce).
        if (title && !m->emblem.id && !m->scene_logo) ui_text_centered(GAME_TITLE, w / 2, 156, 30, UI_GOLD_LIGHT);
        if (!title) ui_text_centered(T("Pausa"), w / 2, 120, 20, UI_GOLD_LIGHT);
        if (title) ui_text_centered(GAME_SUBTITLE, w / 2, m->scene ? TITLE_SCENE_MOTTO_Y : 190, 10, UI_TURQ_LIGHT);
        if (title) draw_items(m, TITLE_ITEMS, TITLE_ICONS, TITLE_HINTS, TITLE_COUNT);
        else draw_items(m, PAUSE_ITEMS, PAUSE_ICONS, PAUSE_HINTS, PAUSE_COUNT);
        if (version) ui_text(version, 16, h - 26, 10, UI_BONE_DIM);
        break;
    }
    case MENU_LOAD:
    case MENU_SAVE: draw_slots(m, w, h); break;
    case MENU_HELP: draw_help(m, w, h); break;
    default: break;
    }
    if (m->message_timer > 0.0f) {
        int mw = MeasureText(m->message, 10) + 24;
        ui_strip((Rectangle){ (float)(w - mw) / 2, (float)h - 52, (float)mw, 20 }, UI_METAL_GOLD);
        ui_text_centered(m->message, w / 2, h - 46, 10, UI_GOLD_LIGHT);
    }
}
