#include "sim/army.h"

#include <math.h>
#include <string.h>

#include "sim/trade.h"

#define PI_F 3.14159265f

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

// ---------------------------------------------------------------- el ejercito
int army_units(const ArmyComp *a) {
    int n = 0;
    for (int k = 0; k < ARMY_UNIT_KINDS; k++) n += a->n[k];
    return n;
}

int army_men(const ArmyComp *a) { return army_units(a) + a->n[ARMY_CHARIOT]; }

static float unit_cost(ArmyUnit u) {
    return u == ARMY_CHARIOT ? ARMY_CHARIOT_COST : u == ARMY_HEAVY ? ARMY_HEAVY_COST : ARMY_MAN_COST;
}

float army_cost(const ArmyComp *a) {
    float c = 0.0f;
    for (int k = 0; k < ARMY_UNIT_KINDS; k++) c += (float)a->n[k] * unit_cost((ArmyUnit)k);
    return c;
}

int army_compose(const City *c, SettleKind k, int max_units, bool campaign, ArmyComp *out) {
    memset(out, 0, sizeof(*out));
    if (!c || c->people <= 0.0f || c->taken || max_units <= 0) return 0;
    bool cap = k == SETTLE_CAPITAL;
    int men = (c->soldiers + c->mercs) * 2 / 3; // un tercio queda en casa, de guardia
    float budget = campaign ? c->silver * ARMY_BUDGET : 1e30f;
    // De a uno, en este orden: el frente de paveses, los soldados, los tiradores y los carros.
    static const ArmyUnit ORDER[] = { ARMY_HEAVY, ARMY_HEAVY,    ARMY_SOLDIER, ARMY_CROSSBOW, ARMY_HEAVY,
                                      ARMY_ARCHER, ARMY_CHARIOT, ARMY_SOLDIER, ARMY_HEAVY,    ARMY_CROSSBOW,
                                      ARMY_ARCHER, ARMY_CHARIOT };
    const int N = (int)(sizeof(ORDER) / sizeof(ORDER[0]));
    int units = 0, misses = 0;
    for (int i = 0; units < max_units && misses < N; i++) {
        ArmyUnit u = ORDER[i % N];
        if (!cap && u == ARMY_HEAVY) u = ARMY_SOLDIER; // la aldea: soldados y tiradores
        if (u == ARMY_CHARIOT && (!cap || !campaign)) u = ARMY_ARCHER;
        int need = u == ARMY_CHARIOT ? 2 : 1;
        float cost = campaign ? unit_cost(u) : 0.0f;
        if (men < need || budget < cost) {
            misses++;
            continue;
        }
        misses = 0;
        out->n[u]++;
        men -= need;
        budget -= cost;
        units++;
    }
    return units;
}

void formation_slot(int i, int n, int cols, float spacing, float cx, float cz, float yaw, float *x, float *z) {
    if (cols < 1) cols = 1;
    if (n < 1) n = 1;
    int row = i / cols, col = i % cols, in_row = n - row * cols;
    if (in_row > cols) in_row = cols;
    if (in_row < 1) in_row = 1;
    float across = ((float)col - (float)(in_row - 1) * 0.5f) * spacing, back = (float)row * spacing;
    float fx = sinf(yaw), fz = cosf(yaw), rx = cosf(yaw), rz = -sinf(yaw); // el frente y la derecha
    *x = cx + rx * across - fx * back;
    *z = cz + rz * across - fz * back;
}

float chariot_speed(float base, float slope, float wade) {
    float k = 1.0f;
    slope = fabsf(slope);
    if (slope > CHARIOT_FLAT) k = fmaxf(0.2f, 1.0f - (slope - CHARIOT_FLAT) * 3.5f); // en la cuesta y lo roto, salta y vuelca
    if (wade > 0.1f) k *= fmaxf(0.08f, 0.45f - 0.35f * wade);                       // las ruedas se hunden en el agua
    return base * k;
}

// ---------------------------------------------------------------- las expediciones de castigo
bool punitive_due(bool overlord, float relation, float grudge, int day, int last) {
    bool angry = (overlord && relation <= PUNITIVE_RELATION) || grudge >= PUNITIVE_GRUDGE;
    return angry && (last <= 0 || day - last >= PUNITIVE_DAYS);
}

float punitive_share(int men, int defenders) {
    if (men <= 0) return 0.0f;
    if (defenders < 0) defenders = 0;
    return clampf((float)men / ((float)men + 2.0f * (float)defenders + 2.0f), 0.1f, 0.6f);
}

static bool plunderable(const char *id) {
    return !strncmp(id, "utileria.consumible.", 20) || !strcmp(id, GRAIN_SACK_ID) || !strcmp(id, SILVER_ID);
}

int stock_plunder(Stockpile *s, float share) {
    if (!s || share <= 0.0f) return 0;
    share = fminf(share, 1.0f);
    int taken = 0;
    for (int i = 0; i < s->n; i++) {
        StockEntry *e = &s->e[i];
        if (e->count <= 0 || !plunderable(e->id)) continue;
        int n = (int)((float)e->count * share);
        if (n < 1 && e->count >= 2) n = 1;
        e->count -= n;
        taken += n;
    }
    return taken;
}

// ---------------------------------------------------------------- el asedio
static float wrap_angle(float a) {
    a = fmodf(a, 2.0f * PI_F);
    return a < 0.0f ? a + 2.0f * PI_F : a;
}

static float cross2(float ax, float az, float bx, float bz) { return ax * bz - az * bx; }

