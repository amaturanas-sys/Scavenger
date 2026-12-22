#include "hazards_game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game/camp_game.h"
#include "game/cave_game.h"
#include "game/fauna_game.h"
#include "game/hud_game.h"
#include "game/input.h"
#include "game/nav_game.h"
#include "raymath.h"
#include "rlgl.h"
#include "sim/clock.h"
#include "ui/theme.h"
#include "sim/lang.h"

#define FAINT_SECONDS 25.0f  // en hipotermia, hasta desmayarse
#define SHARK_WARN 2.5f      // s nadando mar adentro de la linea del tiburon hasta que se ve su aleta
#define SHARK_BITE 11.0f     // ... y hasta que muerde
#define WAKE_FADE 3.5f       // s del fundido al despertar en la playa
#define HOLE_RADIUS 1.4f
#define RESCUE_RANGE 3.0f
#define ESCORT_SPEED 5.5f
#define FIRE_WOOD_ID "utileria.objeto.lena"

static const int QTE_KEYMAP[QTE_KEYS] = { KEY_J, KEY_K, KEY_L, KEY_U, KEY_I, KEY_O };
static const char *QTE_LABELS[QTE_KEYS] = { "J", "K", "L", "U", "I", "O" };

void hz_init(Hazards *hz, unsigned seed) {
    memset(hz, 0, sizeof(*hz));
    hz->seed = seed;
    rng_seed(&hz->rng, seed ^ 0x4A2Du);
    hz->warmth.heat = WARMTH_MAX;
    hz->mud = 1.0f;
    hz->outfit_speed = 1.0f;
    hz->used_day = -1;
    hz->hole_day = -1;
}

bool hz_blocks_input(const Hazards *hz) { return hz->trap != TRAP_NONE || hz->qte.state == QTE_RUNNING; }

float hz_speed_scale(const Hazards *hz) {
    float s = hz->mud * warmth_speed_scale(&hz->warmth) * heat_speed_scale(&hz->heat) * (hz->outfit_speed > 0.0f ? hz->outfit_speed : 1.0f);
    return s * hazard_water_speed(hz->swimming ? WSTEP_SWIM : hz->wading ? WSTEP_WADE : WSTEP_DRY);
}

static float dist2(Vector3 a, Vector3 b) { return Vector2Distance((Vector2){ a.x, a.z }, (Vector2){ b.x, b.z }); }

// ------------------------------------------------------------------- terreno
// Que socavon hay bajo (x, z) hoy, si hay. out recibe el socavon.
static SinkKind sinkhole_at(const Hazards *hz, const Terrain *t, int day, float x, float z, Sinkhole *out) {
    int cx = (int)floorf(x / SINK_CELL), cz = (int)floorf(z / SINK_CELL);
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            Sinkhole s;
            if (!hazard_sinkhole_cell(hz->seed, day, cx + dx, cz + dz, &s)) continue;
            // El bioma decide si existe: arena movediza en el desierto, socavon en la nieve del glaciar.
            SinkKind kind = SINK_NONE;
            if (biome_desert(hz->seed, s.x, s.z) > 0.6f) kind = SINK_QUICKSAND;
            else if (terrain_height(t, s.x, s.z) > t->look.snowline - 2.0f) kind = SINK_SNOW;
            if (kind == SINK_NONE) continue;
            if (Vector2Distance((Vector2){ x, z }, (Vector2){ s.x, s.z }) > s.radius + 2.5f) continue;
            *out = s;
            return kind;
        }
    return SINK_NONE;
}

// En un agujero del hielo: uno que se rompio, o uno abierto para pescar (src/game/fauna_game.c).
static bool in_hole(const Hazards *hz, const GameActions *ga, Vector3 p) {
    for (int i = 0; i < hz->hole_count; i++)
        if (dist2(hz->holes[i], p) < HOLE_RADIUS) return true;
    for (int i = 0; i < ga->ice_hole_count; i++)
        if (dist2(ga->ice_holes[i], p) < ICE_HOLE_RADIUS) return true;
    return false;
}

static void add_hole(Hazards *hz, Vector3 p) {
    if (hz->hole_count < HZ_MAX_HOLES) hz->holes[hz->hole_count++] = p;
}

static Npc *npc_for(GameActions *ga, const Troop *troop, int member_id) {
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++)
        if (ga->npcs[i].member_id == member_id) return &ga->npcs[i];
    return NULL;
}

static void dismount(GameActions *ga) {
    if (ga->mounted < 0) return;
    ga->animals[ga->mounted].ridden = false;
    ga->mounted = -1;
}

// Pierde lo que lleva y el arma de la mano derecha (se hunden).
static void lose_gear(GameActions *ga, char *what, size_t len) {
    what[0] = '\0';
    if (ga->hands.carried[0]) {
        snprintf(what, len, "%s", T("lo que cargabas"));
        ga->hands.carried[0] = '\0';
    }
    if (hands_out(&ga->hands, HAND_RIGHT)) { // el arma en la mano (la enfundada no se pierde)
        snprintf(what, len, "%s", what[0] ? T("lo que cargabas y tu arma") : T("tu arma"));
        memset(&ga->hands.right, 0, sizeof(ga->hands.right));
    }
}

// ------------------------------------------------------------------- trampas
static void start_self_trap(Hazards *hz, TrapKind kind, Player *p, GameActions *ga, const Troop *troop, char *log,
                            size_t len) {
    hz->trap = kind;
    hz->trap_pos = p->pos;
    hz->sink_depth = 0.0f;
    hz->qte_rescue = false;
    dismount(ga);
    // Un companero de la escolta cerca te tiende la mano: el desafio es mas facil.
    hz->helper = 0;
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
        const Npc *n = &ga->npcs[i];
        if (n->escort && troop->members[i].status == STATUS_ACTIVE && n->member_id != hz->victim &&
            dist2(n->pos, p->pos) < 8.0f) {
            hz->helper = n->member_id;
            break;
        }
    }
    int keys = kind == TRAP_ICE ? 7 : kind == TRAP_SNOW ? 6 : 8;
    float per = kind == TRAP_SNOW ? 1.3f : 1.15f;
    int miss = 2;
    if (hz->helper) keys -= 2, per += 0.25f, miss++;
    qte_start(&hz->qte, &hz->rng, keys, per, miss);
    const Member *h = hz->helper ? troop_find((Troop *)troop, hz->helper) : NULL;
    const char *what = kind == TRAP_ICE ? T("¡El hielo se rompió bajo tus pies!")
                       : kind == TRAP_SNOW ? T("¡Caíste en un socavón de nieve!")
                                           : T("¡Arena movediza! Te hundes.");
    if (h) snprintf(log, len, T("%s %s te tiende la lanza."), what, h->name);
    else snprintf(log, len, "%s", what);
}

// Sale del agujero hacia atras (de donde venia) o fuera del socavon.
static void climb_out(Hazards *hz, Player *p, const Terrain *t, float away) {
    float back = p->yaw + PI;
    p->pos.x = hz->trap_pos.x + sinf(back) * away;
    p->pos.z = hz->trap_pos.z + cosf(back) * away;
    float ground = terrain_height(t, p->pos.x, p->pos.z);
    p->pos.y = fmaxf(ground, terrain_water(t, p->pos.x, p->pos.z));
    p->vy = 0.0f;
    p->grounded = true;
}

