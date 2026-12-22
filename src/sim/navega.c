#include "navega.h"

#include <math.h>
#include <string.h>

#include "clock.h"
#include "flora.h"
#include "troop.h"

#define PI_N 3.14159265f

// La honda del agua en (x, z): >= 0 si hay agua, muy negativo si no. kind: su clase.
static float depth_at(const World *w, float x, float z, WaterKind *kind) {
    WaterKind wk = WATER_NONE;
    float wl = world_water(w, x, z, 0.0f, &wk), h = world_height(w, x, z);
    if (kind) *kind = wk;
    return wl > -1e8f ? wl - h : -1e9f;
}

// El agua de (x0, z0) a (x1, z1) es la misma y honda (el bote no cruza tierra).
static bool water_path(const World *w, float x0, float z0, float x1, float z1, WaterKind aq, float min_depth) {
    float dx = x1 - x0, dz = z1 - z0, l = sqrtf(dx * dx + dz * dz);
    int n = (int)(l / 2.0f) + 1;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / (float)n;
        WaterKind wk;
        float d = depth_at(w, x0 + dx * t, z0 + dz * t, &wk);
        if (d < min_depth || (aq != WATER_NONE && wk != aq)) return false;
    }
    return true;
}

#include "naves.inc"

const NaveForma *navega_forma(NaveTipo t) { return (unsigned)t < NAVE_COUNT ? &NAVE_FORMAS[t] : NULL; }

NaveTipo navega_nave(const NavegaAmarre *a) {
    if (a->site >= 0) return NAVE_ESCUDOS;
    return a->agua == WATER_SEA ? NAVE_LARGA : NAVE_CARGA;
}

// El casco entero en el agua, con su centro en (x, z) y la proa hacia (fx, fz): la proa, la popa, el medio, los dos
// costados y las cuatro esquinas de la mitad del medio, con NAVEGA_PROF_MIN de fondo bajo el calado y en la misma agua.
static bool casco_cabe(const World *w, float x, float z, float fx, float fz, const NaveForma *f, WaterKind aq) {
    static const float P[9][2] = { { 0.0f, 0.0f },   { 0.45f, 0.0f },  { -0.45f, 0.0f }, { 0.0f, 0.45f },   { 0.0f, -0.45f },
                                   { 0.25f, 0.4f }, { 0.25f, -0.4f }, { -0.25f, 0.4f }, { -0.25f, -0.4f } };
    for (int i = 0; i < 9; i++) {
        float a = P[i][0] * f->largo, b = P[i][1] * f->manga; // a lo largo y a estribor (-fz, fx)
        WaterKind wk;
        float d = depth_at(w, x + fx * a - fz * b, z + fz * a + fx * b, &wk);
        if (wk != aq || d < NAVEGA_PROF_MIN + f->calado) return false;
    }
    return true;
}

