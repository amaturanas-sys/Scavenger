#include "sim/caves.h"

#include <math.h>
#include <string.h>

#include "sim/combat.h"
#include "sim/lang.h"
#include "sim/world.h"

#define CAVE_PI 3.14159265f
#define RING_SPAN 3.6652f    // rad: el anillo va de un lado de la boca al otro (210 grados)
#define RING_START 1.8326f   // rad: la primera recamara (a), a 105 grados del frente
#define RING_RMAX 9.5f       // m: la recamara mas grande
#define WIND_TRIES 8         // las vueltas de un pasillo (respaldo): intentos antes de dejarlo recto
#define WIND_MAX 12.0f       // m: lo mas que se aparta un pasillo de la recta
#define CLEAR_ROOM 1.5f      // m: lo menos que pasa un pasillo de una sala (ademas de su medio ancho)
#define CLEAR_PASS 0.8f      // m: lo menos que hay entre dos pasillos (ademas de sus anchos)
#define SHARED_NEAR 4.0f     // m: junto a la sala que comparten, dos pasillos pueden acercarse (salen de ella)
// El caminante al azar que cava cada pasillo (salvo la bajada): avanza a pasos cortos, tuerce al azar y el destino lo
// llama un poco en cada paso. Sale y entra en linea recta (WALK_DIRECT) para que la abertura de la sala quede cubierta.
#define WALK_STEP 0.8f       // m: lo que avanza cada paso
#define WALK_TURN 0.95f      // rad: lo mas que tuerce la direccion en un paso
#define WALK_PULL 0.14f      // rad: cuanto lo endereza hacia el destino en un paso
#define WALK_TRIES 24        // intentos antes de caer en las vueltas de senos
#define WALK_MAX 384         // pasos maximos de un intento
#define WALK_DIRECT 3.8f     // m: lo recto que sale y entra de las salas (menos que SHARED_NEAR: cabe en la franja comun)
#define WALK_MIN_TORT 1.06f  // x: lo que debe rodear al camino recto para servir
#define WALK_MAX_TORT 2.6f   // x: lo mas largo que puede quedar (respecto de la recta)
#define WALK_MARGIN 0.18f    // m: holgura de mas al cavar, para que el eje muestreado no roce al pasar (codos)
#define WALK_SMOOTH 2        // pases de suavado del eje muestreado (quita los codos vivos del caminante)
#define WALK_MAX_BEND 0.90f  // rad: lo mas que puede torcer el eje muestreado entre dos tramos
#define WALK_SELF_ARC 4.5f   // m: lo que hay que recorrer para que dos partes del mismo pasillo puedan estar cerca
#define WALK_SELF_MIN 2.4f   // m: lo minimo que se acercan dos partes del mismo pasillo ya separadas

static uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    return x ^ (x >> 16);
}

static float unit(uint32_t *state) {
    *state = mix(*state + 0x9E3779B9u);
    return (float)(*state & 0x00FFFFFFu) / 16777215.0f;
}

static float dist_xz(float ax, float az, float bx, float bz) { return sqrtf((ax - bx) * (ax - bx) + (az - bz) * (az - bz)); }

// ---------------------------------------------------------------- la planta
static void room_center(const Cave *c, int room, float *x, float *z) {
    if (room == CAVE_MOUTH) *x = 0.0f, *z = CAVE_VEST_Z;
    else *x = c->rooms[room].x, *z = c->rooms[room].z;
}

static float room_radius(const Cave *c, int room) { return room == CAVE_MOUTH ? CAVE_VEST_R : c->rooms[room].radius; }
static float room_floor(const Cave *c, int room) { return room == CAVE_MOUTH ? 0.0f : c->rooms[room].floor_y; }

// Los extremos de un pasillo: en el borde de sus salas (la boca: el del vestibulo, con el suelo en 0).
void cave_corridor_ends(const Cave *c, int k, float *ax, float *az, float *ay, float *bx, float *bz, float *by) {
    const CaveCorridor *cr = &c->corridors[k];
    *ax = cr->px[0], *az = cr->pz[0], *ay = room_floor(c, cr->from);
    *bx = cr->px[CAVE_PATH_PTS - 1], *bz = cr->pz[CAVE_PATH_PTS - 1], *by = room_floor(c, cr->to);
}

// El punto de un tramo mas cercano a (x, z): la distancia, y cuanto del eje queda antes (along, en m).
static float path_nearest(const CaveCorridor *cr, float x, float z, float *along) {
    float best = 1e30f, acc = 0.0f;
    if (along) *along = 0.0f;
    for (int j = 0; j < CAVE_PATH_PTS - 1; j++) {
        float ax = cr->px[j], az = cr->pz[j], dx = cr->px[j + 1] - ax, dz = cr->pz[j + 1] - az, l2 = dx * dx + dz * dz, l = sqrtf(l2);
        float u = l2 > 1e-8f ? ((x - ax) * dx + (z - az) * dz) / l2 : 0.0f;
        u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
        float d = dist_xz(x, z, ax + dx * u, az + dz * u);
        if (d < best) {
            best = d;
            if (along) *along = acc + l * u;
        }
        acc += l;
    }
    return best;
}

float cave_corridor_distance(const Cave *c, int k, float x, float z) { return path_nearest(&c->corridors[k], x, z, NULL); }

// Los escalones (C13): de unos 17 cm, tantos como entren enteros en el desnivel.
#define STEP_RISE 0.17f
int cave_corridor_steps(const Cave *c, int k, float *riser) {
    const CaveCorridor *cr = &c->corridors[k];
    float dy = room_floor(c, cr->to) - room_floor(c, cr->from);
    int n = (int)(fabsf(dy) / STEP_RISE + 0.5f);
    if (c->kind != CAVE_EMPIRE || k == 0 || cr->one_way || cr->slope <= 0.3f || n < 2) n = 0;
    if (riser) *riser = n ? dy / (float)n : 0.0f;
    return n;
}

float cave_step_height(const Cave *c, int k, float along) {
    const CaveCorridor *cr = &c->corridors[k];
    float y0 = room_floor(c, cr->from), y1 = room_floor(c, cr->to), u = cr->length > 1e-4f ? along / cr->length : 0.0f, r;
    u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
    int n = cave_corridor_steps(c, k, &r);
    if (!n) return y0 + (y1 - y0) * u;
    int j = (int)floorf(u * (float)n + 0.5f); // el escalon j va de (j - 1/2) / n a (j + 1/2) / n del largo: la rampa lo cruza por su medio
    return y0 + r * (float)(j < 0 ? 0 : j > n ? n : j);
}

void cave_corridor_at(const Cave *c, int k, float t, float *x, float *z, float *y, float *dx, float *dz) {
    const CaveCorridor *cr = &c->corridors[k];
    float want = (t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t) * cr->length, acc = 0.0f;
    int j = 0;
    float sx = cr->px[1] - cr->px[0], sz = cr->pz[1] - cr->pz[0], l = sqrtf(sx * sx + sz * sz);
    for (; j < CAVE_PATH_PTS - 2 && acc + l < want; j++) {
        acc += l;
        sx = cr->px[j + 2] - cr->px[j + 1], sz = cr->pz[j + 2] - cr->pz[j + 1], l = sqrtf(sx * sx + sz * sz);
    }
    float u = l > 1e-6f ? (want - acc) / l : 0.0f;
    u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
    if (x) *x = cr->px[j] + sx * u;
    if (z) *z = cr->pz[j] + sz * u;
    if (y) *y = room_floor(c, cr->from) + (room_floor(c, cr->to) - room_floor(c, cr->from)) * (cr->length > 1e-4f ? want / cr->length : 0.0f);
    if (dx) *dx = l > 1e-6f ? sx / l : 0.0f;
    if (dz) *dz = l > 1e-6f ? sz / l : 1.0f;
}

// El eje: la recta del borde de una sala al de la otra, apartada de costado por w(u) = sen(pi u) * (a1 sen(pi u) +
// a2 sen(2 pi u) + a3 sen(3 pi u) + a4 sen(4 pi u)): hasta tres vueltas. Sale y llega en la direccion de la recta (w y
// w' son 0 en los extremos).
static void build_path(Cave *c, CaveCorridor *cr, const float a[4]) {
    float fx, fz, tx, tz;
    room_center(c, cr->from, &fx, &fz);
    room_center(c, cr->to, &tx, &tz);
    float d = dist_xz(fx, fz, tx, tz);
    float ux = d > 1e-4f ? (tx - fx) / d : 0.0f, uz = d > 1e-4f ? (tz - fz) / d : 1.0f;
    float ax = fx + ux * room_radius(c, cr->from), az = fz + uz * room_radius(c, cr->from);
    float bx = tx - ux * room_radius(c, cr->to), bz = tz - uz * room_radius(c, cr->to);
    cr->length = 0.0f;
    for (int j = 0; j < CAVE_PATH_PTS; j++) {
        float u = (float)j / (float)(CAVE_PATH_PTS - 1), s = sinf(CAVE_PI * u);
        float w = s * (a[0] * s + a[1] * sinf(2.0f * CAVE_PI * u) + a[2] * sinf(3.0f * CAVE_PI * u) + a[3] * sinf(4.0f * CAVE_PI * u));
        cr->px[j] = ax + (bx - ax) * u - uz * w, cr->pz[j] = az + (bz - az) * u + ux * w;
        if (j > 0) cr->length += dist_xz(cr->px[j], cr->pz[j], cr->px[j - 1], cr->pz[j - 1]);
    }
    cr->slope = fabsf(room_floor(c, cr->to) - room_floor(c, cr->from)) / fmaxf(cr->length, 0.5f);
}

// Si el eje del pasillo k pasa lejos de las salas que no son suyas (y no vuelve a entrar en las suyas) y de los otros
// pasillos (hasta upto; los que comparten una sala pueden acercarse junto a ella, de donde salen).
static bool path_clear(const Cave *c, int k, int upto) {
    const CaveCorridor *cr = &c->corridors[k];
    for (int j = 1; j < CAVE_PATH_PTS - 1; j++) {
        float x = cr->px[j], z = cr->pz[j];
        for (int r = -1; r < c->room_count; r++) {
            float rx, rz, rad = room_radius(c, r), d;
            room_center(c, r, &rx, &rz);
            d = dist_xz(x, z, rx, rz);
            bool own = r == cr->from || r == cr->to;
            if (own ? d < rad - 0.05f : d < rad + CAVE_CORRIDOR_HALF + CLEAR_ROOM) return false;
        }
        for (int m = 0; m < upto; m++) {
            if (m == k) continue;
            const CaveCorridor *o = &c->corridors[m];
            int shared = o->from == cr->from || o->to == cr->from ? cr->from : o->from == cr->to || o->to == cr->to ? cr->to : -99;
            if (shared != -99) {
                float sx, sz;
                room_center(c, shared, &sx, &sz);
                if (dist_xz(x, z, sx, sz) < room_radius(c, shared) + SHARED_NEAR) continue;
            }
            if (path_nearest(o, x, z, NULL) < 2.0f * CAVE_CORRIDOR_HALF + CLEAR_PASS) return false;
        }
    }
    return true;
}

static float walk_wrap(float a) {
    while (a > CAVE_PI) a -= 2.0f * CAVE_PI;
    while (a < -CAVE_PI) a += 2.0f * CAVE_PI;
    return a;
}

static float walk_seg_dist(float x, float z, float ax, float az, float bx, float bz) {
    float dx = bx - ax, dz = bz - az, l2 = dx * dx + dz * dz, u = l2 > 1e-8f ? ((x - ax) * dx + (z - az) * dz) / l2 : 0.0f;
    u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
    return dist_xz(x, z, ax + dx * u, az + dz * u);
}

// Los tramos rectos de salida y de llegada de todos los pasillos que se van a cavar: el caminante no los pisa (salvo
// junto a una sala que comparta), para que la salida y la llegada de los que vienen despues queden libres.
typedef struct {
    int room; // la sala del extremo (el tramo sale de ella o entra a ella)
    float ax, az, bx, bz;
} CaveLeg;

typedef struct {
    int n;
    int from[CAVE_CORRIDORS_MAX], to[CAVE_CORRIDORS_MAX];
    CaveLeg leg[CAVE_CORRIDORS_MAX][2];
} CavePlan;

static void plan_points(const Cave *c, int from, int to, float *ax, float *az, float *bx, float *bz) {
    float fx, fz, tx, tz;
    room_center(c, from, &fx, &fz);
    room_center(c, to, &tx, &tz);
    float d = dist_xz(fx, fz, tx, tz);
    float ux = d > 1e-4f ? (tx - fx) / d : 0.0f, uz = d > 1e-4f ? (tz - fz) / d : 1.0f;
    *ax = fx + ux * room_radius(c, from), *az = fz + uz * room_radius(c, from);
    *bx = tx - ux * room_radius(c, to), *bz = tz - uz * room_radius(c, to);
}

static void plan_add(CavePlan *p, const Cave *c, int from, int to) {
    if (p->n >= CAVE_CORRIDORS_MAX) return;
    int k = p->n++;
    p->from[k] = from, p->to[k] = to;
    float ax, az, bx, bz;
    plan_points(c, from, to, &ax, &az, &bx, &bz);
    float fx, fz, tx, tz;
    room_center(c, from, &fx, &fz);
    room_center(c, to, &tx, &tz);
    float d = dist_xz(fx, fz, tx, tz), ux = d > 1e-4f ? (tx - fx) / d : 0.0f, uz = d > 1e-4f ? (tz - fz) / d : 1.0f;
    p->leg[k][0] = (CaveLeg){ from, ax, az, ax + ux * WALK_DIRECT, az + uz * WALK_DIRECT };
    p->leg[k][1] = (CaveLeg){ to, bx - ux * WALK_DIRECT, bz - uz * WALK_DIRECT, bx, bz };
}

// Si (x, z) sirve para el caminante del pasillo k (que va de from a to): en roca maciza, a CLEAR_ROOM de las salas que
// no son suyas (y de las suyas tambien, salvo en la salida y la llegada: own_loose) y a CLEAR_PASS de los otros
// pasillos. Junto a la sala que comparten dos pasillos pueden acercarse, pero cada vertice del viejo que queda fuera de
// esa franja tiene que seguir lejos del nuevo (es lo que mira path_clear, en los dos sentidos).
static bool walker_clear(const Cave *c, int k, int from, int to, float x, float z, bool own_loose, const CavePlan *plan) {
    for (int r = -1; r < c->room_count; r++) {
        float rx, rz, rad = room_radius(c, r), d;
        room_center(c, r, &rx, &rz);
        d = dist_xz(x, z, rx, rz);
        bool own = r == from || r == to;
        if (own && own_loose) {
            if (d < rad - 0.05f) return false;
        } else if (d < rad + CAVE_CORRIDOR_HALF + CLEAR_ROOM + WALK_MARGIN) return false;
    }
    const float need = 2.0f * CAVE_CORRIDOR_HALF + CLEAR_PASS + WALK_MARGIN;
    for (int m = 0; m < k; m++) {
        const CaveCorridor *o = &c->corridors[m];
        int shared = o->from == from || o->to == from ? from : o->from == to || o->to == to ? to : -99;
        if (shared == -99) {
            if (path_nearest(o, x, z, NULL) < need) return false;
            continue;
        }
        float sx, sz;
        room_center(c, shared, &sx, &sz);
        float safe = room_radius(c, shared) + SHARED_NEAR;
        if (dist_xz(x, z, sx, sz) >= safe && path_nearest(o, x, z, NULL) < need) return false;
        for (int j = 1; j < CAVE_PATH_PTS - 1; j++)
            if (dist_xz(o->px[j], o->pz[j], sx, sz) >= safe && dist_xz(x, z, o->px[j], o->pz[j]) < need) return false;
    }
    for (int m = k + 1; m < plan->n; m++) { // los tramos rectos de los pasillos que faltan (fuera de la franja comun)
        bool near_shared = false;
        for (int e = 0; e < 2 && !near_shared; e++) {
            int rm = e ? plan->to[m] : plan->from[m];
            if (rm != from && rm != to) continue;
            float rx, rz;
            room_center(c, rm, &rx, &rz);
            near_shared = dist_xz(x, z, rx, rz) < room_radius(c, rm) + SHARED_NEAR;
        }
        if (near_shared) continue;
        for (int e = 0; e < 2; e++) {
            const CaveLeg *lg = &plan->leg[m][e];
            if (walk_seg_dist(x, z, lg->ax, lg->az, lg->bx, lg->bz) < need) return false;
        }
    }
    return true;
}

// El tramo recto de salida (o de llegada) del caminante, desde el borde de la sala hasta WALK_DIRECT adentro de la roca.
static bool walker_leg_clear(const Cave *c, int k, int from, int to, float sx, float sz, float ex, float ez, const CavePlan *plan) {
    for (int i = 0; i <= 24; i++) {
        float u = (float)i / 24.0f;
        if (!walker_clear(c, k, from, to, sx + (ex - sx) * u, sz + (ez - sz) * u, true, plan)) return false;
    }
    return true;
}