static void hurt(Hazards *hz, float dmg, WoundKind kind, int part) {
    if (hz->body) health_hit(hz->body, &hz->rng, dmg, kind, part);
}

// ------------------------------------------------------------------ el tiburon
// La playa mas cercana tierra adentro (hacia el centro del mundo): el primer suelo seco, unos pasos mas alla.
static Vector3 beach_point(const Terrain *t, Vector3 from) {
    float d = sqrtf(from.x * from.x + from.z * from.z) + 1e-3f, dx = -from.x / d, dz = -from.z / d;
    for (float r = 0.0f; r < 900.0f; r += 2.0f) {
        float x = from.x + dx * r, z = from.z + dz * r;
        if (terrain_water_step(t, x, z) != WSTEP_DRY) continue;
        x += dx * 3.0f, z += dz * 3.0f;
        if (terrain_water_step(t, x, z) != WSTEP_DRY || terrain_near_feature(t, x, z, 1.5f)) continue; // no adentro de una roca
        return (Vector3){ x, terrain_body_y(t, x, z, -1e9f), z };
    }
    return (Vector3){ 0.0f, terrain_height(t, 0.0f, 22.0f), 22.0f }; // no deberia pasar: el campamento
}

// La mordida (docs/AGUA.md, fase 5): el jugador nunca muere. Lo deja herido en una pierna, con secuelas, y
// despierta en la playa (la herida, cerrada por la sal: no sangra).
static void shark_bite(Hazards *hz, Player *p, GameActions *ga, const Terrain *t, char *log, size_t len) {
    dismount(ga);
    Health *h = hz->body;
    if (h) {
        health_hit(h, &hz->rng, 30.0f, WOUND_BITE, rng_float(&hz->rng) < 0.5f ? PART_THIGH_L : PART_THIGH_R);
        health_treat(h);
        for (int i = 0; i < h->wound_count; i++) h->wounds[i].bleeding = false;
        h->hp = fmaxf(h->hp, 0.3f * h->hp_max), h->blood = fmaxf(h->blood, 0.55f), h->down = false, h->dead = false; // nunca muere
        health_add_sequela(h, SEQUELA_BITE);
    }
    p->pos = beach_point(t, p->pos);
    p->vy = 0.0f;
    hz->shark = 0.0f, hz->wake_fade = WAKE_FADE;
    hz->warmth.wet = 1.0f;
    snprintf(log, len, "%s", T("¡El tiburón te muerde! Despiertas en la playa, herido y con secuelas."));
}

// Mar adentro de su linea, la aleta aparece, da vueltas cada vez mas cerca y, si sigues ahi, muerde. Al volver
// hacia la costa, se aleja.
static void update_shark(Hazards *hz, const Terrain *t, Player *p, GameActions *ga, float dt, char *log, size_t len) {
    if (hz->wake_fade > 0.0f) {
        float was = hz->wake_fade;
        hz->wake_fade = fmaxf(0.0f, hz->wake_fade - dt);
        if (was > 0.6f && hz->wake_fade <= 0.6f) // ya despierto: lo que dejo la mordida
            snprintf(log, len, "%s", T("Las secuelas no se curan solas: un curandero o un druida del campamento."));
    }
    float open = hz->swimming && hz->trap == TRAP_NONE ? world_open_sea(t->world, p->pos.x, p->pos.z) : -1.0f;
    float before = hz->shark;
    if (open > 0.0f) hz->shark += dt;
    else hz->shark = fmaxf(0.0f, hz->shark - 2.0f * dt);
    if (before < SHARK_WARN && hz->shark >= SHARK_WARN)
        snprintf(log, len, "%s", T("Una aleta gris corta el agua a tu alrededor. ¡Vuelve hacia la orilla!"));
    float close = Clamp((hz->shark - SHARK_WARN) / (SHARK_BITE - SHARK_WARN), 0.0f, 1.0f);
    hz->shark_ang += dt * (0.55f + 0.9f * close); // da vueltas, cada vez mas rapido
    float r = 16.0f - 13.0f * close;
    float x = p->pos.x + cosf(hz->shark_ang) * r, z = p->pos.z + sinf(hz->shark_ang) * r;
    hz->shark_pos = (Vector3){ x, terrain_water(t, x, z), z };
    if (hz->shark >= SHARK_BITE) shark_bite(hz, p, ga, t, log, len);
}

static void resolve_self(Hazards *hz, bool won, Player *p, GameActions *ga, const Terrain *t, int day, char *log,
                         size_t len) {
    char lost[48];
    // Las caidas dejan marcas: golpes contra el hielo, una pierna torcida en el socavon.
    if (hz->trap == TRAP_ICE && !won) hurt(hz, 12.0f, WOUND_BRUISE, PART_RANDOM);
    if (hz->trap == TRAP_SNOW) hurt(hz, won ? 6.0f : 34.0f, WOUND_BRUISE, rng_range(&hz->rng, 2) ? PART_SHIN_L : PART_SHIN_R);
    switch (hz->trap) {
    case TRAP_ICE:
        hz->warmth.wet = 1.0f;
        if (won) {
            hz->warmth.heat = fmaxf(0.0f, hz->warmth.heat - 20.0f);
            snprintf(log, len, "%s", T("Saliste del agua helada. Estás empapado: busca un fuego."));
        } else {
            hz->warmth.heat = fminf(hz->warmth.heat, 5.0f);
            lose_gear(ga, lost, sizeof(lost));
            snprintf(log, len, T("Saliste a duras penas, helado%s%s."), lost[0] ? T("; se hundió ") : "", lost);
        }
        climb_out(hz, p, t, 2.6f);
        break;
    case TRAP_SNOW:
        hz->warmth.heat = fmaxf(0.0f, hz->warmth.heat - (won ? 8.0f : 30.0f));
        snprintf(log, len, "%s", won ? T("Trepaste fuera del socavón.") : T("Tardaste en salir del socavón: el frío te caló."));
        climb_out(hz, p, t, 4.5f);
        break;
    case TRAP_QUICKSAND:
        if (won) {
            snprintf(log, len, "%s", T("Te arrastraste fuera de la arena movediza."));
        } else {
            lose_gear(ga, lost, sizeof(lost));
            snprintf(log, len, T("Escapaste de la arena%s%s."), lost[0] ? T(", pero se tragó ") : "", lost);
        }
        climb_out(hz, p, t, 4.5f);
        break;
    default: break;
    }
    if (hz->trap == TRAP_SNOW || hz->trap == TRAP_QUICKSAND) { // este socavon ya no atrapa hoy
        hz->used_x = hz->trap_pos.x;
        hz->used_z = hz->trap_pos.z;
        hz->used_day = day;
    }
    hz->trap = TRAP_NONE;
    hz->helper = 0;
}

static void start_rescue(Hazards *hz, const Troop *troop, char *log, size_t len) {
    hz->qte_rescue = true;
    int keys = hz->victim_trap == TRAP_QUICKSAND ? 9 : 8;
    qte_start(&hz->qte, &hz->rng, keys, 1.1f, 2);
    const Member *m = troop_find((Troop *)troop, hz->victim);
    snprintf(log, len, T("Tiras de %s: ¡no lo sueltes!"), m ? m->name : T("tu compañero"));
}