// El amarre de la nave: su centro (bx, bz) y hacia donde mira la proa (fx, fz). En un puerto, mar adentro frente al
// embarcadero, con la proa hacia afuera; en un muelle, al costado (paralela, con la proa hacia el agua), atravesada frente a la
// punta (en el canal, a lo largo del agua) o en linea mas alla. Primero donde cabe el casco entero (casco_cabe); si en
// ningun lado, como antes: el medio con fondo (entera, false).
static bool mooring(const World *w, const NavegaAmarre *a, float ux, float uz, const NaveForma *f, float *bx, float *bz,
                    float *fx, float *fz, bool *entera) {
    float px = -uz, pz = ux;
    bool found = false;
    *fx = ux, *fz = uz, *entera = true;
    if (a->site >= 0) {
        for (int pasada = 0; pasada < 2 && !found; pasada++)
            for (int k = 0; k < 48 && !found; k++) {
                float s = 8.0f + 4.0f * (float)k;
                for (int j = 0; j <= 12 && !found; j++)
                    for (int side = (j == 0 ? 1 : -1); side <= 1 && !found; side += 2) {
                        float ang = (float)j * 0.16f * (float)side, ca = cosf(ang), sa = sinf(ang);
                        float dx = ux * ca - uz * sa, dz = ux * sa + uz * ca;
                        float x = a->x + dx * s, z = a->z + dz * s;
                        WaterKind wk;
                        float d = depth_at(w, x, z, &wk);
                        // La proa, hacia afuera: en la direccion en que se busco, del embarcadero al agua.
                        bool cabe = pasada == 0 ? casco_cabe(w, x, z, dx, dz, f, a->agua) : wk == a->agua && d >= 0.4f;
                        if (cabe) *bx = x, *bz = z, *fx = dx, *fz = dz, *entera = pasada == 0, found = true;
                    }
            }
        return found;
    }
    // Al costado del muelle, paralela: la popa a 1,5-4,5 m de la orilla y la borda a 15 cm del tablero.
    static const float POPA[4] = { 2.5f, 3.5f, 1.5f, 4.5f };
    float lado = NAVEGA_MUELLE_LADO + 0.5f * f->manga + 0.15f;
    for (int i = 0; i < 4 && !found; i++)
        for (int j = 0; j < 2 && !found; j++) {
            float s = POPA[i] + 0.5f * f->largo, k = j ? -lado : lado;
            float x = a->x + ux * s + px * k, z = a->z + uz * s + pz * k;
            if (casco_cabe(w, x, z, ux, uz, f, a->agua)) *bx = x, *bz = z, found = true;
        }
    // Atravesada frente a la punta, con la proa a un lado o al otro.
    for (int i = 0; i < 3 && !found; i++)
        for (int j = 0; j < 2 && !found; j++) {
            float s = NAVEGA_MUELLE_PUNTA + 0.5f * f->manga + 0.2f, d = i == 0 ? 0.0f : i == 1 ? 1.5f : -1.5f;
            float gx = j ? -px : px, gz = j ? -pz : pz;
            float x = a->x + ux * s + px * d, z = a->z + uz * s + pz * d;
            if (casco_cabe(w, x, z, gx, gz, f, a->agua)) *bx = x, *bz = z, *fx = gx, *fz = gz, found = true;
        }
    // En linea, mas alla de la punta.
    for (int i = 0; i < 4 && !found; i++) {
        float s = NAVEGA_MUELLE_PUNTA + 0.3f + 0.5f * f->largo + 1.5f * (float)i;
        float x = a->x + ux * s, z = a->z + uz * s;
        if (casco_cabe(w, x, z, ux, uz, f, a->agua)) *bx = x, *bz = z, found = true;
    }
    if (found) return true;
    // Si no cabe entera en ningun lado: el medio con fondo, junto a la punta (o directo mas alla).
    *entera = false;
    static const float ALONG[4] = { 6.2f, 7.2f, 5.2f, 8.4f };
    static const float SIDE[4] = { 2.1f, -2.1f, 1.7f, -1.7f };
    for (int i = 0; i < 4 && !found; i++)
        for (int j = 0; j < 4 && !found; j++) {
            float x = a->x + ux * ALONG[i] + px * SIDE[j], z = a->z + uz * ALONG[i] + pz * SIDE[j];
            WaterKind wk;
            float d = depth_at(w, x, z, &wk);
            if (wk == a->agua && d >= NAVEGA_PROF_MIN + 0.05f) *bx = x, *bz = z, found = true;
        }
    for (int i = 0; i < 5 && !found; i++) { // directo mas alla de la punta del muelle
        float s = 7.5f + 1.5f * (float)i, x = a->x + ux * s, z = a->z + uz * s;
        WaterKind wk;
        float d = depth_at(w, x, z, &wk);
        if (wk == a->agua && d >= NAVEGA_PROF_MIN + 0.05f) *bx = x, *bz = z, found = true;
    }
    return found;
}

