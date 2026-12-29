#include "game/city_game.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "game/camp_game.h"
#include "game/fauna_game.h"
#include "game/inventory_game.h"
#include "platform.h"
#include "raymath.h"
#include "rlgl.h"
#include "sim/clock.h"
#include "sim/flora.h"
#include "sim/lang.h"
#include "sim/trade.h"
#include "ui/theme.h"
#include "world/body_draw.h"
#include "world/hearth.h"
#include "world/shapes.h"
#include "world/voxstruct.h"

#define CITY_DRAW 280.0f  // m: los asentamientos se dibujan hasta aca
#define FIELD_DRAW 200.0f // los campos y los corrales
#define FOLK_DRAW 120.0f  // la gente
#define SIEGE_CAMP_R 220.0f     // m: un campamento de la tribu asi de cerca de una ciudad en guerra la cerca
#define EXPEDITION_NEAR 150.0f  // m: con el jugador asi de cerca del campamento, la expedicion llega a la vista
#define SALLY_NEAR 45.0f        // m de la muralla (o del centro de la aldea): sale la guarnicion
#define SALLY_COOLDOWN 60.0f    // s entre una salida y otra
#define GATE_BURN_SECONDS 20.0f // lo que tarda en quemarse una puerta
#define CITY_FIRES 8            // techos ardiendo a la vez (flechas encendidas que caen adentro)

static float dist_xz(float ax, float az, float bx, float bz) { return sqrtf((ax - bx) * (ax - bx) + (az - bz) * (az - bz)); }

// ------------------------------------------------------------------ la economia
// Las ciudades que todavia no se armaron (partida nueva, o de antes de la v0.9.0).
static void ensure(GameActions *ga, const World *w) {
    for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX; i++)
        if (ga->cities[i].people <= 0.0f)
            city_start(&ga->cities[i], w->settlements[i].kind, w->settlements[i].region, w->seed ^ (uint32_t)(i + 1) * 7919u);
}

// ------------------------------------------------------------------ el trazado
static CityLot g_lots[SETTLEMENTS_MAX][CITY_LOTS_MAX];
static int g_nlots[SETTLEMENTS_MAX], g_key[SETTLEMENTS_MAX]; // g_key: de que gente es el trazado + 1 (0: sin hacer)
static int g_look_key[SETTLEMENTS_MAX]; // con que trazado se midio lo que va en cada lote (lot_looks; 0: sin medir)
static const World *g_world;
static uint32_t g_seed; // world_for_seed reusa sus huecos: el mismo puntero puede ser otro mundo

const CityLot *ct_lots(const GameActions *ga, const Terrain *t, int idx, int *n) {
    const World *w = t ? t->world : NULL;
    *n = 0;
    if (!w || idx < 0 || idx >= w->settlement_count || idx >= SETTLEMENTS_MAX) return g_lots[0];
    if (w != g_world || w->seed != g_seed)
        memset(g_key, 0, sizeof(g_key)), memset(g_look_key, 0, sizeof(g_look_key)), g_world = w, g_seed = w->seed;
    const City *c = &ga->cities[idx];
    int key = 1 + (int)(c->people / 25.0f) * 8 + (c->mercs + 11) / 12; // se rehace cuando cambia la gente
    if (g_key[idx] != key) g_nlots[idx] = city_layout(w, idx, c, g_lots[idx], CITY_LOTS_MAX), g_key[idx] = key;
    *n = g_nlots[idx];
    return g_lots[idx];
}

int ct_field_clearings(const GameActions *ga, const Terrain *t, Vector3 at, float reach, VegClearing *out, int max) {
    const World *w = t ? t->world : NULL;
    int n = 0;
    for (int i = 0; w && i < w->settlement_count && i < SETTLEMENTS_MAX && n < max; i++) {
        const Settlement *s = &w->settlements[i];
        if (dist_xz(s->x, s->z, at.x, at.z) > reach + CITY_FIELDS_R1 + 12.0f) continue;
        int nl;
        const CityLot *lots = ct_lots(ga, t, i, &nl);
        for (int k = 0; k < nl && n < max; k++) {
            const CityLot *l = &lots[k];
            if (l->kind != LOT_FIELD) continue;
            float hl = l->l * 0.5f + 0.2f, hw = l->w * 0.5f + 0.2f, r = sqrtf(hl * hl + hw * hw);
            if (dist_xz(l->x, l->z, at.x, at.z) > reach + r) continue;
            out[n++] = (VegClearing){ l->x, l->z, r, l->yaw, hl, hw };
        }
    }
    return n;
}

int ct_field_at(const GameActions *ga, const Terrain *t, float x, float z, int *field) {
    const World *w = t ? t->world : NULL;
    for (int i = 0; w && i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
        if (dist_xz(w->settlements[i].x, w->settlements[i].z, x, z) > CITY_FIELDS_R1 + 12.0f) continue;
        int n;
        const CityLot *lots = ct_lots(ga, t, i, &n);
        int k = city_lot_at(lots, n, LOT_FIELD, x, z, 1.0f);
        if (k < 0) continue;
        if (field) {
            *field = 0;
            for (int j = 0; j < k; j++) *field += lots[j].kind == LOT_FIELD;
        }
        return i;
    }
    return -1;
}

// La muralla de piezas del asentamiento idx (src/sim/murallas.h), o NULL.
static const Muralla *muralla_de(const Terrain *t, int idx) {
    return t && idx >= 0 && idx < SETTLEMENTS_MAX && idx < t->world->settlement_count && t->muralla_de[idx] >= 0 ? &t->muralla[t->muralla_de[idx]] : NULL;
}

// La linea de la muralla de la capital idx (src/sim/army.h: la de su cultura, city_line_plan), la de su muralla de
// piezas; sin ella, el anillo de antes.
static const CityLine *linea_de(const Terrain *t, int idx) {
    const Muralla *m = muralla_de(t, idx);
    return m ? &m->linea : city_line_ring();
}

// Un punto delante de la puerta g de la capital s (de su linea l): a out m de ella, afuera (positivo), y along m a lo
// largo.
static Vector3 gate_spot(const Terrain *t, const Settlement *s, const CityLine *l, int g, float out, float along) {
    float mx, mz, ox, oz;
    city_line_gate_mid(l, g, &mx, &mz, &ox, &oz);
    float x = s->x + mx + ox * out - oz * along, z = s->z + mz + oz * out + ox * along;
    return (Vector3){ x, terrain_height(t, x, z), z };
}

// A cuanto de la linea se para la gente delante de la puerta de la capital s (out, la de siempre): delante de la torre
// de la puerta de los fiordos, que sale mas que un porton, a 1,2 m de su frente.
static float gate_front(const Settlement *s, float out) {
    MurallaModulo p = muralla_puerta((Region)s->region);
    return p == MURO_TORRE_PUERTA ? fmaxf(out, muralla_forma(p)->x1 + 1.2f) : out;
}

// La puerta de su muralla mas cercana a (x, z), 3 m afuera (o delante de la torre de la puerta).
Vector3 ct_gate_toward(const Terrain *t, int idx, float x, float z) {
    const Settlement *s = &t->world->settlements[idx];
    Vector3 out = { s->x, terrain_height(t, s->x, s->z), s->z };
    if (s->kind != SETTLE_CAPITAL) return out;
    const CityLine *l = linea_de(t, idx);
    float best = 1e30f;
    for (int k = 0; k < l->gates; k++) {
        Vector3 g = gate_spot(t, s, l, k, gate_front(s, 3.0f), 0.0f);
        float d = dist_xz(g.x, g.z, x, z);
        if (d < best) best = d, out = g;
    }
    return out;
}

// ------------------------------------------------------------------ la guerra
// La capital del kanato (la de la estepa), o -1.
static int khanate_idx(const World *w) {
    for (int i = 0; w && i < w->settlement_count && i < SETTLEMENTS_MAX; i++)
        if (w->settlements[i].kind == SETTLE_CAPITAL && w->settlements[i].region == REGION_STEPPE) return i;
    return -1;
}

static bool khanate_fallen(const GameActions *ga, const World *w) {
    int k = khanate_idx(w);
    return k >= 0 && ga->cities[k].taken;
}

// ¿Cuenta la relacion con el reino al que se rinde tributo? En la estepa, mientras el kanato no caiga.
static bool overlord_of(const GameActions *ga, const World *w, const Troop *troop, int idx) {
    return troop && troop->overlord && w->settlements[idx].region == REGION_STEPPE && !khanate_fallen(ga, w);
}

static bool at_war(const GameActions *ga, const World *w, const Troop *troop, int idx) {
    if (!w || idx < 0 || idx >= w->settlement_count || idx >= SETTLEMENTS_MAX) return false;
    bool ov = overlord_of(ga, w, troop, idx);
    return city_at_war(&ga->cities[idx], ov, ov ? troop->overlord->relation : 0.0f);
}

bool ct_at_war(const GameActions *ga, const Terrain *t, const Troop *troop, int idx) { return t && at_war(ga, t->world, troop, idx); }

bool ct_khanate_fallen(const GameActions *ga, const Terrain *t) { return t && khanate_fallen(ga, t->world); }

// Un punto de la muralla de la capital s (de su linea l): en el angulo ang, a out m de ella (afuera, positivo).
static Vector3 wall_point(const Terrain *t, const Settlement *s, const CityLine *l, float ang, float out) {
    float r = city_line_dist(l, ang) + out, x = s->x + cosf(ang) * r, z = s->z + sinf(ang) * r;
    return (Vector3){ x, terrain_height(t, x, z), z };
}

// Un punto del tramo seg de la linea l de la capital s: frente a su medio, a out m de el (afuera, positivo).
static Vector3 seg_point(const Terrain *t, const Settlement *s, const CityLine *l, int seg, float out) {
    float mx, mz, ox, oz;
    city_line_seg_mid(l, seg, &mx, &mz, &ox, &oz);
    float x = s->x + mx + ox * out, z = s->z + mz + oz * out;
    return (Vector3){ x, terrain_height(t, x, z), z };
}

// Cuanto sale hacia afuera de su linea el muro de la region: donde se apoyan las escalas.
static float wall_out(Region r) {
    const MurallaForma *f = muralla_forma(muralla_muro(r));
    return f->x1 - f->linea;
}

// Junto a la puerta (abajo) o a la trampilla (arriba) de una torre de una muralla (de una capital o de un fuerte): la
// muralla (en Terrain.muralla), la torre y si esta abajo.
static int tower_spot(const Terrain *t, const Player *p, int *wall, bool *bajo) {
    for (int i = 0; t && i < t->murallas; i++) {
        const Muralla *m = &t->muralla[i];
        if (dist_xz(p->pos.x, p->pos.z, m->x, m->z) > m->r) continue;
        int k = muralla_torre_cerca(m, p->pos.x, p->pos.z, p->pos.y, 1.6f, bajo);
        if (k >= 0) return *wall = i, k;
    }
    return -1;
}

// ------------------------------------------------------------------ el asedio
static float g_sally_cd[SETTLEMENTS_MAX];             // s hasta que la guarnicion pueda salir de nuevo
static float g_gate_fire[SETTLEMENTS_MAX][CITY_GATES]; // s que le quedan ardiendo a cada puerta (0: no arde)
typedef struct {
    Vector3 at;
    float t; // s que le quedan
} CityFire;
static CityFire g_fires[CITY_FIRES]; // techos que arden (flechas encendidas que cayeron adentro)
static Vector3 g_last;               // donde estaba el jugador el cuadro anterior (la muralla corta el paso)
static bool g_last_ok;
static char g_hint[96];

Vector3 ct_route(const GameActions *ga, const Terrain *t, Vector3 from, Vector3 to) {
    const World *w = t ? t->world : NULL;
    (void)ga;
    for (int i = 0; w && i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
        const Settlement *s = &w->settlements[i];
        const CityLine *l = linea_de(t, i);
        if (s->kind != SETTLE_CAPITAL || dist_xz(from.x, from.z, s->x, s->z) > l->reach + 28.0f) continue;
        float wx, wz;
        if (city_line_route(l, from.x - s->x, from.z - s->z, to.x - s->x, to.z - s->z, &wx, &wz)) return (Vector3){ s->x + wx, to.y, s->z + wz };
    }
    return to;
}

bool ct_shot_wall(const GameActions *ga, const Terrain *t, Vector3 from, Vector3 to, bool burning, Vector3 *at) {
    const World *w = t ? t->world : NULL;
    const Troop *troop = ga->troop_ref;
    for (int i = 0; w && i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
        const Settlement *s = &w->settlements[i];
        const CityLine *l = linea_de(t, i);
        if (s->kind != SETTLE_CAPITAL || dist_xz(to.x, to.z, s->x, s->z) > l->reach + 8.0f) continue;
        float x0 = from.x - s->x, z0 = from.z - s->z, x1 = to.x - s->x, z1 = to.z - s->z;
        WallHit wh;
        bool war = at_war(ga, w, troop, i);
        if (!city_line_hit(l, &ga->cities[i], war, x0, z0, x1, z1, &wh)) continue; // la muralla o un antemuro
        int gate = wh.gate;
        Vector3 hit = Vector3Lerp(from, to, wh.t);
        if (hit.y > terrain_height(t, hit.x, hit.z) + CITY_WALL_HEIGHT) continue; // por encima de la muralla
        *at = hit;
        // Encendida en una puerta cerrada: la puerta arde.
        float mx = 0.0f, mz = 0.0f, ox = 1.0f, oz = 0.0f;
        if (gate >= 0) city_line_gate_mid(l, gate, &mx, &mz, &ox, &oz);
        float side = -(hit.x - s->x - mx) * oz + (hit.z - s->z - mz) * ox; // a lo largo, desde el medio de la puerta
        if (burning && war && gate >= 0 && fabsf(side) <= CITY_GATE_HALF && g_gate_fire[i][gate] <= 0.0f && !ga->raining)
            g_gate_fire[i][gate] = GATE_BURN_SECONDS, g_sally_cd[i] = 0.0f;
        return true;
    }
    return false;
}

bool ct_wall_ahead(const GameActions *ga, const Terrain *t, const Player *p, Vector3 *top, Vector3 *over, Vector3 *to) {
    const World *w = t ? t->world : NULL;
    for (int i = 0; w && i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
        const Settlement *s = &w->settlements[i];
        const CityLine *l = linea_de(t, i);
        if (s->kind != SETTLE_CAPITAL || dist_xz(p->pos.x, p->pos.z, s->x, s->z) > l->reach) continue;
        float rx = p->pos.x - s->x, rz = p->pos.z - s->z, r = sqrtf(rx * rx + rz * rz), ang = atan2f(rz, rx), wd = city_line_dist(l, ang);
        if (r < 1.0f || fabsf(r - wd) > 3.5f) continue;
        float ux = rx / r, uz = rz / r, side = r > wd ? 1.0f : -1.0f; // side: de que lado esta (afuera, +)
        if (-(sinf(p->yaw) * ux + cosf(p->yaw) * uz) * side < 0.5f) continue; // tiene que mirar a la muralla
        // ¿Hay muralla (o una puerta cerrada) delante? Por una puerta abierta se pasa caminando.
        bool war = at_war(ga, w, ga->troop_ref, i);
        if (!city_line_blocks(l, &ga->cities[i], war, ux * (wd + side), uz * (wd + side), ux * (wd - side), uz * (wd - side), NULL)) continue;
        Vector3 near_p = wall_point(t, s, l, ang, 0.6f * side), far_p = wall_point(t, s, l, ang, -0.6f * side), land = wall_point(t, s, l, ang, -1.8f * side);
        float h = fmaxf(near_p.y, far_p.y) + CITY_WALL_HEIGHT;
        *top = (Vector3){ near_p.x, h, near_p.z };
        *over = (Vector3){ far_p.x, h, far_p.z };
        *to = land;
        return true;
    }
    return false;
}

// Junto a la muralla de una capital: subir por una escala apoyada (de cualquier lado), apoyar la tuya
// en un tramo de muro (en guerra, desde afuera) o prender una puerta cerrada con la antorcha.
typedef enum { SPOT_NONE, SPOT_LADDER, SPOT_PLANT, SPOT_TORCH } SiegeSpot;

static SiegeSpot siege_spot(GameActions *ga, const Props *props, const Terrain *t, const Player *p, int *city, int *which) {
    const World *w = t ? t->world : NULL;
    for (int i = 0; w && i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
        const Settlement *s = &w->settlements[i];
        const CityLine *l = linea_de(t, i);
        if (s->kind != SETTLE_CAPITAL || dist_xz(p->pos.x, p->pos.z, s->x, s->z) > l->reach) continue;
        const City *c = &ga->cities[i];
        *city = i;
        for (int k = 0; k < l->n; k++) { // una escala apoyada: por afuera o por adentro
            if (!((c->ladders >> k) & 1)) continue;
            Vector3 o = seg_point(t, s, l, k, 1.4f), n = seg_point(t, s, l, k, -1.6f);
            if (dist_xz(p->pos.x, p->pos.z, o.x, o.z) < 2.2f || dist_xz(p->pos.x, p->pos.z, n.x, n.z) < 2.2f) return *which = k, SPOT_LADDER;
        }
        if (!at_war(ga, w, ga->troop_ref, i)) continue;
        float rx = p->pos.x - s->x, rz = p->pos.z - s->z, r = sqrtf(rx * rx + rz * rz), ang = atan2f(rz, rx), wd = city_line_dist(l, ang);
        if (ga->torch_lit)
            for (int g = 0; g < l->gates; g++) {
                if (city_gate_open(c, g, true) || g_gate_fire[i][g] > 0.0f) continue;
                Vector3 o = gate_spot(t, s, l, g, 1.0f, 0.0f), n = gate_spot(t, s, l, g, -1.0f, 0.0f);
                if (dist_xz(p->pos.x, p->pos.z, o.x, o.z) < 3.5f || dist_xz(p->pos.x, p->pos.z, n.x, n.z) < 3.5f) return *which = g, SPOT_TORCH;
            }
        int seg = city_line_segment(l, ang);
        if (r > wd && r - wd < 3.0f && city_line_gate(l, seg) < 0 && !((c->ladders >> seg) & 1) && ig_carried_count(ga, props, p, LADDER_ID) > 0)
            return *which = seg, SPOT_PLANT;
    }
    return SPOT_NONE;
}