static void resolve_rescue(Hazards *hz, bool won, GameActions *ga, Troop *troop, const Terrain *t, const Player *p,
                           char *log, size_t len) {
    hz->qte_rescue = false;
    Member *m = troop_find(troop, hz->victim);
    if (!won) {
        hz->victim_timer = fmaxf(1.0f, hz->victim_timer - 10.0f);
        snprintf(log, len, T("Se te escapa %s de las manos. ¡Inténtalo otra vez (F)!"), m ? m->name : "");
        return;
    }
    Npc *n = npc_for(ga, troop, hz->victim);
    if (n) { // lo deja junto al jugador, en suelo firme
        n->sunk = 0.0f;
        n->pos = (Vector3){ p->pos.x + 1.2f, 0.0f, p->pos.z };
        n->pos.y = fmaxf(terrain_height(t, n->pos.x, n->pos.z), terrain_water(t, n->pos.x, n->pos.z));
    }
    troop_adjust_morale(troop, 3.0f);
    snprintf(log, len, T("¡Salvaste a %s! La tribu lo celebra (moral +3)."), m ? m->name : T("tu compañero"));
    hz->victim = 0;
}

static void victim_trapped(Hazards *hz, const Troop *troop, int member_id, TrapKind kind, char *log, size_t len) {
    if (hz->victim) return;
    hz->victim = member_id;
    hz->victim_trap = kind;
    hz->victim_timer = kind == TRAP_ICE ? 45.0f : kind == TRAP_QUICKSAND ? 40.0f : 60.0f;
    const Member *m = troop_find((Troop *)troop, member_id);
    const char *where = kind == TRAP_ICE ? T("cayó al agua helada") : kind == TRAP_SNOW ? T("cayó en un socavón") : T("se hunde en la arena");
    snprintf(log, len, T("¡%s %s! Acércate y pulsa F."), m ? m->name : T("Un compañero"), where);
}

// -------------------------------------------------------------------- escolta
static void toggle_escort(Hazards *hz, GameActions *ga, const Troop *troop, const Player *p, float reach, char *log,
                          size_t len) {
    if (hz->escort_on) {
        for (int i = 0; i < TROOP_MAX; i++) // la tribu en marcha (migrando) sigue en la columna
            if (ga->npcs[i].member_id != hz->victim && !(i < troop->count && cg_marching(ga, &troop->members[i]))) ga->npcs[i].escort = false;
        hz->escort_on = false;
        snprintf(log, len, "%s", T("La escolta vuelve al campamento."));
        return;
    }
    char names[64] = "";
    int picked = 0;
    for (int k = 0; k < HZ_ESCORT; k++) {
        int best = -1;
        float best_d = reach;
        for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
            const Npc *n = &ga->npcs[i];
            if (troop->members[i].status != STATUS_ACTIVE || n->escort || n->project >= 0 || n->job >= 0 || ga_away(ga, &troop->members[i])) continue;
            float d = dist2(n->pos, p->pos);
            if (d < best_d) best_d = d, best = i;
        }
        if (best < 0) break;
        ga->npcs[best].escort = true;
        size_t l = strlen(names);
        snprintf(names + l, sizeof(names) - l, "%s%s", picked ? T(" y ") : "", troop->members[best].name);
        picked++;
    }
    hz->escort_on = picked > 0;
    if (picked) snprintf(log, len, T("Te acompañan %s (Y: volver)."), names);
    else snprintf(log, len, "%s", T("No hay nadie libre cerca para acompañarte."));
}

static void update_escort(Hazards *hz, GameActions *ga, Troop *troop, const Terrain *t, const Player *p, int day,
                          float dt, bool roll, char *log, size_t len) {
    int k = 0;
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
        Npc *n = &ga->npcs[i];
        if (!n->escort) continue;
        if (troop->members[i].status != STATUS_ACTIVE) {
            n->escort = false;
            continue;
        }
        int slot = k++;
        if (troop->members[i].health.down || n->fighting) continue; // abatido o peleando: no sigue al jugador
        if (n->member_id == hz->victim) { // atrapado: no se mueve, hundido
            float ground = terrain_height(t, n->pos.x, n->pos.z);
            n->pos.y = (hz->victim_trap == TRAP_ICE ? terrain_water(t, n->pos.x, n->pos.z) : ground) - 1.0f;
            n->moving = false;
            continue;
        }
        // Detras del jugador, de a dos por fila.
        float side = slot % 2 == 0 ? 1.3f : -1.3f, back = 2.2f + (float)(slot / 2) * 1.8f;
        Vector3 to = { p->pos.x - sinf(p->yaw) * back + cosf(p->yaw) * side, p->pos.y, // (a su altura: en un puente, arriba)
                       p->pos.z - cosf(p->yaw) * back - sinf(p->yaw) * side };
        float d = dist2(n->pos, to);
        n->moving = d > 0.6f;
        float speed = 0.0f;
        if (n->moving) {
            speed = fminf(ESCORT_SPEED * pack_speed((PackSize)troop->members[i].pack), d * 2.0f); // la mochila grande frena
            speed *= hazard_water_speed(terrain_water_step_at(t, n->pos.x, n->pos.z, n->pos.y)); // y el agua (no en un puente)
            float x0 = n->pos.x, z0 = n->pos.z;
            ng_step(n, &n->pos, to, 0.35f, speed, dt, NULL); // rodea lo que hay y esquiva (src/game/nav_game.h)
            terrain_deck_step(t, x0, z0, n->pos.y, &n->pos.x, &n->pos.z); // en un puente, no se cae por un costado
            float mx = n->pos.x - x0, mz = n->pos.z - z0;
            n->yaw = mx * mx + mz * mz > 1e-8f ? atan2f(mx, mz) : atan2f(to.x - n->pos.x, to.z - n->pos.z);
        } else {
            ng_agent(n, n->pos, 0.0f, 0.0f, 0.35f); // en su lugar: que lo esquiven
        }
        n->pos.y = terrain_body_y(t, n->pos.x, n->pos.z, n->pos.y);
        if (!roll || hz->victim) continue;
        // La escolta tambien puede romper el hielo o pisar un socavon.
        bool over_water = terrain_water(t, n->pos.x, n->pos.z) > terrain_height(t, n->pos.x, n->pos.z) + 0.25f;
        float nice = terrain_ice(t, n->pos.x, n->pos.z);
        if (over_water && hazard_ice_walkable(nice)) {
            if (in_hole(hz, ga, n->pos) || rng_float(&hz->rng) < hazard_ice_break_chance(nice, speed, 1.0f) * 0.5f) {
                add_hole(hz, n->pos);
                victim_trapped(hz, troop, n->member_id, TRAP_ICE, log, len);
            }
            continue;
        }
        Sinkhole s;
        SinkKind kind = sinkhole_at(hz, t, day, n->pos.x, n->pos.z, &s);
        if (kind != SINK_NONE && dist2(n->pos, (Vector3){ s.x, 0, s.z }) < s.radius &&
            !(hz->used_day == day && fabsf(hz->used_x - s.x) < 0.1f))
            victim_trapped(hz, troop, n->member_id, kind == SINK_SNOW ? TRAP_SNOW : TRAP_QUICKSAND, log, len);
    }
    if (k == 0) hz->escort_on = false;
}

