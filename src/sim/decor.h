// El decorado del paisaje (C puro): los 41 modelos de OpenGameArt (FREE Remastered Meadows, EmacEArt, CC0)
// adaptados a la estetica del juego (tools/modelos/adaptar_oga.py) y las normas para sembrarlos. Es parte de la
// capa 4, la dispersion (docs/MUNDO.md): src/world/terrain.c los siembra en cada trozo, siempre los mismos para
// la misma semilla, y src/world/decor_draw.c los dibuja.
//  - Lo natural, por casillas fijas: una cosa o nada en cada una, segun la region, el agua cerca y la pendiente
//    (decor_pick). Las crestas de roca, en casillas de 96 m; las rocas, colinas y acantilados, de 24 m; las
//    rocas bajas, los arboles y los arbustos, de 12 m. Los hongos, las ramas y las raices, al pie de los arboles
//    del bosque (decor_pick_foot).
//  - Lo hecho por el hombre, solo donde tiene sentido (decor_layout): cercas, carros, bancos, barriles y tablas
//    en las afueras de los pueblos; un corral junto a los campamentos de las tribus; restos alrededor de las
//    ruinas. Y un puente sobre un arroyo angosto cerca de cada pueblo (el completo del usuario: decor_bridge_creek), un
//    puente largo de modulos sobre un rio, un trenzado o el canal (decor_bridge_long), y un muelle en la orilla de un
//    lago o del mar (src/world/terrain.c los busca).
#ifndef ESTEPA_DECOR_H
#define ESTEPA_DECOR_H

#include <stdbool.h>
#include <stdint.h>

#include "sweep.h"
#include "world.h"

typedef enum {
    DECOR_CLASS_RIDGE,  // crestas de roca: casillas de 96 m
    DECOR_CLASS_BIG,    // rocas, colinas y acantilados: casillas de 24 m
    DECOR_CLASS_MEDIUM, // rocas bajas, arboles y arbustos: casillas de 12 m
    DECOR_CLASS_FOOT,   // al pie de los arboles del bosque
    DECOR_CLASS_HUMAN,  // lo hecho por el hombre
    DECOR_CLASSES
} DecorClass;

#define DECOR_RIDGE_SLOT 96.0f
#define DECOR_BIG_SLOT 24.0f
#define DECOR_MEDIUM_SLOT 12.0f

typedef enum {
    DECOR_CRESTA, DECOR_CRESTA_LARGA, // crestas
    DECOR_ROCA_CAPAS, DECOR_ARENISCA_PARTIDA, DECOR_PENASCOS_PANTANO, DECOR_ACANTILADO, // grandes
    DECOR_COLINA, DECOR_COLINA_ANCHA, DECOR_REPECHO, DECOR_LOMA,
    DECOR_LAJA, DECOR_PENASCO_ARENISCA, DECOR_LAJAS_PANTANO, DECOR_MONTICULO, DECOR_ROCA_BAJA, // medianos
    DECOR_ACACIA, DECOR_SAUCE_MUERTO, DECOR_ARBOL_CAIDO, DECOR_ARBUSTO_SECO,
    DECOR_HONGOS, DECOR_RAMA, DECOR_RAIZ, // al pie de los arboles
    DECOR_CERCA_A, DECOR_CERCA_B, DECOR_CERCA_ROTA, DECOR_CERCA_LARGA, DECOR_CERCA_QUEBRADA, // las cercas
    DECOR_PORTAL, DECOR_MARCO, DECOR_CERCA_CAIDA, DECOR_CERCA_ALTA,
    DECOR_PUENTE, DECOR_TARIMA, DECOR_MUELLE, DECOR_MUELLE_FIN, // el agua
    DECOR_CARRO, DECOR_BANCO, DECOR_BARRIL, DECOR_COFRE, DECOR_COFRE_ABIERTO, DECOR_TABLAS, // los enseres
    DECOR_KINDS
} DecorKind;
#define DECOR_NONE (-1)

// Las normas de cada modelo.
typedef struct {
    const char *id;              // el id del inventario (assets/inventario.tsv)
    DecorClass cls;
    float length, height, width; // a escala 1 (m): largo (X), alto (Y) y ancho (Z), las del inventario
    float chance[REGION_COUNT];  // lo natural: la chance en cada casilla de su clase, con el peso de cada region
    bool wet;                    // solo junto al agua dulce (los peñascos del pantano, el sauce muerto); si no, en seco
    float slope_min, slope_max;  // la pendiente del suelo bajo la huella (desnivel / distancia)
    bool snow;                   // puede quedar sobre la linea de nieve (la roca, no lo que crece)
    float scale_min, scale_max;  // su variacion de tamaño
    float sink;                  // cuanto se entierra, en fraccion de su alto: no flota en la cuesta
} DecorNorm;

