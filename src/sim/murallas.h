#ifndef ESTEPA_MURALLAS_H
#define ESTEPA_MURALLAS_H
// Las murallas de piezas (docs/MUNDO.md, «Las murallas»): los muros, los portones, las torres y las escaleras del
// usuario (estructura.muralla.*: tools/modelos/murallas.py los corta de sus mallas y mide de sus GLB lo que se camina,
// src/sim/murallas.inc). La muralla de cada capital se arma una vez (muralla_capital), con las piezas de su region,
// sobre la linea de su muralla (src/sim/army.h: las torres, los tramos, las puertas y sus antemuros): todo de modelos,
// sin voxeles. Esto es solo la lista de piezas, lo que se pisa arriba (el adarve, las escaleras, la terraza de las
// torres) y lo que choca: src/game/city_game.c la dibuja.
//
// Cada pieza es como un modelo: X hacia afuera de la muralla, Z a lo largo y el origen en el centro de su base; su X
// en el mundo es (cos yaw, -sin yaw) y su Z, (sin yaw, cos yaw).

#include <stdbool.h>
#include <stdint.h>

#include "army.h"
#include "sweep.h"
#include "world.h"

typedef enum {
    MURO_EMPALIZADA,       // la estepa y el bosque: las estacas sobre el talud, el tablero adentro
    MURO_EMPALIZADA_CORTA, // la mitad
    MURO_PIEDRA,           // el altiplano y los fiordos
    MURO_PIEDRA_CORTO,
    MURO_ADOBE,            // el desierto
    MURO_ADOBE_CORTO,
    MURO_PUERTA_MADERA,    // el porton de madera y piedra, con su hueco
    MURO_PUERTA_ADOBE,     // el porton de adobe (el desierto)
    MURO_HOJA_MADERA_IZQ,  // las hojas de las puertas, vistas desde afuera
    MURO_HOJA_MADERA_DER,
    MURO_HOJA_ADOBE_IZQ,
    MURO_HOJA_ADOBE_DER,
    MURO_TORRE_ADOBE,      // la torre de adobe (el desierto)
    MURO_ESCALERA,         // la escalera de madera que sube al adarve
    MURO_TORRE_MADERA,     // la torre de madera sobre su zocalo de piedra (la estepa y el bosque)
    MURO_TORRE_PIEDRA,     // la de adobe, de piedra (el altiplano)
    MURO_TORRE_REDONDA,    // la torre redonda de piedra seca de los fiordos, con su puerta (sin hojas)
    MURO_TORREON,          // el torreon redondo de los fiordos, en una torre de su linea (CityLine.keep)
    MURO_TORRE_PUERTA,     // la torre de la puerta de los fiordos: hueca, el paso por su medio (las hojas, las de adobe)
    MURO_TERRAZA,          // la terraza de adobe con su escalera, adentro de los fuertes de la estepa seca
    // Los tramos para las laderas (docs/MODELOS_CIUDADES.md, seccion 6): la escalonada de cada cultura sube un nivel (su
    // base y su adarve suben hacia su +Z: MurallaForma.sube y perfil), con un quiebre a nivel en sus puntas.
    MURO_EMPALIZADA_PENDIENTE,  // la empalizada de ladera: su adarve sube apenas hacia su +Z, donde su muro de piedra es mas alto
    MURO_EMPALIZADA_ESCALONADA, // la empalizada con su adarve en escalera
    MURO_EMPALIZADA_QUIEBRE,    // su descanso: una plataforma de tablas con la empalizada afuera
    MURO_PIEDRA_ESCALONADO,     // el muro de piedra con su adarve en escalera, entre sus parapetos escalonados
    MURO_PIEDRA_QUIEBRE,        // su quiebre: un descanso almenado con su contrafuerte
    MURO_ADOBE_ESCALONADO,      // el muro de adobe con su adarve en escalera
    MURO_ADOBE_QUIEBRE,         // su quiebre: una torrecilla almenada con su paso
    MURALLA_MODULOS
} MurallaModulo;
#define MURALLA_MUESTRAS 17  // el alto de los escalones, de una punta a la otra de la escalera
#define MURALLA_PIEZAS_MAX 128
#define MURALLA_ESCALON 0.6f // m: lo que se sube de un paso (como un tablero: terrain_deck)

