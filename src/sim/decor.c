#include "decor.h"

#include <math.h>
#include <stddef.h>

#include "city.h"
#include "rng.h"

#define PI_D 3.14159265f

// Las chances van por region: estepa, bosque, altiplano, fiordos, desierto. Las medidas son las del inventario
// (las comprueba tests/test_main.c).
static const DecorNorm NORMS[DECOR_KINDS] = {
    // Crestas de roca en capas, de 77 y 112 m: en el altiplano y los fiordos, en terreno quebrado.
    [DECOR_CRESTA] = { "mapa.roca_acantilado.clif_01d", DECOR_CLASS_RIDGE, 76.82f, 22.79f, 48.44f, { 0, 0, 0.45f, 0.30f, 0 },
                       false, 0.06f, 0.6f, true, 0.9f, 1.1f, 0.2f },
    [DECOR_CRESTA_LARGA] = { "mapa.roca_acantilado.clif_01e", DECOR_CLASS_RIDGE, 112.41f, 34.39f, 46.02f, { 0, 0, 0.25f, 0.15f, 0 },
                             false, 0.06f, 0.6f, true, 0.9f, 1.1f, 0.2f },
    // Grandes.
    [DECOR_ROCA_CAPAS] = { "mapa.roca.rock_01c", DECOR_CLASS_BIG, 17.03f, 8.29f, 13.70f, { 0.03f, 0.03f, 0.10f, 0.08f, 0 },
                           false, 0.0f, 0.7f, true, 0.8f, 1.15f, 0.12f },
    [DECOR_ARENISCA_PARTIDA] = { "mapa.roca.rock_sand_01c", DECOR_CLASS_BIG, 15.43f, 9.92f, 7.09f, { 0.01f, 0, 0, 0, 0.10f },
                                 false, 0.0f, 0.6f, false, 0.8f, 1.1f, 0.10f },
    [DECOR_PENASCOS_PANTANO] = { "mapa.roca.swamp_rockbig_02c", DECOR_CLASS_BIG, 19.27f, 7.84f, 12.83f, { 0.06f, 0.08f, 0.04f, 0.08f, 0 },
                                 true, 0.0f, 0.5f, false, 0.8f, 1.1f, 0.15f },
    [DECOR_ACANTILADO] = { "mapa.roca_acantilado.clif_01c", DECOR_CLASS_BIG, 23.33f, 16.70f, 29.73f, { 0, 0.02f, 0.07f, 0.06f, 0.02f },
                           false, 0.15f, 0.9f, true, 0.8f, 1.1f, 0.12f },
    [DECOR_COLINA] = { "mapa.terreno_colina.hill_01a", DECOR_CLASS_BIG, 16.52f, 4.34f, 11.29f, { 0.035f, 0.01f, 0, 0, 0.015f },
                       false, 0.0f, 0.3f, false, 0.85f, 1.15f, 0.08f },
    [DECOR_COLINA_ANCHA] = { "mapa.terreno_colina.hill_01b", DECOR_CLASS_BIG, 20.19f, 4.88f, 15.82f, { 0.03f, 0.01f, 0, 0, 0.01f },
                             false, 0.0f, 0.3f, false, 0.85f, 1.15f, 0.08f },
    [DECOR_REPECHO] = { "mapa.terreno_colina.hill_half_01a", DECOR_CLASS_BIG, 22.32f, 5.43f, 8.73f, { 0.025f, 0.01f, 0.01f, 0, 0.01f },
                        false, 0.05f, 0.4f, false, 0.85f, 1.15f, 0.10f },
    [DECOR_LOMA] = { "mapa.terreno_colina.hill_half_01c", DECOR_CLASS_BIG, 19.06f, 4.52f, 9.42f, { 0.025f, 0.01f, 0.01f, 0, 0.01f },
                     false, 0.05f, 0.4f, false, 0.85f, 1.15f, 0.10f },
    // Medianos.
    [DECOR_LAJA] = { "mapa.roca.rock_flat_01c", DECOR_CLASS_MEDIUM, 7.88f, 1.88f, 6.88f, { 0.02f, 0.01f, 0.04f, 0.04f, 0.01f },
                     false, 0.0f, 0.4f, true, 0.8f, 1.2f, 0.20f },
    [DECOR_PENASCO_ARENISCA] = { "mapa.roca.rock_sand_01e", DECOR_CLASS_MEDIUM, 6.48f, 4.63f, 9.35f, { 0.005f, 0, 0, 0, 0.05f },
                                 false, 0.0f, 0.6f, false, 0.8f, 1.2f, 0.12f },
    [DECOR_LAJAS_PANTANO] = { "mapa.roca.swamp_rockbig_02a", DECOR_CLASS_MEDIUM, 6.48f, 4.63f, 9.35f, { 0.05f, 0.06f, 0.03f, 0.06f, 0 },
                              true, 0.0f, 0.5f, false, 0.8f, 1.2f, 0.15f },
    [DECOR_MONTICULO] = { "mapa.terreno_colina.hill_01d", DECOR_CLASS_MEDIUM, 6.26f, 3.71f, 6.47f, { 0.02f, 0.005f, 0.01f, 0, 0.01f },
                          false, 0.0f, 0.35f, false, 0.8f, 1.15f, 0.10f },
    [DECOR_ROCA_BAJA] = { "mapa.terreno_colina.hill_low_01c", DECOR_CLASS_MEDIUM, 6.04f, 1.62f, 5.86f, { 0.02f, 0.01f, 0.02f, 0.01f, 0.01f },
                          false, 0.0f, 0.35f, false, 0.8f, 1.2f, 0.15f },
    [DECOR_ACACIA] = { "mapa.vegetacion_arbol.tree_05d_1", DECOR_CLASS_MEDIUM, 6.06f, 9.00f, 7.38f, { 0.025f, 0, 0, 0, 0.02f },
                       false, 0.0f, 0.35f, false, 0.85f, 1.15f, 0.02f },
    [DECOR_SAUCE_MUERTO] = { "mapa.vegetacion_arbol.tree_06d_2", DECOR_CLASS_MEDIUM, 4.27f, 8.00f, 4.65f, { 0.04f, 0.03f, 0, 0.02f, 0 },
                             true, 0.0f, 0.4f, false, 0.85f, 1.15f, 0.02f },
    [DECOR_ARBOL_CAIDO] = { "mapa.vegetacion_arbol.tree_old_06_1", DECOR_CLASS_MEDIUM, 6.95f, 7.00f, 5.91f, { 0.005f, 0.04f, 0.01f, 0.01f, 0.02f },
                            false, 0.0f, 0.35f, false, 0.85f, 1.1f, 0.10f }, // las raices gruesas, 70 cm enterradas
    [DECOR_ARBUSTO_SECO] = { "mapa.vegetacion_arbusto.bush_dried_02", DECOR_CLASS_MEDIUM, 2.75f, 1.60f, 1.91f, { 0.05f, 0.005f, 0.01f, 0, 0.07f },
                             false, 0.0f, 0.6f, false, 0.8f, 1.25f, 0.03f },
    // Al pie de los arboles del bosque.
    [DECOR_HONGOS] = { "mapa.vegetacion_seta.mushroom_09", DECOR_CLASS_FOOT, 0.17f, 0.35f, 0.27f, { 0 }, false, 0.0f, 0.8f, false, 0.8f, 1.3f, 0.0f },
    [DECOR_RAMA] = { "utileria.objeto_generico.ea01_env_branch_04", DECOR_CLASS_FOOT, 1.54f, 0.62f, 1.71f, { 0 }, false, 0.0f, 0.8f, false, 0.8f, 1.2f, 0.1f },
    [DECOR_RAIZ] = { "utileria.objeto_generico.ea01_env_treeroot_01c", DECOR_CLASS_FOOT, 2.69f, 2.24f, 2.43f, { 0 }, false, 0.0f, 0.8f, false, 0.7f, 1.0f, 0.1f },
    // Las cercas.
    [DECOR_CERCA_A] = { "estructura.cerca.fence_wood_01a", DECOR_CLASS_HUMAN, 2.60f, 1.50f, 0.53f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.03f },
    [DECOR_CERCA_B] = { "estructura.cerca.fence_wood_01b", DECOR_CLASS_HUMAN, 3.03f, 1.60f, 0.46f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.03f },
    [DECOR_CERCA_ROTA] = { "estructura.cerca.fence_wood_01c", DECOR_CLASS_HUMAN, 2.59f, 1.40f, 0.60f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.03f },
    [DECOR_CERCA_LARGA] = { "estructura.cerca.fence_wood_02b", DECOR_CLASS_HUMAN, 4.43f, 1.80f, 0.43f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.03f },
    [DECOR_CERCA_QUEBRADA] = { "estructura.cerca.fence_wood_02c", DECOR_CLASS_HUMAN, 3.69f, 1.60f, 0.47f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.03f },
    [DECOR_PORTAL] = { "estructura.cerca.fence_wood_03a", DECOR_CLASS_HUMAN, 3.15f, 1.70f, 0.40f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.03f },
    [DECOR_MARCO] = { "estructura.cerca.fence_wood_03b", DECOR_CLASS_HUMAN, 2.44f, 1.60f, 0.37f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.03f },
    [DECOR_CERCA_CAIDA] = { "estructura.cerca.fence_wood_04a", DECOR_CLASS_HUMAN, 2.65f, 1.20f, 0.94f, { 0 }, false, 0.0f, 0.4f, false, 1, 1, 0.05f },
    [DECOR_CERCA_ALTA] = { "estructura.cerca.wood_fence3", DECOR_CLASS_HUMAN, 3.71f, 1.60f, 0.36f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.03f },
    // El agua: el puente sobre un arroyo y el muelle (la tarima en la orilla, un tramo y la punta).
    [DECOR_PUENTE] = { "estructura.puente.bridge_02_1", DECOR_CLASS_HUMAN, 5.91f, 2.28f, 4.30f, { 0 }, false, 0.0f, 0.5f, false, 1, 1, 0.0f },
    [DECOR_TARIMA] = { "estructura.puente.bridge_pier_04b", DECOR_CLASS_HUMAN, 2.24f, 0.48f, 2.06f, { 0 }, false, 0.0f, 0.5f, false, 1, 1, 0.0f },
    [DECOR_MUELLE] = { "estructura.puente.bridge_pier_04c", DECOR_CLASS_HUMAN, 3.58f, 2.06f, 3.35f, { 0 }, false, 0.0f, 1.0f, false, 1, 1, 0.0f },
    [DECOR_MUELLE_FIN] = { "estructura.puente.bridge_pier_end_04a", DECOR_CLASS_HUMAN, 3.54f, 2.05f, 3.35f, { 0 }, false, 0.0f, 1.0f, false, 1, 1, 0.0f },
    // Los enseres.
    [DECOR_CARRO] = { "utileria.generico.prop_wehicule_cart_01", DECOR_CLASS_HUMAN, 4.12f, 1.90f, 1.69f, { 0 }, false, 0.0f, 0.3f, false, 1, 1, 0.02f },
    [DECOR_BANCO] = { "utileria.generico.props_bench_02", DECOR_CLASS_HUMAN, 2.65f, 0.95f, 0.79f, { 0 }, false, 0.0f, 0.3f, false, 1, 1, 0.02f },
    [DECOR_BARRIL] = { "utileria.generico.props_container_barell_01a", DECOR_CLASS_HUMAN, 0.81f, 1.03f, 0.77f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.02f },
    [DECOR_COFRE] = { "utileria.generico.props_container_chest_01a", DECOR_CLASS_HUMAN, 1.02f, 0.75f, 0.66f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.02f },
    [DECOR_COFRE_ABIERTO] = { "utileria.generico.props_container_chest_01b", DECOR_CLASS_HUMAN, 0.97f, 0.90f, 0.90f, { 0 }, false, 0.0f, 0.35f, false, 1, 1, 0.02f },
    [DECOR_TABLAS] = { "utileria.objeto_generico.ea01_env_road_wooden_planks_03b", DECOR_CLASS_HUMAN, 5.34f, 0.25f, 3.07f, { 0 }, false, 0.0f, 0.3f, false, 1, 1, 0.0f },
};