// La distancia (al cuadrado) del punto (px, pz) al paso (x0, z0)-(x1, z1).
static float seg_dist2(float x0, float z0, float x1, float z1, float px, float pz) {
    float vx = x1 - x0, vz = z1 - z0, l2 = vx * vx + vz * vz, t = l2 > 0.0f ? ((px - x0) * vx + (pz - z0) * vz) / l2 : 0.0f;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    float dx = x0 + vx * t - px, dz = z0 + vz * t - pz;
    return dx * dx + dz * dz;
}

// Donde cruza el paso (x0, z0)-(x1, z1) al segmento (ax, az)-(bx, bz): t en [0, 1] del paso, o -1.
static float seg_cross(float x0, float z0, float x1, float z1, float ax, float az, float bx, float bz) {
    float rx = x1 - x0, rz = z1 - z0, sx = bx - ax, sz = bz - az, den = rx * sz - rz * sx;
    if (fabsf(den) < 1e-9f) return -1.0f;
    float qx = ax - x0, qz = az - z0, t = (qx * sz - qz * sx) / den, u = (qx * rz - qz * rx) / den;
    return t >= 0.0f && t <= 1.0f && u >= 0.0f && u <= 1.0f ? t : -1.0f;
}

// Lo que se saca de las torres de la linea: sus angulos, hasta donde llega y lo que queda adentro de todo tramo.
static void line_finish(CityLine *l) {
    float far = 0.0f, in = 1e9f;
    l->a[0] = atan2f(l->z[0], l->x[0]);
    for (int k = 0; k < l->n; k++) {
        int j = (k + 1) % l->n;
        if (k > 0) l->a[k] = l->a[0] + wrap_angle(atan2f(l->z[k], l->x[k]) - l->a[0]);
        far = fmaxf(far, sqrtf(l->x[k] * l->x[k] + l->z[k] * l->z[k]));
        in = fminf(in, sqrtf(seg_dist2(l->x[k], l->z[k], l->x[j], l->z[j], 0.0f, 0.0f)));
    }
    l->reach = far + (l->barbican ? CITY_BARBICAN_OUT + CITY_BARBICAN_HALF : 3.0f);
    if (l->keep > 0 && l->keep <= l->n) { // el torreon sale de la linea su radio
        float rk = sqrtf(l->x[l->keep - 1] * l->x[l->keep - 1] + l->z[l->keep - 1] * l->z[l->keep - 1]);
        l->reach = fmaxf(l->reach, rk + CITY_KEEP_R + 1.0f);
    }
    l->in = in;
}

const CityLine *city_line_ring(void) {
    static CityLine ring;
    if (ring.n == 0) {
        for (int k = 0; k < CITY_WALL_SEGMENTS; k++) {
            float a = (float)k * 2.0f * PI_F / (float)CITY_WALL_SEGMENTS;
            ring.x[k] = CITY_WALL_R * cosf(a), ring.z[k] = CITY_WALL_R * sinf(a);
        }
        for (int g = 0; g < CITY_GATES; g++) ring.gate_seg[g] = (int8_t)(3 * g);
        ring.gates = CITY_GATES, ring.barbican = true, ring.style = CITADEL_RING;
        ring.n = CITY_WALL_SEGMENTS;
        line_finish(&ring);
    }
    return &ring;
}

int city_line_segment(const CityLine *l, float ang) {
    float a = l->a[0] + wrap_angle(ang - l->a[0]);
    int k = 0;
    while (k + 1 < l->n && a >= l->a[k + 1]) k++;
    return k;
}

int city_line_gate(const CityLine *l, int seg) {
    for (int g = 0; g < l->gates; g++)
        if (l->gate_seg[g] == seg) return g;
    return -1;
}

void city_line_seg_mid(const CityLine *l, int seg, float *mx, float *mz, float *ox, float *oz) {
    int k = (seg % l->n + l->n) % l->n, j = (k + 1) % l->n;
    float dx = l->x[j] - l->x[k], dz = l->z[j] - l->z[k], len = sqrtf(dx * dx + dz * dz);
    if (len < 1e-6f) len = 1e-6f;
    *mx = 0.5f * (l->x[k] + l->x[j]), *mz = 0.5f * (l->z[k] + l->z[j]);
    *ox = dz / len, *oz = -dx / len; // afuera: a la derecha de ir de la torre k a la siguiente
}

void city_line_gate_mid(const CityLine *l, int gate, float *mx, float *mz, float *ox, float *oz) {
    city_line_seg_mid(l, gate >= 0 && gate < l->gates ? l->gate_seg[gate] : 0, mx, mz, ox, oz);
}

float city_line_gate_angle(const CityLine *l, int gate) {
    float mx, mz, ox, oz;
    city_line_gate_mid(l, gate, &mx, &mz, &ox, &oz);
    return atan2f(mz, mx);
}

float city_line_dist(const CityLine *l, float ang) {
    int k = city_line_segment(l, ang), j = (k + 1) % l->n;
    float dx = cosf(ang), dz = sinf(ang), ex = l->x[j] - l->x[k], ez = l->z[j] - l->z[k], den = cross2(dx, dz, ex, ez);
    if (fabsf(den) < 1e-6f) return sqrtf(l->x[k] * l->x[k] + l->z[k] * l->z[k]);
    return cross2(l->x[k], l->z[k], ex, ez) / den; // el tramo recto entre dos torres
}

