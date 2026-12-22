#include "murallas.h"

#include <math.h>
#include <string.h>

#include "army.h"
#include "buildkit.h"
#include "city.h"

#include "murallas.inc"

#define PI_F 3.14159265f
#define METIDO 0.3f   // m: cuanto se mete cada tramo en la torre o en el porton de su punta (que no quede rendija)
#define HOLGURA 0.15f // m: lo que se camina del adarve llega hasta esto mas adentro de su borde medido
#define DESCANSO 0.44f // del largo de la escalera, lo de su descanso (en su malla, 0,86 de 1,96)

const MurallaForma *muralla_forma(MurallaModulo m) { return &MURALLA_FORMAS[(int)m >= 0 && m < MURALLA_MODULOS ? m : 0]; }

MurallaModulo muralla_muro(Region r) { return r == REGION_STEPPE ? MURO_EMPALIZADA : r == REGION_DESERT ? MURO_ADOBE : MURO_PIEDRA; }
static MurallaModulo muro_de(Region r) { return muralla_muro(r); }
static MurallaModulo puerta_de(Region r) { return r == REGION_DESERT ? MURO_PUERTA_ADOBE : MURO_PUERTA_MADERA; }
static bool con_adarve(int m) { return m <= MURO_PUERTA_ADOBE; } // los muros y los portones
static bool es_torre(int m) { return m == MURO_TORRE_ADOBE || m == MURALLA_KIT; }

static MurallaPieza *nueva(Muralla *m) { return m->piezas < MURALLA_PIEZAS_MAX ? &m->pieza[m->piezas++] : NULL; }

// El suelo mas bajo bajo una pieza de largo l a lo largo de (dx, dz) desde (x, z): sus puntas y su medio (en una
// ladera se entierra del lado alto, no flota del bajo).
static float suelo(const World *w, float x, float z, float dx, float dz, float l) {
    float a = world_height(w, x, z), b = world_height(w, x + dx * l * 0.45f, z + dz * l * 0.45f);
    float c = world_height(w, x - dx * l * 0.45f, z - dz * l * 0.45f);
    return fminf(a, fminf(b, c));
}

// El modulo mod con su linea sobre el punto (px, pz) de la linea de la muralla, su X hacia (ox, oz) y estirado largo.
static MurallaPieza *poner(Muralla *m, const World *w, MurallaModulo mod, Region r, float px, float pz, float ox, float oz,
                           float largo) {
    MurallaPieza *p = nueva(m);
    if (!p) return NULL;
    const MurallaForma *f = muralla_forma(mod);
    float x = px - ox * f->linea, z = pz - oz * f->linea;
    *p = (MurallaPieza){ (uint8_t)mod, (uint8_t)r, 0, 0, x, suelo(w, x, z, -oz, ox, f->largo * largo), z, atan2f(-oz, ox), largo, 1.0f, 0.0f, 0.0f, 0.0f };
    return p;
}

// Un tramo de muro de la region de (ax, az) a (bx, bz) sobre la linea de la muralla, hacia afuera (ox, oz): los muros
// (enteros o cortos) que lo llenan estirandose menos. La pieza del medio, o NULL.
static MurallaPieza *tramo(Muralla *m, const World *w, Region r, float ax, float az, float bx, float bz, float ox, float oz) {
    float dx = bx - ax, dz = bz - az, len = sqrtf(dx * dx + dz * dz);
    if (len < 1.0f) return NULL;
    // El muro (entero o corto) y cuantos: los que menos se estiran o se encogen.
    MurallaModulo mod = muro_de(r);
    int n = 1;
    float peor = 1e9f;
    for (int c = 0; c < 2; c++) {
        MurallaModulo cm = (MurallaModulo)(muro_de(r) + c);
        float l = muralla_forma(cm)->largo;
        for (int k = (int)floorf(len / l); k <= (int)floorf(len / l) + 1; k++) {
            float st = len / ((float)(k < 1 ? 1 : k) * l), d = fabsf(logf(st));
            if (k >= 1 && d < peor - 0.01f) peor = d, mod = cm, n = k;
        }
    }
    float st = len / ((float)n * muralla_forma(mod)->largo);
    MurallaPieza *medio = NULL;
    for (int k = 0; k < n; k++) {
        float t = ((float)k + 0.5f) / (float)n;
        MurallaPieza *p = poner(m, w, mod, r, ax + dx * t, az + dz * t, ox, oz, st);
        if (k == n / 2) medio = p;
    }
    return medio;
}

