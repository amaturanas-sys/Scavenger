#include "nav.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define NAV_CELLS (NAV_N * NAV_N)
#define NAV_HEAP (NAV_CELLS * 4) // una casilla puede entrar varias veces (cada vez que se mejora su costo)
#define NAV_SQRT2 1.41421356f

static bool cell_of(const NavGrid *g, float x, float z, int *ix, int *iz) {
    *ix = (int)floorf((x - g->x0) / NAV_CELL), *iz = (int)floorf((z - g->z0) / NAV_CELL);
    return *ix >= 0 && *iz >= 0 && *ix < NAV_N && *iz < NAV_N;
}

static float cell_x(const NavGrid *g, int ix) { return g->x0 + ((float)ix + 0.5f) * NAV_CELL; }
static float cell_z(const NavGrid *g, int iz) { return g->z0 + ((float)iz + 0.5f) * NAV_CELL; }

void nav_clear(NavGrid *g, float cx, float cz) {
    g->x0 = cx - (float)NAV_N * NAV_CELL * 0.5f, g->z0 = cz - (float)NAV_N * NAV_CELL * 0.5f;
    memset(g->blocked, 0, sizeof g->blocked);
}

void nav_block_shapes(NavGrid *g, const SweepShape *s, int n, float radius) {
    for (int k = 0; k < n; k++) {
        const SweepShape *sh = &s[k];
        float ext = sh->kind == SWEEP_CIRCLE    ? sh->r
                    : sh->kind == SWEEP_CAPSULE ? sh->half + sh->r
                                                : sqrtf(sh->half * sh->half + sh->half_z * sh->half_z) + sh->r;
        ext += radius;
        int x0, z0, x1, z1;
        cell_of(g, sh->x - ext, sh->z - ext, &x0, &z0);
        cell_of(g, sh->x + ext, sh->z + ext, &x1, &z1);
        if (x1 < 0 || z1 < 0 || x0 >= NAV_N || z0 >= NAV_N) continue; // fuera de la grilla
        x0 = x0 < 0 ? 0 : x0, z0 = z0 < 0 ? 0 : z0, x1 = x1 >= NAV_N ? NAV_N - 1 : x1, z1 = z1 >= NAV_N ? NAV_N - 1 : z1;
        for (int iz = z0; iz <= z1; iz++)
            for (int ix = x0; ix <= x1; ix++) {
                float depth, nx, nz;
                if (!g->blocked[iz * NAV_N + ix] && sweep_overlap(sh, cell_x(g, ix), cell_z(g, iz), radius, &depth, &nx, &nz))
                    g->blocked[iz * NAV_N + ix] = 1;
            }
    }
}

void nav_block_point(NavGrid *g, float x, float z) {
    int ix, iz;
    if (cell_of(g, x, z, &ix, &iz)) g->blocked[iz * NAV_N + ix] = 1;
}

bool nav_blocked(const NavGrid *g, float x, float z) {
    int ix, iz;
    return cell_of(g, x, z, &ix, &iz) && g->blocked[iz * NAV_N + ix];
}

bool nav_line(const NavGrid *g, float ax, float az, float bx, float bz) {
    float dx = bx - ax, dz = bz - az, len = sqrtf(dx * dx + dz * dz);
    int steps = (int)ceilf(len / (NAV_CELL * 0.2f));
    for (int i = 0; i <= steps; i++) { // de a un quinto de casilla: no se salta ninguna
        float t = steps ? (float)i / (float)steps : 0.0f;
        if (nav_blocked(g, ax + dx * t, az + dz * t)) return false;
    }
    return true;
}

// ---------------------------------------------------------------- A*
// Los arreglos de la busqueda (fijos: una busqueda a la vez).
static float g_cost[NAV_CELLS], g_score[NAV_CELLS];
static short g_from[NAV_CELLS];
static unsigned char g_state[NAV_CELLS]; // 0 sin ver, 1 abierta, 2 cerrada
static short g_heap[NAV_HEAP];
static int g_heap_n;

static void heap_push(short c) {
    if (g_heap_n >= NAV_HEAP) return; // no pasa: cada casilla mejora a lo sumo una vez por vecino
    int i = g_heap_n++;
    while (i > 0) {
        int up = (i - 1) / 2;
        if (g_score[g_heap[up]] <= g_score[c]) break;
        g_heap[i] = g_heap[up], i = up;
    }
    g_heap[i] = c;
}

static short heap_pop(void) {
    short top = g_heap[0], last = g_heap[--g_heap_n];
    int i = 0;
    for (;;) {
        int a = 2 * i + 1, b = a + 1, m = i;
        float fm = g_score[last];
        if (a < g_heap_n && g_score[g_heap[a]] < fm) m = a, fm = g_score[g_heap[a]];
        if (b < g_heap_n && g_score[g_heap[b]] < fm) m = b;
        if (m == i) break;
        g_heap[i] = g_heap[m], i = m;
    }
    if (g_heap_n > 0) g_heap[i] = last;
    return top;
}