bool city_line_inside(const CityLine *l, float x, float z) { return sqrtf(x * x + z * z) < city_line_dist(l, atan2f(z, x)); }

bool city_line_crossed(const CityLine *l, float x0, float z0, float x1, float z1, int *seg) {
    float s0 = sqrtf(x0 * x0 + z0 * z0) - city_line_dist(l, atan2f(z0, x0)), s1 = sqrtf(x1 * x1 + z1 * z1) - city_line_dist(l, atan2f(z1, x1));
    if ((s0 < 0.0f) == (s1 < 0.0f)) return false;
    // Por donde cruza: el punto del paso que cae sobre la muralla (aprox.: interpolando la distancia).
    float f = s0 / (s0 - s1), x = x0 + (x1 - x0) * f, z = z0 + (z1 - z0) * f;
    if (seg) *seg = city_line_segment(l, atan2f(z, x));
    return true;
}

int city_gate_closed_side(int gate) { return gate % 2 ? -1 : 1; }

// Un punto en las coordenadas de la puerta (X hacia afuera desde la muralla, Z a lo largo), relativo al centro.
static void gate_point(const CityLine *l, int gate, float X, float Z, float *x, float *z) {
    float mx, mz, ox, oz;
    city_line_gate_mid(l, gate, &mx, &mz, &ox, &oz);
    *x = mx + ox * X - oz * Z, *z = mz + oz * X + ox * Z;
}

void city_line_gate_path(const CityLine *l, int gate, float out[CITY_GATE_PATH][2]) {
    float s = (float)city_gate_closed_side(gate);
    if (l->barbican) {
        float far = CITY_BARBICAN_OUT + 2.5f, lane = CITY_BARBICAN_OUT * 0.55f;
        gate_point(l, gate, far, s * (CITY_BARBICAN_HALF + 2.5f), &out[0][0], &out[0][1]);  // afuera, la esquina cerrada
        gate_point(l, gate, far, -s * (CITY_BARBICAN_HALF + 2.5f), &out[1][0], &out[1][1]); // afuera, la esquina de la boca
        gate_point(l, gate, lane, -s * (CITY_BARBICAN_HALF + 3.0f), &out[2][0], &out[2][1]); // la boca
        gate_point(l, gate, lane, 0.0f, &out[3][0], &out[3][1]);                             // el patio, delante de la puerta
    } else { // sin antemuro: afuera a los dos lados de la puerta, delante y en el umbral
        gate_point(l, gate, 5.0f, s * 5.0f, &out[0][0], &out[0][1]);
        gate_point(l, gate, 5.0f, -s * 5.0f, &out[1][0], &out[1][1]);
        gate_point(l, gate, 4.0f, 0.0f, &out[2][0], &out[2][1]);
        gate_point(l, gate, 2.0f, 0.0f, &out[3][0], &out[3][1]);
    }
    gate_point(l, gate, -4.0f, 0.0f, &out[4][0], &out[4][1]); // adentro
}

bool city_line_hit(const CityLine *l, const City *c, bool war, float x0, float z0, float x1, float z1, WallHit *hit) {
    WallHit best = { 2.0f, 0.0f, 0.0f, -1 };
    int passed = -1, seg = -1;
    if (city_line_crossed(l, x0, z0, x1, z1, &seg)) { // la muralla, con sus puertas
        float s0 = sqrtf(x0 * x0 + z0 * z0) - city_line_dist(l, atan2f(z0, x0)), s1 = sqrtf(x1 * x1 + z1 * z1) - city_line_dist(l, atan2f(z1, x1));
        float f = s0 / (s0 - s1), x = x0 + (x1 - x0) * f, z = z0 + (z1 - z0) * f, mx, mz, ox, oz;
        int g = city_line_gate(l, seg);
        city_line_seg_mid(l, seg, &mx, &mz, &ox, &oz);
        bool door = g >= 0 && fabsf(-(x - mx) * oz + (z - mz) * ox) <= CITY_GATE_HALF; // a lo largo, desde el medio de la puerta
        if (g < 0 || !door || (c && !city_gate_open(c, g, war))) best = (WallHit){ f, -oz, ox, g };
        else passed = g;
    }
    for (int g = 0; l->barbican && g < l->gates; g++) { // los antemuros: el muro de adelante y el costado cerrado
        float px, pz, s = (float)city_gate_closed_side(g), w[2][4];
        gate_point(l, g, CITY_BARBICAN_OUT * 0.5f, 0.0f, &px, &pz);
        float r = CITY_BARBICAN_HALF + CITY_BARBICAN_OUT; // lejos de esta puerta, nada
        if (seg_dist2(x0, z0, x1, z1, px, pz) > r * r) continue;
        gate_point(l, g, CITY_BARBICAN_OUT, -CITY_BARBICAN_HALF, &w[0][0], &w[0][1]);
        gate_point(l, g, CITY_BARBICAN_OUT, CITY_BARBICAN_HALF, &w[0][2], &w[0][3]);
        gate_point(l, g, 0.0f, s * CITY_BARBICAN_HALF, &w[1][0], &w[1][1]);
        gate_point(l, g, CITY_BARBICAN_OUT, s * CITY_BARBICAN_HALF, &w[1][2], &w[1][3]);
        for (int k = 0; k < 2; k++) {
            float t = seg_cross(x0, z0, x1, z1, w[k][0], w[k][1], w[k][2], w[k][3]);
            if (t < 0.0f || t >= best.t) continue;
            float dx = w[k][2] - w[k][0], dz = w[k][3] - w[k][1], len = sqrtf(dx * dx + dz * dz);
            best = (WallHit){ t, dx / len, dz / len, -1 };
        }
    }
    bool blocked = best.t <= 1.0f;
    if (hit) *hit = blocked ? best : (WallHit){ 2.0f, 0.0f, 0.0f, passed };
    return blocked;
}