static float walk_ss_dist(float ax, float az, float bx, float bz, float cx, float cz, float dx, float dz) {
    float o1 = (bx - ax) * (cz - az) - (bz - az) * (cx - ax), o2 = (bx - ax) * (dz - az) - (bz - az) * (dx - ax);
    float o3 = (dx - cx) * (az - cz) - (dz - cz) * (ax - cx), o4 = (dx - cx) * (bz - cz) - (dz - cz) * (bx - cx);
    if (((o1 > 0.0f && o2 < 0.0f) || (o1 < 0.0f && o2 > 0.0f)) && ((o3 > 0.0f && o4 < 0.0f) || (o3 < 0.0f && o4 > 0.0f))) return 0.0f;
    float d = walk_seg_dist(ax, az, cx, cz, dx, dz);
    float e = walk_seg_dist(bx, bz, cx, cz, dx, dz);
    if (e < d) d = e;
    e = walk_seg_dist(cx, cz, ax, az, bx, bz);
    if (e < d) d = e;
    e = walk_seg_dist(dx, dz, ax, az, bx, bz);
    return e < d ? e : d;
}

// El eje muestreado tiene que poder recorrerse: sin codos vivos y sin volver sobre si mismo (dos tramos ya separados no
// se acercan mas de WALK_SELF_MIN), para que cave_route lo siga sin saltar de un tramo a otro.
static bool walker_shape_ok(const CaveCorridor *cr) {
    float acc[CAVE_PATH_PTS];
    acc[0] = 0.0f;
    for (int j = 1; j < CAVE_PATH_PTS; j++) {
        acc[j] = acc[j - 1] + dist_xz(cr->px[j], cr->pz[j], cr->px[j - 1], cr->pz[j - 1]);
        if (j < CAVE_PATH_PTS - 1) {
            float ax = cr->px[j] - cr->px[j - 1], az = cr->pz[j] - cr->pz[j - 1];
            float bx = cr->px[j + 1] - cr->px[j], bz = cr->pz[j + 1] - cr->pz[j];
            float la = sqrtf(ax * ax + az * az), lb = sqrtf(bx * bx + bz * bz);
            float dot = la > 1e-6f && lb > 1e-6f ? (ax * bx + az * bz) / (la * lb) : 1.0f;
            if (acosf(dot > 1.0f ? 1.0f : dot < -1.0f ? -1.0f : dot) > WALK_MAX_BEND) return false;
        }
    }
    for (int i = 0; i < CAVE_PATH_PTS - 1; i++)
        for (int j = i + 2; j < CAVE_PATH_PTS - 1; j++)
            if (acc[j] - acc[i + 1] > WALK_SELF_ARC && walk_ss_dist(cr->px[i], cr->pz[i], cr->px[i + 1], cr->pz[i + 1], cr->px[j], cr->pz[j], cr->px[j + 1], cr->pz[j + 1]) < WALK_SELF_MIN)
                return false;
    return true;
}

// Un pasillo cavado por el caminante: sale en linea recta de from, vaga a pasos cortos torciendo al azar y con el destino
// llamandolo, y entra en linea recta a to. Se prueba varias veces; la primera que queda en roca maciza, que rodea al
// camino recto (WALK_MIN_TORT) y que no se pasa de largo, sirve. El eje se muestrea en CAVE_PATH_PTS puntos parejos.
static bool build_walker(Cave *c, int k, uint32_t *w, const CavePlan *plan) {
    const CaveCorridor *cr = &c->corridors[k];
    int from = cr->from, to = cr->to;
    float fx, fz, tx, tz;
    room_center(c, from, &fx, &fz);
    room_center(c, to, &tx, &tz);
    float d = dist_xz(fx, fz, tx, tz);
    float ux = d > 1e-4f ? (tx - fx) / d : 0.0f, uz = d > 1e-4f ? (tz - fz) / d : 1.0f;
    float ax = fx + ux * room_radius(c, from), az = fz + uz * room_radius(c, from);
    float bx = tx - ux * room_radius(c, to), bz = tz - uz * room_radius(c, to);
    float chord = dist_xz(ax, az, bx, bz);
    if (chord <= 2.0f * WALK_DIRECT + WALK_STEP) return false;
    float aox = ax + ux * WALK_DIRECT, aoz = az + uz * WALK_DIRECT;
    float bix = bx - ux * WALK_DIRECT, biz = bz - uz * WALK_DIRECT;
    if (!walker_leg_clear(c, k, from, to, ax, az, aox, aoz, plan)) return false;
    if (!walker_leg_clear(c, k, from, to, bix, biz, bx, bz, plan)) return false;
    static float px[WALK_MAX + 6], pz[WALK_MAX + 6]; // estaticos: un solo hilo, y no pesan en la pila
    for (int tryn = 0; tryn < WALK_TRIES; tryn++) {
        int np = 0;
        px[np] = ax, pz[np] = az, np++;
        px[np] = aox, pz[np] = aoz, np++;
        float cx = aox, cz = aoz, heading = atan2f(uz, ux);
        bool arrived = false, failed = false;
        float spread = WALK_TURN * (0.72f + 0.4f * (float)tryn / (float)WALK_TRIES);
        for (int step = 0; step < WALK_MAX && !failed; step++) {
            float dx = bix - cx, dz = biz - cz, dt = sqrtf(dx * dx + dz * dz);
            if (dt <= WALK_STEP * 3.0f) { // cerca del destino: si hay paso recto, entra por el
                bool straight = true;
                for (int i = 1; i <= 16 && straight; i++) {
                    float u = (float)i / 16.0f;
                    straight = walker_clear(c, k, from, to, cx + (bix - cx) * u, cz + (biz - cz) * u, false, plan);
                }
                if (straight || dt <= WALK_STEP * 1.05f) {
                    px[np] = bix, pz[np] = biz, np++;
                    px[np] = bx, pz[np] = bz, np++;
                    arrived = true;
                    break;
                }
            }
            float ta = atan2f(dz, dx), walked = 2.0f * WALK_DIRECT + (float)(np - 2) * WALK_STEP;
            if (walked > chord * WALK_MAX_TORT) { failed = true; break; }
            bool moved = false;
            for (int turn = 0; turn < 16 && !moved; turn++) {
                float span = turn < 8 ? spread : CAVE_PI;
                float h = heading + (unit(w) * 2.0f - 1.0f) * span;
                h += walk_wrap(ta - h) * (turn < 8 ? fminf(WALK_PULL * (float)(turn + 1), 0.55f) : 0.08f);
                float nx = cx + cosf(h) * WALK_STEP, nz = cz + sinf(h) * WALK_STEP;
                if (!walker_clear(c, k, from, to, nx, nz, false, plan)) continue;
                if (!walker_clear(c, k, from, to, (cx + nx) * 0.5f, (cz + nz) * 0.5f, false, plan)) continue;
                cx = nx, cz = nz, heading = h;
                px[np] = cx, pz[np] = cz, np++;
                moved = true;
            }
            if (!moved) failed = true;
        }
        if (!arrived) continue;
        float total = 0.0f;
        for (int i = 1; i < np; i++) total += dist_xz(px[i], pz[i], px[i - 1], pz[i - 1]);
        if (total < chord * WALK_MIN_TORT || total > chord * WALK_MAX_TORT) continue;
        CaveCorridor *out = &c->corridors[k];
        // Los extremos y la mitad de cada tramo recto quedan fijos y en su eje: cave_route entra y sale por ahi, y asi no
        // oscila entre el umbral de la sala y el primer punto del centro. El resto (de un tramo recto al otro) se muestrea.
        out->px[0] = ax, out->pz[0] = az;
        out->px[1] = ax + ux * WALK_DIRECT * 0.5f, out->pz[1] = az + uz * WALK_DIRECT * 0.5f;
        out->px[CAVE_PATH_PTS - 2] = bx - ux * WALK_DIRECT * 0.5f, out->pz[CAVE_PATH_PTS - 2] = bz - uz * WALK_DIRECT * 0.5f;
        out->px[CAVE_PATH_PTS - 1] = bx, out->pz[CAVE_PATH_PTS - 1] = bz;
        out->px[2] = px[1], out->pz[2] = pz[1];
        out->px[CAVE_PATH_PTS - 3] = px[np - 2], out->pz[CAVE_PATH_PTS - 3] = pz[np - 2];
        float core = 0.0f;
        for (int i = 2; i <= np - 2; i++) core += dist_xz(px[i], pz[i], px[i - 1], pz[i - 1]);
        int seg = 2;
        float seg0 = 0.0f, sl = dist_xz(px[2], pz[2], px[1], pz[1]);
        for (int j = 3; j < CAVE_PATH_PTS - 2; j++) {
            float want = core * (float)(j - 2) / (float)(CAVE_PATH_PTS - 5);
            while (seg < np - 2 && seg0 + sl < want) {
                seg0 += sl;
                seg++;
                sl = dist_xz(px[seg], pz[seg], px[seg - 1], pz[seg - 1]);
            }
            float u = sl > 1e-6f ? (want - seg0) / sl : 0.0f;
            u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
            out->px[j] = px[seg - 1] + (px[seg] - px[seg - 1]) * u;
            out->pz[j] = pz[seg - 1] + (pz[seg] - pz[seg - 1]) * u;
        }
        for (int pass = 0; pass < WALK_SMOOTH; pass++) { // suavado: un codo vivo no se puede recorrer
            float sx[CAVE_PATH_PTS], sz[CAVE_PATH_PTS];
            sx[0] = out->px[0], sz[0] = out->pz[0], sx[1] = out->px[1], sz[1] = out->pz[1];
            sx[CAVE_PATH_PTS - 2] = out->px[CAVE_PATH_PTS - 2], sz[CAVE_PATH_PTS - 2] = out->pz[CAVE_PATH_PTS - 2];
            sx[CAVE_PATH_PTS - 1] = out->px[CAVE_PATH_PTS - 1], sz[CAVE_PATH_PTS - 1] = out->pz[CAVE_PATH_PTS - 1];
            for (int j = 2; j < CAVE_PATH_PTS - 2; j++) {
                sx[j] = 0.25f * out->px[j - 1] + 0.5f * out->px[j] + 0.25f * out->px[j + 1];
                sz[j] = 0.25f * out->pz[j - 1] + 0.5f * out->pz[j] + 0.25f * out->pz[j + 1];
            }
            memcpy(out->px, sx, sizeof sx), memcpy(out->pz, sz, sizeof sz);
        }
        out->length = 0.0f;
        for (int j = 1; j < CAVE_PATH_PTS; j++) out->length += dist_xz(out->px[j], out->pz[j], out->px[j - 1], out->pz[j - 1]);
        if (out->length < chord * WALK_MIN_TORT || out->length > chord * WALK_MAX_TORT) continue;
        if (!walker_shape_ok(out)) continue;
        out->slope = fabsf(room_floor(c, to) - room_floor(c, from)) / fmaxf(out->length, 0.5f);
        bool clear = path_clear(c, k, k);
        for (int j = 1; j < CAVE_PATH_PTS && clear; j++) { // tambien a lo largo de cada tramo, cada 12 cm (los codos)
            float sx = out->px[j - 1], sz = out->pz[j - 1], ex = out->px[j], ez = out->pz[j];
            int sub = 1 + (int)ceilf(dist_xz(sx, sz, ex, ez) / 0.12f);
            for (int i = 0; i <= sub; i++) {
                float u = (float)i / (float)sub;
                if (!walker_clear(c, k, from, to, sx + (ex - sx) * u, sz + (ez - sz) * u, true, plan)) { clear = false; break; }
            }
        }
        if (clear) return true;
    }
    return false;
}