// Lo que se mide de cada modulo (src/sim/murallas.inc, generado): en m, desde su origen.
typedef struct {
    const char *id;
    float largo, alto; // a lo largo (Z) y de alto
    float x0, x1;      // lo que ocupa en X: adentro (negativo) y afuera
    float adarve;      // el alto de lo que se camina arriba: el adarve, el tablero, el descanso, la terraza
    float ax0, ax1;    // de donde a donde se camina en X (en la torre, su medio ancho: de ax0 a ax1 en X y en Z)
    float tope;        // lo mas alto de afuera: el parapeto, las estacas, las almenas
    float linea;       // donde va la linea de la muralla, en X (las estacas de la empalizada; en los demas, el medio)
    float hueco;       // los portones: el medio ancho del hueco de la puerta (CITY_GATE_HALF)
    float hueco_alto;  // y su alto; las torres: el de su puerta (las hojas de un porton, mas chicas)
    float hoja_x;      // los portones: el X de sus hojas cerradas; las torres: el de las hojas de su puerta, en su -X
    float cuerpo;      // las torres: el medio lado de su cuerpo a la altura del adarve (hasta donde llegan los muros); las
                       // redondas, su radio
    float perfil[MURALLA_MUESTRAS]; // la escalera: el alto de sus escalones de -Z a +Z (sube hacia -Z); la terraza, lo que
                                    // se pisa por el medio de sus escaleras (en el ancho del hueco), de x0 a x1; las
                                    // escalonadas y la empalizada de ladera, su adarve de -Z a +Z (por el medio de lo que
                                    // se camina)
    float sube;                     // las escalonadas: lo que sube su base de su -Z a su +Z (su adarve sube con ella)
} MurallaForma;

const MurallaForma *muralla_forma(MurallaModulo m);
// El muro de cada region: la empalizada en la estepa y en el bosque, el de adobe en el desierto, el de piedra en las demas.
MurallaModulo muralla_muro(Region r);
// La puerta de cada region: el porton de adobe en el desierto, la torre de la puerta en los fiordos, el de madera en las
// demas.
MurallaModulo muralla_puerta(Region r);
// ¿Es una torre (con su puerta que sube a su terraza)? ¿Un porton o la torre de la puerta (con su hueco y sus hojas)?
bool muralla_es_torre(int modulo);
bool muralla_es_puerta(int modulo);
// ¿Es un muro, con su adarve (los llanos, los cortos, la empalizada de ladera, las escalonadas y los quiebres)?
bool muralla_es_muro(int modulo);

typedef struct {
    uint8_t modulo;   // MurallaModulo
    uint8_t region;   // Region: el kit y su estilo
    uint8_t variante; // en los portones, la puerta (0 a CITY_GATES - 1; MURALLA_PUERTA_ADENTRO y la siguiente: las del recinto de adentro);
                      // en las escaleras, 1: derecha hacia adentro (su -Z contra el muro), 0: a lo largo del muro
    uint8_t roto;     // 0: entera
    float x, y, z;    // el centro de su base en el mundo
    float yaw;
    float largo;      // cuanto se estira a lo largo (Z): 1, como es
    float escala;     // 1; la escalera de la empalizada y las torres de los antemuros, mas chicas
    float arriba;     // las torres: el alto de lo que se pisa arriba (la terraza), sobre su base
    float medio;      // las torres: el medio lado de lo que se pisa arriba (adentro de sus almenas o su parapeto)
    float cae;        // las rotas: cuanto se inclina (rad, alrededor de su Z: hacia afuera o hacia adentro)
    float rampa;      // los muros de un tramo en una ladera: cuanto mas alta queda su punta de +Z que la de -Z, ademas de lo
                      // que sube su forma (se dibuja corrida: cada punto, mas alto cuanto mas hacia su +Z); su base
                      // (y, a su medio) y su adarve siguen esa rampa
    uint8_t espejo;   // 1: dada vuelta a lo largo (lo que en su malla va hacia +Z, hacia -Z): una escalonada que baja
} MurallaPieza;


