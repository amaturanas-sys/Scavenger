// Los pelajes: los animales del mismo modelo con colores distintos (docs/PLAN_BIBLIOTECAS_Y_MONTURA.md, fase 2). La
// oveja tiene cinco colores de vellón, y la liebre es parda en verano y blanca con nieve.
//
// Cada cara del modelo lleva su capa (el vellón, la cara, las patas...) en el alfa del color de sus vértices: 254 es la
// capa 0, 253 la 1, y así; 255, ninguna. El shader de modelos pinta cada capa con el pelaje del animal: multiplica el
// color de la cara por el del pelaje sobre el de base (src/world/model_light.h).
//
// El primer pelaje de cada especie es la base: con él hornea el modelo tools/modelos/rigs.py, que lee la tabla de
// src/sim/coats.c. Si la base cambia, hay que volver a armar el modelo.
#ifndef ESTEPA_COATS_H
#define ESTEPA_COATS_H

#include <stdbool.h>

#define COAT_LAYERS 6

// Las capas de la oveja y las de la liebre (el índice en Coat.rgb).
enum { COAT_SHEEP_FLEECE, COAT_SHEEP_FACE, COAT_SHEEP_CHEEKS, COAT_SHEEP_LEGS, COAT_SHEEP_HORNS };
enum { COAT_HARE_BACK, COAT_HARE_SIDES, COAT_HARE_BELLY, COAT_HARE_EARS, COAT_HARE_EAR_TIPS, COAT_HARE_FACE };

typedef struct {
    int species;               // Species (src/sim/animals.h)
    const char *name;          // para el registro y las pruebas
    int weight;                // cuánto sale entre los de su estación
    bool winter;               // el de la nieve (las especies que cambian con la estación)
    unsigned rgb[COAT_LAYERS]; // el color de cada capa, 0xRRGGBB
} Coat;

// El pelaje de base de la especie (el del modelo), o NULL si no tiene pelajes.
const Coat *coat_base(int species);
// El pelaje de un animal, por su hueco en ga->animals: siempre el mismo. Si la especie cambia con la estación, el de la
// nieve (snowy) o el otro. NULL si la especie no tiene pelajes.
const Coat *coat_pick(int species, int slot, bool snowy);
// Si hay nieve donde está el animal: en el llano (snow_cover, de 0 a 1) o en las cumbres (height sobre snowline - 30 m,
// como el hábitat del frío en src/game/fauna_game.c).
bool coat_snowy(float snow_cover, float height, float snowline);

#endif