const DecorNorm *decor_norm(DecorKind kind) { return kind >= 0 && kind < DECOR_KINDS ? &NORMS[kind] : NULL; }

float decor_radius(DecorKind kind, float scale) {
    const DecorNorm *n = decor_norm(kind);
    return n ? 0.5f * fmaxf(n->length, n->width) * scale : 0.0f;
}

int decor_pick(DecorClass cls, const float k[REGION_COUNT], bool wet, float r) {
    float acc = 0.0f;
    for (int i = 0; i < DECOR_KINDS; i++) {
        const DecorNorm *n = &NORMS[i];
        if (n->cls != cls || n->wet != wet) continue;
        for (int g = 0; g < REGION_COUNT; g++) acc += k[g] * n->chance[g];
        if (r < acc) return i;
    }
    return DECOR_NONE;
}

int decor_pick_foot(float forest, float r) {
    float p = 0.35f * fmaxf(0.0f, (forest - 0.4f) / 0.6f); // solo bosque adentro (v0.15.3: un suelo mas poblado)
    if (r >= p) return DECOR_NONE;
    float t = r / p;
    return t < 0.5f ? DECOR_HONGOS : t < 0.8f ? DECOR_RAMA : DECOR_RAIZ;
}

void decor_ring(DecorPlace place, float r_place, float *ring0, float *ring1) {
    // Las aldeas y las capitales: fuera de sus campos (los arboles empiezan 6 a 8 m despues, src/world/terrain.c);
    // los campamentos de las tribus: fuera de sus yurtas (26 m); las ruinas: fuera de su sitio.
    float r0 = place == DECOR_PLACE_VILLAGE ? VILLAGE_FIELDS_R1 + 8.0f
             : place == DECOR_PLACE_CAPITAL ? CITY_FIELDS_R1 + 8.0f
             : place == DECOR_PLACE_CAMP    ? 28.0f
                                            : r_place + 2.0f;
    float w = place == DECOR_PLACE_CAPITAL ? 14.0f : place == DECOR_PLACE_CAMP ? 7.0f : 10.0f;
    *ring0 = r0, *ring1 = r0 + w;
}

// Una cerca sana del estilo del lugar, o rota (una de cada cuatro).
static DecorKind fence(Rng *g, DecorKind style) {
    if (rng_float(g) < 0.25f) return rng_float(g) < 0.5f ? DECOR_CERCA_ROTA : DECOR_CERCA_QUEBRADA;
    return style;
}