const DecorNorm *decor_norm(DecorKind kind);
// El radio de su huella (m): la mitad de su lado mas largo, a esa escala.
float decor_radius(DecorKind kind, float scale);
// Lo natural de esa clase para una casilla: con los pesos de las regiones k, junto al agua dulce o no, y r en
// [0, 1) (el azar de la casilla). DECOR_NONE casi siempre: la suma de las chances es chica.
int decor_pick(DecorClass cls, const float k[REGION_COUNT], bool wet, float r);
// Al pie de un arbol: con el peso del bosque, r en [0, 1). Hongos, una rama caida o una raiz, o nada.
int decor_pick_foot(float forest, float r);

// Lo hecho por el hombre, alrededor de un lugar: cada cosa en un angulo y una distancia del centro.
typedef enum {
    DECOR_PLACE_VILLAGE, // las afueras de una aldea (fuera de sus campos)
    DECOR_PLACE_CAPITAL, // las afueras de una capital
    DECOR_PLACE_CAMP,    // junto al campamento de una tribu: un corral
    DECOR_PLACE_RUIN,    // alrededor de una ruina: restos
    DECOR_PLACES
} DecorPlace;
typedef struct {
    float angle, radius; // desde el centro del lugar
    DecorKind kind;
    bool along;          // alineado con el anillo (las cercas); si no, girado al azar
} DecorSpot;
#define DECOR_SPOTS_MAX 24
// El anillo donde va lo de ese lugar: entre ring0 y ring1 m del centro (r_place: el radio del lugar, el de su
// sitio para las ruinas).
void decor_ring(DecorPlace place, float r_place, float *ring0, float *ring1);
// Lo que va alrededor de un lugar, siempre lo mismo para la misma semilla. Devuelve cuantas cosas (<= max).
int decor_layout(DecorPlace place, uint32_t seed, float r_place, DecorSpot *out, int max);

// El puente de OpenGameArt sobre un arroyo, hasta la v0.18.9 (desde la v0.18.10, el completo: decor_bridge_creek). Un
// puente sobre un arroyo (no los trenzados, de hasta 4 m de agua) a menos de 220 m de (px, pz), de orilla alta a
// orilla alta: las dos orillas suben a DECOR_BRIDGE_CLEAR m o mas sobre el agua, y el tablero, en arco, apoya sus
// puntas 40 cm adentro de cada una (la mas baja, justo en el suelo; la otra, hasta 35 cm hundida), sin tocar el suelo
// en el medio, y de cada punta se sale a una orilla pareja. El modelo se escala (scale, 1 a 1,2) y se estira a lo
// largo (stretch, su X: de 0,9 a DECOR_BRIDGE_STRETCH) para cubrir la luz. Fuera de los pueblos, sus campos y los
// demas lugares. El cruce mas corto; siempre el mismo.
#define DECOR_BRIDGE_CLEAR 1.2f
#define DECOR_BRIDGE_STRETCH 2.2f
typedef struct {
    float x, z, y, yaw;   // el centro, la base del modelo y su giro (su X, de orilla a orilla)
    float scale, stretch; // la escala del modelo y lo que se estira a lo largo
    float water;          // el agua debajo
} DecorBridge;
bool decor_bridge(const World *w, float px, float pz, DecorBridge *out);
// El tablero de lo que se camina (el puente, los muelles, la tarima) en (lx, lz): su alto sobre la base del modelo, en
// sus ejes (lx a lo largo, su X; lz a lo ancho) y en metros del mundo. Negativo si (lx, lz) cae fuera del tablero.
float decor_deck(DecorKind kind, float scale, float stretch, float lx, float lz);
// Lo que choca de cada cosa del decorado, lo mas sencillo posible (las colisiones: src/world/terrain.c): nada (lo que
// se pisa: lo de menos de 45 cm de alto, lo del pie de los arboles, las tablas y la cerca caida; y lo que se camina:
// el puente, los muelles y la tarima), un circulo (el tronco de los arboles), dos postes (el portal y el marco, en las
// puntas de su X) o una capsula a lo largo de su X (lo demas: del 90 % de su ancho y su largo). En metros, a escala 1:
// el radio y el medio largo del eje.
// Las rocas (de la cresta a la roca baja): se caminan y se trepan (src/world/terrain.c) y toman el color de su region.
static inline bool decor_climbable(DecorKind kind) { return kind <= DECOR_ROCA_BAJA; }
typedef enum { DECOR_HIT_NONE, DECOR_HIT_CIRCLE, DECOR_HIT_POSTS, DECOR_HIT_CAPSULE } DecorHit;
DecorHit decor_collider(DecorKind kind, float *radius, float *half);
// Medio largo del tablero del puente (a escala 1, sin estirar): sus puntas, a 0,55 m de la base; el medio, a 0,95.
#define DECOR_BRIDGE_HALF 2.35f