// Una torre con su centro en (x, z) y su X hacia (ox, oz): la de adobe (modelo, en el desierto) o la del kit de voxeles
// de la region (variante), con lo que se pisa arriba como lo arma el kit (bk_tower_top).
static void torre(Muralla *m, const World *w, Region r, int variante, float x, float z, float ox, float oz, bool modelo) {
    MurallaPieza *p = nueva(m);
    if (!p) return;
    float arriba, medio;
    modelo = modelo && r == REGION_DESERT;
    if (modelo) {
        const MurallaForma *f = muralla_forma(MURO_TORRE_ADOBE);
        arriba = f->adarve, medio = f->ax1;
    } else {
        bk_tower_top(r, variante, &arriba, &medio);
    }
    *p = (MurallaPieza){ (uint8_t)(modelo ? MURO_TORRE_ADOBE : MURALLA_KIT), (uint8_t)r, (uint8_t)variante, 0, x,
                         world_height(w, x, z), z, atan2f(-oz, ox), 1.0f, 1.0f, arriba, medio, 0.0f };
}

// Cuanto ocupa la torre de una esquina sobre la cuerda (desde el vertice): su planta (del kit, corrida 0,5 m hacia
// afuera; la de adobe, en el vertice) vista a 75 grados de su X, que es lo que se aparta la cuerda.
static float torre_ocupa(Region r) {
    float arriba, medio;
    if (r == REGION_DESERT) medio = muralla_forma(MURO_TORRE_ADOBE)->x1 - MURALLA_ALMENA;
    else bk_tower_top(r, 0, &arriba, &medio);
    return (medio + MURALLA_ALMENA) / cosf(15.0f * PI_F / 180.0f) - METIDO;
}

// La escalera de la region que sube al adarve del muro p (su X hacia (ox, oz)): por adentro, a lo largo del muro, con
// su descanso (su +X) al borde de adentro del adarve y a su alto (la de la empalizada, mas chica).
static void escalera(Muralla *m, const MurallaPieza *p, float ox, float oz) {
    const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo), *e = muralla_forma(MURO_ESCALERA);
    MurallaPieza *q = nueva(m);
    if (!q) return;
    // En la X del muro, junto a su cara de adentro; a lo largo, con el descanso (su -Z, DESCANSO de su largo) frente al
    // medio del muro: en una ladera, el muro de al lado puede tener su adarve mas alto o mas bajo.
    float esc = f->adarve / e->adarve, d = f->ax0 - HOLGURA - e->x1 * esc, a = (0.5f - 0.5f * DESCANSO) * e->largo * esc;
    *q = *p;
    q->modulo = MURO_ESCALERA, q->x = p->x + ox * d - oz * a, q->z = p->z + oz * d + ox * a, q->largo = 1.0f, q->escala = esc;
}

// El antemuro de la puerta g (la puerta acodada, src/sim/army.h), en el marco de la puerta: (cx, cz) su centro sobre
// la linea, X hacia afuera (ox, oz) y Z de costado: el muro de adelante, el costado cerrado y sus dos torres.
static void antemuro(Muralla *m, const World *w, Region r, int g, float cx, float cz, float ox, float oz) {
    float zx = -oz, zz = ox, s = (float)city_gate_closed_side(g), o = CITY_BARBICAN_OUT, h = CITY_BARBICAN_HALF;
    const MurallaForma *f = muralla_forma(muro_de(r));
#define PG(X, Z) cx + ox * (X) + zx * (Z), cz + oz * (X) + zz * (Z)
    tramo(m, w, r, PG(o, -h + 1.0f), PG(o, h - 1.0f), ox, oz);
    tramo(m, w, r, PG(f->x1 - f->linea, s * h), PG(o - 1.0f, s * h), zx * s, zz * s);
    // Sus torres, las del kit (la de adobe no entra): en la esquina cerrada y en la punta de la boca.
    torre(m, w, r, g % 2, PG(o + 0.25f, s * (h + 0.25f)), ox, oz, false);
    torre(m, w, r, (g + 1) % 2, PG(o + 0.25f, -s * (h - 1.25f)), ox, oz, false);
#undef PG
}