// La tribu que anda cerca del jugador (la escolta va aparte: update_escort) tambien puede romper el hielo; el que
// cae espera a que lo saquen (F junto a el), y mientras tanto no se mueve (Npc.sunk).
static void update_tribe_ice(Hazards *hz, GameActions *ga, Troop *troop, const Terrain *t, const Player *p, bool roll, char *log,
                             size_t len) {
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++) { // el atrapado no se mueve; los demas, si
        Npc *n = &ga->npcs[i];
        if (n->member_id != hz->victim) n->sunk = 0.0f;
    }
    if (!roll || hz->victim) return;
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
        Npc *n = &ga->npcs[i];
        const Member *m = &troop->members[i];
        if (n->escort || !n->moving || m->status != STATUS_ACTIVE || n->member_id != m->id || ga_away(ga, m) || dist2(n->pos, p->pos) > 80.0f)
            continue;
        float ice = terrain_ice(t, n->pos.x, n->pos.z);
        if (terrain_water(t, n->pos.x, n->pos.z) < terrain_height(t, n->pos.x, n->pos.z) + WADE_ANKLE || !hazard_ice_walkable(ice)) continue;
        if (in_hole(hz, ga, n->pos) || rng_float(&hz->rng) < hazard_ice_break_chance(ice, 2.6f, 1.0f) * 0.5f) {
            add_hole(hz, n->pos);
            victim_trapped(hz, troop, n->member_id, TRAP_ICE, log, len);
            return;
        }
    }
}

// ----------------------------------------------------------------------- frio
static float fire_warmth(const Props *props, Vector3 camp_fire, bool camp_lit, Vector3 p) {
    float best = 0.0f;
    struct { const char *id; float reach; } fires[] = {
        { "estructura.campamento.fogata", 6.0f },       { "estructura.campamento.hoguera", 10.0f },
        { "estructura.campamento.horno_cocina", 3.0f },  { "estructura.campamento.horno_bronce", 4.0f },
        { "estructura.campamento.horno_acero", 4.0f },
    };
    float d = dist2(camp_fire, p);
    if (camp_lit && d < 6.0f) best = 30.0f * (1.0f - d / 6.0f);
    for (int i = 0; i < props->count; i++)
        for (size_t f = 0; f < sizeof(fires) / sizeof(fires[0]); f++) {
            if (strcmp(props->items[i].item->id, fires[f].id) != 0) continue;
            float df = dist2(props->items[i].pos, p);
            if (df < fires[f].reach) best = fmaxf(best, 30.0f * (1.0f - df / fires[f].reach));
        }
    return best;
}

