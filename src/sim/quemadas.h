// Las tierras quemadas (docs/MUNDO.md, «Las tierras quemadas»): manchas de un campo de batalla que arde para siempre, una
// por region (SITE_QUEMADA, al final de los sitios del mundo), con la fortaleza derruida de su cultura en el medio
// (muralla_sitio), grietas de lava que se abren en abanico desde ella, focos de fuego que no se apagan (ni con la lluvia),
// los caidos con sus armas y sus escudos, lanzas clavadas en todos los angulos, carretas rotas, estandartes y los brutos
// que las rondan. Todo sale de la semilla y del sitio: la misma mancha, siempre igual.
// C puro: sin raylib. Lo dibuja src/game/quemadas_game.c.
#ifndef ESTEPA_QUEMADAS_H
#define ESTEPA_QUEMADAS_H

#include <stdbool.h>
#include <stdint.h>

#include "sweep.h"
#include "world.h"

#define QUEMADA_R_MIN 150.0f   // m: el radio de una mancha (de 300 a 600 m de ancho)
#define QUEMADA_R_MAX 300.0f
#define QUEMADA_R_ESTEPA 210.0f // el de la estepa, hasta aca: es la region mas llena (el campamento, pueblos y tribus)
#define QUEMADA_GRIETAS 14     // las grietas de una mancha, en abanico desde su fortaleza
#define QUEMADA_TRAMOS 12      // los tramos (segmentos) de cada grieta
#define QUEMADA_FOCOS 56       // los focos de fuego de una mancha (con los del frente que arde, en el filo de lo negro)
#define QUEMADA_FRENTE 20      // de ellos, a lo sumo, los del frente
#define QUEMADA_COSAS 640      // lo que hay tirado o clavado en una mancha (con sus arboles retorcidos)
#define QUEMADA_BRUTOS 4       // los brutos de una mancha (de 2 a 4)
#define QUEMADA_FUERTE 26.0f   // m: el radio de la fortaleza del medio (ahi no hay grietas ni cosas sueltas)
#define QUEMADA_TORCIDO 0.3f   // la franja del borde, de lo quemado del todo a lo sano: el radio, menos y mas esta fraccion
#define QUEMADA_BORDE 30.0f    // m: y lo que queda, adentro de la franja, quemado del todo (world_quemada)
#define QUEMADA_ALCANCE(r) ((r) * (1.0f + QUEMADA_TORCIDO)) // m: hasta donde llega lo quemado de una mancha de radio r
// world_quemada, de 0 a QUEMADA_SECO: lo chamuscado (el pasto seco, el suelo marron); de ahi a 1, lo negro (la ceniza).
#define QUEMADA_SECO 0.4f
// Desde aca (world_quemada) no crecen los arboles del terreno: ahi solo estan los retorcidos de la mancha (QCOSA_ARBOL).
#define QUEMADA_SIN_ARBOLES 0.6f
#define QUEMADA_ARBOL_SEPARA 5.0f // m: entre dos arboles retorcidos de una mancha, al menos
#define QUEMADA_BRUTO_MODELOS 6 // los brutos del usuario (bruto_modelo: de 0 a 5)
// m: lo que queda entre lo quemado de una mancha (QUEMADA_ALCANCE) y lo demas del mundo (src/sim/world.c, place_ok)
#define QUEMADA_LEJOS_CAPITAL 320.0f
#define QUEMADA_LEJOS_PUEBLO 220.0f
#define QUEMADA_LEJOS_TRIBU 160.0f
#define QUEMADA_LEJOS_SITIO 50.0f       // los otros sitios y las guaridas (y entre dos manchas)
#define QUEMADA_LEJOS_CAMPAMENTO 650.0f // del campamento del comienzo
#define QUEMADA_LEJOS_BORDE 150.0f      // del borde del mundo (salvo la estepa, en el medio)

// Lo que hay tirado o clavado. Los enums crecen al final.
typedef enum {
    QCOSA_CAIDO_ESPALDAS,   // el caido de espaldas con su escudo roto (la malla del usuario)
    QCOSA_CAIDO_BOCA_ABAJO, // el caido boca abajo, quemado (la malla del usuario)
    QCOSA_CUERPO,           // un soldado de la gente, quieto en una postura (variante: el soldado; pose: la postura)
    QCOSA_LANZA,            // clavada, en cualquier angulo
    QCOSA_ESCUDO,           // tirado
    QCOSA_ESPADA,           // tirada o clavada
    QCOSA_CARRETA,          // rota, volcada
    QCOSA_ESTANDARTE,       // clavado y torcido
    QCOSA_ARBOL,            // un tronco seco y negro, en pie
    QCOSA_TRONCO,           // un tronco caido y carbonizado, con sus brasas (lo que dejo el incendio; variante: su largo)
    QCOSA_KINDS
} QuemadaCosaKind;