// Un tramo de cerca de n trozos seguidos por el anillo, desde el angulo a, a la distancia r.
static int fence_run(Rng *g, DecorKind style, float a, float r, int n, DecorSpot *out, int count, int max) {
    for (int i = 0; i < n && count < max; i++) {
        DecorKind k = fence(g, style);
        float half = 0.5f * NORMS[k].length;
        a += half / r;
        out[count++] = (DecorSpot){ a, r, k, true };
        a += (half + 0.15f) / r;
    }
    return count;
}

static int add(DecorSpot *out, int count, int max, float a, float r, DecorKind k) {
    if (count < max) out[count++] = (DecorSpot){ a, r, k, false };
    return count;
}

int decor_layout(DecorPlace place, uint32_t seed, float r_place, DecorSpot *out, int max) {
    if (max > DECOR_SPOTS_MAX) max = DECOR_SPOTS_MAX;
    Rng g;
    rng_seed(&g, seed ^ 0xDEC0u ^ ((uint32_t)place << 24));
    float r0, r1;
    decor_ring(place, r_place, &r0, &r1);
    int n = 0;
#define ANG() (rng_float(&g) * 2.0f * PI_D)
#define RAD() (r0 + rng_float(&g) * (r1 - r0))
    if (place == DECOR_PLACE_VILLAGE || place == DECOR_PLACE_CAPITAL) {
        static const DecorKind STYLE[6] = { DECOR_CERCA_A, DECOR_CERCA_B, DECOR_CERCA_LARGA, DECOR_CERCA_ALTA, DECOR_PORTAL, DECOR_MARCO };
        DecorKind style = STYLE[rng_range(&g, 6)];
        int runs = place == DECOR_PLACE_CAPITAL ? 3 : 2;
        for (int i = 0; i < runs; i++) {
            float a = ANG(), r = r0 + 1.5f + rng_float(&g) * 3.0f; // las cercas, cerca del borde de los campos
            n = fence_run(&g, style, a, r, 3 + rng_range(&g, 3), out, n, max);
        }
        int carts = place == DECOR_PLACE_CAPITAL ? 2 : 1, benches = carts, barrels = place == DECOR_PLACE_CAPITAL ? 3 : 2;
        for (int i = 0; i < carts; i++)
            if (rng_float(&g) < 0.7f) n = add(out, n, max, ANG(), RAD(), DECOR_CARRO);
        for (int i = 0; i < benches; i++)
            if (rng_float(&g) < 0.5f) n = add(out, n, max, ANG(), RAD(), DECOR_BANCO);
        float a = ANG(), r = r0 + 0.5f + rng_float(&g) * (r1 - r0 - 1.0f); // los barriles, juntos (dentro del anillo)
        for (int i = 0; i < barrels; i++) n = add(out, n, max, a + (float)i * 1.3f / r, r + 0.4f * (float)(i & 1), DECOR_BARRIL);
        if (rng_float(&g) < 0.4f) n = add(out, n, max, ANG(), RAD(), DECOR_TABLAS);
        if (rng_float(&g) < 0.3f) n = add(out, n, max, ANG(), RAD(), DECOR_CERCA_CAIDA);
    } else if (place == DECOR_PLACE_CAMP) {
        float a = ANG(), r = 0.5f * (r0 + r1);
        n = fence_run(&g, rng_float(&g) < 0.5f ? DECOR_MARCO : DECOR_CERCA_A, a, r, 4, out, n, max); // el corral
        if (rng_float(&g) < 0.7f) n = add(out, n, max, a + 14.0f / r, r, DECOR_CARRO);
        n = add(out, n, max, a - 3.0f / r, r - 1.0f, DECOR_BARRIL);
        n = add(out, n, max, a - 4.4f / r, r - 0.6f, DECOR_BARRIL);
        if (rng_float(&g) < 0.2f) n = add(out, n, max, a - 6.0f / r, r - 1.2f, DECOR_COFRE);
    } else {
        // Restos alrededor de la ruina: tablas, una cerca caida, barriles, a veces un carro abandonado o un cofre.
        if (rng_float(&g) < 0.6f) n = add(out, n, max, ANG(), RAD(), DECOR_TABLAS);
        if (rng_float(&g) < 0.5f) n = add(out, n, max, ANG(), RAD(), DECOR_CERCA_CAIDA);
        if (rng_float(&g) < 0.4f) n = add(out, n, max, ANG(), RAD(), rng_float(&g) < 0.5f ? DECOR_CERCA_ROTA : DECOR_CERCA_QUEBRADA);
        if (rng_float(&g) < 0.4f) n = add(out, n, max, ANG(), RAD(), DECOR_BARRIL);
        if (rng_float(&g) < 0.25f) n = add(out, n, max, ANG(), RAD(), DECOR_CARRO);
        float c = rng_float(&g);
        if (c < 0.2f) n = add(out, n, max, ANG(), RAD(), DECOR_COFRE_ABIERTO);
        else if (c < 0.35f) n = add(out, n, max, ANG(), RAD(), DECOR_COFRE);
    }
#undef ANG
#undef RAD
    return n;
}

// ---------------------------------------------------------------- lo que se camina
// Las medidas de los modelos, a escala 1 (rayos sobre sus GLB): el tablero del puente va de x -2,35 a 2,35 en arco,
// de 0,55 m en las puntas a 0,95 en el medio, entre las barandas (|z| < 1,6); el de los muelles, a 0,7 m; el de la
// tarima, a 0,44.
#define BRIDGE_END 0.55f
#define BRIDGE_RISE 0.40f

float decor_deck(DecorKind kind, float scale, float stretch, float lx, float lz) {
    float hl, hw;
    switch (kind) {
    case DECOR_PUENTE: hl = DECOR_BRIDGE_HALF * stretch, hw = 1.6f; break;
    case DECOR_MUELLE:
    case DECOR_MUELLE_FIN: hl = 1.78f, hw = 1.55f; break;
    case DECOR_TARIMA: hl = 1.1f, hw = 1.0f; break;
    default: return -1.0f;
    }
    lx /= scale, lz /= scale;
    if (fabsf(lx) > hl || fabsf(lz) > hw) return -1.0f;
    float u = lx / hl;
    return scale * (kind == DECOR_PUENTE ? BRIDGE_END + BRIDGE_RISE * (1.0f - u * u) : kind == DECOR_TARIMA ? 0.44f : 0.70f);
}

DecorHit decor_collider(DecorKind kind, float *radius, float *half) {
    const DecorNorm *n = decor_norm(kind);
    *radius = *half = 0.0f;
    if (!n || n->cls == DECOR_CLASS_FOOT || n->height < 0.45f) return DECOR_HIT_NONE;
    switch (kind) {
    case DECOR_PUENTE:
    case DECOR_TARIMA:
    case DECOR_MUELLE:
    case DECOR_MUELLE_FIN:
    case DECOR_TABLAS:
    case DECOR_CERCA_CAIDA:
    case DECOR_ARBUSTO_SECO: return DECOR_HIT_NONE; // el arbusto se atraviesa, como el pasto (v0.15.3)
    case DECOR_ACACIA:
    case DECOR_SAUCE_MUERTO:
    case DECOR_ARBOL_CAIDO: *radius = 0.45f; return DECOR_HIT_CIRCLE; // el tronco (el arbol seco, de pie desde la v0.15.1)
    case DECOR_PORTAL:
    case DECOR_MARCO: *radius = 0.2f, *half = 0.5f * n->length - 0.2f; return DECOR_HIT_POSTS;
    default: break;
    }
    *radius = fmaxf(0.45f * fminf(n->width, n->length), 0.15f);
    *half = fmaxf(0.45f * n->length - *radius, 0.0f);
    return DECOR_HIT_CAPSULE;
}