// ---------------------------------------------------------------- principal
void hz_update(Hazards *hz, const Climate *c, const Terrain *t, Player *p, GameActions *ga, const Props *props,
               Troop *troop, Vector3 camp_fire, float world_time, float dt, char *log, size_t log_len) {
    int day = clock_day(world_time);
    if (hz->hole_day != day) { // el hielo se cierra durante la noche
        hz->hole_count = 0;
        hz->hole_day = day;
    }
    if (ga->ice_hole_day != day + 1 || (unsigned)ga->ice_hole_count > GA_ICE_HOLES) // tambien los de pescar
        ga->ice_hole_count = 0, ga->ice_hole_day = day + 1;
    hz->ice_roll += dt;
    bool roll = hz->ice_roll >= 0.5f; // tiradas de riesgo dos veces por segundo
    if (roll) hz->ice_roll = 0.0f;

    // Y sola (al soltarla) llama o despide a la escolta; Y+1, Y+2, Y+3: atacar, defender, seguir.
    static bool chord;
    if (input_action_pressed(KA_ESCORT)) chord = false;
    if (input_action_down(KA_ESCORT))
        for (int k = 0; k < ORDER_COUNT; k++)
            if (IsKeyPressed(KEY_ONE + k)) ga_escort_order(ga, k, log, log_len), chord = true;
    if (input_action_released(KA_ESCORT) && !chord && hz->trap == TRAP_NONE) toggle_escort(hz, ga, troop, p, 60.0f, log, log_len);
    update_escort(hz, ga, troop, t, p, day, dt, roll, log, log_len);
    update_tribe_ice(hz, ga, troop, t, p, roll, log, log_len);

    // Minijuego en curso.
    if (hz->qte.state == QTE_RUNNING) {
        for (int k = 0; k < QTE_KEYS; k++)
            if (IsKeyPressed(QTE_KEYMAP[k])) qte_press(&hz->qte, k);
        qte_update(&hz->qte, dt);
        if (hz->qte.state != QTE_RUNNING) {
            bool won = hz->qte.state == QTE_WON;
            if (hz->qte_rescue) resolve_rescue(hz, won, ga, troop, t, p, log, log_len);
            else resolve_self(hz, won, p, ga, t, day, log, log_len);
        }
    }

    // Companero atrapado: el tiempo corre. No se mueve de donde cayo (hundido: en el agua, con la cabeza afuera).
    if (hz->victim) {
        Npc *vn = npc_for(ga, troop, hz->victim);
        if (!hz->qte_rescue || hz->qte.state != QTE_RUNNING) hz->victim_timer -= dt;
        if (vn) {
            vn->sunk = fmaxf(hz->victim_timer, 0.1f);
            vn->moving = false;
            if (hz->victim_trap == TRAP_ICE) // con la cabeza afuera
                vn->pos.y = fmaxf(terrain_height(t, vn->pos.x, vn->pos.z), terrain_water(t, vn->pos.x, vn->pos.z) - 1.0f);
        }
        if (hz->victim_timer <= 0.0f || !vn) {
            Member *m = troop_find(troop, hz->victim);
            const char *how = hz->victim_trap == TRAP_ICE ? T("se ahogó bajo el hielo")
                              : hz->victim_trap == TRAP_SNOW ? T("murió de frío en el socavón")
                                                             : T("desapareció en la arena");
            if (m) snprintf(log, log_len, T("%s %s. La tribu está de luto (moral -6)."), m->name, how);
            troop_mourn(troop, hz->victim, 6.0f);
            if (vn) vn->escort = false, vn->sunk = 0.0f;
            hz->victim = 0;
            if (hz->qte_rescue) hz->qte.state = QTE_IDLE, hz->qte_rescue = false;
        } else if (hz->trap == TRAP_NONE && hz->qte.state != QTE_RUNNING && dist2(vn->pos, p->pos) < RESCUE_RANGE &&
                   input_action_pressed(KA_INTERACT)) {
            start_rescue(hz, troop, log, log_len);
        }
    }

    // Atrapado: hundido hasta que se resuelva el minijuego.
    if (hz->trap != TRAP_NONE) {
        if (hz->trap == TRAP_QUICKSAND) hz->sink_depth = fminf(1.3f, hz->sink_depth + dt * 0.06f);
        p->pos = hz->trap_pos;
        p->vy = 0.0f;
        p->draw_lift = hz->trap == TRAP_ICE ? -1.0f : hz->trap == TRAP_SNOW ? -1.4f : -0.5f - hz->sink_depth;
        if (hz->trap == TRAP_ICE) hz->warmth.wet = 1.0f;
    }

    // Terreno bajo los pies: hielo, vadeo, nado, barro (sobre un puente o un muelle, en seco).
    float ground = terrain_ground(t, p->pos.x, p->pos.z, p->pos.y, 0.6f);
    float water = terrain_water(t, p->pos.x, p->pos.z), ice = terrain_ice(t, p->pos.x, p->pos.z);
    bool over_water = water > ground + 0.25f;
    hz->on_ice = hz->wading = hz->swimming = false;
    if (hz->trap == TRAP_NONE && over_water && !ga->climbing) {
        if (hazard_ice_walkable(ice)) {
            hz->on_ice = true;
            if (p->pos.y < water) {
                p->pos.y = water;
                p->vy = 0.0f;
                p->grounded = true;
            }
            float speed = p->moving ? (p->stance == STANCE_RUN ? 7.5f : 4.0f) * p->speed_scale : 0.0f;
            float load = ga->mounted >= 0 ? 2.5f : 1.0f;
            if (p->grounded &&
                (in_hole(hz, ga, p->pos) || (roll && rng_float(&hz->rng) < hazard_ice_break_chance(ice, speed, load) * 0.5f))) {
                add_hole(hz, p->pos);
                start_self_trap(hz, TRAP_ICE, p, ga, troop, log, log_len);
            }
        } else if (water - ground < 1.2f) {
            hz->wading = true;
            hz->warmth.wet = fminf(1.0f, hz->warmth.wet + dt / 3.0f);
        } else {
            hz->swimming = true;
            hz->warmth.wet = 1.0f;
            float float_y = water - 1.25f;
            if (p->pos.y < float_y) {
                p->pos.y = float_y;
                p->vy = 0.0f;
                p->grounded = true;
            }
        }
    }
    update_shark(hz, t, p, ga, dt, log, log_len); // el mar abierto (docs/AGUA.md, fase 5)
    float desert = biome_desert(hz->seed, p->pos.x, p->pos.z);
    hz->mud = desert > 0.5f || over_water ? 1.0f : hazard_mud_scale(c->wetness, c->snow_cover);

    // Socavones ocultos: una pista sutil al acercarse; pisarlo atrapa.
    Sinkhole s;
    SinkKind kind = hz->trap == TRAP_NONE ? sinkhole_at(hz, t, day, p->pos.x, p->pos.z, &s) : SINK_NONE;
    bool used = kind != SINK_NONE && hz->used_day == day && fabsf(hz->used_x - s.x) < 0.1f && fabsf(hz->used_z - s.z) < 0.1f;
    hz->danger = kind != SINK_NONE && !used;
    if (hz->danger) {
        hz->danger_pos = (Vector3){ s.x, terrain_height(t, s.x, s.z), s.z };
        hz->danger_radius = s.radius;
        hz->danger_kind = kind;
        if (dist2(p->pos, hz->danger_pos) < s.radius && p->grounded && !ga->climbing) {
            hz->trap_pos = p->pos;
            start_self_trap(hz, kind == SINK_SNOW ? TRAP_SNOW : TRAP_QUICKSAND, p, ga, troop, log, log_len);
            hz->trap_pos = hz->danger_pos; // al centro del socavon
            hz->used_x = s.x, hz->used_z = s.z, hz->used_day = day;
        }
    }

    // Frio y calor: sensacion termica con la ropa que lleva, el sol y el fuego.
    // Disuelto o migrado, el fogon del campamento inicial quedo apagado: calienta el que arman al
    // plantarlo (un objeto mas). En marcha no hay yurtas que corten el viento.
    bool camp_lit = ga->camps[0].used && !ga->camps[0].moved, marching = ga->camps[0].used && ga->camps[0].migrating;
    hz->fire = ga->fires_out ? 0.0f : fire_warmth(props, camp_fire, camp_lit, p->pos); // apagados por la lluvia, no calientan
    float shelter = !marching && dist2(p->pos, camp_fire) < 14.0f ? 6.0f : 0.0f; // las yurtas cortan el viento
    float torch = ga->torch_lit && !ga->hands.sheathed ? 4.0f : 0.0f;
    float wind = c->wind * (shelter > 0.0f ? 0.5f : 1.0f);
    float sun_h = clock_sun_height(world_time);
    // En lo alto hace mas frio (el altiplano, las cumbres): unos 7 grados cada 100 m sobre el llano.
    hz->temp_here = local_temperature(c->temperature, sun_h, desert) - fmaxf(0.0f, p->pos.y - t->plain) * 0.07f;
    bool shade_here = shelter > 0.0f || hz->wading || hz->swimming; // a la sombra de las yurtas o en el agua
    hz->sun = shade_here ? 0.0f : sun_strength(sun_h, c->clouds, desert);
    hz->feels = apparel_feels_like(hz->temp_here, wind, hz->warmth.wet, hz->sun, &ga->outfit, shelter + torch, hz->fire);
    hz->outfit_speed = outfit_speed_scale(&ga->outfit);
    warmth_update(&hz->warmth, hz->feels, c->rain * apparel_wet_scale(&ga->outfit), hz->fire > 5.0f, dt);
    heat_update(&hz->heat, hz->feels, hz->warmth.wet, shade_here, dt);
    if (ga->warmth_boost > 0.0f) { // el calor del ambar
        hz->warmth.heat = fminf(100.0f, hz->warmth.heat + ga->warmth_boost);
        ga->warmth_boost = 0.0f;
    }
    if (hz->trap == TRAP_ICE) hz->warmth.heat = fmaxf(0.0f, hz->warmth.heat - 1.5f * dt); // el agua helada quema

    // Hipotermia: congela manos y pies; tras unos segundos, desmayo y la tribu lo lleva al fuego.
    if (warmth_level(&hz->warmth) == COLD_HYPOTHERMIA && hz->trap == TRAP_NONE) {
        hz->frost_timer += dt;
        if (hz->frost_timer > 10.0f) {
            hz->frost_timer = 0.0f;
            hurt(hz, 5.0f, WOUND_FROSTBITE, health_random_limb(&hz->rng));
        }
        hz->faint_timer += dt;
        if (hz->faint_timer > FAINT_SECONDS) {
            dismount(ga);
            bool column = ga_marching(ga) >= 0; // en marcha, la columna te atiende ahi mismo
            if (!column) p->pos = (Vector3){ camp_fire.x + 2.5f, terrain_height(t, camp_fire.x + 2.5f, camp_fire.z), camp_fire.z };
            p->vy = 0.0f;
            hz->warmth.heat = 35.0f;
            hz->warmth.wet = 0.0f;
            hz->faint_timer = 0.0f;
            troop_adjust_morale(troop, -3.0f);
            snprintf(log, log_len, "%s", column ? T("Te desmayaste de frío; en la columna te abrigaron (moral -3).")
                                                : T("Te desmayaste de frío; la tribu te llevó junto al fuego (moral -3)."));
        }
    } else {
        hz->faint_timer = 0.0f;
    }
    // Golpe de calor: tras unos segundos, desmayo y la tribu lo lleva a la sombra del campamento.
    if (heat_level(&hz->heat) == HEAT_STROKE && hz->trap == TRAP_NONE) {
        hz->heat_faint += dt;
        if (hz->heat_faint > FAINT_SECONDS) {
            dismount(ga);
            bool column = ga_marching(ga) >= 0; // en marcha, la columna te atiende ahi mismo
            if (!column) p->pos = (Vector3){ camp_fire.x - 3.0f, terrain_height(t, camp_fire.x - 3.0f, camp_fire.z), camp_fire.z };
            p->vy = 0.0f;
            hz->heat.load = 40.0f;
            hz->heat_faint = 0.0f;
            troop_adjust_morale(troop, -3.0f);
            snprintf(log, log_len, "%s", column ? T("Te desmayaste por el calor; en la columna te dieron sombra (moral -3). Cúbrete del sol y bebe.")
                                                : T("Te desmayaste por el calor; la tribu te llevó a la sombra (moral -3). Cúbrete del sol y bebe."));
        }
    } else {
        hz->heat_faint = 0.0f;
    }
}