bool muralla_capital(const World *w, int idx, Muralla *out) {
    if (!w || idx < 0 || idx >= w->settlement_count || idx >= SETTLEMENTS_MAX) return false;
    const Settlement *s = &w->settlements[idx];
    if (s->kind != SETTLE_CAPITAL) return false;
    memset(out, 0, sizeof(*out));
    out->x = s->x, out->z = s->z, out->r = CITY_WALL_R + CITY_BARBICAN_OUT + 10.0f, out->sitio = -1;
    Region r = (Region)s->region;
    float step = 2.0f * PI_F / (float)CITY_WALL_SEGMENTS, vx[CITY_WALL_SEGMENTS], vz[CITY_WALL_SEGMENTS];
    for (int i = 0; i < CITY_WALL_SEGMENTS; i++) { // las torres de las esquinas (las del kit, 0,5 m hacia afuera)
        float a = (float)i * step, ca = cosf(a), sa = sinf(a), afuera = r == REGION_DESERT ? 0.0f : 0.5f;
        vx[i] = s->x + ca * CITY_WALL_R, vz[i] = s->z + sa * CITY_WALL_R;
        torre(out, w, r, i % 2, vx[i] + ca * afuera, vz[i] + sa * afuera, ca, sa, true);
    }
    float ocupa = torre_ocupa(r);
    for (int i = 0; i < CITY_WALL_SEGMENTS; i++) {
        int j = (i + 1) % CITY_WALL_SEGMENTS, g = city_segment_gate(i);
        float am = ((float)i + 0.5f) * step, ox = cosf(am), oz = sinf(am);
        float dx = vx[j] - vx[i], dz = vz[j] - vz[i], l = sqrtf(dx * dx + dz * dz);
        dx /= l, dz /= l;
        float ax = vx[i] + dx * ocupa, az = vz[i] + dz * ocupa, bx = vx[j] - dx * ocupa, bz = vz[j] - dz * ocupa;
        if (g < 0) {
            MurallaPieza *p = tramo(out, w, r, ax, az, bx, bz, ox, oz);
            if (p && i % 3 == 1) escalera(out, p, ox, oz); // una escalera en el tramo del medio de cada cuarto
            continue;
        }
        float cx = 0.5f * (vx[i] + vx[j]), cz = 0.5f * (vz[i] + vz[j]), half = 0.5f * muralla_forma(puerta_de(r))->largo - METIDO;
        MurallaPieza *p = poner(out, w, puerta_de(r), r, cx, cz, ox, oz, 1.0f);
        if (p) p->variante = (uint8_t)g;
        tramo(out, w, r, ax, az, cx - dx * half, cz - dz * half, ox, oz);
        tramo(out, w, r, cx + dx * half, cz + dz * half, bx, bz, ox, oz);
        antemuro(out, w, r, g, cx, cz, ox, oz);
    }
    return true;
}

// Un numero de 0 a 1 de la pieza k de un sitio (siempre el mismo): cuanto se rompio.
static float azar(uint32_t s, int k) {
    uint32_t h = s * 0x9E3779B1u ^ (uint32_t)k * 0x85EBCA6Bu;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12, h *= 0x297A2D39u, h ^= h >> 15;
    return (float)(h >> 8) / 16777216.0f;
}