bool ct_try_interact(GameActions *ga, const Props *props, const Terrain *t, Player *p, char *log, size_t len) {
    int i = -1, k = -1;
    bool bajo = false;
    if ((k = tower_spot(t, p, &i, &bajo)) >= 0) { // una torre: su puerta sube a la terraza; su trampilla baja
        if (bajo && ga->mounted >= 0) {
            snprintf(log, len, "%s", T("Desmonta antes de subir a la torre (R)."));
            return true;
        }
        float to[3];
        if (bajo) muralla_torre_tope(&t->muralla[i], k, to);
        else muralla_torre_puerta(&t->muralla[i], k, to);
        p->pos = (Vector3){ to[0], to[1], to[2] }, p->vy = 0.0f, p->grounded = true;
        g_last_ok = false;
        snprintf(log, len, "%s", bajo ? T("Subes a lo alto de la torre.") : T("Bajas de la torre por la trampilla."));
        return true;
    }
    SiegeSpot spot = siege_spot(ga, props, t, p, &i, &k);
    if (spot == SPOT_NONE) return false;
    const Settlement *s = &t->world->settlements[i];
    City *c = &ga->cities[i];
    if (spot == SPOT_LADDER) {
        if (ga->mounted >= 0) {
            snprintf(log, len, "%s", T("Desmonta antes de subir por la escala (R)."));
            return true;
        }
        const CityLine *l = linea_de(t, i);
        float mx, mz, ox, oz;
        city_line_seg_mid(l, k, &mx, &mz, &ox, &oz);
        float side = (p->pos.x - s->x - mx) * ox + (p->pos.z - s->z - mz) * oz > 0.0f ? 1.0f : -1.0f; // de que lado del tramo
        Vector3 near_p = seg_point(t, s, l, k, 0.6f * side), far_p = seg_point(t, s, l, k, -0.6f * side), land = seg_point(t, s, l, k, -1.8f * side);
        float h = fmaxf(near_p.y, far_p.y) + CITY_WALL_HEIGHT;
        p->yaw = atan2f(far_p.x - p->pos.x, far_p.z - p->pos.z);
        ga_climb(ga, p, (Vector3){ near_p.x, h, near_p.z }, (Vector3){ far_p.x, h, far_p.z }, land);
        snprintf(log, len, side > 0.0f ? T("Subes por la escala a la muralla de %s.") : T("Pasas la muralla de %s y bajas por la escala."), s->name);
    } else if (spot == SPOT_PLANT) {
        if (ig_take_carried(ga, props, p, LADDER_ID, 1) <= 0) return false;
        c->ladders |= 1 << k;
        snprintf(log, len, T("Apoyas la escala en la muralla de %s: F para subir."), s->name);
    } else {
        g_gate_fire[i][k] = GATE_BURN_SECONDS;
        g_sally_cd[i] = 0.0f; // la guarnicion sale a apagarla
        snprintf(log, len, T("Prendes fuego a la puerta de %s con la antorcha: arde."), s->name);
    }
    return true;
}

const char *ct_hint(void) { return g_hint; }

void ct_draw_hud(int w, int h) {
    if (g_hint[0]) ui_text_centered(g_hint, w / 2, h - 96, 10, UI_GOLD);
}

bool ct_workshop_at(const GameActions *ga, const Terrain *t, float x, float z) {
    const World *w = t ? t->world : NULL;
    for (int i = 0; w && i < w->settlement_count && i < SETTLEMENTS_MAX; i++)
        if (w->settlements[i].kind == SETTLE_CAPITAL && ga->cities[i].taken && city_line_inside(linea_de(t, i), x - w->settlements[i].x, z - w->settlements[i].z))
            return true;
    return false;
}

int ct_gate_near(const GameActions *ga, const Terrain *t, const Troop *troop, float x, float z, float r, int *city) {
    const World *w = t ? t->world : NULL;
    for (int i = 0; w && i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
        const Settlement *s = &w->settlements[i];
        const CityLine *l = linea_de(t, i);
        if (s->kind != SETTLE_CAPITAL || dist_xz(x, z, s->x, s->z) > l->reach + r || !at_war(ga, w, troop, i)) continue;
        for (int g = 0; g < l->gates; g++) {
            Vector3 o = gate_spot(t, s, l, g, 0.0f, 0.0f);
            if (!city_gate_open(&ga->cities[i], g, true) && dist_xz(x, z, o.x, o.z) < r) return *city = i, g;
        }
    }
    return -1;
}

static void clear_expedition(GameActions *ga);

void ct_demand_surrender(GameActions *ga, Combat *cb, const Terrain *t, Troop *troop, int idx, int day, char *log, size_t len) {
    const World *w = t ? t->world : NULL;
    if (!w || idx < 0 || idx >= w->settlement_count || idx >= SETTLEMENTS_MAX) return;
    const Settlement *s = &w->settlements[idx];
    City *c = &ga->cities[idx];
    if (!at_war(ga, w, troop, idx)) {
        snprintf(log, len, T("%s no está en guerra contigo."), s->name);
        return;
    }
    if (!city_surrenders(c, s->kind)) {
        snprintf(log, len, T("%s no se rinde: le quedan %d soldados (se rinde con %d), grano para %d días y el descontento es del %d %%."), s->name,
                 c->soldiers + c->mercs, city_garrison_floor(c, s->kind), c->people > 0.0f ? (int)(c->grain / c->people) : 0, (int)(c->unrest * 100.0f));
        return;
    }
    bool khanate = idx == khanate_idx(w), capital = s->kind == SETTLE_CAPITAL;
    city_take(c, day);
    c->gates_burnt = 0, c->ladders = 0;
    for (int g = 0; g < CITY_GATES; g++) g_gate_fire[idx][g] = 0.0f;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) // los suyos dejan las armas y se van (tambien su expedicion de castigo)
        if (cb->enemies[i].used && cb->enemies[i].city == idx + 1 && cb->enemies[i].state != EN_DEAD) cb->enemies[i].used = false;
    if (ga->expedition_city == idx + 1) clear_expedition(ga);
    if (khanate) snprintf(log, len, T("¡%s se rinde! El kanato cae: ya no le debes tributo. Su fundición es tu taller y te pagará tributo cada estación."), s->name);
    else if (capital) snprintf(log, len, T("¡%s se rinde y abre sus puertas! Su fundición es tu taller y te pagará tributo cada estación."), s->name);
    else snprintf(log, len, T("¡%s se rinde! Te pagará tributo cada estación."), s->name);
}

// ------------------------------------------------------------------ las expediciones de castigo
// El campamento contra el que marcha: el que tiene cerca el jugador; si no, el mas cercano a la ciudad.
static int target_camp(const GameActions *ga, const Settlement *s) {
    int best = -1;
    float bd = 1e30f;
    for (int k = 0; k < CAMPS_MAX; k++) {
        const CampSite *c = &ga->camps[k];
        if (!c->used || c->migrating) continue;
        if (dist_xz(c->x, c->z, ga->player_pos.x, ga->player_pos.z) < EXPEDITION_NEAR) return k;
        float d = dist_xz(c->x, c->z, s->x, s->z);
        if (d < bd) bd = d, best = k;
    }
    return best;
}

// Los que defienden: los guardias y soldados de la tribu que estan (no de viaje).
static int camp_defenders(const GameActions *ga, const Troop *troop) {
    int n = 0;
    for (int i = 0; troop && i < troop->count; i++) {
        const Member *m = &troop->members[i];
        n += m->status == STATUS_ACTIVE && (m->role == ROLE_GUARD || m->role == ROLE_SOLDIER) && !ga_away(ga, m);
    }
    return n;
}

// La expedicion saquea el campamento: se lleva parte de la comida, el grano y la plata del acopio
// (menos con defensores, que se cobran a algunos) y el enojo se calma.
static void sack(GameActions *ga, const World *w, Troop *troop, int city, int camp, int men, char *log, size_t len) {
    CampSite *cs = &ga->camps[camp];
    City *c = &ga->cities[city];
    const Settlement *s = &w->settlements[city];
    int defenders = camp_defenders(ga, troop);
    int taken = stock_plunder(&cs->stock, punitive_share(men, defenders));
    city_lose_soldiers(c, defenders / 3 < men ? defenders / 3 : men);
    c->grudge = fmaxf(0.0f, c->grudge - 40.0f);
    if (overlord_of(ga, w, troop, city)) troop->overlord->relation = fminf(100.0f, troop->overlord->relation + PUNITIVE_APPEASE);
    char msg[240];
    snprintf(msg, sizeof(msg), T("La expedición de castigo de %s saqueó %s: se llevó %d de comida, grano y plata del acopio."), s->name, cs->name, taken);
    snprintf(log, len, "%s", msg);
    cg_news(ga, camp, msg);
}

static void clear_expedition(GameActions *ga) {
    ga->expedition_city = ga->expedition_camp = ga->expedition_lost = 0;
    ga->expedition_out = ga->expedition_sacked = false;
    memset(&ga->expedition_army, 0, sizeof(ga->expedition_army));
}

// Al empezar el dia: de la capital del kanato (con la relacion por el suelo) o de una ciudad con
// mucho rencor sale una expedicion, si su tesoro la paga. Con el jugador cerca del campamento llega a
// la vista (ct_update la saca al mundo); si no, lo saquea y lo cuenta el guardian.
static void punitive(GameActions *ga, const World *w, Troop *troop, int day, char *log, size_t len) {
    if (ga->expedition_city) return; // ya hay una en marcha
    for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
        const Settlement *s = &w->settlements[i];
        City *c = &ga->cities[i];
        bool ov = overlord_of(ga, w, troop, i) && s->kind == SETTLE_CAPITAL;
        if (c->people <= 0.0f || c->taken || !punitive_due(ov, ov ? troop->overlord->relation : 0.0f, c->grudge, day, c->expedition)) continue;
        c->expedition = day; // aunque no le alcance: lo vuelve a intentar la estacion que viene
        ArmyComp a;
        int camp = target_camp(ga, s);
        if (camp < 0 || army_compose(c, s->kind, PUNITIVE_MAX_UNITS, true, &a) <= 0) continue;
        c->silver = fmaxf(0.0f, c->silver - army_cost(&a));
        const CampSite *cs = &ga->camps[camp];
        if (dist_xz(cs->x, cs->z, ga->player_pos.x, ga->player_pos.z) < EXPEDITION_NEAR) {
            clear_expedition(ga);
            ga->expedition_city = i + 1, ga->expedition_camp = camp + 1, ga->expedition_army = a;
        } else {
            sack(ga, w, troop, i, camp, army_units(&a), log, len);
        }
        return;
    }
}

// La expedicion en marcha: sale al mundo a 80 m del campamento; si llega a el, lo saquea y se vuelve;
// si cae, se cuenta; si el jugador se aleja (y desaparece de la vista), llega igual.
static void expedition_tick(GameActions *ga, Combat *cb, Troop *troop, const Terrain *t, const Player *p, char *log, size_t len) {
    if (!ga->expedition_city) return;
    const World *w = t->world;
    int ci = ga->expedition_city - 1, k = ga->expedition_camp - 1;
    if (ci >= w->settlement_count || ci >= SETTLEMENTS_MAX || k < 0 || k >= CAMPS_MAX || !ga->camps[k].used || ga->camps[k].migrating) {
        clear_expedition(ga); // el campamento ya no esta: se vuelven
        return;
    }
    const Settlement *s = &w->settlements[ci];
    const CampSite *cs = &ga->camps[k];
    Vector3 campv = { cs->x, terrain_height(t, cs->x, cs->z), cs->z };
    int units = army_units(&ga->expedition_army);
    if (!ga->expedition_out) {
        float dx = s->x - cs->x, dz = s->z - cs->z, d = sqrtf(dx * dx + dz * dz) + 1e-3f;
        Vector3 from = { cs->x + dx / d * 80.0f, 0.0f, cs->z + dz / d * 80.0f };
        if (dist_xz(from.x, from.z, p->pos.x, p->pos.z) > 140.0f) { // del lado de su ciudad queda lejos: de costado al jugador
            float px = p->pos.x - cs->x, pz = p->pos.z - cs->z, pd = sqrtf(px * px + pz * pz) + 1e-3f;
            from = (Vector3){ cs->x + (px * 0.5f - pz * 0.87f) / pd * 80.0f, 0.0f, cs->z + (pz * 0.5f + px * 0.87f) / pd * 80.0f };
        }
        from.y = terrain_height(t, from.x, from.z);
        ga->expedition_out = true;
        if (cb_spawn_army(cb, t, ci, &ga->expedition_army, from, campv, true) <= 0) { // sin lugar en el mundo: llega igual
            sack(ga, w, troop, ci, k, units, log, len);
            clear_expedition(ga);
            return;
        }
        const ArmyComp *a = &ga->expedition_army;
        snprintf(log, len, T("¡Una expedición de castigo de %s marcha sobre %s: %d infantes, %d tiradores y %d carros de guerra!"), s->name, cs->name,
                 a->n[ARMY_HEAVY] + a->n[ARMY_SOLDIER], a->n[ARMY_ARCHER] + a->n[ARMY_CROSSBOW], a->n[ARMY_CHARIOT]);
        return;
    }
    int alive = cb_punitive_alive(cb);
    if (alive > 0) {
        if (!ga->expedition_sacked && cb_punitive_near(cb, campv, 14.0f)) { // llego: saquea y se vuelve
            sack(ga, w, troop, ci, k, alive, log, len);
            ga->expedition_sacked = true;
            cb_punitive_withdraw(cb, ct_gate_toward(t, ci, cs->x, cs->z));
        }
        return;
    }
    if (!ga->expedition_sacked) {
        if (ga->expedition_lost * 2 >= units) {
            char msg[240];
            snprintf(msg, sizeof(msg), T("¡Cae la expedición de castigo de %s! %d de los suyos quedaron en el campo."), s->name, ga->expedition_lost);
            snprintf(log, len, "%s", msg);
            cg_news(ga, k, msg);
        } else {
            sack(ga, w, troop, ci, k, units - ga->expedition_lost, log, len); // te alejaste: llegaron igual
        }
    }
    clear_expedition(ga);
}

// ------------------------------------------------------------------ dia a dia
// ¿Esta cercada? En guerra, con un campamento de la tribu cerca.
static bool besieged(const GameActions *ga, const World *w, const Troop *troop, int i) {
    if (!at_war(ga, w, troop, i)) return false;
    const Settlement *s = &w->settlements[i];
    for (int k = 0; k < CAMPS_MAX; k++) {
        const CampSite *c = &ga->camps[k];
        if (c->used && !c->migrating && dist_xz(c->x, c->z, s->x, s->z) < SIEGE_CAMP_R) return true;
    }
    return false;
}

// El acopio adonde va el tributo de las ciudades tomadas: el del campamento inicial (o el primero que
// haya).
static int home_camp(const GameActions *ga) {
    if (ga->camps[0].used && !ga->camps[0].migrating) return 0;
    for (int k = 1; k < CAMPS_MAX; k++)
        if (ga->camps[k].used && !ga->camps[k].migrating) return k;
    return -1;
}

void ct_new_day(GameActions *ga, const Terrain *t, Troop *troop, int day, char *log, size_t len) {
    const World *w = t ? t->world : NULL;
    if (!w) return;
    ensure(ga, w);
    Season s = clock_season(day);
    for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
        const Settlement *st = &w->settlements[i];
        City *c = &ga->cities[i];
        bool sieged = besieged(ga, w, troop, i); // cercada: los campos no se trabajan (sin cosecha)
        city_day(c, st->kind, st->region, s, sieged ? 0.0f : city_season_luck(w->seed, i, day));
        if (!at_war(ga, w, troop, i)) c->gates_burnt = 0, c->ladders = 0; // en paz rehacen sus puertas y quitan las escalas
        if (!sieged) continue;
        city_siege_day(c, st->kind);
        if (c->besieged != day - 1) snprintf(log, len, T("%s está cercada: no entra grano y la gente del campo se refugia adentro."), st->name);
        c->besieged = day;
    }
    // El tributo: al empezar una estacion, si la anterior paso sin pagarlo, el kan se enoja. La
    // primera vez que se revisa (partida nueva o vieja) solo se anota. Caido el kanato, nada.
    int si = season_index(day);
    if (si > 0 && ga->tribute_checked != si + 1) {
        bool first = ga->tribute_checked == 0;
        ga->tribute_checked = si + 1;
        if (!first && ga->tribute_season != si && troop && troop->overlord && !khanate_fallen(ga, w)) {
            troop->overlord->relation = fmaxf(-100.0f, troop->overlord->relation - TRIBUTE_MISSED);
            snprintf(log, len, T("El %s no recibió tu tributo la estación pasada: la relación baja (-%d). Se paga en su capital."),
                     T(troop->overlord->name), (int)TRIBUTE_MISSED);
            cg_news(ga, 0, log); // y lo cuenta el guardian del campamento inicial (otro aviso del dia puede taparlo)
        }
    }
    // Las ciudades tomadas pagan su tributo al empezar cada estacion, al acopio del campamento inicial.
    if (si > 0 && ga->vassal_season != si + 1) {
        ga->vassal_season = si + 1;
        int total = 0, camp = home_camp(ga);
        for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX && camp >= 0; i++)
            if (ga->cities[i].taken) total += city_vassal_tribute(&ga->cities[i], w->settlements[i].kind);
        if (total > 0 && stock_add(&ga->camps[camp].stock, SILVER_ID, total)) {
            char msg[240];
            snprintf(msg, sizeof(msg), T("Las ciudades tomadas te pagan su tributo: %d de plata, al acopio de %s."), total, ga->camps[camp].name);
            snprintf(log, len, "%s", msg);
            cg_news(ga, camp, msg);
        }
    }
    punitive(ga, w, troop, day, log, len);
}

// La muralla corta el paso del jugador: si el paso de este cuadro la cruza (donde esta cerrada), se
// queda de este lado (desliza a lo largo si puede). Trepando, no; un salto grande es un viaje.
static void wall_blocks_player(const GameActions *ga, const Terrain *t, const Troop *troop, Player *p) {
    const World *w = t->world;
    if (!g_last_ok || ga->climbing) return;
    if (p->pos.y > world_height(w, p->pos.x, p->pos.z) + 2.0f) return; // en el adarve o en una torre: lo frenan sus parapetos
    float step = dist_xz(g_last.x, g_last.z, p->pos.x, p->pos.z);
    if (step < 1e-4f || step > 3.0f) return;
    for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
        const Settlement *s = &w->settlements[i];
        const CityLine *l = linea_de(t, i);
        if (s->kind != SETTLE_CAPITAL || dist_xz(p->pos.x, p->pos.z, s->x, s->z) > l->reach + 3.0f) continue;
        bool war = at_war(ga, w, troop, i);
        float x0 = g_last.x - s->x, z0 = g_last.z - s->z, x1 = p->pos.x - s->x, z1 = p->pos.z - s->z;
        WallHit wh;
        if (!city_line_hit(l, &ga->cities[i], war, x0, z0, x1, z1, &wh)) continue;
        float along = (x1 - x0) * wh.tx + (z1 - z0) * wh.tz;
        float sx = x0 + wh.tx * along, sz = z0 + wh.tz * along; // solo a lo largo de lo que choca (la muralla o el antemuro)
        if (!city_line_blocks(l, &ga->cities[i], war, x0, z0, sx, sz, NULL)) p->pos.x = s->x + sx, p->pos.z = s->z + sz;
        else p->pos.x = g_last.x, p->pos.z = g_last.z;
        return;
    }
}