bool city_line_blocks(const CityLine *l, const City *c, bool war, float x0, float z0, float x1, float z1, int *gate) {
    WallHit h;
    bool blocked = city_line_hit(l, c, war, x0, z0, x1, z1, &h);
    if (gate) *gate = h.gate;
    return blocked;
}

// ---------------------------------------------------------------- el rodeo por las puertas
// Los caminos (city_line_route) van por un grafo chico: el camino de cada puerta (city_line_gate_path), adentro de puerta
// a puerta y afuera una vuelta frente a las torres. Con holgura, para que el que camina no roce las esquinas: la muralla
// se cruza solo por el medio de una puerta (a ROUTE_GAP de su centro) y los antemuros se alargan ROUTE_PAD en sus
// puntas. La linea es convexa (city_line_plan): de adentro a adentro se va derecho, y la vuelta de afuera no la corta.
#define ROUTE_GAP (CITY_GATE_HALF - 1.0f)
#define ROUTE_PAD 0.6f
#define ROUTE_RING_OUT (CITY_BARBICAN_OUT + 3.0f) // la vuelta de afuera, mas alla de las torres (con antemuros)
#define ROUTE_RING_BARE 5.0f                      // (sin antemuros)
#define ROUTE_GATE_NODES (CITY_GATES * CITY_GATE_PATH)
#define ROUTE_NODES (ROUTE_GATE_NODES + CITY_LINE_MAX)
#define ROUTE_FAR 1e30f

typedef struct {
    const CityLine *l;
    int nodes;                            // los de las puertas (CITY_GATE_PATH por puerta) y, despues, la vuelta
    float bar[CITY_GATES][2][4];          // los antemuros, alargados: el muro de adelante y el costado cerrado
    float box[CITY_GATES][4];             // y la caja que los contiene: x0, z0, x1, z1
    float gx[CITY_GATES], gz[CITY_GATES]; // el medio de cada puerta
    float ax[CITY_GATES], az[CITY_GATES]; // y a lo largo de ella
    float node[ROUTE_NODES][2];
    float in2, far2; // adentro de todo tramo; y lo mas lejos de una torre (al cuadrado)
} RouteMap;

static int ring_node(const RouteMap *m, int t) { return m->l->gates * CITY_GATE_PATH + t; }

static void route_map(RouteMap *m, const CityLine *l) {
    m->l = l, m->nodes = l->gates * CITY_GATE_PATH + l->n, m->in2 = l->in * l->in, m->far2 = 0.0f;
    float out = l->barbican ? ROUTE_RING_OUT : ROUTE_RING_BARE;
    for (int k = 0; k < l->n; k++) {
        float r = sqrtf(l->x[k] * l->x[k] + l->z[k] * l->z[k]);
        m->far2 = fmaxf(m->far2, r * r);
        m->node[ring_node(m, k)][0] = l->x[k] * (r + out) / r, m->node[ring_node(m, k)][1] = l->z[k] * (r + out) / r;
    }
    for (int g = 0; g < l->gates; g++) {
        float s = (float)city_gate_closed_side(g), ox, oz;
        city_line_gate_mid(l, g, &m->gx[g], &m->gz[g], &ox, &oz);
        m->ax[g] = -oz, m->az[g] = ox;
        city_line_gate_path(l, g, &m->node[g * CITY_GATE_PATH]);
        if (!l->barbican) continue;
        gate_point(l, g, CITY_BARBICAN_OUT, -CITY_BARBICAN_HALF - ROUTE_PAD, &m->bar[g][0][0], &m->bar[g][0][1]);
        gate_point(l, g, CITY_BARBICAN_OUT, CITY_BARBICAN_HALF + ROUTE_PAD, &m->bar[g][0][2], &m->bar[g][0][3]);
        gate_point(l, g, 0.0f, s * CITY_BARBICAN_HALF, &m->bar[g][1][0], &m->bar[g][1][1]);
        gate_point(l, g, CITY_BARBICAN_OUT + ROUTE_PAD, s * CITY_BARBICAN_HALF, &m->bar[g][1][2], &m->bar[g][1][3]);
        float *b = m->box[g], *f = m->bar[g][0], *c = m->bar[g][1];
        b[0] = fminf(fminf(f[0], f[2]), fminf(c[0], c[2])), b[1] = fminf(fminf(f[1], f[3]), fminf(c[1], c[3]));
        b[2] = fmaxf(fmaxf(f[0], f[2]), fmaxf(c[0], c[2])), b[3] = fmaxf(fmaxf(f[1], f[3]), fmaxf(c[1], c[3]));
    }
}