// Lo que falta, en diagonal y derecho (la distancia de ocho vecinos).
static float octile(int ax, int az, int bx, int bz) {
    int dx = abs(ax - bx), dz = abs(az - bz);
    return (float)(dx > dz ? dx : dz) + (NAV_SQRT2 - 1.0f) * (float)(dx < dz ? dx : dz);
}

// La casilla libre mas cercana a (ix, iz), mirando en anillos hasta reach; -1 si no hay.
static int free_near(const NavGrid *g, int ix, int iz, int reach) {
    int best = -1;
    float bd = 1e9f;
    for (int r = 0; r <= reach && best < 0; r++)
        for (int z = iz - r; z <= iz + r; z++)
            for (int x = ix - r; x <= ix + r; x++) {
                if (x < 0 || z < 0 || x >= NAV_N || z >= NAV_N || (abs(x - ix) != r && abs(z - iz) != r)) continue;
                if (g->blocked[z * NAV_N + x]) continue;
                float d = (float)((x - ix) * (x - ix) + (z - iz) * (z - iz));
                if (d < bd) bd = d, best = z * NAV_N + x;
            }
    return best;
}

int nav_find(const NavGrid *g, float sx, float sz, float gx, float gz, float *out, int max) {
    if (max <= 0) return 0;
    // Una meta fuera de la grilla: hasta el borde (medio paso adentro), por la recta desde la partida.
    float lo_x = g->x0 + NAV_CELL * 0.5f, hi_x = g->x0 + ((float)NAV_N - 0.5f) * NAV_CELL;
    float lo_z = g->z0 + NAV_CELL * 0.5f, hi_z = g->z0 + ((float)NAV_N - 0.5f) * NAV_CELL;
    float dx = gx - sx, dz = gz - sz, k = 1.0f;
    if (gx < lo_x && dx < 0.0f) k = fminf(k, (lo_x - sx) / dx);
    if (gx > hi_x && dx > 0.0f) k = fminf(k, (hi_x - sx) / dx);
    if (gz < lo_z && dz < 0.0f) k = fminf(k, (lo_z - sz) / dz);
    if (gz > hi_z && dz > 0.0f) k = fminf(k, (hi_z - sz) / dz);
    k = fmaxf(k, 0.0f);
    gx = sx + dx * k, gz = sz + dz * k;
    int six, siz, gix, giz;
    if (!cell_of(g, sx, sz, &six, &siz)) return 0; // la partida, siempre adentro
    if (!cell_of(g, gx, gz, &gix, &giz)) {
        gix = gix < 0 ? 0 : gix >= NAV_N ? NAV_N - 1 : gix;
        giz = giz < 0 ? 0 : giz >= NAV_N ? NAV_N - 1 : giz;
    }
    int start = siz * NAV_N + six, goal = giz * NAV_N + gix;
    bool moved = g->blocked[start]; // pegado a algo: sale por la casilla libre mas cercana
    if (moved && (start = free_near(g, six, siz, 3)) < 0) return 0;
    six = start % NAV_N, siz = start / NAV_N;
    memset(g_state, 0, sizeof g_state);
    g_heap_n = 0;
    g_cost[start] = 0.0f, g_score[start] = octile(six, siz, gix, giz), g_from[start] = -1, g_state[start] = 1;
    heap_push((short)start);
    int best = start;
    float best_h = g_score[start];
    static const int DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, DZ[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
    while (g_heap_n > 0) {
        int c = heap_pop();
        if (g_state[c] == 2) continue;
        g_state[c] = 2;
        int cx = c % NAV_N, cz = c / NAV_N;
        float h = octile(cx, cz, gix, giz);
        if (h < best_h) best_h = h, best = c; // la mas cercana a la meta, por si no se llega
        if (c == goal) break;
        for (int d = 0; d < 8; d++) {
            int nx = cx + DX[d], nz = cz + DZ[d];
            if (nx < 0 || nz < 0 || nx >= NAV_N || nz >= NAV_N) continue;
            int nc = nz * NAV_N + nx;
            if (g->blocked[nc] || g_state[nc] == 2) continue;
            if (d >= 4 && (g->blocked[cz * NAV_N + nx] || g->blocked[nz * NAV_N + cx])) continue; // sin cortar esquinas
            float cost = g_cost[c] + (d >= 4 ? NAV_SQRT2 : 1.0f);
            if (g_state[nc] == 1 && cost >= g_cost[nc]) continue;
            g_cost[nc] = cost, g_from[nc] = (short)c, g_score[nc] = cost + octile(nx, nz, gix, giz), g_state[nc] = 1;
            heap_push((short)nc);
        }
    }
    int end = g_state[goal] == 2 ? goal : best;
    // El camino de casillas, de la meta a la partida, y al derecho (en el arreglo de la cola, que ya no se usa).
    int len = 0;
    for (int c = end; c >= 0 && len < NAV_CELLS; c = g_from[c]) g_heap[len++] = (short)c;
    for (int i = 0; i < len / 2; i++) {
        short t = g_heap[i];
        g_heap[i] = g_heap[len - 1 - i], g_heap[len - 1 - i] = t;
    }
    // El ultimo punto: la meta misma si se llega a ella y no esta tapada; si no, el centro de su casilla.
    bool exact = end == goal && !g->blocked[goal];
    float ex = exact ? gx : cell_x(g, end % NAV_N), ez = exact ? gz : cell_z(g, end / NAV_N);
    // La cuerda: desde donde esta, hasta la casilla mas lejana del camino que se ve derecho; y de ahi, igual. Si salio
    // por una casilla libre de al lado, primero a ella.
    float cx = sx, cz = sz;
    int n = 0, i = 1; // la casilla 0 es la de partida
    if (moved) {
        cx = cell_x(g, six), cz = cell_z(g, siz);
        out[0] = cx, out[1] = cz, n = 1;
    }
    if (len <= 1) {
        if (n < max) out[2 * n] = ex, out[2 * n + 1] = ez, n++;
        return n;
    }
    while (i < len && n < max) {
        int far = i;
        for (int j = len - 1; j > i; j--) {
            float px = j == len - 1 ? ex : cell_x(g, g_heap[j] % NAV_N), pz = j == len - 1 ? ez : cell_z(g, g_heap[j] / NAV_N);
            if (nav_line(g, cx, cz, px, pz)) {
                far = j;
                break;
            }
        }
        cx = far == len - 1 ? ex : cell_x(g, g_heap[far] % NAV_N), cz = far == len - 1 ? ez : cell_z(g, g_heap[far] / NAV_N);
        out[2 * n] = cx, out[2 * n + 1] = cz, n++;
        i = far + 1;
    }
    return n;
}

// ---------------------------------------------------------------- esquivarse
#define NAV_DIRS 9 // la que quiere, y a cada lado: 25, 50, 75, 110 y 150 grados (derecha primero)
static const float NAV_TURN[NAV_DIRS] = { 0.0f, 0.436f, -0.436f, 0.873f, -0.873f, 1.309f, -1.309f, 1.92f, -1.92f };

// Cuando se toca con o yendo a (vx, vz), si el otro hace su mitad; horizon si no en ese tiempo. Ya metidos y
// acercandose, 0; alejandose, no cuenta.
static float hit_time(const NavAgent *me, const NavAgent *o, float vx, float vz, float horizon) {
    float rvx = 2.0f * vx - me->vx - o->vx, rvz = 2.0f * vz - me->vz - o->vz; // la velocidad de uno respecto del otro
    float px = o->x - me->x, pz = o->z - me->z, R = me->r + o->r;
    float c = px * px + pz * pz - R * R, b = px * rvx + pz * rvz, a = rvx * rvx + rvz * rvz;
    if (b <= 0.0f) return horizon; // se alejan (o van de costado)
    if (c < 0.0f) return 0.0f;     // ya se tocan y se acercan
    float disc = b * b - a * c;
    if (a < 1e-8f || disc < 0.0f) return horizon;
    float t = (b - sqrtf(disc)) / a;
    return t >= 0.0f && t < horizon ? t : horizon;
}

void nav_avoid(const NavAgent *me, float pvx, float pvz, float vmax, const NavAgent *others, int n, float horizon, float *vx,
               float *vz) {
    float pl = sqrtf(pvx * pvx + pvz * pvz);
    if (pl > vmax && pl > 0.0f) pvx *= vmax / pl, pvz *= vmax / pl, pl = vmax;
    *vx = pvx, *vz = pvz;
    // ¿Alguien al alcance en este tiempo?
    bool near = false;
    for (int j = 0; j < n && !near; j++) {
        float dx = others[j].x - me->x, dz = others[j].z - me->z, reach = me->r + others[j].r + horizon * (vmax +
                  sqrtf(others[j].vx * others[j].vx + others[j].vz * others[j].vz));
        near = dx * dx + dz * dz < reach * reach;
    }
    if (!near || horizon <= 0.0f) return;
    // Las que prueba: la que quiere, girada a cada lado, a toda y a media velocidad, y quedarse.
    float fx = pl > 1e-4f ? pvx / pl : 0.0f, fz = pl > 1e-4f ? pvz / pl : 0.0f, rx = -fz, rz = fx; // su frente y su derecha
    float speed = pl > 1e-4f ? pl : 0.0f, best = 1e30f;
    for (int s = 0; s < 3; s++) {
        float sp = s == 0 ? speed : s == 1 ? speed * 0.5f : 0.0f;
        for (int d = 0; d < (s == 2 ? 1 : NAV_DIRS); d++) {
            float c = cosf(NAV_TURN[d]), si = sinf(NAV_TURN[d]);
            float cx = (fx * c + rx * si) * sp, cz = (fz * c + rz * si) * sp;
            float t = horizon;
            for (int j = 0; j < n; j++) t = fminf(t, hit_time(me, &others[j], cx, cz, horizon));
            float ox = cx - pvx, oz = cz - pvz;
            float pen = 1.0f / fmaxf(t, 1e-3f) + sqrtf(ox * ox + oz * oz) + (NAV_TURN[d] < 0.0f ? 0.05f : 0.0f); // la izquierda, apenas peor
            if (pen < best) best = pen, *vx = cx, *vz = cz;
        }
    }
}