// El giro que pone el largo del modelo (su X) a lo largo de (dx, dz).
static float yaw_along(float dx, float dz) { return atan2f(-dz, dx); }

// La distancia desde el centro del cauce, en la direccion (ux, uz), al hombro de la orilla: donde el suelo ya esta a
// DECOR_BRIDGE_CLEAR m o mas sobre el agua y deja de subir (en los 2 m siguientes sube menos de BRIDGE_SHOULDER, y no
// baja de la orilla). -1 si no hay antes de BRIDGE_REACH m.
#define BRIDGE_REACH 6.5f
#define BRIDGE_SHOULDER 1.0f
static float bank_top(const World *w, float x, float z, float ux, float uz, float wl) {
    for (float d = 0.5f; d <= BRIDGE_REACH; d += 0.25f) {
        float h = world_height(w, x + ux * d, z + uz * d);
        if (h < wl + DECOR_BRIDGE_CLEAR) continue;
        float far = world_height(w, x + ux * (d + 2.0f), z + uz * (d + 2.0f)), mid = world_height(w, x + ux * (d + 1.0f), z + uz * (d + 1.0f));
        if (far - h < BRIDGE_SHOULDER && fminf(far, mid) >= wl + DECOR_BRIDGE_CLEAR - 0.1f) return d;
    }
    return -1.0f;
}

// Lejos de los pueblos (y sus campos), las estructuras, los campamentos y las bocas de las cuevas.
static bool bridge_spot_free(const World *w, float x, float z) {
    for (int i = 0; i < w->settlement_count; i++) {
        float dx = x - w->settlements[i].x, dz = z - w->settlements[i].z;
        float r = (w->settlements[i].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 : VILLAGE_FIELDS_R1) + 8.0f;
        if (dx * dx + dz * dz < r * r) return false;
    }
    for (int i = 0; i < w->site_count; i++) {
        float dx = x - w->sites[i].x, dz = z - w->sites[i].z, r = w->sites[i].kind == SITE_ANCIENT_TOWN ? 40.0f : 34.0f;
        if (dx * dx + dz * dz < r * r) return false;
    }
    for (int i = 0; i < w->tribe_count; i++) {
        float dx = x - w->tribes[i].x, dz = z - w->tribes[i].z;
        if (dx * dx + dz * dz < 30.0f * 30.0f) return false;
    }
    for (int i = 0; i < w->cave_count; i++) {
        float dx = x - w->caves[i].x, dz = z - w->caves[i].z;
        if (dx * dx + dz * dz < 16.0f * 16.0f) return false;
    }
    return true;
}

bool decor_bridge(const World *w, float px, float pz, DecorBridge *out) {
    float best = 1e9f;
    for (int i = 0; i < w->river_count; i++) {
        const River *rv = &w->rivers[i];
        if (rv->kind == RIVER_BRAIDED || rv->width > 4.0f || rv->n < 3) continue;
        for (int k = 1; k + 1 < rv->n; k++) {
            float x = rv->x[k], z = rv->z[k], dx = x - px, dz = z - pz;
            if (dx * dx + dz * dz > 220.0f * 220.0f || !bridge_spot_free(w, x, z)) continue;
            WaterKind wk;
            float wl = world_water(w, x, z, 0.0f, &wk);
            if (wl < -1e8f || wk != WATER_RIVER) continue;
            float fx = rv->x[k + 1] - rv->x[k - 1], fz = rv->z[k + 1] - rv->z[k - 1], l = sqrtf(fx * fx + fz * fz) + 1e-6f;
            float ux = -fz / l, uz = fx / l; // de orilla a orilla
            float d1 = bank_top(w, x, z, ux, uz, wl), d2 = d1 < 0.0f ? -1.0f : bank_top(w, x, z, -ux, -uz, wl);
            if (d2 < 0.0f || d1 + d2 >= best) continue;
            float half = 0.5f * (d1 + d2) + 0.4f, sk = half / DECOR_BRIDGE_HALF; // las puntas, 40 cm adentro de cada orilla
            float sc = fminf(fmaxf(sk / 1.4f, 1.0f), 1.2f), st = sk / sc;
            if (st > DECOR_BRIDGE_STRETCH) continue;
            if (st < 0.9f) st = 0.9f, half = DECOR_BRIDGE_HALF * sc * st;
            float cx = x + ux * 0.5f * (d1 - d2), cz = z + uz * 0.5f * (d1 - d2); // entre las dos orillas
            float g1 = world_height(w, cx + ux * half, cz + uz * half), g2 = world_height(w, cx - ux * half, cz - uz * half);
            if (fabsf(g1 - g2) > 0.35f) continue;
            // Y se sale a una orilla pareja: 1,5 m mas alla de cada punta, el suelo no sube ni baja mas de 0,8 m.
            float a1 = world_height(w, cx + ux * (half + 1.5f), cz + uz * (half + 1.5f)), a2 = world_height(w, cx - ux * (half + 1.5f), cz - uz * (half + 1.5f));
            if (fabsf(a1 - g1) > 1.0f || fabsf(a2 - g2) > 1.0f) continue;
            float base = fminf(g1, g2) - BRIDGE_END * sc;
            bool clear = true; // y en el medio, nada del suelo toca el tablero
            for (float t = -half + 0.6f; t <= half - 0.6f && clear; t += 0.5f) {
                float u = t / half;
                clear = world_height(w, cx + ux * t, cz + uz * t) < base + sc * (BRIDGE_END + BRIDGE_RISE * (1.0f - u * u)) - 0.05f;
            }
            if (!clear) continue;
            best = d1 + d2;
            *out = (DecorBridge){ cx, cz, base, yaw_along(ux, uz), sc, st, wl };
        }
    }
    return best < 1e8f;
}

// ---------------------------------------------------------------- los puentes largos
// PUENTE_FORMAS: lo que mide tools/modelos/puentes.py de cada modulo.
#include "puentes.inc"

#define PUENTE_ALCANCE 100.0f // m del medio del agua a cada orilla, como mucho (los trenzados anchos, el canal)
#define PUENTE_SECO 0.8f      // m sobre el agua: desde ahi, la orilla (donde puede apoyar una rampa)
#define PUENTE_ALTO 2.5f      // m del tablero sobre el agua, por lo menos (la crecida sube los rios hasta 1,5 m)
#define PUENTE_HUECO 0.5f     // m que una rampa puede quedar en el aire sobre la cuesta de la orilla
#define PUENTE_LIBRE 0.25f    // m bajo las vigas de un tramo o del arco: el suelo no llega mas arriba
#define PUENTE_PASO_RIO 3     // de los puntos de un rio (cada 20 m), uno de cada tantos es un cruce posible
#define PUENTE_ARCO_LADO 0.7f // el arco va en el medio si a cada lado caben tramos de 0,7 de su largo o mas
#define PUENTE_AMARRE 70.0f   // m de los muelles del canal, por lo menos: sus botes no pasan por las pilas
#define PUENTE_PASO 0.4f      // m que se sube del suelo a la punta baja de una rampa, como mucho
#define PUENTE_ALTO_MAX 8.0f  // m del tablero sobre el agua, como mucho