// El destino del pescador desde el amarre (bx, bz), con el rumbo (ux, uz) hacia el agua.
static bool fishing_spot(const World *w, const NavegaAmarre *a, float bx, float bz, float ux, float uz, float *dx, float *dz,
                         bool *arrecife) {
    *arrecife = false;
    if (a->agua == WATER_SEA) { // el arrecife: fondo de 0,5 m a FLORA_REEF_DEPTH, frente al amarre
        for (float dist = 12.0f; dist <= 200.0f; dist += 6.0f)
            for (int j = 0; j <= 8; j++)
                for (int side = (j == 0 ? 1 : -1); side <= 1; side += 2) {
                    float ang = (float)j * 0.18f * (float)side, ca = cosf(ang), sa = sinf(ang);
                    float rx = ux * ca - uz * sa, rz = ux * sa + uz * ca;
                    float x = bx + rx * dist, z = bz + rz * dist;
                    WaterKind wk;
                    float d = depth_at(w, x, z, &wk);
                    if (wk != WATER_SEA || d < 0.5f || d > FLORA_REEF_DEPTH) continue;
                    if (!water_path(w, bx, bz, x, z, WATER_SEA, NAVEGA_PROF_MIN)) continue;
                    *dx = x, *dz = z, *arrecife = true;
                    return true;
                }
        for (float dist = 14.0f; dist <= 120.0f; dist += 6.0f) // sin arrecife a mano: mar adentro
            for (int j = 0; j <= 6; j++)
                for (int side = (j == 0 ? 1 : -1); side <= 1; side += 2) {
                    float ang = (float)j * 0.18f * (float)side, ca = cosf(ang), sa = sinf(ang);
                    float x = bx + (ux * ca - uz * sa) * dist, z = bz + (ux * sa + uz * ca) * dist;
                    WaterKind wk;
                    float d = depth_at(w, x, z, &wk);
                    if (wk != WATER_SEA || d < 0.8f || !water_path(w, bx, bz, x, z, WATER_SEA, NAVEGA_PROF_MIN)) continue;
                    *dx = x, *dz = z;
                    return true;
                }
        return false;
    }
    if (a->agua == WATER_LAKE) { // lo hondo del lago, hacia adentro
        for (float dist = 10.0f; dist <= 60.0f; dist += 4.0f)
            for (int j = 0; j <= 6; j++)
                for (int side = (j == 0 ? 1 : -1); side <= 1; side += 2) {
                    float ang = (float)j * 0.18f * (float)side, ca = cosf(ang), sa = sinf(ang);
                    float x = bx + (ux * ca - uz * sa) * dist, z = bz + (ux * sa + uz * ca) * dist;
                    WaterKind wk;
                    float d = depth_at(w, x, z, &wk);
                    if (wk != WATER_LAKE || d < 0.8f || !water_path(w, bx, bz, x, z, WATER_LAKE, NAVEGA_PROF_MIN)) continue;
                    *dx = x, *dz = z;
                    return true;
                }
        return false;
    }
    if (a->agua == WATER_CANAL) { // a lo largo del canal: la recta de agua mas larga que salga del amarre
        float best = 0.0f;
        for (int j = 0; j < 72; j++) {
            float ang = (float)j * (2.0f * PI_N / 72.0f), rx = cosf(ang), rz = sinf(ang);
            float last = 0.0f;
            for (float dist = 6.0f; dist <= 60.0f; dist += 2.0f) {
                WaterKind wk;
                float d = depth_at(w, bx + rx * dist, bz + rz * dist, &wk);
                if (wk != WATER_CANAL && d >= NAVEGA_PROF_MIN) break;
                if (wk == WATER_CANAL && d >= 0.6f) last = dist;
            }
            if (last > best) {
                best = last, *dx = bx + rx * last, *dz = bz + rz * last;
            }
        }
        return best >= 10.0f;
    }
    return false;
}