// ¿Se va derecho de (x0, z0) a (x1, z1), con holgura? Exacto: tramo por tramo de la muralla, de torre a torre (un paso
// con los dos extremos afuera tambien puede atravesar la ciudad).
static bool route_clear(const RouteMap *m, float x0, float z0, float x1, float z1) {
    const CityLine *l = m->l;
    float lx = fminf(x0, x1), lz = fminf(z0, z1), hx = fmaxf(x0, x1), hz = fmaxf(z0, z1);
    for (int g = 0; l->barbican && g < l->gates; g++) {
        const float *b = m->box[g];
        if (hx < b[0] || hz < b[1] || lx > b[2] || lz > b[3]) continue; // lejos de este antemuro
        for (int k = 0; k < 2; k++) {
            const float *w = m->bar[g][k];
            if (seg_cross(x0, z0, x1, z1, w[0], w[1], w[2], w[3]) >= 0.0f) return false;
        }
    }
    if (seg_dist2(x0, z0, x1, z1, 0.0f, 0.0f) > m->far2) return true;          // ni se acerca a la muralla
    if (x0 * x0 + z0 * z0 < m->in2 && x1 * x1 + z1 * z1 < m->in2) return true; // bien adentro
    for (int k = 0; k < l->n; k++) {
        int j = (k + 1) % l->n;
        float t = seg_cross(x0, z0, x1, z1, l->x[k], l->z[k], l->x[j], l->z[j]);
        if (t < 0.0f) continue;
        int g = city_line_gate(l, k);
        float x = x0 + (x1 - x0) * t, z = z0 + (z1 - z0) * t;
        if (g < 0 || fabsf((x - m->gx[g]) * m->ax[g] + (z - m->gz[g]) * m->az[g]) > ROUTE_GAP) return false;
    }
    return true;
}

// Los vecinos del nodo i en el grafo (a lo sumo 4): en cada puerta, su camino en orden; adentro, de puerta a puerta;
// afuera, de torre en torre y, de cada puerta, sus dos puntos de afuera a las dos torres de su tramo (el del costado
// cerrado, a la de su costado: Z crece de la torre del principio del tramo a la del final).
static int route_links(const RouteMap *m, int i, int out[4]) {
    const CityLine *l = m->l;
    int n = 0, first = ring_node(m, 0);
    if (i >= first) {
        int t = i - first;
        out[n++] = ring_node(m, (t + 1) % l->n);
        out[n++] = ring_node(m, (t + l->n - 1) % l->n);
        for (int g = 0; g < l->gates && n < 4; g++) {
            int s = l->gate_seg[g];
            bool end = (s + 1) % l->n == t;
            if (s != t && !end) continue;
            out[n++] = g * CITY_GATE_PATH + (end == (city_gate_closed_side(g) > 0) ? 0 : 1);
        }
        return n;
    }
    int g = i / CITY_GATE_PATH, k = i % CITY_GATE_PATH, s = l->gate_seg[g];
    if (k > 0) out[n++] = i - 1;
    if (k < CITY_GATE_PATH - 1) out[n++] = i + 1;
    for (int h = 0; k == CITY_GATE_PATH - 1 && h < l->gates && n < 4; h++)
        if (h != g) out[n++] = h * CITY_GATE_PATH + k;
    if (k <= 1) out[n++] = ring_node(m, (k == 0) == (city_gate_closed_side(g) > 0) ? (s + 1) % l->n : s);
    return n;
}

static float span(float x0, float z0, float x1, float z1) { return sqrtf((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0)); }

bool city_line_route(const CityLine *l, float fx, float fz, float tx, float tz, float *wx, float *wz) {
    if (seg_dist2(fx, fz, tx, tz, 0.0f, 0.0f) > l->reach * l->reach) return false; // nada de la muralla llega mas lejos
    if (city_line_inside(l, fx, fz) && city_line_inside(l, tx, tz)) return false;    // adentro no hay nada en el medio
    RouteMap m;
    route_map(&m, l);
    if (route_clear(&m, fx, fz, tx, tz)) return false;
    // Lo que falta desde cada nodo hasta el destino (Dijkstra desde alla). Si ningun nodo lo ve (un destino metido en un
    // muro), el mas cercano.
    float left[ROUTE_NODES], near = ROUTE_FAR;
    bool done[ROUTE_NODES], seen = false;
    int nearest = 0;
    for (int i = 0; i < m.nodes; i++) {
        float d = span(m.node[i][0], m.node[i][1], tx, tz);
        left[i] = route_clear(&m, m.node[i][0], m.node[i][1], tx, tz) ? d : ROUTE_FAR, done[i] = false;
        seen |= left[i] < ROUTE_FAR;
        if (d < near) near = d, nearest = i;
    }
    if (!seen) left[nearest] = near;
    int open[ROUTE_NODES], no = 0; // los que ya tienen camino y falta abrir
    for (int i = 0; i < m.nodes; i++)
        if (left[i] < ROUTE_FAR) open[no++] = i;
    while (no > 0) {
        int b = 0;
        for (int k = 1; k < no; k++)
            if (left[open[k]] < left[open[b]]) b = k;
        int u = open[b], next[4], nn = route_links(&m, u, next);
        open[b] = open[--no], done[u] = true;
        for (int k = 0; k < nn; k++) {
            int v = next[k];
            float d = left[u] + span(m.node[u][0], m.node[u][1], m.node[v][0], m.node[v][1]);
            if (done[v] || d >= left[v]) continue;
            if (left[v] >= ROUTE_FAR) open[no++] = v;
            left[v] = d;
        }
    }
    // El primer paso: de los nodos que se ven derecho desde aca, el del camino mas corto (sin contar el que ya se piso).
    // Se prueban de menor a mayor: el primero que se ve es ese.
    float cost[ROUTE_NODES];
    for (int i = 0; i < m.nodes; i++) {
        float d = span(fx, fz, m.node[i][0], m.node[i][1]);
        cost[i] = d < 0.25f || left[i] >= ROUTE_FAR ? ROUTE_FAR : d + left[i];
    }
    for (int it = 0; it < m.nodes; it++) {
        int u = -1;
        for (int i = 0; i < m.nodes; i++)
            if (cost[i] < ROUTE_FAR && (u < 0 || cost[i] < cost[u])) u = i;
        if (u < 0) break;
        if (route_clear(&m, fx, fz, m.node[u][0], m.node[u][1])) return *wx = m.node[u][0], *wz = m.node[u][1], true;
        cost[u] = ROUTE_FAR;
    }
    return false; // encerrado: derecho
}

