#include "nav_game.h"

#include <math.h>
#include <string.h>

#include "sim/nav.h"

#define NG_PATHS 64         // los caminos guardados: uno por quien camina
#define NG_AGENTS 128       // los que se esquivan en un cuadro
#define NG_NEAR_AGENTS 16   // los que mira cada uno al esquivar
#define NG_SHAPES 512       // los obstaculos de una grilla
#define NG_REPLAN 2.0f      // s: cada cuanto se pide de nuevo un camino
#define NG_GOAL_MOVED 1.5f  // m: si la meta se corrio mas, tambien
#define NG_LOOK 22.0f       // m: lo que se mira de la recta antes de armar la grilla
#define NG_HORIZON 1.5f     // s: lo que se mira adelante al esquivar
#define NG_NEXT 0.6f        // m: al llegar a un punto del camino, al siguiente
#define NG_LAST_STRAIGHT 4.0f // m: al final de un camino que no llego (la meta en algo: la yurta donde se esconde), derecho a ella

typedef struct {
    const void *who;
    float pts[2 * NAV_PATH];
    int n, idx;
    Vector3 goal;
    float made;    // cuando se pidio
    unsigned used; // el cuadro en que se uso
} NgPath;

typedef struct {
    const void *who;
    NavAgent a;
} NgAgent;

static const Terrain *g_t;
static const Camp *g_camp;
static const Props *g_props;
static float g_now;
static unsigned g_frame;
static int g_budget, g_planned, g_straight;
static NgPath g_paths[NG_PATHS];
static NgAgent g_agents[2][NG_AGENTS]; // los de este cuadro (g_cur) y los del anterior
static int g_nagents[2], g_cur;
static NavGrid g_grid;
static SweepShape g_shapes[NG_SHAPES];

void ng_frame(const Terrain *t, const Camp *camp, const Props *props, float now) {
    g_t = t, g_camp = camp, g_props = props, g_now = now;
    g_frame++;
    g_budget = NG_PLANS;
    g_cur = 1 - g_cur;
    g_nagents[g_cur] = 0;
}

void ng_stats(int *planned, int *straight) {
    if (planned) *planned = g_planned;
    if (straight) *straight = g_straight;
}

void ng_agent(const void *who, Vector3 pos, float vx, float vz, float radius) {
    if (g_nagents[g_cur] >= NG_AGENTS) return;
    g_agents[g_cur][g_nagents[g_cur]++] = (NgAgent){ who, { pos.x, pos.z, vx, vz, radius } };
}

// Lo que no se atraviesa alrededor de (x, z) a range, como en las colisiones del jugador (collide_player, src/main.c):
// los troncos, las rocas que no se trepan y el decorado; del campamento inicial, sus arboles, sus yurtas y la fogata; y
// lo puesto que se alza (sin las estructuras ni las matas: a las primeras se llega, las otras se atraviesan).
static int gather(float x, float z, float y, float range) {
    int n = g_t ? terrain_obstacles(g_t, x, z, y, range, 0.5f, g_shapes, NG_SHAPES) : 0;
    if (g_camp) {
        for (int i = 0; i < g_camp->tree_count && n < NG_SHAPES; i++) {
            float r = 0.3f + 0.05f * g_camp->tree_h[i];
            if (fabsf(g_camp->trees[i].x - x) < range + r && fabsf(g_camp->trees[i].z - z) < range + r)
                g_shapes[n++] = (SweepShape){ SWEEP_CIRCLE, g_camp->trees[i].x, g_camp->trees[i].z, 1.0f, 0.0f, 0.0f, 0.0f, r };
        }
        for (int i = 0; i < g_camp->yurt_count && n < NG_SHAPES; i++)
            if (fabsf(g_camp->yurts[i].x - x) < range + 2.25f && fabsf(g_camp->yurts[i].z - z) < range + 2.25f)
                g_shapes[n++] = (SweepShape){ SWEEP_CIRCLE, g_camp->yurts[i].x, g_camp->yurts[i].z, 1.0f, 0.0f, 0.0f, 0.0f, 2.25f };
        if (n < NG_SHAPES && fabsf(g_camp->fire.x - x) < range + 0.5f && fabsf(g_camp->fire.z - z) < range + 0.5f)
            g_shapes[n++] = (SweepShape){ SWEEP_CIRCLE, g_camp->fire.x, g_camp->fire.z, 1.0f, 0.0f, 0.0f, 0.0f, 0.5f };
    }
    for (int i = 0; g_props && i < g_props->count && n < NG_SHAPES; i++) {
        const Prop *pr = &g_props->items[i];
        float far = range + 0.5f * (pr->item->l + pr->item->w);
        if (pr->flying || pr->item->h < 0.5f || !strncmp(pr->item->id, "estructura.", 11) ||
            !strncmp(pr->item->id, "mapa.vegetacion.", 16) || fabsf(pr->pos.x - x) > far || fabsf(pr->pos.z - z) > far)
            continue;
        g_shapes[n++] = (SweepShape){ SWEEP_BOX, pr->pos.x, pr->pos.z, cosf(pr->yaw), -sinf(pr->yaw), pr->item->l * 0.5f, pr->item->w * 0.5f, 0.0f };
    }
    return n;
}