int navega_amarres_sitio(const World *w, NavegaAmarre *out, int max) {
    int n = 0;
    for (int i = 0; i < w->site_count && n < max; i++) {
        const WorldSite *st = &w->sites[i];
        if (st->kind != SITE_HARBOR) continue;
        out[n++] = (NavegaAmarre){ st->x, st->z, sinf(st->yaw), cosf(st->yaw), WATER_SEA, i };
    }
    return n;
}

bool navega_puesto(const World *w, const NavegaAmarre *a, uint32_t seed, NavegaPuesto *out) {
    memset(out, 0, sizeof(*out));
    out->amarre = *a;
    out->seed = seed;
    float ul = sqrtf(a->ux * a->ux + a->uz * a->uz);
    if (ul < 1e-4f) return false;
    float ux = a->ux / ul, uz = a->uz / ul;
    out->nave = navega_nave(a);
    float bx = a->x, bz = a->z, fx = ux, fz = uz;
    if (!mooring(w, a, ux, uz, navega_forma(out->nave), &bx, &bz, &fx, &fz, &out->entera)) return false;
    WaterKind wk;
    (void)depth_at(w, bx, bz, &wk);
    float wl = world_water(w, bx, bz, 0.0f, NULL);
    out->bote_x = bx, out->bote_z = bz, out->bote_y = wl;
    out->bote_yaw = atan2f(fx, fz);
    float dx = 0.0f, dz = 0.0f;
    bool reef = false;
    if (fishing_spot(w, a, bx, bz, ux, uz, &dx, &dz, &reef)) {
        out->dest_x = dx, out->dest_z = dz, out->arrecife = reef;
    } else { // sin destino: pesca junto al amarre
        out->dest_x = bx, out->dest_z = bz;
    }
    if (a->site >= 0) { // el embarcadero: espera en su muelle, sobre el suelo
        float mx = a->x + ux * 4.5f, mz = a->z + uz * 4.5f, g = world_height(w, mx, mz);
        out->muelle_x = mx, out->muelle_z = mz;
        out->muelle_y = g > wl + 0.2f ? g : wl + 0.7f;
    } else { // el muelle: sobre el tablero, a 0,35 m del agua (seed_pier y decor_deck)
        out->muelle_x = a->x + ux * 2.2f, out->muelle_z = a->z + uz * 2.2f;
        out->muelle_y = wl + 0.35f;
    }
    out->muelle_yaw = atan2f(ux, uz);
    out->valido = true;
    return true;
}

void navega_estado(const World *w, const NavegaPuesto *p, float world_time, float time, NavegaEstado *out) {
    memset(out, 0, sizeof(*out));
    if (!p->valido) return;
    out->valido = true, out->arrecife = p->arrecife;
    float into = clock_seconds_into_day(world_time), light = clock_daylight_seconds(clock_day(world_time));
    float x = light > 1.0f ? into / light : 2.0f; // 0 al alba, 1 al ocaso; de noche, > 1
    bool en_bote = false, remando = false, pescando = false;
    float bx = p->bote_x, bz = p->bote_z, byaw = p->bote_yaw;
    if (x >= NAVEGA_SALIDA && x < NAVEGA_LLEGADA) {
        float sale = NAVEGA_SALIDA, viaje = NAVEGA_VIAJE, llega = NAVEGA_LLEGADA;
        if (x < sale + viaje) { // sale del muelle hacia el arrecife
            float t = (x - sale) / viaje;
            bx = p->bote_x + (p->dest_x - p->bote_x) * t, bz = p->bote_z + (p->dest_z - p->bote_z) * t;
            byaw = atan2f(p->dest_x - p->bote_x, p->dest_z - p->bote_z);
            remando = en_bote = true;
        } else if (x < llega - viaje) { // pescando en el destino
            bx = p->dest_x, bz = p->dest_z, pescando = en_bote = true;
        } else { // vuelve al muelle
            float t = (x - (llega - viaje)) / viaje;
            bx = p->dest_x + (p->bote_x - p->dest_x) * t, bz = p->dest_z + (p->bote_z - p->dest_z) * t;
            byaw = atan2f(p->bote_x - p->dest_x, p->bote_z - p->dest_z);
            remando = en_bote = true;
        }
    }
    float wl = world_water(w, bx, bz, 0.0f, NULL);
    float by = wl > -1e8f ? wl : p->bote_y;
    // El vaiven, de 3 cm: el fondo de adentro queda siempre sobre el agua (el calado de tools/modelos/naves.py deja 8).
    float bob = 0.03f * sinf(time * 1.7f + (float)(p->seed & 255u) * 0.05f);
    const NaveForma *f = navega_forma(p->nave);
    out->nave = p->nave;
    out->bote_x = bx, out->bote_z = bz, out->bote_y = by - (f ? f->calado : 0.0f) + bob; // la quilla, bajo el agua
    out->bote_yaw = pescando ? byaw + 0.15f * sinf(time * 0.4f + (float)(p->seed & 63u)) : byaw;
    out->en_bote = en_bote, out->remando = remando, out->pescando = pescando;
    if (en_bote) { // el pescador, en el bote
        out->hombre_x = bx, out->hombre_z = bz, out->hombre_y = by - 0.22f + bob;
        out->hombre_yaw = byaw;
    } else { // espera en el muelle
        out->hombre_x = p->muelle_x, out->hombre_z = p->muelle_z, out->hombre_y = p->muelle_y;
        out->hombre_yaw = p->muelle_yaw;
    }
}