// ---------------------------------------------------------------- el anillo de la estepa (lo de antes)
float city_wall_dist(float ang) { return city_line_dist(city_line_ring(), ang); }
int city_wall_segment(float ang) { return city_line_segment(city_line_ring(), ang); }
int city_segment_gate(int seg) { return seg >= 0 && seg < CITY_WALL_SEGMENTS ? city_line_gate(city_line_ring(), seg) : -1; }
float city_gate_angle(int gate) { return (15.0f + 90.0f * (float)gate) * PI_F / 180.0f; }
bool city_wall_crossed(float x0, float z0, float x1, float z1, int *seg) { return city_line_crossed(city_line_ring(), x0, z0, x1, z1, seg); }
void city_gate_path(int gate, float out[CITY_GATE_PATH][2]) { city_line_gate_path(city_line_ring(), gate, out); }
bool city_route(float fx, float fz, float tx, float tz, float *wx, float *wz) { return city_line_route(city_line_ring(), fx, fz, tx, tz, wx, wz); }
bool city_wall_hit(const City *c, bool war, float x0, float z0, float x1, float z1, WallHit *hit) {
    return city_line_hit(city_line_ring(), c, war, x0, z0, x1, z1, hit);
}
bool city_wall_blocks(const City *c, bool war, float x0, float z0, float x1, float z1, int *gate) {
    return city_line_blocks(city_line_ring(), c, war, x0, z0, x1, z1, gate);
}

// ---------------------------------------------------------------- la linea de cada region
int city_line_stair(const CityLine *l, int seg) {
    if (city_line_gate(l, seg) >= 0) return 0;
    switch ((CitadelStyle)l->style) {
    case CITADEL_RING: return 1;
    case CITADEL_OVAL: return seg % 5 == 0 || seg % 5 == 3 ? 2 : 0;
    case CITADEL_RIDGE: return seg % 2 == 0 ? 1 : 0;
    case CITADEL_PROMONTORY: {
        int d = (seg - l->gate_seg[0] + l->n) % l->n;
        return d == 2 || d == 5 || d == 8 ? 1 : 0;
    }
    case CITADEL_DOUBLE: return seg % 3 == 2 ? 1 : 0;
    case CITADEL_TERRACES: return seg % 4 == 2 ? 1 : 0;
    default: return 0;
    }
}

void city_line_finish(CityLine *l) { line_finish(l); }

CitadelStyle city_citadel_style(Region r) {
    switch (r) {
    case REGION_FOREST: return CITADEL_OVAL;
    case REGION_HIGHLAND: return CITADEL_RIDGE;
    case REGION_FJORD: return CITADEL_PROMONTORY;
    case REGION_DESERT: return CITADEL_DOUBLE;
    default: return CITADEL_RING;
    }
}

// Un numero de 0 a 1 de la ciudad (su semilla) y k: siempre el mismo.
static float line_hash(uint32_t s, int k) {
    uint32_t h = s * 0x9E3779B1u ^ (uint32_t)(k + 1) * 0x85EBCA6Bu;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12, h *= 0x297A2D39u, h ^= h >> 15;
    return (float)(h >> 8) / 16777216.0f;
}

static float ground_at(const World *w, float cx, float cz, float a, float r) { return world_height(w, cx + cosf(a) * r, cz + sinf(a) * r); }

// Hasta donde sigue lo alto en la direccion a: el muro va donde el suelo no cayo mas de drop desde h0, de rmin a rmax.
static float high_reach(const World *w, float cx, float cz, float a, float h0, float drop, float rmin, float rmax) {
    float r = rmin;
    for (float t = rmin; t <= rmax + 0.01f; t += 3.0f) {
        if (ground_at(w, cx, cz, a, t) < h0 - drop) break;
        r = t;
    }
    return fminf(r + 1.5f, rmax);
}

// El radio de una elipse de semiejes A (a lo largo de su eje) y B, a th de su eje.
static float ellipse_r(float A, float B, float th) {
    float c = B * cosf(th), s = A * sinf(th);
    return A * B / sqrtf(c * c + s * s);
}

// Lo convexo: la torre que queda adentro de la cuerda de sus vecinas sale, por su radio, hasta la cuerda.
static void convexify(CityLine *l) {
    for (int pass = 0; pass < 12; pass++) {
        bool moved = false;
        for (int k = 0; k < l->n; k++) {
            int i = (k + l->n - 1) % l->n, j = (k + 1) % l->n;
            float ex = l->x[j] - l->x[i], ez = l->z[j] - l->z[i];
            if (cross2(ex, ez, l->x[k] - l->x[i], l->z[k] - l->z[i]) <= 0.0f) continue; // afuera de la cuerda: convexa
            float r = sqrtf(l->x[k] * l->x[k] + l->z[k] * l->z[k]), ux = l->x[k] / r, uz = l->z[k] / r, den = cross2(ex, ez, ux, uz);
            if (fabsf(den) < 1e-6f) continue;
            float t = cross2(ex, ez, l->x[i], l->z[i]) / den * 1.001f;
            l->x[k] = ux * t, l->z[k] = uz * t, moved = true;
        }
        if (!moved) break;
    }
}