// Rompe las piezas desde la desde (una fortaleza derruida): las torres de troncos se pudrieron y de las de piedra o
// adobe queda el munon; de los muros, unos cayeron (se van) y los demas se hunden de un cuarto a dos tercios de su
// alto, inclinados. Lo que queda no se camina arriba ni se sube (muralla_adarve, muralla_torre_cerca).
static void romper(Muralla *m, int desde, uint32_t semilla) {
    int n = desde, caido = -1;
    for (int k = desde; k < m->piezas; k++) {
        MurallaPieza p = m->pieza[k];
        float a = azar(semilla, k), b = azar(semilla + 7u, k);
        bool torre = es_torre(p.modulo), troncos = p.region == REGION_STEPPE || p.region == REGION_FOREST;
        if (!torre && p.modulo != MURO_ESCALERA && a < 0.3f) caido = k;
        if (p.modulo == MURO_ESCALERA || (torre && p.modulo == MURALLA_KIT && troncos) || (!torre && a < 0.3f)) continue;
        float alto = torre ? p.arriba + 1.0f : muralla_forma((MurallaModulo)p.modulo)->alto;
        p.roto = (uint8_t)(a < 0.6f ? 1 : a < 0.85f ? 2 : 3);
        p.y -= alto * (torre ? 0.45f + 0.2f * b : 0.2f + 0.15f * (float)p.roto + 0.1f * b);
        p.cae = torre ? 0.0f : (b - 0.5f) * 0.14f * (float)p.roto;
        m->pieza[n++] = p;
    }
    if (n == desde && caido >= 0) { // que quede algo: el ultimo muro caido, hundido a la mitad
        m->pieza[n] = m->pieza[caido], m->pieza[n].roto = 2;
        m->pieza[n].y -= 0.5f * muralla_forma((MurallaModulo)m->pieza[n].modulo)->alto;
        n++;
    }
    m->piezas = n;
}

bool muralla_sitio(const World *w, int site, Muralla *out) {
    if (!w || site < 0 || site >= w->site_count) return false;
    const WorldSite *st = &w->sites[site];
    if (st->kind != SITE_FORT && st->kind != SITE_RUINED_FORT) return false;
    memset(out, 0, sizeof(*out));
    out->x = st->x, out->z = st->z, out->sitio = site, out->r = MURALLA_RECINTO + 14.0f;
    Region r = st->region;
    bool ruina = st->kind == SITE_RUINED_FORT, chica = ruina && (int)(fabsf(st->x) * 0.37f + fabsf(st->z) * 0.61f) % 4 < 2;
    float ux = cosf(st->yaw), uz = -sinf(st->yaw), h = 0.5f * MURALLA_RECINTO; // su X (adelante) y su Z: (-uz, ux)
    float cx[4], cz[4];
    static const float SX[4] = { 1.0f, -1.0f, -1.0f, 1.0f }, SZ[4] = { 1.0f, 1.0f, -1.0f, -1.0f };
    for (int k = 0; k < 4; k++) { // las torres de las esquinas, mirando afuera por su diagonal (su puerta, al medio)
        float ox = (ux * SX[k] - uz * SZ[k]) * 0.70710678f, oz = (uz * SX[k] + ux * SZ[k]) * 0.70710678f;
        cx[k] = st->x + ux * h * SX[k] - uz * h * SZ[k], cz[k] = st->z + uz * h * SX[k] + ux * h * SZ[k];
        if (chica && k > 0) continue;
        torre(out, w, r, k % 2, cx[k], cz[k], ox, oz, true);
    }
    float arriba, medio;
    if (r == REGION_DESERT) medio = muralla_forma(MURO_TORRE_ADOBE)->x1 - MURALLA_ALMENA;
    else bk_tower_top(r, 0, &arriba, &medio);
    float ocupa = (medio + MURALLA_ALMENA) * 1.41421356f - METIDO;
    for (int k = 0; k < 4; k++) { // los lados: el de adelante (+X), con el porton; el de atras, con la escalera
        int j = (k + 3) % 4; // de la esquina j a la k, en sentido contrario al reloj visto desde arriba
        float dx = cx[k] - cx[j], dz = cz[k] - cz[j], l = sqrtf(dx * dx + dz * dz), ox, oz;
        dx /= l, dz /= l;
        ox = dz, oz = -dx; // afuera: a la derecha de ir de j a k
        if ((cx[k] - st->x) * ox + (cz[k] - st->z) * oz < 0.0f) ox = -ox, oz = -oz;
        float ax = cx[j] + dx * ocupa, az = cz[j] + dz * ocupa, bx = cx[k] - dx * ocupa, bz = cz[k] - dz * ocupa;
        if (chica) { // la chica: un pedazo de muro junto a su torre
            if (k == 0) tramo(out, w, r, bx - dx * 8.0f, bz - dz * 8.0f, bx, bz, ox, oz);
            continue;
        }
        if (k == 0) { // adelante: el porton en el medio
            float mx = 0.5f * (cx[j] + cx[k]), mz = 0.5f * (cz[j] + cz[k]), half = 0.5f * muralla_forma(puerta_de(r))->largo - METIDO;
            MurallaPieza *p = poner(out, w, puerta_de(r), r, mx, mz, ox, oz, 1.0f);
            if (p) p->variante = 0;
            tramo(out, w, r, ax, az, mx - dx * half, mz - dz * half, ox, oz);
            tramo(out, w, r, mx + dx * half, mz + dz * half, bx, bz, ox, oz);
        } else {
            MurallaPieza *p = tramo(out, w, r, ax, az, bx, bz, ox, oz);
            if (p && k == 2 && !ruina) escalera(out, p, ox, oz);
        }
    }
    if (ruina) romper(out, 0, (uint32_t)site * 2654435761u ^ w->seed);
    return true;
}