typedef struct {
    float x, z, r;  // el centro y hasta donde llega
    int sitio;      // el sitio del mundo (un fuerte o una fortaleza derruida), o -1: la de una capital
    CityLine linea; // la de una capital: sobre la que va (src/sim/army.h, city_line_plan)
    int piezas;
    MurallaPieza pieza[MURALLA_PIEZAS_MAX];
} Muralla;

// La muralla de la capital idx (SETTLE_CAPITAL) del mundo, de piezas, al estilo de su cultura (docs/PLAN_CIUDADELAS.md):
// las torres sobre su linea (en los fiordos, una es el torreon), los muros entre ellas, los portones en el medio de los
// tramos de sus puertas (con su antemuro, si lleva), las escaleras de su cultura y, en el desierto, el recinto de
// adentro. false si no es una capital.
#define MURALLA_PUERTA_ADENTRO CITY_GATES // las variantes de los dos portones del recinto de adentro (y la siguiente): siempre
                                          // abiertos
bool muralla_capital(const World *w, int idx, Muralla *out);
// El recinto de un sitio del mundo: el de un fuerte (SITE_FORT), entero, de MURALLA_RECINTO entre sus torres, con su
// porton adelante (su +X) y una escalera atras (los de la estepa seca, con dos terrazas atras, mirando a la puerta); el
// de una fortaleza derruida (SITE_RUINED_FORT), el mismo recinto roto (las grandes) o una torre con un pedazo de muro
// (las chicas): piezas hundidas, inclinadas o caidas; el de una tierra quemada (SITE_QUEMADA), el recinto roto de las
// grandes, que arde en el medio de su mancha. false si el sitio no es uno de esos.
#define MURALLA_RECINTO 22.0f
bool muralla_sitio(const World *w, int site, Muralla *out);

// El alto de lo que se pisa en (x, z) para quien tiene los pies en y (lo que esta a mas de MURALLA_ESCALON arriba de
// sus pies no se pisa: se llega por la escalera o, a la terraza de una torre, por su puerta; a la terraza de adobe, por
// su escalera). -1e9 si nada. piso (o
// NULL): de que es, como terrain_ground_kind: 1, de tablas (la empalizada, la escalera, las torres de troncos); 2, de
// piedra o de adobe.
float muralla_adarve(const Muralla *m, float x, float z, float y, int *piso);

// Lo que choca cerca de (x, z) para quien tiene los pies en y: abajo, los muros, los portones (menos su hueco), las
// torres y los costados de las escaleras; arriba, el parapeto de afuera del adarve y las almenas de las terrazas.
int muralla_obstaculos(const Muralla *m, float x, float z, float y, float range, SweepShape *out, int max);

// La torre cuya puerta (abajo: bajo == true) o trampilla (arriba) esta a menos de r de (x, z) con los pies en y; -1
// si ninguna. Su puerta: al pie, afuera de ella (en su cara de adentro); su trampilla: en el medio de la terraza.
int muralla_torre_cerca(const Muralla *m, float x, float z, float y, float r, bool *bajo);
void muralla_torre_puerta(const Muralla *m, int k, float out[3]);
void muralla_torre_tope(const Muralla *m, int k, float out[3]);

// Un punto del adarve de la pieza k (un muro o un porton) a lo largo (t, de -1 a 1) y en el medio de lo que se camina:
// donde andan los guardias. false si la pieza no tiene adarve.
bool muralla_punto_adarve(const Muralla *m, int k, float t, float out[3]);

// La base y el adarve de la pieza p (un muro o un porton) en su lz (a lo largo, en m desde su medio, hacia su +Z), en el
// mundo: con lo que sube su forma (las escalonadas: hacia su +Z, o hacia su -Z si va espejada) y su rampa. El adarve, -1e9
// si la pieza no tiene.
float muralla_pieza_base(const MurallaPieza *p, float lz);
float muralla_pieza_adarve(const MurallaPieza *p, float lz);

#endif