static void add_fire(Vector3 at) {
    int k = 0;
    for (int i = 1; i < CITY_FIRES; i++)
        if (g_fires[i].t < g_fires[k].t) k = i;
    g_fires[k] = (CityFire){ at, 25.0f };
}

void ct_update(GameActions *ga, Combat *cb, Troop *troop, const Props *props, const Terrain *t, Player *p, int day, float dt, char *log,
               size_t len) {
    if (!t || !t->world) return;
    const World *w = t->world;
    ensure(ga, w);
    for (int i = 0; i < CB_MAX_ENEMIES; i++) { // la guardia y el ejercito que caen: la ciudad pierde un soldado
        Enemy *e = &cb->enemies[i];
        if (!e->used || e->state != EN_DEAD) continue;
        if (e->city > 0 && e->city <= SETTLEMENTS_MAX) city_lose_soldiers(&ga->cities[e->city - 1], 1);
        if (e->punitive) ga->expedition_lost++; // y la expedicion de castigo, un hombre
        e->city = 0, e->punitive = false;
    }
    expedition_tick(ga, cb, troop, t, p, log, len);
    wall_blocks_player(ga, t, troop, p);
    g_last = p->pos, g_last_ok = true;
    // Las puertas que arden: al consumirse quedan abiertas; la lluvia las apaga.
    for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX; i++)
        for (int g = 0; g < CITY_GATES; g++) {
            if (g_gate_fire[i][g] <= 0.0f) continue;
            if (ga->raining) {
                g_gate_fire[i][g] = 0.0f;
                snprintf(log, len, T("La lluvia apaga el fuego de la puerta de %s."), w->settlements[i].name);
            } else if ((g_gate_fire[i][g] -= dt) <= 0.0f) {
                g_gate_fire[i][g] = 0.0f;
                ga->cities[i].gates_burnt |= 1 << g;
                snprintf(log, len, T("La puerta de %s se consume: queda abierta."), w->settlements[i].name);
            }
        }
    // Las flechas encendidas que caen adentro de una ciudad en guerra: arde un techo y parte del granero.
    for (int k = 0; k < ga->ignite_n; k++) {
        Vector3 at = ga->ignite_at[k];
        for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
            const Settlement *s = &w->settlements[i];
            float d = dist_xz(at.x, at.z, s->x, s->z);
            bool inside = s->kind == SETTLE_CAPITAL ? d < city_line_dist(linea_de(t, i), atan2f(at.z - s->z, at.x - s->x)) - 1.0f : d < 20.0f;
            if (!inside || !at_war(ga, w, troop, i)) continue;
            int burnt = city_burn_grain(&ga->cities[i]);
            add_fire(at);
            if (burnt > 0) snprintf(log, len, T("Arde un techo en %s: se queman %d raciones de su granero."), s->name, burnt);
            break;
        }
    }
    for (int i = 0; i < CITY_FIRES; i++) g_fires[i].t = fmaxf(0.0f, g_fires[i].t - dt);
    // La guarnicion sale a pelear si te acercas (y no hay nadie suyo afuera): de la puerta mas
    // cercana, o del cuartel si ya estas adentro.
    for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX; i++) {
        g_sally_cd[i] = fmaxf(0.0f, g_sally_cd[i] - dt);
        const Settlement *s = &w->settlements[i];
        bool cap = s->kind == SETTLE_CAPITAL;
        float d = dist_xz(p->pos.x, p->pos.z, s->x, s->z), wd = cap ? city_line_dist(linea_de(t, i), atan2f(p->pos.z - s->z, p->pos.x - s->x)) : 0.0f;
        if (d > wd + SALLY_NEAR || g_sally_cd[i] > 0.0f || !at_war(ga, w, troop, i) || cb_city_standing(cb, i) > 0) continue;
        bool inside = cap && d < wd;
        ArmyComp a;
        if (army_compose(&ga->cities[i], s->kind, inside ? 8 : 6, false, &a) <= 0) continue;
        Vector3 from = ct_gate_toward(t, i, p->pos.x, p->pos.z);
        if (inside) {
            int n;
            const CityLot *lots = ct_lots(ga, t, i, &n);
            for (int l = 0; l < n; l++)
                if (lots[l].kind == LOT_BARRACKS) from = (Vector3){ lots[l].x, terrain_height(t, lots[l].x, lots[l].z), lots[l].z };
        }
        int made = cb_spawn_army(cb, t, i, &a, from, p->pos, false);
        g_sally_cd[i] = SALLY_COOLDOWN;
        if (made > 0) snprintf(log, len, T("¡Sale la guarnición de %s: %d hombres!"), s->name, made);
    }
    // Lo que hace F aqui (la escala, la puerta).
    int ci = -1, k = -1;
    g_hint[0] = '\0';
    bool bajo = false;
    if (!ga->dlg.open && !ga->menu_open && !ga->inv_open && !ga->climbing && tower_spot(t, p, &ci, &bajo) >= 0) {
        snprintf(g_hint, sizeof(g_hint), "%s", bajo ? T("F: subir a la torre") : T("F: bajar por la trampilla"));
    } else if (!ga->dlg.open && !ga->menu_open && !ga->inv_open && !ga->climbing) {
        SiegeSpot spot = siege_spot(ga, props, t, p, &ci, &k);
        if (spot == SPOT_LADDER) snprintf(g_hint, sizeof(g_hint), "%s", T("F: subir por la escala"));
        else if (spot == SPOT_PLANT) snprintf(g_hint, sizeof(g_hint), "%s", T("F: apoyar la escala en la muralla"));
        else if (spot == SPOT_TORCH) snprintf(g_hint, sizeof(g_hint), "%s", T("F: prender la puerta con la antorcha"));
    }
    (void)day;
}

static void add(char *out, size_t len, const char *fmt, ...) {
    size_t n = strlen(out);
    if (n + 1 >= len) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(out + n, len - n, fmt, ap);
    va_end(ap);
}

void ct_report(const GameActions *ga, const Terrain *t, const Troop *troop, int idx, int day, char *out, size_t len) {
    out[0] = '\0';
    const World *w = t ? t->world : NULL;
    if (!w || idx < 0 || idx >= w->settlement_count || idx >= SETTLEMENTS_MAX) return;
    const Settlement *s = &w->settlements[idx];
    const City *c = &ga->cities[idx];
    Season season = clock_season(day);
    float luck = city_season_luck(w->seed, idx, day);
    const char *harvest = season == SEASON_WINTER ? T("En invierno los campos no dan.")
                          : c->fields < 0.5f  ? T("Los campos están arrasados.")
                          : luck > 1.1f       ? T("La cosecha de esta estación viene buena.")
                          : luck < 0.9f       ? T("La cosecha de esta estación viene mala.")
                                              : T("La cosecha viene como siempre.");
    add(out, len, T("%s: %d almas. El granero da para %d días. %s"), s->name, (int)c->people, c->people > 0.0f ? (int)(c->grain / c->people) : 0,
        harvest);
    add(out, len, "\n");
    add(out, len, T("Tesoro: %d de plata (los escribas cobran %d al día). Armería: %d juegos de armas."), (int)c->silver,
        (int)(city_taxes(c, s->kind) + 0.5f), (int)c->arms);
    add(out, len, "\n");
    if (c->mercs > 0) add(out, len, T("Guarnición: %d soldados y %d mercenarios."), c->soldiers, c->mercs);
    else add(out, len, T("Guarnición: %d soldados."), c->soldiers);
    if (c->grudge >= CITY_GRUDGE_NO_TRADE) add(out, len, " %s", T("No comercian contigo: les saqueaste los campos."));
    else if (c->grudge > 15.0f) add(out, len, " %s", T("Te guardan rencor por los saqueos."));
    if (c->taken) {
        add(out, len, "\n");
        add(out, len, s->kind == SETTLE_CAPITAL ? T("Es de la tribu: te paga tributo cada estación y su fundición es tu taller.")
                                                : T("Es de la tribu: te paga tributo cada estación."));
    } else if (at_war(ga, w, troop, idx)) {
        add(out, len, "\n");
        add(out, len, T("En guerra con la tribu%s. Se rinde con %d soldados o menos, sin grano o en revuelta (descontento: %d %%)."),
            c->besieged >= day - 1 && c->besieged > 0 ? T(" y cercada") : "", city_garrison_floor(c, s->kind), (int)(c->unrest * 100.0f));
    }
    if (overlord_of(ga, w, troop, idx)) {
        add(out, len, "\n");
        add(out, len, T("Relación con el %s: %d."), T(troop->overlord->name), (int)troop->overlord->relation);
        if (ga->tribute_season == season_index(day) + 1) add(out, len, " %s", T("El tributo de esta estación, pagado."));
        else add(out, len, " %s", T("El tributo de esta estación, sin pagar (en su capital)."));
    }
}

// ------------------------------------------------------------------ dibujo
static Color folk_color(Region rg, int k) {
    static const Color C[REGION_COUNT][2] = {
        { { 60, 90, 140, 255 }, { 150, 60, 50, 255 } },  { { 70, 96, 58, 255 }, { 120, 90, 60, 255 } },
        { { 130, 110, 80, 255 }, { 90, 80, 110, 255 } }, { { 90, 110, 130, 255 }, { 140, 130, 110, 255 } },
        { { 230, 226, 210, 255 }, { 180, 120, 70, 255 } },
    };
    return C[rg][k & 1];
}

static const Color SOLDIER_RED = { 150, 40, 36, 255 };

// ------------------------------------------------------------------ la gente
// La gente de las ciudades y de los fuertes, con los modelos de personajes (src/sim/gente.h), como la tropa: cada uno, la
// persona que le toca por su id y su papel (la gente de la ciudad, los labradores, la guardia), de la region del lugar,
// con sus colores y su clip (quieto, caminando, charlando o carpiendo); la guardia, con la lanza en la derecha. Sin
// modelos (o sin lugar para su clip), el cuerpo articulado de antes. Su clip (AnimTrack) va en un lugar propio, buscado
// por su id: el mismo de un cuadro a otro aunque otros entren o salgan de la vista (la piel de lo lejano, props_frame,
// se guarda por track).
#define FOLK_SLOTS 96
#define FOLK_WALK 0.9f // m/s: el paso del clip caminar (lo que corre hacia atras el pie apoyado, medido en el cuerpo comun)
#define FOLK_TOOLS 40.0f // m: hasta aca, la azada en las manos de los labradores
#define FOLK_MODELS 75.0f // m: hasta aca, con su modelo; mas lejos (unos pocos pixeles), el cuerpo articulado
#define FOLK_MODELS_TOUCH 45.0f // en Android
#define FOLK_HAND_POSE 25.0f // m: hasta aca, la lanza del guardia quieto en la mano de su pose
typedef struct {
    uint32_t id;
    unsigned used; // el cuadro en que se dibujo por ultima vez; 0: libre
    AnimTrack track;
} FolkSlot;
static FolkSlot g_folk[FOLK_SLOTS];
static unsigned g_folk_frame;
static Props *g_folk_props; // con que se dibuja la gente en este cuadro (ct_draw_world), y desde donde se la mira
static const Inventory *g_folk_inv;
static Vector3 g_folk_eye;

// El id de una persona del lugar: de que lugar (place), que hace (what) y cual de ellos (k). Siempre el mismo: la misma
// persona, con los mismos colores.
static uint32_t folk_id(uint32_t place, uint32_t what, uint32_t k) {
    uint32_t h = place * 2654435761u ^ (what + 1u) * 0x85EBCA6Bu ^ (k + 1u) * 0xC2B2AE35u;
    h ^= h >> 16, h *= 0x7FEB352Du, h ^= h >> 15, h *= 0x846CA68Bu;
    return h ^ (h >> 16);
}

// El lugar de su clip: el suyo, o uno libre, o el que hace mas que no se dibuja (no uno de este cuadro). NULL si todos se
// dibujaron en este cuadro.
static AnimTrack *folk_track(uint32_t id) {
    int k = -1, oldest = -1;
    for (int i = 0; i < FOLK_SLOTS; i++) {
        FolkSlot *f = &g_folk[i];
        if (f->used && f->id == id) {
            f->used = g_folk_frame;
            return &f->track;
        }
        if (!f->used) {
            if (k < 0) k = i;
        } else if (f->used != g_folk_frame && (oldest < 0 || f->used < g_folk[oldest].used)) {
            oldest = i;
        }
    }
    if (k < 0) k = oldest;
    if (k < 0) return NULL;
    memset(&g_folk[k], 0, sizeof g_folk[k]);
    g_folk[k].id = id, g_folk[k].used = g_folk_frame;
    return &g_folk[k].track;
}

// Lo dibujado con modelo: su cuerpo, su track, el tiempo de su clip y su giro (el del modelo), para lo que lleva en las
// manos (props_bone_point).
typedef struct {
    const InvItem *body;
    AnimTrack *track;
    float time, yaw;
} FolkDrawn;

// Una persona del lugar en pos, mirando a yaw (como body_draw), con su clip a rate veces su ritmo. Sin modelo, el cuerpo
// articulado con cloth y la marcha o el golpe de bp. nino: un niño de esa familia (ga_child), a GENTE_NINO_ESCALA y con su
// clip mas rapido (da mas pasos para lo mismo). Devuelve si fue con modelo (en out, lo dibujado).
static bool folk(uint32_t id, GenteRol rol, Region rg, bool nino, Vector3 pos, float yaw, const char *clip, float rate, float time,
                 Color cloth, BodyPoseParams bp, FolkDrawn *out) {
    unsigned capas[GENTE_CAPAS];
    bool tinte = false, mujer = rol != GENTE_SOLDADO && (id >> 9) % 5u < 2u; // dos de cada cinco, mujeres; la guardia, hombres
    float far = platform_touch_ui() ? FOLK_MODELS_TOUCH : FOLK_MODELS, escala = nino ? GENTE_NINO_ESCALA : 1.0f;
    bool near = dist_xz(pos.x, pos.z, g_folk_eye.x, g_folk_eye.z) < far;
    const InvItem *it = !near || !g_folk_props || !g_folk_inv ? NULL
                        : nino ? ga_child(g_folk_props, g_folk_inv, id, rol, rg, mujer, capas, &tinte)
                               : ga_person(g_folk_props, g_folk_inv, id, rol, rg, mujer, capas, &tinte);
    AnimTrack *tr = it ? folk_track(id) : NULL;
    if (!tr) {
        BodyPose pose;
        bp.scale = escala;
        body_pose(&pose, &bp);
        body_draw(&pose, pos, yaw, (BodyColors){ { 200, 160, 120, 255 }, cloth, { 84, 64, 46, 255 } }, NULL);
        return false;
    }
    float tt = time + (float)(id & 1023u) * 0.0137f, my = yaw - PI * 0.5f; // cada uno a su tiempo; los modelos miran a +X
    anim_track_rate(tr, clip, tt, rate / escala);
    props_set_colors(tinte ? capas : NULL);
    props_set_scale(escala);
    props_draw_item_track(g_folk_props, it, pos, my, clip, tt, 0.0f, tr);
    props_set_scale(1.0f);
    props_set_colors(NULL);
    if (out) *out = (FolkDrawn){ it, tr, tt, my };
    return true;
}

