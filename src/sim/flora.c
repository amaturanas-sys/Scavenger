#include "sim/flora.h"

#include <math.h>
#include <string.h>

#include "sim/city.h"
#include "sim/noise.h"
#include "sim/quemadas.h"

static float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

static float smooth(float a, float b, float x) {
    float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

static uint32_t hash3(int x, int z, uint32_t s) {
    uint32_t h = (uint32_t)x * 0x8DA6B343u ^ (uint32_t)z * 0xD8163841u ^ s * 0xCB1AB31Fu;
    h ^= h >> 13;
    h *= 0x5BD1E995u;
    h ^= h >> 15;
    return h;
}

// ---------------------------------------------------------------- donde crecen
float flora_dry(float desert) { return smooth(0.03f, 0.15f, desert); }
float flora_arid(const float k[REGION_COUNT], float near_water) { return flora_dry(k[REGION_DESERT]) * (1.0f - clamp01(near_water)); }

float flora_density(FloraKind kind, const float k[REGION_COUNT], float near_water) {
    return flora_density_open(kind, k, near_water, FLORA_OPEN_MEDIO);
}

float flora_density_open(FloraKind kind, const float k[REGION_COUNT], float near_water, float open) {
    float nw = clamp01(near_water), fresh = 1.0f - flora_arid(k, nw), op = clamp01(open); // lo fresco no crece en la transicion al desierto
    switch (kind) {
    case FLORA_GRASS: // en el desierto, solo junto al agua (los oasis); en el bosque, poco a la sombra y un prado en los claros
        return k[REGION_STEPPE] * 1.75f + k[REGION_FOREST] * (0.55f + 1.05f * op) + k[REGION_HIGHLAND] * 0.6f + k[REGION_FJORD] * 0.7f +
               k[REGION_DESERT] * (0.024f + 0.56f * nw);
    case FLORA_STIPA: // la estepa seca: lejos del agua
        return (k[REGION_STEPPE] * 0.95f + k[REGION_HIGHLAND] * 0.08f + k[REGION_DESERT] * 0.04f) * (1.0f - 0.7f * nw);
    case FLORA_FLOWER:
        return (k[REGION_STEPPE] * 0.22f + k[REGION_HIGHLAND] * 0.08f + k[REGION_FOREST] * (0.04f + 0.26f * op) + k[REGION_FJORD] * 0.04f) * fresh;
    case FLORA_FERN: // el sotobosque: bajo los rodales; en los claros, pocos
        return (k[REGION_FOREST] * (0.5f - 0.42f * op) + k[REGION_FJORD] * 0.14f) * fresh;
    case FLORA_REED: // las orillas (en la estepa, tan juntos que no queda suelo pelado)
        return nw * nw *
               (k[REGION_STEPPE] * 1.6f + k[REGION_FOREST] * 0.7f + k[REGION_HIGHLAND] * 0.24f + k[REGION_FJORD] * 0.4f +
                k[REGION_DESERT] * 0.9f);
    case FLORA_HERB: // el ajenjo, el tomillo y la salvia de la estepa seca (en la orilla, menos)
        return (k[REGION_STEPPE] * 0.45f + k[REGION_HIGHLAND] * 0.1f + k[REGION_FOREST] * (0.03f + 0.1f * op) + k[REGION_DESERT] * 0.03f) *
               (1.0f - 0.5f * nw);
    default: return 0.0f;
    }
}

float flora_forest_trees(float open, float clump) {
    float op = clamp01(open);
    return (1.0f - op) * 0.96f + op * (0.05f + 0.6f * smooth(0.6f, 0.8f, clump));
}

int flora_pick(const float k[REGION_COUNT], float near_water, float r) { return flora_pick_open(k, near_water, FLORA_OPEN_MEDIO, r); }

int flora_pick_open(const float k[REGION_COUNT], float near_water, float open, float r) {
    float d[FLORA_KINDS], total = 0.0f;
    for (int i = 0; i < FLORA_KINDS; i++) total += d[i] = flora_density_open((FloraKind)i, k, near_water, open) * FLORA_CANDIDATE_M2;
    float scale = total > 1.0f ? 1.0f / total : 1.0f; // como mucho una mata por candidato
    for (int i = 0; i < FLORA_KINDS; i++) {
        r -= d[i] * scale;
        if (r < 0.0f) return i;
    }
    return -1;
}

// Lejos de los campamentos de otras tribus, de las estructuras y de los pueblos con sus campos.
static bool cleared(const World *w, float x, float z) {
    float dist;
    int si = world_nearest_settlement(w, x, z, &dist);
    if (si >= 0 && dist < (w->settlements[si].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 : VILLAGE_FIELDS_R1) + 4.0f) return true;
    for (int i = 0; i < w->tribe_count; i++) {
        float dx = x - w->tribes[i].x, dz = z - w->tribes[i].z;
        if (dx * dx + dz * dz < 20.0f * 20.0f) return true;
    }
    for (int i = 0; i < w->site_count; i++) {
        float dx = x - w->sites[i].x, dz = z - w->sites[i].z;
        if (dx * dx + dz * dz < 10.0f * 10.0f) return true;
    }
    return false;
}

// La base de una mata sobre el facetado del suelo (src/world/terrain.c: de (x1, z0) a (x0, z1)), en (u, v) de su celda.
static float facet_y(const float h[4], float u, float v) {
    return u + v > 1.0f ? h[3] + (1.0f - u) * (h[2] - h[3]) + (1.0f - v) * (h[1] - h[3]) : h[0] + u * (h[1] - h[0]) + v * (h[2] - h[0]);
}

// El fondo del mar sobre el arrecife (v0.17.0): praderas de pasto marino en lo bajo y bosques de algas mas hondo, en
// manchas de decenas de metros; el pasto, en la arena (no en la roca de las cuestas); mas alla del arrecife, nada.
static int reef_cell(uint32_t seed, int gx, int gz, const float h[4], const float k[REGION_COUNT], FloraTuft *out) {
    const float c = FLORA_CELL, x0 = (float)gx * c, z0 = (float)gz * c, mx = x0 + c * 0.5f, mz = z0 + c * 0.5f;
    float meadow = smooth(0.42f, 0.6f, 0.5f + 0.5f * fbm2d(mx * 0.035f, mz * 0.035f, seed + 917u, 2));
    float forest = smooth(0.45f, 0.62f, 0.5f + 0.5f * fbm2d(mx * 0.05f + 31.0f, mz * 0.05f, seed + 4211u, 2));
    if (meadow <= 0.0f && forest <= 0.0f) return 0;
    float ya = c / sqrtf(c * c + (h[1] - h[0]) * (h[1] - h[0]) + (h[2] - h[0]) * (h[2] - h[0]));
    float yb = c / sqrtf(c * c + (h[3] - h[2]) * (h[3] - h[2]) + (h[3] - h[1]) * (h[3] - h[1]));
    int n = 0;
    for (int i = 0; i < FLORA_PER_CELL; i++) {
        uint32_t hs = hash3(gx * FLORA_PER_CELL + i, gz, seed ^ 0x5EA6A55u);
        float u = 0.04f + 0.92f * (float)(hs & 0xFFu) / 255.0f, v = 0.04f + 0.92f * (float)((hs >> 8) & 0xFFu) / 255.0f;
        float r = (float)(hs >> 16) / 65536.0f, y = facet_y(h, u, v), depth = SEA_LEVEL - y;
        float sand = 1.0f - (u + v > 1.0f ? yb : ya) > 0.45f ? 0.15f : 1.0f; // en la roca, poco pasto
        float pg = 2.4f * FLORA_CANDIDATE_M2 * meadow * sand * smooth(0.4f, 0.8f, depth) * (1.0f - smooth(3.5f, 4.5f, depth));
        float pk = 0.6f * FLORA_CANDIDATE_M2 * forest * smooth(1.2f, 2.0f, depth) * (1.0f - smooth(FLORA_REEF_DEPTH - 1.5f, FLORA_REEF_DEPTH, depth));
        int kind = r < pg ? FLORA_SEAGRASS : r < pg + pk ? FLORA_KELP : -1;
        if (kind < 0) continue;
        uint32_t h2 = hash3(gz, gx * FLORA_PER_CELL + i, seed ^ 0x5EED5u);
        FloraTuft *t = &out[n++];
        memset(t, 0, sizeof(*t)); // tambien el relleno: dos siembras de la misma celda son identicas byte a byte
        t->x = x0 + u * c, t->y = y, t->z = z0 + v * c;
        t->size = 0.7f + 0.6f * (float)(h2 & 0xFFu) / 255.0f;
        t->rnd = (float)(h2 >> 16) / 65536.0f;
        t->patch = 0.5f;
        t->kind = (unsigned char)kind;
        t->forest = (unsigned char)(k[REGION_FOREST] * 255.0f + 0.5f), t->high = (unsigned char)(k[REGION_HIGHLAND] * 255.0f + 0.5f);
        t->fjord = (unsigned char)(k[REGION_FJORD] * 255.0f + 0.5f), t->desert = (unsigned char)(k[REGION_DESERT] * 255.0f + 0.5f);
    }
    return n;
}

int flora_cell(const World *w, uint32_t seed, int gx, int gz, FloraTuft *out) {
    const float c = FLORA_CELL, x0 = (float)gx * c, z0 = (float)gz * c, mx = x0 + c * 0.5f, mz = z0 + c * 0.5f;
    float r_camp = sqrtf(mx * mx + mz * mz);
    if (r_camp < FLORA_CAMP_R) return 0;
    float edge = world_edge_distance(w, mx, mz);
    if (edge < 20.0f || cleared(w, mx, mz)) return 0;
    float quema = world_quemada(w, mx, mz, NULL); // las tierras quemadas (src/sim/quemadas.h): ni pasto ni flores
    if (quema > 0.97f) return 0;
    float k[REGION_COUNT];
    world_region_weights_soft(w, mx, mz, k); // las transiciones de lo que se ve
    if (k[REGION_HIGHLAND] > 0.5f && edge < 150.0f) return 0;     // el muro de hielo del altiplano
    if (world_glacier_reach(w, mx, mz) <= 1.0f) return 0;         // la morrena: el glaciar la cubre en invierno
    if (world_river_bank(w, mx, mz, NULL) > 0.45f) return 0;      // el lecho de cantos que el rio lava
    // El suelo es un facetado de dos triangulos por celda (src/world/terrain.c: de (x1, z0) a
    // (x0, z1)): la base de cada mata, sobre el triangulo que la tiene.
    float h00 = world_height(w, x0, z0), h10 = world_height(w, x0 + c, z0);
    float h01 = world_height(w, x0, z0 + c), h11 = world_height(w, x0 + c, z0 + c);
    WaterKind wk;
    float wl = world_water(w, mx, mz, 0.0f, &wk), avg = (h00 + h10 + h01 + h11) * 0.25f;
    if (wk == WATER_SEA && avg < wl + 1.0f) return reef_cell(seed, gx, gz, (const float[4]){ h00, h10, h01, h11 }, k, out); // el fondo del mar
    if (k[REGION_FJORD] > 0.5f && avg < SEA_LEVEL + 4.0f) return 0; // la playa negra
    float clay = k[REGION_DESERT] > 0.3f ? 0.4f * k[REGION_DESERT] * world_desert_clay(w, mx, mz) : 0.0f;
    bool lake = wl > -1e8f && wk != WATER_SEA;
    // La tierra pelada y la roca de las cuestas (como el suelo: 1 - la normal hacia arriba).
    float steep = 0.45f + 0.15f * k[REGION_HIGHLAND];
    float ya = c / sqrtf(c * c + (h10 - h00) * (h10 - h00) + (h01 - h00) * (h01 - h00));
    float yb = c / sqrtf(c * c + (h11 - h01) * (h11 - h01) + (h11 - h10) * (h11 - h10));
    bool bare_a = 1.0f - ya > steep, bare_b = 1.0f - yb > steep;
    if (bare_a && bare_b) return 0;
    float patch = 0.5f + 0.5f * fbm2d(mx * 0.08f, mz * 0.08f, seed + 303u, 2);
    float open = k[REGION_FOREST] > 0.02f ? world_forest_open(w, mx, mz) : 0.0f; // los claros del bosque
    // Los senderos del bosque: si alguno pasa por la celda (a menos de su media diagonal mas su ancho), cada mata se mira.
    bool sendero = k[REGION_FOREST] > 0.02f && world_trail_dist(w, mx, mz) < 2.8f;
    float trodden = smooth(FLORA_CAMP_R, FLORA_CAMP_R + 8.0f, r_camp); // al borde del campamento, menos
    int n = 0;
    for (int i = 0; i < FLORA_PER_CELL; i++) {
        uint32_t h = hash3(gx * FLORA_PER_CELL + i, gz, seed ^ 0xF10A5u);
        float u = 0.04f + 0.92f * (float)(h & 0xFFu) / 255.0f, v = 0.04f + 0.92f * (float)((h >> 8) & 0xFFu) / 255.0f;
        float r = (float)(h >> 16) / 65536.0f;
        bool tri_b = u + v > 1.0f;
        if (tri_b ? bare_b : bare_a) continue;
        float y = tri_b ? h11 + (1.0f - u) * (h01 - h11) + (1.0f - v) * (h10 - h11) : h00 + u * (h10 - h00) + v * (h01 - h00);
        float above = lake ? y - wl : 99.0f;
        if (above < -0.5f) continue; // el agua honda
        if (sendero && k[REGION_FOREST] * world_trail(w, x0 + u * c, z0 + v * c) > 0.3f) continue; // la tierra pisada
        // Las tierras quemadas (src/sim/quemadas.h): en lo chamuscado, algo mas ralo; en lo negro, casi nada.
        float seco = fminf(quema / QUEMADA_SECO, 1.0f), negro = clamp01((quema - QUEMADA_SECO) / (0.97f - QUEMADA_SECO));
        if (quema > 0.0f && (float)(hash3(gx * FLORA_PER_CELL + i, gz, seed ^ 0xB0E5Au) & 0xFFFFu) / 65536.0f < 0.25f * seco + 0.75f * negro) continue;
        if (trodden < 1.0f) r /= fmaxf(trodden, 0.001f);
        bool marsh = y < SEA_LEVEL; // bajo el nivel del mar, aunque el relieve lo deje seco: pantano (v0.17.0)
        float nw = marsh ? 1.0f : lake ? clamp01(1.0f - above / 2.5f) : 0.0f, arid = fmaxf(flora_arid(k, nw), seco); // lo chamuscado, seco
        int kind = flora_pick_open(k, fmaxf(nw, clay), open, r); // la arcilla del desierto: algo de hierba seca
        if (kind < 0 || ((above < 0.0f || marsh) && kind != FLORA_REED)) continue; // en el agua baja y bajo el nivel del mar, solo juncos
        // Lo fresco, no en lo seco (la arcilla, que cuenta como agua para la hierba seca, no lo trae de vuelta).
        if ((kind == FLORA_FLOWER || kind == FLORA_FERN) && (float)(hash3(gz, gx * FLORA_PER_CELL + i, seed ^ 0xA21Du) & 0xFFFFu) / 65536.0f < arid) continue;
        uint32_t h2 = hash3(gz, gx * FLORA_PER_CELL + i, seed ^ 0x5EED5u);
        FloraTuft *t = &out[n++];
        memset(t, 0, sizeof(*t)); // tambien el relleno: dos siembras de la misma celda son identicas byte a byte
        t->x = x0 + u * c, t->y = y, t->z = z0 + v * c;
        t->size = 0.7f + 0.6f * (float)(h2 & 0xFFu) / 255.0f;
        t->rnd = (float)(h2 >> 16) / 65536.0f;
        t->patch = patch;
        t->kind = (unsigned char)kind;
        // En un claro, el pasto del prado (no el del sotobosque): pesa menos el bosque en su color.
        t->forest = (unsigned char)(k[REGION_FOREST] * (1.0f - 0.8f * open) * 255.0f + 0.5f), t->high = (unsigned char)(k[REGION_HIGHLAND] * 255.0f + 0.5f);
        t->fjord = (unsigned char)(k[REGION_FJORD] * 255.0f + 0.5f), t->desert = (unsigned char)(k[REGION_DESERT] * 255.0f + 0.5f);
        t->arid = (unsigned char)(arid * 255.0f + 0.5f);
        t->quemada = (unsigned char)(clamp01((quema - QUEMADA_SECO) / (1.0f - QUEMADA_SECO)) * 255.0f + 0.5f);
    }
    return n;
}

// ---------------------------------------------------------------- los arboles
TreeKind flora_tree_kind(const float k[REGION_COUNT], float near_water, float r) {
    return flora_tree_kind_open(k, near_water, FLORA_OPEN_MEDIO, r);
}

TreeKind flora_tree_kind_open(const float k[REGION_COUNT], float near_water, float open, float r) {
    float nw = clamp01(near_water);
    // Los sauces: junto al agua dulce, mas en el bosque y la costa que en la estepa, el desierto y el altiplano.
    float willow = nw * (0.8f * (k[REGION_FOREST] + k[REGION_FJORD]) + 0.6f * (k[REGION_STEPPE] + k[REGION_DESERT]) + 0.3f * k[REGION_HIGHLAND]);
    willow = fminf(willow, 0.85f);
    // En el bosque, de 1 de 10 en los rodales a casi la mitad en los claros (3 de 10 en el medio; en damero: la mitad).
    float maple = (0.12f + 0.33f * clamp01(open)) * k[REGION_FOREST] * (1.0f - willow);
    if (r < willow) return TREE_WILLOW;
    if (r < willow + maple) return TREE_MAPLE;
    return TREE_PINE;
}

TreeSeason flora_tree_state(float arid, float r) {
    if (r >= arid) return TREES_SUMMER;
    return r < 0.45f * arid ? TREES_DEAD : TREES_DRY; // casi la mitad, muertos
}

TreeSeason flora_tree_season(float greenness, float autumn, float snow_cover) {
    if (snow_cover > 0.35f) return TREES_SNOW;
    if (autumn > 0.5f) return TREES_AUTUMN;
    if (greenness < 0.12f) return TREES_BARE; // las hojas cayeron (o todavia no brotan)
    return TREES_SUMMER;
}

// ---------------------------------------------------------------- la estacion
static const float FULL_HEIGHT[FLORA_KINDS] = { 0.5f, 0.85f, 0.32f, 0.65f, 1.6f, 0.4f, 0.55f, 2.6f };

float flora_height(FloraKind kind, float year, float greenness, float autumn) {
    if ((unsigned)kind >= FLORA_KINDS) return 0.0f;
    float g = clamp01(greenness), a = clamp01(autumn), grow;
    switch (kind) {
    case FLORA_FLOWER: // florecen en primavera (con helada, no)
        grow = smooth(0.05f, 0.13f, year) * (1.0f - smooth(0.3f, 0.4f, year)) * clamp01(g * 2.0f);
        break;
    case FLORA_FERN: // se secan en otoño y el invierno los tumba
        grow = 0.12f + 0.88f * clamp01(g * 1.5f + a * 0.6f);
        break;
    case FLORA_REED: // los tallos secos quedan de pie todo el invierno
        grow = 0.7f + 0.3f * clamp01(g + a);
        break;
    case FLORA_HERB: // matas lenosas: se secan pero el invierno no las tumba del todo
        grow = 0.45f + 0.55f * clamp01(g * 1.5f + a * 0.8f);
        break;
    case FLORA_SEAGRASS: // bajo el agua, el año se nota poco: crecen con la luz del verano
    case FLORA_KELP:
        grow = 0.7f + 0.3f * clamp01(g * 1.5f + a * 0.5f);
        break;
    default: // el pasto y la stipa: crecen en primavera, se secan de pie y el invierno los aplasta
        grow = 0.3f + 0.7f * clamp01(g * 1.6f + a * 0.9f);
        break;
    }
    return FULL_HEIGHT[kind] * grow;
}

float flora_plume(float year) { return smooth(0.15f, 0.24f, year) * (1.0f - smooth(0.42f, 0.52f, year)); }

// ---------------------------------------------------------------- el viento
float flora_lean(float wind) {
    wind = clamp01(wind);
    return 0.06f + 0.5f * wind * wind;
}

float flora_sway(float t, float wind, float phase) {
    wind = clamp01(wind);
    float amp = 0.05f + 0.22f * wind, freq = 1.4f + 2.4f * wind;
    float gust = 0.6f + 0.4f * sinf(t * 0.45f + phase * 0.37f); // las rafagas: una ola lenta
    return amp * gust * sinf(t * freq + phase);
}

float flora_trample(float d) { return 1.0f - smooth(0.0f, FLORA_TRAMPLE_R, d); }
