#include "sim/coats.h"

#include <stddef.h>

#include "sim/animals.h"

// Los colores salen de las fotos que pasó el usuario el 28/11 (no están en el repo: tienen derechos de autor). Una fila
// por línea y en este formato: tools/modelos/rigs.py la lee. La primera de cada especie es la base del modelo.
// clang-format off
static const Coat COATS[] = {
    // La oveja: vellón, cara, mejillas, patas, cuernos (y otra vez el vellón). Más cremas que negras.
    { SPECIES_SHEEP, "crema", 4, false, { 0xd6ac86, 0xd8b9a5, 0xd8b9a5, 0xb7845e, 0xd5a17b, 0xd6ac86 } },
    { SPECIES_SHEEP, "crema_clara", 3, false, { 0xd3baae, 0xe2ccbb, 0xe2ccbb, 0xa28c69, 0xd5a17b, 0xd3baae } },
    { SPECIES_SHEEP, "gris", 2, false, { 0xb9aaa0, 0xbfb2a9, 0xbfb2a9, 0x907053, 0xe2d3bd, 0xb9aaa0 } },
    { SPECIES_SHEEP, "parda", 2, false, { 0x9d572f, 0xa79690, 0x8b583a, 0x38180a, 0xd5a17b, 0x9d572f } },
    { SPECIES_SHEEP, "negra", 2, false, { 0x1a1310, 0x2a2427, 0x2a2427, 0x060403, 0x8a7560, 0x1a1310 } },
    // La liebre: lomo, costados, vientre y patas, orejas, puntas de las orejas, cara.
    { SPECIES_HARE, "verano", 1, false, { 0x9a8362, 0xebc5a0, 0xd8d7d1, 0x74614c, 0x494a49, 0x77644c } },
    { SPECIES_HARE, "invierno", 1, true, { 0xdbdbdc, 0xdbdbdc, 0xb8b0a4, 0xdbdbdc, 0x686365, 0xc5c3c4 } },
};
// clang-format on
#define COAT_COUNT ((int)(sizeof(COATS) / sizeof(COATS[0])))

const Coat *coat_base(int species) {
    for (int k = 0; k < COAT_COUNT; k++)
        if (COATS[k].species == species) return &COATS[k];
    return NULL;
}

const Coat *coat_pick(int species, int slot, bool snowy) {
    bool seasonal = false;
    int total = 0;
    for (int k = 0; k < COAT_COUNT; k++) seasonal |= COATS[k].species == species && COATS[k].winter;
    for (int k = 0; k < COAT_COUNT; k++)
        if (COATS[k].species == species && (!seasonal || COATS[k].winter == snowy)) total += COATS[k].weight;
    if (total <= 0) return NULL;
    // Un hash del hueco (no el de la variante del modelo, src/game/fauna_game.c: animal_item): independientes. Mezclado
    // (el final de murmur3): con solo multiplicar, los huecos seguidos de un rebaño repetian pelaje de a pares.
    unsigned h = (unsigned)slot * 2246822519u + 374761393u;
    h ^= h >> 16, h *= 0x7feb352du, h ^= h >> 15, h *= 0x846ca68bu, h ^= h >> 16;
    int pick = (int)(h % (unsigned)total);
    for (int k = 0; k < COAT_COUNT; k++) {
        if (COATS[k].species != species || (seasonal && COATS[k].winter != snowy)) continue;
        if ((pick -= COATS[k].weight) < 0) return &COATS[k];
    }
    return NULL;
}

bool coat_snowy(float snow_cover, float height, float snowline) { return snow_cover >= 0.4f || height > snowline - 30.0f; }