// Un pasillo nuevo: recto si no hay azar (la bajada). Si no, lo cava el caminante al azar; si no encuentra paso, cae en
// las vueltas de senos de siempre, cada intento mas suave (al final, recto).
static void add_corridor(Cave *c, int from, int to, bool one_way, uint32_t *wind, const CavePlan *plan) {
    if (c->corridor_count >= CAVE_CORRIDORS_MAX) return;
    int k = c->corridor_count++;
    CaveCorridor *cr = &c->corridors[k];
    memset(cr, 0, sizeof(*cr));
    cr->from = from, cr->to = to, cr->one_way = one_way;
    const float straight[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (!wind) {
        build_path(c, cr, straight);
        return;
    }
    if (build_walker(c, k, wind, plan)) return;
    build_path(c, cr, straight);
    float chord = cr->length;
    static const float LO[4] = { 0.05f, 0.05f, 0.04f, 0.03f }, HI[4] = { 0.12f, 0.12f, 0.09f, 0.07f }; // de la recta, en cada onda
    for (int tryn = 0; tryn < WIND_TRIES; tryn++) {
        float soft = 1.0f - 0.11f * (float)tryn, a[4], peak = 0.0f;
        for (int i = 0; i < 4; i++) {
            float side = unit(wind) < 0.5f ? -1.0f : 1.0f;
            a[i] = side * (LO[i] + (HI[i] - LO[i]) * unit(wind)) * chord * soft;
            peak += fabsf(a[i]);
        }
        if (peak > WIND_MAX)
            for (int i = 0; i < 4; i++) a[i] *= WIND_MAX / peak;
        build_path(c, cr, a);
        if (path_clear(c, k, k)) return;
    }
    build_path(c, cr, straight);
}

// ---------------------------------------------------------------- lo de adentro
static CaveObject *add_object(Cave *c, CaveObjectKind kind, int room, float x, float z, float y, float size) {
    if (c->object_count >= CAVE_OBJECTS_MAX || room < 0 || room >= c->room_count) return NULL;
    CaveObject *o = &c->objects[c->object_count++];
    memset(o, 0, sizeof(*o));
    o->kind = (uint8_t)kind, o->room = (uint8_t)room;
    o->x = x, o->z = z, o->y = y, o->size = size;
    return o;
}

// Un lugar en el suelo de una sala (frac: de su radio) o junto a su pared.
static void floor_spot(const Cave *c, int room, uint32_t *s, float fmin, float fmax, float *x, float *z) {
    const CaveRoom *r = &c->rooms[room];
    float a = unit(s) * 2.0f * CAVE_PI, f = fmin + unit(s) * (fmax - fmin);
    *x = r->x + sinf(a) * r->radius * f, *z = r->z + cosf(a) * r->radius * f;
}

static float ceiling(const Cave *c, int room) { return c->rooms[room].floor_y + (room == 0 ? 2.0f : 1.0f) * CAVE_ROOM_HEIGHT; }

// Un lugar de la pared de una sala (angulo a) sin pasillo a menos de un metro: lo de la pared (celdas, antorchas,
// vetas, depositos, pinturas, telarañas) no tapa la entrada de un pasillo.
static bool wall_free(const Cave *c, int room, float a) {
    const CaveRoom *r = &c->rooms[room];
    for (int k = -1; k <= 1; k++)
        if (cave_door_at(c, room, a + (float)k / r->radius)) return false;
    return true;
}

// Junto a la pared, en un angulo libre (si no lo encuentra, en el ultimo probado).
static void wall_spot(const Cave *c, int room, uint32_t *s, float frac, float *x, float *z) {
    const CaveRoom *r = &c->rooms[room];
    float a = unit(s) * 2.0f * CAVE_PI;
    for (int k = 0; k < 16 && !wall_free(c, room, a); k++) a += 0.45f;
    *x = r->x + sinf(a) * r->radius * frac, *z = r->z + cosf(a) * r->radius * frac;
}

// n objetos de un tipo, cada uno en una sala al azar (o en la dada), en el suelo o en la pared.
static void scatter(Cave *c, uint32_t *s, CaveObjectKind kind, int n, int room, bool wall, float above, float size) {
    for (int i = 0; i < n; i++) {
        int rm = room >= 0 ? room : (int)(unit(s) * (float)c->room_count) % c->room_count;
        float x, z;
        if (wall) wall_spot(c, rm, s, 0.86f + unit(s) * 0.04f, &x, &z);
        else floor_spot(c, rm, s, 0.15f, 0.72f, &x, &z);
        CaveObject *o = add_object(c, kind, rm, x, z, c->rooms[rm].floor_y + above, size * (0.75f + 0.5f * unit(s)));
        if (o && (kind == COBJ_TORCH || kind == COBJ_FIRE)) o->lit = c->kind != CAVE_ABANDONED && c->kind != CAVE_ANIMAL;
    }
}

static int count(uint32_t *s, int lo, int hi) { return lo + (int)(unit(s) * (float)(hi - lo + 1)) % (hi - lo + 1); }

static void furnish(Cave *c, uint32_t *s) {
    bool animal = c->kind == CAVE_ANIMAL, ruin = c->kind == CAVE_ABANDONED;
    bool lived = c->kind >= CAVE_BANDITS; // forajidos, tribu, imperio
    int deep = 1 + (c->room_count - 2) / 2; // una recamara del fondo: el calabozo
    // Lo que se toma o se rescata, primero (si no caben todos, sobran adornos, no esto).
    if (lived || ruin) { // el calabozo: celdas con cadenas; en las habitadas, a veces con un prisionero
        int cells = count(s, 1, 3);
        float a = unit(s) * 2.0f * CAVE_PI;
        for (int i = 0; i < cells; i++, a += 2.1f / c->rooms[deep].radius) { // una junto a otra, sin tapar un pasillo
            const CaveRoom *r = &c->rooms[deep];
            for (int k = 0; k < 16 && !wall_free(c, deep, a); k++) a += 0.45f;
            CaveObject *o = add_object(c, COBJ_CELL, deep, r->x + sinf(a) * r->radius * 0.78f, r->z + cosf(a) * r->radius * 0.78f, r->floor_y, 1.0f);
            if (o && lived && unit(s) < 0.65f) {
                float k = unit(s);
                PrisonerKind pk = c->kind == CAVE_BANDITS ? (k < 0.35f ? PRISONER_SHEPHERD : k < 0.6f ? PRISONER_HUNTER : k < 0.75f ? PRISONER_SMITH : PRISONER_OUTLAW)
                                                          : (k < 0.3f ? PRISONER_SHEPHERD : k < 0.55f ? PRISONER_HUNTER : k < 0.8f ? PRISONER_SMITH : PRISONER_OUTLAW);
                o->prisoner = (uint8_t)(1 + pk);
            }
        }
    }
    if (lived) {
        scatter(c, s, COBJ_CHEST, count(s, 1, 3), -1, false, 0.0f, 1.0f);
        scatter(c, s, COBJ_ARMS, c->kind == CAVE_TRIBE ? count(s, 0, 1) : count(s, 1, 2), -1, true, 0.0f, 1.0f);
        scatter(c, s, COBJ_AMPHORA, count(s, 1, 3), -1, false, 0.0f, 1.0f);
    } else if (ruin) {
        scatter(c, s, COBJ_CHEST, count(s, 0, 1), -1, false, 0.0f, 1.0f);
        scatter(c, s, COBJ_AMPHORA, count(s, 0, 2), -1, false, 0.0f, 1.0f);
    }
    if (animal || ruin) {
        scatter(c, s, COBJ_LOOT, count(s, 1, 2), 0, false, 0.0f, 1.0f); // el botin, en la Cisterna
        scatter(c, s, COBJ_WEAPON, count(s, 0, 2), -1, false, 0.0f, 1.0f);
        int nests = count(s, 1, 2);
        for (int i = 0; i < nests; i++) {
            int rm = 1 + (int)(unit(s) * (float)(c->room_count - 1)) % (c->room_count - 1);
            float x, z;
            floor_spot(c, rm, s, 0.3f, 0.7f, &x, &z);
            add_object(c, COBJ_NEST, rm, x, z, c->rooms[rm].floor_y, 1.0f);
            if (animal) add_object(c, COBJ_EGGS, rm, x, z, c->rooms[rm].floor_y + 0.18f, (float)count(s, 2, 5));
        }
    }
    scatter(c, s, COBJ_BONES, animal ? count(s, 2, 4) : count(s, 1, 2), -1, false, 0.0f, 1.0f);
    scatter(c, s, COBJ_VEIN, count(s, 1, 3), -1, true, 1.2f, 1.0f);
    // La luz y lo de quien vivio alli.
    if (lived || ruin) {
        for (int rm = 0; rm < c->room_count; rm++) // antorchas en la Cisterna y en la mitad de las recamaras
            if (rm == 0 || unit(s) < 0.5f) scatter(c, s, COBJ_TORCH, rm == 0 ? 2 : 1, rm, true, 1.8f, 1.0f);
        scatter(c, s, COBJ_FIRE, 1, 0, false, 0.0f, 1.0f);
        scatter(c, s, COBJ_COLUMN, c->kind == CAVE_EMPIRE ? count(s, 2, 4) : count(s, 0, 2), 0, false, 0.0f, 1.0f);
        scatter(c, s, COBJ_PAINTING, c->kind == CAVE_EMPIRE ? 1 : count(s, 1, 3), 0, true, 1.5f, 1.0f);
    }
    if (animal) scatter(c, s, COBJ_PREY, count(s, 1, 3), -1, false, 0.0f, 1.0f);
    // Lo comun a todas: la cueva misma.
    scatter(c, s, COBJ_BLOOD, animal ? count(s, 1, 2) : count(s, 0, 1), -1, false, 0.02f, 1.0f);
    scatter(c, s, COBJ_PUDDLE, count(s, 0, 2), 0, false, 0.02f, 1.0f);
    scatter(c, s, COBJ_WEB, count(s, 1, 3), -1, true, 2.4f, 1.0f);
    scatter(c, s, COBJ_INSECTS, count(s, 1, 2), -1, false, 0.6f, 1.0f);
    for (int rm = 0; rm < c->room_count; rm++) {
        int n = count(s, 1, 2);
        for (int i = 0; i < n; i++) {
            float x, z;
            floor_spot(c, rm, s, 0.1f, 0.8f, &x, &z);
            add_object(c, COBJ_STALACTITE, rm, x, z, ceiling(c, rm), 0.7f + unit(s) * 0.8f);
        }
        if (unit(s) < 0.6f) scatter(c, s, COBJ_STALAGMITE, 1, rm, false, 0.0f, 1.0f);
    }
}

void cave_generate(Cave *c, uint32_t world_seed, int index, float x, float z, int region, int species) {
    memset(c, 0, sizeof(*c));
    uint32_t s = mix(world_seed ^ (uint32_t)(index + 1) * 0xA511E9B3u);
    uint32_t wind = mix(s ^ 0x7A11C0DEu); // las vueltas de los pasillos: otro hilo, para que los objetos salgan como antes
    c->x = x, c->z = z, c->region = region, c->animal_species = species;
    c->yaw = (unit(&s) * 2.0f - 1.0f) * CAVE_PI;
    float k = unit(&s);
    c->kind = k < 0.40f ? CAVE_ANIMAL : k < 0.55f ? CAVE_ABANDONED : k < 0.75f ? CAVE_BANDITS : k < 0.87f ? CAVE_TRIBE : CAVE_EMPIRE;
    // La bajada, la mas empinada: del vestibulo a la Cisterna (de 13 a 17 m de radio), D metros abajo con una pendiente
    // de 1,1 a 1,3. Cada medida sale del mismo numero al azar que en la v0.13 (antes, la Cisterna de 7 a 9 m).
    float cr = 13.0f + unit(&s) * 4.0f, depth = CAVE_DEPTH_MIN + unit(&s) * CAVE_DEPTH_SPAN, steep = 1.1f + unit(&s) * 0.2f;
    const float start = CAVE_VEST_Z + CAVE_VEST_R; // donde empieza la bajada
    float cz = start + cr + depth / steep;
    int ring = 3 + (int)(unit(&s) * 7.0f);
    if (ring > 9) ring = 9;
    c->room_count = 1 + ring;
    // El anillo, de un lado de la boca al otro por el fondo: alto junto a la boca (a e i, a 4 m) y hondo al
    // fondo (a 1,5 m de la Cisterna). Lo bastante ancho para que las salas no se pisen, que entre ellas haya al menos
    // CAVE_CORRIDOR_MIN de pasillo y que no empinen mas de 0,8.
    float step = RING_SPAN / (float)(ring - 1);
    int half = (ring - 1) / 2;
    float drop = (depth - 5.5f) / (float)(half > 0 ? half : 1); // lo que baja de una recamara a la siguiente
    float need = (2.0f * RING_RMAX + CAVE_CORRIDOR_MIN + drop / 0.8f) / (2.0f * sinf(step * 0.5f));
    float R = fmaxf(cr + RING_RMAX + CAVE_CORRIDOR_MIN + unit(&s) * 6.0f, need);
    float rr[CAVE_ROOMS_MAX];
    for (int i = 0; i < ring; i++) rr[i] = 6.5f + unit(&s) * 3.0f;
    for (int i = 0; i < ring; i++) {
        float phi = RING_START - (float)i * step;
        int e = i < ring - 1 - i ? i : ring - 1 - i; // pasos desde el extremo mas cercano
        float fy = -4.0f - drop * (float)(e < half ? e : half) + (unit(&s) - 0.5f) * 0.6f;
        c->rooms[1 + i] = (CaveRoom){ sinf(phi) * R, cz + cosf(phi) * R, fy, rr[i] };
    }
    // La Cisterna, 1,5 m bajo la recamara mas honda del fondo.
    float deepest = 0.0f;
    for (int i = 1; i < c->room_count; i++) deepest = fminf(deepest, c->rooms[i].floor_y);
    c->rooms[0] = (CaveRoom){ 0.0f, cz, deepest - 1.5f, cr };
    // La bajada se ajusta a la Cisterna: siempre la mas empinada.
    c->rooms[0].z = start + cr + (1.5f - deepest) / steep;
    for (int i = 1; i < c->room_count; i++) c->rooms[i].z += c->rooms[0].z - cz;
    // Los pasillos: la bajada (sin vuelta, recta), las dos salidas (a e i), el anillo y las subidas de la Cisterna; todos
    // menos la bajada, los cava el caminante. Primero el plan de los tramos rectos de cada uno (las salidas y llegadas),
    // para que ninguno los pise.
    int mid = 1 + (ring - 1) / 2;
    CavePlan plan;
    memset(&plan, 0, sizeof(plan));
    plan_add(&plan, c, CAVE_MOUTH, 0);
    plan_add(&plan, c, CAVE_MOUTH, 1);
    plan_add(&plan, c, CAVE_MOUTH, ring);
    for (int i = 1; i < ring; i++) plan_add(&plan, c, i, i + 1);
    plan_add(&plan, c, 0, mid);
    if (ring % 2 == 0) plan_add(&plan, c, 0, mid + 1); // con un anillo par, las dos del fondo estan igual de hondas
    add_corridor(c, CAVE_MOUTH, 0, true, NULL, &plan);
    add_corridor(c, CAVE_MOUTH, 1, false, &wind, &plan);
    add_corridor(c, CAVE_MOUTH, ring, false, &wind, &plan);
    for (int i = 1; i < ring; i++) add_corridor(c, i, i + 1, false, &wind, &plan);
    add_corridor(c, 0, mid, false, &wind, &plan);
    if (ring % 2 == 0) add_corridor(c, 0, mid + 1, false, &wind, &plan);
    furnish(c, &s);
}

// ---------------------------------------------------------------- las reglas
bool cave_room_reachable(const Cave *c, int from, int to) {
    // Nodos: la boca (0) y las salas (1..n).
    bool seen[CAVE_ROOMS_MAX + 1] = { false };
    int queue[CAVE_ROOMS_MAX + 1], head = 0, tail = 0;
    int nf = from + 1, nt = to + 1;
    if (nf < 0 || nf > c->room_count || nt < 0 || nt > c->room_count) return false;
    seen[nf] = true;
    queue[tail++] = nf;
    while (head < tail) {
        int node = queue[head++];
        if (node == nt) return true;
        for (int i = 0; i < c->corridor_count; i++) {
            const CaveCorridor *p = &c->corridors[i];
            int a = p->from + 1, b = p->to + 1;
            int next = a == node ? b : (b == node && !p->one_way) ? a : -1;
            if (next >= 0 && next <= c->room_count && !seen[next]) seen[next] = true, queue[tail++] = next;
        }
    }
    return false;
}

bool cave_layout_valid(const Cave *c) {
    if (c->room_count < 4 || c->room_count > CAVE_ROOMS_MAX || c->corridor_count < c->room_count + 1) return false;
    const CaveCorridor *down = &c->corridors[0];
    if (down->from != CAVE_MOUTH || down->to != 0 || !down->one_way) return false;
    for (int i = 0; i < c->room_count; i++) {
        const CaveRoom *a = &c->rooms[i];
        if (a->radius <= 0.0f || a->floor_y >= 0.0f || a->z <= 0.0f) return false; // todo adentro y abajo
        if (dist_xz(a->x, a->z, 0.0f, CAVE_VEST_Z) < a->radius + CAVE_VEST_R + 2.0f) return false; // ni sobre el vestibulo
        if (i > 0 && a->floor_y <= c->rooms[0].floor_y) return false; // la Cisterna, lo mas hondo
        for (int j = i + 1; j < c->room_count; j++) // las salas no se pisan
            if (dist_xz(a->x, a->z, c->rooms[j].x, c->rooms[j].z) < a->radius + c->rooms[j].radius + 2.0f) return false;
        if (!cave_room_reachable(c, CAVE_MOUTH, i)) return false; // se llega
        if (!cave_room_reachable(c, i, CAVE_MOUTH)) return false; // y se sale
    }
    for (int i = 1; i < c->corridor_count; i++) // la bajada es la unica sin vuelta y la mas empinada
        if (c->corridors[i].one_way || c->corridors[i].slope >= down->slope) return false;
    for (int i = 0; i < c->corridor_count; i++) { // largos, y sin pisar salas ajenas ni otros pasillos
        if (c->corridors[i].length < CAVE_CORRIDOR_MIN) return false;
        if (!path_clear(c, i, c->corridor_count)) return false;
    }
    return true;
}

static bool in_corridor(const Cave *c, int k, float x, float z, float *y, float *t) {
    const CaveCorridor *cr = &c->corridors[k];
    float along = 0.0f;
    if (path_nearest(cr, x, z, &along) > CAVE_CORRIDOR_HALF) return false;
    float u = cr->length > 1e-4f ? along / cr->length : 0.0f;
    if (t) *t = u;
    if (y) *y = room_floor(c, cr->from) + (room_floor(c, cr->to) - room_floor(c, cr->from)) * u;
    return true;
}

// El suelo de una sala: su circulo (hasta radius - 0,15) y, si no hay un pasillo, la franja que sigue a su pared (hasta
// WALK_GAP de ella).
#define WALK_GAP 0.45f
static bool in_room(const Cave *c, int i, float x, float z, bool band) {
    const CaveRoom *r = &c->rooms[i];
    float dx = x - r->x, dz = z - r->z, d2 = dx * dx + dz * dz, inner = r->radius - 0.15f;
    if (d2 < inner * inner) return true;
    float outer = r->radius * 1.1f + 0.3f; // mas alla de la pared mas lejana (cave_wall_radius), nada
    if (!band || d2 > outer * outer) return false;
    return sqrtf(d2) < cave_wall_radius(c, i, atan2f(dx, dz)) - WALK_GAP;
}

bool cave_door_at(const Cave *c, int room, float a) {
    bool vest = room == CAVE_VESTIBULE || room < 0 || room >= c->room_count;
    float cx = vest ? 0.0f : c->rooms[room].x, cz = vest ? CAVE_VEST_Z : c->rooms[room].z;
    float d = cave_wall_radius(c, room, a) + 0.3f;
    int where = 0;
    return cave_floor(c, cx + sinf(a) * d, cz + cosf(a) * d, NULL, &where) && where >= CAVE_IN_CORRIDOR;
}

void cave_door_edges(const Cave *c, int room, float a, float *lo, float *hi) {
    float step = 0.05f / (cave_wall_radius(c, room, a) + 0.3f); // de a 5 cm y, en el borde, a la mitad cada vez
    for (int side = 0; side < 2; side++) {
        float s = side ? 1.0f : -1.0f, in = a, out = a;
        if (cave_door_at(c, room, a))
            for (int k = 0; k < 200 && cave_door_at(c, room, out); k++) in = out, out += s * step;
        for (int k = 0; k < 14 && out != in; k++) {
            float m = (in + out) * 0.5f;
            if (cave_door_at(c, room, m)) in = m;
            else out = m;
        }
        *(side ? hi : lo) = in;
    }
}

bool cave_floor(const Cave *c, float x, float z, float *y, int *where) {
    for (int i = 0; i < c->room_count; i++) {
        if (in_room(c, i, x, z, false)) {
            if (y) *y = c->rooms[i].floor_y;
            if (where) *where = i;
            return true;
        }
    }
    if (dist_xz(x, z, 0.0f, CAVE_VEST_Z) < CAVE_VEST_R - 0.15f) { // el vestibulo, llano
        if (y) *y = 0.0f;
        if (where) *where = CAVE_VESTIBULE;
        return true;
    }
    // Donde se cruzan (junto a una sala), cuenta el pasillo que se puede subir.
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < c->corridor_count; k++) {
            if (c->corridors[k].one_way != (pass == 1)) continue;
            if (in_corridor(c, k, x, z, y, NULL)) {
                if (where) *where = CAVE_IN_CORRIDOR + k;
                return true;
            }
        }
    for (int i = 0; i < c->room_count; i++) { // la franja junto a la pared de cada sala (donde no sale un pasillo)
        if (in_room(c, i, x, z, true)) {
            if (y) *y = c->rooms[i].floor_y;
            if (where) *where = i;
            return true;
        }
    }
    return false;
}

bool cave_step_ok(const Cave *c, float x, float z, float nx, float nz) {
    int where;
    if (!cave_floor(c, nx, nz, NULL, &where)) return false;
    if (where == CAVE_IN_CORRIDOR + 0) { // la bajada: solo hacia la Cisterna (lo que se avanza por su eje)
        float t0 = 0.0f, t1 = 0.0f;
        path_nearest(&c->corridors[0], x, z, &t0);
        path_nearest(&c->corridors[0], nx, nz, &t1);
        if (dist_xz(x, z, c->rooms[0].x, c->rooms[0].z) < c->rooms[0].radius) t0 = c->corridors[0].length; // desde la Cisterna
        if (t1 < t0 - 1e-4f) return false;
    }
    return true;
}