static float smooth01(float x) {
    x = Clamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

// De a hacia b (angulos), k de 0 a 1, por el lado corto.
static float angle_lerp(float a, float b, float k) { return a + atan2f(sinf(b - a), cosf(b - a)) * k; }

// Un ir y venir de len m al paso (FOLK_WALK), con un alto de rest s en cada punta: at, donde va (de -1 a 1); dir, hacia
// donde anda (+1 o -1; en el alto, primero hacia donde llego y despues hacia donde vuelve); look, cuanto mira a otro lado
// en el alto (se da vuelta en 0,6 s y antes de seguir se vuelve).
typedef struct {
    float at, dir, look;
    bool walking;
} FolkPace;

static FolkPace folk_pace(float time, float len, float rest) {
    FolkPace p = { -1.0f, 1.0f, 0.0f, false };
    float go = fmaxf(len, 0.1f) / FOLK_WALK, period = 2.0f * (go + rest), ph = fmodf(time, period);
    if (ph < 0.0f) ph += period;
    for (int leg = 0; leg < 2; leg++) { // la ida (+1) y la vuelta (-1)
        float d = leg ? -1.0f : 1.0f;
        if (ph < go) {
            p.walking = true, p.dir = d, p.at = d * (-1.0f + 2.0f * ph / go);
            return p;
        }
        ph -= go;
        if (ph < rest) {
            p.at = d, p.dir = ph < 0.5f * rest ? d : -d;
            p.look = ph < 0.5f * rest ? smooth01(ph / 0.6f) : smooth01((rest - ph) / 0.6f);
            return p;
        }
        ph -= rest;
    }
    return p;
}

// Un guardia (yaw: hacia donde mira, como body_draw), quieto o andando, con su lanza en la derecha: el agarre en la mano,
// el regaton cerca del suelo y la punta en alto.
static void guard(uint32_t id, Region rg, Vector3 pos, float yaw, bool walking, float time) {
    static const InvItem *lanza;
    static const Inventory *de;
    if (de != g_folk_inv) lanza = g_folk_inv ? inventory_find(g_folk_inv, "arma.larga.lanza") : NULL, de = g_folk_inv;
    FolkDrawn d;
    Vector3 hand, r = { cosf(yaw), 0.0f, -sinf(yaw) }; // su derecha
    BodyPoseParams bp = { .walk_phase = time * 4.0f, .walk = walking ? 0.8f : 0.0f };
    bool model = folk(id, GENTE_SOLDADO, rg, false, pos, yaw, walking ? "caminar" : "idle", 1.0f, time, SOLDIER_RED, bp, &d);
    // La mano, la de su pose; quieto y lejos, donde la tiene en idle (la pose cuesta: no hace falta para unos pixeles).
    if (model && !walking && dist_xz(pos.x, pos.z, g_folk_eye.x, g_folk_eye.z) > FOLK_HAND_POSE)
        hand = (Vector3){ pos.x + r.x * 0.2f, pos.y + 0.86f, pos.z + r.z * 0.2f };
    else if (model && !props_bone_point(g_folk_props, d.body, pos, d.yaw, d.track, d.time, "hand_r", &hand))
        model = false;
    if (model) {
        if (lanza && props_draw_item_matrix(g_folk_props, lanza, MatrixTranslate(hand.x, hand.y, hand.z))) return;
        DrawCylinderEx((Vector3){ hand.x, hand.y - 0.9f, hand.z }, (Vector3){ hand.x, hand.y + 1.5f, hand.z }, 0.03f, 0.03f, 4,
                       (Color){ 104, 78, 52, 255 });
        return;
    }
    Vector3 a = { pos.x + r.x * 0.38f, pos.y + 0.15f, pos.z + r.z * 0.38f }, b = { a.x, a.y + 2.6f, a.z };
    DrawCylinderEx(a, b, 0.03f, 0.03f, 4, (Color){ 104, 78, 52, 255 });
    DrawCylinderEx(b, (Vector3){ b.x, b.y + 0.3f, b.z }, 0.06f, 0.0f, 4, (Color){ 170, 170, 176, 255 });
}

// La azada del labrador entre sus dos manos: el mango por las dos, desde un palmo sobre la de arriba hasta el suelo, y la
// hoja de hierro al pie.
static void hoe(const FolkDrawn *d, Vector3 pos) {
    Vector3 l, r;
    if (!props_bone_point(g_folk_props, d->body, pos, d->yaw, d->track, d->time, "hand_l", &l) ||
        !props_bone_point(g_folk_props, d->body, pos, d->yaw, d->track, d->time, "hand_r", &r))
        return;
    Vector3 top = l.y > r.y ? l : r, low = l.y > r.y ? r : l, dir = Vector3Subtract(low, top);
    if (Vector3Length(dir) < 0.05f) dir = (Vector3){ 0.0f, -1.0f, 0.0f };
    dir = Vector3Normalize(dir);
    Vector3 a = Vector3Subtract(top, Vector3Scale(dir, 0.15f)), b = Vector3Add(a, Vector3Scale(dir, 1.35f));
    shape_solid(a, b, 0.022f, 0.022f, 5, (Color){ 120, 90, 56, 255 }, SHAPE_VOXEL, 0, 0.0f, 0);
    Vector3 side = Vector3CrossProduct(dir, (Vector3){ 0.0f, 1.0f, 0.0f });
    if (Vector3Length(side) < 1e-3f) side = (Vector3){ 1.0f, 0.0f, 0.0f };
    side = Vector3Scale(Vector3Normalize(side), 0.09f);
    Vector3 tip = Vector3Add(b, Vector3Scale(dir, 0.2f));
    DrawTriangle3D(Vector3Subtract(b, side), Vector3Add(b, side), tip, (Color){ 96, 94, 92, 255 });
    DrawTriangle3D(Vector3Add(b, side), Vector3Subtract(b, side), tip, (Color){ 76, 74, 72, 255 });
}

// Un punto del lote en el mundo: along, a lo largo de su giro; across, de lado.
static Vector3 lot_point(const Terrain *t, const CityLot *l, float along, float across) {
    float ca = cosf(l->yaw), sa = sinf(l->yaw), x = l->x + ca * along - sa * across, z = l->z + sa * along + ca * across;
    return (Vector3){ x, terrain_height(t, x, z), z };
}

// ------------------------------------------------------------------ los campos
// Los campos de afuera (docs/MUNDO.md, «Los campos»): la tierra arada en lomos y surcos que siguen el suelo como se
// dibuja (las celdas de 2 m del terreno, facetadas: guardadas una vez por campo), con su linde segun la region, y lo
// sembrado en hileras sobre los lomos. Cada campo, un cultivo de su region (trigo, cebada, mijo o lino): brota en la
// primavera, crece y espiga en el verano (el lino, en flor), madura en el otoño y se siega (el rastrojo y las gavillas en
// tresnales); en el invierno, la tierra desnuda, con escarcha o nieve. Arrasado: tierra negra, ceniza y tallos quemados.
// De cerca, cada mata (hojas, tallo y espiga, con el viento); de lejos, el sembrado como un manto sobre cada lomo. Sin
// memoria por cuadro: triangulos con color por vertice (rlgl), como el pasto (src/world/vegetation.c).
#define FIELD_RIDGE 1.1f         // m de lomo a lomo
#define FIELD_SEG 1.6f           // m de cada tramo de los lomos, a lo largo (lejos, FIELD_SEG_FAR)
#define FIELD_SEG_FAR 4.0f
#define FIELD_FAR 110.0f         // m: mas lejos, tramos largos y sin linde
#define FIELD_PLANTS 30.0f       // m: hasta aca, cada mata
#define FIELD_PLANTS_TOUCH 18.0f // en Android
#define FIELD_GRID 15            // las esquinas de las celdas del suelo alrededor de un campo (28 m de lado)
#define FIELD_CACHE 48           // los campos con su suelo guardado
#define FIELD_SEGS_MAX 16
#define FIELD_PTS_MAX (4 * 16 + 1) // los puntos de un corte de lado a lado: cuatro caras por lomo

typedef struct {
    uint32_t key; // que campo (por su lugar); 0: libre
    unsigned used;
    float x0, z0; // la esquina de su rejilla (en la de las celdas del suelo)
    float h[FIELD_GRID][FIELD_GRID];
} FieldGround;
static FieldGround g_fground[FIELD_CACHE];
static unsigned g_field_frame;
static const World *g_fground_world;
static uint32_t g_fground_seed;

static uint32_t field_key(const CityLot *l) {
    uint32_t h = (uint32_t)(int)floorf(l->x * 4.0f) * 73856093u ^ (uint32_t)(int)floorf(l->z * 4.0f) * 19349663u;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12;
    return h | 1u;
}

// La altura del suelo de las celdas que cubren el campo l, guardada la primera vez (o en el lugar del que hace mas que
// no se dibuja).
static const FieldGround *field_ground(const Terrain *t, const CityLot *l) {
    const World *w = t->world;
    if (w != g_fground_world || w->seed != g_fground_seed) memset(g_fground, 0, sizeof g_fground), g_fground_world = w, g_fground_seed = w->seed;
    uint32_t key = field_key(l);
    int k = -1, oldest = 0;
    for (int i = 0; i < FIELD_CACHE; i++) {
        if (g_fground[i].key == key) {
            g_fground[i].used = g_field_frame;
            return &g_fground[i];
        }
        if (!g_fground[i].key && k < 0) k = i;
        if (g_fground[i].used < g_fground[oldest].used) oldest = i;
    }
    FieldGround *f = &g_fground[k < 0 ? oldest : k];
    const float cell = CHUNK_SIZE / CHUNK_CELLS, half = 0.5f * (float)(FIELD_GRID - 1) * cell;
    f->key = key, f->used = g_field_frame;
    f->x0 = floorf((l->x - half) / cell) * cell, f->z0 = floorf((l->z - half) / cell) * cell;
    for (int iz = 0; iz < FIELD_GRID; iz++)
        for (int ix = 0; ix < FIELD_GRID; ix++) f->h[iz][ix] = terrain_height(t, f->x0 + (float)ix * cell, f->z0 + (float)iz * cell);
    return f;
}

// El suelo como se dibuja en (x, z): el triangulo de su celda (src/world/terrain.c parte cada celda de (x0, z1) a (x1, z0)).
static float field_h(const FieldGround *f, float x, float z) {
    const float cell = CHUNK_SIZE / CHUNK_CELLS;
    float u = (x - f->x0) / cell, v = (z - f->z0) / cell;
    int ix = (int)floorf(u), iz = (int)floorf(v);
    ix = ix < 0 ? 0 : ix > FIELD_GRID - 2 ? FIELD_GRID - 2 : ix;
    iz = iz < 0 ? 0 : iz > FIELD_GRID - 2 ? FIELD_GRID - 2 : iz;
    float fx = Clamp(u - (float)ix, 0.0f, 1.0f), fz = Clamp(v - (float)iz, 0.0f, 1.0f);
    float h00 = f->h[iz][ix], h10 = f->h[iz][ix + 1], h01 = f->h[iz + 1][ix], h11 = f->h[iz + 1][ix + 1];
    if (fx + fz <= 1.0f) return h00 + fx * (h10 - h00) + fz * (h01 - h00);
    return h11 + (1.0f - fx) * (h01 - h11) + (1.0f - fz) * (h10 - h11);
}

static int field_rows(const CityLot *l) {
    int n = (int)(l->w / FIELD_RIDGE);
    return n < 3 ? 3 : n;
}

// El across del surco despues del lomo r (entre el r y el r + 1): por ahi andan los labradores.
static float field_row(const CityLot *l, int r) {
    int n = field_rows(l);
    r = r < 0 ? 0 : r > n - 2 ? n - 2 : r;
    return -0.5f * l->w + (float)(r + 1) * l->w / (float)n;
}

// Un labrador a lo largo de su surco (len m, centrado): carpe work s en un lugar y pasa al siguiente, stop m mas alla,
// de una punta a la otra y de vuelta. Donde esta (along), hacia donde va (dir: +1 o -1) y si anda.
static bool field_steps(float time, float len, float stop, float work, float *along, float *dir) {
    int n = (int)(len / stop);
    if (n < 1) n = 1;
    float leg = work + stop / FOLK_WALK, period = 2.0f * (float)n * leg, ph = fmodf(time, period);
    if (ph < 0.0f) ph += period;
    int k = (int)(ph / leg);
    if (k > 2 * n - 1) k = 2 * n - 1;
    float in = ph - (float)k * leg, from = k < n ? (float)k : (float)(2 * n - k);
    *dir = k < n ? 1.0f : -1.0f;
    bool walking = in >= work;
    *along = (-0.5f * (float)n + from + (walking ? *dir * (in - work) * FOLK_WALK / stop : 0.0f)) * stop;
    return walking;
}

typedef enum { CROP_TRIGO, CROP_CEBADA, CROP_MIJO, CROP_LINO, CROP_KINDS } Crop;
typedef struct {
    float tall;              // m, maduro
    Color green, ripe, ear;  // el verde del verano, el tallo maduro y la espiga (o la panoja, o la capsula del lino)
    bool droops;             // la espiga cuelga (la cebada y el mijo)
} CropKind;
static const CropKind CROPS[CROP_KINDS] = {
    { 0.95f, { 96, 146, 60, 255 }, { 206, 172, 84, 255 }, { 224, 186, 98, 255 }, false },   // el trigo
    { 0.8f, { 112, 150, 72, 255 }, { 214, 194, 122, 255 }, { 230, 210, 146, 255 }, true },  // la cebada, mas palida
    { 1.05f, { 88, 136, 58, 255 }, { 182, 156, 86, 255 }, { 176, 104, 54, 255 }, true },    // el mijo, de panojas rojizas
    { 0.7f, { 92, 140, 84, 255 }, { 156, 132, 80, 255 }, { 128, 94, 58, 255 }, false },     // el lino (en el verano, azul)
};

// El cultivo de un campo, de los de su region: la estepa, mijo y trigo; el bosque, trigo y lino; el altiplano, cebada;
// los fiordos, cebada y lino; el desierto (los oasis), trigo y cebada.
static Crop field_crop(Region rg, uint32_t h) {
    static const Crop BY[REGION_COUNT][2] = { { CROP_MIJO, CROP_TRIGO }, { CROP_TRIGO, CROP_LINO }, { CROP_CEBADA, CROP_CEBADA },
                                              { CROP_CEBADA, CROP_LINO }, { CROP_TRIGO, CROP_CEBADA } };
    return BY[(unsigned)rg < REGION_COUNT ? rg : 0][(h >> 4) & 1u];
}

// Como esta lo sembrado: state 0, creciendo o maduro; 1, segado (el rastrojo y los tresnales); 2, nada (el invierno);
// 3, quemado.
typedef struct {
    int state;
    float h, cover, head; // el alto (m), cuanto cubre el lomo (0: matas sueltas; 1: un manto) y la espiga (0 a 1)
    Color low, high, ear; // las hojas de abajo y de arriba, y la espiga (o la flor)
} CropLook;

static Color mixc(Color a, Color b, float k) {
    k = Clamp(k, 0.0f, 1.0f);
    return (Color){ (unsigned char)(a.r + (b.r - a.r) * k), (unsigned char)(a.g + (b.g - a.g) * k), (unsigned char)(a.b + (b.b - a.b) * k), 255 };
}

static Color shade(Color c, float k) {
    return (Color){ (unsigned char)fminf(255.0f, c.r * k), (unsigned char)fminf(255.0f, c.g * k), (unsigned char)fminf(255.0f, c.b * k), 255 };
}

static CropLook crop_look(Crop c, Season s, int dos) {
    const CropKind *k = &CROPS[c];
    float g = (float)(dos - 1) / (float)(DAYS_PER_SEASON - 1); // 0 el primer dia de la estacion, 1 el ultimo
    const Color sprout = { 124, 174, 76, 255 }, straw = { 206, 188, 134, 255 };
    CropLook L = { 2, 0.0f, 0.0f, 0.0f, sprout, sprout, sprout };
    if (s == SEASON_SPRING) {
        L = (CropLook){ 0, 0.08f + 0.32f * g, 0.35f * g, 0.0f, shade(sprout, 0.78f), sprout, sprout };
    } else if (s == SEASON_SUMMER) {
        L = (CropLook){ 0, 0.4f + (k->tall - 0.4f) * g, 0.35f + 0.65f * g, smooth01((g - 0.25f) / 0.5f), shade(k->green, 0.74f),
                        mixc(k->green, k->ripe, 0.45f * g * g), c == CROP_LINO ? (Color){ 116, 142, 214, 255 } : mixc(k->green, k->ear, 0.5f * g) };
    } else if (s == SEASON_AUTUMN && dos <= 4) {
        L = (CropLook){ 0, k->tall, 1.0f, 1.0f, shade(k->ripe, 0.76f), k->ripe, k->ear };
    } else if (s == SEASON_AUTUMN) {
        L = (CropLook){ 1, 0.15f, 0.0f, 0.0f, shade(straw, 0.8f), straw, straw };
    }
    return L;
}

// El alto de un lomo sobre el surco a la fraccion f de su ancho (0 y 1, los surcos; 0,5, la cresta).
static float ridge_y(float f) {
    static const float PX[5] = { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f }, PY[5] = { 0.0f, 0.14f, 0.2f, 0.14f, 0.0f };
    f = Clamp(f, 0.0f, 1.0f);
    for (int i = 0; i < 4; i++)
        if (f <= PX[i + 1]) return PY[i] + (PY[i + 1] - PY[i]) * (f - PX[i]) / (PX[i + 1] - PX[i]);
    return 0.0f;
}

static uint32_t field_hash(uint32_t a, uint32_t b) {
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu;
    h ^= h >> 16, h *= 0x7FEB352Du, h ^= h >> 15, h *= 0x846CA68Bu;
    return h ^ (h >> 16);
}

static float field_rnd(uint32_t h) { return (float)(h & 0xFFFFu) / 65535.0f; }

// Cuanta nieve hay en (x, z) con la nieve del suelo cover (de 0 a 1): en manchas de unos 3 m que crecen con cover, como
// la del pasto (src/world/vegetation.c: patch < cover * 1,15 - 0,05).
static float field_snow(float x, float z, float cover) {
    if (cover <= 0.0f) return 0.0f;
    float u = x / 3.0f, v = z / 3.0f, fu = u - floorf(u), fv = v - floorf(v);
    int iu = (int)floorf(u), iv = (int)floorf(v);
    float c[4];
    for (int k = 0; k < 4; k++) c[k] = field_rnd(field_hash((uint32_t)(iu + (k & 1)) * 0x27D4EB2Du, (uint32_t)(iv + (k >> 1))));
    fu = fu * fu * (3.0f - 2.0f * fu), fv = fv * fv * (3.0f - 2.0f * fv);
    float patch = (c[0] + (c[1] - c[0]) * fu) + ((c[2] + (c[3] - c[2]) * fu) - (c[0] + (c[1] - c[0]) * fu)) * fv;
    return smooth01((cover * 1.15f - 0.05f - patch) / 0.12f);
}

// La luz horneada de una cara, con el sol del terreno (src/world/terrain.c, push_tri): asi los lomos se ven como el suelo.
static float sun_light(Vector3 a, Vector3 b, Vector3 c) {
    const Vector3 sun = { -0.3958f, 0.8796f, -0.2639f };
    Vector3 n = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
    if (n.y < 0.0f) n = Vector3Negate(n);
    return 0.55f + 0.45f * fmaxf(0.0f, Vector3DotProduct(n, sun));
}

static void fvert(Vector3 p, Color c, float k) {
    rlColor4ub((unsigned char)fminf(255.0f, c.r * k), (unsigned char)fminf(255.0f, c.g * k), (unsigned char)fminf(255.0f, c.b * k), 255);
    rlVertex3f(p.x, p.y, p.z);
}

// Un cuadrilatero a-b-c-d con la luz de su cara y el color de cada esquina.
static void fquad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color ca, Color cb, Color cc, Color cd) {
    float k = sun_light(a, b, c);
    fvert(a, ca, k), fvert(b, cb, k), fvert(c, cc, k);
    fvert(a, ca, k), fvert(c, cc, k), fvert(d, cd, k);
}

static void ftri(Vector3 a, Color ca, Vector3 b, Color cb, Vector3 c, Color cc) {
    fvert(a, ca, 1.0f), fvert(b, cb, 1.0f), fvert(c, cc, 1.0f);
}

// Una mata del sembrado con su base en b, de alto h: tres hojas anchas (de 12 a 16 cm en la base: se ven a la resolucion
// del juego), mas claras en la punta, dobladas por el viento (bx, bz: m por m de alto), y en cada una su espiga, que en la cebada y el
// mijo cuelga (el lino, su flor o su capsula). Los brotes, solo las hojas; el rastrojo y lo quemado, tallos cortos y tiesos.
static void crop_clump(Vector3 b, float h, float rnd, float bx, float bz, const CropLook *L, Crop crop) {
    float a = rnd * 3.1416f;
    Color tipc = L->state ? L->high : mixc(mixc(L->high, L->ear, 0.35f * L->head), (Color){ 236, 228, 156, 255 }, 0.3f);
    Color dark = shade(L->ear, 0.8f);
    for (int k = 0; k < 3; k++) {
        float ang = a + (float)k * 2.0944f, sx = cosf(ang), sz = sinf(ang), hk = h * (k ? 0.86f + 0.06f * (float)k : 1.0f);
        float w = (L->state ? 0.045f : 0.06f) + 0.02f * rnd;
        Vector3 tip = { b.x + bx * hk, b.y + hk, b.z + bz * hk };
        ftri((Vector3){ b.x - sx * w, b.y, b.z - sz * w }, L->low, (Vector3){ b.x + sx * w, b.y, b.z + sz * w }, L->low, tip, tipc);
        if (L->state || L->head <= 0.0f) continue;
        float len = (crop == CROP_LINO ? 0.07f : 0.17f) * L->head, ew = (crop == CROP_MIJO ? 0.055f : 0.04f) * L->head;
        Vector3 d = CROPS[crop].droops ? (Vector3){ -sz * 0.7f + bx, -0.45f, sx * 0.7f + bz } : (Vector3){ bx * 0.6f, 1.0f, bz * 0.6f };
        d = Vector3Normalize(d);
        Vector3 e = Vector3Add(tip, Vector3Scale(d, len)), m = Vector3Add(tip, Vector3Scale(d, len * 0.45f));
        Vector3 l = { m.x - sx * ew, m.y, m.z - sz * ew }, r = { m.x + sx * ew, m.y, m.z + sz * ew };
        ftri(tip, dark, l, L->ear, r, L->ear);
        ftri(l, L->ear, e, dark, r, L->ear);
    }
}

