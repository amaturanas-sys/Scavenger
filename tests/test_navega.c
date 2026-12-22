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

// Un angulo llevado a (-pi, pi].
static float angulo(float a) {
    while (a > 3.14159265f) a -= 6.28318531f;
    while (a <= -3.14159265f) a += 6.28318531f;
    return a;
}

// El casco de la nave de p entero en el agua de su amarre: la proa, la popa y los costados, con fondo bajo el calado.
static bool casco_en_el_agua(const World *w, const NavegaPuesto *p) {
    const NaveForma *f = navega_forma(p->nave);
    float fx = sinf(p->bote_yaw), fz = cosf(p->bote_yaw), sx = -fz, sz = fx; // la proa y estribor
    const float P[4][2] = { { 0.45f, 0.0f }, { -0.45f, 0.0f }, { 0.0f, 0.45f }, { 0.0f, -0.45f } };
    for (int i = 0; i < 4; i++) {
        float x = p->bote_x + fx * P[i][0] * f->largo + sx * P[i][1] * f->manga;
        float z = p->bote_z + fz * P[i][0] * f->largo + sz * P[i][1] * f->manga;
        WaterKind wk;
        float wl = world_water(w, x, z, 0.0f, &wk);
        if (wk != p->amarre.agua || wl - world_height(w, x, z) < NAVEGA_PROF_MIN + f->calado - 1e-3f) return false;
    }
    return true;
}

// Las naves del PR #207 (tools/modelos/naves.py, src/sim/naves.inc): su forma, la de cada lugar y su amarre.
static void probar_naves(void) {
    CHECK(navega_forma(NAVE_COUNT) == NULL && navega_forma((NaveTipo)-1) == NULL);
    for (int t = 0; t < NAVE_COUNT; t++) {
        const NaveForma *f = navega_forma((NaveTipo)t);
        CHECK(f && strncmp(f->id, "vehiculo.agua.nave_", 19) == 0);
        if (!f) continue;
        CHECK(f->largo > 6.0f && f->manga > 1.5f && f->calado > 0.0f && f->calado < 0.3f);
        // Los remeros, dentro del casco, en sus bancos y en dos filas; el timonel, detras de todos.
        CHECK(f->asientos >= 2 && f->asientos <= NAVE_ASIENTOS_MAX);
        int estribor = 0, babor = 0;
        for (int i = 0; i < f->asientos; i++) {
            const float *a = f->asiento[i];
            CHECK(fabsf(a[0]) < 0.5f * f->largo && a[1] > f->calado + 0.3f && fabsf(a[2]) < 0.5f * f->manga);
            CHECK(fabsf(a[2]) >= 0.2f && a[0] > f->timon[0] + 0.5f);
            estribor += a[2] > 0.0f, babor += a[2] < 0.0f;
        }
        CHECK(estribor > 0 && babor > 0);
        CHECK(fabsf(f->timon[0]) < 0.5f * f->largo && f->timon[2] == 0.0f);
    }
    // La de escudos en los puertos, la larga en el mar y la de carga en los lagos y el canal.
    NavegaAmarre puerto = { 0, 0, 0, 1, WATER_SEA, 3 }, mar = { 0, 0, 0, 1, WATER_SEA, -1 };
    NavegaAmarre lago = { 0, 0, 0, 1, WATER_LAKE, -1 }, canal = { 0, 0, 0, 1, WATER_CANAL, -1 };
    CHECK(navega_nave(&puerto) == NAVE_ESCUDOS && navega_nave(&mar) == NAVE_LARGA);
    CHECK(navega_nave(&lago) == NAVE_CARGA && navega_nave(&canal) == NAVE_CARGA);
    // En los puertos, la nave entera en el agua (casi siempre); si no cabe, el medio como antes. La quilla, bajo el agua
    // lo que dice su calado (con el vaiven), y amarrada mira a donde la dejo el amarre.
    static World w;
    static const unsigned semillas[3] = { 1206u, 42u, 7u };
    int puestos = 0, enteras = 0;
    for (int si = 0; si < 3; si++) {
        world_generate(&w, semillas[si]);
        NavegaAmarre a[NAVEGA_PUESTOS_MAX];
        int na = navega_amarres_sitio(&w, a, NAVEGA_PUESTOS_MAX);
        for (int i = 0; i < na; i++) {
            NavegaPuesto p;
            if (!navega_puesto(&w, &a[i], w.seed ^ (uint32_t)(i + 1) * 0x9E3779B1u, &p)) continue;
            puestos++;
            CHECK(p.nave == NAVE_ESCUDOS);
            if (p.entera) {
                enteras++;
                CHECK(casco_en_el_agua(&w, &p));
            }
            NavegaEstado e;
            navega_estado(&w, &p, 0.0f, 3.0f, &e);
            const NaveForma *f = navega_forma(p.nave);
            CHECK(e.valido && !e.en_bote && e.nave == p.nave && fabsf(e.bote_yaw - p.bote_yaw) < 1e-5f);
            CHECK(fabsf(e.bote_y - (p.bote_y - f->calado)) <= 0.031f);
        }
    }
    CHECK(puestos > 0 && enteras * 4 >= puestos * 3);
    // En los muelles del canal, la de carga; entera donde cabe (al costado, atravesada o mas alla de la punta).
    const World *cw = world_for_seed(1206u);
    float cx[WORLD_CANAL_PIERS], cz[WORLD_CANAL_PIERS], cux[WORLD_CANAL_PIERS], cuz[WORLD_CANAL_PIERS];
    int nc = world_canal_piers(cw, cx, cz, cux, cuz, WORLD_CANAL_PIERS), canal_enteras = 0;
    for (int i = 0; i < nc; i++) {
        NavegaAmarre ca = { cx[i], cz[i], cux[i], cuz[i], WATER_CANAL, -1 };
        NavegaPuesto p;
        if (!navega_puesto(cw, &ca, 2u, &p)) continue;
        CHECK(p.nave == NAVE_CARGA);
        if (p.entera) {
            canal_enteras++;
            CHECK(casco_en_el_agua(cw, &p));
            // Lejos del tablero del muelle: el casco no se le mete encima.
            float dx = p.bote_x - cx[i], dz = p.bote_z - cz[i], along = dx * cux[i] + dz * cuz[i];
            float side = fabsf(-dx * cuz[i] + dz * cux[i]);
            CHECK(along > NAVEGA_MUELLE_PUNTA || side > NAVEGA_MUELLE_LADO + 0.25f * navega_forma(p.nave)->manga);
        }
    }
    printf("naves: %d de %d puertos y %d de %d muelles del canal con el casco entero en el agua\n", enteras, puestos,
           canal_enteras, nc);
}