// El camino guardado de who, o uno libre (el que hace mas que no se usa, nunca uno de este cuadro).
static NgPath *path_for(const void *who) {
    int free_i = -1, oldest = -1;
    for (int i = 0; i < NG_PATHS; i++) {
        if (g_paths[i].who == who) return &g_paths[i];
        if (!g_paths[i].who) {
            if (free_i < 0) free_i = i;
        } else if (g_paths[i].used != g_frame && (oldest < 0 || g_paths[i].used < g_paths[oldest].used)) {
            oldest = i;
        }
    }
    int k = free_i >= 0 ? free_i : oldest;
    if (k < 0) return NULL;
    NgPath *p = &g_paths[k];
    memset(p, 0, sizeof *p);
    p->who = who, p->made = -1e9f;
    return p;
}

// Pide el camino de from a goal: si la recta (hasta NG_LOOK m) esta libre, la meta y nada mas; si no, con la grilla
// alrededor, si queda presupuesto en este cuadro (si no, lo intenta en el que viene y va derecho mientras tanto).
static void plan(NgPath *p, Vector3 from, Vector3 goal, float radius, float d) {
    p->goal = goal, p->idx = 0, p->n = 0;
    float k = d > NG_LOOK ? NG_LOOK / d : 1.0f;
    float ex = from.x + (goal.x - from.x) * k, ez = from.z + (goal.z - from.z) * k, half = d * k * 0.5f;
    int n = gather((from.x + ex) * 0.5f, (from.z + ez) * 0.5f, from.y, half + radius + 1.0f);
    bool hit = false;
    for (int i = 0; i < n && !hit; i++) {
        float t, nx, nz;
        hit = sweep_cast(&g_shapes[i], from.x, from.z, ex - from.x, ez - from.z, radius, &t, &nx, &nz);
    }
    if (!hit) {
        p->pts[0] = goal.x, p->pts[1] = goal.z, p->n = 1, p->made = g_now;
        g_straight++;
        return;
    }
    if (g_budget <= 0) { // en el cuadro que viene
        p->made = g_now - NG_REPLAN;
        return;
    }
    g_budget--, g_planned++;
    float cx = d > 20.0f ? from.x + (goal.x - from.x) / d * 20.0f : (from.x + goal.x) * 0.5f;
    float cz = d > 20.0f ? from.z + (goal.z - from.z) / d * 20.0f : (from.z + goal.z) * 0.5f;
    nav_clear(&g_grid, cx, cz);
    n = gather(cx, cz, from.y, (float)NAV_N * NAV_CELL * 0.71f);
    nav_block_shapes(&g_grid, g_shapes, n, radius);
    p->n = nav_find(&g_grid, from.x, from.z, goal.x, goal.z, p->pts, NAV_PATH);
    p->made = g_now;
}

// El punto hacia donde va who: el de su camino (pedido de nuevo si hace falta), o la meta.
static Vector3 toward(const void *who, Vector3 from, Vector3 goal, float radius, float d) {
    NgPath *p = path_for(who);
    if (!p) return goal;
    p->used = g_frame;
    bool moved = fabsf(p->goal.x - goal.x) + fabsf(p->goal.z - goal.z) > NG_GOAL_MOVED;
    bool done = p->n > 0 && p->idx >= p->n;
    if (done && !moved && d < NG_LAST_STRAIGHT) return goal; // la meta cae en algo: el ultimo tramo, derecho
    if (p->n == 0 || moved || done || g_now - p->made > NG_REPLAN) plan(p, from, goal, radius, d);
    while (p->idx < p->n) { // los puntos a los que ya llego
        float px = p->pts[2 * p->idx] - from.x, pz = p->pts[2 * p->idx + 1] - from.z;
        if (p->idx == p->n - 1 || px * px + pz * pz > NG_NEXT * NG_NEXT) break;
        p->idx++;
    }
    if (p->idx >= p->n) return goal;
    return (Vector3){ p->pts[2 * p->idx], from.y, p->pts[2 * p->idx + 1] };
}

void ng_step(const void *who, Vector3 *pos, Vector3 goal, float radius, float speed, float dt, const void *ignore) {
    if (g_t) terrain_bridge_waypoint(g_t, *pos, goal, &goal); // un rio con su puente largo: por el puente
    float dx = goal.x - pos->x, dz = goal.z - pos->z, d = sqrtf(dx * dx + dz * dz);
    if (d < 1e-3f || speed <= 0.0f || dt <= 0.0f) {
        ng_agent(who, *pos, 0.0f, 0.0f, radius);
        return;
    }
    Vector3 aim = g_t ? toward(who, *pos, goal, radius, d) : goal;
    float ax = aim.x - pos->x, az = aim.z - pos->z, ad = sqrtf(ax * ax + az * az);
    float want = fminf(speed, d / dt); // sin pasarse de la meta
    float pvx = ad > 1e-4f ? ax / ad * want : 0.0f, pvz = ad > 1e-4f ? az / ad * want : 0.0f, vx = pvx, vz = pvz;
    // Esquivarse: los que se movieron en el cuadro anterior, cerca (salvo el mismo y a quien va a pelear).
    NavAgent me = { pos->x, pos->z, pvx, pvz, radius }, near[NG_NEAR_AGENTS];
    int nn = 0, prev = 1 - g_cur;
    for (int i = 0; i < g_nagents[prev]; i++) {
        const NgAgent *o = &g_agents[prev][i];
        if (o->who == who) {
            me.vx = o->a.vx, me.vz = o->a.vz;
            continue;
        }
        float ox = o->a.x - pos->x, oz = o->a.z - pos->z;
        if (o->who != ignore && ox * ox + oz * oz < 36.0f && nn < NG_NEAR_AGENTS) near[nn++] = o->a;
    }
    if (nn) nav_avoid(&me, pvx, pvz, speed, near, nn, NG_HORIZON, &vx, &vz);
    pos->x += vx * dt, pos->z += vz * dt;
    ng_agent(who, *pos, vx, vz, radius);
}