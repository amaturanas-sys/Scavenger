#include "naufragios.h"

#include <math.h>
#include <stddef.h>

#include "ancient.h"
#include "buildkit.h"
#include "murallas.h"
#include "quemadas.h"
#include "rng.h"

#define PI_N 3.14159265f

// En seco con el agua alta (como los naufragios: WORLD_WRECK_FLOOD).
static bool seco(const World *w, float x, float z) { return world_water(w, x, z, WORLD_WRECK_FLOOD, NULL) < world_height(w, x, z) - 0.05f; }

static bool lejos_de(const Resto *r, int n, float x, float z, float d) {
    for (int i = 0; i < n; i++)
        if ((r[i].x - x) * (r[i].x - x) + (r[i].z - z) * (r[i].z - z) < d * d) return false;
    return true;
}

const char *naufragio_pieza_id(WreckKind k) {
    static const char *const ID[WRECK_KINDS] = { "utileria.naufragio.casco", "utileria.naufragio.tramo", "utileria.naufragio.pecio",
                                                 "utileria.naufragio.anforas" };
    return ID[(unsigned)k < WRECK_KINDS ? k : 0];
}

bool naufragio_anforas(const World *w, const Wreck *wr, float *x, float *z, float *yaw) {
    Rng r;
    rng_seed(&r, wr->seed ^ 0xA2F0A5u);
    if ((wr->kind != WRECK_CASCO && wr->kind != WRECK_PECIO) || rng_float(&r) >= 0.5f) return false;
    // A un extremo de la pieza (que mide hasta 7 m de largo), corrida hacia la tierra; si ahi hay agua, al otro.
    float lado = rng_float(&r) < 0.5f ? 1.0f : -1.0f, giro = rng_float(&r) * 2.0f * PI_N;
    for (int k = 0; k < 2; k++, lado = -lado) {
        float ax = wr->x + cosf(wr->yaw) * lado * 4.6f - wr->ux * 1.2f, az = wr->z - sinf(wr->yaw) * lado * 4.6f - wr->uz * 1.2f;
        if (!seco(w, ax, az)) continue;
        *x = ax, *z = az, *yaw = giro;
        return true;
    }
    return false;
}

int naufragio_restos(const World *w, const Wreck *wr, Resto *out, int max) {
    Rng r;
    rng_seed(&r, wr->seed ^ 0x5E51E705u);
    float u = rng_float(&r);
    int n = u < 0.1f ? 0 : u < 0.45f ? 1 : u < 0.8f ? 2 : 3, hechos = 0; // ninguno, uno de cada diez
    float tierra = atan2f(-wr->ux, -wr->uz); // hacia la tierra (como el jugador: 0 es +z)
    for (int k = 0; k < n && hechos < max; k++)
        for (int t = 0; t < 12; t++) { // del lado de la tierra (a 55 grados), pasada la borda; en seco y separados
            float a = tierra + (rng_float(&r) - 0.5f) * 1.9f, d = 3.0f + rng_float(&r) * 2.5f;
            float x = wr->x + sinf(a) * d, z = wr->z + cosf(a) * d;
            if (!seco(w, x, z) || !lejos_de(out, hechos, x, z, 1.6f)) continue;
            out[hechos++] = (Resto){ x, z, rng_float(&r) * 2.0f * PI_N, rng_range(&r, RESTOS_POSTURAS) };
            break;
        }
    return hechos;
}

int naufragio_botin(const World *w, const Wreck *wr, CaveLoot *out, int max) {
    static const char *const METAL[3] = { "utileria.material.lingote_cobre", "utileria.material.estano", "utileria.material.bronce" };
    static const char *const JOYA[4][3] = {
        { "accesorio.anillo.bronce", "accesorio.anillo.plata", "accesorio.anillo.oro" },
        { "accesorio.brazalete.bronce", "accesorio.brazalete.plata", "accesorio.brazalete.oro" },
        { "accesorio.collar.bronce", "accesorio.collar.plata", "accesorio.collar.oro" },
        { "accesorio.aretes.bronce", "accesorio.aretes.plata", "accesorio.aretes.oro" },
    };
    Rng r;
    rng_seed(&r, wr->seed ^ 0xB0717Au);
    bool mar = wr->shore == WRECK_SEA;
    CaveLoot all[NAUFRAGIO_BOTIN];
    int n = 0;
    all[n++] = (CaveLoot){ "utileria.material.plata", mar ? 12 + rng_range(&r, 29) : 6 + rng_range(&r, 15) }; // la moneda (SILVER_ID)
    if (wr->kind == WRECK_PECIO) all[n++] = (CaveLoot){ METAL[0], 2 + rng_range(&r, 4) }; // los lingotes de su carga
    else if (rng_float(&r) < 0.5f) all[n++] = (CaveLoot){ METAL[rng_range(&r, 3)], 1 + rng_range(&r, 3) };
    if (rng_float(&r) < (mar ? 0.6f : 0.4f)) {
        const char *gema = !mar ? "utileria.gema.ambar" : rng_float(&r) < 0.5f ? "utileria.gema.perla" : "utileria.gema.coral";
        all[n++] = (CaveLoot){ gema, 1 + rng_range(&r, 2) };
    }
    if (rng_float(&r) < 0.5f) {
        float m = rng_float(&r);
        int metal = m < 0.55f ? 0 : m < 0.88f ? 1 : 2;
        all[n++] = (CaveLoot){ JOYA[rng_range(&r, 4)][metal], 1 };
    }
    Resto rs[NAUFRAGIO_RESTOS];
    if (naufragio_restos(w, wr, rs, NAUFRAGIO_RESTOS) > 0) { // lo de bronce de uno de los muertos
        if (rng_float(&r) < 0.5f) all[n++] = (CaveLoot){ "armadura.casco.bronce", 1 };
        if (rng_float(&r) < 0.35f) all[n++] = (CaveLoot){ "arma.corta.sable_bronce", 1 };
    }
    int k = 0;
    for (; k < n && k < max; k++) out[k] = all[k];
    return k;
}