// ---------------------------------------------------------------- los puentes largos
// Los modulos de los puentes del usuario (estructura.puente.*, docs/AGUA.md, «Los puentes»): el completo (las rampas de
// piedra y el arco de madera), y sus partes y los de cualquier largo: la rampa, el arco, el tramo recto, la pila, la pila
// alta y el cimiento (la seccion de piedra que va debajo de la pila alta cuando no llega al fondo; sale de su fuste, con
// la planta de su zocalo). Crece al final.
typedef enum {
    PUENTE_COMPLETO, PUENTE_RAMPA, PUENTE_ARCO, PUENTE_TRAMO, PUENTE_PILA, PUENTE_PILA_ALTA, PUENTE_CIMIENTO, PUENTE_MODULOS
} PuenteModulo;
// Los soportes: las dos pilas y el cimiento. No se caminan, y su stretch es en alto (no a lo largo).
static inline bool puente_soporte(PuenteModulo m) { return m == PUENTE_PILA || m == PUENTE_PILA_ALTA || m == PUENTE_CIMIENTO; }
#define PUENTE_MUESTRAS 17
// La forma de un modulo, medida de su GLB (tools/modelos/puentes.py escribe src/sim/puentes.inc): el largo (su X, de
// punta a punta), el alto, el medio ancho de lo que se camina y el alto del tablero sobre su base en PUENTE_MUESTRAS
// puntos, de la punta de -X a la de +X (la rampa sube hacia +X; los soportes: su tope, donde apoya lo de arriba).
typedef struct {
    const char *id;
    float largo, alto, medio_ancho;
    float tablero[PUENTE_MUESTRAS];
} PuenteForma;
const PuenteForma *puente_forma(PuenteModulo m);
// El alto del tablero de un modulo sobre su base, a lx m de su centro por su X (estirado stretch); -1 fuera de su largo
// (con 2 cm de mas en cada punta: en la junta de dos piezas, el tablero sigue).
float puente_modulo_tablero(PuenteModulo m, float stretch, float lx);