// Las torres en a0 + k * 360 / n (mas su desvio), a su radio.
static void line_polar(CityLine *l, int n, float a0, const float *off, const float *r) {
    l->n = n;
    for (int k = 0; k < n; k++) {
        float a = a0 + (float)k * 2.0f * PI_F / (float)n + (off ? off[k] : 0.0f);
        l->x[k] = cosf(a) * r[k], l->z[k] = sinf(a) * r[k];
    }
}

// Que no pase de rmax ni baje de rmin desde el centro (la torre k).
static void clamp_tower(CityLine *l, int k, float rmin, float rmax) {
    float r = sqrtf(l->x[k] * l->x[k] + l->z[k] * l->z[k]), t = r < rmin ? rmin : r > rmax ? rmax : r;
    if (r > 1e-3f) l->x[k] *= t / r, l->z[k] *= t / r;
}

#define LINE_FAR 47.0f // lo mas lejos del centro que va una torre: adentro de la huella (WORLD_FOOT_CAPITAL)

bool city_line_plan(const World *w, int idx, CityLine *out) {
    if (!w || !out || idx < 0 || idx >= w->settlement_count || idx >= SETTLEMENTS_MAX) return false;
    const Settlement *s = &w->settlements[idx];
    if (s->kind != SETTLE_CAPITAL) return false;
    memset(out, 0, sizeof(*out));
    for (int g = 0; g < CITY_GATES; g++) out->gate_seg[g] = -1;
    CitadelStyle st = city_citadel_style((Region)s->region);
    uint32_t seed = w->seed * 2654435761u ^ (uint32_t)(idx + 1) * 0x27D4EB2Fu ^ 0xC17ADE1Au;
    float cx = s->x, cz = s->z, h0 = world_height(w, cx, cz), r[CITY_LINE_MAX], off[CITY_LINE_MAX];
    switch (st) {
    case CITADEL_OVAL: { // a lo largo de la ladera (o, en el llano, hacia donde caiga), dos puertas en las puntas del eje corto
        float gx = world_height(w, cx + 25.0f, cz) - world_height(w, cx - 25.0f, cz), gz = world_height(w, cx, cz + 25.0f) - world_height(w, cx, cz - 25.0f);
        float phi = gx * gx + gz * gz > 0.25f ? atan2f(gz, gx) + 0.5f * PI_F : line_hash(seed, 0) * PI_F;
        for (int k = 0; k < 10; k++) r[k] = ellipse_r(45.0f, 32.0f, (float)k * 2.0f * PI_F / 10.0f);
        line_polar(out, 10, phi, NULL, r);
        out->gates = 2, out->gate_seg[0] = 2, out->gate_seg[1] = 7;
        break;
    }
    case CITADEL_RIDGE:        // sobre lo alto de la cresta: alargada a lo largo de ella; una puerta en cada punta
    case CITADEL_PROMONTORY: { // sobre lo alto del promontorio, redondeada; la puerta hacia donde sigue la tierra alta
        bool ridge = st == CITADEL_RIDGE;
        int n = ridge ? 12 : 10;
        float phi = 0.0f, best = -1e9f;
        for (int j = 0; j < 8; j++) { // el eje de lo alto: el que mas alto queda a los dos lados, a 40 m
            float a = (float)j * PI_F / 8.0f, h = ground_at(w, cx, cz, a, 40.0f) + ground_at(w, cx, cz, a + PI_F, 40.0f);
            if (h > best) best = h, phi = a;
        }
        float a0 = ridge ? phi - PI_F / (float)n : phi, step = 2.0f * PI_F / (float)n;
        // Las puertas, primero: en la cresta, una en cada punta; en el promontorio, en el tramo que mira a la tierra mas
        // alta a 70 m. Sus torres van sin desvio, para que el tramo alcance para el porton.
        if (ridge) {
            out->gates = 2, out->gate_seg[0] = 0, out->gate_seg[1] = (int8_t)(n / 2), out->barbican = true;
        } else {
            int gs = 0;
            float hb = -1e9f;
            for (int k = 0; k < n; k++) {
                float h = ground_at(w, cx, cz, a0 + ((float)k + 0.5f) * step, 70.0f);
                if (h > hb) hb = h, gs = k;
            }
            out->gates = 1, out->gate_seg[0] = (int8_t)gs;
        }
        for (int k = 0; k < n; k++) {
            bool door = false;
            for (int g = 0; g < out->gates; g++) door |= k == out->gate_seg[g] || k == (out->gate_seg[g] + 1) % n;
            off[k] = door ? 0.0f : (line_hash(seed, 10 + k) - 0.5f) * 0.25f * step;
            float th = (float)k * step + off[k] + (ridge ? -0.5f * step : 0.0f), base = ridge ? ellipse_r(LINE_FAR, 33.0f, th) : 44.0f;
            r[k] = high_reach(w, cx, cz, a0 + (float)k * step + off[k], h0, ridge ? 5.0f : 4.0f, 27.0f, base) * (0.97f + 0.06f * line_hash(seed, 30 + k));
            r[k] = fminf(fmaxf(r[k], 27.0f), LINE_FAR);
        }
        for (int pass = 0; pass < (ridge ? 1 : 2); pass++) { // lo quebrado, sin dientes
            float q[CITY_LINE_MAX];
            for (int k = 0; k < n; k++) q[k] = 0.25f * r[(k + n - 1) % n] + 0.5f * r[k] + 0.25f * r[(k + 1) % n];
            memcpy(r, q, sizeof(float) * (size_t)n);
        }
        line_polar(out, n, a0, off, r);
        for (int g = 0; g < out->gates; g++) { // las torres de cada puerta: el tramo, largo para el porton (y su antemuro)
            int a = out->gate_seg[g], b = (a + 1) % n;
            clamp_tower(out, a, 36.0f, out->barbican ? 41.0f : LINE_FAR), clamp_tower(out, b, 36.0f, out->barbican ? 41.0f : LINE_FAR);
        }
        convexify(out); // sale solo hasta la cuerda de sus vecinas: no pasa de LINE_FAR
        if (!ridge) { // el torreon: en el tramo opuesto a la puerta, la torre de suelo mas alto
            int k0 = (out->gate_seg[0] + n / 2) % n, k1 = (k0 + 1) % n;
            out->keep = (uint8_t)(1 + (world_height(w, cx + out->x[k1], cz + out->z[k1]) > world_height(w, cx + out->x[k0], cz + out->z[k0]) ? k1 : k0));
        }
        break;
    }
    case CITADEL_DOUBLE: { // el cuadrado de afuera: el lado sin puerta hacia el agua mas cercana (el oasis)
        float th = line_hash(seed, 0) * 2.0f * PI_F, near = 500.0f;
        for (int i = 0; i < w->lake_count; i++) {
            float d = sqrtf((w->lakes[i].x - cx) * (w->lakes[i].x - cx) + (w->lakes[i].z - cz) * (w->lakes[i].z - cz));
            if (d < near) near = d, th = atan2f(w->lakes[i].z - cz, w->lakes[i].x - cx);
        }
        const float H = CITY_DOUBLE_OUTER, G = 7.3f; // el medio lado y el medio ancho del tramo de cada puerta (el porton, entre sus torres)
        out->n = 12;
        for (int j = 0; j < 4; j++) {
            float a = th + (float)j * 0.5f * PI_F, ux = cosf(a), uz = sinf(a); // el medio del lado j y hacia afuera
            float S[3] = { -H, -G, G };                                          // la esquina y las dos torres de la puerta
            for (int k = 0; k < 3; k++) out->x[3 * j + k] = ux * H - uz * S[k], out->z[3 * j + k] = uz * H + ux * S[k];
        }
        out->gates = 2, out->gate_seg[0] = 4, out->gate_seg[1] = 10; // los lados 1 y 3: a los costados del oasis
        out->inner = 16.0f, out->inner_yaw = th + 0.5f * PI_F;       // el de adentro, con su puerta hacia la principal
        break;
    }
    default: *out = *city_line_ring(); break;
    }
    out->style = (uint8_t)st;
    line_finish(out);
    return true;
}

