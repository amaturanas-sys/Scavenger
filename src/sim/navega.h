// Los botes y la gente que navega (C puro): en el mar, el canal y los lagos, una nave en cada
// embarcadero de la costa y pescadores que salen al arrecife.
//
//  - Un amarre por embarcadero: los sitios SITE_HARBOR de la costa (navega_amarres_sitio) y los
//    muelles del decorado (src/world/terrain.c, terrain_piers). La nave (navega_nave) queda flotando
//    con el casco entero en el agua: al costado del muelle, atravesada frente a su punta o mas alla;
//    en un puerto, frente al embarcadero. Si no cabe entera, como antes: el medio en el agua.
//  - En la nave van sus remeros, en dos filas (los asientos de NaveForma), y el pescador al timon.
//  - El destino del pescador: en el mar, el arrecife mas cercano frente al amarre (fondo entre
//    0,5 m y FLORA_REEF_DEPTH m); en el lago y el canal, lo hondo de su agua. El camino es por
//    agua: el bote no cruza la tierra.
//  - La jornada: de dia sale en el bote, pesca y vuelve; al anochecer queda en el muelle con el
//    bote amarrado. Todo sale de la semilla, la hora del dia (clock.h) y el reloj de la animacion.
//  - El hielo (v0.18.10): con el agua del amarre helada, la nave queda varada y abandonada (navega_varar).
// Logica pura, sin raylib; se prueba en tests/test_main.c.
#ifndef ESTEPA_NAVEGA_H
#define ESTEPA_NAVEGA_H

#include <stdbool.h>
#include <stdint.h>

#include "hazards.h"
#include "world.h"

#define NAVEGA_PUESTOS_MAX 64
#define NAVEGA_PROF_MIN 0.25f // m de agua para que flote el bote
#define NAVEGA_SALIDA 0.06f   // fraccion de la luz del dia: deja el muelle
#define NAVEGA_VIAJE 0.14f    // fraccion de la luz del dia: lo que tarda en llegar o volver
#define NAVEGA_LLEGADA 0.94f  // fraccion de la luz del dia: amarra de nuevo
#define NAVEGA_MUELLE_PUNTA 7.13f // m de la punta de tierra a la del muelle (seed_pier: el tramo del fin, a 5,35 m)
#define NAVEGA_MUELLE_LADO 1.55f  // m del eje del muelle a su costado (decor_deck)
#define NAVE_ASIENTOS_MAX 16
#define NAVEGA_HIELO ICE_WALKABLE // el hielo del amarre con el que la nave queda varada (navega_varar)
#define NAVEGA_VARADA_SUBE 0.12f  // m que el hielo levanta la quilla de una nave varada

// Las naves (vehiculo.agua.nave_*, del PR #207): la de escudos en los puertos de los pueblos (SITE_HARBOR), la larga
// en los muelles del mar y la de carga en los de los lagos y el canal. Crece al final.
typedef enum { NAVE_LARGA, NAVE_CARGA, NAVE_ESCUDOS, NAVE_COUNT } NaveTipo;

// La forma de una nave, medida de su GLB (tools/modelos/naves.py escribe src/sim/naves.inc): en m desde el centro de
// su base (la quilla), x hacia la proa, y arriba y z hacia estribor (la derecha de quien mira a la proa).
typedef struct {
    const char *id;                      // el del inventario
    float largo, manga, calado;          // el calado: el agua, a esa altura sobre la base
    int asientos;                        // los de los remeros, desde la proa y de a pares (estribor y babor)
    float asiento[NAVE_ASIENTOS_MAX][3]; // x, el alto del banco y z
    float timon[3];                      // el banco del timonel, en la popa
} NaveForma;

// La forma de la nave t; NULL fuera de rango.
const NaveForma *navega_forma(NaveTipo t);