void cave_entry(const Cave *c, float *x, float *z, float *yaw) {
    (void)c;
    *x = 0.0f, *z = 0.9f, *yaw = 0.0f;
}

bool cave_at_exit(const Cave *c, float x, float z) {
    (void)c;
    return z < 0.1f && fabsf(x) < CAVE_CORRIDOR_HALF + 0.3f;
}

void cave_to_world(const Cave *c, float lx, float lz, float *wx, float *wz) {
    float s = sinf(c->yaw), co = cosf(c->yaw); // +z de la cueva: (sin yaw, cos yaw) del mundo
    *wx = c->x + lz * s + lx * co;
    *wz = c->z + lz * co - lx * s;
}

void cave_from_world(const Cave *c, float wx, float wz, float *lx, float *lz) {
    float s = sinf(c->yaw), co = cosf(c->yaw), dx = wx - c->x, dz = wz - c->z;
    *lz = dx * s + dz * co;
    *lx = dx * co - dz * s;
}

float cave_ceiling(const Cave *c, int where, float floor_y) {
    if (where >= 0 && where < c->room_count) return ceiling(c, where);
    if (where == CAVE_VESTIBULE) return CAVE_VEST_HEIGHT;
    return floor_y + CAVE_CORRIDOR_HEIGHT;
}

// ---------------------------------------------------------------- la roca de cada sala
int cave_room_sides(const Cave *c, int room) {
    if (c->kind != CAVE_EMPIRE) return 0;
    bool vest = room == CAVE_VESTIBULE || room < 0 || room >= c->room_count;
    return vest ? 6 : room == 0 ? 12 : 8;
}

// La forma de cada tipo (el paso 2 del plan): cuanto entra y sale la pared con el angulo. Todas quedan entre radius + 0,3
// y radius * 1,1 + 0,3 (las labradas, apenas mas en las esquinas): ahi termina el suelo de la sala y por eso los pasillos
// pasan lejos (CLEAR_ROOM). El suelo llega hasta WALK_GAP de la pared, y siempre hasta radius - 0,15.
float cave_wall_radius(const Cave *c, int room, float a) {
    bool vest = room == CAVE_VESTIBULE || room < 0 || room >= c->room_count;
    float r = vest ? CAVE_VEST_R : c->rooms[room].radius, ph = vest ? -1.0f : (float)room;
    int sides = cave_room_sides(c, room);
    if (sides > 0) { // labrada: lados rectos, el medio de cada uno a radius + 0,45 del centro
        float s = 2.0f * CAVE_PI / (float)sides, u = fmodf(a + s * 0.5f, s);
        if (u < 0.0f) u += s;
        return (r + 0.45f) / cosf(u - s * 0.5f);
    }
    float n; // de -1 a 1
    switch (c->kind) {
    case CAVE_ANIMAL: // el karst: lobulos grandes y entrantes chicos
        n = 0.45f * sinf(2.0f * a + ph * 1.3f) + 0.33f * sinf(5.0f * a + ph * 0.7f) + 0.22f * sinf(11.0f * a + ph * 2.1f);
        break;
    case CAVE_ABANDONED: // natural, con los bordes de lo que se cayo
        n = 0.55f * sinf(3.0f * a + ph * 1.7f) + 0.3f * sinf(7.0f * a + ph * 0.9f) + 0.15f * sinf(13.0f * a + ph);
        break;
    case CAVE_TRIBE: // gastada por generaciones: redonda y lisa
        return r + 0.3f + 0.035f * r * (1.0f + 0.7f * sinf(2.0f * a + ph * 1.1f) + 0.3f * sinf(4.0f * a + ph * 0.6f));
    default: // la de los forajidos: picada a medias
        n = 0.65f * sinf(3.0f * a + ph * 1.7f) + 0.35f * sinf(7.0f * a + ph * 0.9f);
        break;
    }
    return r + 0.3f + 0.05f * r * (1.0f + n);
}

void cave_room_profile(const Cave *c, int room, int j, float *frac, float *height) {
    static const float F[CAVE_PROFILE_PTS] = { 1.0f, 1.0f, 1.0f, 0.93f, 0.8f, 0.6f, 0.33f, 0.0f };
    static const float V[CAVE_PROFILE_PTS] = { 0.0f, 0.0f, 0.0f, 0.42f, 0.7f, 0.88f, 0.97f, 1.0f }; // de la pared a la clave
    // Las labradas: la cornisa (entra sin subir) y una cupula.
    static const float FC[CAVE_PROFILE_PTS] = { 1.0f, 1.0f, 1.0f, 0.95f, 0.84f, 0.64f, 0.36f, 0.0f };
    static const float VC[CAVE_PROFILE_PTS] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.45f, 0.78f, 0.95f, 1.0f };
    bool vest = room == CAVE_VESTIBULE || room < 0 || room >= c->room_count, carved = cave_room_sides(c, room) > 0;
    float wall = vest ? CAVE_CORRIDOR_HEIGHT : (room == 0 ? 2.0f : 1.0f) * CAVE_WALL_HEIGHT;
    float top = vest ? CAVE_VEST_HEIGHT : (room == 0 ? 2.0f : 1.0f) * CAVE_ROOM_HEIGHT;
    if (j < 0) j = 0;
    if (j >= CAVE_PROFILE_PTS) j = CAVE_PROFILE_PTS - 1;
    *frac = carved ? FC[j] : F[j];
    *height = j == 0 ? -0.25f : j == 1 ? CAVE_CORRIDOR_HEIGHT : wall + (top - wall) * (carved ? VC[j] : V[j]);
}

// La altura de la boveda a frac del radio de la pared (1: la pared recta).
static float vault_height(const Cave *c, int room, float frac) {
    float f0, h0, f1, h1;
    cave_room_profile(c, room, 2, &f0, &h0);
    if (frac >= 1.0f) return h0;
    for (int j = 2; j < CAVE_PROFILE_PTS - 1; j++) {
        cave_room_profile(c, room, j, &f0, &h0);
        cave_room_profile(c, room, j + 1, &f1, &h1);
        if (frac > f0 || frac < f1) continue;
        return h0 + (h1 - h0) * (f0 - frac) / fmaxf(f0 - f1, 1e-4f);
    }
    cave_room_profile(c, room, CAVE_PROFILE_PTS - 1, &f1, &h1);
    return h1;
}

float cave_rock_above(const Cave *c, float x, float z, int where, float floor_y) {
    if (where != CAVE_VESTIBULE && (where < 0 || where >= c->room_count)) return floor_y + CAVE_CORRIDOR_HEIGHT;
    float cx = where == CAVE_VESTIBULE ? 0.0f : c->rooms[where].x, cz = where == CAVE_VESTIBULE ? CAVE_VEST_Z : c->rooms[where].z;
    float fy = where == CAVE_VESTIBULE ? 0.0f : c->rooms[where].floor_y;
    float a = atan2f(x - cx, z - cz), d = dist_xz(x, z, cx, cz);
    return fy + vault_height(c, where, d / cave_wall_radius(c, where, a));
}

bool cave_object_on_wall(int kind) {
    return kind == COBJ_TORCH || kind == COBJ_VEIN || kind == COBJ_WEB || kind == COBJ_PAINTING || kind == COBJ_ARMS || kind == COBJ_CELL;
}

void cave_object_at(const Cave *c, int obj, float *x, float *y, float *z, float *yaw) {
    const CaveObject *o = &c->objects[obj];
    const CaveRoom *r = &c->rooms[o->room];
    float a = atan2f(o->x - r->x, o->z - r->z), px = o->x, pz = o->z, py = o->y;
    if (cave_object_on_wall(o->kind)) { // sobre la roca (inset: cuanto sobresale)
        float inset = o->kind == COBJ_CELL ? 0.05f : o->kind == COBJ_ARMS ? 0.4f : o->kind == COBJ_WEB ? 0.25f : 0.08f;
        float d = cave_wall_radius(c, o->room, a) - inset;
        px = r->x + sinf(a) * d, pz = r->z + cosf(a) * d;
    } else if (o->kind == COBJ_STALACTITE) {
        py = cave_rock_above(c, px, pz, o->room, r->floor_y);
    }
    if (x) *x = px;
    if (y) *y = py;
    if (z) *z = pz;
    if (yaw) *yaw = a + CAVE_PI;
}

// ---------------------------------------------------------------- el decorado
// Lo que ocupa un objeto en el suelo (lo que se choca y lo que no se tapa): 0 si nada.
static float object_room(int kind) {
    switch (kind) {
    case COBJ_COLUMN: return 0.7f;
    case COBJ_CELL: return 1.1f;
    case COBJ_CHEST: return 0.7f;
    case COBJ_FIRE: return 1.2f;
    case COBJ_AMPHORA: case COBJ_ARMS: case COBJ_STALAGMITE: case COBJ_NEST: case COBJ_PREY: case COBJ_LOOT: return 0.6f;
    case COBJ_BONES: case COBJ_WEAPON: case COBJ_PUDDLE: case COBJ_BLOOD: case COBJ_EGGS: return 0.5f;
    default: return 0.0f;
    }
}

bool cave_decor_on_ceiling(int kind) { return kind == CDEC_STALACTITES || kind == CDEC_SHAFT || kind == CDEC_BATS; }
bool cave_decor_on_wall(int kind) {
    return kind == CDEC_PILASTER || kind == CDEC_TIMBER || kind == CDEC_WALL_TORCH || kind == CDEC_TAPESTRY || kind == CDEC_DOOR || kind == CDEC_ARCH;
}

// El plan de cada tipo (como en WorldClaw: el plan, la forma, la dispersion por region y los objetos de cada region; aqui
// las regiones son las salas): que lleva cada una, cuantos, de que tamaño y donde. La Cisterna es la sala que define el
// tipo (la guarida con su lago, el derrumbe bajo el agujero de la boveda, el campamento alrededor del fuego, el hogar de
// la tribu, el salon de las estelas y los braseros); las recamaras llevan lo demas. Lo que se ordena (en ronda, alrededor
// del fuego, al fondo, en las esquinas) va antes que lo que se esparce.
enum { DW_HALL = 1, DW_RING = 2, DW_ALL = 3 };
enum {
    DF_BLOCKS = 1,  // tapa el paso (solo junto a la pared: el centro de la sala queda libre)
    DF_CEILING = 2, // cuelga de la boveda
    DF_ROUND = 4,   // en ronda: a la misma distancia del centro, repartidos parejo
    DF_FIRE = 8,    // alrededor de la fogata de la sala, apuntandola (f: los metros desde ella)
    DF_BACK = 16,   // al fondo (frente a la bajada), mirando al centro
    DF_CORNER = 32, // en las esquinas de la pared labrada
    DF_ALONG = 64,  // de costado a la pared, como se arriman las cosas
    DF_WALL = 128,  // contra la pared, en un tramo sin puertas ni nada colgado (marcos, antorchas, tapices)
};

// Lo que va tendido en el suelo (alfombras, musgo): puede quedar debajo de otras cosas, no de otra alfombra.
static bool decor_flat(int kind) { return kind == CDEC_RUG || kind == CDEC_MOSS; }

typedef struct {
    uint8_t kind, where, lo, hi; // CaveDecorKind; DW_*; cuantos en cada sala que toca
    float size_lo, size_hi;      // m
    float f_lo, f_hi;            // donde: la fraccion del radio de la sala
    float foot;                  // lo que ocupa en el suelo: radius = size * foot
    uint8_t flags;               // DF_*
} DecorRule;

// Las de fieras: el karst natural, humedo y frio; la guarida.
static const DecorRule PLAN_ANIMAL[] = {
    // El lago de la Cisterna (C6): lo hondo (la mitad del medio) tapa el paso, asi que va en la mitad de afuera de la sala;
    // y sobre el, la luz fria que baja.
    { CDEC_POOL, DW_HALL, 1, 1, 4.4f, 6.4f, 0.6f, 0.72f, 0.5f, DF_BLOCKS },
    { CDEC_SHAFT, DW_HALL, 1, 1, 3.6f, 4.6f, 0.3f, 0.6f, 0.5f, DF_CEILING },
    { CDEC_SPRING, DW_HALL, 1, 1, 1.1f, 1.5f, 0.0f, 0.0f, 0.42f, DF_WALL | DF_BLOCKS }, // la fuente (C5)
    { CDEC_PILLAR, DW_HALL, 1, 3, 1.1f, 1.8f, 0.66f, 0.84f, 0.55f, DF_BLOCKS },
    { CDEC_PILLAR, DW_RING, 0, 1, 0.9f, 1.4f, 0.64f, 0.8f, 0.55f, DF_BLOCKS },
    { CDEC_STALAGMITES, DW_HALL, 3, 5, 1.4f, 2.6f, 0.62f, 0.9f, 0.42f, DF_BLOCKS },
    { CDEC_STALAGMITES, DW_RING, 1, 3, 1.1f, 2.2f, 0.62f, 0.9f, 0.42f, DF_BLOCKS },
    { CDEC_STALACTITES, DW_HALL, 8, 12, 2.2f, 3.6f, 0.3f, 0.88f, 0.45f, DF_CEILING },
    { CDEC_STALACTITES, DW_RING, 3, 5, 1.6f, 2.8f, 0.25f, 0.88f, 0.45f, DF_CEILING },
    { CDEC_POOL, DW_RING, 0, 1, 1.4f, 2.6f, 0.2f, 0.6f, 0.5f, 0 },
    { CDEC_BONES, DW_ALL, 1, 3, 0.9f, 1.4f, 0.15f, 0.75f, 0.5f, 0 },
    { CDEC_MOSS, DW_ALL, 1, 3, 1.0f, 2.0f, 0.3f, 0.88f, 0.5f, 0 },
    { CDEC_ROCK, DW_HALL, 4, 7, 0.45f, 1.8f, 0.25f, 0.92f, 0.6f, 0 },
    { CDEC_ROCK, DW_RING, 2, 4, 0.45f, 1.8f, 0.25f, 0.92f, 0.6f, 0 },
    { CDEC_BATS, DW_HALL, 1, 1, 2.2f, 2.8f, 0.45f, 0.75f, 0.5f, DF_CEILING }, // los murcielagos (D2)
};

// Las abandonadas: la roca natural con lo que se cayo; el agujero de la boveda, el musgo, lo que dejaron.
static const DecorRule PLAN_RUIN[] = {
    { CDEC_SHAFT, DW_HALL, 1, 1, 4.2f, 5.4f, 0.64f, 0.7f, 0.5f, DF_CEILING }, // y debajo, el derrumbe
    { CDEC_SPRING, DW_HALL, 0, 1, 1.1f, 1.4f, 0.0f, 0.0f, 0.42f, DF_WALL | DF_BLOCKS }, // a veces, una fuente (C5)
    { CDEC_RUIN_COLUMN, DW_HALL, 2, 3, 2.6f, 4.8f, 0.6f, 0.86f, 0.18f, DF_BLOCKS },
    { CDEC_RUIN_COLUMN, DW_RING, 0, 1, 2.4f, 4.0f, 0.6f, 0.86f, 0.18f, DF_BLOCKS },
    { CDEC_RUBBLE, DW_HALL, 2, 4, 1.4f, 2.4f, 0.64f, 0.88f, 0.5f, DF_BLOCKS },
    { CDEC_RUBBLE, DW_RING, 1, 2, 1.2f, 2.0f, 0.64f, 0.88f, 0.5f, DF_BLOCKS },
    { CDEC_CRATES, DW_RING, 0, 1, 0.9f, 1.3f, 0.68f, 0.86f, 0.6f, DF_BLOCKS | DF_ALONG },
    { CDEC_POTS, DW_ALL, 0, 1, 0.8f, 1.1f, 0.3f, 0.8f, 0.5f, 0 },
    { CDEC_STALAGMITES, DW_RING, 0, 2, 1.0f, 1.8f, 0.62f, 0.9f, 0.42f, DF_BLOCKS },
    { CDEC_STALACTITES, DW_ALL, 1, 3, 1.1f, 2.2f, 0.3f, 0.85f, 0.5f, DF_CEILING },
    { CDEC_POOL, DW_ALL, 0, 1, 1.2f, 2.2f, 0.2f, 0.6f, 0.5f, 0 },
    { CDEC_MOSS, DW_ALL, 2, 5, 1.0f, 2.6f, 0.15f, 0.88f, 0.5f, 0 },
    { CDEC_ROCK, DW_ALL, 2, 4, 0.45f, 1.8f, 0.25f, 0.92f, 0.6f, 0 },
    { CDEC_BATS, DW_HALL, 1, 1, 2.2f, 2.8f, 0.45f, 0.75f, 0.5f, DF_CEILING }, // los murcielagos (D2)
};