// ------------------------------------------------------------------ lo que se pisa y lo que choca
// El medio lado de la planta de la torre p: la de adobe, su base (las paredes van en talud); la del kit, la terraza y
// sus almenas.
static float planta(const MurallaPieza *p) {
    return p->modulo == MURO_TORRE_ADOBE ? muralla_forma(MURO_TORRE_ADOBE)->x1 : p->medio + MURALLA_ALMENA;
}

// (x, z) en el marco de la pieza: lx a lo largo de su X, lz de su Z.
static void local(const MurallaPieza *p, float x, float z, float *lx, float *lz) {
    float ux = cosf(p->yaw), uz = -sinf(p->yaw), dx = x - p->x, dz = z - p->z;
    *lx = dx * ux + dz * uz, *lz = -dx * uz + dz * ux;
}

// Del marco de la pieza al mundo.
static void mundo(const MurallaPieza *p, float lx, float lz, float *x, float *z) {
    float ux = cosf(p->yaw), uz = -sinf(p->yaw);
    *x = p->x + ux * lx - uz * lz, *z = p->z + uz * lx + ux * lz;
}

// El alto de los escalones de la escalera p en su lz (sube hacia -Z), sobre su base.
static float escalon(const MurallaPieza *p, float lz) {
    const MurallaForma *e = muralla_forma(MURO_ESCALERA);
    float l = e->largo * p->escala, u = ((lz + 0.5f * l) / l - 0.02f) / 0.96f * (float)(MURALLA_MUESTRAS - 1);
    u = u < 0.0f ? 0.0f : u > (float)(MURALLA_MUESTRAS - 1) ? (float)(MURALLA_MUESTRAS - 1) : u;
    int k = (int)u;
    if (k >= MURALLA_MUESTRAS - 1) return e->perfil[MURALLA_MUESTRAS - 1] * p->escala;
    return (e->perfil[k] + (e->perfil[k + 1] - e->perfil[k]) * (u - (float)k)) * p->escala;
}

// El descanso de la escalera: lo que esta a la altura de su tope (de ahi se pasa al adarve, por su +X).
static bool descanso(const MurallaPieza *p, float lz) {
    float top = muralla_forma(MURO_ESCALERA)->adarve * p->escala;
    return escalon(p, lz) > top - 0.1f;
}

// De que es lo que se pisa arriba de la pieza p: 1, de tablas; 2, de piedra o de adobe.
static int piso_de(const MurallaPieza *p) {
    bool troncos = p->modulo == MURALLA_KIT && (p->region == REGION_STEPPE || p->region == REGION_FOREST);
    return p->modulo == MURO_EMPALIZADA || p->modulo == MURO_EMPALIZADA_CORTA || p->modulo == MURO_ESCALERA || troncos ? 1 : 2;
}