void hz_update_cave(Hazards *hz, const Climate *c, const Terrain *t, const Player *p, GameActions *ga, float world_time, float dt) {
    // El de afuera, en la boca (como en hz_update), y desde el el de adentro, con el calor de la llama mas cercana.
    float outside = local_temperature(c->temperature, clock_sun_height(world_time), biome_desert(hz->seed, p->pos.x, p->pos.z)) -
                    fmaxf(0.0f, p->pos.y - t->plain) * 0.07f;
    float fire = 0.0f, torch = ga->torch_lit && !ga->hands.sheathed ? 4.0f : 0.0f;
    hz->temp_here = cv_air(outside, &fire);
    hz->fire = fire;
    hz->sun = 0.0f, hz->mud = 1.0f, hz->danger = false;
    hz->on_ice = hz->wading = hz->swimming = false;
    hz->feels = apparel_feels_like(hz->temp_here, 0.0f, hz->warmth.wet, 0.0f, &ga->outfit, torch, fire);
    float before = hz->warmth.heat;
    warmth_update(&hz->warmth, hz->feels, 0.0f, fire > 5.0f, dt);
    hz->warmth.heat = fmaxf(hz->warmth.heat, before); // la roca abriga: adentro no se pierde calor
    heat_update(&hz->heat, hz->feels, hz->warmth.wet, true, dt);
    if (ga->warmth_boost > 0.0f) { // el calor del ambar
        hz->warmth.heat = fminf(100.0f, hz->warmth.heat + ga->warmth_boost);
        ga->warmth_boost = 0.0f;
    }
}

void hz_new_day(Hazards *hz, const Climate *c, GameActions *ga, const Props *props, Troop *troop, char *log,
                size_t log_len) {
    (void)hz;
    if (c->temp_mean >= 0.0f) return;
    // Cada fuego del campamento gasta lena en las noches heladas (el doble con frio extremo).
    int fires = ga->camps[0].used && !ga->camps[0].moved ? 1 : 0; // el fogon del campamento inicial (si sigue encendido)
    for (int i = 0; i < props->count; i++) {
        const char *id = props->items[i].item->id;
        if (!strcmp(id, "estructura.campamento.fogata")) fires += 1;
        else if (!strcmp(id, "estructura.campamento.hoguera")) fires += 2;
    }
    int need = fires * (c->temp_mean < -10.0f ? 2 : 1);
    int have = stock_count(&ga->camps[0].stock, FIRE_WOOD_ID);
    if (have >= need) {
        stock_take(&ga->camps[0].stock, FIRE_WOOD_ID, need);
        return;
    }
    if (have > 0) stock_take(&ga->camps[0].stock, FIRE_WOOD_ID, have);
    troop_adjust_morale(troop, -4.0f);
    snprintf(log, log_len, T("Noche helada: faltó leña (%d de %d). La tribu pasó frío (moral -4)."), have, need);
}

// ------------------------------------------------------------------ dibujo
// La aleta del tiburon: un triangulo gris oscuro que corta el agua, con su estela blanca, en la direccion en que da
// vueltas. Aparece de a poco.
static void draw_shark_fin(const Hazards *hz, float time) {
    float show = Clamp((hz->shark - SHARK_WARN + 0.6f) / 0.6f, 0.0f, 1.0f);
    if (show <= 0.0f) return;
    Vector3 c = hz->shark_pos;
    float a = hz->shark_ang + PI / 2.0f; // hacia donde avanza (tangente a su vuelta)
    float fx = cosf(a), fz = sinf(a), bob = 0.04f * sinf(time * 3.0f);
    Vector3 nose = { c.x + fx * 0.55f, c.y + bob, c.z + fz * 0.55f }, tail = { c.x - fx * 0.45f, c.y + bob, c.z - fz * 0.45f };
    Vector3 tip = { c.x - fx * 0.35f, c.y + 0.75f * show + bob, c.z - fz * 0.35f };
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    rlBegin(RL_TRIANGLES);
    rlColor4ub(58, 64, 72, 255);
    rlVertex3f(nose.x, nose.y, nose.z), rlVertex3f(tail.x, tail.y, tail.z), rlVertex3f(tip.x, tip.y, tip.z);
    // La estela: una cuña de espuma que se abre detras.
    float side_x = -fz, side_z = fx;
    Vector3 w0 = { tail.x, c.y + 0.03f, tail.z }, w1 = { tail.x - fx * 2.2f + side_x * 0.7f, c.y + 0.03f, tail.z - fz * 2.2f + side_z * 0.7f };
    Vector3 w2 = { tail.x - fx * 2.2f - side_x * 0.7f, c.y + 0.03f, tail.z - fz * 2.2f - side_z * 0.7f };
    rlColor4ub(240, 246, 250, (unsigned char)(150.0f * show));
    rlVertex3f(w0.x, w0.y, w0.z), rlVertex3f(w1.x, w1.y, w1.z), rlVertex3f(w2.x, w2.y, w2.z);
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}

void hz_draw_fade(const Hazards *hz, int width, int height) {
    if (hz->wake_fade <= 0.0f) return;
    float k = Clamp(hz->wake_fade / WAKE_FADE * 1.4f, 0.0f, 1.0f);
    DrawRectangle(0, 0, width, height, (Color){ 0, 0, 0, (unsigned char)(255.0f * k) });
}