typedef struct {
    float x, z, yaw;  // donde y hacia donde mira
    float inclina;    // rad: cuanto se aparta de la vertical lo clavado (o cuanto se ladea lo tirado)
    float rumbo;      // rad: hacia donde se inclina
    uint8_t kind;     // QuemadaCosaKind
    uint8_t variante; // cual de sus modelos, su tinte o su persona
    uint8_t quemado;  // 0 a 255: cuanto la tiznó el fuego (los caidos: de la sangre fresca a lo carbonizado)
    uint8_t pose;     // QCOSA_CUERPO: cual de las posturas (quemada_postura)
} QuemadaCosa;

typedef struct {
    float x0, z0, x1, z1; // de punta a punta
    float ancho;          // m: lo que se abre (las de cerca de la fortaleza, mas)
} QuemadaTramo;

typedef struct {
    float x, z;
    float alto; // m: lo alto de las llamas
} QuemadaFoco;

// Las ruinas: los modulos del usuario (estructura.quemada.*; los campos, mapa.quemada.campo_*), afuera del recinto del
// medio (el que arma muralla_sitio): el torreon; lo que queda de la muralla de afuera, en un arco (su puerta, los tramos
// rotos y una torre en cada punta); el pueblo quemado (el cuartel y las casas); una torre de vigia suelta; y los campos,
// discos de suelo con sus lanzas o sus muertos. Ni sobre las grietas, ni donde empiezan a rondar los brutos, ni en una
// ladera; lo tirado que caia debajo, se saca. Los enums crecen al final.
typedef enum {
    QRUINA_TORREON,
    QRUINA_CUARTEL,
    QRUINA_CASA,
    QRUINA_CASA_2,
    QRUINA_TORRE_ALTA, // con su brasero arriba
    QRUINA_TORRE_VIGIA,
    QRUINA_TORRE_REDONDA,
    QRUINA_PORTAL,     // la puerta: dos torres y el arco roto; se pasa por su medio, a lo largo de su Z
    QRUINA_MURO_BRECHA,
    QRUINA_MURO_ADARVE,
    QRUINA_MURO_ESCALERA,
    QRUINA_CAMPO_LANZAS,
    QRUINA_CAMPO_ESTANDARTE,
    QRUINA_CAMPO_CAIDOS,
    QRUINA_CAMPO_HUESOS,
    QRUINA_KINDS
} QuemadaRuinaKind;
#define QUEMADA_RUINAS 56     // las ruinas de una mancha
#define QUEMADA_ARBOLES 5     // los arboles muertos del usuario (QCOSA_ARBOL: su variante elige cual)
#define QUEMADA_SOLDADOS 5    // los soldados de la gente: #48 a #51 y #55 (los de casco o armadura)
#define QUEMADA_POSTURAS 14   // las posturas quietas de los soldados caidos (quemada_postura; las seis ultimas, desde la v0.27.1)
#define QUEMADA_LIBRE 42.0f   // m: el recinto del medio y lo que lo rodea, sin ruinas (muralla_sitio: MURALLA_RECINTO)
#define QUEMADA_LADERA 2.0f   // m: lo que puede subir el suelo bajo una ruina (los campos, la mitad)

typedef struct {
    float x, z, yaw; // su origen (el medio de su base) y su giro: su X en el mundo, (cos yaw, -sin yaw)
    uint8_t kind;    // QuemadaRuinaKind
} QuemadaRuina;

// Lo que choca de cada modulo (src/sim/quemadas.inc, generado por tools/modelos/quemadas.py de su modelo): hasta dos
// cajas en su marco (su medio y su medio lado, en su X y en su Z) de lo que esta a la altura del cuerpo (la puerta, sus
// dos torres; los arboles, su tronco; los campos, nada: se pisan); de los campos, el alto de su suelo sobre su base (el
// juego los hunde eso); y hasta donde llega cada uno desde su origen, en la planta.
typedef struct {
    float cx, cz, hx, hz;
} QuemadaCaja;
typedef struct {
    const char *id;
    int cajas;
    QuemadaCaja caja[2];
    float hundir, radio;
} QuemadaForma;
const QuemadaForma *quemada_ruina_forma(int kind);   // QuemadaRuinaKind
const QuemadaForma *quemada_arbol_forma(int modelo); // el arbol muerto modelo (variante % QUEMADA_ARBOLES)

