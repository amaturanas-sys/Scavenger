// La vegetacion baja (C puro): las matas de pasto, la stipa (el pasto pluma de la estepa), las
// flores, los helechos del bosque, los juncos de las orillas y las hierbas aromaticas de la estepa
// (ajenjo, tomillo y salvia), y en el fondo del mar, sobre el arrecife, el pasto marino y las algas (v0.17.0), que
// src/world/vegetation.c dibuja alrededor del jugador. Las reglas:
//  - donde crecen (flora_cell): por celdas del suelo de 2 m, siempre las mismas para el mismo
//    mundo; cuantas y de que clase segun la region y el agua cerca (flora_density); ni en el agua
//    honda, ni en la tierra pelada y la roca de las cuestas, ni en el lecho de los rios, la playa
//    negra o el frente del glaciar; ni en el campamento (pisoteado), los pueblos con sus campos o
//    junto a las estructuras y los campamentos de otras tribus;
//  - cuanto crecen con la estacion (flora_height): verdes en primavera, altas a comienzos del
//    verano, secas de pie y ocres en otoño, aplastadas en invierno; las flores, en primavera; la
//    stipa echa sus plumas plateadas de fines de la primavera a mediados del verano (flora_plume);
//  - el viento (flora_lean, flora_sway): se inclinan a favor y se mecen en olas que cruzan el
//    pasto; y se apartan al pasar (flora_trample).
#ifndef ESTEPA_FLORA_H
#define ESTEPA_FLORA_H

#include <stdint.h>

#include "world.h"

// Las clases de mata (crecen al final).
typedef enum {
    FLORA_GRASS,  // pasto: tres hojas
    FLORA_STIPA,  // stipa: alta y fina; en verano, plumas plateadas
    FLORA_FLOWER, // flores de la primavera: tulipanes y lirios de la estepa, flores del altiplano
    FLORA_FERN,   // helechos del sotobosque
    FLORA_REED,   // juncos de las orillas de lagos y rios (tambien en el agua baja)
    FLORA_HERB,   // hierbas aromaticas de la estepa (ajenjo, tomillo, salvia): hojas grises y espigas moradas
    FLORA_SEAGRASS, // pasto marino: praderas de cintas verdes en lo bajo del arrecife (v0.17.0)
    FLORA_KELP,     // algas: cintas largas, pardas y oliva, mas hondo en el arrecife (v0.17.0)
    FLORA_KINDS
} FloraKind;

#define FLORA_CELL 2.0f    // m: las celdas del suelo (src/world/terrain.h: CHUNK_SIZE / CHUNK_CELLS)
#define FLORA_PER_CELL 16  // matas como mucho por celda (cuatro por m2)
#define FLORA_CANDIDATE_M2 (FLORA_CELL * FLORA_CELL / (float)FLORA_PER_CELL) // lo que ocupa cada candidato: un cuarto de m2
#define FLORA_CAMP_R 18.0f // el campamento inicial, en el origen: el pasto pisoteado
#define FLORA_TRAMPLE_R 1.1f
// El arrecife (v0.17.0): el fondo del mar junto a la costa, hasta FLORA_REEF_DEPTH m bajo el nivel del mar. El pasto
// marino, de 0,4 a 4,5 m; las algas, de 1,2 m a FLORA_REEF_DEPTH. Mas hondo, nada: el mar hondo no deja ver el fondo.
#define FLORA_REEF_DEPTH 7.0f
// ¿Es del fondo del mar? (el pasto marino y las algas: bajo el agua, no las tapa la nieve y las mece el mar)
#define FLORA_MARINE(kind) ((kind) == FLORA_SEAGRASS || (kind) == FLORA_KELP)

// Lo abierto de un bosque medio (world_forest_open): lo que suponen flora_density, flora_pick y flora_tree_kind.
#define FLORA_OPEN_MEDIO 0.55f
// Matas por m2 de esa clase con los pesos de las regiones k y el agua cerca (near_water [0, 1]: 1
// en la orilla de un lago o un rio, 0 a 2,5 m sobre el agua o lejos; el mar no cuenta). En el bosque, la de un bosque
// medio (FLORA_OPEN_MEDIO).
float flora_density(FloraKind kind, const float k[REGION_COUNT], float near_water);
// La misma, con lo abierto del bosque (open, world_forest_open): en un rodal cerrado (0), helechos y poco pasto a la
// sombra; en un claro (1), pasto, flores y hierbas como en un prado, y pocos helechos.
float flora_density_open(FloraKind kind, const float k[REGION_COUNT], float near_water, float open);
// Cuantos de los lugares de arboles del bosque tienen uno (de 0 a 1) con lo abierto (open) y el grupito de su claro
// (clump, un ruido de 0 a 1): tupido en los rodales; en los claros, arboles sueltos y algun grupito.
float flora_forest_trees(float open, float clump);
// Lo seco de la transicion al desierto (v0.17.0) [0, 1]: desde que el desierto pesa 0,03 hasta que pesa 0,15 (flora_dry),
// lejos del agua (junto a ella, near_water 1, los oasis y los sotos siguen verdes). Ahi no crece nada fresco: el pasto,
// la stipa, las hierbas, las matas y el suelo, secos todo el año; ni flores ni helechos; los arboles, secos o muertos
// (flora_tree_state).
float flora_dry(float desert);
float flora_arid(const float k[REGION_COUNT], float near_water);
// La clase de una mata candidata con su azar r en [0, 1), o -1 si ahi no crece nada (cada
// candidato ocupa FLORA_CANDIDATE_M2: su probabilidad es la densidad por esa superficie; todas
// juntas, como mucho 1). La de un bosque medio; con open, lo abierto del bosque (flora_density_open).
int flora_pick(const float k[REGION_COUNT], float near_water, float r);
int flora_pick_open(const float k[REGION_COUNT], float near_water, float open, float r);