void hz_draw_world(const Hazards *hz, const Terrain *t, const GameActions *ga, const Troop *troop, float time) {
    draw_shark_fin(hz, time); // el mar abierto (docs/AGUA.md, fase 5)
    // Agujeros en el hielo: agua negra con esquirlas alrededor (los que se rompieron y los de pescar).
    for (int i = 0; i < hz->hole_count + ga->ice_hole_count; i++) {
        bool fishing = i >= hz->hole_count;
        Vector3 at = fishing ? ga->ice_holes[i - hz->hole_count] : hz->holes[i];
        float r = fishing ? ICE_HOLE_RADIUS : HOLE_RADIUS;
        Vector3 h = { at.x, terrain_water(t, at.x, at.z) + 0.02f, at.z };
        DrawCylinder(h, r, r, 0.03f, 12, (Color){ 18, 34, 48, 255 });
        for (int k = 0; k < 8; k++) {
            float a = k * PI / 4.0f + i;
            DrawCube((Vector3){ h.x + cosf(a) * (r + 0.2f), h.y + 0.04f, h.z + sinf(a) * (r + 0.2f) }, 0.35f, 0.08f, 0.2f,
                     (Color){ 214, 232, 244, 255 });
        }
    }
    // Pista de un socavon oculto: apenas un cerco de grietas (nieve) o de arena humeda.
    if (hz->danger && hz->trap == TRAP_NONE) {
        Color col = hz->danger_kind == SINK_SNOW ? (Color){ 150, 170, 190, 70 } : (Color){ 150, 120, 80, 70 };
        Vector3 c = { hz->danger_pos.x, hz->danger_pos.y + 0.05f, hz->danger_pos.z };
        DrawCircle3D(c, hz->danger_radius * (0.9f + 0.05f * sinf(time * 2.0f)), (Vector3){ 1, 0, 0 }, 90.0f, col);
        DrawCircle3D(c, hz->danger_radius * 0.55f, (Vector3){ 1, 0, 0 }, 90.0f, col);
    }
    // Trampa del jugador: el borde se agita.
    if (hz->trap != TRAP_NONE) {
        Vector3 c = hz->trap_pos;
        c.y = (hz->trap == TRAP_ICE ? terrain_water(t, c.x, c.z) : terrain_height(t, c.x, c.z)) + 0.05f;
        Color col = hz->trap == TRAP_ICE ? (Color){ 230, 240, 250, 255 } : hz->trap == TRAP_SNOW ? (Color){ 240, 244, 248, 255 }
                                                                                                : (Color){ 170, 140, 96, 255 };
        DrawCircle3D(c, 1.0f + 0.15f * sinf(time * 6.0f), (Vector3){ 1, 0, 0 }, 90.0f, col);
        if (hz->trap != TRAP_ICE) DrawCylinder((Vector3){ c.x, c.y - 0.04f, c.z }, 1.6f, 1.6f, 0.03f, 12,
                                                hz->trap == TRAP_SNOW ? (Color){ 120, 140, 160, 255 } : (Color){ 150, 118, 76, 255 });
    }
    // Companero atrapado: ondas a su alrededor.
    if (hz->victim) {
        for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
            const Npc *n = &ga->npcs[i];
            if (n->member_id != hz->victim) continue;
            Vector3 c = { n->pos.x, n->pos.y + 1.0f, n->pos.z };
            if (hz->victim_trap == TRAP_ICE)
                DrawCylinder((Vector3){ c.x, terrain_water(t, c.x, c.z) + 0.02f, c.z }, HOLE_RADIUS, HOLE_RADIUS, 0.03f, 12, (Color){ 18, 34, 48, 255 });
            for (int k = 0; k < 2; k++)
                DrawCircle3D(c, 0.8f + fmodf(time * 0.8f + k * 0.5f, 1.0f), (Vector3){ 1, 0, 0 }, 90.0f,
                             (Color){ 220, 235, 250, 200 });
        }
    }
}

static Color heat_color(const Warmth *w) {
    switch (warmth_level(w)) {
    case COLD_WARM: return UI_GOLD;
    case COLD_COOL: return UI_TURQUOISE;
    case COLD_COLD: return UI_LAPIS;
    default: return UI_CARNELIAN;
    }
}

static void draw_qte(const Hazards *hz, const Troop *troop, int width, int height) {
    const Qte *q = &hz->qte;
    const int w = 330, h = 104, x0 = (width - w) / 2, y0 = height / 2 - 12; // bajo el panel del HUD
    ui_panel((Rectangle){ (float)x0, (float)y0, (float)w, (float)h }, UI_METAL_GOLD);
    char title[96];
    if (hz->qte_rescue) {
        const Member *m = troop_find((Troop *)troop, hz->victim);
        snprintf(title, sizeof(title), T("¡Saca a %s!"), m ? m->name : T("tu compañero"));
    } else {
        snprintf(title, sizeof(title), "%s", hz->trap == TRAP_ICE ? T("¡El hielo se rompió!")
                                             : hz->trap == TRAP_SNOW ? T("¡Socavón de nieve!")
                                                                     : T("¡Arena movediza!"));
    }
    ui_text_centered(title, width / 2, y0 + 12, 20, UI_GOLD_LIGHT);
    // Las teclas de la serie: hechas en oro, la actual en turquesa, el resto apagadas.
    const int box = 22, gap = 5, total = q->len * box + (q->len - 1) * gap;
    int x = width / 2 - total / 2, y = y0 + 40;
    for (int i = 0; i < q->len; i++, x += box + gap) {
        Color fill = i < q->pos ? UI_GOLD : i == q->pos ? UI_TURQUOISE : UI_LEATHER;
        Color txt = i < q->pos ? UI_LEATHER : i == q->pos ? UI_LEATHER : UI_BONE_DIM;
        DrawRectangle(x, y, box, box, fill);
        DrawRectangleLines(x, y, box, box, i == q->pos ? UI_BONE : UI_GOLD);
        ui_text_centered(QTE_LABELS[q->keys[i]], x + box / 2, y + 6, 10, txt);
    }
    // Tiempo de la tecla actual y errores.
    float frac = q->per_key > 0.0f ? q->time_left / q->per_key : 0.0f;
    ui_bar(x0 + 20, y0 + 72, w - 40, frac, frac < 0.35f ? UI_CARNELIAN : UI_TURQUOISE, UI_METAL_GOLD);
    char foot[96];
    snprintf(foot, sizeof(foot), T("Pulsa las teclas en orden  ·  errores %d/%d"), q->mistakes, q->max_mistakes);
    ui_text_centered(foot, width / 2, y0 + 84, 10, UI_BONE);
}

void hz_draw_hud(const Hazards *hz, const Troop *troop, int right_x, int y, int width, int height) {
    // Calor corporal y terreno, alineados a la derecha bajo el minimapa.
    const char *ground = hz->on_ice ? T(" · hielo") : hz->swimming ? T(" · nadando") : hz->wading ? T(" · vadeando")
                         : hz->mud < 0.9f ? T(" · barro") : "";
    // Con calor se muestra el sofoco en lugar del frio (los dos no pasan a la vez).
    bool hot = hz->heat.load > 25.0f && warmth_level(&hz->warmth) == COLD_WARM;
    Color col = hot ? (hz->heat.load > 75.0f ? UI_CARNELIAN : UI_GOLD_LIGHT) : heat_color(&hz->warmth);
    const char *state = hot ? heat_name(heat_level(&hz->heat)) : cold_name(warmth_level(&hz->warmth));
    const char *txt = TextFormat("%d° · %s%s%s%s", (int)roundf(hz->temp_here), state, hz->sun > 0.5f && hz->temp_here > 20.0f ? T(" · sol fuerte") : "",
                                 hz->warmth.wet > 0.3f ? T(" · mojado") : "", ground);
    hud_vital(hot ? ICON_SOL : ICON_FRIO, txt, col, hot ? hz->heat.load / HEAT_MAX : hz->warmth.heat / WARMTH_MAX, col, right_x, y);

    if (hz->victim && !(hz->qte_rescue && hz->qte.state == QTE_RUNNING)) {
        const Member *m = troop_find((Troop *)troop, hz->victim);
        const char *msg = TextFormat(T("¡%s está atrapado! Acércate y pulsa F (%d s)"), m ? m->name : T("Un compañero"),
                                     (int)ceilf(hz->victim_timer));
        int w = MeasureText(msg, 10) + 24;
        ui_strip((Rectangle){ (float)(width - w) / 2, 168, (float)w, 20 }, UI_METAL_GOLD);
        ui_text_centered(msg, width / 2, 174, 10, UI_CARNELIAN);
    }
    if (hz->qte.state == QTE_RUNNING) draw_qte(hz, troop, width, height);
}