// Con el hielo (v0.18.10), en los puertos y los muelles del canal: desde NAVEGA_HIELO en su amarre, la nave queda varada
// a cualquier hora, en su amarre, con la quilla un poco mas arriba, torcida y ladeada (unas a estribor y otras a babor),
// la proa algo arriba y sin nadie; con menos hielo, la jornada de siempre. Siempre igual para la misma nave.
static void probar_varadas(void) {
    const World *w = world_for_seed(1206u);
    NavegaAmarre a[NAVEGA_PUESTOS_MAX];
    int na = navega_amarres_sitio(w, a, NAVEGA_PUESTOS_MAX), varadas = 0, estribor = 0, babor = 0;
    float cx[WORLD_CANAL_PIERS], cz[WORLD_CANAL_PIERS], cux[WORLD_CANAL_PIERS], cuz[WORLD_CANAL_PIERS];
    int nc = world_canal_piers(w, cx, cz, cux, cuz, WORLD_CANAL_PIERS);
    for (int i = 0; i < nc && na < NAVEGA_PUESTOS_MAX; i++) a[na++] = (NavegaAmarre){ cx[i], cz[i], cux[i], cuz[i], WATER_CANAL, -1 };
    float light = clock_daylight_seconds(1);
    for (int i = 0; i < na; i++) {
        NavegaPuesto p;
        if (!navega_puesto(w, &a[i], w->seed ^ (uint32_t)(i + 1) * 0x9E3779B1u, &p)) continue;
        const NaveForma *f = navega_forma(p.nave);
        const float horas[3] = { 0.0f, light * 0.5f, light * (NAVEGA_SALIDA + NAVEGA_VIAJE * 0.5f) }; // noche, pesca, de camino
        for (int h = 0; h < 3; h++) {
            NavegaEstado e, sin_hielo, otra;
            navega_estado(w, &p, horas[h], 2.0f, &e);
            sin_hielo = e;
            navega_varar(&p, NAVEGA_HIELO - 0.01f, &sin_hielo);
            CHECK(memcmp(&sin_hielo, &e, sizeof e) == 0 && !e.varada);
            otra = e;
            navega_varar(&p, NAVEGA_HIELO, &e);
            navega_varar(&p, 1.0f, &otra);
            CHECK(e.valido && e.varada && !e.en_bote && !e.remando && !e.pescando);
            CHECK(fabsf(e.bote_x - p.bote_x) < 1e-4f && fabsf(e.bote_z - p.bote_z) < 1e-4f && fabsf(angulo(e.bote_yaw - p.bote_yaw)) <= 0.2f + 1e-4f);
            CHECK(fabsf(e.bote_y - (p.bote_y - f->calado + NAVEGA_VARADA_SUBE)) < 1e-4f);
            CHECK(fabsf(e.escora) >= 0.12f - 1e-4f && fabsf(e.escora) <= 0.22f + 1e-4f && e.cabeceo >= 0.04f - 1e-4f && e.cabeceo <= 0.08f + 1e-4f);
            CHECK(memcmp(&e, &otra, sizeof e) == 0);
            if (h == 0) varadas++, estribor += e.escora > 0.0f, babor += e.escora < 0.0f;
        }
    }
    NavegaPuesto nada = { 0 };
    NavegaEstado vacio = { 0 };
    navega_varar(&nada, 1.0f, &vacio);
    CHECK(!vacio.varada && !vacio.valido);
    CHECK(varadas > 0 && estribor > 0 && babor > 0);
    printf("varadas: %d naves en el hielo, %d ladeadas a estribor y %d a babor\n", varadas, estribor, babor);
}