const PuenteForma *puente_forma(PuenteModulo m) { return (unsigned)m < PUENTE_MODULOS ? &PUENTE_FORMAS[m] : NULL; }

// Las muestras van del 2 % al 98 % del largo (puentes.py); mas alla, las de las puntas.
// En cada punta, PUENTE_JUNTA m de mas: en la junta de dos piezas (la punta de una es la de la otra) el tablero sigue, sin
// un hueco de redondeo justo en la junta.
#define PUENTE_JUNTA 0.02f
float puente_modulo_tablero(PuenteModulo m, float stretch, float lx) {
    const PuenteForma *f = &PUENTE_FORMAS[m];
    float half = 0.5f * f->largo * stretch;
    if (fabsf(lx) > half + PUENTE_JUNTA) return -1.0f;
    float u = ((lx + half) / (2.0f * half) - 0.02f) / 0.96f * (float)(PUENTE_MUESTRAS - 1);
    if (u <= 0.0f) return f->tablero[0];
    if (u >= (float)(PUENTE_MUESTRAS - 1)) return f->tablero[PUENTE_MUESTRAS - 1];
    int i = (int)u;
    return f->tablero[i] + (f->tablero[i + 1] - f->tablero[i]) * (u - (float)i);
}

// Todas las piezas van sobre la linea del puente, con su X a lo largo: lx sale de lo que (x, z) avanza por ella. La rampa
// de la otra orilla mira al reves (hacia el agua).
float puente_tablero(const PuenteLargo *p, float x, float z, PuenteModulo *modulo) {
    const PuenteForma *rampa = &PUENTE_FORMAS[PUENTE_RAMPA];
    float best = -1e9f, dx = x - p->x, dz = z - p->z;
    float along = dx * p->ux + dz * p->uz, across = fabsf(-dx * p->uz + dz * p->ux);
    if (fabsf(along) > 0.5f * p->luz + rampa->largo + 0.1f || across > rampa->medio_ancho) return best;
    for (int i = 0; i < p->piezas; i++) {
        const PuentePieza *q = &p->pieza[i];
        if (puente_soporte(q->modulo) || across > PUENTE_FORMAS[q->modulo].medio_ancho) continue;
        float s = (q->x - p->x) * p->ux + (q->z - p->z) * p->uz, lx = along - s;
        if (q->modulo == PUENTE_RAMPA && s > 0.0f) lx = -lx;
        float h = puente_modulo_tablero(q->modulo, q->stretch, lx);
        if (h >= 0.0f && q->y + h > best) {
            best = q->y + h;
            if (modulo) *modulo = q->modulo;
        }
    }
    return best;
}

bool puente_cerca(const PuenteLargo *p, float x, float z, float r) {
    const PuenteForma *rampa = &PUENTE_FORMAS[PUENTE_RAMPA];
    float dx = x - p->x, dz = z - p->z, along = dx * p->ux + dz * p->uz, across = -dx * p->uz + dz * p->ux;
    return fabsf(along) < 0.5f * p->luz + rampa->largo + r && fabsf(across) < rampa->medio_ancho + r;
}

int puente_obstaculos(const PuenteLargo *p, float x, float z, float y, float range, SweepShape *out, int max) {
    const PuenteForma *rampa = &PUENTE_FORMAS[PUENTE_RAMPA];
    float dx = x - p->x, dz = z - p->z, along = dx * p->ux + dz * p->uz, across = -dx * p->uz + dz * p->ux;
    if (fabsf(along) > 0.5f * p->luz + rampa->largo + range || fabsf(across) > rampa->medio_ancho + range + 0.5f) return 0;
    int n = 0;
    for (int i = 0; i < p->piezas && n < max; i++) {
        const PuentePieza *q = &p->pieza[i];
        const PuenteForma *f = &PUENTE_FORMAS[q->modulo];
        bool soporte = puente_soporte(q->modulo);
        float s = (q->x - p->x) * p->ux + (q->z - p->z) * p->uz, half = 0.5f * f->largo * (soporte ? 1.0f : q->stretch);
        if (fabsf(along - s) > half + range) continue;
        if (q->modulo == PUENTE_CIMIENTO) continue; // con la planta del zocalo de la pila alta de arriba: la frena ella
        if (soporte) { // debajo: la pila, de costado a costado (lo que no pasa de las rodillas, se pisa)
            if (y + 0.45f >= q->y + q->stretch * f->alto) continue;
            float r = half, a = rampa->medio_ancho - r;
            out[n++] = (SweepShape){ SWEEP_CAPSULE, q->x, q->z, -p->uz, p->ux, a, 0.0f, r };
            continue;
        }
        float lx = fminf(fmaxf(along - s, -half), half);
        if (q->modulo == PUENTE_RAMPA && s > 0.0f) lx = -lx;
        if (fabsf(y - (q->y + puente_modulo_tablero(q->modulo, q->stretch, lx))) > PUENTE_BARANDA_ALTO) continue;
        for (int e = -1; e <= 1 && n < max; e += 2) { // a su altura: las barandas (o los muretes) de sus costados
            float c = (f->medio_ancho + PUENTE_BARANDA) * (float)e;
            out[n++] = (SweepShape){ SWEEP_CAPSULE, q->x - p->uz * c, q->z + p->ux * c, p->ux, p->uz, half, 0.0f, PUENTE_BARANDA };
        }
    }
    return n;
}

// El paso: el tablero, de punta baja a punta baja, y la placita del otro lado (la franja al pie del muro, en el canal).
float puente_paso(const PuenteLargo *p, float x, float z, float *cx, float *cz) {
    const PuenteForma *rampa = &PUENTE_FORMAS[PUENTE_RAMPA];
    float dx = x - p->x, dz = z - p->z, along = dx * p->ux + dz * p->uz, across = -dx * p->uz + dz * p->ux;
    float punta = 0.5f * p->luz + rampa->largo, best = 1e18f;
    const float caja[2][3] = { { -punta - 1.0f, punta + 1.0f, rampa->medio_ancho + 0.4f }, // a lo largo, desde, hasta; de costado
                               { punta - 1.0f, punta + PUENTE_PLAZA, PUENTE_PLAZA } };
    for (int k = 0; k < 2; k++) {
        float a = fminf(fmaxf(along, caja[k][0]), caja[k][1]), c = fminf(fmaxf(across, -caja[k][2]), caja[k][2]);
        float d = (a - along) * (a - along) + (c - across) * (c - across);
        if (d < best) {
            best = d;
            if (cx) *cx = p->x + p->ux * a - p->uz * c;
            if (cz) *cz = p->z + p->uz * a + p->ux * c;
        }
    }
    return best;
}