// Los soldados caidos de las tierras quemadas: las mallas de la gente con casco o armadura (#48 a #51 y #55),
// personaje.gente.pNN (tools/modelos/personajes.py), quietas en una postura de los clips del cuerpo comun.
const char *quemada_soldado_id(int modelo); // 0..QUEMADA_SOLDADOS-1; fuera de eso, el primero
typedef struct {
    const char *clip; // el clip del cuerpo comun que se congela
    float tiempo;     // s del clip: la postura queda quieta ahi
    float sube;       // m: lo que se sube sobre el suelo
} QuemadaPostura;
const QuemadaPostura *quemada_postura(int postura); // 0..QUEMADA_POSTURAS-1; fuera de eso, la primera

// Los senderos de tierra pisada de una mancha: el camino que la cruza por la puerta de la muralla de afuera, de la
// fortaleza a pasado su borde, y los que van de la fortaleza al pueblo quemado y al torreon. Serpentean un poco.
#define QUEMADA_SENDEROS 3
#define QUEMADA_SENDERO_PUNTOS 20 // los puntos de cada uno, de punta a punta
#define QUEMADA_CAMINO_ANCHO 3.0f  // m: el camino que cruza la mancha
#define QUEMADA_SENDERO_ANCHO 2.2f // m: los otros
typedef struct {
    int puntos;
    float ancho; // m
    float x[QUEMADA_SENDERO_PUNTOS], z[QUEMADA_SENDERO_PUNTOS];
} QuemadaSendero;
// La distancia de (x, z) al mas cercano de los n senderos, menos su medio ancho (negativa: en el; 1e9 si no hay ninguno).
float quemada_sendero(const QuemadaSendero *s, int n, float x, float z);

// Los pedregales de las tierras quemadas: cuanto es roca suelta y lajas (0..1) lo quemado (quema: world_quemada en (x, z)):
// manchones de unos 50 m, solo en lo negro.
float quemada_pedregal(const World *w, float quema, float x, float z);

typedef struct {
    int sitio;     // el indice del sitio (SITE_QUEMADA) en el mundo
    float x, z, r; // el centro (la fortaleza) y el radio
    Region region;
    int tramos;
    QuemadaTramo tramo[QUEMADA_GRIETAS * QUEMADA_TRAMOS];
    int focos;
    QuemadaFoco foco[QUEMADA_FOCOS];
    int cosas;
    QuemadaCosa cosa[QUEMADA_COSAS];
    int brutos;
    float bruto_x[QUEMADA_BRUTOS], bruto_z[QUEMADA_BRUTOS]; // donde empieza a rondar cada bruto
    uint8_t bruto_modelo[QUEMADA_BRUTOS];                    // cual de los brutos del usuario
    int ruinas;
    QuemadaRuina ruina[QUEMADA_RUINAS];
    int senderos; // el primero, el camino que cruza por la puerta
    QuemadaSendero sendero[QUEMADA_SENDEROS];
} Quemada;

// El radio de la mancha del sitio (de QUEMADA_R_MIN a QUEMADA_R_MAX; en la estepa, a QUEMADA_R_ESTEPA), de la semilla,
// del sitio y de su region.
float quemada_radio(const World *w, int sitio);
// Cuanto esta quemado el suelo en (x, z): 1 adentro de una mancha, 0 afuera, y en el medio en su borde (torcido por el
// ruido, que no sea un circulo). El indice de la mancha (su sitio), en *sitio, si no es NULL (-1 afuera).
float world_quemada(const World *w, float x, float z, int *sitio);
// La mancha del sitio (SITE_QUEMADA): sus grietas, sus focos, lo que hay tirado y sus brutos. false si no es una.
bool quemada_armar(const World *w, int sitio, Quemada *out);
// Cuanto quema estar parado en (x, z): 1 sobre una grieta o en un foco, 0 lejos (de a poco en su borde).
float quemada_calor(const Quemada *q, float x, float z);
// La distancia de (x, z) a la grieta mas cercana de la mancha, menos su medio ancho (negativa: adentro).
float quemada_grieta(const Quemada *q, float x, float z);
// Lo que el terreno guarda de una mancha, sin lo demas (la mancha entera pesa, y el terreno vive en la pila de main): lo que
// choca (sus ruinas y sus arboles muertos) y sus senderos (el color del suelo).
#define QUEMADA_TRONCOS 256 // los arboles retorcidos de una mancha, a lo sumo
typedef struct {
    float x, z, yaw;
    uint8_t modelo; // cual de los QUEMADA_ARBOLES
} QuemadaTronco;
typedef struct {
    float x, z, alcance; // el medio de la mancha y hasta donde llega lo quemado
    int ruinas;
    QuemadaRuina ruina[QUEMADA_RUINAS];
    int troncos;
    QuemadaTronco tronco[QUEMADA_TRONCOS];
    int senderos;
    QuemadaSendero sendero[QUEMADA_SENDEROS];
} QuemadaChoques;
void quemada_choques(const Quemada *q, QuemadaChoques *out);