float muralla_adarve(const Muralla *m, float x, float z, float y, int *piso) {
    float best = -1e9f;
    if (!m || (x - m->x) * (x - m->x) + (z - m->z) * (z - m->z) > m->r * m->r) return best;
    for (int k = 0; k < m->piezas; k++) {
        const MurallaPieza *p = &m->pieza[k];
        float dx = x - p->x, dz = z - p->z, lx, lz, deck = -1e9f;
        if (dx * dx + dz * dz > 100.0f || p->roto) continue; // ninguna pieza pasa de 10 m de su centro; las rotas no se caminan
        local(p, x, z, &lx, &lz);
        if (con_adarve(p->modulo)) {
            const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo);
            if (fabsf(lz) <= 0.5f * f->largo * p->largo && lx >= f->ax0 - HOLGURA && lx <= f->ax1) deck = p->y + f->adarve;
        } else if (p->modulo == MURO_ESCALERA) {
            const MurallaForma *e = muralla_forma(MURO_ESCALERA);
            float x1 = descanso(p, lz) ? e->x1 + HOLGURA : e->ax1;
            if (fabsf(lz) <= 0.5f * e->largo * p->escala && lx >= e->ax0 * p->escala && lx <= x1 * p->escala) deck = p->y + escalon(p, lz);
        } else if (es_torre(p->modulo)) {
            if (fabsf(lx) <= p->medio && fabsf(lz) <= p->medio) deck = p->y + p->arriba;
        }
        if (deck > best && y >= deck - MURALLA_ESCALON) {
            best = deck;
            if (piso) *piso = piso_de(p);
        }
    }
    return best;
}

// Una caja en el marco de la pieza (de x0 a x1 en su X, de z0 a z1 en su Z), si cabe y esta cerca.
static void caja(const MurallaPieza *p, float x0, float x1, float z0, float z1, float x, float z, float range, SweepShape *out, int *n,
                 int max) {
    float cx, cz, hx = 0.5f * (x1 - x0), hz = 0.5f * (z1 - z0);
    mundo(p, 0.5f * (x0 + x1), 0.5f * (z0 + z1), &cx, &cz);
    float near = range + sqrtf(hx * hx + hz * hz);
    if (*n >= max || (cx - x) * (cx - x) + (cz - z) * (cz - z) > near * near) return;
    out[(*n)++] = (SweepShape){ SWEEP_BOX, cx, cz, cosf(p->yaw), -sinf(p->yaw), hx, hz, 0.0f };
}