// Una rampa con su punta alta a d m del medio del agua (bx, bz) por (ux, uz), y su punta baja mas alla, con la base a
// base m y estirada st a lo largo (las del completo de un arroyo; las de los puentes largos, 1): ¿apoya bien? Ni queda
// en el aire mas de PUENTE_HUECO ni el suelo asoma por la mitad alta de su tablero (la baja puede quedar enterrada en
// la cuesta); en seco o, si moja > 0 (el estribo del completo, que puede pisar el borde del arroyo), en agua de hasta
// moja m, y ahi el hueco bajo la base no cuenta si queda bajo el agua. Y se sube desde el suelo: en su punta baja y
// 1,5 m mas alla, el suelo queda a lo sumo PUENTE_PASO m bajo el tablero de la punta, y no mas de 1 m sobre el.
static bool rampa_apoya(const World *w, float bx, float bz, float ux, float uz, float d, float base, float st, float moja) {
    const PuenteForma *f = &PUENTE_FORMAS[PUENTE_RAMPA];
    float largo = f->largo * st;
    for (float s = 0.0f; s < largo; s += 0.5f) { // s, desde la punta alta
        float x = bx + ux * (d + s), z = bz + uz * (d + s), g = world_height(w, x, z), agua = world_water(w, x, z, 0.0f, NULL);
        float deck = base + puente_modulo_tablero(PUENTE_RAMPA, st, 0.5f * largo - s);
        bool mojada = agua > g;
        if ((mojada && agua - g > moja) || (g < base - PUENTE_HUECO && !(mojada && agua > base)) || (s < 0.5f * largo && g > deck)) return false;
    }
    float bajo = base + f->tablero[0];
    for (float s = largo; s <= largo + 1.6f; s += 1.5f) {
        float g = world_height(w, bx + ux * (d + s), bz + uz * (d + s));
        if (g < bajo - PUENTE_PASO || g > bajo + 1.0f) return false;
    }
    return true;
}

// La orilla de un lado: la distancia d (desde el medio del agua, por (ux, uz)) de la punta alta de su rampa, la mas
// cercana desde desde m donde el suelo ya esta seco (PUENTE_SECO m sobre el agua) y la rampa apoya bien con el tablero
// a *deck. Si *deck no viene (< -1e8), el que deja la rampa con su punta baja al ras del suelo, PUENTE_ALTO m sobre el
// agua o mas, y queda en *deck. -1 si no hay hasta hasta m.
static float orilla(const World *w, float bx, float bz, float ux, float uz, float wl, float desde, float hasta, float *deck) {
    const PuenteForma *f = &PUENTE_FORMAS[PUENTE_RAMPA];
    float alto = f->tablero[PUENTE_MUESTRAS - 1];
    for (float d = desde; d <= hasta; d += 0.5f) {
        if (world_height(w, bx + ux * d, bz + uz * d) < wl + PUENTE_SECO) continue;
        float t = *deck;
        if (t < -1e8f) t = world_height(w, bx + ux * (d + f->largo), bz + uz * (d + f->largo)) - f->tablero[0] + alto;
        if (t < wl + PUENTE_ALTO || !rampa_apoya(w, bx, bz, ux, uz, d, t - alto, 1.0f, 0.0f)) continue;
        *deck = t;
        return d;
    }
    return -1.0f;
}

static bool poner(PuenteLargo *p, PuenteModulo m, float bx, float bz, float s, float y, float yaw, float stretch) {
    if (p->piezas >= PUENTE_PIEZAS_MAX) return false;
    p->pieza[p->piezas++] = (PuentePieza){ m, bx + p->ux * s, bz + p->uz * s, y, yaw, stretch };
    return true;
}

// El soporte de una junta, a s m de la punta alta de la primera rampa (bx, bz), del tope (la base de los tramos) al suelo
// mas bajo de su planta (g): una sola pila, sin estirar, nunca una sobre otra. La baja si llega al suelo (enterrada lo que
// sobre); si no, la alta y, si tampoco llega, debajo de ella los cimientos (la planta de su zocalo), uno sobre otro hasta
// pasar del suelo: el ultimo, enterrado lo que sobre. false si no caben.
static bool soporte(PuenteLargo *p, float bx, float bz, float s, float g, float tope, float yaw) {
    const PuenteForma *baja = &PUENTE_FORMAS[PUENTE_PILA], *alta = &PUENTE_FORMAS[PUENTE_PILA_ALTA];
    const PuenteForma *cimiento = &PUENTE_FORMAS[PUENTE_CIMIENTO];
    if (tope - baja->alto <= g) return poner(p, PUENTE_PILA, bx, bz, s, tope - baja->alto, yaw, 1.0f);
    float y = tope - alta->alto;
    if (!poner(p, PUENTE_PILA_ALTA, bx, bz, s, y, yaw, 1.0f)) return false;
    while (y > g && cimiento->alto > 0.0f) {
        y -= cimiento->alto;
        if (!poner(p, PUENTE_CIMIENTO, bx, bz, s, y, yaw, 1.0f)) return false;
    }
    return true;
}

// Las piezas de un cruce (p: el medio, la direccion, la luz y el tablero), desde la punta alta de la primera rampa (bx,
// bz): una rampa en cada orilla, que sube hacia el agua, y entre ellas los tramos de pila en pila, estirados a lo largo
// para cubrir la luz, con el arco en el medio si caben tramos a los dos lados. En las juntas de adentro, sus soportes, del
// suelo mas bajo de su planta a la base de los tramos (soporte). false si no caben todas las piezas o si el suelo llega a
// las vigas de un tramo o del arco.
static bool armar(const World *w, PuenteLargo *p, float bx, float bz) {
    const PuenteForma *rampa = &PUENTE_FORMAS[PUENTE_RAMPA], *tramo = &PUENTE_FORMAS[PUENTE_TRAMO];
    const PuenteForma *arco = &PUENTE_FORMAS[PUENTE_ARCO], *pila = &PUENTE_FORMAS[PUENTE_PILA];
    float yaw = yaw_along(p->ux, p->uz), deck = p->tablero;
    bool con_arco = p->luz >= arco->largo + 2.0f * PUENTE_ARCO_LADO * tramo->largo;
    float resto = p->luz - (con_arco ? arco->largo : 0.0f);
    int n = con_arco ? 2 * (int)fmaxf(1.0f, roundf(resto / (2.0f * tramo->largo))) : (int)fmaxf(1.0f, roundf(resto / tramo->largo));
    float largo = resto / (float)n, y_rampa = deck - rampa->tablero[PUENTE_MUESTRAS - 1];
    float y_tramo = deck - 0.5f * (tramo->tablero[0] + tramo->tablero[PUENTE_MUESTRAS - 1]); // sus puntas, al tablero
    float y_arco = deck - 0.5f * (arco->tablero[0] + arco->tablero[PUENTE_MUESTRAS - 1]);
    float juntas[PUENTE_PIEZAS_MAX], s = 0.0f;
    int nj = 0, tramos = n + (con_arco ? 1 : 0);
    if (tramos + 2 > PUENTE_PIEZAS_MAX) return false;
    p->piezas = 0;
    poner(p, PUENTE_RAMPA, bx, bz, -0.5f * rampa->largo, y_rampa, yaw, 1.0f);
    for (int k = 0; k < tramos; k++) {
        bool es_arco = con_arco && k == n / 2;
        float len = es_arco ? arco->largo : largo, y = es_arco ? y_arco : y_tramo;
        for (float t = s + 0.25f; t < s + len; t += 0.5f) // el suelo, debajo de sus vigas
            if (world_height(w, bx + p->ux * t, bz + p->uz * t) > y - PUENTE_LIBRE) return false;
        if (k > 0) juntas[nj++] = s;
        poner(p, es_arco ? PUENTE_ARCO : PUENTE_TRAMO, bx, bz, s + 0.5f * len, y, yaw, es_arco ? 1.0f : largo / tramo->largo);
        s += len;
    }
    poner(p, PUENTE_RAMPA, bx, bz, p->luz + 0.5f * rampa->largo, y_rampa, yaw + PI_D, 1.0f);
    for (int j = 0; j < nj; j++) {
        float x = bx + p->ux * juntas[j], z = bz + p->uz * juntas[j], g = world_height(w, x, z);
        for (int e = -1; e <= 1; e += 2) { // las puntas de su planta: a lo largo y de costado
            float a = 0.45f * pila->largo * (float)e, c = 0.85f * rampa->medio_ancho * (float)e;
            g = fminf(g, fminf(world_height(w, x + p->ux * a, z + p->uz * a), world_height(w, x - p->uz * c, z + p->ux * c)));
        }
        if (!soporte(p, bx, bz, juntas[j], g, y_tramo, yaw)) return false;
    }
    return true;
}