// ------------------------------------------------------------------- prueba
// La escolta, a su lado o en el agua (nado: el jugador en la orilla y ellos delante, donde ya se nada; vuelven
// hacia el jugador cruzando el rio).
static void force_escort(Hazards *hz, Player *p, GameActions *ga, Troop *troop, const Terrain *t, bool swim) {
    char log[128];
    toggle_escort(hz, ga, troop, p, 1e9f, log, sizeof(log));
    float fx = sinf(p->yaw), fz = cosf(p->yaw), shore = -1.0f, ahead = 0.0f;
    for (float r = 0.0f; swim && r < 120.0f && ahead <= 0.0f; r += 0.5f) {
        WaterStep ws = terrain_water_step(t, p->pos.x + fx * r, p->pos.z + fz * r);
        if (ws != WSTEP_DRY && shore < 0.0f) shore = r;
        if (ws == WSTEP_SWIM) ahead = r + 4.0f;
    }
    if (ahead > 0.0f && shore > 3.0f) { // a la orilla
        p->pos.x += fx * (shore - 3.0f), p->pos.z += fz * (shore - 3.0f), ahead -= shore - 3.0f;
        p->pos.y = terrain_body_y(t, p->pos.x, p->pos.z, -1e9f);
    }
    for (int i = 0, k = 0; i < troop->count && i < TROOP_MAX; i++) {
        Npc *n = &ga->npcs[i];
        if (!n->escort) continue;
        float side = k ? -1.3f : 1.3f, back = ahead > 0.0f ? ahead + 2.0f * (float)k : -2.2f;
        n->pos.x = p->pos.x + fx * back + fz * side, n->pos.z = p->pos.z + fz * back - fx * side;
        n->pos.y = terrain_body_y(t, n->pos.x, n->pos.z, p->pos.y);
        k++;
    }
}

// Delante, sobre el hielo del lago: donde ya es hondo, pero no tanto como donde flotan los tempanos.
static void onto_ice(Player *p, const Terrain *t) {
    float fx = sinf(p->yaw), fz = cosf(p->yaw);
    for (float r = 0.0f; r < 160.0f; r += 1.0f) {
        float x = p->pos.x + fx * r, z = p->pos.z + fz * r, depth = terrain_water(t, x, z) - terrain_height(t, x, z);
        float x2 = x + fx * 1.6f, z2 = z + fz * 1.6f, depth2 = terrain_water(t, x2, z2) - terrain_height(t, x2, z2);
        if (terrain_water_step(t, x, z) != WSTEP_ICE || depth < 1.2f || depth2 < 1.2f || depth2 > 2.0f) continue;
        p->pos = (Vector3){ x, terrain_body_y(t, x, z, -1e9f), z };
        return;
    }
}

void hz_force(Hazards *hz, const char *what, Player *p, GameActions *ga, Troop *troop, const Terrain *t) {
    char log[128];
    if (!strcmp(what, "hielo")) start_self_trap(hz, TRAP_ICE, p, ga, troop, log, sizeof(log));
    else if (!strcmp(what, "nieve")) start_self_trap(hz, TRAP_SNOW, p, ga, troop, log, sizeof(log));
    else if (!strcmp(what, "arena")) start_self_trap(hz, TRAP_QUICKSAND, p, ga, troop, log, sizeof(log));
    else if (!strcmp(what, "escolta")) {
        toggle_escort(hz, ga, troop, p, 1e9f, log, sizeof(log));
        for (int i = 0, k = 0; i < troop->count && i < TROOP_MAX; i++) // ya a su lado
            if (ga->npcs[i].escort) ga->npcs[i].pos = (Vector3){ p->pos.x + (k++ ? -1.3f : 1.3f), p->pos.y, p->pos.z - 2.2f };
    } else if (!strcmp(what, "nado")) { // la escolta, en el rio de delante: vuelve nadando (con --ir meandro)
        force_escort(hz, p, ga, troop, t, true);
    } else if (!strcmp(what, "agujero")) { // sobre el hielo del lago (con --ir lago en invierno), junto a un agujero para pescar
        onto_ice(p, t);
        Vector3 at;
        if (fg_ice_hole_spot(ga, t, p, &at)) fg_ice_hole_open(ga, at);
        force_escort(hz, p, ga, troop, t, false);
    } else if (!strcmp(what, "tiburon") || !strcmp(what, "mordida")) { // con --ir mar: mar adentro de la linea del tiburon
        float d = sqrtf(p->pos.x * p->pos.x + p->pos.z * p->pos.z) + 1e-3f, dx = p->pos.x / d, dz = p->pos.z / d;
        for (float r = 0.0f; r < 600.0f; r += 2.0f) { // hacia afuera, hasta 25 m mas alla de la linea
            float x = p->pos.x + dx * r, z = p->pos.z + dz * r;
            if (world_open_sea(t->world, x, z) < 25.0f) continue;
            p->pos = (Vector3){ x, terrain_body_y(t, x, z, -1e9f), z };
            p->yaw = atan2f(-dx, -dz); // mirando a la costa
            break;
        }
        hz->shark = SHARK_WARN + 2.5f; // la aleta ya da vueltas
        if (!strcmp(what, "mordida")) shark_bite(hz, p, ga, t, log, sizeof(log)), hz->wake_fade = 0.0f;
    } else if (!strcmp(what, "rescate") || !strcmp(what, "hundido")) { // con --ir lago en invierno, sobre el hielo; hundido: sin
        onto_ice(p, t);                                                 // empezar el minijuego (espera a que lo saquen)
        toggle_escort(hz, ga, troop, p, 1e9f, log, sizeof(log));
        for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
            Npc *n = &ga->npcs[i];
            if (!n->escort) continue;
            float sx = cosf(p->yaw), sz = -sinf(p->yaw); // a un lado, un paso adelante
            n->pos = (Vector3){ p->pos.x + sx * 1.5f + sinf(p->yaw) * 1.5f, p->pos.y, p->pos.z + sz * 1.5f + cosf(p->yaw) * 1.5f };
            if (terrain_water_step(t, n->pos.x, n->pos.z) == WSTEP_ICE) add_hole(hz, n->pos);
            victim_trapped(hz, troop, n->member_id, TRAP_ICE, log, sizeof(log));
            if (!strcmp(what, "rescate")) start_rescue(hz, troop, log, sizeof(log));
            break;
        }
    }
}