void navega_varar(const NavegaPuesto *p, float hielo, NavegaEstado *e) {
    if (!p->valido || !e->valido || hielo < NAVEGA_HIELO) return;
    const NaveForma *f = navega_forma(p->nave);
    float r = (float)((p->seed >> 3) & 255u) / 255.0f, lado = (p->seed & 4u) ? 1.0f : -1.0f;
    e->varada = true;
    e->en_bote = e->remando = e->pescando = false;
    e->bote_x = p->bote_x, e->bote_z = p->bote_z;
    e->bote_y = p->bote_y - (f ? f->calado : 0.0f) + NAVEGA_VARADA_SUBE;
    e->bote_yaw = p->bote_yaw + (r - 0.5f) * 0.4f; // torcida hasta 11 grados
    e->escora = lado * (0.12f + 0.1f * r);         // de 7 a 13 grados
    e->cabeceo = 0.04f + 0.04f * (1.0f - r);       // la proa, de 2 a 5 grados arriba
    e->hombre_x = e->bote_x, e->hombre_z = e->bote_z, e->hombre_y = e->bote_y, e->hombre_yaw = e->bote_yaw;
}

// ---------------------------------------------------------------- las naves mercantes
static uint32_t mezcla(uint32_t h) {
    h ^= h >> 16, h *= 0x7FEB352Du;
    h ^= h >> 15, h *= 0x846CA68Bu;
    return h ^ (h >> 16);
}

uint32_t navega_clave(const NavegaAmarre *a) {
    uint32_t x = (uint32_t)(int32_t)lroundf(a->x * 10.0f), z = (uint32_t)(int32_t)lroundf(a->z * 10.0f);
    uint32_t h = mezcla(x * 0x9E3779B1u ^ mezcla(z * 0x85EBCA77u) ^ (a->site >= 0 ? 0x5A5A5A5Au : 0u));
    return h ? h : 1u;
}