// Un cruce posible: desde el medio del agua (x, z), de orilla a orilla por (ux, uz). El tablero va parejo, a la altura
// de la orilla mas alta: la rampa de la otra se corre hacia afuera hasta donde apoya a esa altura. Si es mas corto que
// *best, lo deja en *out.
static void probar_cruce(const World *w, float x, float z, float ux, float uz, WaterKind agua, float *best, PuenteLargo *out) {
    const PuenteForma *rampa = &PUENTE_FORMAS[PUENTE_RAMPA];
    WaterKind wk;
    float wl = world_water(w, x, z, 0.0f, &wk), deck1 = -1e9f, deck2 = -1e9f, tope = fminf(*best, PUENTE_LARGO_MAX);
    if (wl < -1e8f || wk != agua || world_height(w, x, z) > wl + PUENTE_SECO) return;
    float d1 = orilla(w, x, z, -ux, -uz, wl, 1.0f, fminf(PUENTE_ALCANCE, tope), &deck1);
    if (d1 < 0.0f) return;
    float d2 = orilla(w, x, z, ux, uz, wl, 1.0f, fminf(PUENTE_ALCANCE, tope - d1), &deck2);
    if (d2 < 0.0f) return;
    if (deck1 < deck2) deck1 = deck2, d1 = orilla(w, x, z, -ux, -uz, wl, d1, fminf(PUENTE_ALCANCE, tope - d2), &deck1);
    else if (deck2 < deck1) deck2 = deck1, d2 = orilla(w, x, z, ux, uz, wl, d2, fminf(PUENTE_ALCANCE, tope - d1), &deck2);
    if (d1 < 0.0f || d2 < 0.0f || d1 + d2 >= tope || deck1 > wl + PUENTE_ALTO_MAX) return;
    for (float s = 0.5f; s < d1 + d2; s += 1.0f) { // toda el agua de abajo (otra puede ser mas alta: un afluente), bien abajo
        float qx = x + ux * (s - d1), qz = z + uz * (s - d1), ww = world_water(w, qx, qz, 0.0f, NULL);
        if (ww > world_height(w, qx, qz) && deck1 < ww + PUENTE_ALTO) return;
    }
    // El medio y las puntas, lejos de los lugares; y lejos de los muelles del canal.
    float luz = d1 + d2, ex = rampa->largo + 1.0f, ax = x - ux * (d1 + ex), az = z - uz * (d1 + ex);
    if (!bridge_spot_free(w, x, z) || !bridge_spot_free(w, ax, az) || !bridge_spot_free(w, x + ux * (d2 + ex), z + uz * (d2 + ex))) return;
    for (int i = 0; i < w->canal_pier_count; i++) {
        float px = w->canal_pier_x[i] - ax, pz = w->canal_pier_z[i] - az, t = fminf(fmaxf(px * ux + pz * uz, 0.0f), luz + 2.0f * ex);
        float qx = px - ux * t, qz = pz - uz * t;
        if (qx * qx + qz * qz < PUENTE_AMARRE * PUENTE_AMARRE) return;
    }
    PuenteLargo p = { .x = x + ux * 0.5f * (d2 - d1), .z = z + uz * 0.5f * (d2 - d1), .ux = ux, .uz = uz, .tablero = deck1, .luz = luz, .agua = agua };
    if (!armar(w, &p, x - ux * d1, z - uz * d1)) return;
    *best = luz;
    *out = p;
}

bool decor_bridge_long(const World *w, float px, float pz, PuenteLargo *out) {
    float best = 1e9f;
    for (int i = 0; i < w->river_count; i++) { // los rios y los trenzados (los arroyos tienen el suyo: decor_bridge)
        const River *rv = &w->rivers[i];
        if (rv->kind == RIVER_CREEK || rv->n < 3) continue;
        if (rv->maxx < px - PUENTE_LEJOS || rv->minx > px + PUENTE_LEJOS || rv->maxz < pz - PUENTE_LEJOS || rv->minz > pz + PUENTE_LEJOS) continue;
        for (int k = 1; k + 1 < rv->n; k += PUENTE_PASO_RIO) {
            float x = rv->x[k], z = rv->z[k], dx = x - px, dz = z - pz;
            if (dx * dx + dz * dz > PUENTE_LEJOS * PUENTE_LEJOS) continue;
            float fx = rv->x[k + 1] - rv->x[k - 1], fz = rv->z[k + 1] - rv->z[k - 1], l = sqrtf(fx * fx + fz * fz) + 1e-6f;
            probar_cruce(w, x, z, -fz / l, fx / l, WATER_RIVER, &best, out);
        }
    }
    return best < 1e8f;
}

// El eje del canal del bosque en el angulo a: su punto y, de frente al cauce, hacia afuera (la orilla del muro).
static void canal_eje(const World *w, float a, float *x, float *z, float *nx, float *nz) {
    float dl = 0.002f, rc = world_edge_radius(w, a) - world_canal_offset(w, a);
    float r1 = world_edge_radius(w, a + dl) - world_canal_offset(w, a + dl), r2 = world_edge_radius(w, a - dl) - world_canal_offset(w, a - dl);
    float tx = r1 * cosf(a + dl) - r2 * cosf(a - dl), tz = r1 * sinf(a + dl) - r2 * sinf(a - dl), l = sqrtf(tx * tx + tz * tz) + 1e-6f;
    *x = cosf(a) * rc, *z = sinf(a) * rc, *nx = tz / l, *nz = -tx / l;
    if (*nx * cosf(a) + *nz * sinf(a) < 0.0f) *nx = -*nx, *nz = -*nz;
}

bool decor_bridge_canal(const World *w, int k, PuenteLargo *out) {
    if (k < 0 || k + 1 >= w->canal_pier_count) return false;
    float a0 = atan2f(w->canal_pier_z[k], w->canal_pier_x[k]), a1 = atan2f(w->canal_pier_z[k + 1], w->canal_pier_x[k + 1]);
    float da = a1 - a0;
    if (da > PI_D) da -= 2.0f * PI_D;
    if (da < -PI_D) da += 2.0f * PI_D;
    float mid = a0 + 0.5f * da, best = 1e9f, x, z, nx, nz;
    canal_eje(w, mid, &x, &z, &nx, &nz);
    float paso = 15.0f / fmaxf(sqrtf(x * x + z * z), 100.0f); // cada 15 m del eje, hasta 300 m a cada lado del medio
    for (int j = 0; j <= 40; j++) {
        canal_eje(w, mid + paso * (float)((j + 1) / 2) * (j % 2 ? 1.0f : -1.0f), &x, &z, &nx, &nz);
        probar_cruce(w, x, z, nx, nz, WATER_CANAL, &best, out);
    }
    return best < 1e8f;
}