// El tresnal: cuatro gavillas paradas que se apoyan entre si, con su atadura.
static void draw_stook(Vector3 at, float yaw, Color straw) {
    Color dark = shade(straw, 0.8f);
    for (int k = 0; k < 4; k++) {
        float a = yaw + (float)k * 1.5708f + 0.4f;
        Vector3 foot = { at.x + cosf(a) * 0.35f, at.y, at.z + sinf(a) * 0.35f }, head = { at.x + cosf(a) * 0.08f, at.y + 1.05f, at.z + sinf(a) * 0.08f };
        DrawCylinderEx(foot, head, 0.17f, 0.1f, 5, k % 2 ? straw : dark);
        DrawCylinderEx(head, (Vector3){ head.x, head.y + 0.22f, head.z }, 0.1f, 0.02f, 5, straw); // las espigas
    }
    DrawCylinderEx((Vector3){ at.x, at.y + 0.62f, at.z }, (Vector3){ at.x, at.y + 0.7f, at.z }, 0.19f, 0.19f, 6, (Color){ 150, 120, 70, 255 });
}

// El espantapajaros: un palo con su travesaño, el sayo, la cabeza de paja y el sombrero.
static void draw_scarecrow(Vector3 at, float yaw, Color cloth) {
    Color wood = { 112, 84, 54, 255 };
    float ux = cosf(yaw + PI * 0.5f), uz = sinf(yaw + PI * 0.5f); // los brazos, de lado a lado del campo
    DrawCylinderEx(at, (Vector3){ at.x, at.y + 1.95f, at.z }, 0.045f, 0.04f, 5, wood);
    Vector3 l = { at.x - ux * 0.7f, at.y + 1.45f, at.z - uz * 0.7f }, r = { at.x + ux * 0.7f, at.y + 1.45f, at.z + uz * 0.7f };
    DrawCylinderEx(l, r, 0.035f, 0.035f, 5, wood);
    DrawCylinderEx((Vector3){ at.x, at.y + 0.85f, at.z }, (Vector3){ at.x, at.y + 1.5f, at.z }, 0.2f, 0.28f, 6, cloth); // el sayo
    DrawCylinderEx(Vector3Lerp(l, r, 0.15f), Vector3Lerp(l, r, 0.85f), 0.09f, 0.09f, 5, shade(cloth, 0.85f)); // las mangas
    DrawSphere((Vector3){ at.x, at.y + 1.72f, at.z }, 0.15f, (Color){ 208, 182, 116, 255 });
    DrawCylinder((Vector3){ at.x, at.y + 1.8f, at.z }, 0.05f, 0.34f, 0.18f, 6, (Color){ 168, 136, 80, 255 }); // el sombrero
}

// La linde del campo segun la region: la pirca de piedra seca en el altiplano y los fiordos, la cerca de varas en el
// bosque y la acequia con su bordo de barro en el desierto (el agua del oasis, a lo largo de un costado). En la estepa,
// el campo abierto. g: el suelo del campo; o: su lado de afuera (along y across a cada punta).
static void field_border(const FieldGround *g, const CityLot *l, Region rg, uint32_t seed, float lift) {
    float ca = cosf(l->yaw), sa = sinf(l->yaw), hl = l->l * 0.5f + 0.5f, hw = l->w * 0.5f + 0.5f;
    const float C[4][2] = { { -hl, -hw }, { hl, -hw }, { hl, hw }, { -hl, hw } };
#define FIELD_AT(a, c) ((Vector3){ l->x + ca * (a) - sa * (c), 0.0f, l->z + sa * (a) + ca * (c) })
    if (rg == REGION_HIGHLAND || rg == REGION_FJORD) { // la pirca: un muro bajo de piedras, de alto desparejo
        Color stone = rg == REGION_FJORD ? (Color){ 118, 120, 118, 255 } : (Color){ 136, 128, 116, 255 };
        for (int side = 0; side < 4; side++) {
            const float *a0 = C[side], *a1 = C[(side + 1) % 4];
            float len = sqrtf((a1[0] - a0[0]) * (a1[0] - a0[0]) + (a1[1] - a0[1]) * (a1[1] - a0[1]));
            int n = (int)(len / 1.4f) + 1;
            float nx = (a1[1] - a0[1]) / len, nz = -(a1[0] - a0[0]) / len; // de costado, en el plano del campo
            for (int k = 0; k < n; k++) {
                if (side == 0 && k == n / 2) continue; // la entrada
                float t0 = (float)k / (float)n, t1 = (float)(k + 1) / (float)n;
                uint32_t hh = field_hash(seed, (uint32_t)(side * 64 + k));
                float top = 0.45f + 0.25f * field_rnd(hh), w = 0.28f;
                Vector3 p[2][2], q[2][2];
                for (int e = 0; e < 2; e++) {
                    float t = e ? t1 : t0, la = a0[0] + (a1[0] - a0[0]) * t, lc = a0[1] + (a1[1] - a0[1]) * t;
                    for (int sd = 0; sd < 2; sd++) {
                        float o = sd ? w : -w;
                        p[e][sd] = FIELD_AT(la + nx * o, lc + nz * o);
                        p[e][sd].y = field_h(g, p[e][sd].x, p[e][sd].z) - 0.05f;
                        q[e][sd] = Vector3Lerp(p[e][sd], FIELD_AT(la, lc), 0.3f), q[e][sd].y = p[e][sd].y + top; // arriba, mas angosto
                    }
                }
                Color c0 = shade(stone, 0.86f + 0.22f * field_rnd(hh >> 8)), c1 = shade(stone, 0.86f + 0.22f * field_rnd(hh >> 16));
                fquad(p[0][0], p[1][0], q[1][0], q[0][0], c0, c1, c1, c0);
                fquad(p[0][1], p[1][1], q[1][1], q[0][1], c1, c0, c0, c1);
                fquad(q[0][0], q[1][0], q[1][1], q[0][1], shade(c0, 1.06f), shade(c1, 1.06f), shade(c1, 1.06f), shade(c0, 1.06f));
                fquad(p[0][0], q[0][0], q[0][1], p[0][1], c0, c0, c0, c0);
                fquad(p[1][0], q[1][0], q[1][1], p[1][1], c1, c1, c1, c1);
            }
        }
    } else if (rg == REGION_DESERT) { // la acequia a lo largo del costado de afuera y su bordo de barro
        Color mud = { 142, 112, 80, 255 }, water = { 74, 112, 116, 255 };
        int n = (int)(l->l / 2.0f) + 1;
        for (int k = 0; k < n; k++) {
            float a0 = -hl + 2.0f * hl * (float)k / (float)n, a1 = -hl + 2.0f * hl * (float)(k + 1) / (float)n;
            const float ac[4] = { hw - 0.25f, hw + 0.05f, hw + 0.55f, hw + 0.85f }, ay[4] = { 0.18f, -0.02f, -0.02f, 0.18f };
            Vector3 p[2][4];
            for (int e = 0; e < 2; e++)
                for (int j = 0; j < 4; j++) {
                    p[e][j] = FIELD_AT(e ? a1 : a0, ac[j]);
                    p[e][j].y = field_h(g, p[e][j].x, p[e][j].z) + lift + ay[j];
                }
            fquad(p[0][0], p[1][0], p[1][1], p[0][1], mud, mud, shade(mud, 0.8f), shade(mud, 0.8f));
            fquad(p[0][1], p[1][1], p[1][2], p[0][2], water, water, water, water);
            fquad(p[0][2], p[1][2], p[1][3], p[0][3], shade(mud, 0.8f), shade(mud, 0.8f), mud, mud);
        }
    } else if (rg == REGION_FOREST) { // la cerca: postes y dos varas que siguen el suelo, con la entrada abierta
        rlEnd();
        Color wood = { 108, 82, 54, 255 };
        for (int side = 0; side < 4; side++) {
            const float *a0 = C[side], *a1 = C[(side + 1) % 4];
            float len = sqrtf((a1[0] - a0[0]) * (a1[0] - a0[0]) + (a1[1] - a0[1]) * (a1[1] - a0[1]));
            int n = (int)(len / 3.0f) + 1;
            for (int k = 0; k < n; k++) {
                if (side == 0 && k == n / 2) continue; // la entrada
                Vector3 p0 = FIELD_AT(a0[0] + (a1[0] - a0[0]) * (float)k / (float)n, a0[1] + (a1[1] - a0[1]) * (float)k / (float)n);
                Vector3 p1 = FIELD_AT(a0[0] + (a1[0] - a0[0]) * (float)(k + 1) / (float)n, a0[1] + (a1[1] - a0[1]) * (float)(k + 1) / (float)n);
                p0.y = field_h(g, p0.x, p0.z), p1.y = field_h(g, p1.x, p1.z);
                DrawCylinderEx(p0, (Vector3){ p0.x, p0.y + 1.1f, p0.z }, 0.06f, 0.05f, 4, wood);
                for (int r = 0; r < 2; r++) {
                    float y = 0.45f + 0.45f * (float)r;
                    DrawCylinderEx((Vector3){ p0.x, p0.y + y, p0.z }, (Vector3){ p1.x, p1.y + y, p1.z }, 0.035f, 0.035f, 4, shade(wood, 1.1f));
                }
            }
        }
        rlBegin(RL_TRIANGLES);
    }
#undef FIELD_AT
}