// ¿Algo del casco (centro (x, z), proa (fx, fz)) cae sobre el tablero del muelle de a (de su punta de tierra a la del agua)?
static bool pisa_muelle(const NavegaAmarre *a, float x, float z, float fx, float fz, const NaveForma *f) {
    if (a->site >= 0) return false;
    float ul = sqrtf(a->ux * a->ux + a->uz * a->uz) + 1e-6f, ux = a->ux / ul, uz = a->uz / ul;
    for (int i = -2; i <= 2; i++)
        for (int j = -1; j <= 1; j++) {
            float px = x + fx * 0.24f * (float)i * f->largo - fz * 0.5f * (float)j * f->manga;
            float pz = z + fz * 0.24f * (float)i * f->largo + fx * 0.5f * (float)j * f->manga;
            float dx = px - a->x, dz = pz - a->z, along = dx * ux + dz * uz, side = fabsf(-dx * uz + dz * ux);
            if (along > -0.5f && along < NAVEGA_MUELLE_PUNTA + 0.4f && side < NAVEGA_MUELLE_LADO + 0.2f) return true;
        }
    return false;
}

bool navega_mercante(const World *w, const NavegaPuesto *p, NavegaMercante *out) {
    memset(out, 0, sizeof(*out));
    if (!p->valido) return false;
    const NavegaAmarre *a = &p->amarre;
    out->muelle = a->site < 0;
    out->nave = out->muelle ? NAVE_CARGA : NAVE_LARGA;
    out->clave = navega_clave(a);
    out->semilla = mezcla(out->clave ^ mezcla(w->seed + 0x632BE5ABu));
    const NaveForma *f = navega_forma(out->nave), *g = navega_forma(p->nave);
    float fx = sinf(p->bote_yaw), fz = cosf(p->bote_yaw), sx = -fz, sz = fx; // la proa de la nave del lugar y su estribor
    float lado = 0.5f * (f->manga + g->manga) + 1.2f, fila = 0.5f * (f->largo + g->largo) + 1.5f;
    // Al costado (a estribor o a babor, una o dos manos), en fila delante o, si no, delante y al costado.
    const float C[8][2] = { { 0.0f, 1.0f }, { 0.0f, -1.0f }, { 0.0f, 2.0f }, { 0.0f, -2.0f },
                            { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 1.0f, -1.0f }, { 2.0f, 0.0f } };
    bool found = false;
    for (int i = 0; i < 8 && !found; i++) {
        float al = C[i][0] * fila, st = C[i][1] * lado;
        float x = p->bote_x + fx * al + sx * st, z = p->bote_z + fz * al + sz * st;
        if (!casco_cabe(w, x, z, fx, fz, f, a->agua) || pisa_muelle(a, x, z, fx, fz, f)) continue;
        out->x = x, out->z = z, out->yaw = p->bote_yaw, found = true;
    }
    if (!found) return false;
    out->y = world_water(w, out->x, out->z, 0.0f, NULL);
    // De donde llega: lo mas lejos por la misma agua, con fondo para su casco, en un abanico hacia su proa.
    for (float d = MERCANTE_LEJOS; d >= 25.0f && !out->valido; d -= 5.0f)
        for (int j = 0; j <= 8 && !out->valido; j++)
            for (int lado_ = (j == 0 ? 1 : -1); lado_ <= 1 && !out->valido; lado_ += 2) {
                float ang = (float)j * 0.17f * (float)lado_, ca = cosf(ang), sa = sinf(ang);
                float rx = fx * ca - fz * sa, rz = fx * sa + fz * ca, x = out->x + rx * d, z = out->z + rz * d;
                WaterKind wk;
                if (depth_at(w, x, z, &wk) < 0.8f || wk != a->agua) continue;
                if (!water_path(w, out->x, out->z, x, z, a->agua, NAVEGA_PROF_MIN + f->calado)) continue;
                out->lejos_x = x, out->lejos_z = z, out->valido = true;
            }
    return out->valido;
}

// De ang0 hacia ang1 por el camino corto, en la fraccion t.
static float girar(float ang0, float ang1, float t) {
    float d = fmodf(ang1 - ang0 + 3.0f * PI_N, 2.0f * PI_N) - PI_N;
    return ang0 + d * t;
}