bool city_at_war(const City *c, bool overlord, float relation) {
    if (!c || c->people <= 0.0f || c->taken) return false;
    return !city_trades(c, overlord, relation);
}

bool city_gate_open(const City *c, int gate, bool war) {
    if (gate < 0 || gate >= CITY_GATES) return false;
    return !war || ((c->gates_burnt >> gate) & 1);
}

void city_siege_day(City *c, SettleKind k) {
    if (c->people <= 0.0f) return;
    c->grain = fmaxf(0.0f, c->grain - c->people * CITY_SIEGE_EAT);
    c->silver = fmaxf(0.0f, c->silver - city_taxes(c, k) * 0.5f); // no entra el comercio: la mitad de los impuestos
    c->unrest = clampf(c->unrest + 0.02f, 0.0f, 1.0f);
}

int city_burn_grain(City *c) {
    if (c->people <= 0.0f || c->grain <= 0.0f) return 0;
    float burnt = fminf(c->grain, fmaxf(c->grain * CITY_FIRE_GRAIN, 40.0f));
    c->grain -= burnt;
    c->unrest = clampf(c->unrest + 0.03f, 0.0f, 1.0f);
    return (int)burnt;
}

int city_garrison_floor(const City *c, SettleKind k) {
    int target = (int)(c->people / (k == SETTLE_CAPITAL ? 25.0f : 40.0f)); // la de una ciudad libre
    return target / 5 > 2 ? target / 5 : 2;
}

bool city_surrenders(const City *c, SettleKind k) {
    if (!c || c->people <= 0.0f || c->taken) return false;
    if (c->soldiers + c->mercs <= city_garrison_floor(c, k)) return true;
    if (c->grain < c->people * CITY_STARVING) return true;
    return c->unrest >= CITY_REVOLT;
}

void city_take(City *c, int day) {
    c->taken = day > 0 ? day : 1;
    c->soldiers = 0;
    c->mercs = 0;
    c->grudge = 0.0f;
    c->unrest = clampf(c->unrest + 0.1f, 0.0f, 1.0f);
}

int city_vassal_tribute(City *c, SettleKind k) {
    if (!c->taken || c->people <= 0.0f) return 0;
    float want = city_taxes(c, k) * (float)DAYS_PER_SEASON * 0.5f;
    int pay = (int)fminf(want, c->silver);
    if (pay < 0) pay = 0;
    c->silver -= (float)pay;
    return pay;
}

int peace_price(int members) { return 3 * tribute_due(members); }