// Los forajidos: un campamento tosco alrededor del fuego, el botin apilado.
static const DecorRule PLAN_BANDITS[] = {
    { CDEC_DOOR, DW_RING, 1, 1, 2.2f, 2.2f, 0.0f, 0.0f, 0.5f, DF_WALL }, // la puerta del calabozo (C12), antes que lo de la pared
    { CDEC_WALL_TORCH, DW_HALL, 4, 6, 1.0f, 1.0f, 0.0f, 0.0f, 0.6f, DF_WALL | DF_ROUND },
    { CDEC_WALL_TORCH, DW_RING, 1, 2, 1.0f, 1.0f, 0.0f, 0.0f, 0.6f, DF_WALL | DF_ROUND },
    { CDEC_TIMBER, DW_HALL, 2, 4, 2.8f, 3.2f, 0.0f, 0.0f, 0.4f, DF_WALL },
    { CDEC_TIMBER, DW_RING, 1, 2, 2.6f, 3.0f, 0.0f, 0.0f, 0.4f, DF_WALL },
    { CDEC_BEDROLL, DW_HALL, 4, 6, 1.8f, 2.0f, 2.6f, 3.0f, 0.4f, DF_FIRE },
    { CDEC_CRATES, DW_HALL, 1, 2, 1.0f, 1.5f, 0.68f, 0.86f, 0.6f, DF_BLOCKS | DF_ALONG },
    { CDEC_SACKS, DW_HALL, 1, 2, 0.7f, 1.0f, 0.68f, 0.86f, 0.8f, DF_BLOCKS | DF_ALONG },
    { CDEC_RUG, DW_HALL, 1, 1, 2.0f, 2.4f, 0.35f, 0.65f, 0.5f, 0 },
    { CDEC_POTS, DW_HALL, 0, 2, 0.8f, 1.1f, 0.3f, 0.75f, 0.5f, 0 },
    { CDEC_CRATES, DW_RING, 1, 2, 1.0f, 1.5f, 0.68f, 0.86f, 0.6f, DF_BLOCKS | DF_ALONG },
    { CDEC_SACKS, DW_RING, 0, 2, 0.7f, 1.0f, 0.68f, 0.86f, 0.8f, DF_BLOCKS | DF_ALONG },
    { CDEC_BEDROLL, DW_RING, 0, 2, 1.8f, 2.0f, 0.55f, 0.8f, 0.5f, DF_ALONG },
    { CDEC_RUBBLE, DW_RING, 0, 1, 1.2f, 1.8f, 0.64f, 0.88f, 0.5f, DF_BLOCKS },
    { CDEC_STALACTITES, DW_ALL, 0, 2, 1.0f, 2.0f, 0.3f, 0.85f, 0.5f, DF_CEILING },
    { CDEC_STALAGMITES, DW_RING, 0, 1, 1.0f, 1.6f, 0.62f, 0.9f, 0.42f, DF_BLOCKS },
    { CDEC_ROCK, DW_ALL, 1, 3, 0.45f, 1.8f, 0.25f, 0.92f, 0.6f, 0 },
};

// La tribu: fieltro y pieles alrededor del hogar, lamparas, vasijas.
static const DecorRule PLAN_TRIBE[] = {
    { CDEC_DOOR, DW_RING, 1, 1, 2.1f, 2.1f, 0.0f, 0.0f, 0.5f, DF_WALL }, // la puerta del calabozo (C12)
    { CDEC_SHAFT, DW_HALL, 0, 1, 2.4f, 3.2f, 0.3f, 0.6f, 0.5f, DF_CEILING }, // a veces, el humero de la boveda
    { CDEC_SPRING, DW_HALL, 0, 1, 1.1f, 1.4f, 0.0f, 0.0f, 0.42f, DF_WALL | DF_BLOCKS }, // a veces, el agua de la tribu (C5)
    { CDEC_TAPESTRY, DW_HALL, 2, 3, 1.5f, 1.8f, 0.0f, 0.0f, 0.6f, DF_WALL },
    { CDEC_TAPESTRY, DW_RING, 0, 1, 1.4f, 1.7f, 0.0f, 0.0f, 0.6f, DF_WALL },
    { CDEC_WALL_TORCH, DW_HALL, 2, 2, 1.0f, 1.0f, 0.0f, 0.0f, 0.6f, DF_WALL | DF_ROUND },
    { CDEC_POST, DW_HALL, 1, 2, 0.42f, 0.42f, 0.66f, 0.86f, 0.75f, DF_BLOCKS },
    { CDEC_RUG, DW_HALL, 3, 4, 2.2f, 3.0f, 2.4f, 2.9f, 0.45f, DF_FIRE },
    { CDEC_LAMP, DW_HALL, 3, 4, 0.32f, 0.4f, 0.6f, 0.6f, 1.0f, DF_ROUND },
    { CDEC_BEDROLL, DW_HALL, 2, 4, 1.8f, 2.0f, 0.55f, 0.82f, 0.5f, DF_ALONG },
    { CDEC_RACK, DW_HALL, 1, 2, 1.6f, 2.0f, 0.68f, 0.86f, 0.5f, DF_BLOCKS | DF_ALONG },
    { CDEC_POTS, DW_HALL, 1, 3, 0.8f, 1.2f, 0.4f, 0.85f, 0.5f, 0 },
    { CDEC_RUG, DW_RING, 1, 2, 2.0f, 2.8f, 0.0f, 0.5f, 0.5f, 0 },
    { CDEC_BEDROLL, DW_RING, 1, 3, 1.8f, 2.0f, 0.55f, 0.82f, 0.5f, DF_ALONG },
    { CDEC_LAMP, DW_RING, 1, 2, 0.32f, 0.4f, 0.5f, 0.85f, 1.0f, 0 },
    { CDEC_RACK, DW_RING, 0, 1, 1.6f, 2.0f, 0.68f, 0.86f, 0.5f, DF_BLOCKS | DF_ALONG },
    { CDEC_POTS, DW_RING, 0, 2, 0.8f, 1.2f, 0.4f, 0.85f, 0.5f, 0 },
    { CDEC_STALACTITES, DW_ALL, 0, 2, 1.0f, 2.0f, 0.3f, 0.85f, 0.5f, DF_CEILING },
    { CDEC_ROCK, DW_ALL, 1, 2, 0.45f, 1.8f, 0.25f, 0.92f, 0.6f, 0 },
};

// El almacen del imperio: salas labradas, pilastras, braseros en ronda, estelas al fondo y la mercancia en filas.
static const DecorRule PLAN_EMPIRE[] = {
    { CDEC_DOOR, DW_RING, 1, 1, 2.3f, 2.3f, 0.0f, 0.0f, 0.5f, DF_WALL }, // la puerta del calabozo (C12)
    { CDEC_ARCH, DW_ALL, 1, 1, 2.8f, 2.8f, 0.0f, 0.0f, 0.5f, DF_WALL },  // los arcos de las escaleras (C13)
    { CDEC_PILASTER, DW_ALL, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, DF_CORNER },
    { CDEC_SHAFT, DW_HALL, 1, 1, 4.0f, 5.0f, 0.0f, 0.12f, 0.5f, DF_CEILING }, // el oculo de la cupula
    { CDEC_STELE, DW_HALL, 1, 2, 2.6f, 3.4f, 0.72f, 0.8f, 0.35f, DF_BLOCKS | DF_BACK },
    { CDEC_BRAZIER, DW_HALL, 8, 8, 1.0f, 1.2f, 0.6f, 0.6f, 0.35f, DF_BLOCKS | DF_ROUND },
    { CDEC_BRAZIER, DW_RING, 2, 2, 1.0f, 1.2f, 0.64f, 0.64f, 0.35f, DF_BLOCKS | DF_ROUND },
    { CDEC_CRATES, DW_RING, 2, 4, 1.0f, 1.5f, 0.7f, 0.86f, 0.6f, DF_BLOCKS | DF_ALONG },
    { CDEC_SACKS, DW_RING, 2, 4, 0.7f, 1.0f, 0.7f, 0.86f, 0.8f, DF_BLOCKS | DF_ALONG },
    { CDEC_POTS, DW_RING, 1, 3, 0.9f, 1.2f, 0.62f, 0.86f, 0.5f, DF_ALONG },
    { CDEC_POTS, DW_HALL, 1, 2, 0.9f, 1.2f, 0.62f, 0.86f, 0.5f, DF_ALONG },
};

#define PLAN_OF(t) { t, (int)(sizeof(t) / sizeof(t[0])) }
static const struct {
    const DecorRule *rules;
    int n;
} DECOR_PLAN[CAVE_KINDS] = { PLAN_OF(PLAN_ANIMAL), PLAN_OF(PLAN_RUIN), PLAN_OF(PLAN_BANDITS), PLAN_OF(PLAN_TRIBE), PLAN_OF(PLAN_EMPIRE) };

// Si (x, z) sirve para una cosa del decorado de radio rad: en el suelo de la sala; lo que tapa, junto a la pared; lejos
// de las puertas, de los objetos y del resto del decorado (lo que cuelga, solo de lo que cuelga).
static bool decor_spot_ok(const Cave *c, const CaveDecor *out, int n, int room, float x, float z, float rad, bool blocks, bool ceiling, bool flat) {
    const CaveRoom *r = &c->rooms[room];
    float d = dist_xz(x, z, r->x, r->z);
    if (d + rad > r->radius - 0.3f) return false;          // en el suelo de la sala
    if (blocks && d - rad < r->radius * 0.5f) return false; // lo que tapa, junto a la pared: el centro queda libre
    if (!ceiling) {
        float a = atan2f(x - r->x, z - r->z), span = (rad + 2.5f) / r->radius; // lejos de las puertas
        for (int k = -2; k <= 2; k++)
            if (cave_door_at(c, room, a + span * 0.5f * (float)k)) return false;
    }
    for (int i = 0; i < c->object_count; i++) { // ni encima de los objetos (lo que cuelga, de las estalactitas)
        const CaveObject *o = &c->objects[i];
        if (o->room != room) continue;
        float ox, oz;
        if (cave_object_on_wall(o->kind)) { // ni delante de lo de la pared: a las celdas y las vetas se llega
            if (ceiling) continue;
            cave_object_at(c, i, &ox, NULL, &oz, NULL);
            if (dist_xz(x, z, ox, oz) < rad + (o->kind == COBJ_CELL ? 1.7f : 0.8f)) return false;
            continue;
        }
        if ((o->kind == COBJ_STALACTITE) != ceiling) continue;
        cave_object_at(c, i, &ox, NULL, &oz, NULL);
        float need = ceiling ? rad + 1.0f : flat ? rad * 0.5f + object_room(o->kind) + 0.2f : rad + object_room(o->kind) + 0.4f;
        if (dist_xz(x, z, ox, oz) < need) return false;
    }
    for (int i = 0; i < n; i++) { // nada en el agua de una poza o del lago, ni lo tendido: hasta su orilla (C6)
        bool pool = out[i].kind == CDEC_POOL;
        if (cave_decor_on_ceiling(out[i].kind) != ceiling || (!pool && ((flat && !decor_flat(out[i].kind)) || (!flat && decor_flat(out[i].kind))))) continue;
        if (dist_xz(x, z, out[i].x, out[i].z) < rad + (pool ? out[i].size * 0.5f : out[i].radius) + 0.3f) return false;
    }
    return true;
}

// Lo hondo del lago de la Cisterna (C6): la mitad del medio de su agua. Tapa el paso; la orilla se camina.
static float pool_deep(float size) { return size * 0.25f; }

static float wrap_angle(float a) {
    while (a > CAVE_PI) a -= 2.0f * CAVE_PI;
    while (a < -CAVE_PI) a += 2.0f * CAVE_PI;
    return a;
}

// Si el tramo de pared en el angulo a de una sala esta libre: sin nada colgado (objetos o decorado de la pared) a menos de
// gap metros a lo largo de ella.
static bool wall_free_for(const Cave *c, const CaveDecor *out, int n, int rm, float a, float gap) {
    const CaveRoom *r = &c->rooms[rm];
    for (int i = 0; i < c->object_count; i++) {
        const CaveObject *o = &c->objects[i];
        if (o->room == rm && cave_object_on_wall(o->kind) && fabsf(wrap_angle(atan2f(o->x - r->x, o->z - r->z) - a)) * r->radius < gap) return false;
    }
    for (int i = 0; i < n; i++)
        if (out[i].room == rm && cave_decor_on_wall(out[i].kind) && fabsf(wrap_angle(out[i].yaw - a)) * r->radius < gap) return false;
    return true;
}

// Las pilastras: una en cada esquina de la pared labrada, salvo donde hay una puerta o algo colgado de la pared.
static int place_pilasters(const Cave *c, CaveDecor *out, int n, int max, int rm) {
    const CaveRoom *r = &c->rooms[rm];
    int sides = cave_room_sides(c, rm);
    float s = 2.0f * CAVE_PI / (float)(sides > 0 ? sides : 1), h = (rm == 0 ? 2.0f : 1.0f) * CAVE_WALL_HEIGHT;
    for (int k = 0; k < sides && n < max; k++) {
        float a = ((float)k + 0.5f) * s, d = r->radius - 0.65f, x = r->x + sinf(a) * d, z = r->z + cosf(a) * d;
        bool clear = true;
        for (int i = 0; i < c->object_count && clear; i++) {
            const CaveObject *o = &c->objects[i];
            if (o->room == rm && cave_object_on_wall(o->kind)) clear = fabsf(wrap_angle(atan2f(o->x - r->x, o->z - r->z) - a)) * r->radius > 1.2f;
        }
        if (!clear || !decor_spot_ok(c, out, n, rm, x, z, 0.3f, false, false, false)) continue;
        out[n++] = (CaveDecor){ .kind = CDEC_PILASTER, .room = (uint8_t)rm, .x = x, .z = z, .y = r->floor_y, .size = h, .yaw = a, .radius = 0.3f };
    }
    return n;
}

// La puerta del calabozo (C12): cada hoja, desde su bisagra (a DOOR_HINGE del borde de la abertura, donde se camina; el
// poste del marco, en el medio) hacia afuera: tan ancha como media abertura y un poco mas (cerraba sobre el marco).
#define DOOR_HINGE 0.2f
static void door_leaf_span(const Cave *c, int room, float lo, float hi, int side, float *hinge, float *tip) {
    float s = side ? 1.0f : -1.0f, edge = side ? hi : lo, wr = cave_wall_radius(c, room, edge);
    float wl = (hi - lo) * wr * 0.5f + 0.15f;
    wl = wl < 1.1f ? 1.1f : wl > 1.5f ? 1.5f : wl;
    *hinge = edge + s * DOOR_HINGE / wr;
    *tip = *hinge + s * wl / wr;
}

bool cave_door_leaf(const Cave *c, const CaveDecor *d, int side, float *hinge, float *tip) {
    if (d->kind != CDEC_DOOR || !(d->variant & (1 << side))) return false;
    float lo, hi;
    cave_door_edges(c, d->room, d->yaw, &lo, &hi);
    door_leaf_span(c, d->room, lo, hi, side, hinge, tip);
    return true;
}

static float seg_dist(float x, float z, float ax, float az, float bx, float bz) {
    float dx = bx - ax, dz = bz - az, l2 = dx * dx + dz * dz, u = l2 > 1e-8f ? ((x - ax) * dx + (z - az) * dz) / l2 : 0.0f;
    u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
    return dist_xz(x, z, ax + dx * u, az + dz * u);
}

// Si una hoja cabe de la bisagra (el angulo h) a la punta (t): contra la roca, sin otra abertura hasta un poco mas alla;
// sin nada colgado de la pared a su lado (las celdas, con sus barrotes de 2 m) ni en el suelo delante.
static bool door_leaf_free(const Cave *c, const CaveDecor *out, int n, int rm, float h, float t) {
    const CaveRoom *r = &c->rooms[rm];
    float s = t > h ? 1.0f : -1.0f, wr = cave_wall_radius(c, rm, h), mid = (h + t) * 0.5f, half = fabsf(t - h) * wr * 0.5f;
    for (float m = 0.05f - DOOR_HINGE; m < half * 2.0f + 0.4f; m += 0.1f)
        if (cave_door_at(c, rm, h + s * m / wr)) return false;
    float hx = r->x + sinf(h) * (wr - 0.2f), hz = r->z + cosf(h) * (wr - 0.2f), tx = r->x + sinf(t) * (wr - 0.2f), tz = r->z + cosf(t) * (wr - 0.2f);
    for (int i = 0; i < c->object_count; i++) {
        const CaveObject *o = &c->objects[i];
        if (o->room != rm || o->kind == COBJ_STALACTITE) continue;
        if (cave_object_on_wall(o->kind)) {
            float span = o->kind == COBJ_CELL ? 1.1f : 0.4f;
            if (fabsf(wrap_angle(atan2f(o->x - r->x, o->z - r->z) - mid)) * wr < half + span + 0.15f) return false;
        } else if (seg_dist(o->x, o->z, hx, hz, tx, tz) < object_room(o->kind) + 0.25f) return false;
    }
    for (int i = 0; i < n; i++)
        if (out[i].room == rm && cave_decor_on_wall(out[i].kind) && fabsf(wrap_angle(out[i].yaw - mid)) * wr < half + 0.8f) return false;
    return true;
}