// Un puente largo sobre un rio (no los arroyos), un trenzado o el canal del bosque, a menos de PUENTE_LEJOS m de (px, pz):
// el cruce mas corto, de orilla firme a orilla firme, lejos de los pueblos, los demas lugares y los muelles del canal;
// siempre el mismo. Las piezas (el completo no va: es de donde salen la rampa y el arco, y su arco no pasa de 4 m):
//  - una rampa de piedra en cada orilla, donde el suelo ya esta seco, que sube hacia el agua hasta el tablero: parejo,
//    de 2 a 8 m sobre el agua, a la altura de la orilla mas alta (la rampa de la otra se corre hacia afuera);
//  - entre ellas, tramos rectos de pila en pila, estirados a lo largo para cubrir la luz, y el arco en el medio si caben
//    tramos a los dos lados;
//  - en cada junta de los tramos y el arco, una sola pila, sin estirar y nunca una sobre otra: la baja si llega al suelo
//    (enterrada lo que sobre); si no, la alta y, si tampoco llega, debajo de ella los cimientos, uno sobre otro hasta el
//    fondo (el ultimo, enterrado lo que sobre).
#define PUENTE_LEJOS 320.0f
#define PUENTE_LARGO_MAX 200.0f // m entre las dos rampas, como mucho
// Las piezas de un puente, como mucho: el de 200 m de luz y 8 m sobre agua honda lleva unas 30 de tablero y, en sus 29
// juntas, una pila y hasta 8 cimientos (en 40 mundos de prueba, 125 como mucho).
#define PUENTE_PIEZAS_MAX 320
typedef struct {
    PuenteModulo modulo;
    float x, z, y, yaw; // la base y el giro (su X, a lo largo del puente; la rampa, hacia el agua)
    float stretch;      // a lo largo (los soportes: en alto)
} PuentePieza;
typedef struct {
    float x, z, ux, uz; // el medio del cruce y su direccion, de una orilla a la otra
    float tablero;      // el alto del tablero en el mundo (en las juntas: en el arco sube un poco)
    float luz;          // m entre las dos rampas
    WaterKind agua;     // lo que cruza
    int piezas;
    PuentePieza pieza[PUENTE_PIEZAS_MAX];
} PuenteLargo;
bool decor_bridge_long(const World *w, float px, float pz, PuenteLargo *out);
// Los puentes del canal del bosque, que no tiene pueblos cerca: uno a mitad de camino entre cada par de sus muelles
// (k, de 0 a PUENTES_CANAL - 1), el cruce mas corto a menos de 300 m de ahi. Del otro lado, la franja al pie del muro.
#define PUENTES_CANAL (WORLD_CANAL_PIERS - 1)
bool decor_bridge_canal(const World *w, int k, PuenteLargo *out);
// El puente de un arroyo desde la v0.18.10 (hasta ahi, el de OpenGameArt: decor_bridge, que el mundo ya no pone), a
// menos de 220 m de (px, pz), con el diseño de los puentes largos:
//  - donde las orillas son bajas, el completo, una sola pieza: el arco sobre el cauce y sus dos rampas de piedra en las
//    orillas, que apoyan como las de los puentes largos (la cara de adentro de cada estribo puede pisar el borde del
//    agua). Se estira a lo largo (de 1 a PUENTE_ARROYO_ESTIRA) lo justo para que los estribos (sus caras de adentro, a
//    PUENTE_ESTRIBO m del medio a escala 1) no queden en lo hondo. Su luz es su largo menos el de dos rampas: asi media
//    luz y una rampa llegan a su punta, como en los largos;
//  - en una quebrada, donde el completo no alcanza, las rampas arriba de cada orilla y los tramos entre ellas, como un
//    puente largo de hasta 16 m de luz.
// Fuera de los pueblos, sus campos y los demas lugares; el completo menos estirado y mas cerca del pueblo (y si no hay,
// el de modulos mas corto), siempre el mismo.
#define PUENTE_ARROYO_ESTIRA 1.5f
#define PUENTE_ESTRIBO 2.0f
bool decor_bridge_creek(const World *w, float px, float pz, PuenteLargo *out);
// El tablero de un puente largo en (x, z): su alto en el mundo (lo mas alto de las piezas que pisa: las rampas, los
// tramos o el arco; la pila no se camina) y, en *modulo (si no es NULL), de cual; o -1e9 si (x, z) cae fuera de lo que
// se camina.
float puente_tablero(const PuenteLargo *p, float x, float z, PuenteModulo *modulo);
// ¿(x, z) a menos de r de la planta de un puente largo (de la punta baja de una rampa a la de la otra, con su ancho)?
bool puente_cerca(const PuenteLargo *p, float x, float z, float r);
// Lo que frena de un puente largo a un cuerpo con los pies en y, a menos de range de (x, z) (src/sim/sweep.h): a la
// altura de su tablero (PUENTE_BARANDA_ALTO m arriba o abajo), las barandas (o los muretes de las rampas) a los dos
// costados de cada pieza, capsulas de radio PUENTE_BARANDA; debajo, las pilas. Las deja en out (a lo sumo max) y
// devuelve cuantas.
#define PUENTE_BARANDA 0.12f
#define PUENTE_BARANDA_ALTO 0.7f
int puente_obstaculos(const PuenteLargo *p, float x, float z, float y, float range, SweepShape *out, int max);
// Por donde se pasa un puente del canal del bosque mas alla de la frontera invisible: su tablero, de punta baja a punta
// baja, y una placita de PUENTE_PLAZA m al pie del otro lado (la franja al pie del muro). La distancia al cuadrado de
// (x, z) a ese paso (0 adentro) y, en (cx, cz) si no son NULL, su punto mas cercano.
#define PUENTE_PLAZA 10.0f
float puente_paso(const PuenteLargo *p, float x, float z, float *cx, float *cz);

#endif