// ---------------------------------------------------------------- los arroyos: el completo, o rampas y tramos
#define ARROYO_LEJOS 220.0f // m del pueblo, como mucho (como el de OpenGameArt)
#define ARROYO_MOJA 0.8f    // m de agua que puede pisar la cara de adentro de un estribo del completo
#define ARROYO_VIGAS 0.6f   // m sobre la base: el suelo de debajo del arco no llega mas arriba (sus vigas: 1,5 m)
#define ARROYO_LUZ 16.0f    // m entre las rampas, como mucho, del puente de modulos (en una quebrada)
#define ARROYO_MODULOS 2.0f // lo que pesa ir con modulos en vez del completo (el completo, de 1 a PUENTE_ARROYO_ESTIRA)

// Donde el suelo sube a h m sobre el agua (wl), desde (x, z) por (ux, uz), hasta 6 m; -1 si no llega.
static float subida(const World *w, float x, float z, float ux, float uz, float wl, float h) {
    for (float d = 0.0f; d <= 6.0f; d += 0.25f)
        if (world_height(w, x + ux * d, z + uz * d) >= wl + h) return d;
    return -1.0f;
}

// El completo sobre el arroyo en (x, z), de orilla a orilla por (ux, uz), con el agua a wl: en el medio del cauce,
// estirado lo justo para que sus estribos pisen agua de menos de ARROYO_MOJA (y con 25 cm mas). La base, pareja para
// los dos: la punta baja mas honda al ras del suelo y, si no apoya, un poco mas arriba o mas abajo (sus vigas, a 1 m o
// mas sobre el agua). false si no cabe.
static bool completo_cabe(const World *w, float x, float z, float ux, float uz, float wl, PuenteLargo *out) {
    const PuenteForma *c = &PUENTE_FORMAS[PUENTE_COMPLETO], *rampa = &PUENTE_FORMAS[PUENTE_RAMPA];
    float alta = 0.5f * c->largo - rampa->largo; // la punta alta de cada rampa, del medio (a escala 1)
    float e1 = subida(w, x, z, ux, uz, wl, 0.0f), e2 = e1 < 0.0f ? -1.0f : subida(w, x, z, -ux, -uz, wl, 0.0f);
    if (e2 < 0.0f) return false;
    float cx = x + ux * 0.5f * (e1 - e2), cz = z + uz * 0.5f * (e1 - e2);
    float h1 = subida(w, cx, cz, ux, uz, wl, -0.8f * ARROYO_MOJA), h2 = h1 < 0.0f ? -1.0f : subida(w, cx, cz, -ux, -uz, wl, -0.8f * ARROYO_MOJA);
    if (h2 < 0.0f) return false;
    float st = fmaxf(1.0f, (fmaxf(h1, h2) + 0.25f) / alta);
    if (st > PUENTE_ARROYO_ESTIRA) return false;
    float punta = 0.5f * c->largo * st, d = alta * st;
    if (!bridge_spot_free(w, cx + ux * (punta + 1.0f), cz + uz * (punta + 1.0f)) || !bridge_spot_free(w, cx - ux * (punta + 1.0f), cz - uz * (punta + 1.0f))) return false;
    float g1 = world_height(w, cx + ux * punta, cz + uz * punta), g2 = world_height(w, cx - ux * punta, cz - uz * punta);
    float y0 = fminf(g1, g2) - rampa->tablero[0];
    for (int j = 0; j <= 24; j++) {
        float y = y0 + 0.1f * (float)((j + 1) / 2) * (j % 2 ? 1.0f : -1.0f);
        if (y < wl - 0.5f || !rampa_apoya(w, cx, cz, ux, uz, d, y, st, ARROYO_MOJA) || !rampa_apoya(w, cx, cz, -ux, -uz, d, y, st, ARROYO_MOJA)) continue;
        bool libre = true;
        for (float t = -d + 0.25f; t <= d - 0.25f && libre; t += 0.25f) // bajo el arco, el cauce
            libre = world_height(w, cx + ux * t, cz + uz * t) < y + ARROYO_VIGAS;
        if (!libre) continue;
        PuenteLargo p = { .x = cx, .z = cz, .ux = ux, .uz = uz, .tablero = y + rampa->tablero[PUENTE_MUESTRAS - 1],
                          .luz = c->largo * st - 2.0f * rampa->largo, .agua = WATER_RIVER, .piezas = 0 };
        poner(&p, PUENTE_COMPLETO, cx, cz, 0.0f, y, yaw_along(ux, uz), st);
        *out = p;
        return true;
    }
    return false;
}

bool decor_bridge_creek(const World *w, float px, float pz, PuenteLargo *out) {
    float best = 1e9f;
    for (int i = 0; i < w->river_count; i++) {
        const River *rv = &w->rivers[i];
        if (rv->kind == RIVER_BRAIDED || rv->width > 4.0f || rv->n < 3) continue;
        if (rv->maxx < px - ARROYO_LEJOS || rv->minx > px + ARROYO_LEJOS || rv->maxz < pz - ARROYO_LEJOS || rv->minz > pz + ARROYO_LEJOS) continue;
        for (int k = 1; k + 1 < rv->n; k++) {
            float x = rv->x[k], z = rv->z[k], dx = x - px, dz = z - pz, lejos = sqrtf(dx * dx + dz * dz) / 500.0f;
            if (dx * dx + dz * dz > ARROYO_LEJOS * ARROYO_LEJOS || 1.0f + lejos >= best || !bridge_spot_free(w, x, z)) continue;
            WaterKind wk;
            float wl = world_water(w, x, z, 0.0f, &wk);
            if (wl < -1e8f || wk != WATER_RIVER || world_height(w, x, z) > wl) continue;
            float fx = rv->x[k + 1] - rv->x[k - 1], fz = rv->z[k + 1] - rv->z[k - 1], l = sqrtf(fx * fx + fz * fz) + 1e-6f;
            float ux = -fz / l, uz = fx / l; // de orilla a orilla
            // Gana el completo menos estirado y mas cerca del pueblo (cada 50 m pesan como estirarlo un 10 %); si no
            // cabe en ninguno (una quebrada), el puente de modulos mas corto: las rampas arriba y los tramos.
            PuenteLargo p;
            float nota;
            if (completo_cabe(w, x, z, ux, uz, wl, &p)) {
                nota = p.pieza[0].stretch + lejos;
            } else {
                float luz = ARROYO_LUZ;
                if (ARROYO_MODULOS + lejos >= best) continue;
                probar_cruce(w, x, z, ux, uz, WATER_RIVER, &luz, &p);
                if (luz >= ARROYO_LUZ) continue;
                nota = ARROYO_MODULOS + luz / ARROYO_LUZ + lejos;
            }
            if (nota < best) best = nota, *out = p;
        }
    }
    return best < 1e8f;
}