// En las habitadas, la puerta va en la primera abertura de la sala de las celdas donde quepa al menos una hoja (antes en
// las que no son de una escalera, que llevan su arco). No usa el azar del plan: el resto del decorado sale igual.
static int place_door(const Cave *c, CaveDecor *out, int n, int max, int rm, float size) {
    const CaveRoom *r = &c->rooms[rm];
    bool cells = false;
    for (int i = 0; i < c->object_count; i++) cells |= c->objects[i].kind == COBJ_CELL && c->objects[i].room == rm;
    if (!cells || c->kind < CAVE_BANDITS || n >= max) return n;
    for (int it = 0; it < 2 * c->corridor_count; it++) { // primero las que no son de escalera
        int k = it % c->corridor_count;
        const CaveCorridor *cr = &c->corridors[k];
        if ((cr->from != rm && cr->to != rm) || (cave_corridor_steps(c, k, NULL) > 0) != (it >= c->corridor_count)) continue;
        int e = cr->from == rm ? 0 : CAVE_PATH_PTS - 1;
        float lo, hi, h, t;
        cave_door_edges(c, rm, atan2f(cr->px[e] - r->x, cr->pz[e] - r->z), &lo, &hi);
        if (hi - lo < 1e-3f) continue;
        uint8_t leaves = 0;
        for (int side = 0; side < 2; side++) {
            door_leaf_span(c, rm, lo, hi, side, &h, &t);
            if (door_leaf_free(c, out, n, rm, h, t)) leaves |= (uint8_t)(1 << side);
        }
        if (!leaves) continue;
        float mid = (lo + hi) * 0.5f, d = r->radius - 0.65f;
        out[n++] = (CaveDecor){ .kind = CDEC_DOOR, .room = (uint8_t)rm, .variant = leaves, .x = r->x + sinf(mid) * d, .z = r->z + cosf(mid) * d,
                                .y = r->floor_y, .size = size, .yaw = mid, .radius = 0.3f };
        return n;
    }
    return n;
}

// Los arcos labrados de las escaleras (C13): uno en cada abertura de la sala por donde entra una, salvo en la de la puerta
// del calabozo (que lleva su marco).
static int place_arches(const Cave *c, CaveDecor *out, int n, int max, int rm, float size) {
    const CaveRoom *r = &c->rooms[rm];
    for (int k = 0; k < c->corridor_count && n < max; k++) {
        const CaveCorridor *cr = &c->corridors[k];
        if ((cr->from != rm && cr->to != rm) || !cave_corridor_steps(c, k, NULL)) continue;
        int e = cr->from == rm ? 0 : CAVE_PATH_PTS - 1;
        float lo, hi;
        cave_door_edges(c, rm, atan2f(cr->px[e] - r->x, cr->pz[e] - r->z), &lo, &hi);
        float mid = (lo + hi) * 0.5f, d = r->radius - 0.65f;
        bool taken = hi - lo < 1e-3f;
        for (int i = 0; i < n && !taken; i++) taken = out[i].room == rm && out[i].kind == CDEC_DOOR && fabsf(wrap_angle(out[i].yaw - mid)) < 1e-3f;
        if (taken) continue;
        out[n++] = (CaveDecor){ .kind = CDEC_ARCH, .room = (uint8_t)rm, .x = r->x + sinf(mid) * d, .z = r->z + cosf(mid) * d, .y = r->floor_y,
                                .size = size, .yaw = mid, .radius = 0.3f };
    }
    return n;
}

// Los murcielagos (D2): una colonia en la boveda de la Cisterna de las de fieras y de las abandonadas, en la mitad de
// afuera de la sala (donde la boveda baja) y lejos de la luz del agujero. Con su propio azar: el resto del decorado sale
// igual que sin ella.
static int place_bats(const Cave *c, CaveDecor *out, int n, int max, int rm, const DecorRule *ru) {
    if (c->kind > CAVE_ABANDONED || n >= max) return n;
    const CaveRoom *r = &c->rooms[rm];
    uint32_t s = mix((uint32_t)(int)(c->x * 8.0f) * 0x85EBCA6Bu ^ (uint32_t)(int)(c->z * 8.0f) * 0x9E3779B9u ^ 0xBA75u);
    for (int tryn = 0; tryn < 64; tryn++) {
        float size = ru->size_lo + unit(&s) * (ru->size_hi - ru->size_lo), rad = size * ru->foot, a = unit(&s) * 2.0f * CAVE_PI;
        float d = r->radius * (ru->f_lo + unit(&s) * (ru->f_hi - ru->f_lo)), x = r->x + sinf(a) * d, z = r->z + cosf(a) * d;
        bool lit = false;
        for (int k = 0; k < n && !lit; k++)
            lit = out[k].kind == CDEC_SHAFT && out[k].room == rm && dist_xz(x, z, out[k].x, out[k].z) < out[k].size * 0.5f + rad + 2.0f;
        if (lit || !decor_spot_ok(c, out, n, rm, x, z, rad, false, true, false)) continue;
        out[n++] = (CaveDecor){ .kind = CDEC_BATS, .room = (uint8_t)rm, .x = x, .z = z, .y = r->floor_y, .size = size,
                                .yaw = unit(&s) * 2.0f * CAVE_PI, .radius = rad };
        break;
    }
    return n;
}

// La fogata de una sala (los forajidos y la tribu duermen alrededor): su lugar, o el centro de la sala si no hay.
static void room_fire(const Cave *c, int rm, float *x, float *z) {
    *x = c->rooms[rm].x, *z = c->rooms[rm].z;
    for (int i = 0; i < c->object_count; i++)
        if (c->objects[i].kind == COBJ_FIRE && c->objects[i].room == rm) {
            *x = c->objects[i].x, *z = c->objects[i].z;
            return;
        }
}

// Los esqueletos del suelo (CDEC_SKELETON, los restos de src/sim/naufragios.h): en las abandonadas, de uno a tres en el suelo
// de sus salas, el primero junto a lo que cayo del agujero de la boveda (quien cayo por el), si cabe; en las de fieras, a
// veces, el de un cazador, junto a la osamenta de la guarida. Tendidos del todo, lejos de las puertas, de los objetos y del
// resto del decorado (sobre el musgo, si). Con su propio azar: el resto del decorado sale igual que sin ellos.
#define SKELETON_LONG 1.7f // m: de los talones a la coronilla
static int place_skeletons(const Cave *c, CaveDecor *out, int n, int max) {
    uint32_t s = mix((uint32_t)(int)(c->x * 8.0f) * 0x27D4EB2Fu ^ (uint32_t)(int)(c->z * 8.0f) * 0x165667B1u ^ 0x05E1u);
    bool ruin = c->kind == CAVE_ABANDONED;
    int want = ruin ? 1 + (int)(unit(&s) * 3.0f) % 3 : c->kind == CAVE_ANIMAL && unit(&s) < 0.4f ? 1 : 0;
    int near = -1; // junto a que: lo que cayo del agujero (abandonadas) o la osamenta (fieras)
    for (int i = 0; i < n && near < 0; i++) {
        if (ruin && out[i].kind == CDEC_SHAFT)
            for (int k = 0; k < n; k++)
                if (out[k].kind == CDEC_RUBBLE && out[k].room == out[i].room && dist_xz(out[k].x, out[k].z, out[i].x, out[i].z) < 1e-3f) near = k;
        if (!ruin && out[i].kind == CDEC_BONES) near = i;
    }
    for (int k = 0; k < want && n < max; k++)
        for (int tryn = 0; tryn < 64; tryn++) {
            bool by = k == 0 && near >= 0 && tryn < 40;
            int rm = by ? out[near].room : (int)(unit(&s) * (float)c->room_count) % c->room_count;
            const CaveRoom *r = &c->rooms[rm];
            float a = unit(&s) * 2.0f * CAVE_PI, x, z, yaw = unit(&s) * 2.0f * CAVE_PI;
            if (by) { // a su lado (del lado de la sala, que junto a la pared no cabe), a lo largo o de cara a el
                a = atan2f(r->x - out[near].x, r->z - out[near].z) + (unit(&s) - 0.5f) * CAVE_PI;
                float d = out[near].radius + SKELETON_LONG * 0.5f + 0.35f + unit(&s) * 0.5f;
                x = out[near].x + sinf(a) * d, z = out[near].z + cosf(a) * d;
                if (unit(&s) < 0.5f) yaw = a + CAVE_PI * (unit(&s) < 0.5f ? 0.5f : -0.5f);
            } else {
                float d = r->radius * (0.2f + 0.6f * unit(&s));
                x = r->x + sinf(a) * d, z = r->z + cosf(a) * d;
            }
            uint8_t pose = (uint8_t)(unit(&s) * 4.0f) & 3;
            if (!decor_spot_ok(c, out, n, rm, x, z, SKELETON_LONG * 0.5f, false, false, false)) continue;
            out[n++] = (CaveDecor){ .kind = CDEC_SKELETON, .room = (uint8_t)rm, .variant = pose, .x = x, .z = z, .y = r->floor_y,
                                    .size = SKELETON_LONG, .yaw = yaw, .radius = SKELETON_LONG * 0.5f };
            break;
        }
    return n;
}

// El sentado contra la pared (CDEC_SKELETON_SEATED; la referencia sentado_madero, arte/fuentes/restos): en la mitad de las
// abandonadas, en un tramo de la pared de una sala sin puertas ni nada de la pared al lado (celdas, vetas, marcos,
// antorchas, tapices), mirando al centro, con las piernas estiradas hacia la sala. Sus piernas, como el pie de lo que va
// contra la pared: en el suelo y lejos del resto. Despues de los tendidos y con su propio azar: ellos no se mueven.
#define SKELETON_SEATED 1.05f // m: de la espalda a los talones (yacer_sentado)
static int place_seated(const Cave *c, CaveDecor *out, int n, int max) {
    if (c->kind != CAVE_ABANDONED || c->room_count <= 0 || n >= max) return n;
    uint32_t s = mix((uint32_t)(int)(c->x * 8.0f) * 0x165667B1u ^ (uint32_t)(int)(c->z * 8.0f) * 0x9E3779B9u ^ 0x5E47u);
    if (unit(&s) >= 0.5f) return n;
    for (int tryn = 0; tryn < 48; tryn++) {
        int rm = (int)(unit(&s) * (float)c->room_count) % c->room_count;
        const CaveRoom *r = &c->rooms[rm];
        float a = unit(&s) * 2.0f * CAVE_PI, d = r->radius - 0.65f;
        if (!wall_free_for(c, out, n, rm, a, 2.0f) || !decor_spot_ok(c, out, n, rm, r->x + sinf(a) * d, r->z + cosf(a) * d, 0.3f, false, false, false))
            continue;
        float mid = cave_wall_radius(c, rm, a) - CAVE_REMAINS_DEPTH - SKELETON_SEATED * 0.5f; // la espalda, contra la roca
        out[n++] = (CaveDecor){ .kind = CDEC_SKELETON_SEATED, .room = (uint8_t)rm, .x = r->x + sinf(a) * mid, .z = r->z + cosf(a) * mid,
                                .y = r->floor_y, .size = SKELETON_SEATED, .yaw = a + CAVE_PI, .radius = SKELETON_SEATED * 0.5f };
        break;
    }
    return n;
}

int cave_decor(const Cave *c, CaveDecor *out, int max) {
    uint32_t s = mix((uint32_t)(int)(c->x * 8.0f) * 0x9E3779B9u ^ (uint32_t)(int)(c->z * 8.0f) * 0x85EBCA6Bu ^ 0xDEC0u);
    int n = 0, kind = (int)c->kind < 0 || c->kind >= CAVE_KINDS ? CAVE_ANIMAL : (int)c->kind;
    const DecorRule *plan = DECOR_PLAN[kind].rules;
    for (int rm = 0; rm < c->room_count && n < max; rm++) {
        const CaveRoom *r = &c->rooms[rm];
        for (int p = 0; p < DECOR_PLAN[kind].n && n < max; p++) {
            const DecorRule *ru = &plan[p];
            if (!(ru->where & (rm == 0 ? DW_HALL : DW_RING))) continue;
            if (ru->flags & DF_CORNER) {
                n = place_pilasters(c, out, n, max, rm);
                continue;
            }
            if (ru->kind == CDEC_DOOR || ru->kind == CDEC_ARCH) {
                n = ru->kind == CDEC_DOOR ? place_door(c, out, n, max, rm, ru->size_lo) : place_arches(c, out, n, max, rm, ru->size_lo);
                continue;
            }
            if (ru->kind == CDEC_BATS) { // con su propio azar (no mueve lo demas)
                n = place_bats(c, out, n, max, rm, ru);
                continue;
            }
            int want = ru->lo + (int)(unit(&s) * (float)(ru->hi - ru->lo + 1)) % (ru->hi - ru->lo + 1);
            float phase = unit(&s) * 2.0f * CAVE_PI, fx = r->x, fz = r->z;
            if (ru->flags & DF_FIRE) room_fire(c, rm, &fx, &fz);
            for (int i = 0; i < want && n < max; i++)
                // Lo que la sala tiene que llevar (los lo primeros) prueba el doble y, si no cabe, cada vez mas chico.
                for (int tryn = 0, tries = i < ru->lo ? 48 : 24; tryn < tries; tryn++) {
                    float size = ru->size_lo + unit(&s) * (ru->size_hi - ru->size_lo), f_lo = ru->f_lo, f_hi = ru->f_hi;
                    if (tryn >= 24) size *= 1.0f - 0.015f * (float)(tryn - 23);
                    bool blocks = (ru->flags & DF_BLOCKS) != 0, ceiling = (ru->flags & DF_CEILING) != 0;
                    if (ru->kind == CDEC_ROCK) { // las rocas: las grandes, junto a la pared (tapan); las chicas, sueltas
                        blocks = size > 0.8f;
                        f_lo = blocks ? 0.62f : 0.25f, f_hi = blocks ? 0.92f : 0.85f;
                    }
                    float rad = size * ru->foot, jit = tryn ? (unit(&s) - 0.5f) * (0.35f + 0.08f * (float)tryn) : 0.0f, a, d, x, z;
                    float yaw = unit(&s) * 2.0f * CAVE_PI;
                    if (ru->flags & DF_FIRE) { // alrededor del fuego, cada uno con la cabecera hacia afuera
                        // Si el fuego esta cerca de la pared, del lado de adentro de la sala.
                        if (dist_xz(fx, fz, r->x, r->z) > r->radius * 0.4f)
                            a = atan2f(r->x - fx, r->z - fz) + ((float)i - (float)(want - 1) * 0.5f) * fminf(0.95f, 3.8f / (float)(want > 1 ? want - 1 : 1)) + jit;
                        else a = phase + (float)i * 2.0f * CAVE_PI / (float)want + jit;
                        if (tryn >= 12) a = unit(&s) * 2.0f * CAVE_PI; // si no cabe en su lugar, en cualquier otro alrededor
                        d = f_lo + unit(&s) * (f_hi - f_lo) + 0.08f * fminf((float)tryn, 23.0f); // y un poco mas alla (hasta 1,8 m)
                        x = fx + sinf(a) * d, z = fz + cosf(a) * d, yaw = a;
                    } else if (ru->flags & DF_WALL) { // contra la pared: el pie, del lado de la sala (la pila de una fuente,
                                                      // toda ella: su borde de atras, a 0,35 m del borde del suelo)
                        a = (ru->flags & DF_ROUND) ? phase + (float)i * 2.0f * CAVE_PI / (float)want + jit * 2.0f : unit(&s) * 2.0f * CAVE_PI;
                        if (ru->kind != CDEC_SPRING) rad = 0.3f;
                        d = ru->kind == CDEC_SPRING ? r->radius - 0.35f - rad : r->radius - 0.65f;
                        x = r->x + sinf(a) * d, z = r->z + cosf(a) * d, yaw = a;
                        if (!wall_free_for(c, out, n, rm, a, size * ru->foot + 0.9f)) continue;
                    } else {
                        if (ru->flags & DF_ROUND) a = phase + (float)i * 2.0f * CAVE_PI / (float)want + jit;
                        else if (ru->flags & DF_BACK) a = (i & 1 ? -1.0f : 1.0f) * (0.6f + 0.35f * (float)(i / 2)) + jit; // a los lados de la subida
                        else a = unit(&s) * 2.0f * CAVE_PI;
                        d = r->radius * (f_lo + unit(&s) * (f_hi - f_lo));
                        x = r->x + sinf(a) * d, z = r->z + cosf(a) * d;
                        if (ru->flags & DF_BACK) yaw = a + CAVE_PI;
                        else if (ru->flags & DF_ALONG) yaw = a + CAVE_PI * 0.5f;
                        if (ru->kind == CDEC_SHAFT && c->kind == CAVE_ANIMAL && tryn < 44) // la luz, sobre el lago (C6): en
                            for (int k = 0; k < n; k++)                                 // un punto de su agua (y si no
                                if (out[k].kind == CDEC_POOL && out[k].room == rm) {     // cabe, mas chica)
                                    float pa = unit(&s) * 2.0f * CAVE_PI, pr = tryn ? unit(&s) * out[k].size * 0.5f * 0.8f : 0.0f;
                                    x = out[k].x + sinf(pa) * pr, z = out[k].z + cosf(pa) * pr;
                                }
                    }
                    // El lago (C6): su orilla, en el suelo de la sala y lejos de todo; lo que tapa el paso es solo lo hondo, en
                    // la mitad de afuera de la sala, como todo lo que tapa.
                    bool lake = ru->kind == CDEC_POOL && blocks;
                    if (!decor_spot_ok(c, out, n, rm, x, z, rad, blocks && !lake, ceiling, decor_flat(ru->kind))) continue;
                    if (lake && dist_xz(x, z, r->x, r->z) - pool_deep(size) < r->radius * 0.5f) continue;
                    if (lake) rad = pool_deep(size);
                    uint8_t var = (uint8_t)(unit(&s) * 4.0f) & 3;
                    if (ru->kind == CDEC_SACKS) var = c->kind == CAVE_BANDITS ? (uint8_t)(var | 2) : (uint8_t)(var & 1); // gris o de arpillera
                    out[n++] = (CaveDecor){ .kind = ru->kind, .room = (uint8_t)rm, .variant = var, .blocks = blocks,
                                            .x = x, .z = z, .y = r->floor_y, .size = size, .yaw = yaw, .radius = rad };
                    if (ru->kind == CDEC_SHAFT && c->kind == CAVE_ABANDONED && n < max) { // bajo el agujero, lo que se cayo
                        float hs = 2.2f + unit(&s) * 0.6f;
                        if (decor_spot_ok(c, out, n, rm, x, z, hs * 0.5f, true, false, false))
                            out[n++] = (CaveDecor){ .kind = CDEC_RUBBLE, .room = (uint8_t)rm, .variant = 3, .blocks = true, .x = x, .z = z, .y = r->floor_y,
                                                    .size = hs, .yaw = unit(&s) * 2.0f * CAVE_PI, .radius = hs * 0.5f };
                    }
                    break;
                }
        }
    }
    n = place_skeletons(c, out, n, max); // al final, con su azar: lo de antes no se mueve
    return place_seated(c, out, n, max);
}