// Un embarcadero: la punta de tierra del muelle (site < 0) o el centro del sitio SITE_HARBOR
// (site >= 0), hacia donde queda el agua (ux, uz), y el agua que lo baña.
typedef struct {
    float x, z;
    float ux, uz;
    WaterKind agua;
    int site;
} NavegaAmarre;

// Un puesto con su amarre y su destino ya resueltos (se calcula una vez por mundo).
typedef struct {
    NavegaAmarre amarre;
    float bote_x, bote_z, bote_y, bote_yaw; // el bote amarrado (su centro, la proa hacia bote_yaw) y la altura del agua
    float dest_x, dest_z;                   // donde pesca (el arrecife o lo hondo)
    float muelle_x, muelle_z, muelle_y, muelle_yaw; // donde espera el pescador, en el muelle
    bool arrecife; // su destino es el arrecife del mar (fondo hasta FLORA_REEF_DEPTH)
    bool valido;
    uint32_t seed;
    NaveTipo nave;
    bool entera; // el casco entero en el agua (si no, solo el medio)
} NavegaPuesto;

// Lo que se ve de un puesto en un momento dado.
// El pescador, en el bote: hombre_x y hombre_z, el centro del bote, y hombre_y, un poco por debajo de la linea del agua;
// quien lo dibuja lo sienta en el banco del timonel (NaveForma.timon).
typedef struct {
    bool valido;
    float bote_x, bote_z, bote_y, bote_yaw;     // el bote (flotando o amarrado): su centro, y bote_y, su base (la quilla)
    float hombre_x, hombre_z, hombre_y, hombre_yaw; // el pescador (en el bote o en el muelle)
    bool en_bote;  // el pescador va en el bote (si no, espera en el muelle)
    bool remando;  // rema: el bote va de camino
    bool pescando; // en el destino, con la cana
    bool arrecife; // su destino es el arrecife
    NaveTipo nave;
    bool varada;   // el hielo la dejo varada en su amarre, sin nadie (navega_varar)
    float escora;  // varada: lo que se ladea (rad; hacia estribor si es positivo)
    float cabeceo; // varada: lo que sube la proa (rad)
} NavegaEstado;

// La nave de un amarre: la de escudos en un puerto (SITE_HARBOR), la larga en un muelle del mar y la de carga en los
// de los lagos y el canal.
NaveTipo navega_nave(const NavegaAmarre *a);

// Los amarres de los embarcaderos de la costa: un sitio SITE_HARBOR, un amarre. Devuelve cuantos
// (hasta max).
int navega_amarres_sitio(const World *w, NavegaAmarre *out, int max);

// Resuelve el amarre y el destino de `a` en el mundo `w`. false si no hay agua donde amarrar el
// bote (no se dibuja).
bool navega_puesto(const World *w, const NavegaAmarre *a, uint32_t seed, NavegaPuesto *out);

// El estado a la hora `world_time` (segundos de juego desde el amanecer, clock.h): de dia el
// pescador sale en el bote a pescar y vuelve; de noche (o con el agua helada: no se hiela aca, el
// hielo no lo frena) queda en el muelle. `time` es el reloj de la animacion (el vaiven del bote).
void navega_estado(const World *w, const NavegaPuesto *p, float world_time, float time, NavegaEstado *out);

// Cuando el hielo ocupa la costa, el lago, el rio o el canal: con el agua del amarre helada (hielo, el de la estacion
// en (bote_x, bote_z), como terrain_ice: desde NAVEGA_HIELO, el que aguanta), la nave de e queda varada en su amarre a
// cualquier hora, encallada en el hielo (la quilla NAVEGA_VARADA_SUBE m mas arriba, sin vaiven), torcida, ladeada a un
// costado y con la proa algo levantada (cada una a su manera, de su semilla), y abandonada: ni los remeros ni el
// pescador, que tampoco espera en el muelle. Con menos hielo (o e sin nave), e queda como estaba: la jornada de
// siempre.
void navega_varar(const NavegaPuesto *p, float hielo, NavegaEstado *e);

#endif