// Una mata sembrada.
typedef struct {
    float x, y, z;               // la base, sobre el facetado del suelo
    float size;                  // su alto respecto del de su clase [0,7 .. 1,3]
    float rnd;                   // su azar [0, 1): el giro, el color y el viento
    float patch;                 // las manchas de nieve del suelo de su celda (como src/world/terrain.c)
    unsigned char kind;          // FloraKind
    unsigned char forest, high, fjord, desert; // los pesos de region (0..255), para el color
    unsigned char arid;          // lo seco de la transicion al desierto (flora_arid, 0..255): secas todo el año
    unsigned char quemada;       // lo carbonizado de las tierras quemadas (0..255: world_quemada, de QUEMADA_SECO a 1)
} FloraTuft;

// Las matas de la celda (gx, gz): de (gx, gz) * FLORA_CELL a la siguiente; seed: la del terreno.
// Siempre las mismas para el mismo mundo. Devuelve cuantas (hasta FLORA_PER_CELL).
int flora_cell(const World *w, uint32_t seed, int gx, int gz, FloraTuft *out);

// El alto (m) de una mata de esa clase en ese momento del año (year [0, 1): 0, el comienzo de la
// primavera; greenness y autumn del clima, src/sim/climate.h): crece en primavera, llega a lo mas
// alto a comienzos del verano, se seca de pie y el invierno la aplasta (los juncos secos quedan de
// pie). Las flores, solo en primavera (si no, 0).
float flora_height(FloraKind kind, float year, float greenness, float autumn);
// Las plumas de la stipa [0, 1]: de fines de la primavera a mediados del verano. Las hierbas
// aromaticas florecen al mismo tiempo (sus espigas moradas).
float flora_plume(float year);

// Los arboles del mundo (los modelos de voxeles del inventario: src/world/trees.c; donde va cada uno, src/world/terrain.c).
typedef enum {
    TREE_PINE,   // mapa.vegetacion.pino: el del bosque, el altiplano y la costa; alguno suelto en la estepa
    TREE_WILLOW, // mapa.vegetacion.sauce: junto a los lagos y los rios, sobre todo en el bosque y la costa
    TREE_MAPLE,  // mapa.vegetacion.arce: en el bosque, menos que el pino
    TREE_KINDS
} TreeKind;
// La clase de un arbol con los pesos de las regiones k, el agua cerca (near_water [0, 1]: 1 junto a un lago o un
// rio; el mar no cuenta) y su azar r en [0, 1).
TreeKind flora_tree_kind(const float k[REGION_COUNT], float near_water, float r);
// La misma con lo abierto del bosque (open, world_forest_open): los rodales, de pinos casi todos; los arces, en los
// claros y sus bordes. Con FLORA_OPEN_MEDIO, como flora_tree_kind.
TreeKind flora_tree_kind_open(const float k[REGION_COUNT], float near_water, float open, float r);
// Como estan los arboles con el aspecto del paisaje (greenness, autumn y snow_cover del clima, src/sim/climate.h):
// en verano (y desde que brota la primavera), como en su modelo; en otoño, el arce rojo (y suelta sus hojas:
// src/game/fx_game.c); pelado el arce cuando caen las hojas y hasta que reverdece; con nieve, el pino y el sauce
// nevados (el arce, pelado). El sauce es perenne como el pino (v0.15.1): no cambia en otoño (src/world/trees.c).
// TREES_DRY y TREES_DEAD (v0.17.0): los de la transicion al desierto, todo el año (flora_tree_state).
typedef enum { TREES_SUMMER, TREES_AUTUMN, TREES_BARE, TREES_SNOW, TREES_DRY, TREES_DEAD, TREES_SEASONS } TreeSeason;
TreeSeason flora_tree_season(float greenness, float autumn, float snow_cover);
// Como esta un arbol con lo seco de su lugar (flora_arid) y su azar r en [0, 1): verde (TREES_SUMMER: el de la estacion),
// seco (TREES_DRY: la hoja parda y rala) o muerto (TREES_DEAD: el tronco y las ramas). Donde todo es seco, ninguno verde.
TreeSeason flora_tree_state(float arid, float r);

// El viento (wind [0, 1] del clima): cuanto se inclina la punta a favor (m por m de alto) y cuanto
// se mece alrededor en el instante t (phase: la de la mata; las olas cruzan el pasto si la fase
// avanza con la posicion a favor del viento).
float flora_lean(float wind);
float flora_sway(float t, float wind, float phase);
// Cuanto se aparta una mata de quien pasa a d m (1 encima, 0 desde FLORA_TRAMPLE_R).
float flora_trample(float d);

#endif