bool cave_cell_remains(const Cave *c, int obj, float *x, float *z, float *yaw) {
    if (!c || obj < 0 || obj >= c->object_count || c->objects[obj].kind != COBJ_CELL || c->objects[obj].prisoner) return false;
    uint32_t s = mix((uint32_t)(int)(c->x * 8.0f) * 0x165667B1u ^ (uint32_t)(int)(c->z * 8.0f) * 0x27D4EB2Fu ^ (uint32_t)obj * 0x9E3779B9u ^ 0xCE11u);
    if (unit(&s) >= (c->kind == CAVE_ABANDONED ? 0.6f : 0.3f)) return false;
    float px, pz, a;
    cave_object_at(c, obj, &px, NULL, &pz, &a); // a: de la pared hacia la sala
    if (x) *x = px + sinf(a) * CAVE_REMAINS_DEPTH;
    if (z) *z = pz + cosf(a) * CAVE_REMAINS_DEPTH;
    if (yaw) *yaw = a; // sentado de espaldas a la pared: mira a la sala
    return true;
}

bool cave_decor_blocked(const CaveDecor *d, int n, float x, float z) {
    for (int i = 0; i < n; i++)
        if (d[i].blocks && dist_xz(x, z, d[i].x, d[i].z) < d[i].radius) return true;
    return false;
}

CaveWater cave_water_at(const CaveDecor *d, int n, int room, float x, float z, float fx, float fz) {
    CaveWater w = CAVE_WATER_NONE;
    for (int i = 0; i < n; i++) {
        if (d[i].room != room || (d[i].kind != CDEC_SPRING && d[i].kind != CDEC_POOL)) continue;
        float dist = dist_xz(x, z, d[i].x, d[i].z), facing = dist > 1e-3f ? ((d[i].x - x) * fx + (d[i].z - z) * fz) / dist : 1.0f;
        if (d[i].kind == CDEC_SPRING && dist < d[i].radius + 1.8f && facing > 0.3f) return CAVE_WATER_SPRING; // la limpia, primero
        if (d[i].kind == CDEC_POOL && dist < d[i].size * 0.5f + 0.9f && (facing > 0.3f || dist < d[i].size * 0.5f)) w = CAVE_WATER_STILL;
    }
    return w;
}

// ---------------------------------------------------------------- el aire de adentro (D7)
float cave_rock_temperature(const Cave *c) { // la media del lugar, todo el año
    switch (c->region) {
    case REGION_DESERT: return CAVE_ROCK_TEMP + 6.0f;
    case REGION_HIGHLAND: return CAVE_ROCK_TEMP - 5.0f;
    case REGION_FJORD: return CAVE_ROCK_TEMP - 3.0f;
    case REGION_FOREST: return CAVE_ROCK_TEMP - 2.0f;
    default: return CAVE_ROCK_TEMP;
    }
}

// Una llama a dist: su calor cerca (como el de una fogata afuera, 30 a su lado y nada a reach) y el aire que entibia
// (air grados a su lado, nada a air_reach).
static void flame(float dist, float reach, float air, float air_reach, float *heat, float *warm) {
    if (dist < reach) *heat = fmaxf(*heat, 30.0f * (1.0f - dist / reach));
    if (dist < air_reach) *warm += air * (1.0f - dist / air_reach);
}

float cave_temperature(const Cave *c, const CaveDecor *d, int n, float outside, float x, float z, float *fire) {
    float in = fminf(1.0f, sqrtf(x * x + z * z) / CAVE_MOUTH_AIR), heat = 0.0f, warm = 0.0f; // la boca, en (0, 0)
    for (int i = 0; i < c->object_count; i++) {
        const CaveObject *o = &c->objects[i];
        if (!o->lit || (o->kind != COBJ_FIRE && o->kind != COBJ_TORCH)) continue;
        float dist = dist_xz(x, z, o->x, o->z);
        if (o->kind == COBJ_FIRE) flame(dist, 6.0f, 6.0f, 12.0f, &heat, &warm); // la fogata (el fogon de la tribu)
        else flame(dist, 1.0f, 1.0f, 3.0f, &heat, &warm);
    }
    for (int i = 0; i < n; i++) {
        float dist = dist_xz(x, z, d[i].x, d[i].z);
        if (d[i].kind == CDEC_BRAZIER) flame(dist, 3.0f, 3.0f, 7.0f, &heat, &warm);
        else if (d[i].kind == CDEC_LAMP || d[i].kind == CDEC_WALL_TORCH) flame(dist, 1.0f, 1.0f, 3.0f, &heat, &warm);
    }
    if (fire) *fire = heat;
    return outside + (cave_rock_temperature(c) - outside) * in + fminf(warm, 8.0f);
}

// ---------------------------------------------------------------- quien vive adentro (D8)
// Si (x, z) sirve para uno de ellos: en el suelo de su sala con medio metro libre alrededor, lejos de las puertas, de los
// objetos (lo que cuelga de la boveda no estorba) y de los k ya puestos.
static bool dweller_spot(const Cave *c, const CaveDecor *d, int n, int room, float x, float z, const CaveDweller *out, int k) {
    int where = -1;
    if (!cave_floor(c, x, z, NULL, &where) || where != room || cave_decor_blocked(d, n, x, z)) return false;
    for (int a = 0; a < 8; a++) {
        float ax = x + 0.5f * cosf((float)a * CAVE_PI * 0.25f), az = z + 0.5f * sinf((float)a * CAVE_PI * 0.25f);
        if (!cave_floor(c, ax, az, NULL, &where) || where != room || cave_decor_blocked(d, n, ax, az)) return false;
    }
    for (int i = 0; i < c->corridor_count; i++) {
        const CaveCorridor *cr = &c->corridors[i];
        if (cr->from == room && dist_xz(x, z, cr->px[0], cr->pz[0]) < 2.5f) return false;
        if (cr->to == room && dist_xz(x, z, cr->px[CAVE_PATH_PTS - 1], cr->pz[CAVE_PATH_PTS - 1]) < 2.5f) return false;
    }
    for (int i = 0; i < c->object_count; i++) {
        if (c->objects[i].room != room || c->objects[i].kind == COBJ_STALACTITE) continue;
        float ox, oz;
        cave_object_at(c, i, &ox, NULL, &oz, NULL);
        if (dist_xz(x, z, ox, oz) < 1.2f) return false;
    }
    for (int j = 0; j < k; j++)
        if (out[j].room == room && dist_xz(x, z, out[j].x, out[j].z) < 1.4f) return false;
    return true;
}

// Alrededor de (cx, cz), en su sala: desde r0 m y el angulo a0, el primer lugar que sirve, mirando hacia alli.
static bool dweller_place(const Cave *c, const CaveDecor *d, int n, int room, float cx, float cz, float a0, float r0,
                          CaveDweller *out, int k, int kind, bool guard) {
    for (float r = r0; r < r0 + 4.5f; r += 0.75f)
        for (int s = 0; s < 16; s++) {
            float a = a0 + (float)s * CAVE_PI / 8.0f, x = cx + sinf(a) * r, z = cz + cosf(a) * r;
            if (!dweller_spot(c, d, n, room, x, z, out, k)) continue;
            memset(&out[k], 0, sizeof out[k]); // tambien los huecos del struct: memcmp los compara
            out[k].kind = kind, out[k].room = room, out[k].guard = guard;
            out[k].x = x, out[k].z = z, out[k].yaw = atan2f(cx - x, cz - z);
            return true;
        }
    return false;
}

int cave_dwellers(const Cave *c, const CaveDecor *d, int n, CaveDweller *out, int max) {
    uint32_t h = mix((uint32_t)(c->x * 13.0f) ^ (uint32_t)(c->z * 7.0f) * 0x85EBCA6Bu ^ 0xD8u);
    int k = 0;
    if (max <= 0) return 0;
    if (c->kind == CAVE_ANIMAL || (c->kind == CAVE_ABANDONED && h % 3u == 0u)) { // la fiera: junto al nido o en la Cisterna
        int room = 0;
        float cx = c->rooms[0].x, cz = c->rooms[0].z, r0 = 2.0f;
        for (int i = 0; i < c->object_count; i++)
            if (c->kind == CAVE_ANIMAL && c->objects[i].kind == COBJ_NEST) {
                room = c->objects[i].room, r0 = 1.6f;
                cave_object_at(c, i, &cx, NULL, &cz, NULL);
                break;
            }
        if (dweller_place(c, d, n, room, cx, cz, (float)(h % 628u) * 0.01f, r0, out, k, ENEMY_BEAST, false)) k++;
        return k;
    }
    if (c->kind < CAVE_BANDITS) return 0;
    bool empire = c->kind == CAVE_EMPIRE;
    int fire = -1, cells = -1;
    for (int i = 0; i < c->object_count; i++) {
        if (fire < 0 && c->objects[i].kind == COBJ_FIRE) fire = i;
        if (cells < 0 && c->objects[i].kind == COBJ_CELL) cells = c->objects[i].room;
    }
    int room = fire >= 0 ? c->objects[fire].room : 0, around = 3 + (int)((h >> 4) & 1u);
    float cx = c->rooms[room].x, cz = c->rooms[room].z;
    if (fire >= 0) cave_object_at(c, fire, &cx, NULL, &cz, NULL);
    for (int i = 0; i < around && k < max; i++) { // alrededor del fuego; el primero, el que tira
        int kind = i == 0 ? (empire ? ENEMY_CROSSBOWMAN : ENEMY_ARCHER) : (empire ? ENEMY_SOLDIER : ENEMY_BANDIT);
        float a0 = (float)i * 2.0f * CAVE_PI / (float)around + (float)(h % 100u) * 0.01f;
        if (dweller_place(c, d, n, room, cx, cz, a0, 2.4f, out, k, kind, false)) k++;
    }
    if (cells >= 0 && k < max) { // el de guardia, en la sala de las celdas
        const CaveRoom *r = &c->rooms[cells];
        if (dweller_place(c, d, n, cells, r->x, r->z, (float)(h % 314u) * 0.02f, 1.2f, out, k, empire ? ENEMY_SOLDIER : ENEMY_BANDIT, true)) k++;
    }
    return k;
}

// ---------------------------------------------------------------- el camino adentro (D8)
// Los lugares del camino: las salas (0..room_count-1) y el vestibulo (room_count).
static int route_node(const Cave *c, int room) { return room == CAVE_MOUTH || room == CAVE_VESTIBULE ? c->room_count : room; }

static void node_center(const Cave *c, int node, float *x, float *z) {
    if (node >= c->room_count) *x = 0.0f, *z = CAVE_VEST_Z;
    else *x = c->rooms[node].x, *z = c->rooms[node].z;
}

// Los pasillos que faltan desde cada lugar hasta g1 o g2 (-1: ninguno), sin subir por la bajada; -1 si no se llega.
static void route_hops(const Cave *c, int g1, int g2, int *hops) {
    int nn = c->room_count + 1, queue[CAVE_ROOMS_MAX + 2], head = 0, tail = 0;
    for (int i = 0; i < nn; i++) hops[i] = -1;
    hops[g1] = 0, queue[tail++] = g1;
    if (g2 >= 0 && hops[g2] < 0) hops[g2] = 0, queue[tail++] = g2;
    while (head < tail) {
        int node = queue[head++];
        for (int k = 0; k < c->corridor_count; k++) {
            const CaveCorridor *cr = &c->corridors[k];
            int a = route_node(c, cr->from), b = route_node(c, cr->to), prev = b == node ? a : a == node && !cr->one_way ? b : -1;
            if (prev >= 0 && hops[prev] < 0) hops[prev] = hops[node] + 1, queue[tail++] = prev;
        }
    }
}

static int nearest_point(const CaveCorridor *cr, float x, float z) {
    int best = 0;
    float bd = 1e30f;
    for (int j = 0; j < CAVE_PATH_PTS; j++) {
        float dd = dist_xz(x, z, cr->px[j], cr->pz[j]);
        if (dd < bd) bd = dd, best = j;
    }
    return best;
}

// El umbral de un lugar, del lado del extremo e de un pasillo: un paso y medio adentro, hacia su centro.
static void doorstep(const Cave *c, const CaveCorridor *cr, int e, int node, float *x, float *z) {
    float cx, cz;
    node_center(c, node, &cx, &cz);
    float dx = cx - cr->px[e], dz = cz - cr->pz[e], l = sqrtf(dx * dx + dz * dz), k = l > 1e-3f ? fminf(1.5f, l) / l : 0.0f;
    *x = cr->px[e] + dx * k, *z = cr->pz[e] + dz * k;
}

bool cave_route(const Cave *c, float x, float z, float tx, float tz, float *wx, float *wz) {
    int wa = -1, wb = -1;
    if (!cave_floor(c, x, z, NULL, &wa) || !cave_floor(c, tx, tz, NULL, &wb)) return false;
    if (wa == wb && wa < CAVE_IN_CORRIDOR) { // en la misma sala: derecho
        *wx = tx, *wz = tz;
        return true;
    }
    if (wa == wb) { // en el mismo pasillo: por su eje
        const CaveCorridor *cr = &c->corridors[wa - CAVE_IN_CORRIDOR];
        int j = nearest_point(cr, x, z), jt = nearest_point(cr, tx, tz);
        if (j - jt <= 1 && jt - j <= 1) *wx = tx, *wz = tz;
        else *wx = cr->px[j + (jt > j ? 1 : -1)], *wz = cr->pz[j + (jt > j ? 1 : -1)];
        return true;
    }
    int hops[CAVE_ROOMS_MAX + 1], g1, g2 = -1;
    if (wb < CAVE_IN_CORRIDOR) g1 = route_node(c, wb);
    else { // el destino en un pasillo: se llega por cualquiera de sus extremos (a la bajada, solo por arriba)
        const CaveCorridor *m = &c->corridors[wb - CAVE_IN_CORRIDOR];
        g1 = route_node(c, m->from);
        if (!m->one_way) g2 = route_node(c, m->to);
    }
    route_hops(c, g1, g2, hops);
    if (wa >= CAVE_IN_CORRIDOR) { // en un pasillo: por su eje, hacia el extremo por el que se llega antes
        const CaveCorridor *cr = &c->corridors[wa - CAVE_IN_CORRIDOR];
        int na = route_node(c, cr->from), nb = route_node(c, cr->to), ha = cr->one_way ? -1 : hops[na], hb = hops[nb];
        if (ha < 0 && hb < 0) return false;
        bool to_b = ha < 0 || (hb >= 0 && hb <= ha);
        int j = nearest_point(cr, x, z), end = to_b ? CAVE_PATH_PTS - 1 : 0;
        if (j == end) doorstep(c, cr, end, to_b ? nb : na, wx, wz);
        else *wx = cr->px[j + (to_b ? 1 : -1)], *wz = cr->pz[j + (to_b ? 1 : -1)];
        return true;
    }
    int a = route_node(c, wa), best = -1, end = 0;
    if (hops[a] < 0) return false;
    for (int k = 0; k < c->corridor_count && best < 0; k++) { // el pasillo que acerca (o el del destino)
        const CaveCorridor *cr = &c->corridors[k];
        int na = route_node(c, cr->from), nb = route_node(c, cr->to);
        bool target = wb == CAVE_IN_CORRIDOR + k;
        if (na == a && (target || hops[nb] == hops[a] - 1)) best = k, end = 0;
        else if (nb == a && !cr->one_way && (target || hops[na] == hops[a] - 1)) best = k, end = CAVE_PATH_PTS - 1;
    }
    if (best < 0) return false;
    const CaveCorridor *cr = &c->corridors[best];
    float sx, sz; // primero al umbral, de frente a la abertura; desde alli, adentro del pasillo
    doorstep(c, cr, end, a, &sx, &sz);
    if (dist_xz(x, z, sx, sz) < 0.9f || dist_xz(x, z, cr->px[end], cr->pz[end]) < 1.0f)
        *wx = cr->px[end ? CAVE_PATH_PTS - 2 : 1], *wz = cr->pz[end ? CAVE_PATH_PTS - 2 : 1];
    else *wx = sx, *wz = sz;
    return true;
}

