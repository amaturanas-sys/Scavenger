#include "navega.h"

#include <math.h>
#include <string.h>

#include "clock.h"
#include "flora.h"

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