// Un campo: la tierra arada (y su linde), el manto de lo sembrado sobre cada lomo y, cerca, cada mata; segado, los
// tresnales; y en uno de cada tres, mientras crece, el espantapajaros. d: a cuanto esta del ojo; eye: el ojo (las hojas
// y los tallos, de costado a el).
static void draw_field(const Terrain *t, const CityLot *l, Region rg, uint32_t seed, Season s, int dos, bool burnt, float d, Vector3 eye,
                       float time) {
    const FieldGround *g = field_ground(t, l);
    Crop crop = field_crop(rg, seed);
    CropLook L = crop_look(crop, s, dos);
    if (burnt) L = (CropLook){ 3, 0.2f, 0.0f, 0.0f, (Color){ 30, 26, 24, 255 }, (Color){ 52, 46, 42, 255 }, (Color){ 30, 26, 24, 255 } };
    static const Color SOIL[REGION_COUNT] = {
        { 92, 74, 56, 255 },    // la estepa: la tierra negra
        { 112, 92, 70, 255 },   // el bosque: parda
        { 122, 106, 88, 255 },  // el altiplano: pedregosa
        { 90, 76, 62, 255 },    // los fiordos: turbosa
        { 166, 134, 96, 255 },  // el desierto: el limo del oasis
    };
    Color soil = burnt ? (Color){ 44, 38, 34, 255 } : SOIL[(unsigned)rg < REGION_COUNT ? rg : 0];
    if (L.state == 2) soil = mixc(soil, (Color){ 152, 150, 146, 255 }, 0.2f); // la escarcha del invierno
    float snow = Clamp(t->look.snow_cover, 0.0f, 1.0f);
    int rows = field_rows(l), segs = (int)ceilf(l->l / (d > FIELD_FAR ? FIELD_SEG_FAR : FIELD_SEG));
    if (rows > 16) rows = 16;
    if (segs > FIELD_SEGS_MAX) segs = FIELD_SEGS_MAX;
    float rw = l->w / (float)rows, sl = l->l / (float)segs, ca = cosf(l->yaw), sa = sinf(l->yaw), lift = 0.03f + 0.0004f * d;
    static const float PX[4] = { 0.0f, 0.25f, 0.5f, 0.75f }, PY[4] = { 0.0f, 0.14f, 0.2f, 0.14f };
    static Vector3 P[FIELD_SEGS_MAX + 1][FIELD_PTS_MAX];
    static Color PC[FIELD_SEGS_MAX + 1][FIELD_PTS_MAX];
    int npts = rows * 4 + 1;
    // Lejos, los brotes tiñen la cresta de los lomos (no hay manto ni matas); el rastrojo, de paja.
    float tint = L.state == 0 && L.cover < 0.2f ? 0.25f + 0.5f * L.h : L.state == 1 ? 0.55f : 0.0f;
    for (int j = 0; j <= segs; j++) {
        float along = -0.5f * l->l + (float)j * sl;
        for (int q = 0; q < npts; q++) {
            int r = q / 4, f = q % 4;
            float across = -0.5f * l->w + ((float)r + PX[f]) * rw, ph = q == npts - 1 ? 0.0f : PY[f];
            Vector3 p = { l->x + ca * along - sa * across, 0.0f, l->z + sa * along + ca * across };
            p.y = field_h(g, p.x, p.z) + lift + ph;
            P[j][q] = p;
            float vary = 0.93f + 0.12f * field_rnd(field_hash(seed, (uint32_t)(r * 31 + j / 3)));
            Color c = shade(soil, (0.8f + 1.4f * ph) * vary); // los surcos, oscuros; la cresta, clara
            if (tint > 0.0f && f == 2) c = mixc(c, L.high, tint);
            if (burnt && field_rnd(field_hash(seed, (uint32_t)(q * 7 + j))) < 0.3f) c = (Color){ 86, 82, 78, 255 }; // la ceniza
            float sn = field_snow(p.x, p.z, snow);
            PC[j][q] = sn > 0.0f ? mixc(c, (Color){ 236, 238, 242, 255 }, sn * (0.75f + 1.25f * ph)) : c;
        }
    }
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling(); // las hojas, de una sola cara
    rlBegin(RL_TRIANGLES);
    for (int j = 0; j < segs; j++)
        for (int q = 0; q < npts - 1; q++) fquad(P[j][q], P[j + 1][q], P[j + 1][q + 1], P[j][q + 1], PC[j][q], PC[j + 1][q], PC[j + 1][q + 1], PC[j][q + 1]);
    if (d < FIELD_FAR && !burnt) field_border(g, l, rg, seed, lift);
    // El manto de lo sembrado sobre cada lomo: un lomo mas alto y redondo, de lo ancho que ya cubre, con la cresta
    // despareja y manchas de color (lo mas maduro, mas claro).
    if (L.state == 0 && L.cover >= 0.2f && snow < 0.35f) {
        float half = rw * (0.2f + 0.3f * L.cover), top_w = half * 0.72f, base_y = ridge_y(0.5f - half / rw) - 0.02f;
        Color top = mixc(L.high, L.ear, 0.55f * L.head), light = mixc(top, (Color){ 236, 226, 150, 255 }, 0.25f);
        for (int r = 0; r < rows; r++) {
            float mid = -0.5f * l->w + ((float)r + 0.5f) * rw;
            for (int j = 0; j < segs; j++) {
                Vector3 b[2][2], u[2][3];
                Color ct[2][3];
                for (int e = 0; e < 2; e++) {
                    int je = j + e;
                    float along = -0.5f * l->l + (float)je * sl + (je == 0 ? 0.35f : je == segs ? -0.35f : 0.0f);
                    float hh = L.h * (0.48f + 0.12f * field_rnd(field_hash(seed ^ 0xABCDu, (uint32_t)(r * 41 + je))));
                    for (int sd = 0; sd < 3; sd++) { // las dos orillas de arriba y el medio, mas alto
                        float o = (float)(sd - 1) * top_w;
                        u[e][sd] = (Vector3){ l->x + ca * along - sa * (mid + o), 0.0f, l->z + sa * along + ca * (mid + o) };
                        u[e][sd].y = field_h(g, u[e][sd].x, u[e][sd].z) + lift + 0.2f + hh * (sd == 1 ? 1.18f : 1.0f);
                        float n = field_rnd(field_hash(seed, (uint32_t)(r * 97 + je * 3 + sd)));
                        ct[e][sd] = shade(mixc(top, light, n * n), 0.88f + 0.16f * field_rnd(field_hash(seed ^ 0x5151u, (uint32_t)(r * 89 + je * 3 + sd))));
                    }
                    for (int sd = 0; sd < 2; sd++) {
                        float o = sd ? half : -half;
                        b[e][sd] = (Vector3){ l->x + ca * along - sa * (mid + o), 0.0f, l->z + sa * along + ca * (mid + o) };
                        b[e][sd].y = field_h(g, b[e][sd].x, b[e][sd].z) + lift + base_y;
                    }
                }
                fquad(b[0][0], b[1][0], u[1][0], u[0][0], L.low, L.low, ct[1][0], ct[0][0]);
                fquad(b[0][1], b[1][1], u[1][2], u[0][2], L.low, L.low, ct[1][2], ct[0][2]);
                fquad(u[0][0], u[1][0], u[1][1], u[0][1], ct[0][0], ct[1][0], ct[1][1], ct[0][1]);
                fquad(u[0][1], u[1][1], u[1][2], u[0][2], ct[0][1], ct[1][1], ct[1][2], ct[0][2]);
            }
        }
    }
    // Cerca, cada mata: dos hileras por lomo, una cada 35 cm (movidas un poco), dobladas por el viento.
    float near = platform_touch_ui() ? FIELD_PLANTS_TOUCH : FIELD_PLANTS;
    if (d < near + l->l * 0.5f && L.state != 2) {
        float lean = flora_lean(0.3f);
        for (int r = 0; r < rows; r++) {
            float mid = -0.5f * l->w + ((float)r + 0.5f) * rw;
            int n = (int)((l->l - 0.6f) / 0.35f);
            for (int k = 0; k < 2 * n; k++) {
                uint32_t hh = field_hash(seed + (uint32_t)r * 7919u, (uint32_t)k);
                float along = -0.5f * l->l + 0.3f + ((float)(k / 2) + 0.5f + 0.7f * (field_rnd(hh) - 0.5f)) * 0.35f;
                float off = (k & 1 ? 0.2f : -0.2f) + 0.12f * (field_rnd(hh >> 16) - 0.5f);
                Vector3 b = { l->x + ca * along - sa * (mid + off * rw), 0.0f, l->z + sa * along + ca * (mid + off * rw) };
                float ex = b.x - eye.x, ez = b.z - eye.z;
                if (ex * ex + ez * ez > near * near || field_snow(b.x, b.z, snow) > 0.5f) continue;
                b.y = field_h(g, b.x, b.z) + lift + ridge_y(0.5f + off) - 0.02f;
                float rnd = field_rnd(hh >> 8), h = L.h * (0.8f + 0.35f * rnd);
                float phase = -(b.x * 0.86f + b.z * 0.5f) * 0.45f + rnd * 1.5f, sw = L.state ? 0.0f : lean + flora_sway(time, 0.3f, phase);
                crop_clump(b, h, rnd, 0.86f * sw, 0.5f * sw, &L, crop);
            }
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    if (L.state == 1 && d < FIELD_FAR) // los tresnales, en filas
        for (int r = 1; r < rows; r += 3)
            for (float along = -0.5f * l->l + 2.0f; along < 0.5f * l->l - 1.0f; along += 4.0f) {
                float across = -0.5f * l->w + ((float)r + 0.5f) * rw;
                Vector3 at = { l->x + ca * along - sa * across, 0.0f, l->z + sa * along + ca * across };
                at.y = field_h(g, at.x, at.z) + lift + 0.1f;
                draw_stook(at, l->yaw + (float)r, mixc(CROPS[crop].ripe, (Color){ 214, 190, 120, 255 }, 0.5f));
            }
    if (L.state == 0 && d < FIELD_FAR && (seed >> 7) % 3u == 0u) { // el espantapajaros
        float along = l->l * 0.18f, across = -0.5f * l->w + 2.0f * rw;
        Vector3 at = { l->x + ca * along - sa * across, 0.0f, l->z + sa * along + ca * across };
        at.y = field_h(g, at.x, at.z) + lift + 0.15f;
        static const Color CLOTH[3] = { { 120, 60, 44, 255 }, { 70, 84, 110, 255 }, { 120, 104, 70, 255 } };
        draw_scarecrow(at, l->yaw, CLOTH[(seed >> 11) % 3u]);
    }
}

// ------------------------------------------------------------------ la calzada de los fiordos
// La capital de los fiordos esta en lo mas llano de su costa (src/sim/world.c, fjord_cape) y se llega por su calzada de
// piedra, como en su vista (arte/fuentes/mundo/ciudadelas/fiordos_promontorio.jpg): de la puerta hacia la tierra (cada
// paso, hacia donde el suelo queda mas alto, sin entrar al agua), de losas con su cordon a cada lado, pegada al suelo
// como se dibuja (las celdas de 2 m). Se arma una vez por capital.
#define CAUSEWAY_STEPS 14
#define CAUSEWAY_STEP 3.5f
#define CAUSEWAY_HALF 2.1f

typedef struct {
    int key; // de que mundo y que capital + 1; 0: sin armar
    int n;   // los puntos del eje (de la puerta hacia afuera)
    Vector3 p[CAUSEWAY_STEPS + 1][4]; // en cada punto, de izquierda a derecha: el cordon de afuera, la orilla, la otra, el otro cordon
} Causeway;
static Causeway g_causeway[SETTLEMENTS_MAX];
static uint32_t g_causeway_seed;

// El suelo como se dibuja en (x, z), del triangulo de su celda (como field_h, con el terreno).
static float surface_h(const Terrain *t, float x, float z) {
    const float cell = CHUNK_SIZE / CHUNK_CELLS;
    float gx = floorf(x / cell), gz = floorf(z / cell), fx = x / cell - gx, fz = z / cell - gz, x0 = gx * cell, z0 = gz * cell;
    float h10 = terrain_height(t, x0 + cell, z0), h01 = terrain_height(t, x0, z0 + cell);
    if (fx + fz <= 1.0f) {
        float h00 = terrain_height(t, x0, z0);
        return h00 + fx * (h10 - h00) + fz * (h01 - h00);
    }
    float h11 = terrain_height(t, x0 + cell, z0 + cell);
    return h11 + (1.0f - fx) * (h01 - h11) + (1.0f - fz) * (h10 - h11);
}

static const Causeway *causeway_of(const Terrain *t, const Settlement *s, int idx, const CityLine *l) {
    const World *w = t->world;
    if (w->seed != g_causeway_seed) memset(g_causeway, 0, sizeof g_causeway), g_causeway_seed = w->seed;
    Causeway *c = &g_causeway[idx];
    if (c->key == idx + 1) return c;
    memset(c, 0, sizeof *c);
    c->key = idx + 1;
    float mx, mz, ox, oz;
    city_line_gate_mid(l, 0, &mx, &mz, &ox, &oz);
    float x = s->x + mx + ox * 1.2f, z = s->z + mz + oz * 1.2f, head = atan2f(oz, ox);
    for (int k = 0; k <= CAUSEWAY_STEPS; k++) {
        if (k > 0) { // el paso: hacia donde mas alto queda el suelo (derecho, un poco mejor), sin agua a los lados
            float best = -1e9f, bh = head;
            for (int j = -2; j <= 2; j++) {
                float a = head + (float)j * 0.26f, nx = x + cosf(a) * CAUSEWAY_STEP, nz = z + sinf(a) * CAUSEWAY_STEP, h = terrain_height(t, nx, nz);
                bool wet = false;
                for (int sd = -1; sd <= 1 && !wet; sd++) {
                    float qx = nx - sinf(a) * (float)sd * (CAUSEWAY_HALF + 1.0f), qz = nz + cosf(a) * (float)sd * (CAUSEWAY_HALF + 1.0f);
                    wet = world_water(w, qx, qz, 0.0f, NULL) > terrain_height(t, qx, qz) - 0.3f;
                }
                if (wet) continue;
                float score = h - (j ? 0.15f : 0.0f) - 0.05f * (float)(j * j);
                if (score > best) best = score, bh = a;
            }
            if (best < -1e8f) break; // el agua: hasta aca
            head = bh, x += cosf(head) * CAUSEWAY_STEP, z += sinf(head) * CAUSEWAY_STEP;
        }
        float sx = -sinf(head), sz = cosf(head); // de costado (a la izquierda de la marcha)
        static const float OFF[4] = { -CAUSEWAY_HALF - 0.35f, -CAUSEWAY_HALF, CAUSEWAY_HALF, CAUSEWAY_HALF + 0.35f };
        for (int q = 0; q < 4; q++) {
            float px = x + sx * OFF[q], pz = z + sz * OFF[q];
            c->p[k][q] = (Vector3){ px, surface_h(t, px, pz), pz };
        }
        c->n = k + 1;
    }
    return c;
}

// La calzada de la capital s (la de los fiordos, en su costa): las losas, de a dos por paso y de piedra gris
// despareja, y su cordon, mas alto, a cada lado.
static void draw_causeway(const Terrain *t, const Settlement *s, int idx, const CityLine *l, float d) {
    const Causeway *c = causeway_of(t, s, idx, l);
    if (c->n < 2) return;
    float lift = 0.04f + 0.0004f * d;
    const Color stone = { 128, 124, 116, 255 }, curb = { 104, 100, 94, 255 };
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    rlBegin(RL_TRIANGLES);
    for (int k = 0; k + 1 < c->n; k++) {
        Vector3 a[4], b[4];
        for (int q = 0; q < 4; q++) a[q] = c->p[k][q], b[q] = c->p[k + 1][q], a[q].y += lift, b[q].y += lift;
        Vector3 ma = Vector3Lerp(a[1], a[2], 0.5f), mb = Vector3Lerp(b[1], b[2], 0.5f);
        for (int h = 0; h < 2; h++) { // las dos losas del paso, cada una de su tono
            Color c0 = shade(stone, 0.86f + 0.2f * field_rnd(field_hash((uint32_t)idx * 131u + (uint32_t)k, (uint32_t)h)));
            fquad(h ? ma : a[1], h ? mb : b[1], h ? b[2] : mb, h ? a[2] : ma, c0, c0, c0, c0);
        }
        for (int sd = 0; sd < 2; sd++) { // el cordon: de la orilla de la losa al de afuera, 25 cm mas alto
            Vector3 in0 = a[sd ? 2 : 1], in1 = b[sd ? 2 : 1], out0 = a[sd ? 3 : 0], out1 = b[sd ? 3 : 0];
            Vector3 ti0 = { in0.x, in0.y + 0.25f, in0.z }, ti1 = { in1.x, in1.y + 0.25f, in1.z };
            Vector3 to0 = { out0.x, out0.y + 0.25f, out0.z }, to1 = { out1.x, out1.y + 0.25f, out1.z };
            fquad(in0, in1, ti1, ti0, curb, curb, curb, curb);
            fquad(ti0, ti1, to1, to0, shade(curb, 1.1f), shade(curb, 1.1f), shade(curb, 1.1f), shade(curb, 1.1f));
            fquad(out0, out1, to1, to0, shade(curb, 0.85f), shade(curb, 0.85f), shade(curb, 0.85f), shade(curb, 0.85f));
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}

// Un corral: postes y dos travesaños que siguen el terreno, y sus monturas (src/sim/animals.h, mount_breed_for: en la
// capital, tres, la mitad de guerra; en la aldea, dos, la mitad mulas y burros; en el desierto, camellos), de lado a lado
// del lote, cada una quieta o pastando a ratos. Sin modelo, los caballos de capsulas de antes.
static void draw_corral(const GameActions *ga, Props *props, const Terrain *t, const CityLot *l, Region rg, bool cap, float time,
                        int idx, int lot) {
    static const Color WOOD = { 104, 78, 52, 255 };
    float hl = l->l * 0.5f, hw = l->w * 0.5f;
    Vector3 c[4] = { lot_point(t, l, -hl, -hw), lot_point(t, l, hl, -hw), lot_point(t, l, hl, hw), lot_point(t, l, -hl, hw) };
    for (int side = 0; side < 4; side++) {
        Vector3 a = c[side], b = c[(side + 1) % 4];
        int posts = (int)(Vector3Distance(a, b) / 2.5f) + 1;
        for (int k = 0; k <= posts; k++) {
            if (side == 1 && k == posts / 2) continue; // la tranquera
            Vector3 p = Vector3Lerp(a, b, (float)k / (float)posts);
            p.y = terrain_height(t, p.x, p.z);
            DrawCylinder(p, 0.08f, 0.08f, 1.3f, 4, WOOD);
        }
        for (int rail = 0; rail < 2; rail++) {
            float h = 0.55f + 0.5f * (float)rail;
            DrawCylinderEx((Vector3){ a.x, a.y + h, a.z }, (Vector3){ b.x, b.y + h, b.z }, 0.05f, 0.05f, 4, WOOD);
        }
    }
    int n = cap ? 3 : 2;
    for (int k = 0; k < n; k++) {
        uint32_t id = folk_id((uint32_t)idx, 40u + (uint32_t)lot, (uint32_t)k);
        float along = ((float)k - 0.5f * (float)(n - 1)) * hl * 0.55f, across = ((float)(k & 1) - 0.5f) * hw * 0.3f;
        Vector3 h = lot_point(t, l, along, across);
        float yaw = -l->yaw + ((float)(id & 255u) / 255.0f - 0.5f) * 0.8f + (float)(k & 1) * PI; // a lo ancho, una al lado de otra
        MountBreed breed = mount_breed_for(rg, cap ? MPLACE_CAPITAL : MPLACE_VILLAGE, id);
        if (!fg_draw_deco_mount(props, ga->inv, id, breed, h, yaw, fg_deco_rest_clip(id, time), 0.0f, time, false, NULL))
            cb_draw_horse(h, l->yaw + (float)k * 2.0f + (float)idx, 0.0f, time + (float)k, false);
    }
}

// Una llama: las lenguas en gota y por capas de hearth.c, que tiemblan y se mecen con el viento, y una bocanada de humo
// que sube.
static void flames(Vector3 at, float h, float time, int seed) {
    hearth_draw_flame(at, h * 0.8f, time, 0.28f, 0.16f, (uint32_t)(seed + 64) * 2654435761u + 0x5Au);
    float sm = fmodf(time * 0.8f + (float)seed * 0.37f, 1.0f);
    DrawSphere((Vector3){ at.x + sm * 1.5f, at.y + h + sm * 5.0f, at.z + sm * 0.8f }, 0.5f + sm * 1.2f,
               (Color){ 70, 66, 62, (unsigned char)(150.0f * (1.0f - sm)) });
}


// Las hojas de la puerta del porton q (src/sim/murallas.h): las del modelo, abiertas hacia adentro en paz (contra los
// costados del hueco); cerradas en guerra; oscuras y ardiendo; o quemadas (los tocones negros).
static void draw_leaves(Props *props, const InvItem *izq, const InvItem *der, const MurallaPieza *q, int state, float time, int seed) {
    const MurallaForma *f = muralla_forma((MurallaModulo)q->modulo);
    float ux = cosf(q->yaw), uz = -sinf(q->yaw);
    if (state == 3) { // quemada
        static const Color CHAR = { 34, 30, 28, 255 };
        rlPushMatrix();
        rlTranslatef(q->x, q->y, q->z);
        rlRotatef(q->yaw * RAD2DEG, 0.0f, 1.0f, 0.0f);
        for (int k = -1; k <= 1; k += 2) {
            DrawCube((Vector3){ f->hoja_x, 0.4f, (float)k * f->hueco * 0.5f }, 0.22f, 0.8f, f->hueco - 0.1f, CHAR);
            DrawCube((Vector3){ f->hoja_x - 1.2f, 0.08f, (float)k * f->hueco * 0.3f }, 0.3f, 0.16f, f->hueco * 0.6f, CHAR);
        }
        rlPopMatrix();
        return;
    }
    if (state == 2) props_set_tint((Color){ 150, 104, 84, 255 }); // ardiendo
    for (int k = -1; k <= 1; k += 2) { // +1: la de la izquierda vista desde afuera (+Z)
        const InvItem *it = k > 0 ? izq : der;
        float lx = f->hoja_x, lz = (float)k * f->hueco * 0.5f, yaw = q->yaw;
        if (state == 0) lx = f->hoja_x - f->hueco * 0.5f, lz = (float)k * (f->hueco - 0.1f), yaw = q->yaw + (float)k * PI * 0.5f;
        if (it)
            props_draw_item_matrix(props, it, MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(q->x + ux * lx - uz * lz, q->y, q->z + uz * lx + ux * lz)));
    }
    if (state == 2) {
        props_set_tint(WHITE);
        for (int k = -1; k <= 1; k++) {
            float lx = f->hoja_x + 0.4f, lz = (float)k * 0.8f;
            flames((Vector3){ q->x + ux * lx - uz * lz, q->y + 0.2f, q->z + uz * lx + ux * lz }, 3.6f, time, seed + k);
        }
    }
}

// Las piezas de una muralla (src/sim/murallas.h), todas modelos; las rotas (las de una fortaleza derruida), hundidas,
// inclinadas y gastadas. Los portones, con sus hojas: las de una capital (c), como su puerta;
// las de un fuerte (c NULL), abiertas.
// La fortaleza de una tierra quemada (SITE_QUEMADA, src/sim/quemadas.h): sus piezas rotas, tiznadas por el fuego que no se
// apaga (en vez de solo gastadas). Lo pone el que dibuja las murallas de los sitios, para la que toca.
static bool g_pieces_burnt;
#define PIECES_WORN ((Color){ 176, 168, 156, 255 })
#define PIECES_BURNT ((Color){ 92, 80, 72, 255 })

static void draw_pieces(const GameActions *ga, Props *props, const Muralla *m, const City *c, int idx, bool war, float time) {
    static const InvItem *items[MURALLA_MODULOS];
    static const Inventory *loaded;
    if (loaded != ga->inv) {
        for (int k = 0; k < MURALLA_MODULOS; k++) items[k] = ga->inv ? inventory_find(ga->inv, muralla_forma((MurallaModulo)k)->id) : NULL;
        loaded = ga->inv;
    }
    for (int k = 0; m && k < m->piezas; k++) {
        const MurallaPieza *q = &m->pieza[k];
        if (q->roto) props_set_tint(g_pieces_burnt ? PIECES_BURNT : PIECES_WORN); // gastada (o tiznada)
        const InvItem *it = items[q->modulo];
        if (!it) {
            props_set_tint(WHITE);
            continue;
        }
        // Los muros de un tramo en una ladera, corridos en su rampa (cada punto, mas alto cuanto mas hacia su +Z: y += k z);
        // los que bajan, dados vuelta a lo largo (su Z al reves), con sus caras de atras: el espejo da vuelta sus triangulos.
        float largo = muralla_forma((MurallaModulo)q->modulo)->largo * q->largo * q->escala;
        Matrix rampa = MatrixIdentity();
        rampa.m9 = largo > 0.0f ? q->rampa / largo : 0.0f;
        Matrix sc = MatrixMultiply(MatrixScale(q->escala, q->escala, q->escala * q->largo * (q->espejo ? -1.0f : 1.0f)), MatrixRotateZ(q->cae));
        if (q->espejo) {
            rlDrawRenderBatchActive();
            rlDisableBackfaceCulling();
        }
        props_draw_item_matrix(props, it, MatrixMultiply(MatrixMultiply(MatrixMultiply(sc, rampa), MatrixRotateY(q->yaw)), MatrixTranslate(q->x, q->y, q->z)));
        if (q->espejo) {
            rlDrawRenderBatchActive();
            rlEnableBackfaceCulling();
        }
        if (q->roto) {
            props_set_tint(WHITE);
            continue;
        }
        if (muralla_es_puerta(q->modulo)) { // la torre de la puerta de los fiordos, con las del porton de adobe (caben en su paso)
            int g = q->variante, state = !c || !war || g >= CITY_GATES ? 0 : (c->gates_burnt >> g) & 1 ? 3 : g_gate_fire[idx][g] > 0.0f ? 2 : 1;
            bool madera = q->modulo == MURO_PUERTA_MADERA;
            draw_leaves(props, items[madera ? MURO_HOJA_MADERA_IZQ : MURO_HOJA_ADOBE_IZQ], items[madera ? MURO_HOJA_MADERA_DER : MURO_HOJA_ADOBE_DER], q,
                        state, time, idx * 4 + g);
        } else if (muralla_es_torre(q->modulo) && muralla_forma((MurallaModulo)q->modulo)->hueco_alto > 0.0f) {
            // Su puerta: las hojas de un porton (las de madera en la de madera), cerradas, en su cara de adentro y del
            // alto de su puerta (murallas.py). Las redondas de los fiordos tienen la suya, la de su malla.
            bool madera = q->modulo == MURO_TORRE_MADERA;
            MurallaModulo hi = madera ? MURO_HOJA_MADERA_IZQ : MURO_HOJA_ADOBE_IZQ, hd = madera ? MURO_HOJA_MADERA_DER : MURO_HOJA_ADOBE_DER;
            const MurallaForma *f = muralla_forma((MurallaModulo)q->modulo);
            float esc = f->hueco_alto / muralla_forma(hi)->alto * q->escala, ux = cosf(q->yaw), uz = -sinf(q->yaw), lx = f->hoja_x * q->escala;
            for (int j = -1; j <= 1; j += 2) {
                const InvItem *hj = items[j > 0 ? hi : hd];
                float lz = (float)j * 0.5f * muralla_forma(hi)->largo * esc;
                if (hj)
                    props_draw_item_matrix(props, hj, MatrixMultiply(MatrixMultiply(MatrixScale(esc, esc, esc), MatrixRotateY(q->yaw)),
                                                                     MatrixTranslate(q->x + ux * lx - uz * lz, q->y, q->z + uz * lx + ux * lz)));
            }
        }
    }
}

// La guarnicion en el adarve de la muralla m: max guardias, de pie mirando afuera, y otros que van y vienen de una punta
// a la otra de su tramo, al paso, y en cada punta se quedan un rato mirando afuera.
static void draw_sentries(const Muralla *m, int max, float time) {
    uint32_t place = (uint32_t)(int)floorf(m->x) * 73856093u ^ (uint32_t)(int)floorf(m->z) * 19349663u;
    for (int k = 0, n = 0; k < m->piezas && n < max; k++) {
        const MurallaPieza *q = &m->pieza[k];
        if (k % 2) continue;
        float at[3], ox = cosf(q->yaw), oz = -sinf(q->yaw), out = PI * 0.5f - atan2f(oz, ox); // su X: hacia afuera
        FolkPace p = { 0.0f, 1.0f, 1.0f, false };
        if (k % 4 == 2) // lo que anda: del -0,8 al 0,8 del adarve de su tramo (muralla_punto_adarve)
            p = folk_pace(time + (float)k * 3.1f, 0.8f * fmaxf(muralla_forma((MurallaModulo)q->modulo)->largo * q->largo - 1.2f, 0.0f), 5.0f);
        if (!muralla_punto_adarve(m, k, 0.8f * p.at, at)) continue;
        float along = PI * 0.5f - atan2f(ox * p.dir, -oz * p.dir); // a lo largo del muro (su Z), hacia donde va
        guard(folk_id(place, 7u, (uint32_t)k), (Region)q->region, (Vector3){ at[0], at[1], at[2] }, angle_lerp(along, out, p.look),
              p.walking, time);
        n++;
    }
}

// La muralla de la capital, de piezas (src/sim/murallas.h: muralla_capital, al estilo de su region): sus piezas, la
// guarnicion en el adarve (mas soldados, mas guardias) y las escalas que la tribu le apoyo.
static void draw_walls(const GameActions *ga, Props *props, const Terrain *t, const Settlement *s, int idx, bool war, float time, Vector3 eye) {
    const City *c = &ga->cities[idx];
    const Muralla *m = muralla_de(t, idx);
    draw_pieces(ga, props, m, c, idx, war, time);
    if (m && m->linea.style == CITADEL_PROMONTORY) draw_causeway(t, s, idx, &m->linea, dist_xz(s->x, s->z, eye.x, eye.z));
    if (m && !c->taken && c->soldiers > 0 && dist_xz(s->x, s->z, eye.x, eye.z) < FOLK_DRAW + CITY_WALL_R) {
        int max = c->soldiers / 12;
        draw_sentries(m, max < 2 ? 2 : max > 14 ? 14 : max, time);
    }
    static const Color RAIL = { 120, 90, 58, 255 };
    const CityLine *l = linea_de(t, idx);
    float out = wall_out((Region)s->region);
    for (int k = 0; k < l->n; k++) { // las escalas, apoyadas por afuera
        if (!((c->ladders >> k) & 1)) continue;
        float mx, mz, ox, oz;
        city_line_seg_mid(l, k, &mx, &mz, &ox, &oz);
        float tx = -oz, tz = ox;
        Vector3 base = seg_point(t, s, l, k, out + 1.3f), top = seg_point(t, s, l, k, out - 0.1f);
        top.y = fmaxf(top.y, base.y) + CITY_WALL_HEIGHT + 0.4f;
        for (int r = -1; r <= 1; r += 2) {
            Vector3 b0 = { base.x + tx * 0.28f * (float)r, base.y, base.z + tz * 0.28f * (float)r }, t0 = { top.x + tx * 0.28f * (float)r, top.y, top.z + tz * 0.28f * (float)r };
            DrawCylinderEx(b0, t0, 0.05f, 0.05f, 4, RAIL);
        }
        for (float f = 0.08f; f < 1.0f; f += 0.085f) {
            Vector3 mm = Vector3Lerp(base, top, f);
            DrawCylinderEx((Vector3){ mm.x - tx * 0.28f, mm.y, mm.z - tz * 0.28f }, (Vector3){ mm.x + tx * 0.28f, mm.y, mm.z + tz * 0.28f }, 0.03f, 0.03f, 4, RAIL);
        }
    }
}

static bool g_fires_out;

// Los modelos de los edificios de las ciudades (docs/MODELOS_CIUDADES.md), por tipo del kit (src/sim/buildkit.h) y
// region: donde una cultura tiene el suyo, va en lugar del kit de voxeles; donde no (NULL), el kit. Las casas de la
// estepa son la yurta; el granero sobre postes es el de todas, salvo el desierto (sus silos).
#define CITY_MODEL_KINDS (BK_WAGON + 1)
static const char *const CITY_MODELS[CITY_MODEL_KINDS][REGION_COUNT] = {
    [BK_HOUSE] = { "estructura.vivienda.yurta_comun", "estructura.vivienda.cabana_troncos", "estructura.vivienda.casa_piedra_lajas",
                   "estructura.vivienda.casa_larga_piedra", NULL },
    [BK_PALACE] = { NULL, NULL, NULL, "estructura.palacio.salon_jarl", "estructura.palacio.palacio_adobe" },
    [BK_BARRACKS] = { NULL, NULL, NULL, NULL, "estructura.taller.cuartel_adobe" },
    [BK_GRANARY] = { "estructura.almacen.granero_postes", "estructura.almacen.granero_postes", "estructura.almacen.granero_postes",
                     "estructura.almacen.granero_postes", NULL },
    [BK_TEMPLE] = { NULL, NULL, "estructura.templo.fuego_piedra", NULL, NULL },
    [BK_WAGON] = { "estructura.vivienda.carro_yurta", NULL, NULL, NULL, NULL },
};

// El modelo del edificio bt de la region rg, si lo tiene importado; si no, NULL (va el kit).
static const InvItem *city_model(const GameActions *ga, Props *props, BkType bt, Region rg) {
    static const InvItem *items[CITY_MODEL_KINDS][REGION_COUNT];
    static const Inventory *loaded;
    if (loaded != ga->inv) {
        for (int k = 0; k < CITY_MODEL_KINDS; k++)
            for (int r = 0; r < REGION_COUNT; r++) items[k][r] = ga->inv && CITY_MODELS[k][r] ? inventory_find(ga->inv, CITY_MODELS[k][r]) : NULL;
        loaded = ga->inv;
    }
    if ((int)bt < 0 || bt >= CITY_MODEL_KINDS || (unsigned)rg >= REGION_COUNT) return NULL;
    const InvItem *it = items[bt][rg];
    return it && props_has_model(props, it) ? it : NULL;
}

// El edificio bt de la region rg en el lote l, con su frente (+X) a lo largo del lote, a escala esc: su modelo, hundido
// hasta lo mas bajo del suelo bajo sus esquinas (en una ladera se entierra del lado alto, no flota del bajo), o el kit
// (con su cimiento). Devuelve el modelo, o NULL si fue el kit.
static const InvItem *draw_building(const GameActions *ga, Props *props, const Terrain *t, const CityLot *l, BkType bt, Region rg,
                                    int variant, float esc, Vector3 *at) {
    const InvItem *it = city_model(ga, props, bt, rg);
    if (!it) {
        voxs_draw_kit(bt, rg, variant, *at, -l->yaw, esc, WHITE);
        return NULL;
    }
    BoundingBox b;
    float hl = 0.5f * it->l, hw = 0.5f * it->w;
    if (props_model_box(props, it, &b)) hl = fmaxf(-b.min.x, b.max.x), hw = fmaxf(-b.min.z, b.max.z);
    hl *= esc, hw *= esc;
    for (int k = 0; k < 4; k++) at->y = fminf(at->y, lot_point(t, l, k & 1 ? hl : -hl, k & 2 ? hw : -hw).y);
    props_draw_item_matrix(props, it, MatrixMultiply(MatrixMultiply(MatrixScale(esc, esc, esc), MatrixRotateY(-l->yaw)),
                                                     MatrixTranslate(at->x, at->y, at->z)));
    return it;
}

// Que hay en el lote de la casa h (desde el centro) del asentamiento idx: casi siempre una casa del
// kit de la edad del hierro (src/sim/buildkit.h), y entre ellas los graneros, el templo del fuego
// (en las aldeas del desierto y del altiplano: en las ciudadelas, entre sus casas sueltas, no cabe;
// docs/PLAN_CIUDADELAS.md) y las carretas-casa de la estepa. Las aldeas, las variantes chicas; la
// capital, las grandes en el anillo de adentro y de todas en el de afuera.
static BkType house_lot(Region rg, bool cap, int idx, int h, int *variant) {
    uint32_t r = (uint32_t)(idx + 1) * 2654435761u ^ (uint32_t)(h + 1) * 0x9E3779B1u;
    r ^= r >> 15;
    *variant = cap && h < 10 ? 2 + (int)(r & 1u) : cap ? (int)(r & 3u) : (int)(r & 1u);
    if (h == 2 && !cap && bk_available(BK_TEMPLE, rg)) return BK_TEMPLE;
    if (h % 5 == 4) return BK_GRANARY;
    if (h % 4 == 1 && bk_available(BK_WAGON, rg)) return BK_WAGON;
    return BK_HOUSE;
}

// La mitad de lo que ocupa (m, a escala 1) el edificio bt de la region rg: de frente (hx) y de lado (hz). El modelo, por
// su caja; el kit, por sus medidas. false si no hay ninguno.
static bool building_half(const GameActions *ga, Props *props, BkType bt, Region rg, int variant, float *hx, float *hz) {
    const InvItem *it = city_model(ga, props, bt, rg);
    BoundingBox b;
    BkInfo bi;
    if (it && props_model_box(props, it, &b)) {
        *hx = fmaxf(-b.min.x, b.max.x), *hz = fmaxf(-b.min.z, b.max.z);
        return true;
    }
    if (!voxs_kit_info(bt, rg, variant, &bi)) return false;
    *hx = 0.5f * bi.l, *hz = 0.5f * bi.w;
    return true;
}

// Lo que va en cada lote de una ciudad o una aldea: el edificio (BK_KINDS: ninguno, como en un campo) y su variante del
// kit. Lo que ocupa y su escala van en su CityLotSize: las casas de un modelo (y lo que va en sus lotes: el granero, el
// templo, la carreta) se achican, si hace falta, para caber entre sus vecinas (city_fit_houses).
typedef struct {
    BkType bt;
    int variant;
} LotLook;

static LotLook g_look[SETTLEMENTS_MAX][CITY_LOTS_MAX];
static CityLotSize g_size[SETTLEMENTS_MAX][CITY_LOTS_MAX];

// Lo de los lotes del asentamiento idx (de ct_lots): se mide una vez por trazado, con los modelos ya cargados.
static void lot_looks(const GameActions *ga, Props *props, const Settlement *s, int idx, const CityLot *lots, int n,
                      const LotLook **look, const CityLotSize **size) {
    *look = g_look[idx], *size = g_size[idx];
    if (g_look_key[idx] == g_key[idx]) return;
    g_look_key[idx] = g_key[idx];
    bool cap = s->kind == SETTLE_CAPITAL;
    Region rg = (Region)s->region;
    for (int i = 0, house = 0; i < n; i++) {
        LotLook *o = &g_look[idx][i];
        CityLotSize *z = &g_size[idx][i];
        Region kr = rg;
        *o = (LotLook){ BK_KINDS, idx & (BK_VARIANTS - 1) };
        *z = (CityLotSize){ .esc = 1.0f };
        switch (lots[i].kind) {
        case LOT_PALACE: o->bt = BK_PALACE; break;
        case LOT_HOUSE: { // la del jefe de la aldea, la primera, un poco mas grande
            o->bt = house_lot(rg, cap, idx, house, &o->variant);
            house++;
            // Las casas de un modelo, cada una un poco mas grande o mas chica (siempre igual), que no salgan todas iguales.
            uint32_t h = (uint32_t)(idx + 1) * 0x85EBCA6Bu ^ (uint32_t)house * 0x9E3779B1u;
            h ^= h >> 13;
            z->fits = city_model(ga, props, o->bt, rg) != NULL;
            z->esc = !cap && house == 1 ? 1.15f : z->fits ? 0.92f + 0.16f * (float)(h & 255u) / 255.0f : 1.0f;
            break;
        }
        case LOT_FORGE: o->bt = BK_FORGE; break;
        case LOT_BARRACKS: o->bt = BK_BARRACKS; break;
        case LOT_CARPENTRY: o->bt = BK_CARPENTRY; break;
        case LOT_MERC_TENT: o->bt = BK_HOUSE, o->variant = 1, z->esc = 0.55f, kr = REGION_STEPPE; break;
        default: break;
        }
        if (o->bt == BK_KINDS || !building_half(ga, props, o->bt, kr, o->variant, &z->hx, &z->hz)) z->hx = z->hz = 0.0f;
    }
    city_fit_houses(lots, n, g_size[idx]);
}

static void draw_city(const GameActions *ga, Props *props, const Terrain *t, int idx, Vector3 eye, float time, int day, bool night, bool war) {
    const World *w = t->world;
    const Settlement *s = &w->settlements[idx];
    const City *c = &ga->cities[idx];
    bool cap = s->kind == SETTLE_CAPITAL;
    Season season = clock_season(day);
    int dos = clock_day_of_season(day), n, fields = 0, workers = 0;
    const CityLot *lots = ct_lots(ga, t, idx, &n);
    for (int i = 0; i < n; i++) fields += lots[i].kind == LOT_FIELD;
    // Los arrasados: tantos como falta sembrar, desde el ultimo que se saqueo.
    int burnt = (int)((1.0f - c->fields) * (float)fields + 0.5f), first = c->raided_lot > 0 ? c->raided_lot - 1 : 0, nfield = 0;
    const LotLook *look;
    const CityLotSize *size;
    lot_looks(ga, props, s, idx, lots, n, &look, &size);
    Vector3 plaza = { s->x, 0.0f, s->z };
    float plaza_face = (float)idx * 1.3f; // de la plaza hacia afuera: del lado contrario al palacio
    for (int i = 0; i < n; i++) {
        const CityLot *l = &lots[i];
        float d = dist_xz(l->x, l->z, eye.x, eye.z);
        Vector3 at = { l->x, terrain_height(t, l->x, l->z), l->z };
        switch (l->kind) {
        case LOT_PALACE: {
            int v = idx & (BK_VARIANTS - 1);
            BkInfo pi;
            const InvItem *pm = draw_building(ga, props, t, l, BK_PALACE, (Region)s->region, v, 1.0f, &at);
            if (pm) pi = (BkInfo){ .front = 0.5f * pm->l, .door_along = 0.5f * pm->l }; // el modelo: la puerta, al frente y a ras
            else if (!voxs_kit_info(BK_PALACE, s->region, v, &pi)) pi = (BkInfo){ .front = 7.0f, .door_along = 5.0f, .door_up = 1.0f };
            plaza = lot_point(t, l, pi.front + 7.0f, 0.0f), plaza_face = l->yaw; // la plaza, delante del palacio
            if (d < FOLK_DRAW) { // la corte: la guardia a los lados de la puerta y un escriba que va y viene al pie (y en cada
                // punta se para a mirar la plaza)
                for (int k = -1; k <= 1; k += 2) {
                    Vector3 g = lot_point(t, l, pi.door_along + 1.25f, pi.door_across + (float)k * 1.1f);
                    g.y = at.y + pi.door_up;
                    guard(folk_id((uint32_t)idx, 1u, (uint32_t)(k + 1)), (Region)s->region, g, -l->yaw + PI * 0.5f, false, time);
                }
                FolkPace p = folk_pace(time, 8.0f, 4.0f);
                Vector3 sc = lot_point(t, l, pi.front + 1.2f, p.at * 4.0f);
                BodyPoseParams bp = { .walk_phase = time * 4.0f, .walk = p.walking ? 0.5f : 0.0f };
                folk(folk_id((uint32_t)idx, 2u, 0u), GENTE_CIUDADANO, (Region)s->region, false, sc,
                     angle_lerp(-l->yaw + (p.dir > 0.0f ? 0.0f : PI), -l->yaw + PI * 0.5f, p.look), p.walking ? "caminar" : "idle", 1.0f,
                     time, (Color){ 70, 60, 110, 255 }, bp, NULL);
            }
            break;
        }
        case LOT_HOUSE: // con su puerta al centro: el modelo de su cultura (city_model), a su escala (lot_looks), o el kit
            if (size[i].esc > 0.0f) draw_building(ga, props, t, l, look[i].bt, (Region)s->region, look[i].variant, size[i].esc, &at);
            break;
        case LOT_FORGE: voxs_draw_kit(BK_FORGE, s->region, idx & (BK_VARIANTS - 1), at, -l->yaw, 1.0f, WHITE); break;
        case LOT_BARRACKS: draw_building(ga, props, t, l, BK_BARRACKS, (Region)s->region, idx & (BK_VARIANTS - 1), 1.0f, &at); break;
        case LOT_CARPENTRY: voxs_draw_kit(BK_CARPENTRY, s->region, idx & (BK_VARIANTS - 1), at, -l->yaw, 1.0f, WHITE); break;
        case LOT_MERC_TENT: voxs_draw_kit(BK_HOUSE, REGION_STEPPE, 1, at, -l->yaw, 0.55f, (Color){ 150, 128, 104, 255 }); break;
        case LOT_FIELD: {
            bool scorched = fields > 0 && ((nfield++ - first) % fields + fields) % fields < burnt;
            if (d < FIELD_DRAW) draw_field(t, l, (Region)s->region, field_key(l), season, dos, scorched, d, eye, time);
            // Los labradores, de dia y fuera del invierno: carpen con la azada un rato en un lugar del surco y pasan al
            // siguiente, de una punta del campo a la otra y de vuelta.
            if (!night && !scorched && season != SEASON_WINTER && d < FOLK_DRAW && workers < 6) {
                float along, dir;
                bool walking = field_steps(time + (float)i * 7.3f, l->l * 0.7f, 2.5f, 7.0f, &along, &dir);
                Vector3 wp = lot_point(t, l, along, field_row(l, 1 + (workers % 3) * 2));
                FolkDrawn fd;
                BodyPoseParams bp = { .walk_phase = time * 3.0f, .walk = walking ? 0.3f : 0.0f,
                                      .attack = walking ? 0.0f : 0.5f + 0.5f * sinf(time * 3.0f + (float)i) };
                if (folk(folk_id((uint32_t)idx, 3u, (uint32_t)i), GENTE_CAMPESINO, (Region)s->region, false, wp,
                         -l->yaw + (dir > 0.0f ? PI * 0.5f : -PI * 0.5f), walking ? "caminar" : "cavar", 1.0f, time,
                         folk_color(s->region, workers), bp, &fd) &&
                    !walking && d < FOLK_TOOLS)
                    hoe(&fd, wp);
                workers++;
            }
            break;
        }
        case LOT_CORRAL:
            if (d < FIELD_DRAW) draw_corral(ga, props, t, l, (Region)s->region, cap, time, idx, i);
            break;
        default: break;
        }
    }
    float ground = terrain_height(t, plaza.x, plaza.z);
    plaza.y = ground;
    if (cap) {
        draw_walls(ga, props, t, s, idx, war, time, eye);
        // El estandarte del reino, en la plaza (tomada, el de la tribu: rojo y oro).
        Vector3 pole = { plaza.x + 3.0f, ground, plaza.z };
        DrawCylinder(pole, 0.12f, 0.12f, 9.0f, 5, (Color){ 90, 70, 50, 255 });
        Vector3 flag = { pole.x + 1.0f, ground + 8.0f + sinf(time * 2.0f) * 0.06f, pole.z };
        DrawCube(flag, 2.0f, 1.2f, 0.08f, c->taken ? (Color){ 168, 34, 30, 255 } : folk_color(s->region, idx + 1));
        if (c->taken) DrawCube((Vector3){ flag.x, flag.y, flag.z + 0.05f }, 2.0f, 0.3f, 0.02f, (Color){ 214, 176, 70, 255 });
        // La guardia de las puertas: mas soldados, mas guardias (de a dos por puerta).
        const CityLine *l = linea_de(t, idx);
        if (dist_xz(s->x, s->z, eye.x, eye.z) < FOLK_DRAW + l->reach) {
            int guards = c->soldiers / 20, most = 2 * l->gates;
            guards = guards < 1 ? (c->soldiers > 0) : guards > most ? most : guards;
            for (int k = 0; k < guards; k++) { // de a dos por puerta, a los lados, afuera y mirando afuera
                int g = k % l->gates;
                float mx, mz, ox, oz;
                city_line_gate_mid(l, g, &mx, &mz, &ox, &oz);
                guard(folk_id((uint32_t)idx, 4u, (uint32_t)k), (Region)s->region,
                      gate_spot(t, s, l, g, gate_front(s, 2.0f), k / l->gates ? 2.6f : -2.6f),
                      PI * 0.5f - atan2f(oz, ox), false, time);
            }
        }
    }
    // La fogata de la plaza y su gente: tres que charlan en ronda (habla uno por vez), a un costado, y tres que van y
    // vienen por el lado de la plaza contrario al palacio, cada uno por su arco y en cada punta un rato mirando el fuego.
    hearth_draw_base(plaza, cap ? HEARTH_SCALE_BONFIRE : 1.3f, 100u + (uint32_t)idx, !g_fires_out);
    if (dist_xz(plaza.x, plaza.z, eye.x, eye.z) < FOLK_DRAW) {
        float face = plaza_face, ca = cosf(face - 1.6f), sa = sinf(face - 1.6f);
        Vector3 ring = { plaza.x + ca * 5.5f, 0.0f, plaza.z + sa * 5.5f }; // la ronda, a un costado del fuego
        for (int k = 0; k < 3; k++) {
            float a = (float)k * 2.0944f + (float)idx;
            Vector3 pos = { ring.x + cosf(a) * 0.9f, 0.0f, ring.z + sinf(a) * 0.9f };
            pos.y = terrain_height(t, pos.x, pos.z);
            bool talks = ((int)(time / 6.0f) + idx) % 3 == k;
            BodyPoseParams bp = { 0 };
            folk(folk_id((uint32_t)idx, 5u, (uint32_t)k), GENTE_CIUDADANO, (Region)s->region, false, pos, PI * 0.5f - atan2f(-sinf(a), -cosf(a)),
                 talks ? "hablar" : "idle", 1.0f, time, folk_color(s->region, k), bp, NULL);
        }
        for (int k = 0; k < 3; k++) {
            float r = 6.0f + 1.2f * (float)k, span = 0.9f;
            FolkPace p = folk_pace(time + (float)k * 5.7f + (float)idx, r * 2.0f * span, 3.0f);
            float a = face + p.at * span;
            Vector3 pos = { plaza.x + cosf(a) * r, 0.0f, plaza.z + sinf(a) * r };
            pos.y = terrain_height(t, pos.x, pos.z);
            float walk = p.dir > 0.0f ? -a : PI - a, look = PI * 0.5f - atan2f(-sinf(a), -cosf(a)); // por el arco; al fuego
            BodyPoseParams bp = { .walk_phase = time * 4.0f + (float)k, .walk = p.walking ? 0.6f : 0.0f };
            folk(folk_id((uint32_t)idx, 6u, (uint32_t)k), GENTE_CIUDADANO, (Region)s->region, false, pos, angle_lerp(walk, look, p.look),
                 p.walking ? "caminar" : "idle", 1.0f, time, folk_color(s->region, k + 1), bp, NULL);
        }
        for (int k = 0; k < 2; k++) { // dos niños que van y vienen mas cerca del fuego, lejos de la ronda y del palacio
            float r = 3.2f + 0.8f * (float)k, span = 0.6f;
            FolkPace p = folk_pace(time + (float)k * 2.3f + (float)idx * 1.7f, r * 2.0f * span, 1.6f);
            float a = face + 0.9f + p.at * span;
            Vector3 pos = { plaza.x + cosf(a) * r, 0.0f, plaza.z + sinf(a) * r };
            pos.y = terrain_height(t, pos.x, pos.z);
            float walk = p.dir > 0.0f ? -a : PI - a, look = PI * 0.5f - atan2f(-sinf(a), -cosf(a));
            BodyPoseParams bp = { .walk_phase = time * 6.0f + (float)k, .walk = p.walking ? 0.6f : 0.0f };
            folk(folk_id((uint32_t)idx, 7u, (uint32_t)k), GENTE_CIUDADANO, (Region)s->region, true, pos, angle_lerp(walk, look, p.look),
                 p.walking ? "caminar" : "idle", 1.0f, time, folk_color(s->region, k + 4), bp, NULL);
        }
    }
}

void ct_draw_camp_folk(uint32_t place, Region rg, const Terrain *t, Vector3 fire, Color guard_cloth, float time) {
    // Del lado de -Z del fuego: el estandarte esta a +X y las monturas atadas, a +Z (world_game.c, draw_tribe).
    for (int k = 0; k < 2; k++) { // dos que charlan junto al fuego, de frente (habla uno por vez)
        float a = 3.6f + (float)k * 0.55f;
        Vector3 pos = { fire.x + cosf(a) * 2.6f, 0.0f, fire.z + sinf(a) * 2.6f };
        pos.y = terrain_height(t, pos.x, pos.z);
        bool talks = ((int)(time / 5.0f) + (int)(place & 7u)) % 2 == k;
        BodyPoseParams bp = { 0 };
        folk(folk_id(place, 20u, (uint32_t)k), GENTE_TRIBU, rg, false, pos, PI * 0.5f - atan2f(-sinf(a), -cosf(a)),
             talks ? "hablar" : "idle", 1.0f, time, folk_color(rg, k + 1), bp, NULL);
    }
    { // quien monta guardia: va y viene por un arco, lejos del fuego, y en cada punta mira afuera
        float r = 8.0f, span = 0.6f;
        FolkPace p = folk_pace(time + (float)(place & 15u), r * 2.0f * span, 4.0f);
        float a = 4.7f + p.at * span;
        Vector3 pos = { fire.x + cosf(a) * r, 0.0f, fire.z + sinf(a) * r };
        pos.y = terrain_height(t, pos.x, pos.z);
        float walk = p.dir > 0.0f ? -a : PI - a, look = PI * 0.5f - atan2f(sinf(a), cosf(a)); // por el arco; afuera
        BodyPoseParams bp = { .walk_phase = time * 4.0f, .walk = p.walking ? 0.6f : 0.0f };
        folk(folk_id(place, 21u, 0u), GENTE_GUERRERO, rg, false, pos, angle_lerp(walk, look, p.look), p.walking ? "caminar" : "idle",
             1.0f, time, guard_cloth, bp, NULL);
    }
    for (int k = 0; k < 2; k++) { // dos niños que van y vienen del otro lado del fuego
        float r = 3.8f + 0.8f * (float)k, span = 0.6f;
        FolkPace p = folk_pace(time * 0.9f + (float)k * 2.9f + (float)(place & 7u), r * 2.0f * span, 1.4f);
        float a = 5.6f + p.at * span;
        Vector3 pos = { fire.x + cosf(a) * r, 0.0f, fire.z + sinf(a) * r };
        pos.y = terrain_height(t, pos.x, pos.z);
        float walk = p.dir > 0.0f ? -a : PI - a, look = PI * 0.5f - atan2f(-sinf(a), -cosf(a));
        BodyPoseParams bp = { .walk_phase = time * 6.0f + (float)k, .walk = p.walking ? 0.6f : 0.0f };
        folk(folk_id(place, 22u, (uint32_t)k), GENTE_TRIBU, rg, true, pos, angle_lerp(walk, look, p.look), p.walking ? "caminar" : "idle",
             1.0f, time, folk_color(rg, k + 3), bp, NULL);
    }
}

void ct_draw_world(const GameActions *ga, Props *props, const Terrain *t, const Player *p, float time, float world_time) {
    const World *w = t ? t->world : NULL;
    if (!w) return;
    g_fires_out = ga->fires_out; // la lluvia apaga tambien los fuegos de los demas
    g_folk_props = props, g_folk_inv = ga->inv, g_folk_eye = p->pos, g_folk_frame++, g_field_frame++;
    int day = clock_day(world_time);
    bool night = clock_is_night(world_time);
    for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX; i++)
        if (dist_xz(w->settlements[i].x, w->settlements[i].z, p->pos.x, p->pos.z) < CITY_DRAW)
            draw_city(ga, props, t, i, p->pos, time, day, night, at_war(ga, w, ga->troop_ref, i));
    for (int i = 0; i < t->murallas; i++) { // los fuertes, con su guarnicion, y las fortalezas derruidas
        const Muralla *m = &t->muralla[i];
        if (m->sitio < 0 || dist_xz(m->x, m->z, p->pos.x, p->pos.z) > CITY_DRAW) continue;
        g_pieces_burnt = w->sites[m->sitio].kind == SITE_QUEMADA;
        draw_pieces(ga, props, m, NULL, 0, false, time);
        g_pieces_burnt = false;
        if (w->sites[m->sitio].kind != SITE_FORT || dist_xz(m->x, m->z, p->pos.x, p->pos.z) > FOLK_DRAW + MURALLA_RECINTO) continue;
        draw_sentries(m, 5, time);
        for (int k = 0; k < m->piezas; k++) { // dos de guardia a la puerta, afuera
            const MurallaPieza *q = &m->pieza[k];
            if (!muralla_es_puerta(q->modulo)) continue;
            float ux = cosf(q->yaw), uz = -sinf(q->yaw), lx = muralla_forma((MurallaModulo)q->modulo)->x1 + 1.2f;
            for (int j = -1; j <= 1; j += 2) {
                float lz = (float)j * 2.2f, gx = q->x + ux * lx - uz * lz, gz = q->z + uz * lx + ux * lz;
                guard(folk_id(0x40000000u + (uint32_t)i, 8u, (uint32_t)(k * 2 + (j > 0))), (Region)q->region,
                      (Vector3){ gx, terrain_height(t, gx, gz), gz }, PI * 0.5f - atan2f(uz, ux), false, time);
            }
        }
    }
    for (int i = 0; i < CITY_FIRES; i++) // los techos que arden
        if (g_fires[i].t > 0.0f && dist_xz(g_fires[i].at.x, g_fires[i].at.z, p->pos.x, p->pos.z) < CITY_DRAW)
            flames(g_fires[i].at, 3.0f * fminf(1.0f, g_fires[i].t / 5.0f), time, 30 + i);
}

// ------------------------------------------------------------------ pruebas
// --asedio: la capital del kanato en guerra (la relacion por el suelo) y el jugador donde se ve:
// «puerta» (afuera, mirando una puerta cerrada), «trepa» (al pie de un tramo de muro: la trepa),
// «escala» (una escala apoyada y el jugador al pie), «fuego» (la puerta ardiendo), «quemada» (la
// puerta quemada y el jugador pasando), «salida» (a 30 m de la muralla: sale la guarnicion),
// «rendicion» y «tomada» (sin guarnicion: se rinde; el jugador en la plaza). «partida»: la expedicion,
// una puerta quemada, una escala y una aldea tomada (la partida de referencia). «expedicion»: la
// expedicion de castigo contra el campamento cercano; «ejercito»: un ejercito delante, en formacion;
// «carro»: un carro de guerra cerca.
void ct_test(GameActions *ga, Combat *cb, Troop *troop, const Props *props, const Terrain *t, Player *p, const char *what, int day, char *log,
             size_t len) {
    const World *w = t ? t->world : NULL;
    int ki = khanate_idx(w);
    if (ki < 0) return;
    ensure(ga, w);
    const Settlement *s = &w->settlements[ki];
    City *c = &ga->cities[ki];
    if (troop && troop->overlord) troop->overlord->relation = -50.0f; // en guerra, y le toca expedicion
    else c->grudge = 85.0f;
    if (!strcmp(what, "expedicion") || !strcmp(what, "partida")) {
        if (!strcmp(what, "partida")) { // la partida de referencia (tests/partidas): ademas, el asedio a medias y una aldea tomada
            c->gates_burnt |= 1 << 2, c->ladders |= 1 << 4, c->besieged = day > 1 ? day - 1 : 1;
            for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX; i++)
                if (w->settlements[i].kind == SETTLE_VILLAGE) {
                    city_take(&ga->cities[i], day > 0 ? day : 1);
                    break;
                }
        }
        c->expedition = 0;
        c->silver = fmaxf(c->silver, 2000.0f);
        punitive(ga, w, troop, day > 0 ? day : 1, log, len);
        return;
    }
    if (!strcmp(what, "ejercito") || !strcmp(what, "carro")) { // delante del jugador, marchando hacia el (o un carro solo, cerca)
        bool one = !strcmp(what, "carro");
        ArmyComp a = { { one ? 0 : 4, one ? 0 : 2, one ? 0 : 2, one ? 0 : 2, one ? 1 : 2 } };
        float d = one ? 9.0f : 34.0f;
        Vector3 from = { p->pos.x + sinf(p->yaw) * d, 0.0f, p->pos.z + cosf(p->yaw) * d };
        cb_spawn_army(cb, t, ki, &a, from, p->pos, false);
        snprintf(log, len, "%s", one ? T("Un carro de guerra del reino.") : T("Un ejército del reino en formación, con sus carros."));
        return;
    }
    if (!strcmp(what, "rendicion") || !strcmp(what, "tomada")) {
        c->soldiers = city_garrison_floor(c, s->kind), c->mercs = 0;
        ct_demand_surrender(ga, cb, t, troop, ki, day, log, len);
        int n;
        const CityLot *lots = ct_lots(ga, t, ki, &n);
        if (n > 0) { // en la plaza, mirando al palacio
            float x = s->x + cosf(lots[0].yaw) * 24.0f, z = s->z + sinf(lots[0].yaw) * 24.0f;
            p->pos = (Vector3){ x, terrain_height(t, x, z), z };
            p->yaw = atan2f(s->x - x, s->z - z);
        }
        return;
    }
    if (!strcmp(what, "trepa") || !strcmp(what, "escala")) { // al pie de un tramo de muro, mirandolo
        int seg = 1;
        bool ladder = !strcmp(what, "escala");
        if (ladder) c->ladders |= 1 << seg;
        p->pos = seg_point(t, s, linea_de(t, ki), seg, ladder ? 4.5f : 1.8f);
        p->yaw = atan2f(s->x - p->pos.x, s->z - p->pos.z);
        snprintf(log, len, "%s", ladder ? T("Una escala apoyada en la muralla: F para subir.") : T("Al pie de la muralla: la trepa (Tab) se engancha en las almenas."));
        return;
    }
    if (!strcmp(what, "trepar")) { // (despues de «trepa») la trepa ya enganchada: a escalar
        Vector3 top, over, to;
        if (ct_wall_ahead(ga, t, p, &top, &over, &to)) ga_climb(ga, p, top, over, to);
        return;
    }
    int g = 0;
    if (!strcmp(what, "fuego")) g_gate_fire[ki][g] = GATE_BURN_SECONDS * 6.0f; // que siga ardiendo para la foto
    if (!strcmp(what, "quemada")) c->gates_burnt |= 1 << g;
    bool sally = !strcmp(what, "salida");
    const CityLine *l = linea_de(t, ki);
    if (sally) { // lejos, de frente: la guarnicion sale por la puerta acodada
        p->pos = gate_spot(t, s, l, g, 30.0f, 0.0f);
        p->yaw = atan2f(s->x - p->pos.x, s->z - p->pos.z);
    } else { // en el pasillo de la puerta acodada, pasando la boca del antemuro, mirando la puerta
        float path[CITY_GATE_PATH][2];
        city_line_gate_path(l, g, path);
        Vector3 door = gate_spot(t, s, l, g, 0.0f, 0.0f);
        float bx = path[2][0] - path[3][0], bz = path[2][1] - path[3][1], x = s->x + path[3][0] + bx * 0.9f, z = s->z + path[3][1] + bz * 0.9f;
        p->pos = (Vector3){ x, terrain_height(t, x, z), z };
        p->yaw = atan2f(door.x - x, door.z - z);
    }
    g_last_ok = false; // un salto: no es un paso
    if (!sally) g_sally_cd[ki] = 120.0f; // que no salga nadie a tapar la puerta
    (void)props;
}