// ---------------------------------------------------------------- las trampas (D9)
#define TRAP_END_GAP 3.0f // m: lo menos que hay de la placa a cada extremo de su pasillo (la sala, el vestibulo)

void cave_trap_point(const CaveTrap *t, float a, float s, float *x, float *z) {
    *x = t->x + t->dx * a - t->dz * s * t->side;
    *z = t->z + t->dz * a + t->dx * s * t->side;
}

bool cave_trap_under(const CaveTrap *t, float x, float z) {
    float rx = x - t->x, rz = z - t->z, a = rx * t->dx + rz * t->dz, s = (rz * t->dx - rx * t->dz) * t->side;
    return fabsf(a) <= CAVE_TRAP_LEN * 0.5f && s >= -CAVE_TRAP_OVER && s <= CAVE_CORRIDOR_HALF + 0.05f;
}

// Si la placa cabe alli: lejos de la boca, todo su lado y el lado libre en el suelo de ese pasillo (no en otro lugar), y
// roca maciza mas alla de las dos paredes.
static bool trap_fits(const Cave *c, const CaveTrap *t) {
    if (dist_xz(t->x, t->z, 0.0f, 0.0f) < CAVE_TRAP_MOUTH) return false;
    static const float A[3] = { -0.5f, 0.0f, 0.5f }, S[6] = { -1.1f, -0.6f, -CAVE_TRAP_OVER, 0.45f, 0.8f, 1.1f };
    for (int i = 0; i < 3; i++) {
        float a = A[i] * CAVE_TRAP_LEN, x, z;
        for (int j = 0; j < 6; j++) {
            int where = -1;
            cave_trap_point(t, a, S[j], &x, &z);
            if (!cave_floor(c, x, z, NULL, &where) || where != CAVE_IN_CORRIDOR + t->corridor) return false;
        }
        for (int side = 0; side < 2; side++) {
            cave_trap_point(t, a, (side ? -1.0f : 1.0f) * (CAVE_CORRIDOR_HALF + 0.6f), &x, &z);
            if (cave_floor(c, x, z, NULL, NULL)) return false;
        }
    }
    return true;
}

int cave_traps(const Cave *c, CaveTrap *out, int max) {
    if ((c->kind != CAVE_EMPIRE && c->kind != CAVE_ABANDONED) || max <= 0) return 0;
    uint32_t s = mix((uint32_t)(int)(c->x * 8.0f) * 0x27D4EB2Fu ^ (uint32_t)(int)(c->z * 8.0f) * 0x165667B1u ^ 0x7A4Au);
    int cand[CAVE_CORRIDORS_MAX], nc = 0, n = 0;
    for (int k = 1; k < c->corridor_count; k++) {
        const CaveCorridor *cr = &c->corridors[k];
        if (!cr->one_way && cave_corridor_steps(c, k, NULL) == 0 && cr->length >= 2.0f * TRAP_END_GAP + CAVE_TRAP_LEN) cand[nc++] = k;
    }
    int want = unit(&s) < 0.5f ? 2 : 1;
    if (want > max) want = max;
    while (n < want && nc > 0) {
        int pick = (int)(unit(&s) * (float)nc) % nc, k = cand[pick];
        cand[pick] = cand[--nc]; // una por pasillo
        const CaveCorridor *cr = &c->corridors[k];
        float lo = TRAP_END_GAP + CAVE_TRAP_LEN * 0.5f, span = cr->length - 2.0f * lo;
        for (int tryn = 0; tryn < 16; tryn++) {
            CaveTrap t = { .corridor = k, .along = lo + unit(&s) * span, .side = unit(&s) < 0.5f ? -1.0f : 1.0f };
            cave_corridor_at(c, k, t.along / cr->length, &t.x, &t.z, &t.y, &t.dx, &t.dz);
            if (!trap_fits(c, &t)) continue;
            out[n++] = t;
            break;
        }
    }
    return n;
}

// ---------------------------------------------------------------- los escondites (D10)
#define HIDE_DOOR_GAP 1.5f // m: de una puerta, a lo largo de la pared
#define HIDE_WALL_GAP 1.4f // m: de lo que cuelga de la pared
#define HIDE_FRONT 1.0f    // m: de la roca a donde se para quien golpea

static uint32_t hide_seed(const Cave *c) {
    return mix((uint32_t)(int)(c->x * 8.0f) * 0x3C6EF372u ^ (uint32_t)(int)(c->z * 8.0f) * 0xA54FF53Au ^ 0x41D3u);
}

static bool hide_kind(const Cave *c) { return c->kind == CAVE_ABANDONED || c->kind == CAVE_EMPIRE || c->kind == CAVE_BANDITS; }

bool cave_hideout(const Cave *c, const CaveDecor *d, int n, CaveHideout *out) {
    if (!hide_kind(c) || c->room_count < 2) return false;
    uint32_t s = hide_seed(c);
    int rings = c->room_count - 1, first = (int)(unit(&s) * (float)rings) % rings;
    float a0 = unit(&s) * 2.0f * CAVE_PI;
    for (int ri = 0; ri < rings; ri++) { // las recamaras, desde una al azar
        int rm = 1 + (first + ri) % rings;
        const CaveRoom *r = &c->rooms[rm];
        for (int k = 0; k < 32; k++) {
            float a = a0 + (float)k * 2.0f * CAVE_PI / 32.0f, wr = cave_wall_radius(c, rm, a);
            float x = r->x + sinf(a) * (wr - HIDE_FRONT), z = r->z + cosf(a) * (wr - HIDE_FRONT);
            float fx = r->x + sinf(a) * (wr - 0.3f), fz = r->z + cosf(a) * (wr - 0.3f); // al pie de la roca
            bool ok = wall_free_for(c, d, n, rm, a, HIDE_WALL_GAP);
            for (int j = -3; j <= 3 && ok; j++) ok = !cave_door_at(c, rm, a + (float)j * HIDE_DOOR_GAP / 3.0f / r->radius);
            int where = -1;
            if (ok) ok = cave_floor(c, x, z, NULL, &where) && where == rm && !cave_decor_blocked(d, n, x, z);
            for (int i = 0; i < c->object_count && ok; i++) { // ni junto a un objeto del suelo
                const CaveObject *o = &c->objects[i];
                if (o->room != rm || cave_object_on_wall(o->kind) || o->kind == COBJ_STALACTITE) continue;
                ok = dist_xz(x, z, o->x, o->z) > 1.2f + object_room(o->kind) && dist_xz(fx, fz, o->x, o->z) > 0.8f + object_room(o->kind);
            }
            for (int i = 0; i < n && ok; i++) { // ni junto a lo del decorado del suelo
                if (d[i].room != rm || cave_decor_on_ceiling(d[i].kind) || cave_decor_on_wall(d[i].kind)) continue;
                float rad = d[i].kind == CDEC_POOL ? d[i].size * 0.5f : d[i].radius;
                ok = dist_xz(x, z, d[i].x, d[i].z) > rad + 0.8f && dist_xz(fx, fz, d[i].x, d[i].z) > rad + 0.6f;
            }
            if (!ok) continue;
            *out = (CaveHideout){ .room = rm, .a = a, .x = x, .z = z, .y = r->floor_y };
            return true;
        }
    }
    return false;
}

// Lo de cada tipo (las abandonadas, las de los forajidos, las del imperio): un arma y una armadura de las suyas.
static const char *const HIDE_WEAPON[3][3] = {
    { "arma.corta.akinakes", "arma.corta.hacha_mano", "arma.corta.daga" },
    { "arma.corta.sable", "arma.corta.daga_anillo", "arma.distancia.arco_compuesto" },
    { "arma.corta.sable_bronce", "arma.distancia.ballesta", "arma.larga.pica" },
};
static const char *const HIDE_ARMOR[3][3] = {
    { "armadura.casco.bronce", "armadura.casco.laminar_cuero", "armadura.brazales.laminar_cuero" },
    { "armadura.torso.laminar_cuero", "armadura.casco.fieltro", "armadura.torso.fieltro" },
    { "armadura.casco.escamas_hierro", "armadura.torso.malla", "armadura.torso.escamas_hierro" },
};

int cave_hideout_loot(const Cave *c, CaveLoot *out, int max) {
    int k = c->kind == CAVE_ABANDONED ? 0 : c->kind == CAVE_BANDITS ? 1 : c->kind == CAVE_EMPIRE ? 2 : -1;
    if (k < 0 || max <= 0) return 0;
    static const int SILVER[3][2] = { { 6, 15 }, { 12, 30 }, { 20, 45 } };
    uint32_t s = hide_seed(c) ^ 0x10075u;
    CaveLoot all[7]; // uno tras otro: el azar, en este orden
    all[0] = (CaveLoot){ CAVE_MAP_PIECE_ID, 1 };
    all[1] = (CaveLoot){ "utileria.material.plata", count(&s, SILVER[k][0], SILVER[k][1]) }; // la moneda (SILVER_ID, src/sim/trade.h)
    all[2] = (CaveLoot){ "utileria.consumible.especias", count(&s, 1, k + 1) };
    all[3].id = unit(&s) < 0.5f ? "utileria.consumible.carne_seca" : "utileria.consumible.queso_seco";
    all[3].count = count(&s, 2, 4);
    all[4] = (CaveLoot){ k == 2 ? "proyectil.virote.comun" : "proyectil.flecha.comun", count(&s, 6, 14) };
    all[5] = (CaveLoot){ HIDE_WEAPON[k][(int)(unit(&s) * 3.0f) % 3], 1 };
    all[6] = (CaveLoot){ HIDE_ARMOR[k][(int)(unit(&s) * 3.0f) % 3], 1 };
    int n = 0;
    for (int i = 0; i < 7 && n < max; i++) out[n++] = all[i];
    return n;
}

MapPieceKind cave_map_piece_kind(const Cave *c) {
    uint32_t s = hide_seed(c) ^ 0x3A9Bu;
    return (MapPieceKind)((int)(unit(&s) * (float)MAP_PIECE_KINDS) % MAP_PIECE_KINDS);
}

const char *cave_map_piece_name(MapPieceKind k) {
    switch (k) {
    case MAP_PIECE_RUIN: return N_("una ruina");
    case MAP_PIECE_BURIED_CITY: return N_("una ciudad enterrada");
    case MAP_PIECE_CAVE: return N_("otra cueva");
    case MAP_PIECE_OASIS: return N_("un oasis");
    default: return "?";
    }
}

bool world_map_piece_place(const World *w, int cave, const float *skip, int nskip, float *x, float *z, MapPieceKind *kind) {
    if (!w || cave < 0 || cave >= w->cave_count) return false;
    const Cave *c = &w->caves[cave];
    MapPieceKind k0 = cave_map_piece_kind(c);
    for (int t = 0; t < MAP_PIECE_KINDS; t++) {
        MapPieceKind k = (MapPieceKind)(((int)k0 + t) % MAP_PIECE_KINDS);
        int total = k == MAP_PIECE_CAVE ? w->cave_count : k == MAP_PIECE_OASIS ? w->lake_count : w->site_count;
        float best = 1e30f, bx = 0.0f, bz = 0.0f;
        for (int i = 0; i < total; i++) {
            float px, pz;
            if (k == MAP_PIECE_CAVE) {
                if (i == cave) continue;
                px = w->caves[i].x, pz = w->caves[i].z;
            } else if (k == MAP_PIECE_OASIS) {
                if (!w->lakes[i].oasis) continue;
                px = w->lakes[i].x, pz = w->lakes[i].z;
            } else {
                int sk = (int)w->sites[i].kind;
                if (k == MAP_PIECE_RUIN ? sk != SITE_RUINED_FORT && sk != SITE_ANCIENT_TOWN : sk != SITE_BURIED_CITY) continue;
                px = w->sites[i].x, pz = w->sites[i].z;
            }
            bool known = false;
            for (int j = 0; j < nskip && !known; j++) known = dist_xz(px, pz, skip[2 * j], skip[2 * j + 1]) < 60.0f;
            float dd = dist_xz(px, pz, c->x, c->z);
            if (!known && dd < best) best = dd, bx = px, bz = pz;
        }
        if (best < 1e29f) {
            *x = bx, *z = bz;
            if (kind) *kind = k;
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- botin y prisioneros
const char *cave_object_loot(const Cave *c, int obj, int *count) {
    if (obj < 0 || obj >= c->object_count) return NULL;
    const CaveObject *o = &c->objects[obj];
    uint32_t h = mix((uint32_t)obj * 0x9E3779B9u ^ (uint32_t)(c->x * 13.0f) ^ (uint32_t)(c->z * 7.0f) * 0x85EBCA6Bu);
    int r = (int)(h % 1000u);
    *count = 1;
    switch (o->kind) {
    case COBJ_BONES: *count = 1 + r % 3; return "utileria.material.hueso";
    case COBJ_VEIN: *count = 1 + r % 2; return r % 3 ? "utileria.material.mineral_hierro" : "utileria.material.cobre";
    case COBJ_NEST: *count = 2 + r % 3; return "utileria.material.plumas";
    case COBJ_WEAPON: {
        static const char *W[] = { "arma.corta.daga", "arma.corta.hacha_mano", "arma.larga.lanza", "arma.corta.cuchillo" };
        return W[r % 4];
    }
    case COBJ_LOOT: {
        static const char *L[] = { "utileria.gema.turquesa", "utileria.gema.cornalina", "utileria.gema.lapislazuli", "utileria.gema.ambar",
                                   "accesorio.anillo.plata", "accesorio.brazalete.plata" };
        *count = 1 + r % 2;
        return L[r % 6];
    }
    case COBJ_CHEST: {
        static const char *BANDITS[] = { "accesorio.anillo.plata", "utileria.gema.granate", "proyectil.flecha.comun", "accesorio.collar.plata" };
        static const char *TRIBE[] = { "utileria.material.pieles", "utileria.consumible.queso_seco", "utileria.consumible.carne_seca", "utileria.gema.turquesa" };
        static const char *EMPIRE[] = { "accesorio.anillo.oro", "utileria.gema.jade", "accesorio.brazalete.plata", "utileria.gema.lapislazuli" };
        const char **t = c->kind == CAVE_EMPIRE ? EMPIRE : c->kind == CAVE_TRIBE ? TRIBE : BANDITS;
        const char *id = t[r % 4];
        *count = !strcmp(id, "proyectil.flecha.comun") ? 6 : strstr(id, "consumible") ? 2 + r % 2 : 1;
        return id;
    }
    case COBJ_AMPHORA: return c->kind == CAVE_EMPIRE ? "utileria.objeto.saco_grano" : "utileria.consumible.airag";
    case COBJ_ARMS: {
        static const char *A[] = { "arma.corta.hacha_mano", "arma.larga.lanza", "armadura.casco.laminar_cuero", "armadura.casco.bronce" };
        return c->kind == CAVE_EMPIRE ? A[2 + r % 2] : A[r % 3];
    }
    default: return NULL;
    }
}

int cave_betray_percent(const Cave *c, int obj) {
    if (obj < 0 || obj >= c->object_count || c->objects[obj].kind != COBJ_CELL || !c->objects[obj].prisoner) return 0;
    static const int BASE[PRISONER_KINDS] = { 10, 18, 14, 55 }; // pastor, cazador, herrero, forajido
    int p = BASE[(c->objects[obj].prisoner - 1) % PRISONER_KINDS];
    p += c->kind == CAVE_BANDITS ? 15 : c->kind == CAVE_TRIBE ? -5 : 0;
    return p < 5 ? 5 : p > 90 ? 90 : p;
}

bool cave_prisoner_joins(const Cave *c, int obj, float roll) { return roll * 100.0f >= (float)cave_betray_percent(c, obj); }

const char *cave_kind_name(CaveKind k) {
    switch (k) {
    case CAVE_ANIMAL: return N_("cueva de fieras");
    case CAVE_ABANDONED: return N_("cueva abandonada");
    case CAVE_BANDITS: return N_("refugio de forajidos");
    case CAVE_TRIBE: return N_("refugio de una tribu");
    case CAVE_EMPIRE: return N_("almacén del imperio");
    default: return "?";
    }
}

const char *cave_prisoner_name(PrisonerKind k) {
    switch (k) {
    case PRISONER_SHEPHERD: return N_("pastor");
    case PRISONER_HUNTER: return N_("cazador");
    case PRISONER_SMITH: return N_("herrero");
    case PRISONER_OUTLAW: return N_("forajido");
    default: return "?";
    }
}