void navega_mercante_estado(const NavegaMercante *m, float world_time, float time, MercanteEstado *out) {
    memset(out, 0, sizeof(*out));
    if (!m->valido) return;
    int cada = m->muelle ? MERCANTE_CADA_MUELLE : MERCANTE_CADA_PUERTO, dia = clock_day(world_time);
    int fase = (int)(m->semilla % (uint32_t)cada);
    float light = clock_daylight_seconds(dia), x = light > 1.0f ? clock_seconds_into_day(world_time) / light : 2.0f;
    int llego = 0;
    float t = 1.0f; // por la recta: 0 lejos, 1 amarrada
    if ((dia + fase) % cada == 0) { // hoy llega
        llego = dia;
        if (x < MERCANTE_LLEGA) t = x / MERCANTE_LLEGA;
    } else if (dia > 1 && (dia - 1 + fase) % cada == 0) { // llego ayer: hoy se va
        if (x >= MERCANTE_SE_VA + MERCANTE_LLEGA) return;
        llego = dia - 1;
        if (x >= MERCANTE_SE_VA) t = 1.0f - (x - MERCANTE_SE_VA) / MERCANTE_LLEGA;
    } else {
        return;
    }
    const NaveForma *f = navega_forma(m->nave);
    float dx = m->x - m->lejos_x, dz = m->z - m->lejos_z, ida = atan2f(dx, dz);
    bool viene = llego == dia;
    out->visible = true;
    out->amarrada = t >= 1.0f;
    out->remando = !out->amarrada;
    out->x = m->lejos_x + dx * t, out->z = m->lejos_z + dz * t;
    // La proa hacia donde va (llegando, al amarre; yendose, afuera) y, cerca del amarre, girando hasta quedar como amarra.
    float rumbo = viene ? ida : ida + PI_N, giro = t < 0.8f ? 0.0f : (t - 0.8f) / 0.2f;
    out->yaw = out->amarrada ? m->yaw : girar(rumbo, m->yaw, giro * giro * (3.0f - 2.0f * giro));
    out->y = m->y - (f ? f->calado : 0.0f) + 0.03f * sinf(time * 1.7f + (float)(m->semilla & 255u) * 0.05f);
    out->visita = mezcla(m->clave ^ (uint32_t)llego * 0x9E3779B1u) | 1u;
}

// Los nombres de los marineros: de las costas y los rios de donde vienen las naves.
static const char *const MARINEROS[] = { "Agathon", "Leandros", "Nikias",  "Theron", "Varaz",   "Mithra", "Nanai", "Torvald",
                                          "Sigrun",  "Halvard",  "Ingvar", "Ragna",  "Kalev",   "Aino",   "Ilmari", "Urho" };
#define MARINEROS_NOMBRES ((int)(sizeof(MARINEROS) / sizeof(MARINEROS[0])))

int navega_marineros(const NavegaMercante *m, uint32_t visita, Marinero *out, int max) {
    if (!m->valido || max <= 0) return 0;
    static const unsigned RASGOS[5] = { TRAIT_MERCIFUL, TRAIT_BLOODTHIRSTY, TRAIT_AMBITIOUS, TRAIT_DEVOUT, TRAIT_LOYALIST };
    uint32_t h = mezcla(visita ^ 0x6D2B79F5u);
    int n = m->muelle ? (int)(h % 2u) : 1 + (int)(h % 3u), base = (int)((h >> 8) % (uint32_t)MARINEROS_NOMBRES);
    if (n > max) n = max;
    if (n > MARINEROS_MAX) n = MARINEROS_MAX;
    for (int i = 0; i < n; i++) {
        uint32_t k = mezcla(h + (uint32_t)(i + 1) * 0x9E3779B1u);
        out[i].nombre = MARINEROS[(base + 5 * i) % MARINEROS_NOMBRES]; // 5 y 16, coprimos: distintos
        out[i].rasgos = (k & 1u) ? RASGOS[(k >> 4) % 5u] : 0u;
        out[i].precio = m->muelle ? 30 + (int)((k >> 12) % 21u) : 40 + (int)((k >> 12) % 31u);
    }
    return n;
}