int muralla_obstaculos(const Muralla *m, float x, float z, float y, float range, SweepShape *out, int max) {
    int n = 0;
    if (!m || (x - m->x) * (x - m->x) + (z - m->z) * (z - m->z) > (m->r + range) * (m->r + range)) return 0;
    for (int k = 0; k < m->piezas && n < max; k++) {
        const MurallaPieza *p = &m->pieza[k];
        float dx = x - p->x, dz = z - p->z, near = range + 10.0f;
        if (dx * dx + dz * dz > near * near) continue;
        if (p->roto) { // lo que queda de una pieza rota: su planta, si asoma
            const MurallaForma *f = muralla_forma(es_torre(p->modulo) ? MURO_TORRE_ADOBE : (MurallaModulo)p->modulo);
            float alto = es_torre(p->modulo) ? p->arriba : f->alto, a = es_torre(p->modulo) ? planta(p) : 0.0f;
            if (p->y + alto < y + 0.5f) continue;
            if (es_torre(p->modulo)) caja(p, -a, a, -a, a, x, z, range, out, &n, max);
            else caja(p, f->x0, f->x1, -0.5f * f->largo * p->largo, 0.5f * f->largo * p->largo, x, z, range, out, &n, max);
        } else if (con_adarve(p->modulo)) {
            const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo);
            float hz = 0.5f * f->largo * p->largo;
            if (y >= p->y + f->adarve - MURALLA_ESCALON) { // arriba: el parapeto de afuera
                caja(p, f->ax1, f->x1, -hz, hz, x, z, range, out, &n, max);
            } else if (f->hueco > 0.0f) { // un porton: sus dos cuerpos, a los lados del hueco
                caja(p, f->x0, f->x1, -hz, -f->hueco, x, z, range, out, &n, max);
                caja(p, f->x0, f->x1, f->hueco, hz, x, z, range, out, &n, max);
            } else {
                caja(p, f->x0, f->x1, -hz, hz, x, z, range, out, &n, max);
            }
        } else if (p->modulo == MURO_ESCALERA) { // sus barandas: la de afuera, entera; la del muro, hasta el descanso
            const MurallaForma *e = muralla_forma(MURO_ESCALERA);
            float hz = 0.5f * e->largo * p->escala, x0 = e->ax0 * p->escala, x1 = e->ax1 * p->escala, zd = hz;
            while (zd > -hz && descanso(p, zd - 0.1f) == false) zd -= 0.1f; // donde empieza el descanso, desde el pie
            caja(p, x0 - 0.16f, x0, -hz, hz, x, z, range, out, &n, max);
            caja(p, x1, x1 + 0.16f, zd, hz, x, z, range, out, &n, max);
        } else if (es_torre(p->modulo)) {
            float a = planta(p);
            if (y >= p->y + p->arriba - MURALLA_ESCALON) { // arriba: las almenas
                caja(p, -a, -p->medio, -a, a, x, z, range, out, &n, max);
                caja(p, p->medio, a, -a, a, x, z, range, out, &n, max);
                caja(p, -p->medio, p->medio, -a, -p->medio, x, z, range, out, &n, max);
                caja(p, -p->medio, p->medio, p->medio, a, x, z, range, out, &n, max);
            } else {
                caja(p, -a, a, -a, a, x, z, range, out, &n, max);
            }
        }
    }
    return n;
}

// ------------------------------------------------------------------ las torres
// La cara de adentro de la torre p, en su X: donde esta su puerta.
static float cara(const MurallaPieza *p) {
    return p->modulo == MURO_TORRE_ADOBE ? muralla_forma(MURO_TORRE_ADOBE)->hoja_x : -planta(p);
}

void muralla_torre_puerta(const Muralla *m, int k, float out[3]) {
    const MurallaPieza *p = &m->pieza[k];
    mundo(p, cara(p) - 0.7f, 0.0f, &out[0], &out[2]);
    out[1] = p->y;
}

void muralla_torre_tope(const Muralla *m, int k, float out[3]) {
    const MurallaPieza *p = &m->pieza[k];
    mundo(p, -0.5f * p->medio, 0.0f, &out[0], &out[2]); // junto a la trampilla, del lado de adentro
    out[1] = p->y + p->arriba;
}

int muralla_torre_cerca(const Muralla *m, float x, float z, float y, float r, bool *bajo) {
    int best = -1;
    float bd = r * r;
    if (!m) return -1;
    for (int k = 0; k < m->piezas; k++) {
        if (!es_torre(m->pieza[k].modulo) || m->pieza[k].roto) continue;
        float pt[3], tp[3];
        muralla_torre_puerta(m, k, pt);
        muralla_torre_tope(m, k, tp);
        float d0 = (pt[0] - x) * (pt[0] - x) + (pt[2] - z) * (pt[2] - z), d1 = (tp[0] - x) * (tp[0] - x) + (tp[2] - z) * (tp[2] - z);
        if (d0 < bd && fabsf(y - pt[1]) < 1.5f) best = k, bd = d0, *bajo = true;
        if (d1 < bd && fabsf(y - tp[1]) < 1.0f) best = k, bd = d1, *bajo = false;
    }
    return best;
}

bool muralla_punto_adarve(const Muralla *m, int k, float t, float out[3]) {
    if (!m || k < 0 || k >= m->piezas || !con_adarve(m->pieza[k].modulo) || m->pieza[k].roto) return false;
    const MurallaPieza *p = &m->pieza[k];
    const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo);
    float hz = 0.5f * f->largo * p->largo - 0.6f;
    mundo(p, 0.5f * (f->ax0 + f->ax1), t * (hz > 0.0f ? hz : 0.0f), &out[0], &out[2]);
    out[1] = p->y + f->adarve;
    return true;
}