// La mercante de un puesto, con su casco entero en el agua (las cuatro puntas y el medio, con fondo bajo el calado).
static bool mercante_en_el_agua(const World *w, const NavegaMercante *m, WaterKind agua) {
    const NaveForma *f = navega_forma(m->nave);
    float fx = sinf(m->yaw), fz = cosf(m->yaw);
    const float P[5][2] = { { 0.0f, 0.0f }, { 0.45f, 0.0f }, { -0.45f, 0.0f }, { 0.0f, 0.45f }, { 0.0f, -0.45f } };
    for (int i = 0; i < 5; i++) {
        float x = m->x + fx * P[i][0] * f->largo - fz * P[i][1] * f->manga, z = m->z + fz * P[i][0] * f->largo + fx * P[i][1] * f->manga;
        WaterKind wk;
        float wl = world_water(w, x, z, 0.0f, &wk);
        if (wk != agua || wl - world_height(w, x, z) < NAVEGA_PROF_MIN + f->calado - 1e-3f) return false;
    }
    return true;
}

// Las naves mercantes (v0.18.11), en los puertos y en los muelles del canal de tres mundos:
//  - amarrada junto a la nave del lugar, sin encimarse con ella ni con el muelle, con el casco entero en el agua; llega
//    por la misma agua, desde lejos;
//  - el calendario: cada 3 dias en un puerto y cada 5 en un muelle; llega remando al alba, queda amarrada esa noche y se
//    va remando a la mañana siguiente; la misma visita de punta a punta, y otra la vez siguiente;
//  - sus marineros: de 1 a 3 en un puerto y de 0 a 1 en un muelle, con nombres distintos y su precio; siempre los mismos.
static void probar_mercantes(void) {
    static World w;
    static const unsigned semillas[3] = { 1206u, 42u, 7u };
    int puestos = 0, mercantes = 0, muelles = 0, visitas = 0, contados[2][4] = { { 0 } };
    for (int si = 0; si < 3; si++) {
        world_generate(&w, semillas[si]);
        NavegaAmarre a[NAVEGA_PUESTOS_MAX];
        int na = navega_amarres_sitio(&w, a, NAVEGA_PUESTOS_MAX);
        float cx[WORLD_CANAL_PIERS], cz[WORLD_CANAL_PIERS], cux[WORLD_CANAL_PIERS], cuz[WORLD_CANAL_PIERS];
        int nc = world_canal_piers(&w, cx, cz, cux, cuz, WORLD_CANAL_PIERS);
        for (int i = 0; i < nc && na < NAVEGA_PUESTOS_MAX; i++) a[na++] = (NavegaAmarre){ cx[i], cz[i], cux[i], cuz[i], WATER_CANAL, -1 };
        for (int i = 0; i < na; i++) {
            NavegaPuesto p;
            if (!navega_puesto(&w, &a[i], w.seed ^ (uint32_t)(i + 1) * 0x9E3779B1u, &p)) continue;
            puestos++;
            NavegaMercante m, m2;
            if (!navega_mercante(&w, &p, &m)) continue;
            CHECK(navega_mercante(&w, &p, &m2) && memcmp(&m, &m2, sizeof m) == 0);
            CHECK(m.clave != 0u && m.clave == navega_clave(&a[i]) && m.muelle == (a[i].site < 0));
            CHECK(m.nave == (m.muelle ? NAVE_CARGA : NAVE_LARGA));
            mercantes++, muelles += m.muelle;
            const NaveForma *f = navega_forma(m.nave), *g = navega_forma(p.nave);
            CHECK(mercante_en_el_agua(&w, &m, a[i].agua));
            // Sin encimarse con la nave del lugar: a su costado o en fila, con lugar entre las dos.
            float fx = sinf(p.bote_yaw), fz = cosf(p.bote_yaw), dx = m.x - p.bote_x, dz = m.z - p.bote_z;
            float al = fabsf(dx * fx + dz * fz), st = fabsf(-dx * fz + dz * fx);
            CHECK(st >= 0.5f * (f->manga + g->manga) + 1.0f || al >= 0.5f * (f->largo + g->largo) + 1.0f);
            if (m.muelle) { // ni sobre el tablero del muelle: el medio y las puntas, fuera de su franja
                float ul = sqrtf(a[i].ux * a[i].ux + a[i].uz * a[i].uz), ux = a[i].ux / ul, uz = a[i].uz / ul, mf = sinf(m.yaw), mz = cosf(m.yaw);
                for (int e = -1; e <= 1; e++) {
                    float px = m.x + mf * 0.45f * (float)e * f->largo - a[i].x, pz = m.z + mz * 0.45f * (float)e * f->largo - a[i].z;
                    float along = px * ux + pz * uz, side = fabsf(-px * uz + pz * ux);
                    CHECK(!(along > 0.0f && along < NAVEGA_MUELLE_PUNTA && side < NAVEGA_MUELLE_LADO));
                }
            }
            // De donde llega: lejos, por la misma agua y con fondo.
            float lx = m.lejos_x - m.x, lz = m.lejos_z - m.z, ll = sqrtf(lx * lx + lz * lz);
            CHECK(ll >= 25.0f - 1e-3f && ll <= MERCANTE_LEJOS + 1e-3f);
            bool por_agua = true;
            for (float d = 0.0f; d <= ll && por_agua; d += 2.0f) {
                WaterKind wk;
                float x = m.x + lx * d / ll, z = m.z + lz * d / ll, wl = world_water(&w, x, z, 0.0f, &wk);
                por_agua = wk == a[i].agua && wl - world_height(&w, x, z) >= NAVEGA_PROF_MIN + f->calado - 0.05f;
            }
            CHECK(por_agua);
            // El calendario, en 30 dias.
            int cada = m.muelle ? MERCANTE_CADA_MUELLE : MERCANTE_CADA_PUERTO, ultimo = -100;
            uint32_t visita_antes = 0u;
            for (int dia = 1; dia <= 30; dia++) {
                float t0 = (float)(dia - 1) * GAME_SECONDS_PER_DAY, luz = clock_daylight_seconds(dia);
                MercanteEstado alba, medio, noche, manana, sale, tarde;
                navega_mercante_estado(&m, t0 + luz * 0.05f, 0.0f, &alba);
                navega_mercante_estado(&m, t0 + luz * 0.5f, 0.0f, &medio);
                navega_mercante_estado(&m, t0 + luz + 60.0f, 0.0f, &noche);
                if (!medio.visible) {
                    CHECK(!medio.amarrada && !noche.visible);
                    continue;
                }
                visitas++;
                if (ultimo > 0) CHECK(dia - ultimo == cada);
                ultimo = dia;
                CHECK(alba.visible && alba.remando && !alba.amarrada && alba.visita == medio.visita);
                CHECK(medio.amarrada && !medio.remando && fabsf(medio.x - m.x) < 1e-3f && fabsf(medio.z - m.z) < 1e-3f && medio.yaw == m.yaw);
                CHECK(fabsf(medio.y - (m.y - f->calado)) <= 0.031f);
                CHECK(noche.amarrada && noche.visita == medio.visita && medio.visita != 0u && medio.visita != visita_antes);
                visita_antes = medio.visita;
                float t1 = (float)dia * GAME_SECONDS_PER_DAY, luz1 = clock_daylight_seconds(dia + 1);
                navega_mercante_estado(&m, t1 + luz1 * 0.03f, 0.0f, &manana);
                navega_mercante_estado(&m, t1 + luz1 * (MERCANTE_SE_VA + 0.5f * MERCANTE_LLEGA), 0.0f, &sale);
                navega_mercante_estado(&m, t1 + luz1 * 0.5f, 0.0f, &tarde);
                CHECK(manana.amarrada && manana.visita == medio.visita);
                CHECK(sale.visible && sale.remando && sale.visita == medio.visita && !tarde.visible);
                // Sus marineros.
                Marinero mar[MARINEROS_MAX], mar2[MARINEROS_MAX];
                int nm = navega_marineros(&m, medio.visita, mar, MARINEROS_MAX);
                CHECK(navega_marineros(&m, medio.visita, mar2, MARINEROS_MAX) == nm && memcmp(mar, mar2, sizeof(Marinero) * (size_t)nm) == 0);
                CHECK(m.muelle ? nm >= 0 && nm <= 1 : nm >= 1 && nm <= 3);
                contados[m.muelle][nm]++;
                for (int k = 0; k < nm; k++) {
                    CHECK(mar[k].nombre && mar[k].nombre[0] && (m.muelle ? mar[k].precio >= 30 && mar[k].precio <= 50 : mar[k].precio >= 40 && mar[k].precio <= 70));
                    CHECK((mar[k].rasgos & (mar[k].rasgos - 1u)) == 0u); // a lo sumo un rasgo
                    for (int j = 0; j < k; j++) CHECK(strcmp(mar[k].nombre, mar[j].nombre) != 0);
                }
            }
        }
    }
    CHECK(mercantes > 0 && muelles > 0 && mercantes * 4 >= puestos * 3 && visitas > 0);
    CHECK(contados[0][1] + contados[0][2] + contados[0][3] > 0 && contados[0][3] > 0 && contados[1][0] > 0 && contados[1][1] > 0);
    printf("mercantes: %d de %d puestos (%d en muelles), %d visitas; marineros en los puertos 1/2/3: %d/%d/%d, en los muelles 0/1: %d/%d\n",
           mercantes, puestos, muelles, visitas, contados[0][1], contados[0][2], contados[0][3], contados[1][0], contados[1][1]);
}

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
    // Los muelles del canal del bosque, puestos por el mundo (world_canal_piers) en la orilla interior: el bote,
    // en el agua del canal; el pescador sale a pescar a lo largo del canal, por agua, y vuelve.
    const World *cw = world_for_seed(1206u);
    float cpx[WORLD_CANAL_PIERS], cpz[WORLD_CANAL_PIERS], cpux[WORLD_CANAL_PIERS], cpuz[WORLD_CANAL_PIERS];
    float cpx2[WORLD_CANAL_PIERS], cpz2[WORLD_CANAL_PIERS], cpux2[WORLD_CANAL_PIERS], cpuz2[WORLD_CANAL_PIERS];
    int ncp = world_canal_piers(cw, cpx, cpz, cpux, cpuz, WORLD_CANAL_PIERS);
    int ncp2 = world_canal_piers(cw, cpx2, cpz2, cpux2, cpuz2, WORLD_CANAL_PIERS);
    CHECK(ncp > 0 && ncp <= WORLD_CANAL_PIERS && ncp == ncp2);
    CHECK(memcmp(cpx, cpx2, sizeof(float) * (size_t)ncp) == 0 && memcmp(cpz, cpz2, sizeof(float) * (size_t)ncp) == 0);
    for (int i = 0; i < ncp; i++) {
        // La punta de tierra, en la orilla baja del canal; el agua honda, hacia (ux, uz).
        WaterKind wk;
        float wl = world_water(cw, cpx[i], cpz[i], 0.0f, &wk), g = world_height(cw, cpx[i], cpz[i]);
        CHECK(wk == WATER_CANAL && g >= wl + 0.05f && g <= wl + 1.2f);
        float fx = cpx[i] + cpux[i] * 9.5f, fz = cpz[i] + cpuz[i] * 9.5f;
        WaterKind fk;
        float fw = world_water(cw, fx, fz, 0.0f, &fk);
        CHECK(fk == WATER_CANAL && fw > world_height(cw, fx, fz) + 0.5f);
        NavegaAmarre ca = { cpx[i], cpz[i], cpux[i], cpuz[i], WATER_CANAL, -1 };
        NavegaPuesto cp;
        CHECK(navega_puesto(cw, &ca, 2u, &cp));
        if (!cp.valido) continue;
        WaterKind bk;
        float bw = world_water(cw, cp.bote_x, cp.bote_z, 0.0f, &bk);
        CHECK(bk == WATER_CANAL && bw > world_height(cw, cp.bote_x, cp.bote_z) + NAVEGA_PROF_MIN);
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
        CHECK(fabsf(cp.muelle_y - (bw + 0.35f)) < 1e-3f);
    }
    probar_naves();
    probar_varadas();
    probar_mercantes();
    printf("%d comprobaciones, %d fallos\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