// ¿Cabe un resto en (lx, lz) de la planta de un asentamiento antiguo? A mas de un metro y medio de todo muro (lo que queda
// de el, lo caido a su pie y sus tramos de pie): en un cuarto, en el patio o en la calle.
static bool lejos_de_muros(const AncientPlan *p, float lx, float lz) {
    static const float DX[9] = { 0.0f, 1.4f, -1.4f, 0.0f, 0.0f, 1.0f, 1.0f, -1.0f, -1.0f };
    static const float DZ[9] = { 0.0f, 0.0f, 0.0f, 1.4f, -1.4f, 1.0f, -1.0f, 1.0f, -1.0f };
    for (int k = 0; k < 9; k++)
        if (ancient_wall_at(p, lx + DX[k], lz + DZ[k])) return false;
    return true;
}

int restos_en_sitio(const World *w, int sitio, Resto *out, int max) {
    if (sitio < 0 || sitio >= w->site_count) return 0;
    const WorldSite *st = &w->sites[sitio];
    int lo, hi;
    switch (st->kind) { // cuantos
    case SITE_RUINED_FORT: lo = 3, hi = 6; break;
    case SITE_BURIED_CITY: lo = 2, hi = 4; break;
    case SITE_KURGAN: lo = 1, hi = 2; break;
    case SITE_ANCIENT_TOWN: lo = 2, hi = 4; break;
    default: return 0;
    }
    // Lo que se alza en el sitio, para no tender a nadie encima: las piezas de la fortaleza y la planta del asentamiento.
    Muralla m;
    AncientPlan plan;
    if (st->kind == SITE_RUINED_FORT && !muralla_sitio(w, sitio, &m)) return 0;
    if (st->kind == SITE_ANCIENT_TOWN) ancient_plan(&plan, bk_variant_seed(BK_RUIN_TOWN, st->region, bk_site_variant(st->x, st->z)));
    Rng r;
    rng_seed(&r, w->seed ^ ((uint32_t)sitio * 2654435761u) ^ 0x0C0F1Au);
    int n = lo + rng_range(&r, hi - lo + 1), hechos = 0;
    float c = cosf(st->yaw), s = sinf(st->yaw);
    for (int k = 0; k < n && hechos < max; k++)
        for (int t = 0; t < 16; t++) {
            float a = rng_float(&r) * 2.0f * PI_N, u = rng_float(&r), x = st->x, z = st->z;
            switch (st->kind) {
            case SITE_KURGAN: // afuera del anillo de piedras del tumulo (de 10,5 m)
            case SITE_BURIED_CITY: { // afuera de la ciudad (la arena tapa sus calles)
                float d = st->kind == SITE_KURGAN ? 11.5f + u * 3.0f : 17.5f + u * 5.5f;
                x += sinf(a) * d, z += cosf(a) * d;
                break;
            }
            case SITE_RUINED_FORT: { // en el patio o al pie de los muros, por fuera: los caidos del asedio
                float d = k % 2 ? 17.5f + u * 6.0f : 2.5f + u * 7.0f;
                x += sinf(a) * d, z += cosf(a) * d;
                break;
            }
            default: { // el asentamiento: en un cuarto, en el patio o en la calle, lejos de los muros
                float lx = (u - 0.5f) * 2.0f * (ANC_HALF - 2.0f), lz = (rng_float(&r) - 0.5f) * 2.0f * (ANC_HALF - 2.0f);
                if (!lejos_de_muros(&plan, lx, lz)) continue;
                x += lx * c + lz * s, z += -lx * s + lz * c; // como gira el dibujo (DrawModelEx)
                break;
            }
            }
            if (!seco(w, x, z) || !lejos_de(out, hechos, x, z, 1.8f)) continue;
            if (st->kind == SITE_RUINED_FORT) {
                SweepShape sh[4];
                float y = world_height(w, x, z);
                if (muralla_obstaculos(&m, x, z, y, 1.4f, sh, 4) > 0 || muralla_adarve(&m, x, z, y, NULL) > -1e8f) continue;
            }
            out[hechos++] = (Resto){ x, z, rng_float(&r) * 2.0f * PI_N, rng_range(&r, RESTOS_POSTURAS) };
            break;
        }
    return hechos;
}

bool quemada_cuerpo_esqueleto(uint32_t semilla, int i) {
    uint32_t h = (semilla ^ 0x5CE1E7u) + (uint32_t)i * 2654435761u;
    h ^= h >> 15, h *= 2246822519u, h ^= h >> 13;
    return (h & 3u) == 0u;
}

const QuemadaPostura *restos_postura(int postura) {
    static const int DE[RESTOS_POSTURAS] = { 8, 13, 12, 11, 9, 10, 0 }; // en quemada_postura
    return quemada_postura(DE[((postura % RESTOS_POSTURAS) + RESTOS_POSTURAS) % RESTOS_POSTURAS]);
}

const QuemadaPostura *restos_sentada(RestosSentada s) {
    static const QuemadaPostura S[RESTOS_SENTADAS] = { { "yacer_sentado", 0.25f, 0.0f }, { "yacer_encogido", 0.25f, 0.0f } };
    return &S[s >= 0 && s < RESTOS_SENTADAS ? s : 0];
}