// Que es de un arbol del terreno en las tierras quemadas (src/world/terrain.c), por lo quemado de su lugar (world_quemada)
// y su azar [0, 1): vivo; seco (muerto, sin hojas: casi todos, en lo chamuscado); carbonizado (en el filo de lo negro); o
// ninguno (en lo quemado del todo, desde QUEMADA_SIN_ARBOLES: ahi solo estan los retorcidos de la mancha, QCOSA_ARBOL).
typedef enum { QARBOL_VIVO, QARBOL_SECO, QARBOL_CARBON, QARBOL_NINGUNO } QuemadaArbolTerreno;
QuemadaArbolTerreno quemada_arbol_terreno(float quema, float azar);
// Lo que choca cerca de (x, z) (hasta range m): las cajas de las ruinas y los troncos de los arboles muertos.
int quemada_obstaculos(const QuemadaChoques *c, float x, float z, float range, SweepShape *out, int max);

// Los brutos (en el combate, ENEMY_BRUTE: src/game/quemadas_game.c los pone): rondan hasta QUEMADA_BRUTO_RONDA m de donde
// empiezan y persiguen a quien entra, sin salir nunca de lo quemado del todo (quemada_atar): el que va hacia afuera se
// planta en el borde. Al vencido lo levanta otra vez su rabia a los QUEMADA_BRUTO_VUELVE s, donde empezo a rondar, si el
// jugador esta a mas de QUEMADA_BRUTO_LEJOS m de ahi.
#define QUEMADA_BRUTO_RONDA 80.0f
#define QUEMADA_BRUTO_DENTRO 0.9f
#define QUEMADA_BRUTO_VUELVE 600.0f
#define QUEMADA_BRUTO_LEJOS 60.0f
// El id del inventario del bruto modelo (de 0 a QUEMADA_BRUTO_MODELOS - 1, bruto_modelo): personaje.bruto.*.
const char *quemada_bruto_id(int modelo);
// El arma del bruto modelo (v0.23.0): una de cuerpo a cuerpo de las grandes, a dos manos, que el juego dibuja a
// QUEMADA_BRUTO_ESCALA de su tamaño: la espada larga, el hacha, la maza o la alabarda. No la suelta: la parada no le hace
// nada al bruto.
#define QUEMADA_BRUTO_ESCALA 1.6f
const char *quemada_bruto_arma(int modelo);
// (x, z), atado a la mancha de medio (cx, cz): si cae afuera de lo quemado del todo (world_quemada de menos de
// QUEMADA_BRUTO_DENTRO), el punto mas lejos del medio, hacia (x, z), que sigue adentro.
void quemada_atar(const World *w, float cx, float cz, float *x, float *z);

// La quemadura de las brasas: cada QUEMADA_TICK s sobre una grieta o en un foco (quemada_calor de mas de
// QUEMADA_CALOR_MIN), QUEMADA_DMG de vida por el calor. El jugador nunca muere: si con ese daño su vida bajaria de
// QUEMADA_DESMAYO de la maxima (o ya perdio mucha sangre), se desmaya (y despierta al borde de la mancha). Los de la tribu
// no se desmayan: pueden morir.
#define QUEMADA_TICK 0.7f
#define QUEMADA_DMG 6.0f
#define QUEMADA_CALOR_MIN 0.3f
#define QUEMADA_DESMAYO 0.3f
#define QUEMADA_SANGRE_MIN 0.4f
typedef enum { QUEMA_NADA, QUEMA_DANO, QUEMA_DESMAYO } QuemaEfecto;
// Lo que le hace una quemadura al jugador con esa vida (de hp_max) y esa sangre ([0, 1]); el daño, en *dmg.
QuemaEfecto quemada_quema(float calor, float hp, float hp_max, float blood, float *dmg);

#endif
