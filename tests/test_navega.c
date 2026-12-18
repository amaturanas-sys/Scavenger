// Pruebas de los botes y la gente que navega (src/sim/navega.h): arnes minimo, sin raylib ni archivos.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../src/sim/clock.h"
#include "../src/sim/flora.h"
#include "../src/sim/navega.h"
#include "../src/sim/world.h"

static int g_failed = 0, g_checks = 0;

#define CHECK(cond)                                                                 \
    do {                                                                            \
        g_checks++;                                                                 \
        if (!(cond)) {                                                              \
            g_failed++;                                                             \
            fprintf(stderr, "  FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
        }                                                                           \
    } while (0)

int main(void) {
    static World w;
    const unsigned seeds[] = { 1206u, 42u, 7u };
    int total_harbor = 0, total_valid = 0, reefs = 0;
    for (int si = 0; si < 3; si++) {
        world_generate(&w, seeds[si]);
        NavegaAmarre a[NAVEGA_PUESTOS_MAX];
        int na = navega_amarres_sitio(&w, a, NAVEGA_PUESTOS_MAX), harbors = 0;
        for (int i = 0; i < w.site_count; i++) harbors += w.sites[i].kind == SITE_HARBOR;
        CHECK(na == harbors && na > 0);
        for (int i = 0; i < na; i++) {
            NavegaPuesto p, q;
            uint32_t seed = w.seed ^ (uint32_t)(i + 1) * 0x9E3779B1u;
            CHECK(navega_puesto(&w, &a[i], seed, &p));
            CHECK(navega_puesto(&w, &a[i], seed, &q));
            CHECK(memcmp(&p, &q, sizeof p) == 0);
            if (!p.valido) continue;
            total_valid++;
            // El bote, en el agua del mar junto al embarcadero; el pescador espera en el muelle.
            WaterKind wk;
            float wl = world_water(&w, p.bote_x, p.bote_z, 0.0f, &wk), g = world_height(&w, p.bote_x, p.bote_z);
            CHECK(wk == WATER_SEA && wl > g + NAVEGA_PROF_MIN);
            // El arrecife: fondo del mar hasta FLORA_REEF_DEPTH.
            if (p.arrecife) {
                float dw = world_water(&w, p.dest_x, p.dest_z, 0.0f, &wk), dg = world_height(&w, p.dest_x, p.dest_z);
                CHECK(wk == WATER_SEA && dw > dg + 0.49f && dw - dg <= FLORA_REEF_DEPTH + 0.01f);
                reefs++;
            }
            // La jornada: de noche en el muelle, al mediodia pescando, al ocaso de vuelta.
            float light = clock_daylight_seconds(1);
            NavegaEstado e0, e1, e2, e3;
            navega_estado(&w, &p, 0.0f, 0.0f, &e0);
            navega_estado(&w, &p, light * 0.5f, 0.0f, &e1);
            navega_estado(&w, &p, light, 0.0f, &e2);
            navega_estado(&w, &p, light + 300.0f, 0.0f, &e3);
            CHECK(e0.valido && !e0.en_bote && fabsf(e0.bote_x - p.bote_x) < 1e-3f && fabsf(e0.bote_z - p.bote_z) < 1e-3f);
            CHECK(e1.valido && e1.en_bote && e1.pescando && !e1.remando);
            CHECK(fabsf(e1.bote_x - p.dest_x) < 1e-3f && fabsf(e1.bote_z - p.dest_z) < 1e-3f);
            CHECK(e2.valido && !e2.en_bote && !e2.pescando);
            CHECK(e3.valido && !e3.en_bote && fabsf(e3.bote_x - p.bote_x) < 1e-3f);
            CHECK(e1.hombre_y < e0.hombre_y && fabsf(e1.hombre_x - e1.bote_x) < 1e-3f);
            // De camino: rema, con el bote entre el muelle y el destino.
            NavegaEstado em;
            navega_estado(&w, &p, light * (NAVEGA_SALIDA + NAVEGA_VIAJE * 0.5f), 0.0f, &em);
            CHECK(em.valido && em.en_bote && em.remando && !em.pescando);
            CHECK((em.bote_x != p.bote_x && em.bote_x != p.dest_x) || (em.bote_z != p.bote_z && em.bote_z != p.dest_z));
        }
        total_harbor += harbors;
    }
    CHECK(total_valid == total_harbor && total_valid > 0);
    CHECK(reefs > 0);
    // Un muelle de lago: el bote, en el agua del lago; el pescador sale a pescar a lo hondo y vuelve.
    const World *lw = world_for_seed(1206u);
    int lake = -1;
    for (int i = 0; i < lw->lake_count; i++)
        if (!lw->lakes[i].oasis && (lake < 0 || lw->lakes[i].r > lw->lakes[lake].r)) lake = i;
    CHECK(lake >= 0);
    if (lake >= 0) {
        const Lake *l = &lw->lakes[lake];
        bool got = false;
        NavegaAmarre la = { 0 };
        for (float ang = 0.0f; ang < 6.2832f && !got; ang += 0.25f) {
            float dx = cosf(ang), dz = sinf(ang);
            for (float r = l->r * 0.6f; r < l->r * 1.8f && !got; r += 1.0f) {
                float x = l->x + dx * r, z = l->z + dz * r;
                WaterKind wk;
                float wl = world_water(lw, x, z, 0.0f, &wk);
                if (wk == WATER_LAKE && wl > world_height(lw, x, z) + 0.1f) continue; // aun en el agua
                float inx = l->x - x, inz = l->z - z, il = sqrtf(inx * inx + inz * inz) + 1e-4f;
                inx /= il, inz /= il;
                float tx = x + inx * 8.0f, tz = z + inz * 8.0f;
                WaterKind wk2;
                float wl2 = world_water(lw, tx, tz, 0.0f, &wk2);
                if (wk2 == WATER_LAKE && wl2 > world_height(lw, tx, tz) + 0.6f) {
                    la = (NavegaAmarre){ x, z, inx, inz, WATER_LAKE, -1 };
                    got = true;
                }
            }
        }
        CHECK(got);
        if (got) {
            NavegaPuesto lp;
            CHECK(navega_puesto(lw, &la, 1u, &lp));
            if (lp.valido) {
                WaterKind wk;
                float wl = world_water(lw, lp.bote_x, lp.bote_z, 0.0f, &wk);
                CHECK(wk == WATER_LAKE && wl > world_height(lw, lp.bote_x, lp.bote_z) + NAVEGA_PROF_MIN);
                CHECK(!lp.arrecife);
                float light = clock_daylight_seconds(1);
                NavegaEstado e;
                navega_estado(lw, &lp, light * 0.5f, 0.0f, &e);
                CHECK(e.valido && e.en_bote && e.pescando);
                WaterKind dk;
                float dw = world_water(lw, lp.dest_x, lp.dest_z, 0.0f, &dk);
                CHECK(dk == WATER_LAKE && dw > world_height(lw, lp.dest_x, lp.dest_z) + 0.3f);
                CHECK(fabsf(lp.dest_x - lp.bote_x) + fabsf(lp.dest_z - lp.bote_z) > 1.0f);
            }
        }
    }
    // Un muelle del canal del bosque: el bote, en el agua del canal; el pescador sale a pescar a lo
    // largo del canal, por agua, y vuelve.
    const World *cw = world_for_seed(1206u);
    bool cgot = false;
    NavegaAmarre ca = { 0 };
    for (float th = -2.75f; th <= -1.95f && !cgot; th += 0.02f) {
        float ux = cosf(th), uz = sinf(th); // radial hacia afuera, hacia el borde del mundo
        float deep_r = 0.0f;
        for (float r = 2000.0f; r < 4700.0f; r += 4.0f) {
            WaterKind wk;
            float wl = world_water(cw, ux * r, uz * r, 0.0f, &wk);
            if (wk == WATER_CANAL && wl > world_height(cw, ux * r, uz * r) + 0.8f) {
                deep_r = r;
                break;
            }
        }
        if (deep_r <= 0.0f) continue;
        for (float r = deep_r; r > 1000.0f && !cgot; r -= 1.0f) {
            float x = ux * r, z = uz * r;
            WaterKind wk;
            float wl = world_water(cw, x, z, 0.0f, &wk), h = world_height(cw, x, z);
            if (wk != WATER_CANAL || h < wl + 0.05f || h > wl + 1.2f) continue;
            bool deep = true;
            for (int q = 0; q < 3 && deep; q++) {
                float d = 3.5f + 3.0f * (float)q, qx = x + ux * d, qz = z + uz * d;
                WaterKind qk;
                float qw = world_water(cw, qx, qz, 0.0f, &qk);
                deep = qk == WATER_CANAL && qw > world_height(cw, qx, qz) + 0.5f;
            }
            if (deep) ca = (NavegaAmarre){ x, z, ux, uz, WATER_CANAL, -1 }, cgot = true;
        }
    }
    CHECK(cgot);
    if (cgot) {
        NavegaPuesto cp;
        CHECK(navega_puesto(cw, &ca, 2u, &cp));
        if (cp.valido) {
            WaterKind wk;
            float wl = world_water(cw, cp.bote_x, cp.bote_z, 0.0f, &wk);
            CHECK(wk == WATER_CANAL && wl > world_height(cw, cp.bote_x, cp.bote_z) + NAVEGA_PROF_MIN);
            CHECK(!cp.arrecife);
            WaterKind dk;
            float dw = world_water(cw, cp.dest_x, cp.dest_z, 0.0f, &dk);
            CHECK(dk == WATER_CANAL && dw > world_height(cw, cp.dest_x, cp.dest_z) + 0.3f);
            CHECK(fabsf(cp.dest_x - cp.bote_x) + fabsf(cp.dest_z - cp.bote_z) > 4.0f);
            // El camino, por agua del canal.
            float sx = cp.dest_x - cp.bote_x, sz = cp.dest_z - cp.bote_z, sl = sqrtf(sx * sx + sz * sz), path = sl > 0.0f;
            for (float d = 0.0f; d <= sl && path; d += 2.0f) {
                float x = cp.bote_x + sx * (d / sl), z = cp.bote_z + sz * (d / sl);
                WaterKind pk;
                float pw = world_water(cw, x, z, 0.0f, &pk);
                path = pk == WATER_CANAL && pw > world_height(cw, x, z) + NAVEGA_PROF_MIN - 0.02f;
            }
            CHECK(path);
            float light = clock_daylight_seconds(1);
            NavegaEstado e;
            navega_estado(cw, &cp, light * 0.5f, 0.0f, &e);
            CHECK(e.valido && e.en_bote && e.pescando);
            CHECK(fabsf(cp.muelle_y - (wl + 0.35f)) < 1e-3f);
        }
    }
    printf("%d comprobaciones, %d fallos\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
