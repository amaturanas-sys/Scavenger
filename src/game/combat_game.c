#include "combat_game.h"

#include "game/death_game.h"
#include "game/input.h"
#include "game/hud_game.h"
#include "game/apparel_game.h"
#include "game/audio_game.h"
#include "game/water_game.h"
#include "game/fauna_game.h"
#include "game/inventory_game.h"
#include "game/gems_game.h"
#include "game/talents_game.h"
#include "game/city_game.h"
#include "game/cave_game.h"
#include "game/cave_scene.h"
#include "game/fx_game.h"
#include "game/nav_game.h"
#include "game/leyendas_game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raymath.h"
#include "rlgl.h"
#include "sim/anim_index.h"
#include "sim/body.h"
#include "sim/hazards.h"
#include "sim/melee.h"
#include "sim/quemadas.h"
#include "sim/squad.h"
#include "sim/stealth.h"
#include "sim/targeting.h"
#include "ui/theme.h"
#include "world/body_draw.h"
#include "world/hearth.h"
#include "sim/lang.h"

#define HERBS_ID "utileria.consumible.hierbas"
#define CAMP_RADIUS 14.0f
#define GUARD_BREAK_SECONDS 0.9f // la guardia cae sin aguante: el escudo apartado, sin poder cubrirse
#define CORPSE_SECONDS 30.0f
#define NPC_FAR 150.0f      // m: mas lejos, la IA del campamento va a menos frecuencia (y no se dibuja)
#define GUARD_WALK 1.8f     // m/s haciendo la ronda
#define MEMBER_RADIUS 0.35f // m: el de quien va a pie, como el jugador (los caminos y el esquive, src/game/nav_game.h)
#define RAID_NEAR 150.0f    // m: con el jugador asi de cerca de un campamento puede haber asaltos
#define RAID_FROM 70.0f     // m: de donde sale la banda
#define HOSTAGE_AHEAD 0.55f    // m delante del jugador
#define HOSTAGE_SPEED 0.55f    // el jugador, con un rehen, va mas lento
#define HOSTAGE_KEEP_AWAY 4.5f // m: los suyos no se acercan mas
#define DESPAWN_DIST 160.0f
#define COMPANION_DAMAGE 10.0f
#define COMPANION_COOLDOWN 1.2f
#define SHOT_LIFE 8.0f        // segundos de vuelo como maximo
#define STUCK_SECONDS 20.0f   // una flecha clavada se ve un rato
#define EYE_HEIGHT 1.45f      // de donde sale el disparo
#define ARROW_LIT_SECONDS 25.0f // lo que dura encendida una flecha antes de dispararla
#define FIRE_ARROW_BURN 7.0f  // daño de quemadura extra de una flecha encendida
#define MOUNT_REACH 0.9f      // a caballo se llega mas lejos
#define MOUNT_WEIGHT 80.0f    // kg que suma la montura contra derribos
#define BRUTE_WEIGHT 120.0f   // y los que suma el bruto (un gigante de 2,7 m): cuesta tumbarlo y no se lo traba
#define BRUTE_WINDUP 1.5f     // lo que tarda de mas en anunciar su golpe (lento y pesado)
#define GALLOP_SPEED 6.0f     // m/s: por encima, la lanza derriba y se arrolla
#define RIDER_LIFT 1.1f       // altura del jinete sobre el suelo
#define ENEMY_HORSE_ID "animal.montura.caballo_estepario" // el caballo de los jinetes enemigos (con silla y asiento)
#define LOOT_MAX 16
#define CHARIOT_TURN 1.3f     // rad/s: el carro gira abierto
#define CHARIOT_LIFT 0.8f     // la plataforma del carro: alli van el conductor y el arquero
#define CHARIOT_PASS 22.0f    // m que sigue de largo despues de pasar a su blanco
#define FORMATION_LEASH 3.0f  // m que un hombre de la formacion se aparta de su lugar para pelear

static float dist2(Vector3 a, Vector3 b) { return Vector2Distance((Vector2){ a.x, a.z }, (Vector2){ b.x, b.z }); }

// Lo que piden las casillas de combate del HUD (se atiende en el proximo cb_update).
static bool g_hud_attack_press, g_hud_attack_down, g_hud_block, g_hud_parry, g_hud_charge, g_hud_grab;
static int g_back; // el enemigo con la espalda ganada + 1 (la daga sobre el; 0: ninguno)
static bool g_click_used; // ese clic eligio un objetivo: no es un golpe

static V3 to_v3(Vector3 v) { return (V3){ v.x, v.y, v.z }; }
static Vector3 to_vec(V3 v) { return (Vector3){ v.x, v.y, v.z }; }

// ------------------------------------------------------------------- adentro de una cueva (D8)
// Mientras el jugador esta adentro, el combate corre en las coordenadas de la cueva (cb_cave_enter): esto reemplaza al
// terreno. Los de afuera esperan aparte (g_out) hasta cb_cave_leave.
static const Cave *g_cave;        // la cueva (NULL: afuera)
static const CaveDecor *g_cdecor; // su decorado: lo que tapa el paso
static int g_cdecor_n;
static const Player *g_cave_out;  // el jugador de afuera, en la boca: lo que lleva se cuenta con el
static Combat g_out;              // mientras tanto, los enemigos, los tiros y las formaciones de afuera
static bool g_death_pending;      // cayo muerto adentro: muere afuera, en la boca, al salir

bool cb_in_cave(void) { return g_cave != NULL; }
bool cb_cave_died(void) { return g_death_pending && g_cave; }

// El suelo bajo (x, z): adentro, el de la roca (fuera del suelo, roca: muy alto); afuera, el terreno.
static float ground_y(const Terrain *t, float x, float z) {
    if (!g_cave) return terrain_height(t, x, z);
    float y = 0.0f;
    return cave_floor(g_cave, x, z, &y, NULL) ? y : 1e6f;
}

static float body_y(const Terrain *t, float x, float z, float y) { return g_cave ? ground_y(t, x, z) : terrain_body_y(t, x, z, y); }

// Adentro, un paso de (x0, z0) a (x, z): ni contra la roca, ni subiendo por la bajada, ni a traves de lo que tapa el paso.
static bool cave_free(float x0, float z0, float x, float z) {
    return cave_step_ok(g_cave, x0, z0, x, z) && !cave_decor_blocked(g_cdecor, g_cdecor_n, x, z);
}

// Si el paso da contra algo, de costado (45 y 90 grados, a cada lado); si tampoco, se queda donde estaba.
static void cave_step(float x0, float z0, float *x, float *z) {
    if (cave_free(x0, z0, *x, *z)) return;
    float dx = *x - x0, dz = *z - z0;
    static const float TURNS[4] = { 0.785f, -0.785f, 1.571f, -1.571f };
    for (int i = 0; i < 4; i++) {
        float c = cosf(TURNS[i]), s = sinf(TURNS[i]), nx = x0 + dx * c + dz * s, nz = z0 - dx * s + dz * c;
        if (cave_free(x0, z0, nx, nz)) {
            *x = nx, *z = nz;
            return;
        }
    }
    *x = x0, *z = z0;
}

// Un paso de alguien que camina: afuera vadea (y rodea los lagos); adentro, la roca.
static void walk_step(const Terrain *t, float dt, float x0, float z0, float y, float *x, float *z) {
    if (g_cave) cave_step(x0, z0, x, z);
    else {
        terrain_wade_step(t, x0, z0, y, x, z);
        terrain_water_push(t, x, z, y, dt); // y la corriente lo arrastra aguas abajo
    }
}

static void dry_step(const Terrain *t, float x0, float z0, float *x, float *z) {
    if (g_cave) cave_step(x0, z0, x, z);
    else terrain_dry_step(t, x0, z0, x, z);
}

// Con quien se cuenta lo que lleva el jugador (las flechas, las hierbas): adentro, el de afuera, que quedo en la boca.
static const Player *inv_p(const Player *p) { return g_cave && g_cave_out ? g_cave_out : p; }

// Los numeros de un enemigo: los de su clase; los de la fiera de la guarida, los de su especie; los del bruto, con su
// modelo (en species: bruto_modelo, src/sim/quemadas.h).
static const EnemyDef *edef(const Enemy *e) {
    if (e->kind == ENEMY_BRUTE) {
        static EnemyDef brutes[QUEMADA_BRUTO_MODELOS];
        static bool brute_ready[QUEMADA_BRUTO_MODELOS];
        int m = e->species >= 0 && e->species < QUEMADA_BRUTO_MODELOS ? e->species : 0;
        if (!brute_ready[m]) // su modelo y su arma (v0.23.0): la grande, a dos manos, que el juego dibuja a x1,6
            brutes[m] = *enemy_def(ENEMY_BRUTE), brutes[m].model = quemada_bruto_id(m), brutes[m].weapon = quemada_bruto_arma(m), brute_ready[m] = true;
        return &brutes[m];
    }
    if (e->kind != ENEMY_BEAST) return enemy_def(e->kind);
    static EnemyDef defs[SPECIES_COUNT];
    static bool ready[SPECIES_COUNT];
    int s = e->species >= 0 && e->species < SPECIES_COUNT ? e->species : SPECIES_BEAR;
    if (!ready[s]) {
        const SpeciesDef *sd = species_def((Species)s);
        defs[s] = *enemy_def(ENEMY_BEAST);
        defs[s].name = sd->name, defs[s].model = sd->model, defs[s].wound = sd->wound;
        defs[s].hp = sd->hp, defs[s].damage = sd->damage, defs[s].reach = sd->reach, defs[s].cooldown = sd->cooldown;
        defs[s].speed = sd->speed * 0.8f, defs[s].sight = fmaxf(16.0f, sd->sense * 0.6f);
        ready[s] = true;
    }
    return &defs[s];
}

void cb_init(Combat *cb, unsigned seed) {
    memset(cb, 0, sizeof(*cb));
    cb->seed = seed;
    rng_seed(&cb->rng, seed ^ 0xC0B7u);
    health_init(&cb->player, 100.0f);
    // Equipo inicial: armadura laminar de cuero de la estepa.
    armor_equip(&cb->armor, "armadura.casco.laminar_cuero");
    armor_equip(&cb->armor, "armadura.torso.laminar_cuero");
    armor_equip(&cb->armor, "armadura.brazales.laminar_cuero");
    armor_equip(&cb->armor, "armadura.botas.fieltro");
}

bool cb_blocks_input(const Combat *cb) { return cb->player.down || cb->knock > 0.0f; } // abatido o derribado

float cb_speed_scale(const Combat *cb) {
    // El ultimo aliento (src/sim/health.h): en pie, mas lento hasta sanar.
    float s = health_speed_scale(&cb->player) * armor_speed_scale(&cb->armor) * last_breath_speed_scale(&cb->breath);
    if (cb->charge_timer > 0.0f) return s * 1.5f; // la carga con escudo, a toda carrera
    if (cb->blocking || cb->aiming) s *= 0.5f;
    if (cb->stagger > 0.0f) s *= 0.6f;
    if (cb->hostage) s *= HOSTAGE_SPEED; // con un rehen a cuestas
    return cb->player.down ? 1.0f : s;
}

// La fuerza de los golpes del jugador: las heridas de los brazos y la sangre (src/sim/health.h), y el ultimo aliento,
// que saca fuerzas de donde no hay.
static float player_attack_scale(const Combat *cb) {
    return health_attack_scale(&cb->player) * last_breath_damage_scale(&cb->breath);
}

static void lower_first(char *s) {
    if (s[0] >= 'A' && s[0] <= 'Z') s[0] = (char)(s[0] - 'A' + 'a');
}

static const char *lower_name(const char *name, char *buf, size_t len) {
    snprintf(buf, len, "%s", name);
    lower_first(buf);
    return buf;
}

// ------------------------------------------------------------------- aparicion
static Enemy *spawn_enemy(Combat *cb, EnemyKind kind, Vector3 pos, const Terrain *t) {
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *e = &cb->enemies[i];
        if (e->used) continue;
        memset(e, 0, sizeof(*e));
        const EnemyDef *def = enemy_def(kind);
        e->used = true;
        e->kind = e->look = kind;
        e->pos = (Vector3){ pos.x, body_y(t, pos.x, pos.z, -1e9f), pos.z };
        e->home = e->wander_to = e->pos;
        e->target = -1;
        if (def->beast) health_init_beast(&e->h, def->hp);
        else health_init(&e->h, def->hp);
        e->armed = true;
        e->mounted = def->mounted;
        e->orbit_dir = rng_float(&cb->rng) < 0.5f ? -1.0f : 1.0f;
        e->shield = def->shield && rng_float(&cb->rng) < def->shield_chance;
        // Su armadura: la primera pieza siempre, las demas a veces (la infanteria pesada, entera).
        bool full = kind == ENEMY_HEAVY_INFANTRY;
        for (int k = 0; k < 4; k++)
            if (def->armor[k] && (k == 0 || full || rng_float(&cb->rng) < 0.6f)) armor_equip(&e->armor, def->armor[k]);
        return e;
    }
    return NULL;
}

// ------------------------------------------------------------------- la cueva (D8)
static bool g_fighting;   // el renombre: hay una pelea en curso (alguno te busca)
static int g_fight_falls; // y los que cayeron (muertos o abatidos) o huyeron malheridos desde que empezo

void cb_cave_enter(Combat *cb, const Cave *c, const CaveDecor *d, int n, const Player *outside) {
    if (g_cave) cb_cave_leave(cb);
    g_out = *cb;
    memset(cb->enemies, 0, sizeof(cb->enemies));
    memset(cb->shots, 0, sizeof(cb->shots));
    memset(cb->formations, 0, sizeof(cb->formations));
    cb->target_lock = 0, cb->target_unseen = 0.0f, cb->hostage = 0, cb->loose_n = 0;
    cb->aiming = false, cb->draw = 0.0f, cb->couch = 0.0f;
    g_cave = c, g_cdecor = d, g_cdecor_n = n, g_cave_out = outside;
    g_death_pending = g_fighting = false;
}

void cb_cave_leave(Combat *cb) {
    if (!g_cave) return;
    if (cb) { // (NULL: al cargar otra partida, que ya trae a los de afuera)
        memcpy(cb->enemies, g_out.enemies, sizeof(cb->enemies));
        memcpy(cb->shots, g_out.shots, sizeof(cb->shots));
        memcpy(cb->formations, g_out.formations, sizeof(cb->formations));
        cb->target_lock = g_out.target_lock, cb->target_unseen = 0.0f, cb->hostage = g_out.hostage;
        cb->aiming = false, cb->draw = 0.0f;
    } else {
        g_death_pending = false;
    }
    g_cave = NULL, g_cdecor = NULL, g_cdecor_n = 0, g_cave_out = NULL;
    g_fighting = false;
}

const Combat *cb_saved(const Combat *cb) {
    if (!g_cave) return cb;
    static Combat saved;
    saved = *cb;
    memcpy(saved.enemies, g_out.enemies, sizeof(saved.enemies));
    memcpy(saved.shots, g_out.shots, sizeof(saved.shots));
    memcpy(saved.formations, g_out.formations, sizeof(saved.formations));
    saved.target_lock = g_out.target_lock, saved.target_unseen = 0.0f, saved.hostage = g_out.hostage;
    saved.aiming = false, saved.draw = 0.0f;
    return &saved;
}

int cb_cave_spawn(Combat *cb, int kind, int species, float x, float z, float yaw, bool asleep) {
    Enemy *e = spawn_enemy(cb, (EnemyKind)kind, (Vector3){ x, 0.0f, z }, NULL);
    if (!e) return -1;
    e->species = species;
    if (kind == ENEMY_BEAST) { // con la vida de su especie, sin arma ni escudo; echada, si duerme
        health_init_beast(&e->h, edef(e)->hp);
        e->armed = e->shield = false;
        if (asleep) e->state = EN_SLEEP;
    }
    e->yaw = e->ride_yaw = yaw;
    e->home = e->wander_to = e->pos;
    return (int)(e - cb->enemies);
}

static void spawn_party(Combat *cb, const char *what, Vector3 c, float ang, const Terrain *t, const Vector3 *home, char *log,
                        size_t len);

int cb_spawn_brute(Combat *cb, const Terrain *t, int modelo, float x, float z, float yaw) {
    Enemy *e = spawn_enemy(cb, ENEMY_BRUTE, (Vector3){ x, 0.0f, z }, t);
    if (!e) return -1;
    e->species = modelo;
    e->armed = true, e->shield = false; // su arma grande, a dos manos (quemada_bruto_arma); sin escudo
    e->yaw = yaw;
    return (int)(e - cb->enemies);
}

int cb_spawn_legend(Combat *cb, const Terrain *t, int index, float x, float z, float yaw, bool calm) {
    Enemy *e = spawn_enemy(cb, ENEMY_LEGEND, (Vector3){ x, 0.0f, z }, t);
    if (!e) return -1;
    e->species = index; // el de gente_leyendas: su malla (lg_numero) y lo que se hace con el (GameActions.leyendas)
    e->yaw = e->ride_yaw = yaw;
    if (calm) e->state = EN_CALM;
    return (int)(e - cb->enemies);
}

int cb_spawn_city_guard(Combat *cb, const Terrain *t, int city, int n, Vector3 from, Vector3 to) {
    int made = 0;
    for (int i = 0; i < n; i++) {
        float a = (float)i * 2.1f;
        Enemy *e = spawn_enemy(cb, ENEMY_SOLDIER, (Vector3){ from.x + cosf(a) * 2.0f, 0.0f, from.z + sinf(a) * 2.0f }, t);
        if (!e) break;
        e->city = city + 1;
        e->home = e->wander_to = to; // van a los campos
        e->alert = 40.0f;            // y saben quien los arraso
        e->yaw = atan2f(to.x - e->pos.x, to.z - e->pos.z);
        made++;
    }
    return made;
}

static EnemyKind army_enemy(ArmyUnit u) {
    static const EnemyKind K[ARMY_UNIT_KINDS] = { ENEMY_HEAVY_INFANTRY, ENEMY_SOLDIER, ENEMY_ROYAL_ARCHER, ENEMY_CROSSBOWMAN, ENEMY_CHARIOT };
    return (unsigned)u < ARMY_UNIT_KINDS ? K[u] : ENEMY_SOLDIER;
}

int cb_spawn_army(Combat *cb, const Terrain *t, int city, const ArmyComp *a, Vector3 from, Vector3 goal, bool punitive) {
    int fi = 0;
    while (fi < CB_FORMATIONS && cb->formations[fi].used) fi++;
    if (fi >= CB_FORMATIONS) return 0;
    Formation *f = &cb->formations[fi];
    memset(f, 0, sizeof(*f));
    int ranked = a->n[ARMY_HEAVY] + a->n[ARMY_SOLDIER] + a->n[ARMY_CROSSBOW] + a->n[ARMY_ARCHER];
    f->used = true;
    f->center = from, f->goal = goal;
    f->yaw = atan2f(goal.x - from.x, goal.z - from.z);
    f->cols = (ranked + 1) / 2 < 1 ? 1 : (ranked + 1) / 2 > 5 ? 5 : (ranked + 1) / 2;
    f->city = city + 1;
    // En filas: los paveses delante; despues los soldados, los ballesteros y los arqueros.
    static const ArmyUnit RANKS[4] = { ARMY_HEAVY, ARMY_SOLDIER, ARMY_CROSSBOW, ARMY_ARCHER };
    int made = 0, slot = 0;
    for (int r = 0; r < 4; r++)
        for (int k = 0; k < a->n[RANKS[r]]; k++) {
            float x, z;
            formation_slot(slot, ranked, f->cols, FORMATION_SPACING, from.x, from.z, f->yaw, &x, &z);
            Enemy *e = spawn_enemy(cb, army_enemy(RANKS[r]), (Vector3){ x, 0.0f, z }, t);
            if (!e) break;
            e->formation = fi + 1, e->slot = slot++, e->city = city + 1, e->punitive = punitive;
            e->yaw = f->yaw;
            e->home = e->wander_to = goal;
            made++;
        }
    f->size = slot;
    // Los carros, por los flancos.
    float fx = sinf(f->yaw), fz = cosf(f->yaw);
    for (int k = 0; k < a->n[ARMY_CHARIOT]; k++) {
        float side = (k % 2 ? 1.0f : -1.0f) * (7.0f + 4.0f * (float)(k / 2));
        Vector3 at = { from.x + fz * side - fx * 3.0f, 0.0f, from.z - fx * side - fz * 3.0f };
        Enemy *e = spawn_enemy(cb, ENEMY_CHARIOT, at, t);
        if (!e) break;
        e->formation = fi + 1, e->slot = -1, e->city = city + 1, e->punitive = punitive;
        e->yaw = e->ride_yaw = f->yaw;
        e->home = e->wander_to = goal;
        made++;
    }
    if (made == 0) f->used = false;
    return made;
}

void cb_spawn_party_at(Combat *cb, const char *what, Vector3 at, const Terrain *t, char *log, size_t len) {
    spawn_party(cb, what, at, rng_float(&cb->rng) * 2.0f * PI, t, NULL, log, len);
}

void cb_spawn_group(Combat *cb, GameActions *ga, const char *what, const Player *p, const Terrain *t, float dist, char *log,
                    size_t len) {
    // Fieras: las pone la fauna (src/game/fauna_game.c).
    if (strcmp(what, "bandidos") && strcmp(what, "culto") && strcmp(what, "arqueros") && strcmp(what, "jinetes") &&
        strcmp(what, "arqueros_caballo") && fg_spawn_named(ga, what, p, dist, log, len))
        return;
    float ang = rng_float(&cb->rng) * 2.0f * PI;
    if (dist < 25.0f) ang = p->yaw + (rng_float(&cb->rng) - 0.5f) * 0.8f; // pruebas: delante del jugador
    Vector3 c = { p->pos.x + sinf(ang) * dist, 0, p->pos.z + cosf(ang) * dist };
    spawn_party(cb, what, c, ang, t, NULL, log, len);
}

// Una banda en c (ang: de donde viene, para dejar atras a los arqueros). home: a donde va (un
// asalto: el campamento), o NULL.
static void spawn_party(Combat *cb, const char *what, Vector3 c, float ang, const Terrain *t, const Vector3 *home, char *log,
                        size_t len) {
    EnemyKind kinds[5];
    int n = 0;
    if (!strcmp(what, "culto")) {
        n = 3;
        kinds[0] = kinds[1] = ENEMY_FANATIC;
        kinds[2] = ENEMY_CAPTOR;
        snprintf(log, len, "%s", T("¡Fanáticos del culto! Buscan prisioneros para el sacrificio."));
    } else if (!strcmp(what, "arqueros")) {
        n = 2;
        kinds[0] = kinds[1] = ENEMY_ARCHER;
        snprintf(log, len, "%s", T("¡Arqueros! Busca cubrirte o acércate rápido."));
    } else if (!strcmp(what, "caravana")) { // la escolta de una caravana (src/game/trade_game.c)
        n = 4;
        kinds[0] = kinds[1] = ENEMY_RIDER;
        kinds[2] = ENEMY_BANDIT;
        kinds[3] = ENEMY_HORSE_ARCHER;
        snprintf(log, len, "%s", T("¡La escolta de la caravana desenvaina!"));
    } else if (!strcmp(what, "arqueros_caballo")) { // hostigan: rodean y tiran, y se alejan si te acercas
        n = 2 + rng_range(&cb->rng, 2);
        for (int i = 0; i < n; i++) kinds[i] = ENEMY_HORSE_ARCHER;
        snprintf(log, len, "%s", T("¡Arqueros a caballo! Rodean y tiran; si te acercas, se alejan al galope."));
    } else if (!strcmp(what, "guardia_cueva") || !strcmp(what, "guerreros_cueva")) { // los de una cueva habitada (src/game/cave_game.c)
        n = 2 + rng_range(&cb->rng, 2);
        for (int i = 0; i < n; i++) kinds[i] = ENEMY_BANDIT;
        kinds[n++] = ENEMY_ARCHER;
        snprintf(log, len, "%s", !strcmp(what, "guardia_cueva") ? T("¡Los forajidos de la cueva salen a la boca!") : T("¡Los guerreros de la tribu defienden su refugio!"));
    } else if (!strcmp(what, "guardia_imperial")) { // la guardia de un almacen del imperio en una cueva
        n = 2 + rng_range(&cb->rng, 2);
        for (int i = 0; i < n; i++) kinds[i] = ENEMY_SOLDIER;
        kinds[n++] = ENEMY_CROSSBOWMAN;
        snprintf(log, len, "%s", T("¡La guardia del almacén imperial sale a tu encuentro!"));
    } else if (!strcmp(what, "jinetes")) {
        n = 2 + rng_range(&cb->rng, 2);
        for (int i = 0; i < n; i++) kinds[i] = ENEMY_RIDER;
        if (n == 3) kinds[2] = ENEMY_HORSE_ARCHER; // a veces, uno tira desde el caballo
        snprintf(log, len, "%s", T("¡Jinetes bandidos al galope! Derríbalos del caballo."));
    } else {
        n = 2 + rng_range(&cb->rng, 2);
        for (int i = 0; i < n; i++) kinds[i] = ENEMY_BANDIT;
        if (rng_float(&cb->rng) < 0.6f) kinds[n++] = ENEMY_ARCHER; // a veces con un arquero detras
        else if (rng_float(&cb->rng) < 0.5f) kinds[n++] = ENEMY_RIDER; // o un jinete
        snprintf(log, len, "%s", T("¡Bandidos! Vienen a por tu botín."));
    }
    for (int i = 0; i < n; i++) {
        float a = (float)i * 2.1f;
        float back = kinds[i] == ENEMY_ARCHER ? 8.0f : 0.0f; // los arqueros se quedan atras
        Vector3 at = { c.x + cosf(a) * 2.5f + sinf(ang) * back, 0, c.z + sinf(a) * 2.5f + cosf(ang) * back };
        Enemy *e = spawn_enemy(cb, kinds[i], at, t);
        if (!e) continue;
        e->yaw = e->ride_yaw = ang + PI;
        if (home) e->home = e->wander_to = *home, e->timer = 90.0f; // van al campamento
    }
}

static void raid(Combat *cb, const CampSite *c, const Terrain *t, char *log, size_t len);

void cb_test_raid(Combat *cb, const GameActions *ga, const Player *p, const Terrain *t, char *log, size_t len) {
    float d;
    int k = camp_nearest(ga->camps, CAMPS_MAX, p->pos.x, p->pos.z, &d);
    if (k >= 0) raid(cb, &ga->camps[k], t, log, len);
}

// Un asalto: una banda sale a RAID_FROM m del campamento y va hacia el; ataca a quien vea. Los
// guardias le salen al encuentro y los pobladores se esconden (camp_member).
static void raid(Combat *cb, const CampSite *c, const Terrain *t, char *log, size_t len) {
    float ang = rng_float(&cb->rng) * 2.0f * PI;
    Vector3 at = { c->x + sinf(ang) * RAID_FROM, 0, c->z + cosf(ang) * RAID_FROM }, home = { c->x, 0, c->z };
    bool cultists = rng_float(&cb->rng) < 0.3f;
    char tmp[8];
    spawn_party(cb, cultists ? "culto" : "bandidos", at, ang, t, &home, tmp, sizeof(tmp));
    snprintf(log, len, cultists ? T("¡Asalto! Fanáticos del culto van hacia %s.") : T("¡Asalto! Una banda va hacia %s."), c->name);
}

// Lejos del campamento aparecen bandidos o el culto de dia (las fieras, src/game/fauna_game.c).
static void natural_spawns(Combat *cb, GameActions *ga, const Player *p, const Terrain *t, Vector3 camp_fire, bool night,
                           float dt, char *log, size_t len) {
    cb->spawn_timer += dt;
    if (cb->spawn_timer < 60.0f) return;
    cb->spawn_timer = 0.0f;
    int alive = 0;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) alive += cb->enemies[i].used && cb->enemies[i].state != EN_DEAD;
    if (alive > 6) return;
    // Asaltos: con el jugador cerca de un campamento de la tribu, a veces (mas de noche), pero no
    // en los primeros minutos de juego.
    static float played = 0.0f;
    played += 60.0f;
    for (int k = 0; k < CAMPS_MAX && played > 600.0f; k++) {
        const CampSite *c = &ga->camps[k];
        if (!c->used || c->migrating || Vector2Distance((Vector2){ p->pos.x, p->pos.z }, (Vector2){ c->x, c->z }) > RAID_NEAR) continue;
        if (rng_float(&cb->rng) < (night ? 0.06f : 0.025f)) raid(cb, c, t, log, len);
        return;
    }
    if (dist2(p->pos, camp_fire) < 90.0f) return;
    float r = rng_float(&cb->rng);
    if (!night && r < 0.12f) {
        float k = rng_float(&cb->rng);
        cb_spawn_group(cb, ga, k < 0.25f ? "culto" : k < 0.4f ? "jinetes" : k < 0.5f ? "arqueros_caballo" : "bandidos", p, t,
                       k < 0.5f && k >= 0.25f ? 60.0f : 35.0f, log, len);
    }
}

// ------------------------------------------------------------------- golpes
static void describe_hit(const Health *h, int w, float absorbed, bool broke, char *out, size_t len) {
    if (w < 0) {
        snprintf(out, len, T("la armadura para el golpe%s"), broke ? T(" y se rompe") : "");
        return;
    }
    char d[96];
    wound_describe(&h->wounds[w], h->beast, d, sizeof(d));
    lower_first(d);
    snprintf(out, len, "%s%s%s", d, absorbed > 0.5f ? T(" (la armadura amortigua)") : "", broke ? T("; se rompe la pieza") : "");
}

// En pie: ni muerto, ni abatido, ni rehen (lo que pelea, se elige y se golpea).
static bool standing(const Enemy *e) {
    return e->used && e->state != EN_DEAD && e->state != EN_DOWN && e->state != EN_HOSTAGE;
}

// Cuanto mas arriba del suelo va su cuerpo (el de capsulas, el que reciben las flechas): el jinete, en la silla, y al
// caer de ella, lo que le falta; el carro, en su plataforma.
static float enemy_lift(const Enemy *e) {
    if (e->falling) return rider_fall(e->fall_t, e->fall_h, e->fall_speed).h;
    if (e->state == EN_DEAD || e->state == EN_DOWN) return 0.0f;
    return e->kind == ENEMY_CHARIOT ? CHARIOT_LIFT : e->mounted ? RIDER_LIFT : 0.0f;
}

// Lo que el asiento de su caballo subio al jinete con modelo en el ultimo dibujo (la pelvis en el asiento; 0: sin el).
static float g_seat_lift[CB_MAX_ENEMIES];

// Y cuanto se ve: con modelo, a caballo, lo que lo subio el asiento; si no, enemy_lift (las chispas y la sangre de un
// golpe, y la altura desde la que cae al perder el caballo).
static float drawn_lift(const Combat *cb, const Enemy *e) {
    int i = (int)(e - cb->enemies);
    if (e->mounted && i >= 0 && i < CB_MAX_ENEMIES && g_seat_lift[i] > 0.0f) return g_seat_lift[i];
    return enemy_lift(e);
}

// El pavés: de frente para casi todas las flechas (se clavan en la madera); en alto, mas.
static bool pavise_blocks(Combat *cb, const Enemy *e, V3 d) {
    const char *sh = edef(e)->shield;
    if (!e->shield || !sh || !strstr(sh, "paves") || e->knock > 0.0f || e->stagger > 0.0f || !standing(e)) return false;
    float l = sqrtf(d.x * d.x + d.z * d.z);
    if (l < 1e-4f) return false;
    float facing = -(sinf(e->yaw) * d.x + cosf(e->yaw) * d.z) / l; // la flecha viene de frente
    return facing > 0.35f && rng_float(&cb->rng) < (e->blocking ? 0.9f : 0.6f);
}

// El caballo sin jinete: lo que se encabrita (algo menos que su clip entero, encabritarse) antes de quedar suelto.
#define HORSE_REAR_SECONDS 2.2f
// El jinete muerto que cae: lo que tarda en quedar tendido (el clip de morir, mas rapido que a pie: cae de la silla).
#define RIDER_DEATH_SECONDS 1.3f

// Un caballo que queda suelto en (at), con ese rumbo: la fauna lo suelta en el mundo (cb_update).
static void loose_horse(Combat *cb, Vector3 at, float yaw) {
    if (cb->loose_n >= 4) return;
    cb->loose_yaw[cb->loose_n] = yaw, cb->loose_horse[cb->loose_n++] = at;
}

// El caballo que se encabritaba, ya suelto (o de un enemigo que se va antes).
static void horse_free(Combat *cb, Enemy *e) {
    if (e->horse_left <= 0.0f) return;
    e->horse_left = 0.0f;
    loose_horse(cb, e->horse_at, e->horse_yaw);
}

// El jinete cae del caballo, que queda suelto. fall: cae de la silla (src/sim/riding.h, rider_fall: herido de muerte,
// abatido o derribado), de costado, y el caballo sin jinete se encabrita un momento (HORSE_REAR_SECONDS) donde quedo;
// si no (el hielo que se rompe: cae al agua), el caballo se suelta enseguida. Si sigue vivo y en pie, pelea a pie como
// bandido (con la misma cara: look). El carro de guerra vuelca: sus dos caballos se sueltan y queda un soldado a pie.
static void unhorse(Combat *cb, Enemy *e, bool fall) {
    bool chariot = e->kind == ENEMY_CHARIOT;
    float lift = drawn_lift(cb, e); // en la silla, como se lo ve
    e->mounted = false;
    if (chariot || (!e->h.dead && !e->h.down)) e->kind = chariot ? ENEMY_SOLDIER : ENEMY_BANDIT;
    e->slot = -1;
    if (fall && !chariot) {
        e->falling = true, e->fall_t = 0.0f, e->fall_h = lift, e->fall_speed = e->speed, e->fall_from = e->pos;
        e->fall_side = rng_float(&cb->rng) < 0.5f ? -1.0f : 1.0f;
        e->fall_twist = rider_twist(e->yaw, e->ride_yaw), e->yaw = e->ride_yaw; // las caderas, como iban en la silla
        e->horse_left = HORSE_REAR_SECONDS, e->horse_at = e->pos, e->horse_yaw = e->ride_yaw, e->horse_speed = e->speed;
        return;
    }
    for (int k = 0; k < (chariot ? 2 : 1); k++) { // los del carro, donde iban: delante de la caja
        float y = e->ride_yaw + (float)k * 1.3f, ahead = chariot ? 2.0f : 0.0f;
        loose_horse(cb, (Vector3){ e->pos.x + sinf(y) * ahead, e->pos.y, e->pos.z + cosf(y) * ahead }, y);
    }
}

// La caida del jugador de su montura (src/sim/riding.h, rider_fall), como la del jinete enemigo: el ultimo aliento (o
// el golpe que lo tumba) a caballo. Desde la silla, de costado, con lo que lo lleva el galope; el caballo queda ahi.
static struct {
    bool on;
    float t, h, speed, side, yaw;
    Vector3 from;
} g_pfall;

static void player_unhorse(Combat *cb, GameActions *ga) {
    if (ga->mounted < 0) return;
    Animal *a = &ga->animals[ga->mounted];
    g_pfall.on = true, g_pfall.t = 0.0f, g_pfall.speed = cb->pl_speed, g_pfall.yaw = a->yaw;
    g_pfall.h = ga_seat_lift() > 0.0f ? ga_seat_lift() : 0.4f; // donde iba sentado (la montura va con el jinete)
    g_pfall.side = rng_float(&cb->rng) < 0.5f ? -1.0f : 1.0f, g_pfall.from = (Vector3){ a->x, 0.0f, a->z };
    a->ridden = false, ga->mounted = -1;
}

static void player_fall_step(Player *p, const Terrain *t, float dt) {
    if (!g_pfall.on) return;
    if (g_pfall.t <= 0.0f) p->yaw = g_pfall.yaw; // las caderas, como iban en la silla
    g_pfall.t += dt;
    RiderFall f = rider_fall(g_pfall.t, g_pfall.h, g_pfall.speed);
    float y = g_pfall.yaw, s = g_pfall.side;
    p->pos.x = g_pfall.from.x + sinf(y) * f.ahead + cosf(y) * s * f.side;
    p->pos.z = g_pfall.from.z + cosf(y) * f.ahead - sinf(y) * s * f.side;
    p->pos.y = body_y(t, p->pos.x, p->pos.z, p->pos.y);
    if (f.rest) g_pfall.on = false;
}

float cb_player_fall_lift(void) { return g_pfall.on ? rider_fall(g_pfall.t, g_pfall.h, g_pfall.speed).h : 0.0f; }

// La caida del jinete, un paso: se corre de la silla al suelo (rider_fall) y, al quedar quieto, termina.
static void fall_step(Enemy *e, const Terrain *t, float dt) {
    e->fall_t += dt;
    RiderFall f = rider_fall(e->fall_t, e->fall_h, e->fall_speed);
    float y = e->ride_yaw, s = e->fall_side;
    e->pos.x = e->fall_from.x + sinf(y) * f.ahead + cosf(y) * s * f.side;
    e->pos.z = e->fall_from.z + cosf(y) * f.ahead - sinf(y) * s * f.side;
    e->pos.y = body_y(t, e->pos.x, e->pos.z, e->pos.y);
    if (f.rest) e->falling = false;
}

// El caballo sin jinete, un paso: frena encabritandose y, al terminar, queda suelto.
static void horse_step(Combat *cb, Enemy *e, const Terrain *t, float dt) {
    float run = e->horse_speed * expf(-(HORSE_REAR_SECONDS - e->horse_left) / 0.4f);
    e->horse_at.x += sinf(e->horse_yaw) * run * dt, e->horse_at.z += cosf(e->horse_yaw) * run * dt;
    e->horse_at.y = body_y(t, e->horse_at.x, e->horse_at.z, e->horse_at.y);
    if ((e->horse_left -= dt) > 0.0f) return;
    e->horse_left = 0.0f;
    loose_horse(cb, e->horse_at, e->horse_yaw);
}

// Un enemigo herido cae: muerto si lo que lo tumbo es letal (o se desangro); si no, abatido,
// en el suelo hasta que despierta a los 30-90 s (src/sim/stealth.h).
static void enemy_down_check(Combat *cb, Enemy *e) {
    if (e->state == EN_DEAD || !(e->h.down || e->h.dead)) return;
    e->windup = 0.0f, e->windup_move = 0;
    e->blocking = false;
    if (cb->hostage == (int)(e - cb->enemies) + 1) cb->hostage = 0; // el rehen cae: se suelta
    if (e->mounted) unhorse(cb, e, e->state != EN_ICE); // cae de la silla (en el agua helada, al agua)
    if (e->state != EN_DOWN) g_fight_falls++; // para el renombre: uno menos en pie
    // Abatido en el agua helada, se ahoga; la fiera de la guarida que cae, muere (no se la toma prisionera), y el bruto
    // que cae, tambien: no queda desmayado.
    if (e->h.dead || down_is_lethal(&e->h) || e->state == EN_ICE || e->kind == ENEMY_BEAST || e->kind == ENEMY_BRUTE) {
        e->state = EN_DEAD;
        e->corpse = CORPSE_SECONDS;
    } else if (e->state != EN_DOWN) {
        e->state = EN_DOWN;
        e->timer = down_wake_seconds(&cb->rng);
    }
}

// El hielo (docs/AGUA.md, fase 3): sobre el que aguanta, la capa puede romperse bajo un enemigo que anda (mas a
// caballo o en carro, y corriendo). Cae al agua helada y forcejea sin pelear (EN_ICE).
#define ENEMY_ICE_SECONDS 12.0f // lo que tarda en salir, mas o menos
#define ENEMY_ICE_COLD 2.0f     // vida por segundo que le quita el agua helada
static void enemy_ice_roll(Combat *cb, Enemy *e, const Terrain *t, const Player *p, float dt, char *log, size_t len) {
    if (e->state == EN_ICE || e->speed <= 0.0f || !standing(e) || g_cave) return; // adentro no hay hielo
    if (terrain_water_step(t, e->pos.x, e->pos.z) != WSTEP_ICE) return; // sobre el hielo que aguanta
    float ice = terrain_ice(t, e->pos.x, e->pos.z);
    float load = e->kind == ENEMY_CHARIOT ? 4.0f : e->mounted ? 2.5f : 1.0f;
    if (rng_float(&cb->rng) >= hazard_ice_break_chance(ice, e->speed, load) * dt) return;
    if (e->mounted) unhorse(cb, e, false); // el caballo sale nadando por su cuenta
    if (cb->hostage == (int)(e - cb->enemies) + 1) cb->hostage = 0;
    e->state = EN_ICE;
    e->timer = ENEMY_ICE_SECONDS * (0.7f + 0.6f * rng_float(&cb->rng));
    e->blocking = false, e->windup = 0.0f, e->windup_move = 0, e->speed = 0.0f;
    health_hit(&e->h, &cb->rng, 8.0f, WOUND_FROSTBITE, PART_RANDOM);
    char who[48];
    if (dist2(e->pos, p->pos) < 45.0f && !log[0])
        snprintf(log, len, T("¡El hielo se rompe bajo un %s! Forcejea en el agua helada."), lower_name(T(edef(e)->name), who, sizeof(who)));
}

// Los de cerca se enteran: van a por el jugador un rato aunque no lo vean.
static void alert_near(Combat *cb, Vector3 at, float radius, float seconds) {
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *o = &cb->enemies[i];
        if (!standing(o) || dist2(o->pos, at) > radius) continue;
        o->alert = fmaxf(o->alert, seconds);
        o->shown = 6.0f;
    }
}

// El abatido mas cercano a menos de reach (o NULL).
static Enemy *downed_near(Combat *cb, Vector3 pos, float reach) {
    Enemy *best = NULL;
    float bd = reach;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *e = &cb->enemies[i];
        if (!e->used || e->state != EN_DOWN) continue;
        float d = dist2(pos, e->pos);
        if (d < bd) bd = d, best = e;
    }
    return best;
}

int cb_punitive_alive(const Combat *cb) {
    int n = 0;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) n += cb->enemies[i].used && cb->enemies[i].punitive && cb->enemies[i].state != EN_DEAD;
    return n;
}

int cb_hostiles_near(const Combat *cb, Vector3 at, float r) {
    int n = 0;
    for (int i = 0; i < CB_MAX_ENEMIES; i++)
        n += standing(&cb->enemies[i]) && cb->enemies[i].state != EN_ICE && cb->enemies[i].state != EN_CALM && dist2(cb->enemies[i].pos, at) < r;
    return n;
}

bool cb_punitive_near(const Combat *cb, Vector3 at, float r) {
    for (int i = 0; i < CB_MAX_ENEMIES; i++)
        if (cb->enemies[i].punitive && standing(&cb->enemies[i]) && dist2(cb->enemies[i].pos, at) < r) return true;
    return false;
}

void cb_punitive_withdraw(Combat *cb, Vector3 to) {
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *e = &cb->enemies[i];
        if (!e->used || !e->punitive) continue;
        e->home = e->wander_to = to;
        e->alert = 0.0f;
        if (e->formation > 0 && e->formation <= CB_FORMATIONS) cb->formations[e->formation - 1].goal = to;
    }
}

int cb_city_standing(const Combat *cb, int city) {
    int n = 0;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) n += standing(&cb->enemies[i]) && cb->enemies[i].city == city + 1;
    return n;
}

// ------------------------------------------------------------------- la espalda y los rehenes

static bool g_jolt; // el jugador recibio un golpe fuerte en este cuadro (suelta al rehen)

// Los del mismo bando: el culto (fanaticos y captores), los reinos (sus soldados y su ejercito) o los
// bandidos (a pie, arqueros, jinetes).
static int side(EnemyKind k) {
    switch (k) {
    case ENEMY_FANATIC:
    case ENEMY_CAPTOR: return 1;
    case ENEMY_SOLDIER:
    case ENEMY_HEAVY_INFANTRY:
    case ENEMY_ROYAL_ARCHER:
    case ENEMY_CROSSBOWMAN:
    case ENEMY_CHARIOT: return 2;
    case ENEMY_BRUTE: return 3; // los brutos, de nadie
    case ENEMY_LEGEND: return 4; // el legendario anda solo
    default: return 0;
    }
}
static bool same_side(EnemyKind a, EnemyKind b) { return side(a) == side(b); }

static Enemy *hostage_of(Combat *cb) {
    int i = cb->hostage - 1;
    return i >= 0 && i < CB_MAX_ENEMIES && cb->enemies[i].used && cb->enemies[i].state == EN_HOSTAGE ? &cb->enemies[i] : NULL;
}

// La espalda ganada: el enemigo en pie mas cercano con el jugador en su cono trasero, a tiro, que no
// lo noto (o esta aturdido). A caballo no se le gana (src/sim/stealth.h), ni al bruto: es un gigante de 2,7 m, que no
// se agarra del cuello ni cae de una puñalada.
static Enemy *back_open(Combat *cb, const Player *p) {
    Enemy *best = NULL;
    float bd = BACKSTAB_RANGE;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *e = &cb->enemies[i];
        if (!standing(e) || e->mounted || e->kind == ENEMY_BRUTE) continue;
        float d = dist2(e->pos, p->pos);
        bool noticed = e->target == 0, stunned = e->stagger > 0.0f || e->knock > 0.0f;
        if (d < bd && stealth_backstab(e->pos.x, e->pos.z, e->yaw, p->pos.x, p->pos.z, noticed, stunned)) bd = d, best = e;
    }
    return best;
}

// Suelta al rehen (G, un golpe fuerte, o al caer). push: L lo empuja y cae al suelo.
static void release_hostage(Combat *cb, const Player *p, bool push, char *log, size_t len) {
    Enemy *e = hostage_of(cb);
    cb->hostage = 0;
    if (!e) return;
    e->state = EN_CHASE;
    e->target = 0;
    e->cooldown = 1.0f;
    char who[48];
    lower_name(T(edef(e)->name), who, sizeof(who));
    if (push) {
        e->pos.x += sinf(p->yaw) * 1.2f, e->pos.z += cosf(p->yaw) * 1.2f;
        e->knock = KNOCKDOWN_SECONDS;
        snprintf(log, len, T("Empujas al %s: cae de bruces."), who);
    } else {
        e->stagger = STAGGER_SECONDS;
        if (log) snprintf(log, len, T("Sueltas al %s."), who);
    }
}

// K con la espalda ganada (o con el rehen): lo mata en el acto. Por la espalda, solo lo oyen los que
// estan a menos de SILENT_ALERT_RANGE m; al rehen lo ven ejecutar todos los suyos que miran.
// ring: con la daga de anillo en la mano, la ejecucion se oye aun menos (src/sim/stealth.h).
static void player_backstab(Combat *cb, Player *p, Enemy *e, bool ring, char *log, size_t len) {
    bool hostage = e->state == EN_HOSTAGE;
    if (hostage) cb->hostage = 0;
    p->yaw = atan2f(e->pos.x - p->pos.x, e->pos.z - p->pos.z);
    cb->move = MOVE_BACKSTAB + 1;
    cb->move_anim = 0.9f;
    cb->attack_anim = 0.45f;
    cb->attack_cd = move_def(MOVE_BACKSTAB)->recovery;
    e->h.down = e->h.dead = true;
    e->state = EN_DEAD;
    e->corpse = CORPSE_SECONDS;
    e->windup = 0.0f, e->windup_move = 0;
    int heard = 0;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *o = &cb->enemies[i];
        if (!standing(o)) continue;
        float d = dist2(o->pos, e->pos);
        if (stealth_hears_kill_with(d, ring) || (hostage && same_side(o->kind, e->kind) && d < 25.0f)) o->alert = 15.0f, o->shown = 6.0f, heard++;
    }
    char who[48];
    lower_name(T(edef(e)->name), who, sizeof(who));
    if (hostage) snprintf(log, len, T("Ejecutas al %s delante de los suyos."), who);
    else if (heard) snprintf(log, len, T("Por la espalda: el %s cae sin un grito... pero alguien lo oyó."), who);
    else snprintf(log, len, T("Por la espalda: el %s cae sin un grito."), who);
}

// G con la espalda ganada: lo agarra por el cuello y lo usa de escudo.
static void take_hostage(Combat *cb, Player *p, Enemy *e, char *log, size_t len) {
    cb->hostage = (int)(e - cb->enemies) + 1;
    if (cb->target_lock == cb->hostage) cb->target_lock = 0;
    e->state = EN_HOSTAGE;
    e->target = 0;
    e->windup = 0.0f, e->windup_move = 0, e->attack_anim = 0.0f;
    e->blocking = false, e->block_timer = 0.0f;
    cb->blocking = false, cb->aiming = false, cb->draw = 0.0f, cb->v_hold = 0.0f;
    p->yaw = atan2f(e->pos.x - p->pos.x, e->pos.z - p->pos.z);
    char who[48];
    snprintf(log, len, T("Agarras al %s por el cuello: es tu rehén."),
             lower_name(T(edef(e)->name), who, sizeof(who)));
}

void cb_test_back(Combat *cb, Player *p, bool hostage, char *log, size_t len) {
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *e = &cb->enemies[i];
        if (!standing(e) || e->mounted) continue;
        e->state = EN_WANDER, e->target = -1, e->alert = 0.0f, e->timer = 30.0f, e->wander_to = e->pos;
        p->pos.x = e->pos.x - sinf(e->yaw) * 1.4f, p->pos.z = e->pos.z - cosf(e->yaw) * 1.4f;
        p->yaw = e->yaw;
        p->sneaking = true;
        if (hostage) take_hostage(cb, p, e, log, len);
        return;
    }
}

// ------------------------------------------------------------------- cuerpo a cuerpo
// Las reglas estan en src/sim/melee.h; aqui se arma quien pelea y se aplica el resultado.
static float facing_to(Vector3 pos, float yaw, Vector3 from) {
    Vector3 fwd = { sinf(yaw), 0, cosf(yaw) };
    Vector3 to = Vector3Normalize((Vector3){ from.x - pos.x, 0, from.z - pos.z });
    return Vector3DotProduct(fwd, to);
}

static float armor_kg(const Armor *a) { return (1.0f - armor_speed_scale(a)) * 200.0f; }

// El escudo en el brazo (no a la espalda): con la espada enfundada tambien cubre, para y carga.
static bool player_has_shield(const GameActions *ga) {
    return hands_out(&ga->hands, HAND_LEFT) && ga->hands.left.kind == INV_HANDS_SHIELD;
}

// La daga de anillo en alguna mano (desenvainada): llaves, rehen y ejecucion (src/sim/stealth.h).
static bool player_ring(const GameActions *ga) {
    return (hands_out(&ga->hands, HAND_RIGHT) && weapon_stats(ga->hands.right.id).ring) ||
           (hands_out(&ga->hands, HAND_LEFT) && weapon_stats(ga->hands.left.id).ring);
}

// El arma a distancia en la mano (fuera), o NULL.
static const RangedDef *drawn_ranged(const GameActions *ga) {
    return hands_out(&ga->hands, HAND_RIGHT) ? ranged_def(ga->hands.right.id) : NULL;
}

// La lanza ligera en la mano del arma (fuera): J la arroja en vez del parry (src/sim/ballistics.h, throw_def), o NULL.
static const RangedDef *javelin_in_hand(const GameActions *ga) {
    return hands_out(&ga->hands, HAND_RIGHT) ? throw_def(ga->hands.right.id) : NULL;
}

static Fighter fighter_player(const Combat *cb, const Player *p, const GameActions *ga, Vector3 from) {
    Fighter f = { 0 };
    f.ring = player_ring(ga);
    f.shield = player_has_shield(ga);
    f.blocking = cb->blocking || cb->charge_timer > 0.0f;
    f.down = cb->player.down || cb->knock > 0.0f;
    f.staggered = cb->stagger > 0.0f || cb->exposed > 0.0f; // expuesto tras un parry a destiempo: sin guardia
    f.attacking = cb->attack_anim > 0.0f || cb->v_hold > 0.2f;
    f.armed = hands_attack_weapon(&ga->hands, 1, NULL)[0] != '\0';
    f.facing = facing_to(p->pos, p->yaw, from);
    f.strength = 1.0f;
    f.weight = armor_kg(&cb->armor) + (ga->mounted >= 0 ? MOUNT_WEIGHT : 0.0f);
    f.health = fmaxf(0.0f, cb->player.hp / cb->player.hp_max);
    return f;
}

static const char *enemy_weapon(const Enemy *e) { return e->armed ? edef(e)->weapon : ""; }

// El sonido de un golpe cuerpo a cuerpo en at (src/game/audio_game.c): el arma que corta el aire, la que da, la que
// paran; el escudo que choca; el puño y la patada.
static void melee_sound(const MeleeResult *r, MeleeMove mv, const char *weapon, Vector3 at) {
    bool armed = weapon && weapon[0];
    bool strike = mv == MOVE_LIGHT || mv == MOVE_HEAVY || mv == MOVE_BACKSTAB || mv == MOVE_FINISH;
    SoundId snd;
    if (mv == MOVE_SHIELD_BASH || mv == MOVE_SHIELD_CHARGE) {
        if (!r->landed) return;
        snd = SND_BLOQUEO;
    } else if (!r->landed) {
        if (!armed || !strike) return;
        snd = SND_TAJO;
    } else if (r->blocked) {
        snd = armed ? SND_BLOQUEO : SND_PUNO;
    } else if (mv == MOVE_KICK || mv == MOVE_RUN_KICK) {
        snd = SND_PATADA;
    } else {
        snd = armed && strike ? SND_IMPACTO : SND_PUNO;
    }
    au_play(snd, &at, mv == MOVE_HEAVY ? 1.0f : 0.85f);
}

static Fighter fighter_enemy(const Enemy *e, Vector3 from) {
    const EnemyDef *def = edef(e);
    Fighter f = { 0 };
    f.shield = e->shield;
    f.blocking = e->blocking;
    f.down = e->knock > 0.0f || e->state == EN_DEAD || e->state == EN_DOWN;
    f.staggered = e->stagger > 0.0f;
    f.attacking = e->attack_anim > 0.0f || e->windup > 0.0f;
    f.armed = e->armed;
    f.facing = facing_to(e->pos, e->yaw, from);
    // Fuerza: su daño frente al de su arma (un bandido curtido pega mas con el mismo sable).
    float wd = weapon_stats(def->weapon).damage;
    f.strength = wd > 0.0f ? def->damage / wd : 1.0f;
    f.weight = armor_kg(&e->armor) + (e->mounted ? MOUNT_WEIGHT : 0.0f) + (e->kind == ENEMY_BRUTE ? BRUTE_WEIGHT : 0.0f);
    f.health = fmaxf(0.0f, e->h.hp / e->h.hp_max);
    f.ring = e->armed && weapon_stats(def->weapon).ring;
    return f;
}

// El arma id tirada en el suelo mas cerca de pos, a menos de range m (su indice en los props), o -1.
static int weapon_on_ground(const Props *props, const char *id, Vector3 pos, float range) {
    int best = -1;
    float bd = range;
    for (int i = 0; props && id && id[0] && i < props->count; i++) {
        const Prop *pr = &props->items[i];
        if (pr->flying || strcmp(pr->item->id, id)) continue;
        float d = dist2(pos, pr->pos);
        if (d < bd) bd = d, best = i;
    }
    return best;
}

// El arma de uno de la tribu (v0.23.0): la de su oficio (squad_arms); desarmado, el puño.
static const char *member_weapon(const Npc *n, const Member *m) { return n->disarmed ? "" : squad_arms(m->role, m->champion >= 0, m->id).weapon; }

// Las paradas de la gente (v0.23.0, melee_npc_parry): contra el jugador, menos (lo ven venir peor); una que le haga
// soltar el arma, mas rara que entre la gente.
#define PARRY_VS_PLAYER 0.7f
#define PARRY_DISARMS_PLAYER 0.9f
#define REARM_RANGE 8.0f // m: hasta aca va a recoger su arma el desarmado

static Fighter fighter_member(const Npc *n, const Member *m, const Troop *troop, Vector3 from) {
    const Champion *c = troop_champion(troop, m->id);
    Fighter f = { 0 };
    f.down = m->health.down || n->knock > 0.0f;
    f.staggered = n->stagger > 0.0f;
    f.attacking = n->fight_anim > 0.0f;
    f.armed = !n->disarmed;
    f.shield = squad_arms(m->role, m->champion >= 0, m->id).shield != NULL; // el de su oficio
    f.facing = facing_to(n->pos, n->yaw, from);
    f.strength = (c ? c->stats.strength : 1.0f) * COMPANION_DAMAGE / weapon_stats("arma.corta.sable").damage;
    if (m->role == ROLE_SOLDIER || m->role == ROLE_GUARD) f.strength *= 1.3f; // el oficio de las armas
    f.weight = armor_kg(&m->armor);
    f.health = fmaxf(0.0f, m->health.hp / m->health.hp_max);
    return f;
}

// Que movimiento elige un luchador de la IA contra su rival (enemigos y escolta).
static MeleeMove ai_choose(Rng *rng, const Fighter *self, const Fighter *foe, const char *weapon, bool running, float dist) {
    float r = rng_float(rng);
    if (foe->down) return r < 0.5f ? MOVE_HEAVY : MOVE_LIGHT; // en el suelo: a rematar
    if (foe->blocking && foe->shield) { // contra un escudo en guardia: romperla
        if (running && r < 0.5f) return MOVE_RUN_KICK;
        if (r < 0.3f) return MOVE_KICK;
        if (r < 0.5f && dist < 1.3f) return MOVE_GRAPPLE;
        if (r < 0.75f && weapon_can_hook(weapon)) return MOVE_HOOK;
        return MOVE_HEAVY;
    }
    if (foe->blocking) { // contra una guardia con el arma: patadas y golpes pesados que la cansan
        if (r < 0.3f) return running ? MOVE_RUN_KICK : MOVE_KICK;
        if (r < 0.55f) return MOVE_HEAVY;
        if (r < 0.65f && dist < 1.3f) return MOVE_GRAPPLE;
        return MOVE_LIGHT;
    }
    if (self->shield && r < 0.1f) return MOVE_SHIELD_BASH;
    if (r < 0.14f) return MOVE_HEAVY;
    if (r < 0.22f) return MOVE_KICK;
    if (r < 0.27f && dist < 1.3f) return MOVE_GRAPPLE;
    return MOVE_LIGHT;
}

static const char *move_verb(MeleeMove m) {
    switch (m) {
    case MOVE_KICK: return T("Patada");
    case MOVE_RUN_KICK: return T("Patada a la carrera");
    case MOVE_SHIELD_BASH: return T("Golpe de escudo");
    case MOVE_SHIELD_CHARGE: return T("Carga con escudo");
    case MOVE_GRAPPLE: return T("Agarre");
    case MOVE_HOOK: return T("Gancho");
    case MOVE_HEAVY: return T("Golpe pesado");
    default: return T("Golpe");
    }
}

static void drop_item(Props *props, const char *id, Vector3 at) {
    if (g_cave && id && id[0]) { // adentro queda en la cueva: F lo recoge
        LootItem it = { id, 1, 1.0f };
        cv_drop_loot(at, &it, 1);
        return;
    }
    if (props && id && id[0]) props_add(props, id, (Vector3){ at.x + 0.6f, at.y, at.z + 0.3f }, 0.7f);
}

// El arma que una parada le hace soltar a quien mira hacia yaw (v0.23.0): sale despedida DISARM_FLING m hacia atras y a
// un costado (para recogerla, se da vuelta).
#define DISARM_FLING 2.2f
static void drop_away(Props *props, const char *id, Vector3 at, float yaw) {
    float a = yaw + PI + 0.7f; // atras, a 40 grados
    drop_item(props, id, (Vector3){ at.x + sinf(a) * DISARM_FLING - 0.6f, at.y, at.z + cosf(a) * DISARM_FLING - 0.3f }); // drop_item suma (0,6; 0,3)
}

// Aplica el resultado a un enemigo. attacker: 0 jugador (escribe el registro), >0 integrante.
static void hit_enemy(Combat *cb, Enemy *e, MeleeMove m, const MeleeResult *r, Props *props, int attacker, char *log,
                      size_t len) {
    const EnemyDef *def = edef(e);
    float absorbed = 0.0f, lift = drawn_lift(cb, e); // en la silla, antes de que caiga
    bool broke = false;
    int wi = -1;
    if (r->damage > 0.5f)
        wi = combat_apply_strike(&e->h, &e->armor, &cb->rng, r->damage, r->wound, PART_RANDOM, r->pierce, r->crush, &absorbed, &broke);
    if (r->landed) e->hit_anim = 0.3f, e->shown = 6.0f;
    if (r->landed) // la sangre o las chispas: el golpe le llega de delante (mira a quien pelea)
        fxg_strike((Vector3){ e->pos.x + sinf(e->yaw), e->pos.y, e->pos.z + cosf(e->yaw) }, e->pos, lift, r->blocked, wi >= 0);
    if (r->staggered) e->stagger = STAGGER_SECONDS, e->blocking = false;
    if (r->knocked_down) e->knock = KNOCKDOWN_SECONDS, e->blocking = false;
    bool unhorsed = false, chariot = e->kind == ENEMY_CHARIOT;
    if (r->knocked_down && e->mounted) unhorse(cb, e, true), unhorsed = true; // derribado: cae del caballo, que queda suelto
    const Inventory *inv = props ? props->inv : NULL; // lo que cae: lo que se ve (ga_gear_shown)
    if (r->shield_dropped && e->shield) e->shield = false, drop_item(props, inv ? ga_gear_shown(props, inv, def->shield) : def->shield, e->pos);
    if (r->disarmed && e->armed) e->armed = false, drop_away(props, inv ? ga_gear_shown(props, inv, def->weapon) : def->weapon, e->pos, e->yaw);
    if (e->target < 0 && attacker == 0) e->target = 0; // ahora sabe donde estas
    enemy_down_check(cb, e);
    if (attacker != 0 || !log) return;
    char who[48], d[128];
    lower_name(T(def->name), who, sizeof(who));
    if (e->state == EN_DEAD) snprintf(log, len, T("Matas al %s: deja botín (F para recogerlo)."), who);
    else if (e->state == EN_DOWN && e->kind == ENEMY_LEGEND) snprintf(log, len, "%s", T("El guerrero legendario cae abatido: F le ofreces sumarse a la tribu; H lo remata."));
    else if (e->state == EN_DOWN) snprintf(log, len, T("El %s cae abatido: F lo toma prisionero; H lo remata."), who);
    else if (unhorsed && chariot) snprintf(log, len, T("%s: ¡vuelcas el carro de guerra!"), move_verb(m));
    else if (unhorsed) snprintf(log, len, T("%s: ¡derribas al %s del caballo!"), move_verb(m), who);
    else if (r->attacker_staggered && m == MOVE_GRAPPLE) snprintf(log, len, T("El %s se zafa del agarre: ¡quedas expuesto!"), who);
    else if (!r->landed && m == MOVE_HOOK) snprintf(log, len, "%s", T("Tu arma no tiene gancho (hacha, guja o alabarda)."));
    else if (!r->landed) snprintf(log, len, "%s", T("Sin escudo no puedes hacer eso."));
    else if (r->shield_dropped) snprintf(log, len, T("%s: ¡le arrancas el escudo al %s!"), move_verb(m), who);
    else if (r->disarmed && m == MOVE_GRAPPLE) snprintf(log, len, T("Le agarras el brazo armado y lo desarmas con una llave: ¡el %s cae!"), who);
    else if (r->disarmed) snprintf(log, len, T("¡Le haces soltar el arma al %s!"), who);
    else if (m == MOVE_DEFLECT) snprintf(log, len, T("Desvías el golpe del %s: ¡queda abierto!"), who);
    else if (r->knocked_down) snprintf(log, len, T("%s: ¡el %s cae al suelo!"), move_verb(m), who);
    else if (m == MOVE_HEAVY && r->blocked) snprintf(log, len, T("Tu golpe pesado rompe la guardia del %s."), who);
    else if (r->blocked && r->attacker_staggered) snprintf(log, len, "%s", T("Escudo contra escudo: los dos os tambaleáis."));
    else if (r->blocked) snprintf(log, len, T("El %s para tu %s%s."), who, m == MOVE_KICK ? T("patada con el escudo: pierde la guardia") : T("golpe"),
                                  e->shield ? "" : T(" con el arma"));
    else if (m == MOVE_HOOK) snprintf(log, len, T("No logras arrancarle el escudo al %s."), who);
    else if (wi >= 0) describe_hit(&e->h, wi, absorbed, broke, d, sizeof(d)), snprintf(log, len, "%s: %s.", move_verb(m), d);
    else if (r->staggered) snprintf(log, len, T("%s: el %s se tambalea."), move_verb(m), who);
}

// El jugador suelta el arma de la mano con la que golpea (v0.23.0): queda en el suelo a sus pies (F la recoge). La de
// verdad sale de donde estaba (la mochila, la armeria o el acopio); la del equipo de siempre queda trabada hasta
// recogerla o tener otra (GameActions.pl_dropped). Devuelve false si no tenia ninguna en la mano.
static bool player_drop_weapon(GameActions *ga, Props *props, Vector3 at) {
    bool off = false;
    char id[INV_ID_LEN];
    snprintf(id, sizeof(id), "%s", hands_attack_weapon(&ga->hands, 1, &off)); // apunta a la mano: se copia antes de vaciarla
    if (!id[0]) return false;
    hands_clear(&ga->hands, off ? HAND_LEFT : HAND_RIGHT);
    if (bag_take(&ga->backpack, id, 1, NULL) < 1 && bag_take(&ga->armory, id, 1, NULL) < 1) stock_take(ga_stock(ga), id, 1);
    snprintf(ga->pl_dropped, sizeof(ga->pl_dropped), "%s", id);
    drop_item(props, id, at);
    return true;
}

static void hit_player(Combat *cb, GameActions *ga, Props *props, Vector3 at, MeleeMove m, const MeleeResult *r, const char *who, char *log,
                       size_t len) {
    float absorbed = 0.0f;
    bool broke = false;
    int wi = -1;
    if (r->damage > 0.5f)
        wi = combat_apply_strike(&cb->player, &cb->armor, &cb->rng, r->damage, r->wound, PART_RANDOM, r->pierce, r->crush, &absorbed, &broke);
    if (r->landed) cb->hit_anim = 0.3f;
    if (r->staggered) cb->stagger = STAGGER_SECONDS;
    if (r->knocked_down) cb->knock = KNOCKDOWN_SECONDS, cb->charge_timer = 0.0f;
    if (r->guard_cost > 0.0f) player_stamina_spend(r->guard_cost); // cubrirse cansa (con el arma, mas)
    if (hostage_jolted(r->damage, r->knocked_down, r->staggered, player_ring(ga))) g_jolt = true; // un golpe fuerte suelta al rehen
    bool unhorsed = r->knocked_down && ga->mounted >= 0;
    if (unhorsed) player_unhorse(cb, ga); // te tira del caballo: caes de la silla
    // Lo que se suelta queda en la mano de la tribu: la barra rapida (1 a 9) lo vuelve a empuñar.
    bool had_shield = player_has_shield(ga);
    if (r->shield_dropped && had_shield) hands_clear(&ga->hands, HAND_LEFT);
    // Se pierde el arma que estaba fuera (la enfundada no se la llevan): la de la mano con la que golpea, que cae al suelo
    // (v0.23.0: F la recoge).
    bool dropped = r->disarmed && player_drop_weapon(ga, props, at);
    char name[48], d[128];
    lower_name(who, name, sizeof(name));
    if (r->shield_dropped) snprintf(log, len, T("¡El %s te arranca el escudo! (1 a 9 para volver a empuñar)"), name);
    else if (dropped) snprintf(log, len, T("¡El %s te desarma con una llave! Tu arma cae al suelo (F para recogerla)."), name);
    else if (unhorsed) snprintf(log, len, T("%s del %s: ¡te tira del caballo!"), move_verb(m), name);
    else if (r->knocked_down) snprintf(log, len, T("%s del %s: ¡te derriba!"), move_verb(m), name);
    else if (r->blocked && r->staggered) snprintf(log, len, T("%s del %s contra tu guardia: la pierdes."), move_verb(m), name);
    else if (r->blocked && !had_shield) snprintf(log, len, T("Paras con el arma el golpe del %s: aguanta la mitad y cansa."), name);
    else if (r->blocked) snprintf(log, len, T("Paras el golpe del %s."), name);
    else if (r->attacker_staggered) snprintf(log, len, T("Te zafas del agarre del %s."), name);
    else if (wi >= 0) describe_hit(&cb->player, wi, absorbed, broke, d, sizeof(d)), snprintf(log, len, T("Te hieren: %s."), d);
}

static void hit_member(Combat *cb, GameActions *ga, Troop *troop, Member *m, const MeleeResult *r, char *log, size_t len) {
    if (r->damage > 0.5f)
        combat_apply_strike(&m->health, &m->armor, &cb->rng, r->damage, r->wound, PART_RANDOM, r->pierce, r->crush, NULL, NULL);
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
        Npc *n = &ga->npcs[i];
        if (n->member_id != m->id) continue;
        if (r->landed) n->hurt_anim = 0.3f;
        if (r->staggered) n->stagger = STAGGER_SECONDS;
        if (r->knocked_down) n->knock = KNOCKDOWN_SECONDS;
    }
    if (m->health.down) snprintf(log, len, T("¡%s cae herido! Acércate y pulsa B para levantarlo."), m->name);
}

// El enemigo vivo mas cercano delante de pos, a menos de reach.
static Enemy *enemy_in_front(Combat *cb, Vector3 pos, float yaw, float reach, float *dist) {
    Enemy *best = NULL;
    float bd = reach;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *e = &cb->enemies[i];
        if (!standing(e)) continue;
        float d = dist2(pos, e->pos);
        if (d < bd && (d < 0.8f || facing_to(pos, yaw, e->pos) > 0.3f)) bd = d, best = e;
    }
    if (dist) *dist = bd;
    return best;
}

// ------------------------------------------------------------------- objetivo
static Enemy *locked(Combat *cb) {
    int i = cb->target_lock - 1;
    return i >= 0 && i < CB_MAX_ENEMIES && standing(&cb->enemies[i]) ? &cb->enemies[i] : NULL;
}

const Enemy *cb_target(const Combat *cb) { return locked((Combat *)cb); }

// Un animal se puede elegir de objetivo si es salvaje (para cazarlo o echarle el lazo): el ganado, los
// domados y las monturas de la tribu no.
static bool animal_targetable(const Animal *a) { return a->used && a->state == ANIMAL_WILD && !a->ridden; }

static const Animal *locked_animal(const Combat *cb, const GameActions *ga) {
    int i = -cb->target_lock - 1;
    if (cb->target_lock >= 0 || !ga || i < 0 || i >= ga->animal_count) return NULL;
    const Animal *a = &ga->animals[i];
    return animal_targetable(a) ? a : NULL;
}

const Animal *cb_target_animal(const Combat *cb, const GameActions *ga) {
    return locked_animal(cb, ga);
}

static int target_cands(const Combat *cb, const GameActions *ga, TargetCand *c) {
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        const Enemy *e = &cb->enemies[i];
        // El legendario neutral (EN_CALM) se elige con O, pero la escolta y los guardias (ga NULL) no lo atacan hasta que pelea.
        c[i] = (TargetCand){ e->pos.x, e->pos.z, standing(e) && (ga || e->state != EN_CALM) };
    }
    for (int i = 0; ga && i < ga->animal_count && i < GA_MAX_ANIMALS; i++) {
        const Animal *a = &ga->animals[i];
        c[CB_MAX_ENEMIES + i] = (TargetCand){ a->x, a->z, animal_targetable(a) && !g_cave }; // adentro no hay fauna
    }
    return CB_MAX_ENEMIES + (ga ? GA_MAX_ANIMALS : 0);
}

// O: el siguiente (dir 1) o el anterior (-1). Se pierde a TARGET_RANGE o si muere.
void cb_cycle_target(Combat *cb, const GameActions *ga, const Terrain *terrain, const Player *p,
                     int dir, char *log, size_t len) {
    TargetCand c[CB_MAX_ENEMIES + GA_MAX_ANIMALS];
    int n = target_cands(cb, ga, c);
    int current = cb->target_lock > 0 ? cb->target_lock - 1 :
                  cb->target_lock < 0 ? CB_MAX_ENEMIES - cb->target_lock - 1 : -1;
    int next = target_cycle(c, n, p->pos.x, p->pos.z, p->yaw, current, dir);
    (void)terrain;
    if (next < 0) {
        cb->target_lock = 0;
        return;
    }
    cb->target_lock = next < CB_MAX_ENEMIES ? next + 1 : -(next - CB_MAX_ENEMIES) - 1;
    char who[48];
    if (next < CB_MAX_ENEMIES)
        snprintf(log, len, T("Objetivo: %s."), lower_name(T(edef(&cb->enemies[next])->name), who, sizeof(who)));
    else if (ga) {
        const SpeciesDef *d = species_def(ga->animals[next - CB_MAX_ENEMIES].species);
        snprintf(log, len, T("Objetivo: %s."), lower_name(T(d->name), who, sizeof(who)));
    }
}

// La linea de vision entre dos puntos: la tapan el relieve y las formaciones de roca (los voxeles), si
// la linea pasa a menos de 3 m del suelo junto a ellas.
static bool target_line_of_sight(const Terrain *t, Vector3 from, Vector3 to) {
    if (g_cave) { // adentro, la roca: las paredes, la boveda y el techo de los pasillos
        for (int i = 1; i < 10; i++) {
            float k = (float)i / 10.0f, x = Lerp(from.x, to.x, k), z = Lerp(from.z, to.z, k), y = Lerp(from.y, to.y, k), fy = 0.0f;
            int where = -1;
            if (!cave_floor(g_cave, x, z, &fy, &where) || y < fy + 0.15f || y > cave_rock_above(g_cave, x, z, where, fy) - 0.1f)
                return false;
        }
        return true;
    }
    if (!t) return true;
    for (int i = 1; i < 8; i++) {
        float k = i / 8.0f;
        float x = Lerp(from.x, to.x, k), z = Lerp(from.z, to.z, k), y = Lerp(from.y, to.y, k), ground = terrain_height(t, x, z);
        if (ground > y - 0.35f) return false;
        if (y - ground < 3.0f && terrain_near_feature(t, x, z, 0.0f)) return false;
    }
    return true;
}

// Donde esta el objetivo (el pecho) y si se lo ve; false si ya no vale (muerto o fuera).
static bool target_pos(const Combat *cb, const GameActions *ga, const Terrain *t, Vector3 *out) {
    if (cb->target_lock > 0) {
        const Enemy *e = locked((Combat *)cb);
        if (!e) return false;
        *out = (Vector3){ e->pos.x, e->pos.y + (e->mounted ? 2.1f : 1.1f), e->pos.z };
        return true;
    }
    const Animal *a = locked_animal(cb, ga);
    if (!a) return false;
    *out = (Vector3){ a->x, fg_animal_ground(ga, t, (int)(a - ga->animals)) + species_def(a->species)->size * 0.6f + a->alt, a->z };
    return true;
}

// El objetivo se pierde muerto o a mas de TARGET_RANGE; sin verlo (el relieve, una roca), a los
// TARGET_UNSEEN_S s; cubierto (C), no se pierde (las hojas: «objetivo se mantiene selecto»).
static void keep_target(Combat *cb, const GameActions *ga, const Terrain *t, const Player *p, float dt) {
    if (!cb->target_lock) {
        cb->target_unseen = 0.0f;
        return;
    }
    Vector3 pos;
    bool alive = target_pos(cb, ga, t, &pos);
    bool seen = alive && target_line_of_sight(t, (Vector3){ p->pos.x, p->pos.y + player_eye_height(p), p->pos.z }, pos);
    if (!target_hold(&cb->target_unseen, alive, alive ? dist2(pos, p->pos) : 1e9f, seen, p->covered, dt)) cb->target_lock = 0;
}

bool cb_pick_target(Combat *cb, const GameActions *ga, const Terrain *t, const Player *p,
                    Camera3D cam, Vector2 pointer, int w, int h, char *log, size_t len) {
    int best = -1;
    float bd = 18.0f; // px de la pantalla virtual
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        const Enemy *e = &cb->enemies[i];
        if (!standing(e)) continue;
        Vector3 torso = { e->pos.x, e->pos.y + (e->mounted ? 2.1f : 1.1f), e->pos.z };
        Vector3 to = Vector3Subtract(torso, cam.position);
        if (Vector3DotProduct(to, Vector3Subtract(cam.target, cam.position)) <= 0.0f ||
            Vector3Length(to) > TARGET_RANGE + 12.0f ||
            !target_line_of_sight(t, (Vector3){ p->pos.x, p->pos.y + player_eye_height(p), p->pos.z }, torso)) continue;
        Vector2 s = GetWorldToScreenEx(torso, cam, w, h);
        float d = Vector2Distance(s, pointer);
        if (d < bd) bd = d, best = i;
    }
    for (int i = 0; ga && i < ga->animal_count && i < GA_MAX_ANIMALS; i++) {
        const Animal *a = &ga->animals[i];
        if (!animal_targetable(a)) continue;
        Vector3 pos = { a->x, fg_animal_ground(ga, t, i) + species_def(a->species)->size * 0.6f + a->alt, a->z };
        Vector3 to = Vector3Subtract(pos, cam.position);
        if (Vector3DotProduct(to, Vector3Subtract(cam.target, cam.position)) <= 0.0f ||
            Vector3Length(to) > TARGET_RANGE + 12.0f ||
            !target_line_of_sight(t, (Vector3){ p->pos.x, p->pos.y + player_eye_height(p), p->pos.z }, pos)) continue;
        Vector2 s = GetWorldToScreenEx(pos, cam, w, h);
        float d = Vector2Distance(s, pointer);
        if (d < bd) bd = d, best = CB_MAX_ENEMIES + i;
    }
    if (best < 0) return false;
    int selected = best < CB_MAX_ENEMIES ? best + 1 : -(best - CB_MAX_ENEMIES) - 1;
    if (selected == cb->target_lock) return false; // sobre el elegido: ese clic es un golpe
    cb->target_lock = selected;
    g_click_used = true;
    char who[48];
    if (best < CB_MAX_ENEMIES)
        snprintf(log, len, T("Objetivo: %s."), lower_name(T(edef(&cb->enemies[best])->name), who, sizeof(who)));
    else
        snprintf(log, len, T("Objetivo: %s."), lower_name(T(species_def(ga->animals[best - CB_MAX_ENEMIES].species)->name), who, sizeof(who)));
    return true;
}

// A quien va el golpe: el elegido si esta a tiro (y el jugador se vuelve hacia el), o el mas
// cercano delante.
static Enemy *melee_target(Combat *cb, Player *p, float reach, float *dist) {
    Enemy *e = locked(cb);
    if (e && dist2(p->pos, e->pos) < reach) {
        p->yaw = atan2f(e->pos.x - p->pos.x, e->pos.z - p->pos.z);
        if (dist) *dist = dist2(p->pos, e->pos);
        return e;
    }
    return enemy_in_front(cb, p->pos, p->yaw, reach, dist);
}

// Los choques de aceros que se ven un momento despues del golpe: cuando las dos hojas llegan a tocarse (clash_tick).
#define CLASH_SLOTS 4
static struct {
    float due, floor; // cuanto falta (s; 0: libre) y la altura del suelo
    Vector3 at;
} g_clashes[CLASH_SLOTS];

static bool g_test_clash;     // prueba (--choque, cb_test_clash)
static int g_test_clash_seen; // los cuadros desde que saltaron sus chispas (0: todavia no), para la foto

static void clash_tick(float dt) {
    if (g_test_clash_seen > 0) g_test_clash_seen++;
    for (int i = 0; i < CLASH_SLOTS; i++)
        if (g_clashes[i].due > 0.0f && (g_clashes[i].due -= dt) <= 0.0f) {
            g_clashes[i].due = 0.0f;
            fxg_clash(g_clashes[i].at, g_clashes[i].floor);
            if (g_test_clash && !g_test_clash_seen) g_test_clash_seen = 1;
        }
}

// Los dos golpean a la vez (src/sim/melee.h, melee_clash): las hojas chocan y nadie se hiere. El golpe del enemigo no
// cae: su tajo sigue hasta el final (se encuentra con el otro) y rebota (CLASH_RECOIL s sin golpear); si golpeaba ligero
// contra un pesado, se tambalea. El destello, las chispas y el sonido, entre los dos y a la altura de los brazos, cuando
// las hojas se tocan: el golpe de quien choca recien sale y al del enemigo le quedaban left s. Devuelve quien se impone
// (melee_clash_winner: 1, el otro; -1, el enemigo; 0, parejos): al otro le toca su parte (el rebote y el tambaleo).
static int steel_clash(Enemy *e, MeleeMove mine, Vector3 other, float other_lift) {
    MeleeMove theirs = (MeleeMove)(e->windup_move - 1);
    float left = e->windup;
    int win = melee_clash_winner(mine, theirs);
    e->windup = 0.0f, e->windup_move = 0;
    e->cooldown = fmaxf(e->cooldown, CLASH_RECOIL);
    e->attack_anim = 0.45f, e->move = (int)theirs + 1, e->move_anim = 0.45f;
    if (theirs == MOVE_LIGHT) e->combo = e->combo % 3 + 1;
    if (win > 0) e->stagger = CLASH_STAGGER, e->blocking = false;
    e->shown = 6.0f;
    Vector3 at = { (e->pos.x + other.x) * 0.5f, (e->pos.y + enemy_lift(e) + other.y + other_lift) * 0.5f + 1.45f, (e->pos.z + other.z) * 0.5f };
    float delay = fminf(0.2f, 0.5f * (left + 0.15f)); // el medio entre los dos golpes: el que sale tarda unos 0,15 s en llegar
    for (int i = 0; i < CLASH_SLOTS; i++)
        if (g_clashes[i].due <= 0.0f) {
            g_clashes[i].due = delay, g_clashes[i].at = at, g_clashes[i].floor = fminf(e->pos.y, other.y);
            break;
        }
    au_play_later(SND_CHOQUE, &at, mine == MOVE_HEAVY || theirs == MOVE_HEAVY ? 1.0f : 0.85f, delay);
    return win;
}

// El jugador hace un movimiento: contra el enemigo de delante, o un animal, un nido o un pez.
static void player_move(Combat *cb, Player *p, GameActions *ga, const Terrain *t, Props *props, MeleeMove m, char *log,
                        size_t len) {
    int step = 1;
    if (m == MOVE_LIGHT) {
        step = cb->combo_timer > 0.0f ? cb->combo % 3 + 1 : 1;
        cb->combo = step;
    }
    bool off = false;
    const char *weapon = hands_attack_weapon(&ga->hands, step, &off);
    WeaponStats w = weapon_stats(weapon);
    const MoveDef *md = move_def(m);
    float reach = md->reach > 0.0f ? md->reach : w.reach;
    bool riding = ga->mounted >= 0;
    bool strike = m == MOVE_LIGHT || m == MOVE_HEAVY;
    if (strike && w.mounted_only && !riding) { // la lanza pesada: cuatro metros de asta, solo desde la silla
        snprintf(log, len, "%s", T("La lanza pesada solo sirve a caballo: monta (R) y ponla en ristre (K)."));
        cb->attack_cd = 0.4f;
        return;
    }
    // La inercia del galope: el sable la aprovecha entera, las demas, la mitad (src/sim/combat.h).
    float momentum = riding ? weapon_mounted_scale(weapon, cb->pl_speed) : 1.0f;
    float hand = off && !w.ring ? 0.8f : 1.0f; // la mano torpe; la daga de anillo esta hecha para ella
    if (riding) reach += MOUNT_REACH;
    cb->attack_cd = m == MOVE_LIGHT ? melee_combo_cooldown(weapon, w.cooldown, step) : m == MOVE_HEAVY ? w.cooldown * 1.6f
                                                                                                     : md->recovery;
    cb->combo_timer = m == MOVE_LIGHT ? cb->attack_cd + COMBO_WINDOW : 0.0f;
    cb->move = (int)m + 1;
    if (!riding) player_stamina_spend(m == MOVE_LIGHT ? 0.04f : 0.09f); // cada golpe cansa; los fuertes, mas
    cb->move_anim = 0.45f;
    if (m == MOVE_LIGHT || m == MOVE_HEAVY) cb->attack_anim = 0.4f;
    ga->pl_spear = w.spear;
    float ed;
    Enemy *e = melee_target(cb, p, reach + 0.6f, &ed);
    // Un animal mas cerca que el enemigo: el golpe (o la patada) es para el.
    float ad;
    int an = m == MOVE_GRAPPLE || m == MOVE_HOOK || m == MOVE_SHIELD_BASH || g_cave ? -1 : fg_melee_target(ga, t, p->pos, p->yaw, reach, &ad);
    // El que te tiene agarrado es siempre el blanco del contragolpe, aunque haya un enemigo mas cerca.
    bool on_me = an >= 0 && ga->animals[an].mode == MODE_GRAPPLE && ga->animals[an].tkind == TGT_HUMAN && ga->animals[an].target == 0;
    if (an >= 0 && (!e || ad < ed || on_me)) {
        float base = m == MOVE_LIGHT || m == MOVE_HEAVY ? w.damage * (m == MOVE_HEAVY ? 1.8f : melee_combo_scale(step)) : md->damage;
        float dmg = combat_damage(base, hand * momentum * (1.0f + ig_stat(ga, STAT_MELEE)) * (1.0f - 0.35f * wg_clumsy(ga)), player_attack_scale(cb),
                                  false, &cb->rng);
        fg_hurt(ga, an, dmg, m == MOVE_LIGHT || m == MOVE_HEAVY ? w.wound : WOUND_BRUISE, PART_RANDOM, 0, log, len);
        return;
    }
    if (!e) {
        if ((m != MOVE_LIGHT && m != MOVE_HEAVY) || g_cave) return; // adentro, al aire (las vetas se pican con F)
        // Nada a quien golpear: un nido que se enfada o un pez en el agua.
        float rock_dmg = (m == MOVE_HEAVY ? 1.8f : 1.0f) * w.damage * (w.wound == WOUND_BRUISE ? 1.6f : 1.0f); // la maza parte mejor
        if (gems_hit_rock(ga, props, p, rock_dmg, w.reach, log, len)) return;
        if (fg_poke_nest(ga, p->pos, w.reach)) snprintf(log, len, "%s", T("¡Golpeaste el nido! Ahí vienen..."));
        else fg_fish(ga, t, p->pos, p->yaw, w.reach, w.spear, log, len);
        return;
    }
    // A pie, los dos a la vez: su golpe iba a caer sobre el jugador y el del jugador sale; los aceros chocan.
    if (!riding && !e->mounted && e->target == 0 && melee_clash(m, weapon[0] != '\0', (MeleeMove)(e->windup_move - 1), e->armed, e->windup)) {
        int win = steel_clash(e, m, p->pos, p->draw_lift);
        cb->attack_cd = fmaxf(cb->attack_cd, CLASH_RECOIL), cb->combo_timer = 0.0f; // el rebote: se pierde el combo
        if (win < 0) cb->stagger = fmaxf(cb->stagger, CLASH_STAGGER);
        char who[48];
        lower_name(T(edef(e)->name), who, sizeof(who));
        if (win > 0) snprintf(log, len, T("¡Los aceros chocan! Tu golpe pesado se impone: el %s se tambalea."), who);
        else if (win < 0) snprintf(log, len, T("¡Los aceros chocan! El golpe pesado del %s se impone: te tambaleas."), who);
        else snprintf(log, len, T("¡Los aceros chocan! Tu golpe y el del %s se encuentran: ninguno pasa."), who);
        return;
    }
    // Su parada (v0.23.0): el enemigo armado que lo ve venir para el golpe de arma; muy buena, te hace soltar la tuya.
    if (!riding && !e->mounted && weapon[0]) {
        Fighter guard = fighter_enemy(e, p->pos);
        float q = melee_npc_parry(&guard, m, enemy_parry_skill(e->kind) * PARRY_VS_PLAYER, &cb->rng);
        if (q > 0.0f) {
            char who[48];
            lower_name(T(edef(e)->name), who, sizeof(who));
            e->move = MOVE_DEFLECT + 1, e->move_anim = 0.45f, e->yaw = atan2f(p->pos.x - e->pos.x, p->pos.z - e->pos.z);
            au_play(SND_PARRY, &e->pos, 1.0f);
            fxg_strike(p->pos, e->pos, 0.0f, true, false); // las chispas del acero
            cb->combo_timer = 0.0f;
            if (q >= PARRY_DISARMS_PLAYER && player_drop_weapon(ga, props, p->pos)) {
                cb->stagger = fmaxf(cb->stagger, STAGGER_SECONDS);
                snprintf(log, len, T("¡El %s para tu golpe y te hace soltar el arma! (F para recogerla)"), who);
            } else {
                cb->stagger = fmaxf(cb->stagger, 0.6f);
                snprintf(log, len, T("El %s para tu golpe: quedas abierto un momento."), who);
            }
            return;
        }
    }
    Fighter me = fighter_player(cb, p, ga, e->pos), foe = fighter_enemy(e, p->pos);
    me.strength *= player_attack_scale(cb) * hand;
    if (m == MOVE_GRAPPLE) me.strength *= 1.0f + ig_stat(ga, STAT_GRAPPLE_POWER); // amuletos del tigre y del oso
    me.strength *= momentum * (1.0f + ig_stat(ga, STAT_MELEE)) * (1.0f - 0.35f * wg_clumsy(ga)); // tatuajes, joyas, el aullido; borracho, menos
    MeleeResult r = melee_resolve(m, &me, &foe, weapon, step, &cb->rng);
    melee_sound(&r, m, weapon, e->pos);
    // La lanza al galope: el que la recibe (sin pararla) suele caer.
    if (riding && w.spear && cb->pl_speed > GALLOP_SPEED && r.landed && !r.blocked && rng_float(&cb->rng) < 0.6f)
        r.knocked_down = true;
    if (r.attacker_staggered) cb->stagger = STAGGER_SECONDS;
    hit_enemy(cb, e, m, &r, props, 0, log, len);
    // Al galope, el hacha o la espada se traban en el golpe y se pierde el ritmo; el sable corta limpio.
    if (riding && strike && r.landed && !r.blocked && e->state != EN_DEAD && rng_float(&cb->rng) < weapon_snag_chance(weapon, cb->pl_speed)) {
        const InvItem *it = inventory_find(ga->inv, weapon);
        char what[48];
        cb->attack_cd += SNAG_SECONDS;
        snprintf(log, len, T("Tu %s se traba en el golpe: pierdes el ritmo (el sable corta limpio)."),
                 lower_name(it ? T(it->name) : T("Arma"), what, sizeof(what)));
    }
    // Lo mal templado (src/sim/forge.h) a veces se quiebra en el golpe, y mas si se lo paran: se pierde.
    if (strike && r.landed && rng_float(&cb->rng) < weapon_break_chance(weapon, r.blocked)) {
        char id[INV_ID_LEN], what[48];
        snprintf(id, sizeof(id), "%s", weapon); // weapon apunta a la mano: se copia antes de vaciarla
        const InvItem *it = inventory_find(ga->inv, id);
        if (ig_use(ga, props, inv_p(p), id, 1) < 1 && bag_take(&ga->armory, id, 1, NULL) < 1) stock_take(ga_stock(ga), id, 1);
        if (!strcmp(ga->hands.right.id, id)) hands_clear(&ga->hands, HAND_RIGHT);
        else if (!strcmp(ga->hands.left.id, id)) hands_clear(&ga->hands, HAND_LEFT);
        snprintf(log, len, T("¡Tu %s se quiebra en el golpe! El temple había salido mal."), lower_name(it ? T(it->name) : T("Arma"), what, sizeof(what)));
    }
}

// Quien recibe el golpe de un enemigo: el jugador (target 0) o un integrante de la escolta.
// false si ya no esta (o ya no pelea).
static bool enemy_foe(Combat *cb, Enemy *e, Player *p, GameActions *ga, Troop *troop, Fighter *foe, Member **m, Npc **n,
                      Vector3 *at) {
    *m = NULL, *n = NULL;
    if (e->target == 0) {
        *foe = fighter_player(cb, p, ga, e->pos);
        *at = p->pos;
        return !cb->player.down;
    }
    *m = troop_find(troop, e->target);
    if (!*m || (*m)->status != STATUS_ACTIVE) return false;
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++)
        if (ga->npcs[i].member_id == (*m)->id) *n = &ga->npcs[i];
    if (!*n) return false;
    *foe = fighter_member(*n, *m, troop, e->pos);
    *at = (*n)->pos;
    return true;
}

// Un enemigo anuncia su golpe: levanta el arma un momento antes de darlo (MELEE_WINDUP). En los
// ultimos PARRY_WINDOW s, el jugador puede pararlo con un parry (I).
static void enemy_windup(Combat *cb, Enemy *e, Player *p, GameActions *ga, Troop *troop, float dist) {
    Fighter me = fighter_enemy(e, p->pos), foe;
    Member *m;
    Npc *n;
    Vector3 at;
    if (!enemy_foe(cb, e, p, ga, troop, &foe, &m, &n, &at)) return;
    if (m) me.facing = facing_to(e->pos, e->yaw, at);
    const char *weapon = enemy_weapon(e);
    MeleeMove mv = ai_choose(&cb->rng, &me, &foe, weapon, e->speed > 3.5f, dist);
    if (e->mounted && mv != MOVE_LIGHT && mv != MOVE_HEAVY) mv = MOVE_HEAVY; // a caballo: solo el arma
    if ((mv == MOVE_SHIELD_BASH && !e->shield) || (mv == MOVE_HOOK && !weapon_can_hook(weapon))) mv = MOVE_HEAVY;
    e->windup_move = (int)mv + 1;
    // El pesado se anuncia mas; las armas cortas, menos; el bruto, todo mas (lento y pesado).
    e->windup = MELEE_WINDUP * (mv == MOVE_HEAVY ? 1.4f : weapon_is_short(weapon) ? 0.85f : 1.0f) *
                (e->kind == ENEMY_BRUTE ? BRUTE_WINDUP : 1.0f);
}

// El golpe anunciado cae sobre quien sea ahora su objetivo, si sigue a tiro.
static void enemy_strike(Combat *cb, Enemy *e, Player *p, GameActions *ga, Troop *troop, Props *props, char *log, size_t len) {
    const EnemyDef *def = edef(e);
    MeleeMove mv = (MeleeMove)(e->windup_move - 1);
    e->windup_move = 0;
    Fighter me = fighter_enemy(e, p->pos), foe;
    Member *m;
    Npc *n;
    Vector3 at;
    if (!enemy_foe(cb, e, p, ga, troop, &foe, &m, &n, &at)) return;
    if (m) me.facing = facing_to(e->pos, e->yaw, at);
    if (dist2(e->pos, at) > def->reach + 0.5f) { // se aparto a tiempo: el golpe da al aire
        e->cooldown = def->cooldown * 0.6f;
        e->attack_anim = 0.45f;
        return;
    }
    // La parada de uno de la tribu (v0.23.0): armado, lo ve venir y para el golpe (nunca el de un bruto ni el de un jinete);
    // muy buena, el enemigo suelta el arma. Con escudo, a veces lo levanta y el golpe da en el.
    if (m && n && e->kind != ENEMY_BRUTE && !e->mounted) {
        SquadArms arms = squad_arms(m->role, m->champion >= 0, m->id);
        float q = melee_npc_parry(&foe, mv, arms.parry, &cb->rng);
        if (q > 0.0f) {
            MeleeResult pr = { .landed = true, .blocked = true, .staggered = true, .wound = WOUND_BRUISE,
                               .disarmed = q >= NPC_PARRY_DISARM && e->armed };
            n->move = MOVE_DEFLECT + 1, n->move_anim = 0.45f;
            au_play(SND_PARRY, &at, 0.8f);
            e->cooldown = def->cooldown, e->attack_anim = 0.45f, e->move = (int)mv + 1, e->move_anim = 0.45f;
            hit_enemy(cb, e, MOVE_DEFLECT, &pr, props, m->id, NULL, 0);
            if (pr.disarmed && dist2(at, p->pos) < 25.0f) {
                char who[48];
                snprintf(log, len, T("%s para el golpe del %s y le hace soltar el arma."), m->name, lower_name(T(def->name), who, sizeof(who)));
            }
            return;
        }
        if (foe.shield && !foe.staggered && !foe.down && rng_float(&cb->rng) < 0.4f) foe.blocking = true; // levanta el escudo
    }
    const char *weapon = enemy_weapon(e);
    if (mv == MOVE_LIGHT) e->combo = e->combo % 3 + 1;
    me.strength *= health_attack_scale(&e->h) * (e->mounted ? weapon_mounted_scale(weapon, e->speed) : 1.0f);
    MeleeResult r = melee_resolve(mv, &me, &foe, weapon, mv == MOVE_LIGHT ? e->combo : 1, &cb->rng);
    melee_sound(&r, mv, weapon, at);
    if (!m && r.landed && !r.blocked && r.damage >= 8.0f) au_play(SND_QUEJIDO, NULL, 1.0f);
    // Montado: a veces el golpe se lo lleva el caballo.
    if (!m && ga->mounted >= 0 && r.damage > 0.5f && !r.blocked && rng_float(&cb->rng) < 0.35f) {
        fg_hurt(ga, ga->mounted, r.damage, r.wound, PART_RANDOM, -1, NULL, 0);
        char who[48];
        snprintf(log, len, T("El golpe del %s alcanza a tu montura."), lower_name(T(def->name), who, sizeof(who)));
        e->cooldown = def->cooldown;
        e->attack_anim = 0.45f;
        return;
    }
    WeaponStats w = weapon_stats(weapon);
    e->cooldown = mv == MOVE_LIGHT ? fmaxf(def->cooldown * 0.8f, melee_combo_cooldown(weapon, def->cooldown, e->combo))
                  : mv == MOVE_HEAVY ? def->cooldown * 1.6f
                                     : move_def(mv)->recovery + 0.4f;
    (void)w;
    e->attack_anim = 0.45f;
    e->move = (int)mv + 1;
    e->move_anim = 0.45f;
    if (r.attacker_staggered) e->stagger = STAGGER_SECONDS;
    if (r.landed) fxg_strike(e->pos, at, m ? 0.0f : p->draw_lift, r.blocked, !r.blocked && r.damage > 0.5f); // la sangre o las chispas
    if (m) hit_member(cb, ga, troop, m, &r, log, len);
    else hit_player(cb, ga, props, p->pos, mv, &r, T(def->name), log, len);
    (void)props;
}

// El enemigo cuyo golpe esta por caer sobre el jugador (el que menos le falta), o NULL.
static Enemy *incoming(Combat *cb, const Player *p) {
    Enemy *best = NULL;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *e = &cb->enemies[i];
        if (!standing(e) || e->target != 0 || e->windup <= 0.0f) continue;
        if (dist2(e->pos, p->pos) > edef(e)->reach + 0.6f) continue;
        if (!best || e->windup < best->windup) best = e;
    }
    return best;
}

bool cb_parry_cue(const Combat *cb) {
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        const Enemy *e = &cb->enemies[i];
        if (standing(e) && e->target == 0 && e->kind != ENEMY_BRUTE && melee_parry_in_window(e->windup)) return true; // al bruto, no
    }
    return false;
}

// I: el parry contra el golpe que viene. En la ventana justa le gana al rival segun el arma (o el escudo)
// (src/sim/melee.h: engancha el escudo, hace la llave o desvia); a destiempo, expuesto.
static void player_parry(Combat *cb, Player *p, GameActions *ga, Props *props, char *log, size_t len) {
    Enemy *e = incoming(cb, p);
    cb->parry_cd = 0.8f;
    cb->move = MOVE_PARRY + 1;
    cb->move_anim = 0.45f;
    if (!e || !melee_parry_in_window(e->windup)) {
        cb->exposed = PARRY_EXPOSED;
        snprintf(log, len, "%s", e ? T("Parry a destiempo: ¡quedas expuesto!") : T("Parry al aire: nadie te está golpeando. Quedas expuesto."));
        return;
    }
    if (e->kind == ENEMY_BRUTE) { // al bruto no le hace nada la parada (v0.23.0): su golpe sigue, como a destiempo
        cb->exposed = PARRY_EXPOSED;
        snprintf(log, len, "%s", T("¡El bruto no se detiene: tu parada no le hace nada! Quedas expuesto."));
        return;
    }
    float quality = melee_parry_quality(e->windup); // cuanto mas cerca del golpe, mejor: perfecta, lo desarma
    p->yaw = atan2f(e->pos.x - p->pos.x, e->pos.z - p->pos.z);
    ParryKind k = hands_parry_kind(&ga->hands); // con el arma, el del arma; solo el escudo, el del escudo
    Fighter me = fighter_player(cb, p, ga, e->pos), foe = fighter_enemy(e, p->pos);
    me.strength *= player_attack_scale(cb) * (1.0f + ig_stat(ga, STAT_GRAPPLE_POWER));
    MeleeResult r = melee_parry(k, &me, &foe, &cb->rng);
    melee_parry_perfect(&r, &foe, quality);
    au_play(k == PARRY_GRAPPLE ? SND_PUNO : SND_PARRY, &e->pos, 1.0f);
    // El golpe del rival no llega a caer.
    e->windup = 0.0f, e->windup_move = 0;
    e->cooldown = edef(e)->cooldown;
    MeleeMove mv = k == PARRY_HOOK ? MOVE_HOOK : k == PARRY_GRAPPLE ? MOVE_GRAPPLE : k == PARRY_SHIELD ? MOVE_SHIELD_BASH : MOVE_DEFLECT;
    cb->move = (int)mv + 1;
    cb->attack_cd = 0.0f; // la contra: el rival queda abierto
    if (r.attacker_staggered) cb->stagger = STAGGER_SECONDS;
    hit_enemy(cb, e, mv, &r, props, 0, log, len);
    char who[48];
    lower_name(T(edef(e)->name), who, sizeof(who));
    if (r.landed && e->state != EN_DEAD && r.disarmed && quality >= PARRY_PERFECT && mv != MOVE_GRAPPLE)
        snprintf(log, len, T("¡Parada perfecta! El %s suelta el arma."), who);
    else if (r.landed && e->state != EN_DEAD && !r.disarmed && !r.shield_dropped && mv != MOVE_DEFLECT)
        snprintf(log, len, T("¡Parry! El %s queda abierto."), who);
}

// Cuanto pasa de un ataque la guardia del jugador (1: todo). Con escudo, de frente, casi nada; con
// el arma, la mitad; contra flechas el arma no sirve. Lo que para cansa segun la fuerza que traia (force: su daño;
// src/sim/melee.h, melee_guard_cost): un zarpazo de oso o una lanza, mas que una flecha.
static float player_guard(Combat *cb, const Player *p, const GameActions *ga, Vector3 from, bool projectile, float force) {
    if (!cb->blocking) return 1.0f;
    float facing = facing_to(p->pos, p->yaw, from);
    if (player_has_shield(ga)) {
        if (rng_float(&cb->rng) >= combat_block_chance(true, facing)) return 1.0f;
        player_stamina_spend(melee_guard_cost(force, false, true));
        return projectile ? 0.1f : 0.15f;
    }
    if (projectile || facing <= 0.35f) return 1.0f;
    player_stamina_spend(melee_guard_cost(force, false, false));
    return 0.5f;
}

void cb_beast_strike(Combat *cb, Player *p, GameActions *ga, Troop *troop, int kind, int id, Vector3 from, float dmg,
                     WoundKind wound, float venom, const char *who, char *log, size_t len, bool grapple) {
    char name[48];
    lower_name(who, name, sizeof(name));
    if (kind == 0) { // el jugador: el escudo y la armadura cuentan
        if (cb->player.down) return;
        bool blocked = false;
        if (grapple) { // agarrado: mantener K (cb->blocking) reduce cada mordisco; no hace falta encarar al animal
            blocked = cb->blocking;
            dmg = animal_grapple_damage(dmg, blocked);
        } else {
            float guard = player_guard(cb, p, ga, from, false, dmg);
            blocked = guard < 1.0f;
            dmg *= guard;
        }
        float absorbed = 0.0f;
        bool broke = false;
        int wi = combat_apply_hit(&cb->player, &cb->armor, &cb->rng, dmg, wound, PART_RANDOM, false, &absorbed, &broke);
        fxg_strike(from, p->pos, p->draw_lift, false, !blocked && wi >= 0); // la mordedura que pasa sangra
        // El veneno entra si la mordedura paso la armadura.
        if (!blocked && wi >= 0) health_poison(&cb->player, venom);
        cb->hit_anim = 0.3f;
        char d[128];
        if (grapple && blocked) snprintf(log, len, T("Paras el agarre del %s: el mordisco hace menos daño."), name);
        else if (grapple && wi >= 0 && venom > 0.0f) snprintf(log, len, T("¡Un %s te muerde agarrado: veneno! Véndate con hierbas (B)."), name);
        else if (grapple) describe_hit(&cb->player, wi, absorbed, broke, d, sizeof(d)), snprintf(log, len, T("Un %s te muerde agarrado: %s."), name, d);
        else if (blocked && player_has_shield(ga)) snprintf(log, len, T("Paras el ataque del %s con el escudo."), name);
        else if (blocked) snprintf(log, len, T("Paras con el arma el ataque del %s: aguanta la mitad."), name);
        else if (wi >= 0 && venom > 0.0f) snprintf(log, len, T("¡Te muerde un %s: veneno! Véndate con hierbas (B)."), name);
        else describe_hit(&cb->player, wi, absorbed, broke, d, sizeof(d)), snprintf(log, len, T("Te ataca un %s: %s."), name, d);
        return;
    }
    if (kind == 1) {
        Member *m = troop_find(troop, id);
        if (!m || m->status != STATUS_ACTIVE || m->health.down) return;
        bool wounded = combat_apply_hit(&m->health, &m->armor, &cb->rng, dmg, wound, PART_RANDOM, false, NULL, NULL) >= 0;
        if (wounded) health_poison(&m->health, venom);
        for (int i = 0; i < troop->count && i < TROOP_MAX; i++)
            if (ga->npcs[i].member_id == m->id) ga->npcs[i].hurt_anim = 0.3f, fxg_strike(from, ga->npcs[i].pos, 0.0f, false, wounded);
        if (m->health.down) snprintf(log, len, T("¡Un %s derriba a %s! Acércate y pulsa B."), name, m->name);
        return;
    }
    if (id < 0 || id >= CB_MAX_ENEMIES || !cb->enemies[id].used || cb->enemies[id].state == EN_DEAD) return;
    Enemy *e = &cb->enemies[id];
    fxg_strike(from, e->pos, drawn_lift(cb, e), false, combat_apply_hit(&e->h, &e->armor, &cb->rng, dmg, wound, PART_RANDOM, false, NULL, NULL) >= 0);
    e->hit_anim = 0.3f;
    e->shown = 6.0f;
    EnemyState before = e->state;
    enemy_down_check(cb, e);
    if (e->state != before && (e->state == EN_DEAD || e->state == EN_DOWN) && dist2(e->pos, p->pos) < 40.0f) {
        char en[48];
        snprintf(log, len, e->state == EN_DEAD ? T("Un %s mata a un %s.") : T("Un %s tumba a un %s."), name,
                 lower_name(T(edef(e)->name), en, sizeof(en)));
    }
}

// ------------------------------------------------------------------- disparos
static Shot *new_shot(Combat *cb) {
    for (int i = 0; i < CB_MAX_SHOTS; i++)
        if (!cb->shots[i].p.alive) return &cb->shots[i];
    return NULL;
}

static Shot *fire(Combat *cb, const RangedDef *rd, Vector3 from, float yaw, float pitch, float charge, int owner, bool burning,
                  float steady) {
    Shot *s = new_shot(cb);
    if (!s) return NULL;
    float spread = rd->spread * (1.5f - 0.5f * charge) * steady; // poco tenso, menos preciso
    yaw += (rng_float(&cb->rng) - 0.5f) * 2.0f * spread;
    pitch += (rng_float(&cb->rng) - 0.5f) * 2.0f * spread;
    memset(s, 0, sizeof(*s));
    projectile_launch(&s->p, rd->projectile, to_v3(from), yaw, pitch, ranged_muzzle_speed(rd, charge));
    au_play(rd->projectile == PROJ_ARROW || rd->projectile == PROJ_BOLT ? SND_ARCO : SND_TAJO, &from, 0.9f);
    s->owner = owner;
    s->burning = burning;
    return s;
}

// L: encender la flecha en un fuego cercano.
static void light_arrow(Combat *cb, const GameActions *ga, const RangedDef *rd, char *log, size_t len) {
    if (rd->projectile != PROJ_ARROW && rd->projectile != PROJ_BOLT) {
        snprintf(log, len, "%s", T("Solo las flechas y los virotes se encienden."));
    } else if (cb->arrow_lit) {
        snprintf(log, len, "%s", T("La flecha ya arde: ¡dispara!"));
    } else if (ga->raining) {
        snprintf(log, len, "%s", T("Con esta lluvia la flecha no prende."));
    } else if (!ga->fire_near) {
        snprintf(log, len, "%s", T("Acércate a un fuego (fogata, hoguera o algo que arda) para encender la flecha."));
    } else {
        cb->arrow_lit = true;
        cb->arrow_lit_timer = ARROW_LIT_SECONDS;
        snprintf(log, len, "%s", T("Flecha encendida: dispara antes de que se apague."));
    }
}

static Vector3 aim_origin(Vector3 pos, float yaw) {
    return (Vector3){ pos.x + sinf(yaw) * 0.35f, pos.y + EYE_HEIGHT, pos.z + cosf(yaw) * 0.35f };
}

static float aim_pitch_from_camera(float cam_pitch) { return Clamp((0.38f - cam_pitch) * 1.6f + 0.05f, -0.3f, 0.9f); }

static int ranged_anim(const RangedDef *rd) {
    if (!rd) return 0;
    if (rd->projectile == PROJ_BOLT) return 2;
    if (rd->projectile == PROJ_BALL) return 3;
    return 1;
}

// Poses para saber donde impacta un proyectil (las mismas que se dibujan).
// La pose de un movimiento cuerpo a cuerpo (patada, agarre, escudo) sobre los parametros.
static void pose_move(BodyPoseParams *pp, int move, float anim, bool guard) {
    float k = anim > 0.0f ? fminf(1.0f, anim / 0.45f) : 0.0f;
    if (move == MOVE_KICK + 1 || move == MOVE_RUN_KICK + 1) pp->kick = k, pp->attack = 0.0f;
    if (move == MOVE_GRAPPLE + 1) pp->grab = k, pp->attack = 0.0f;
    if (move == MOVE_SHIELD_BASH + 1 || move == MOVE_SHIELD_CHARGE + 1) pp->guard = 1.0f, pp->attack = 0.0f;
    if (move == MOVE_PARRY + 1 || move == MOVE_DEFLECT + 1 || move == MOVE_HOOK + 1) pp->parry = k, pp->attack = 0.0f;
    if (move == MOVE_BACKSTAB + 1) pp->hold = k, pp->attack = k; // tapa la boca y apuñala
    if (move == MOVE_FINISH + 1) pp->crouch = fmaxf(pp->crouch, 0.6f * k), pp->attack = k; // rodilla en tierra
    if (guard) pp->guard = fmaxf(pp->guard, 0.8f);
}

static void pose_player(BodyPose *b, const Combat *cb, const Player *p, float time) {
    BodyPoseParams pp = { .walk_phase = time * 9.0f, .walk = p->moving ? 1.0f : 0.0f, .attack = cb->attack_anim / 0.4f,
                          .aiming = cb->aiming, .down = cb->player.down || cb->knock > 0.0f, .scale = 1.0f,
                          .crouch = p->crouching ? 1.0f : p->sneaking ? 0.3f : 0.0f, .hold = cb->hostage ? 1.0f : 0.0f };
    pose_move(&pp, cb->move, cb->move_anim, cb->blocking || cb->charge_timer > 0.0f);
    body_pose(b, &pp);
}

static void pose_enemy(BodyPose *b, const Enemy *e, float time, int i) {
    if (e->kind == ENEMY_BEAST) { // la fiera de la guarida: el cuerpo de su especie (src/sim/animals.h)
        Animal a;
        memset(&a, 0, sizeof(a));
        a.used = true, a.species = (Species)e->species, a.state = e->state == EN_DEAD ? ANIMAL_DEAD : ANIMAL_WILD;
        animal_body(&a, b);
        return;
    }
    // Anunciando el golpe, el brazo sube; al darlo, baja.
    float attack = e->windup > 0.0f ? fmaxf(0.0f, 1.0f - e->windup / MELEE_WINDUP) : e->attack_anim / 0.45f;
    BodyPoseParams pp = { .walk_phase = time * 9.0f + (float)i, .walk = e->speed > 0.2f && !e->mounted ? 1.0f : 0.0f,
                          .attack = attack, .aiming = edef(e)->ranged && e->target >= 0 && e->speed < 0.2f,
                          .down = e->state == EN_DEAD || e->state == EN_DOWN || e->knock > 0.0f, .scale = 1.0f,
                          .held = e->state == EN_HOSTAGE ? 1.0f : 0.0f };
    if (e->state == EN_ICE) pp.attack = 0.5f + 0.5f * sinf(time * 6.0f + (float)i); // en el agua helada: manotea
    pose_move(&pp, e->move, e->move_anim, e->blocking);
    body_pose(b, &pp);
}

// Un escudo en el antebrazo izquierdo (dibujado sin modelo).
static void draw_shield_on(const BodyPose *b, Vector3 pos, float yaw, Color c) {
    V3 w = body_to_world(b->seg[PART_FOREARM_L].b, to_v3(pos), yaw);
    V3 e = body_to_world(b->seg[PART_FOREARM_L].a, to_v3(pos), yaw);
    Vector3 mid = Vector3Lerp(to_vec(e), to_vec(w), 0.6f);
    rlPushMatrix();
    rlTranslatef(mid.x, mid.y, mid.z);
    rlRotatef(yaw * RAD2DEG, 0, 1, 0);
    DrawCube((Vector3){ 0.08f, 0, 0.1f }, 0.06f, 0.55f, 0.5f, c);
    DrawCubeWires((Vector3){ 0.08f, 0, 0.1f }, 0.06f, 0.55f, 0.5f, (Color){ 60, 50, 40, 255 });
    rlPopMatrix();
}

static void pose_member(BodyPose *b, const Npc *n, const Member *m, const Troop *troop, float time, int i) {
    const Champion *c = m->champion >= 0 ? &troop->champions[m->champion] : NULL;
    BodyPoseParams pp = { .walk_phase = time * 9.0f + (float)i, .walk = n->moving ? 1.0f : 0.0f,
                          .attack = n->fight_anim / 0.4f, .down = m->health.down, .scale = c ? c->stats.size : 1.0f };
    body_pose(b, &pp);
}

static void shot_hits_player(Combat *cb, Shot *s, int part, Player *p, const GameActions *ga, char *log, size_t len) {
    const ProjectileDef *pd = projectile_def(s->p.kind);
    float dmg = projectile_damage(&s->p);
    dmg *= player_guard(cb, p, ga, to_vec(s->p.pos), true, dmg); // el escudo la frena (y el brazo lo siente)
    float absorbed = 0.0f;
    bool broke = false;
    int wi = combat_apply_hit(&cb->player, &cb->armor, &cb->rng, dmg, pd->wound, part, true, &absorbed, &broke);
    cb->hit_anim = 0.3f;
    if (wi >= 0) fxg_blood(to_vec(s->p.pos), (Vector3){ s->p.vel.x, 0.0f, s->p.vel.z }, p->pos.y); // donde entro
    if (hostage_jolted(dmg, false, false, player_ring(ga))) g_jolt = true; // un flechazo fuerte suelta al rehen
    char d[128], what[32];
    describe_hit(&cb->player, wi, absorbed, broke, d, sizeof(d));
    if (s->p.kind == PROJ_BOLT) snprintf(log, len, T("¡Un virote te alcanza! %s."), d); // el unico masculino
    else snprintf(log, len, T("¡Una %s te alcanza! %s."), lower_name(T(pd->name), what, sizeof(what)), d);
}

// La lanza arrojada, al terminar su vuelo: queda en el suelo, derecha donde cayo (F la recoge); en el agua honda se
// hunde. true si se hundio.
static bool drop_javelin(Shot *s, Props *props, const Terrain *t) {
    if (!s->item[0]) return false;
    float x = s->p.pos.x, z = s->p.pos.z;
    if (g_cave) { // adentro, al pie de donde dio (F la recoge)
        LootItem it = { s->item, 1, 1.0f };
        cv_drop_loot((Vector3){ x, s->p.pos.y, z }, &it, 1);
        s->item[0] = '\0';
        return false;
    }
    bool sunk = terrain_deep_water(t, x, z, 0.25f);
    if (props && !sunk) props_add(props, s->item, (Vector3){ x, terrain_height(t, x, z), z }, atan2f(s->p.vel.x, s->p.vel.z));
    s->item[0] = '\0';
    return sunk;
}

// El daño de un disparo: el de su energia; lo que arroja el jugador con el ultimo aliento, mas.
static float shot_damage(const Combat *cb, const Shot *s) {
    return projectile_damage(&s->p) * (s->owner == 0 ? last_breath_damage_scale(&cb->breath) : 1.0f);
}

static void update_shots(Combat *cb, Player *p, GameActions *ga, Troop *troop, Props *props, const Terrain *t, float time,
                         float dt, char *log, size_t len) {
    for (int si = 0; si < CB_MAX_SHOTS; si++) {
        Shot *s = &cb->shots[si];
        if (!s->p.alive) continue;
        s->life += dt;
        if (s->stuck) {
            if (s->life > STUCK_SECONDS) s->p.alive = false;
            if (s->life > 6.0f) s->burning = false; // se consume
            continue;
        }
        if (s->burning && ga->raining && rng_float(&cb->rng) < dt * 3.0f) s->burning = false; // la lluvia la apaga
        V3 a = s->p.pos;
        projectile_step(&s->p, dt);
        V3 d = { s->p.pos.x - a.x, s->p.pos.y - a.y, s->p.pos.z - a.z };
        Vector3 mid = { (a.x + s->p.pos.x) * 0.5f, (a.y + s->p.pos.y) * 0.5f, (a.z + s->p.pos.z) * 0.5f };
        float reach = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z) * 0.5f + 2.5f;
        float best_t = 2.0f;
        int kind = -1, idx = -1, part = -1; // kind: 0 jugador, 1 integrante, 2 enemigo, 3 animal
        // Jugador (de rodillas o cayendo muerto, ya no: nadie lo remata).
        if (s->owner != 0 && !cb->player.down && dist2(mid, p->pos) < reach) {
            BodyPose b;
            pose_player(&b, cb, p, time);
            float tt;
            int hp = body_raycast(&b, body_to_local(a, to_v3(p->pos), p->yaw), body_dir_to_local(d, p->yaw), 1.0f, &tt);
            if (hp >= 0 && tt < best_t) best_t = tt, kind = 0, part = hp;
        }
        // Integrantes de la tribu (tambien pueden recibir flechas propias). Adentro de una cueva no estan: se quedaron afuera.
        for (int k = 0; k < troop->count && k < TROOP_MAX && !g_cave; k++) {
            const Npc *n = &ga->npcs[k];
            const Member *m = &troop->members[k];
            if (m->status != STATUS_ACTIVE || n->member_id != m->id || s->owner == m->id || ga_away(ga, m) || dist2(mid, n->pos) > reach) continue;
            BodyPose b;
            pose_member(&b, n, m, troop, time, k);
            float tt;
            int hp = body_raycast(&b, body_to_local(a, to_v3(n->pos), n->yaw), body_dir_to_local(d, n->yaw), 1.0f, &tt);
            if (hp >= 0 && tt < best_t) best_t = tt, kind = 1, idx = k, part = hp;
        }
        // Enemigos (personas y fieras).
        for (int i = 0; i < CB_MAX_ENEMIES; i++) {
            const Enemy *e = &cb->enemies[i];
            if (!e->used || e->state == EN_DEAD || s->owner == -(1 + i) || dist2(mid, e->pos) > reach) continue;
            float tt;
            BodyPose b;
            pose_enemy(&b, e, time, i);
            V3 base = to_v3(e->pos);
            base.y += enemy_lift(e);
            int hp = body_raycast(&b, body_to_local(a, base, e->yaw), body_dir_to_local(d, e->yaw), 1.0f, &tt);
            if (hp >= 0 && tt < best_t) best_t = tt, kind = 2, idx = i, part = hp;
        }
        // Animales (adentro de una cueva, ninguno).
        if (!g_cave) {
            float tt;
            int ap = -1, ai = fg_raycast(ga, t, a, d, &tt, &ap);
            if (ai >= 0 && tt < best_t) best_t = tt, kind = 3, idx = ai, part = ap;
        }
        if (kind >= 0) {
            // Retrocede hasta el punto del impacto para el daño (la energia de ese instante).
            s->p.alive = false;
            Vector3 hit_at = to_vec(s->p.pos);
            au_play(SND_FLECHA, &hit_at, 1.0f); // se clava en un cuerpo (o en el pavés)
            const ProjectileDef *pd = projectile_def(s->p.kind);
            float dmg = shot_damage(cb, s);
            drop_javelin(s, props, t); // la lanza, despues del golpe, cae ahi
            if (kind == 2 && pavise_blocks(cb, &cb->enemies[idx], d)) { // se clava en el pavés
                Enemy *e = &cb->enemies[idx];
                if (e->target < 0 && s->owner == 0) e->target = 0;
                if (s->owner == 0) {
                    char who[48], what[32];
                    lower_name(T(edef(e)->name), who, sizeof(who));
                    if (s->p.kind == PROJ_BOLT) snprintf(log, len, T("El virote se clava en el pavés del %s."), who);
                    else snprintf(log, len, T("La %s se clava en el pavés del %s."), lower_name(T(pd->name), what, sizeof(what)), who);
                }
                continue;
            }
            if (s->burning) { // la flecha encendida tambien quema
                if (kind == 0) health_hit(&cb->player, &cb->rng, FIRE_ARROW_BURN, WOUND_BURN, part);
                else if (kind == 1) health_hit(&troop->members[idx].health, &cb->rng, FIRE_ARROW_BURN, WOUND_BURN, part);
                else if (kind == 2) health_hit(&cb->enemies[idx].h, &cb->rng, FIRE_ARROW_BURN, WOUND_BURN, part);
                else fg_hurt(ga, idx, FIRE_ARROW_BURN, WOUND_BURN, part, -1, NULL, 0);
            }
            if (kind == 0) {
                shot_hits_player(cb, s, part, p, ga, log, len);
            } else if (kind == 1) {
                Member *m = &troop->members[idx];
                if (combat_apply_hit(&m->health, &m->armor, &cb->rng, dmg, pd->wound, part, true, NULL, NULL) >= 0) // si hiere, sangra donde entra
                    fxg_blood(hit_at, (Vector3){ d.x, 0.0f, d.z }, ga->npcs[idx].pos.y);
                ga->npcs[idx].hurt_anim = 0.3f;
                char what[32];
                if (s->p.kind == PROJ_BOLT) snprintf(log, len, T("Un virote alcanza a %s en %s."), m->name, part_name((BodyPart)part, false));
                else
                    snprintf(log, len, T("Una %s alcanza a %s en %s."), lower_name(T(pd->name), what, sizeof(what)), m->name,
                             part_name((BodyPart)part, false));
            } else if (kind == 3) {
                int owner = s->owner > 0 ? s->owner : s->owner == 0 ? 0 : -1;
                fg_hurt(ga, idx, dmg, pd->wound, part, owner, s->owner == 0 ? log : NULL, len);
            } else {
                Enemy *e = &cb->enemies[idx];
                float absorbed = 0.0f;
                bool broke = false;
                int wi = combat_apply_hit(&e->h, &e->armor, &cb->rng, dmg, pd->wound, part, true, &absorbed, &broke);
                if (wi >= 0) fxg_blood(hit_at, (Vector3){ d.x, 0.0f, d.z }, e->pos.y); // si hiere, sangra donde entra
                e->hit_anim = 0.3f;
                e->shown = 6.0f;
                if (s->owner == 0 && e->target < 0) e->target = 0;
                bool was_down = e->state == EN_DOWN;
                enemy_down_check(cb, e);
                if (s->owner == 0) {
                    char dsc[128], who[48];
                    lower_name(T(edef(e)->name), who, sizeof(who));
                    if (was_down && e->state == EN_DEAD) { // rematar de un flechazo tambien es rematar
                        if (!g_cave) troop_finish_downed(troop); // adentro de una cueva la tribu no lo ve
                        snprintf(log, len, s->p.kind == PROJ_JAVELIN ? T("Rematas al %s de un lanzazo. Deja botín (F).")
                                                                     : T("Rematas al %s de un flechazo. Deja botín (F)."), who);
                    } else if (e->state == EN_DEAD) snprintf(log, len, T("¡Diana! Matas al %s (%s)."), who, part_name((BodyPart)part, e->h.beast));
                    else if (e->state == EN_DOWN && !was_down) snprintf(log, len, T("¡Diana! El %s cae abatido (%s)."), who, part_name((BodyPart)part, e->h.beast));
                    else describe_hit(&e->h, wi, absorbed, broke, dsc, sizeof(dsc)), snprintf(log, len, T("Le das al %s: %s."), who, dsc);
                    if (s->parthian) { // al galope y de espaldas al blanco
                        char said[200];
                        snprintf(said, sizeof(said), "%s", log);
                        snprintf(log, len, T("¡Disparo parto! %s"), said);
                    }
                }
            }
            continue;
        }
        // Adentro de una cueva, la roca: contra la pared, la boveda o el techo de un pasillo se clava a ras, donde estaba; si
        // no, en el suelo de la cueva. Ni muralla ni agua.
        if (g_cave) {
            float fy = 0.0f;
            int where = -1;
            bool floor = cave_floor(g_cave, s->p.pos.x, s->p.pos.z, &fy, &where);
            bool rock = !floor || s->p.pos.y >= cave_rock_above(g_cave, s->p.pos.x, s->p.pos.z, where, fy);
            if (rock || s->p.pos.y <= fy) {
                float l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
                s->dir = l > 1e-4f ? (V3){ d.x / l, d.y / l, d.z / l } : (V3){ 0, -1, 0 };
                if (rock) s->p.pos = a;
                else s->p.pos.y = fy;
                Vector3 at = to_vec(s->p.pos);
                au_play(SND_FLECHA, &at, 0.6f);
                s->stuck = true;
                s->life = 0.0f;
                if (s->item[0]) s->p.alive = false, drop_javelin(s, props, t); // la lanza cae al pie (F la recoge)
            } else if (s->life > SHOT_LIFE) {
                s->p.alive = false;
                drop_javelin(s, props, t);
            }
            continue;
        }
        // La muralla de una capital (o una puerta cerrada): se clava en ella; encendida, prende la puerta
        // (src/game/city_game.c).
        Vector3 wall_at;
        if (ct_shot_wall(ga, t, to_vec(a), to_vec(s->p.pos), s->burning, &wall_at)) {
            float l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
            s->dir = l > 1e-4f ? (V3){ d.x / l, d.y / l, d.z / l } : (V3){ 0, -1, 0 };
            s->p.pos = to_v3(wall_at);
            au_play(SND_FLECHA, &wall_at, 0.7f);
            s->stuck = true;
            s->life = 0.0f;
            if (s->item[0]) s->p.alive = false, drop_javelin(s, props, t); // la lanza rebota en el muro y cae al pie
            continue;
        }
        // Suelo: se clava (o se hunde en el agua).
        float ground = terrain_body_y(t, s->p.pos.x, s->p.pos.z, s->p.pos.y); // (el tablero de un puente, si cae ahi)
        if (s->p.pos.y <= ground) {
            float l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
            s->dir = l > 1e-4f ? (V3){ d.x / l, d.y / l, d.z / l } : (V3){ 0, -1, 0 };
            s->p.pos.y = ground;
            s->stuck = true;
            s->life = 0.0f;
            if (s->burning && ga->ignite_n < 8) ga->ignite_at[ga->ignite_n++] = to_vec(s->p.pos); // prende donde cae
            Vector3 fell = to_vec(s->p.pos);
            bool wet = terrain_deep_water(t, s->p.pos.x, s->p.pos.z, 0.25f);
            au_play(wet ? SND_CHAPOTEO : SND_FLECHA, &fell, wet ? 0.6f : 0.45f);
            if (s->item[0]) { // la lanza se clava (queda en el suelo: F) o se hunde (quiza atraviese un pez)
                bool javelin = s->owner == 0;
                s->p.alive = false;
                bool fish = wet && javelin && fg_shot_water(ga, t, to_vec(s->p.pos), true, log, len);
                drop_javelin(s, props, t);
                if (javelin && !fish) // el mensaje de ahora (log sigue mostrando el ultimo: «Arrojas la lanza»)
                    snprintf(log, len, "%s", wet ? T("La lanza se hunde en el agua.") : T("La lanza se clava en el suelo: F para recogerla."));
            } else if (wet) {
                s->p.alive = false; // al agua (quiza atraviese un pez)
                if (s->owner == 0) fg_shot_water(ga, t, to_vec(s->p.pos), false, log, len);
            }
        } else if (s->life > SHOT_LIFE) {
            s->p.alive = false;
            drop_javelin(s, props, t);
        }
    }
}

// Con objetivo, la mira sola: hacia el y con la caida calculada para la tension de ahora.
static bool aim_at_target(Combat *cb, const GameActions *ga, const Terrain *t, Player *p,
                          const RangedDef *rd, float charge) {
    Vector3 to;
    const Enemy *e = locked(cb);
    const Animal *a = locked_animal(cb, ga);
    if (e) to = (Vector3){ e->pos.x, e->pos.y + (e->mounted ? 2.0f : 1.2f), e->pos.z };
    else if (a) to = (Vector3){ a->x, fg_animal_ground(ga, t, (int)(a - ga->animals)) + species_def(a->species)->size * 0.6f + a->alt, a->z };
    else return false;
    p->yaw = atan2f(to.x - p->pos.x, to.z - p->pos.z);
    float pitch;
    if (!ballistic_solve(rd->projectile, to_v3(aim_origin(p->pos, p->yaw)), to_v3(to), ranged_muzzle_speed(rd, charge), &pitch))
        pitch = 0.75f; // fuera de alcance: lo mas lejos que llega
    cb->aim_pitch = pitch;
    return true;
}

// Arco, honda, ballesta o mosquete: mantener H (o su casilla) tensa y soltar dispara. Con objetivo la
// mira es sola; sin el, apunta donde mira la camara.
static void player_ranged(Combat *cb, Player *p, GameActions *ga, const Props *props, const RangedDef *rd, bool can_act,
                          float cam_yaw, float cam_pitch, float dt, char *log, size_t len) {
    const char *ammo = projectile_def(rd->projectile)->ammo;
    // H (o su casilla) tensa y dispara; el clic cambia de objetivo (mouse_target_clicks).
    bool held = input_action_down(KA_ATTACK) || g_hud_attack_down;
    bool released = input_action_released(KA_ATTACK) || (cb->aiming && !held);
    bool pressed = input_action_pressed(KA_ATTACK) || g_hud_attack_press;
    cb->aim_pitch = aim_pitch_from_camera(cam_pitch);
    if (!can_act) {
        cb->aiming = false;
        cb->draw = 0.0f;
        return;
    }
    int ammo_left = ig_count(ga, props, inv_p(p), ammo); // lo que llevas encima (o tienes a mano)
    cb->ammo_shown = ammo_left;
    if (pressed && ammo_left <= 0) {
        char what[32];
        snprintf(log, len, T("No te quedan %ss a mano (I: inventario)."), lower_name(T(projectile_def(rd->projectile)->name), what, sizeof(what)));
        return;
    }
    bool was_aiming = cb->aiming;
    if (pressed && p->covered) p->covered = false, p->peeking = true; // te asomas para tirar (A4)
    cb->aiming = held && cb->reload <= 0.0f && ammo_left > 0;
    float tension = rd->draw_time > 0.0f ? fminf(1.0f, cb->draw / rd->draw_time) : 1.0f;
    if (cb->aiming) {
        if (!aim_at_target(cb, ga, ga->terrain, p, rd, tension)) p->yaw = cam_yaw; // sin objetivo: hacia donde mira la camara
        cb->draw += dt;
    }
    // Arco y honda: se tensa y se suelta; ballesta y mosquete: disparan al pulsar.
    bool shoot = rd->draw_time > 0.0f ? (released && was_aiming && cb->draw > 0.05f) : (cb->aiming && pressed);
    if (shoot && cb->reload <= 0.0f && ammo_left > 0) {
        float charge = rd->draw_time > 0.0f ? fminf(1.0f, cb->draw / rd->draw_time) : 1.0f;
        aim_at_target(cb, ga, ga->terrain, p, rd, charge);
        ig_use(ga, props, inv_p(p), ammo, 1);
        // Punteria (amuleto del aguila): menos dispersion. A caballo, la carrera la abre, y mas hacia
        // atras (el disparo parto); la monta la corrige y el arco compuesto reflejo no la sufre
        // (src/sim/riding.h). Borracho, torpe.
        bool riding = ga->mounted >= 0;
        float rel = riding ? p->yaw - ga->animals[ga->mounted].yaw : 0.0f; // lo que se aparta del rumbo del caballo
        float steady = riding ? mounted_bow_spread(cb->pl_speed, rel, ig_stat(ga, STAT_RIDING), ig_stat(ga, STAT_ARCHERY), rd->saddle)
                              : 1.0f - 0.6f * fminf(1.0f, ig_stat(ga, STAT_ARCHERY));
        steady *= 1.0f + 1.5f * wg_clumsy(ga);
        Shot *sh = fire(cb, rd, aim_origin(p->pos, p->yaw), p->yaw, cb->aim_pitch, charge, 0, cb->arrow_lit, steady);
        if (sh && riding && shot_is_parthian(cb->pl_speed, rel)) sh->parthian = true;
        cb->arrow_lit = false;
        cb->reload = rd->reload;
        cb->draw = 0.0f;
        cb->aiming = false;
    }
    if (!held) cb->draw = 0.0f;
}

// J con la lanza ligera en la mano (jd: src/sim/ballistics.h, throw_def): mantener la pone en alto, sobre el hombro, y
// prepara el tiro (la mira, como con las flechas: con objetivo, la caida calculada; sin el, la camara); soltar la
// arroja. La mano queda vacia y la lanza cae donde termina su vuelo (F la recoge: drop_javelin). Un toque en la casilla
// J del HUD la prepara y la suelta sola, a plena fuerza.
static float g_throw_anim; // s de la animacion de arrojarla (lanzar_lanza)
static bool g_hud_throw;

static void player_javelin(Combat *cb, Player *p, GameActions *ga, Props *props, const RangedDef *jd, bool can_act,
                           float cam_yaw, float cam_pitch, float dt, char *log, size_t len) {
    if (g_hud_parry && !cb->aiming) g_hud_throw = true;
    bool held = input_action_down(KA_PARRY) || (g_hud_throw && cb->draw < jd->draw_time);
    if (!held) g_hud_throw = false;
    if (!can_act) {
        cb->aiming = g_hud_throw = false;
        cb->draw = 0.0f;
        return;
    }
    cb->aim_pitch = aim_pitch_from_camera(cam_pitch);
    bool was_aiming = cb->aiming;
    if (held && !was_aiming && p->covered) p->covered = false, p->peeking = true; // te asomas para arrojarla (A4)
    cb->aiming = held;
    if (cb->aiming) {
        if (!aim_at_target(cb, ga, ga->terrain, p, jd, fminf(1.0f, cb->draw / jd->draw_time))) p->yaw = cam_yaw;
        cb->draw += dt;
        return;
    }
    if (was_aiming && cb->draw > 0.05f) {
        float charge = fminf(1.0f, cb->draw / jd->draw_time);
        aim_at_target(cb, ga, ga->terrain, p, jd, charge);
        float steady = (ga->mounted >= 0 ? 1.8f : 1.0f) * (1.0f + 1.5f * wg_clumsy(ga)); // a caballo, menos certera
        char id[INV_ID_LEN];
        snprintf(id, sizeof(id), "%s", ga->hands.right.id); // la mano se vacia: se copia antes
        Shot *sh = fire(cb, jd, aim_origin(p->pos, p->yaw), p->yaw, cb->aim_pitch, charge, 0, false, steady);
        if (sh) {
            snprintf(sh->item, sizeof(sh->item), "%s", id);
            if (ig_use(ga, props, inv_p(p), id, 1) < 1 && bag_take(&ga->armory, id, 1, NULL) < 1) stock_take(ga_stock(ga), id, 1);
            hands_clear(&ga->hands, HAND_RIGHT);
            g_throw_anim = 0.6f;
            snprintf(log, len, "%s", charge >= 0.95f ? T("¡Arrojas la lanza con todas tus fuerzas!") : T("Arrojas la lanza."));
        }
    }
    cb->draw = 0.0f;
}

// --------------------------------------------------------------- enemigos
// Al caer, el enemigo deja una bolsa con lo suyo: arma, escudo, flechas, plata, comida
// (src/sim/combat.c) y a veces piezas de su armadura, con el estado en que quedaron.
static void drop_loot(Combat *cb, GameActions *ga, Enemy *e, const Player *p, char *log, size_t len) {
    e->loot_dropped = true;
    if (dist2(e->pos, p->pos) < 40.0f) tg_xp(ga, XP_KILL, log, len); // pelear da experiencia (a ti y a tu escolta)
    LootItem items[LOOT_MAX];
    int n = enemy_loot(e->kind, e->armed, e->shield, &cb->rng, items, LOOT_MAX);
    for (int s = 0; s < SLOT_COUNT && n < LOOT_MAX; s++) {
        const ArmorPiece *a = &e->armor.slot[s];
        if (!a->id[0] || a->durability <= 0.0f || rng_float(&cb->rng) >= 0.5f) continue;
        items[n++] = (LootItem){ a->id, 1, a->durability_max > 0.0f ? a->durability / a->durability_max : 1.0f };
    }
    if (e->kind == ENEMY_LEGEND && n < LOOT_MAX - 1) { // el legendario: la piel de su fiera y, a veces, su amuleto
        bool oso = gente_malla(lg_numero(ga->terrain ? ga->terrain->world : NULL, e->species)).leyenda == LEYENDA_OSO;
        items[n++] = (LootItem){ oso ? "utileria.piel.oso" : "utileria.piel.lobo", 1, 0.6f + 0.3f * rng_float(&cb->rng) };
        if (rng_float(&cb->rng) < 0.35f) items[n++] = (LootItem){ oso ? "accesorio.amuleto.oso" : "accesorio.amuleto.lobo", 1, 1.0f };
    }
    if (e->kind == ENEMY_BEAST) { // la fiera de la guarida: su carne y su piel
        const SpeciesDef *sd = species_def((Species)e->species);
        items[n++] = (LootItem){ FRESH_MEAT_ID, sd->meat > 1 ? sd->meat / 2 : 1, 1.0f };
        items[n++] = (LootItem){ HIDE_ID, sd->hide > 0 ? sd->hide : 1, 1.0f };
    }
    if (n <= 0 || !(g_cave ? cv_drop_loot(e->pos, items, n) : ig_drop_loot(ga, e->pos, items, n))) return;
    if (!log[0] && dist2(e->pos, p->pos) < 30.0f) {
        char who[48];
        snprintf(log, len, T("El %s deja botín (F para recogerlo)."), lower_name(T(edef(e)->name), who, sizeof(who)));
    }
}

// ------------------------------------------------------------------- el ejercito (fase 8b)
// El carro de guerra arrolla a quien se le cruce delante (el jugador o uno de la tribu).
static bool in_chariot_path(const Enemy *e, Vector3 at) {
    float fx = sinf(e->ride_yaw), fz = cosf(e->ride_yaw), dx = at.x - e->pos.x, dz = at.z - e->pos.z;
    float along = dx * fx + dz * fz, across = dx * fz - dz * fx;
    return along > -1.0f && along < 3.3f && fabsf(across) < 1.3f; // la caja y los dos caballos
}

static void chariot_trample(Combat *cb, Enemy *e, Player *p, GameActions *ga, Troop *troop, char *log, size_t len) {
    MeleeResult r = { .landed = true, .damage = 12.0f * mounted_momentum(e->speed), .wound = WOUND_BRUISE, .knocked_down = true };
    if (!cb->player.down && cb->knock <= 0.0f && !ga->climbing && in_chariot_path(e, p->pos)) {
        char tmp[160];
        hit_player(cb, ga, NULL, p->pos, MOVE_RUN_KICK, &r, T(edef(e)->name), tmp, sizeof(tmp));
        snprintf(log, len, "%s", T("¡El carro de guerra te arrolla!"));
        e->cooldown = 2.5f;
        return;
    }
    for (int k = 0; k < troop->count && k < TROOP_MAX; k++) {
        Npc *n = &ga->npcs[k];
        Member *m = &troop->members[k];
        if (m->status != STATUS_ACTIVE || m->health.down || n->member_id != m->id || n->sheltered || ga_away(ga, m) || n->knock > 0.0f) continue;
        if (!in_chariot_path(e, n->pos)) continue;
        hit_member(cb, ga, troop, m, &r, log, len);
        if (!m->health.down) snprintf(log, len, T("¡El carro de guerra arrolla a %s!"), m->name);
        e->cooldown = 2.5f;
        return;
    }
}

// El carro de guerra: pasadas al galope contra su blanco (sigue de largo y da la vuelta), el arquero
// tira al acercarse y arrolla a quien se le cruza. No gira en el lugar: va hacia donde apuntan los
// caballos. En el llano vuela; en lo roto y en el agua, se arrastra (src/sim/army.h: chariot_speed).
static void chariot_step(Combat *cb, Enemy *e, int i, const EnemyDef *def, Player *p, GameActions *ga, Troop *troop, const Terrain *t,
                         int target, float best, Vector3 tpos, bool covered, float dt, char *log, size_t len) {
    const RangedDef *rd = ranged_def(def->ranged);
    Vector3 goal;
    float pace = 1.0f;
    if (e->state == EN_FLEE) {
        if (e->timer <= 0.0f) e->state = EN_WANDER;
        Vector3 from = target >= 0 ? tpos : p->pos;
        goal = (Vector3){ e->pos.x * 2.0f - from.x, 0.0f, e->pos.z * 2.0f - from.z };
    } else if (target >= 0) {
        e->state = EN_CHASE;
        e->yaw = atan2f(tpos.x - e->pos.x, tpos.z - e->pos.z); // el arquero mira a su blanco
        if (e->timer <= 0.0f || dist2(e->pos, e->wander_to) < 5.0f) { // otra pasada: hacia el blanco y de largo
            float dx = tpos.x - e->pos.x, dz = tpos.z - e->pos.z, d = sqrtf(dx * dx + dz * dz) + 1e-3f;
            e->wander_to = (Vector3){ tpos.x + dx / d * CHARIOT_PASS, 0.0f, tpos.z + dz / d * CHARIOT_PASS };
            e->timer = 9.0f;
        }
        goal = e->wander_to;
        if (rd && e->reload <= 0.0f && best < 40.0f && best > 7.0f && !covered) { // de cerca se agarra para arrollar
            Vector3 from = aim_origin(e->pos, e->yaw);
            from.y += CHARIOT_LIFT;
            Vector3 aim = { tpos.x, tpos.y + 1.2f, tpos.z };
            float pitch;
            if (ballistic_solve(rd->projectile, to_v3(from), to_v3(aim), ranged_muzzle_speed(rd, 1.0f), &pitch)) {
                float err = (0.02f + best * 0.0009f) * mounted_shot_spread(e->speed, e->yaw - e->ride_yaw, 0.6f, 0.2f);
                fire(cb, rd, from, e->yaw + (rng_float(&cb->rng) - 0.5f) * err * 2.0f, pitch + (rng_float(&cb->rng) - 0.5f) * err, 1.0f,
                     -(1 + i), false, 1.0f);
                e->reload = rd->reload + 1.2f + 1.2f * rng_float(&cb->rng);
                e->attack_anim = 0.3f;
            }
        }
    } else {
        e->state = EN_WANDER;
        if (e->timer <= 0.0f) {
            float a = rng_float(&cb->rng) * 2.0f * PI, r = 10.0f + rng_float(&cb->rng) * 20.0f;
            e->wander_to = (Vector3){ e->home.x + cosf(a) * r, 0.0f, e->home.z + sinf(a) * r };
            e->timer = 8.0f + rng_float(&cb->rng) * 6.0f;
        }
        goal = e->wander_to;
        pace = dist2(e->pos, e->home) > 30.0f ? 0.6f : 0.3f;
    }
    goal = ct_route(ga, t, e->pos, goal); // la muralla de una capital: por sus puertas
    // Los caballos giran hacia la meta (abierto) y el carro va hacia donde apuntan.
    float want = atan2f(goal.x - e->pos.x, goal.z - e->pos.z), turn = atan2f(sinf(want - e->ride_yaw), cosf(want - e->ride_yaw));
    float max_turn = CHARIOT_TURN * dt;
    e->ride_yaw += fmaxf(-max_turn, fminf(max_turn, turn));
    e->ride_yaw = atan2f(sinf(e->ride_yaw), cosf(e->ride_yaw));
    if (target < 0) e->yaw = e->ride_yaw;
    float fx = sinf(e->ride_yaw), fz = cosf(e->ride_yaw), h0 = terrain_height(t, e->pos.x, e->pos.z);
    float slope = fmaxf(fabsf(terrain_height(t, e->pos.x + fx * 1.5f, e->pos.z + fz * 1.5f) - h0) / 1.5f,
                        fabsf(terrain_height(t, e->pos.x + fz, e->pos.z - fx) - h0)); // de frente y de costado
    float wl = terrain_water(t, e->pos.x, e->pos.z), wade = wl > h0 ? wl - h0 : 0.0f;
    float vmax = chariot_speed(def->speed * pace, slope, wade) * health_speed_scale(&e->h);
    if (fabsf(turn) > 1.2f) vmax *= 0.6f; // en la vuelta cerrada, frena
    e->speed += (vmax - e->speed) * fminf(1.0f, dt * 1.2f);
    float x0 = e->pos.x, z0 = e->pos.z;
    e->pos.x += fx * e->speed * dt, e->pos.z += fz * e->speed * dt;
    terrain_dry_step(t, x0, z0, &e->pos.x, &e->pos.z);
    e->pos.y = terrain_body_y(t, e->pos.x, e->pos.z, e->pos.y);
    if (e->speed > 4.0f && e->cooldown <= 0.0f && e->state != EN_FLEE) chariot_trample(cb, e, p, ga, troop, log, len);
    enemy_ice_roll(cb, e, t, p, dt, log, len); // el carro pesa: sobre el hielo, se hunde facil
}

// Las formaciones: marchan hacia su meta (o hacia el enemigo que ven sus hombres) al paso del mas
// lento y, frente al enemigo, se plantan. Con la mitad de sus filas caidas, se rompen.
static void update_formations(Combat *cb, const Terrain *t, float dt) {
    for (int fi = 0; fi < CB_FORMATIONS; fi++) {
        Formation *f = &cb->formations[fi];
        if (!f->used) continue;
        int alive = 0, ranked = 0;
        float pace = 1e9f;
        for (int i = 0; i < CB_MAX_ENEMIES; i++) {
            const Enemy *e = &cb->enemies[i];
            if (!e->used || e->formation != fi + 1 || e->state == EN_DEAD) continue;
            alive++;
            if (e->slot < 0 || !standing(e)) continue;
            ranked++;
            pace = fminf(pace, edef(e)->speed);
        }
        if (alive == 0) {
            f->used = false;
            continue;
        }
        if (!f->broken && ranked * 2 < f->size) { // rota: cada uno pelea por su cuenta
            f->broken = true;
            for (int i = 0; i < CB_MAX_ENEMIES; i++)
                if (cb->enemies[i].used && cb->enemies[i].formation == fi + 1) cb->enemies[i].slot = -1;
        }
        bool seen = f->foe_seen;
        f->foe_seen = false; // sus hombres lo vuelven a poner en este cuadro
        if (f->broken || ranked == 0) continue;
        Vector3 want = seen ? f->foe : f->goal;
        float dx = want.x - f->center.x, dz = want.z - f->center.z, d = sqrtf(dx * dx + dz * dz);
        if (d > 0.5f) { // gira despacio hacia donde va
            float turn = atan2f(sinf(atan2f(dx, dz) - f->yaw), cosf(atan2f(dx, dz) - f->yaw)), max_turn = 1.0f * dt;
            f->yaw += fmaxf(-max_turn, fminf(max_turn, turn));
        }
        float stop = seen ? 2.0f : 1.0f; // frente al enemigo, el frente a dos pasos
        if (d > stop) {
            float step = fminf(pace * 0.8f * dt, d - stop);
            f->center.x += dx / d * step, f->center.z += dz / d * step;
        }
        f->center.y = terrain_body_y(t, f->center.x, f->center.z, f->center.y);
    }
}

// A quien va a pelear un enemigo, como se lo registra para esquivar (src/game/nav_game.h): el jugador (target 0) o el Npc
// del integrante (target, su id); NULL si no va contra nadie.
static const void *target_who(const GameActions *ga, const Troop *troop, const Player *p, int target) {
    if (target == 0) return p;
    for (int k = 0; target > 0 && k < troop->count && k < TROOP_MAX; k++)
        if (ga->npcs[k].member_id == target) return &ga->npcs[k];
    return NULL;
}

// El bruto no sale de lo quemado: su meta, atada a su mancha (la de donde empezo a rondar: su casa, src/sim/quemadas.h). El
// que va tras alguien que salio se planta en el borde.
static void brute_leash(const World *w, const Enemy *e, Vector3 *goal) {
    int s;
    if (world_quemada(w, e->home.x, e->home.z, &s) <= 0.0f || s < 0) return;
    quemada_atar(w, w->sites[s].x, w->sites[s].z, &goal->x, &goal->z);
}

static void update_enemies(Combat *cb, Player *p, GameActions *ga, Troop *troop, Props *props, const Terrain *t, bool night,
                           float dt, char *log, size_t len) {
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *e = &cb->enemies[i];
        if (!e->used) continue;
        const EnemyDef *def = edef(e);
        e->attack_anim = fmaxf(0.0f, e->attack_anim - dt);
        e->hit_anim = fmaxf(0.0f, e->hit_anim - dt);
        e->shown = fmaxf(0.0f, e->shown - dt);
        e->reload = fmaxf(0.0f, e->reload - dt);
        e->stagger = fmaxf(0.0f, e->stagger - dt);
        e->knock = fmaxf(0.0f, e->knock - dt);
        e->move_anim = fmaxf(0.0f, e->move_anim - dt);
        e->block_timer = fmaxf(0.0f, e->block_timer - dt);
        if (e->horse_left > 0.0f) horse_step(cb, e, t, dt); // su caballo, sin el, se encabrita y queda suelto
        if (e->falling) fall_step(e, t, dt);                // cae de la silla
        if (e->state == EN_DEAD && !e->loot_dropped && !e->falling) drop_loot(cb, ga, e, p, log, len); // donde quedo
        if (e->state == EN_DEAD) {
            e->corpse -= dt;
            if (e->corpse <= 0.0f) horse_free(cb, e), e->used = false;
            continue;
        }
        if (e->falling) continue; // en el aire (o rodando): ni pelea ni se mueve
        health_update(&e->h, &cb->rng, dt, false, 0.0f);
        if (e->kind == ENEMY_BRUTE) e->h.blood = 1.0f; // el bruto esta muerto: no tiene sangre que perder, solo cae de los golpes
        enemy_down_check(cb, e); // se desangro
        if (e->state == EN_DEAD) continue;
        if (dist2(e->pos, p->pos) > DESPAWN_DIST) {
            horse_free(cb, e);
            e->used = false;
            continue;
        }
        e->alert = fmaxf(0.0f, e->alert - dt);
        e->spot_flash = fmaxf(0.0f, e->spot_flash - dt);
        if (e->state == EN_SLEEP) { // la fiera echada (D8): la despiertan la antorcha cerca, el ruido o un golpe
            float d = dist2(e->pos, p->pos);
            bool torch = ga->torch_lit && !ga->hands.sheathed, quiet = !p->moving || p->sneaking || p->crouching;
            float ear = quiet ? 0.0f : p->stance == STANCE_RUN ? 10.0f : 5.0f;
            if (e->hit_anim > 0.0f || d < 2.0f || (torch && d < 9.0f) || d < ear) {
                e->state = EN_CHASE, e->target = 0, e->alert = 30.0f, e->spotting = 99.0f, e->spot_flash = 1.5f;
                char who[48];
                if (!log[0]) snprintf(log, len, T("¡El %s despierta y se te echa encima!"), lower_name(T(def->name), who, sizeof(who)));
            } else {
                e->speed = 0.0f;
                continue;
            }
        }
        if (e->state == EN_CALM && (e->hit_anim > 0.0f || e->h.hp < e->h.hp_max - 0.5f)) { // el neutral al que atacan, pelea
            e->state = EN_CHASE, e->alert = 60.0f, e->spotting = 99.0f, e->spot_flash = 1.5f;
            if (!log[0]) snprintf(log, len, "%s", T("¡El guerrero legendario se vuelve contra ti!"));
        }
        if (e->state == EN_DOWN) { // abatido: en el suelo hasta despertar; despierta herido, huye y avisa a los suyos
            e->speed = 0.0f;
            if (down_tick(&e->timer, dt)) {
                health_revive(&e->h);
                e->state = EN_FLEE;
                e->timer = 45.0f;
                e->knock = 0.0f;
                alert_near(cb, e->pos, 30.0f, 25.0f);
                char who[48];
                if (dist2(e->pos, p->pos) < 30.0f && !log[0])
                    snprintf(log, len, T("El %s despierta y huye a avisar a los suyos."), lower_name(T(def->name), who, sizeof(who)));
            }
            continue;
        }
        if (e->state == EN_ICE) { // en el agua helada: forcejea en el agujero; sale con frio, o se ahoga
            e->speed = 0.0f, e->blocking = false, e->windup = 0.0f, e->windup_move = 0;
            e->pos.y = fmaxf(terrain_height(t, e->pos.x, e->pos.z), terrain_water(t, e->pos.x, e->pos.z) - 1.0f);
            e->h.hp -= dt * ENEMY_ICE_COLD;
            char who[48];
            if (e->h.hp <= 0.0f) {
                e->h.hp = 0.0f, e->h.dead = true;
                e->state = EN_DEAD, e->corpse = CORPSE_SECONDS;
                if (dist2(e->pos, p->pos) < 45.0f && !log[0])
                    snprintf(log, len, T("El %s se ahoga bajo el hielo."), lower_name(T(def->name), who, sizeof(who)));
            } else if ((e->timer -= dt) <= 0.0f) { // trepa al hielo por donde vino, helado, y se aleja
                e->pos.x -= sinf(e->yaw) * 2.6f, e->pos.z -= cosf(e->yaw) * 2.6f;
                e->pos.y = body_y(t, e->pos.x, e->pos.z, e->pos.y);
                e->state = EN_FLEE, e->timer = 6.0f;
            }
            continue;
        }
        if (e->state == EN_HOSTAGE && cb->hostage != i + 1) e->state = EN_CHASE; // nadie lo sujeta: vuelve a pelear
        if (e->state == EN_HOSTAGE) { // rehen: delante del jugador, sujeto por el cuello
            e->pos.x = p->pos.x + sinf(p->yaw) * HOSTAGE_AHEAD;
            e->pos.z = p->pos.z + cosf(p->yaw) * HOSTAGE_AHEAD;
            e->pos.y = body_y(t, e->pos.x, e->pos.z, p->pos.y);
            e->yaw = p->yaw;
            e->speed = p->moving ? 1.0f : 0.0f;
            continue;
        }
        e->cooldown = fmaxf(0.0f, e->cooldown - dt);
        e->timer -= dt;
        if (e->knock > 0.0f) { // en el suelo: ni se mueve ni pelea hasta levantarse
            e->speed = 0.0f;
            e->blocking = false;
            e->windup = 0.0f, e->windup_move = 0;
            continue;
        }
        if (e->windup > 0.0f) { // el golpe anunciado cae al terminar, si nada lo interrumpe
            if (e->stagger > 0.0f) e->windup = 0.0f, e->windup_move = 0;
            else if ((e->windup -= dt) <= 0.0f) e->windup = 0.0f, enemy_strike(cb, e, p, ga, troop, props, log, len);
        }
        // Objetivo: primero tiene que reconocerte: cinco segundos de dia, siete de noche,
        // o tres si llevas la antorcha. La linea de vision tambien respeta las lomas.
        float sight = def->sight * player_visibility(p, ga->hidden) * (night && !def->beast ? 0.7f : 1.0f) *
                      (1.0f - 0.5f * ig_stat(ga, STAT_STEALTH)); // el amuleto del lobo: cuesta mas verte
        // De donde vienes: de frente te ve; por detras solo te oye (src/sim/stealth.h).
        sight *= stealth_sight_scale(stealth_facing(e->pos.x, e->pos.z, e->yaw, p->pos.x, p->pos.z), p->noise);
        Vector3 tpos = { 0 };
        float best = 1e9f;
        int target = -1;
        bool calm = e->state == EN_CALM; // el neutral: no busca a nadie
        if (!cb->player.down && !calm) {
            float d = dist2(e->pos, p->pos);
            Vector3 eye = { e->pos.x, e->pos.y + (e->mounted ? 2.1f : 1.1f), e->pos.z };
            bool covered = ga_cover_blocks(ga, p, e->pos);
            bool visible = d < 2.0f || (d < sight && !covered &&
                                        target_line_of_sight(t, eye, (Vector3){ p->pos.x, p->pos.y + player_eye_height(p), p->pos.z }));
            if (visible) e->spotting += dt, e->last_seen = p->pos;
            else e->spotting = fmaxf(0.0f, e->spotting - dt * 0.5f);
            // Te reconoce a los 5 s de dia, 7 de noche o 3 con la antorcha; de cerca, antes (src/sim/stealth.h).
            float recognition = stealth_recognition_seconds(night, ga->torch_lit, d, def->sight);
            bool recognized = e->spotting >= recognition;
            if (recognized && e->target != 0) e->spot_flash = 1.5f; // el «!»
            if (e->target == 0 && covered && !visible && e->alert <= 0.0f) {
                // Cubierto: no te ve; va a buscarte donde te vio, y si alli no te encuentra, desiste.
                Vector3 ls = e->last_seen.x == 0.0f && e->last_seen.z == 0.0f ? p->pos : e->last_seen;
                if (dist2(e->pos, ls) > 2.0f) best = d, target = 0, tpos = ls;
                else e->spotting = 0.0f;
            } else if (recognized || (e->target == 0 && d < sight * 1.5f) || (e->alert > 0.0f && d < 60.0f))
                best = d, target = 0, tpos = p->pos;
        }
        for (int k = 0; k < troop->count && k < TROOP_MAX && !g_cave && !calm; k++) {
            const Npc *n = &ga->npcs[k];
            const Member *m = &troop->members[k];
            // Cualquiera a la vista: la escolta, los guardias, los pobladores que no se escondieron.
            if (m->status != STATUS_ACTIVE || m->health.down || n->member_id != m->id || n->sheltered || ga_away(ga, m)) continue;
            float d = dist2(e->pos, n->pos);
            if (d < def->sight && d < best) best = d, target = m->id, tpos = n->pos;
        }
        e->target = target;
        float speed = 0.0f;
        Vector3 goal = e->pos;
        const RangedDef *rd = ranged_def(def->ranged);
        bool swim = !g_cave && terrain_water_step_at(t, e->pos.x, e->pos.z, e->pos.y) == WSTEP_SWIM; // nadando no tira (el cuerpo a cuerpo, si)
        // Escarmiento: las pieles de depredador espantan. Al ver de cerca a quien las lleva puede
        // echarse atras un rato, y herido huye antes (los fanaticos del culto casi no se inmutan).
        float dread = target >= 0 ? ag_dread(ga, troop, target) * (e->kind == ENEMY_FANATIC ? 0.3f : e->kind == ENEMY_BRUTE ? 0.0f : 1.0f)
                                  : 0.0f; // al bruto no lo espanta nada
        if (target < 0 || best > 12.0f) e->awed = e->awed && target >= 0;
        else if (!e->awed) {
            e->awed = true;
            if (dread > 0.0f && rng_float(&cb->rng) < dread * 0.8f) {
                e->state = EN_FLEE, e->timer = 4.0f + 6.0f * dread;
                char who[48];
                if (!log[0])
                    snprintf(log, len, T("El %s se espanta ante las pieles de fiera y retrocede."), lower_name(T(def->name), who, sizeof(who)));
            }
        }
        // Malherido, huye. El renombre del jugador (src/sim/combat.h) lo asusta antes; adentro de una cueva (D8) es lo unico
        // que lo hace huir: sin renombre pelea hasta el final, y si huye, va hacia la boca y se va (vuelve al dia siguiente).
        float fear = target == 0 ? renown_fear(&ga->renown) : 0.0f;
        float flee_at = g_cave ? fear + 0.6f * dread : def->flee_at > 0.0f ? def->flee_at + 0.6f * dread + fear : 0.0f;
        if (target >= 0 && flee_at > 0.0f && e->h.hp < flee_at * e->h.hp_max) {
            char who[48];
            if (e->state != EN_FLEE) g_fight_falls++; // el que huye malherido tambien cuenta para el renombre
            if (g_cave && e->state != EN_FLEE && !log[0])
                snprintf(log, len, T("El %s, malherido, huye hacia la boca."), lower_name(T(def->name), who, sizeof(who)));
            e->state = EN_FLEE, e->timer = g_cave ? 999.0f : 8.0f;
        }
        // El jugador tiene de rehen a uno de los suyos: no se le acercan, no pegan, y el arquero no tira
        // si el rehen le tapa el blanco (y si tira, falla mas).
        const Enemy *hostage = hostage_of(cb);
        bool hold_back = hostage && target == 0 && same_side(e->kind, hostage->kind);
        if (e->kind == ENEMY_CHARIOT) { // el carro de guerra se mueve a su manera
            bool covered = hold_back && hostage_blocks_shot(e->pos.x, e->pos.z, p->pos.x, p->pos.z, hostage->pos.x, hostage->pos.z);
            chariot_step(cb, e, i, def, p, ga, troop, t, target, best, tpos, covered, dt, log, len);
            continue;
        }
        if (e->state == EN_FLEE) {
            if (e->timer <= 0.0f) e->state = EN_WANDER;
            Vector3 from = target >= 0 ? tpos : p->pos;
            Vector3 away = Vector3Normalize((Vector3){ e->pos.x - from.x, 0, e->pos.z - from.z });
            goal = g_cave ? (Vector3){ 0.0f, 0.0f, 0.6f } // adentro, a la boca (cave_game lo despide alli)
                          : (Vector3){ e->pos.x + away.x * 5.0f, 0, e->pos.z + away.z * 5.0f };
            speed = def->speed;
        } else if (target >= 0) {
            e->state = EN_CHASE;
            e->yaw = atan2f(tpos.x - e->pos.x, tpos.z - e->pos.z);
            if (rd && e->mounted) {
                // Arquero a caballo: rodea al blanco a distancia de tiro y tira al galope; si se le
                // acercan, se aleja tirando hacia atras (el disparo parto) y vuelve (src/sim/riding.h).
                if (e->orbit_dir == 0.0f) e->orbit_dir = (i & 1) ? 1.0f : -1.0f;
                horse_archer_goal(e->pos.x, e->pos.z, tpos.x, tpos.z, e->orbit_dir, &e->retreating, &goal.x, &goal.z);
                speed = def->speed * (e->retreating ? 1.0f : 0.8f);
                bool covered = hold_back && hostage_blocks_shot(e->pos.x, e->pos.z, p->pos.x, p->pos.z, hostage->pos.x, hostage->pos.z);
                if (e->reload <= 0.0f && best < 40.0f && !covered && !swim) {
                    Vector3 from = aim_origin(e->pos, e->yaw);
                    from.y += RIDER_LIFT;
                    Vector3 aim = { tpos.x, tpos.y + 1.2f, tpos.z };
                    float pitch;
                    if (ballistic_solve(rd->projectile, to_v3(from), to_v3(aim), ranged_muzzle_speed(rd, 1.0f), &pitch)) {
                        // Jinetes de toda la vida: tiran bien al galope, peor hacia atras y de lejos (su punteria
                        // es la de la IA: no depende del arco, src/sim/riding.h).
                        float err = (0.015f + best * 0.0008f) * mounted_shot_spread(e->speed, e->yaw - e->ride_yaw, 0.7f, 0.2f) *
                                    (hold_back ? 2.5f : 1.0f);
                        fire(cb, rd, from, e->yaw + (rng_float(&cb->rng) - 0.5f) * err * 2.0f, pitch + (rng_float(&cb->rng) - 0.5f) * err,
                             1.0f, -(1 + i), false, 1.0f);
                        e->reload = rd->reload + 1.0f + 1.2f * rng_float(&cb->rng);
                        e->attack_anim = 0.3f;
                    }
                }
            } else if (rd && best > def->reach) {
                // Arquero: guarda distancia y dispara con la curva calculada (y algo de error).
                Vector3 dir = Vector3Normalize((Vector3){ tpos.x - e->pos.x, 0, tpos.z - e->pos.z });
                if (best > 28.0f) goal = tpos, speed = def->speed;
                else if (best < 10.0f) goal = (Vector3){ e->pos.x - dir.x * 4.0f, 0, e->pos.z - dir.z * 4.0f }, speed = def->speed;
                bool covered = hold_back && hostage_blocks_shot(e->pos.x, e->pos.z, p->pos.x, p->pos.z, hostage->pos.x, hostage->pos.z);
                if (e->reload <= 0.0f && best < 45.0f && !covered && !swim) {
                    Vector3 from = aim_origin(e->pos, e->yaw);
                    Vector3 aim = { tpos.x, tpos.y + 1.2f, tpos.z };
                    float pitch;
                    if (ballistic_solve(rd->projectile, to_v3(from), to_v3(aim), ranged_muzzle_speed(rd, 1.0f), &pitch)) {
                        float err = (0.015f + best * 0.0008f) * (hold_back ? 2.5f : 1.0f); // a mayor distancia, peor punteria; nervioso, peor
                        fire(cb, rd, from, e->yaw + (rng_float(&cb->rng) - 0.5f) * err * 2.0f, pitch + (rng_float(&cb->rng) - 0.5f) * err,
                             1.0f, -(1 + i), false, 1.0f);
                        e->reload = rd->reload + 1.4f + rng_float(&cb->rng);
                        e->attack_anim = 0.3f;
                    }
                }
            } else if (hold_back) { // retroceden hasta HOSTAGE_KEEP_AWAY, de cara al jugador
                e->blocking = false;
                if (best < HOSTAGE_KEEP_AWAY) {
                    Vector3 away = Vector3Normalize((Vector3){ e->pos.x - tpos.x, 0, e->pos.z - tpos.z });
                    goal = (Vector3){ e->pos.x + away.x * 2.0f, 0, e->pos.z + away.z * 2.0f }, speed = def->speed * 0.6f;
                }
            } else {
                // Desarmado (v0.23.0): si su arma quedo cerca, va a recogerla antes de seguir peleando; si no, a puño.
                int wp = !e->armed && !e->mounted && def->weapon && e->windup <= 0.0f && e->stagger <= 0.0f // pasado el tambaleo
                             ? weapon_on_ground(props, ga_gear_shown(props, ga->inv, def->weapon), e->pos, REARM_RANGE)
                             : -1;
                if (wp >= 0) {
                    goal = props->items[wp].pos, speed = def->speed;
                    e->blocking = false;
                    if (dist2(e->pos, goal) < 0.9f) { // la levanta
                        props_remove(props, wp);
                        e->armed = true;
                        e->cooldown = fmaxf(e->cooldown, 0.8f);
                    }
                }
                // Anunciando el golpe, se planta; el jinete no, que pega con la inercia del galope.
                else if (best > def->reach * 0.9f && (e->windup <= 0.0f || e->mounted))
                    goal = tpos, speed = def->speed * (best > 4.0f && best < 9.0f ? 1.25f : 1.0f);
                // Con escudo, se cubre cuando el jugador va a golpear de frente.
                bool threat = target == 0 && (cb->attack_anim > 0.0f || cb->v_hold > 0.15f || cb->charge_timer > 0.0f);
                if (e->shield && threat && best < 3.0f && e->stagger <= 0.0f && e->block_timer <= 0.0f &&
                    rng_float(&cb->rng) < dt * 4.0f)
                    e->block_timer = 0.8f;
                e->blocking = e->shield && e->block_timer > 0.0f && e->stagger <= 0.0f && e->windup <= 0.0f;
                if (e->windup <= 0.0f && best <= def->reach && e->cooldown <= 0.0f && e->stagger <= 0.0f && !e->blocking)
                    enemy_windup(cb, e, p, ga, troop, best);
            }
        } else {
            if (!calm) e->state = EN_WANDER;
            if (e->timer <= 0.0f) {
                bool brute = e->kind == ENEMY_BRUTE; // el bruto ronda lejos, buscando a quien matar
                bool legend = e->kind == ENEMY_LEGEND; // el legendario, alrededor de su fuego, con calma
                float a = rng_float(&cb->rng) * 2.0f * PI, r = rng_float(&cb->rng) * (brute ? QUEMADA_BRUTO_RONDA : legend ? 18.0f : 12.0f);
                e->wander_to = (Vector3){ e->home.x + cosf(a) * r, 0, e->home.z + sinf(a) * r };
                e->timer = (brute ? 14.0f : legend ? 9.0f : 4.0f) + rng_float(&cb->rng) * 5.0f;
            }
            goal = g_cave ? e->home : e->wander_to; // adentro, cada uno en su lugar (junto al fuego, de guardia)
            speed = def->speed * (dist2(e->pos, e->home) > 20.0f ? 0.7f : 0.3f); // lejos de su sitio (o yendo a asaltar), a paso firme
        }
        // En la formacion (fase 8b): no se aparta de su lugar mas de FORMATION_LEASH para pelear; sin
        // enemigo a mano vuelve a el y mira al frente, con el pavés en alto. Si huye, deja las filas.
        Formation *fm = e->formation > 0 && e->formation <= CB_FORMATIONS && e->slot >= 0 ? &cb->formations[e->formation - 1] : NULL;
        if (fm && (!fm->used || fm->broken || e->state == EN_FLEE)) e->slot = -1, fm = NULL;
        bool face_front = false;
        if (fm) {
            if (target >= 0) fm->foe_seen = true, fm->foe = tpos;
            float sx, sz;
            formation_slot(e->slot, fm->size, fm->cols, FORMATION_SPACING, fm->center.x, fm->center.z, fm->yaw, &sx, &sz);
            bool engaged = target >= 0 && !rd && best < def->reach + 2.5f;
            if (!engaged) {
                goal = (Vector3){ sx, 0.0f, sz };
                speed = def->speed;
                face_front = !rd || target < 0;
                if (e->shield && !rd) e->blocking = e->windup <= 0.0f && e->stagger <= 0.0f; // el muro de paveses
            } else {
                float lx = goal.x - sx, lz = goal.z - sz, ld = sqrtf(lx * lx + lz * lz);
                if (ld > FORMATION_LEASH) goal.x = sx + lx / ld * FORMATION_LEASH, goal.z = sz + lz / ld * FORMATION_LEASH;
            }
        }
        if (e->kind == ENEMY_BRUTE && !g_cave && t && t->world) brute_leash(t->world, e, &goal); // no sale de su mancha
        if (g_cave) { // adentro, de sala en sala por los pasillos (src/sim/caves.h)
            float wx, wz;
            if (cave_route(g_cave, e->pos.x, e->pos.z, goal.x, goal.z, &wx, &wz)) goal.x = wx, goal.z = wz;
        } else {
            goal = ct_route(ga, t, e->pos, goal); // la muralla de una capital: por sus puertas
        }
        speed *= health_speed_scale(&e->h) * armor_speed_scale(&e->armor);
        float d = dist2(e->pos, goal);
        e->speed = 0.0f;
        float radius = e->mounted ? 0.8f : MEMBER_RADIUS;
        if (speed > 0.0f && d > 0.2f) {
            float x0 = e->pos.x, z0 = e->pos.z;
            if (g_cave || fm) { // adentro, por los pasillos; en la formacion, a su lugar y todos juntos: derecho
                float step = fminf(speed * dt, d);
                e->pos.x += (goal.x - e->pos.x) / d * step;
                e->pos.z += (goal.z - e->pos.z) / d * step;
            } else { // rodea lo que haya y esquiva a los demas, menos a su blanco (src/game/nav_game.h)
                ng_step(e, &e->pos, goal, radius, speed, dt, target_who(ga, troop, p, target));
            }
            walk_step(t, dt, x0, z0, e->pos.y, &e->pos.x, &e->pos.z); // vadea y cruza un rio a nado; rodea los lagos
            if (e->state != EN_CHASE) e->yaw = atan2f(goal.x - e->pos.x, goal.z - e->pos.z);
            e->speed = speed;
            if (e->mounted) { // el caballo mira hacia donde va; el jinete, a su blanco
                float want = atan2f(e->pos.x - x0, e->pos.z - z0);
                e->ride_yaw += atan2f(sinf(want - e->ride_yaw), cosf(want - e->ride_yaw)) * fminf(1.0f, dt * 6.0f);
            }
        } else {
            if (e->mounted) e->ride_yaw += atan2f(sinf(e->yaw - e->ride_yaw), cosf(e->yaw - e->ride_yaw)) * fminf(1.0f, dt * 3.0f);
            if (!g_cave) ng_agent(e, e->pos, 0.0f, 0.0f, radius); // quieto (peleando, esperando): que lo esquiven
        }
        if (e->mounted) e->ride_yaw = atan2f(sinf(e->ride_yaw), cosf(e->ride_yaw)); // en [-pi, pi]
        if (face_front && d < 1.0f) e->yaw = fm->yaw;
        e->pos.y = body_y(t, e->pos.x, e->pos.z, e->pos.y);
        enemy_ice_roll(cb, e, t, p, dt, log, len);
    }
}

// ------------------------------------------------------------------ escolta
static void outfit(Member *m, const Troop *troop) {
    // Equipo de la tribu: fieltro y cuero; los grandes guerreros, hierro.
    if (m->champion >= 0) {
        armor_equip(&m->armor, "armadura.torso.escamas_hierro");
        armor_equip(&m->armor, "armadura.casco.escamas_hierro");
        armor_equip(&m->armor, "armadura.grebas.escamas_hierro");
    } else {
        armor_equip(&m->armor, "armadura.torso.fieltro");
        if (m->id % 2) armor_equip(&m->armor, "armadura.casco.laminar_cuero");
        if (m->id % 3 == 0) armor_equip(&m->armor, "armadura.brazales.laminar_cuero");
    }
    (void)troop;
    m->outfitted = true;
}

// Un integrante pelea contra un enemigo (best) o una fiera (an >= 0): se acerca y golpea con las
// mismas reglas que el jugador (src/sim/melee.h). Lo usan la escolta y los guardias.
static void member_fight(Combat *cb, GameActions *ga, Troop *troop, Props *props, const Player *p, const Terrain *t, int k,
                         Enemy *best, int an, float dt, char *log, size_t len) {
    Npc *n = &ga->npcs[k];
    Member *m = &troop->members[k];
    if (an >= 0) {
        const Animal *a = &ga->animals[an];
        Vector3 apos = { a->x, n->pos.y, a->z };
        float d = dist2(n->pos, apos);
        n->fighting = true;
        n->yaw = atan2f(apos.x - n->pos.x, apos.z - n->pos.z);
        n->moving = d > 1.6f && n->sunk <= 0.0f;
        if (n->moving) { // hasta 1,5 m de la fiera, rodeando lo que haya (src/game/nav_game.h)
            float speed = 5.0f * health_speed_scale(&m->health) * armor_speed_scale(&m->armor), x0 = n->pos.x, z0 = n->pos.z;
            Vector3 stop = { apos.x - (apos.x - n->pos.x) / d * 1.5f, n->pos.y, apos.z - (apos.z - n->pos.z) / d * 1.5f };
            ng_step(n, &n->pos, stop, MEMBER_RADIUS, speed, dt, NULL);
            terrain_wade_step(t, x0, z0, n->pos.y, &n->pos.x, &n->pos.z);
            terrain_water_push(t, &n->pos.x, &n->pos.z, n->pos.y, dt);
            n->pos.y = terrain_body_y(t, n->pos.x, n->pos.z, n->pos.y);
        } else if (cb->comp_cd[k] <= 0.0f) {
            const Champion *c = troop_champion(troop, m->id);
            float dmg = combat_damage(COMPANION_DAMAGE, c ? c->stats.strength : 1.0f, health_attack_scale(&m->health),
                                      false, &cb->rng);
            fg_hurt(ga, an, dmg, WOUND_CUT, PART_RANDOM, m->id, NULL, 0);
            cb->comp_cd[k] = COMPANION_COOLDOWN;
            n->fight_anim = 0.4f;
        }
        if (!n->moving) ng_agent(n, n->pos, 0.0f, 0.0f, MEMBER_RADIUS); // peleando, quieto: que lo esquiven
        return;
    }
    if (!best) return;
    // Desarmado (v0.23.0): si su arma quedo cerca, va a recogerla antes de seguir peleando; si no, pelea a puño.
    if (n->disarmed) {
        int wp = weapon_on_ground(props, ga_gear_shown(props, ga->inv, squad_arms(m->role, m->champion >= 0, m->id).weapon), n->pos, REARM_RANGE);
        if (wp >= 0) {
            Vector3 at = props->items[wp].pos;
            float d = dist2(n->pos, at);
            n->fighting = true;
            n->yaw = atan2f(at.x - n->pos.x, at.z - n->pos.z);
            n->moving = d > 0.8f && n->sunk <= 0.0f;
            if (n->moving) {
                float speed = 5.0f * health_speed_scale(&m->health) * armor_speed_scale(&m->armor), x0 = n->pos.x, z0 = n->pos.z;
                ng_step(n, &n->pos, at, MEMBER_RADIUS, speed, dt, NULL);
                terrain_wade_step(t, x0, z0, n->pos.y, &n->pos.x, &n->pos.z);
                terrain_water_push(t, &n->pos.x, &n->pos.z, n->pos.y, dt);
                n->pos.y = terrain_body_y(t, n->pos.x, n->pos.z, n->pos.y);
            } else { // la levanta
                props_remove(props, wp);
                n->disarmed = false;
                cb->comp_cd[k] = fmaxf(cb->comp_cd[k], 0.8f);
            }
            return;
        }
    }
    if (dist2(n->pos, best->pos) <= 1.5f) ng_agent(n, n->pos, 0.0f, 0.0f, MEMBER_RADIUS);
    n->fighting = true;
    float d = dist2(n->pos, best->pos);
    n->yaw = atan2f(best->pos.x - n->pos.x, best->pos.z - n->pos.z);
    float speed = 5.0f * health_speed_scale(&m->health) * armor_speed_scale(&m->armor);
    n->moving = d > 1.5f && n->sunk <= 0.0f;
    if (n->moving) { // hasta 1,4 m de su rival, rodeando lo que haya; a el no lo esquiva (src/game/nav_game.h)
        float x0 = n->pos.x, z0 = n->pos.z;
        Vector3 stop = { best->pos.x - (best->pos.x - n->pos.x) / d * 1.4f, n->pos.y, best->pos.z - (best->pos.z - n->pos.z) / d * 1.4f };
        ng_step(n, &n->pos, stop, MEMBER_RADIUS, speed, dt, best);
        terrain_wade_step(t, x0, z0, n->pos.y, &n->pos.x, &n->pos.z);
        n->pos.y = terrain_body_y(t, n->pos.x, n->pos.z, n->pos.y);
    } else if (cb->comp_cd[k] <= 0.0f && n->stagger <= 0.0f && n->sunk <= 0.0f) {
        // Las mismas reglas que el jugador: combos, patadas, agarres y ganchos segun lo que haga el rival.
        const char *weapon = member_weapon(n, m);
        Fighter me = fighter_member(n, m, troop, best->pos), foe = fighter_enemy(best, n->pos);
        me.strength *= health_attack_scale(&m->health);
        if (ga->ab_timer[ABIL_WAR_CRY] > 0.0f && dist2(n->pos, p->pos) < 20.0f) me.strength *= 1.0f + 0.3f * ga->ab_pot[ABIL_WAR_CRY];
        MeleeMove mv = ai_choose(&cb->rng, &me, &foe, weapon, false, d);
        if (mv == MOVE_SHIELD_BASH || (mv == MOVE_HOOK && !weapon_can_hook(weapon))) mv = MOVE_HEAVY;
        if (mv == MOVE_LIGHT) n->combo = n->combo % 3 + 1;
        n->fight_anim = mv == MOVE_LIGHT || mv == MOVE_HEAVY ? 0.4f : 0.0f;
        n->move = (int)mv + 1;
        n->move_anim = 0.45f;
        // Los dos a la vez (el rival iba a por el): los aceros chocan y nadie se hiere.
        if (!best->mounted && best->target == m->id && melee_clash(mv, true, (MeleeMove)(best->windup_move - 1), best->armed, best->windup)) {
            if (steel_clash(best, mv, n->pos, 0.0f) < 0) n->stagger = fmaxf(n->stagger, CLASH_STAGGER);
            cb->comp_cd[k] = fmaxf(COMPANION_COOLDOWN, CLASH_RECOIL);
            return;
        }
        // Su parada (v0.23.0): el rival armado que lo ve venir para el golpe; muy buena, le hace soltar el arma.
        float q = !best->mounted ? melee_npc_parry(&foe, mv, enemy_parry_skill(best->kind), &cb->rng) : 0.0f;
        if (q > 0.0f) {
            best->move = MOVE_DEFLECT + 1, best->move_anim = 0.45f;
            au_play(SND_PARRY, &best->pos, 0.8f);
            fxg_strike(n->pos, best->pos, 0.0f, true, false);
            cb->comp_cd[k] = COMPANION_COOLDOWN;
            if (q >= NPC_PARRY_DISARM && me.armed) {
                n->disarmed = true;
                drop_away(props, ga_gear_shown(props, ga->inv, squad_arms(m->role, m->champion >= 0, m->id).weapon), n->pos, n->yaw);
                if (dist2(n->pos, p->pos) < 25.0f) {
                    char who[48];
                    snprintf(log, len, T("El %s le hace soltar el arma a %s."), lower_name(T(edef(best)->name), who, sizeof(who)), m->name);
                }
            } else {
                n->stagger = fmaxf(n->stagger, 0.6f);
            }
            return;
        }
        MeleeResult r = melee_resolve(mv, &me, &foe, weapon, mv == MOVE_LIGHT ? n->combo : 1, &cb->rng);
        melee_sound(&r, mv, weapon, best->pos);
        if (r.attacker_staggered) n->stagger = STAGGER_SECONDS;
        hit_enemy(cb, best, mv, &r, props, m->id, NULL, 0);
        cb->comp_cd[k] = mv == MOVE_LIGHT ? melee_combo_cooldown(weapon, COMPANION_COOLDOWN, n->combo) : move_def(mv)->recovery + 0.5f;
        char who[48];
        lower_name(T(edef(best)->name), who, sizeof(who));
        if (best->state == EN_DEAD) snprintf(log, len, T("%s mató a un %s."), m->name, who);
        else if (best->state == EN_DOWN && dist2(n->pos, p->pos) < 25.0f) snprintf(log, len, T("%s tumbó a un %s: queda abatido."), m->name, who);
        else if (r.knocked_down && dist2(n->pos, p->pos) < 25.0f) snprintf(log, len, T("%s: %s derriba al %s."), move_verb(mv), m->name, who);
        else if (r.shield_dropped && dist2(n->pos, p->pos) < 25.0f) snprintf(log, len, T("%s le arranca el escudo al %s."), m->name, who);
    }
}

// Donde se esconde un poblador: la yurta, la casa, la tienda o el refugio mas cercano de su
// campamento (o, sin ninguno, junto al fuego).
static const Vector3 *g_shelters;
static int g_nshelters;
void cb_set_shelters(const Vector3 *pos, int n) { g_shelters = pos, g_nshelters = pos ? n : 0; }

static Vector3 shelter_near(const Props *props, Vector3 from, float cx, float cz) {
    Vector3 best = { cx, from.y, cz };
    float bd = 1e9f;
    for (int i = 0; i < g_nshelters; i++) { // las yurtas del campamento inicial
        if (Vector2Distance((Vector2){ g_shelters[i].x, g_shelters[i].z }, (Vector2){ cx, cz }) > 35.0f) continue;
        float d = dist2(from, g_shelters[i]);
        if (d < bd) bd = d, best = g_shelters[i];
    }
    for (int i = 0; i < props->count; i++) {
        const Prop *pr = &props->items[i];
        const char *id = pr->item->id;
        if (strncmp(id, "estructura.vivienda.", 20) && !strstr(id, ".tienda") && !strstr(id, ".refugio")) continue;
        if (Vector2Distance((Vector2){ pr->pos.x, pr->pos.z }, (Vector2){ cx, cz }) > 35.0f) continue;
        float d = dist2(from, pr->pos);
        if (d < bd) bd = d, best = pr->pos;
    }
    return best;
}

static void npc_step(Npc *n, const Terrain *t, Vector3 to, float speed, float dt) {
    float d = dist2(n->pos, to);
    n->moving = d > 0.4f && n->sunk <= 0.0f; // en el agua helada no se mueve (src/game/hazards_game.c)
    if (!n->moving) {
        ng_agent(n, n->pos, 0.0f, 0.0f, MEMBER_RADIUS); // quieto: que lo esquiven
        return;
    }
    float x0 = n->pos.x, z0 = n->pos.z;
    ng_step(n, &n->pos, to, MEMBER_RADIUS, speed, dt, NULL); // rodea lo que hay y esquiva (src/game/nav_game.h)
    terrain_wade_step(t, x0, z0, n->pos.y, &n->pos.x, &n->pos.z);
    n->pos.y = terrain_body_y(t, n->pos.x, n->pos.z, n->pos.y);
    float mx = n->pos.x - x0, mz = n->pos.z - z0;
    n->yaw = mx * mx + mz * mz > 1e-8f ? atan2f(mx, mz) : atan2f(to.x - n->pos.x, to.z - n->pos.z);
}

// Los que se quedan en el campamento (src/sim/squad.h): los soldados (y los guardias) hacen la
// ronda en el anillo y salen al encuentro de quien lo cruza; los demas corren a esconderse en
// las yurtas cuando hay enemigos o fieras cerca. Lejos del jugador, a menos frecuencia.
static float g_slow[TROOP_MAX]; // dt juntado de los lejanos
static void camp_member(Combat *cb, GameActions *ga, Troop *troop, Props *props, const Player *p, const Terrain *t, int k,
                        const TargetCand *foes, int nfoes, float dt, char *log, size_t len) {
    Npc *n = &ga->npcs[k];
    Member *m = &troop->members[k];
    n->alarm = fmaxf(0.0f, n->alarm - dt);
    int ci = m->camp;
    if (ci < 0 || ci >= CAMPS_MAX || !ga->camps[ci].used || ga_away(ga, m)) {
        n->guarding = n->sheltered = false;
        return;
    }
    if (dist2(n->pos, p->pos) > NPC_FAR) { // lejos: cada medio segundo, con el tiempo juntado
        if ((g_slow[k] += dt) < 0.5f) return;
        dt = g_slow[k];
    }
    g_slow[k] = 0.0f;
    const CampSite *c = &ga->camps[ci];
    Vector3 center = { c->x, n->pos.y, c->z };
    // De guardia: los soldados (y los guardias) sin otra tarea, y quien tenga un turno de guardia
    // (la ventana de pobladores, src/game/camp_game.c).
    const CampTask *task = camp_task_of(c, m->id);
    bool guard = task ? task->kind == TASK_GUARD
                      : (m->role == ROLE_SOLDIER || m->role == ROLE_GUARD) && c->guardian != m->id && n->project < 0 && n->job < 0;
    if (guard) {
        n->sheltered = false;
        n->alarm = 0.0f;
        if (!n->guarding) n->guarding = true, n->patrol_a = (float)k * 2.39996f, n->patrol_step = 0;
        int foe = squad_guard_intercept(n->pos.x, n->pos.z, c->x, c->z, foes, nfoes);
        float bd;
        int an = fg_threat_near(ga, n->pos, SQUAD_GUARD_REACT, &bd);
        if (an >= 0 && Vector2Distance((Vector2){ ga->animals[an].x, ga->animals[an].z }, (Vector2){ c->x, c->z }) > SQUAD_RING_MAX + 10.0f)
            an = -1; // la fiera aun no cruzo el anillo
        if (foe >= 0 || an >= 0) { // sale al encuentro
            Enemy *e = foe >= 0 ? &cb->enemies[foe] : NULL;
            if (an >= 0 && e && bd >= dist2(n->pos, e->pos)) an = -1;
            member_fight(cb, ga, troop, props, p, t, k, an >= 0 ? NULL : e, an, dt, log, len);
            return;
        }
        float px, pz; // la ronda: de punto en punto por el anillo
        squad_patrol_point(c->x, c->z, n->patrol_a, n->patrol_step, &px, &pz);
        Vector3 to = { px, 0.0f, pz };
        if (dist2(n->pos, to) < 1.5f) n->patrol_step++;
        npc_step(n, t, to, GUARD_WALK, dt);
        return;
    }
    n->guarding = false;
    // Pobladores: con enemigos (o fieras) cerca, a esconderse.
    bool beast = fg_threat_near(ga, center, SQUAD_ALARM, NULL) >= 0;
    if (squad_villager_alarm(n->pos.x, n->pos.z, c->x, c->z, foes, nfoes) || beast) {
        if (n->alarm <= 0.0f) n->hide_at = shelter_near(props, n->pos, c->x, c->z);
        n->alarm = 15.0f;
    }
    if (n->alarm <= 0.0f) {
        n->sheltered = false;
        return;
    }
    if (!n->sheltered) {
        npc_step(n, t, n->hide_at, 4.5f, dt);
        if (dist2(n->pos, n->hide_at) < 1.6f) n->sheltered = true, n->moving = false;
    }
    (void)log, (void)len;
}

static void update_companions(Combat *cb, GameActions *ga, Troop *troop, Props *props, const Player *p, const Terrain *t,
                              float dt, char *log, size_t len) {
    float healer = troop_healer_skill(troop);
    TargetCand foes[CB_MAX_ENEMIES];
    int nfoes = target_cands(cb, NULL, foes);
    for (int k = 0; k < troop->count && k < TROOP_MAX; k++) {
        Npc *n = &ga->npcs[k];
        Member *m = &troop->members[k];
        n->fight_anim = fmaxf(0.0f, n->fight_anim - dt);
        n->hurt_anim = fmaxf(0.0f, n->hurt_anim - dt);
        n->stagger = fmaxf(0.0f, n->stagger - dt);
        n->knock = fmaxf(0.0f, n->knock - dt);
        n->move_anim = fmaxf(0.0f, n->move_anim - dt);
        cb->comp_cd[k] = fmaxf(0.0f, cb->comp_cd[k] - dt);
        bool was_fighting = n->fighting;
        n->fighting = false;
        if (m->status != STATUS_ACTIVE) continue;
        bool calm = true; // sin enemigos en pie cerca: la pelea paso
        for (int j = 0; j < nfoes && calm && n->disarmed; j++)
            if (foes[j].alive && Vector2Distance((Vector2){ foes[j].x, foes[j].z }, (Vector2){ n->pos.x, n->pos.z }) < 25.0f) calm = false;
        if (n->disarmed && !was_fighting && calm) { // pasada la pelea: recoge la suya si quedo cerca, o saca otra
            int wp = weapon_on_ground(props, ga_gear_shown(props, ga->inv, squad_arms(m->role, m->champion >= 0, m->id).weapon), n->pos, REARM_RANGE);
            if (wp >= 0) props_remove(props, wp);
            n->disarmed = false;
        }
        if (!m->outfitted) outfit(m, troop);
        // Toda la tribu sangra y sana; en el campamento descansan.
        health_update(&m->health, &cb->rng, dt, !n->escort, healer);
        if (m->health.dead) {
            snprintf(log, len, T("%s murió de sus heridas. La tribu está de luto (moral -6)."), m->name);
            troop_mourn(troop, m->id, 6.0f);
            n->escort = false;
            continue;
        }
        if (m->health.down || n->member_id != m->id || n->knock > 0.0f) continue;
        if (!n->escort) { // en el campamento: guardias y pobladores
            camp_member(cb, ga, troop, props, p, t, k, foes, nfoes, dt, log, len);
            continue;
        }
        n->guarding = n->sheltered = false, n->alarm = 0.0f;
        // La escolta pelea segun la orden (src/sim/squad.h): atacar (al objetivo del jugador o al
        // mas cercano), defender (solo a quien se le acerca al jugador) o seguir sin pelear; herida,
        // se retira detras del jugador (src/game/hazards_game.c la lleva).
        SquadOrder order = (SquadOrder)ga->escort_order;
        SquadChoice ch = squad_escort_choose(order, n->pos.x, n->pos.z, p->pos.x, p->pos.z, fmaxf(0.0f, m->health.hp) / m->health.hp_max,
                                             foes, nfoes, cb->target_lock - 1);
        if (ch.retreat || order == ORDER_FOLLOW) continue;
        Enemy *best = ch.foe >= 0 ? &cb->enemies[ch.foe] : NULL;
        float best_d = best ? dist2(n->pos, best->pos) : order == ORDER_DEFEND ? SQUAD_DEFEND_RADIUS : SQUAD_ATTACK_RANGE;
        // Tambien las fieras que amenazan (defendiendo, solo las que llegan al jugador).
        float ad;
        int an = fg_threat_near(ga, order == ORDER_DEFEND ? p->pos : n->pos, best_d, &ad);
        if (an >= 0 && (!best || ad < dist2(n->pos, best->pos))) best = NULL;
        else an = -1;
        member_fight(cb, ga, troop, props, p, t, k, best, an, dt, log, len);
    }
}

// ----------------------------------------------------------------- vendajes
static Npc *npc_near(GameActions *ga, Troop *troop, const Player *p, float range, bool want_down, Member **out) {
    for (int k = 0; k < troop->count && k < TROOP_MAX && !g_cave; k++) { // adentro de una cueva no hay nadie de la tribu

        Npc *n = &ga->npcs[k];
        Member *m = &troop->members[k];
        if (m->status != STATUS_ACTIVE || n->member_id != m->id || dist2(n->pos, p->pos) > range) continue;
        if (want_down ? m->health.down : health_untreated(&m->health) > 0) {
            *out = m;
            return n;
        }
    }
    return NULL;
}

static void bandage(Combat *cb, GameActions *ga, Troop *troop, const Props *props, const Player *p, char *log, size_t len) {
    bool herbs = ig_count(ga, props, inv_p(p), HERBS_ID) > 0; // las hierbas que llevas (o el acopio, en el campamento)
    Member *m = NULL;
    // 1) Un companero abatido cerca: levantarlo (y vendarlo si hay hierbas).
    if (npc_near(ga, troop, p, 3.0f, true, &m)) {
        if (herbs) {
            ig_use(ga, props, inv_p(p), HERBS_ID, 1);
            health_treat(&m->health);
        }
        health_revive(&m->health);
        snprintf(log, len, herbs ? T("Levantas y vendas a %s.") : T("Levantas a %s, pero sin hierbas sigue sangrando."), m->name);
        return;
    }
    if (!herbs && ig_count(ga, props, inv_p(p), "utileria.consumible.unguento") <= 0) {
        snprintf(log, len, "%s", T("No llevas hierbas curativas (I: inventario)."));
        return;
    }
    // 2) Tus propias heridas: con ungüento (si llevas), mejor que con hierbas.
    if (health_untreated(&cb->player) > 0 && ig_count(ga, props, inv_p(p), "utileria.consumible.unguento") > 0) {
        ig_use(ga, props, inv_p(p), "utileria.consumible.unguento", 1);
        health_treat(&cb->player);
        cb->player.venom = 0.0f;
        cb->player.hp = fminf(cb->player.hp_max, cb->player.hp + cb->player.hp_max * 0.2f);
        snprintf(log, len, "%s", T("Te untas el ungüento: cierra las heridas y corta el veneno."));
        return;
    }
    if (health_untreated(&cb->player) > 0 && herbs) {
        ig_use(ga, props, inv_p(p), HERBS_ID, 1);
        int n = health_treat(&cb->player);
        snprintf(log, len, T("Te vendas %d herida%s con hierbas curativas."), n, n == 1 ? "" : "s");
        return;
    }
    // 3) Un companero herido cerca.
    if (herbs && npc_near(ga, troop, p, 3.0f, false, &m)) {
        ig_use(ga, props, inv_p(p), HERBS_ID, 1);
        health_treat(&m->health);
        snprintf(log, len, T("Vendas las heridas de %s."), m->name);
        return;
    }
    // 4) La fiebre de los espiritus del agua: las hierbas (src/game/water_game.c).
    if (wg_take_herbs(ga, props, inv_p(p), log, len)) return;
    snprintf(log, len, "%s", T("No hay heridas que vendar."));
}

static const Member *role_member(const Troop *troop, Role role) {
    for (int i = 0; i < troop->count; i++)
        if (troop->members[i].status == STATUS_ACTIVE && troop->members[i].role == role && !troop->members[i].health.down)
            return &troop->members[i];
    return NULL;
}

// ------------------------------------------------------------------ jugador
// La muerte: en el suelo quedan una calavera y unos huesos, y el jugador vuelve a su ultimo
// lugar de descanso (src/game/death_game.c), curado, sin lo que llevaba en las manos.
static void player_dies(Combat *cb, Player *p, GameActions *ga, Troop *troop, const Terrain *t, Vector3 camp_fire,
                        const char *why, char *log, size_t len) {
    dg_leave_remains(p->pos, p->yaw);
    if (ga->mounted >= 0) ga->animals[ga->mounted].ridden = false, ga->mounted = -1;
    p->pos = dg_rest_point(t, camp_fire);
    p->vy = 0.0f;
    cb->player.dead = false; // health_revive no levanta a un muerto
    health_treat(&cb->player);
    health_revive(&cb->player);
    cb->player.hp = fmaxf(cb->player.hp, 0.6f * cb->player.hp_max);
    cb->player.blood = fmaxf(cb->player.blood, 0.6f);
    cb->down_timer = 0.0f;
    cb->knock = 0.0f;
    ga->hands.carried[0] = '\0';
    troop_adjust_morale(troop, -8.0f);
    snprintf(log, len, T("%s Mueres. Vuelves en %s; tus huesos quedan donde caíste (moral -8)."), why, dg_rest_name());
}

static void update_player(Combat *cb, Player *p, GameActions *ga, Troop *troop, const Terrain *t, Vector3 camp_fire,
                          float dt, char *log, size_t len) {
    bool at_camp = !g_cave && dist2(p->pos, camp_fire) < CAMP_RADIUS; // adentro de una cueva, lejos del curandero
    float healer = at_camp ? troop_healer_skill(troop) : 0.0f;
    // Aguante (amuletos del ciervo y del oso): se sana como si alguien atendiera.
    // Vida maxima: 100 mas lo que den tatuajes y joyas (se conserva la proporcion al cambiar).
    float want = 100.0f * (1.0f + fmaxf(-0.5f, ig_stat(ga, STAT_HEALTH)));
    if (fabsf(cb->player.hp_max - want) > 0.05f) {
        cb->player.hp = cb->player.hp * want / cb->player.hp_max;
        cb->player.hp_max = want;
    }
    health_update(&cb->player, &cb->rng, dt, !p->moving, healer + ig_stat(ga, STAT_STAMINA_REGEN));
    // El ultimo aliento (src/sim/health.h): la primera vez sin vida (un golpe o la sangre), de rodillas; despues, en pie
    // hasta sanar; sin vida otra vez, cae muerto y vuelve a su lugar de descanso (player_dies).
    switch (last_breath_update(&cb->breath, &cb->player, dt)) {
    case BREATH_EV_KNEEL:
        player_unhorse(cb, ga); // herido de muerte a caballo: cae de la silla
        cb->blocking = cb->aiming = false, cb->knock = cb->charge_timer = cb->draw = 0.0f;
        renown_fall(&ga->renown); // caer corta la racha (D8)
        snprintf(log, len, "%s", T("Caes de rodillas: es tu último aliento. Nadie remata a quien está así; respira..."));
        break;
    case BREATH_EV_RISE: {
        const Member *helper = NULL; // la escolta, cerca: te venda al levantarte
        for (int k = 0; k < troop->count && k < TROOP_MAX && !helper; k++)
            if (ga->npcs[k].escort && troop->members[k].status == STATUS_ACTIVE && !troop->members[k].health.down &&
                dist2(ga->npcs[k].pos, p->pos) < 20.0f)
                helper = &troop->members[k];
        if (helper) health_treat(&cb->player);
        if (helper) snprintf(log, len, T("Te levantas con tu último aliento y %s te venda. Pegas más fuerte, pero vas más lento: sana antes de caer otra vez."), helper->name);
        else snprintf(log, len, "%s", T("Te levantas con tu último aliento: pegas más fuerte, pero vas más lento y te cansas antes. Sana antes de caer otra vez."));
        break;
    }
    case BREATH_EV_HEALED: snprintf(log, len, "%s", T("Te recuperas del último aliento: la vista se aclara."));
        break;
    case BREATH_EV_FALL:
        player_unhorse(cb, ga); // sin fuerzas, tambien de la silla
        cb->blocking = cb->aiming = false, cb->knock = cb->charge_timer = cb->draw = 0.0f;
        snprintf(log, len, "%s", T("Ya no te quedan fuerzas: caes."));
        break;
    case BREATH_EV_DEAD:
        renown_fall(&ga->renown);
        if (g_cave) { // adentro: cave_game lo saca a la boca y alli muere (cb_cave_died)
            g_death_pending = true;
            return;
        }
        player_dies(cb, p, ga, troop, t, camp_fire, T("Caíste sin haber sanado de tu último aliento."), log, len);
        return;
    default: break;
    }
    // El curandero del campamento atiende al jugador.
    cb->healer_timer -= dt;
    const Member *hm = role_member(troop, ROLE_HEALER);
    if (at_camp && hm && cb->healer_timer <= 0.0f && health_untreated(&cb->player) > 0) {
        health_treat(&cb->player);
        cb->healer_timer = 8.0f;
        snprintf(log, len, T("%s te venda las heridas."), hm->name);
    }
    // Las secuelas (la mordida del tiburon, docs/AGUA.md fase 5): no se curan solas; el curandero las trata de a
    // poco mientras estas en el campamento (el druida, de una vez: src/game/talents_game.c).
    static bool tending;
    if (at_camp && hm && cb->player.sequela > 0.0f) {
        if (!tending && !log[0]) snprintf(log, len, T("%s trata tus secuelas: quédate en el campamento hasta que ceda."), hm->name);
        tending = true;
        health_sequela_tend(&cb->player, dt);
        if (cb->player.sequela <= 0.0f) snprintf(log, len, T("%s terminó de tratar tus secuelas: vuelves a tener todo tu aguante."), hm->name);
    } else {
        tending = false;
    }
    cb->down_timer = cb->player.down ? cb->down_timer + dt : 0.0f; // cuanto lleva en el suelo (de rodillas o cayendo)
}

void cb_test_breath(Combat *cb, const char *what) {
    if (!what) return;
    if (!strcmp(what, "en_pie") || !strcmp(what, "muerte")) { // ya levantado con el ultimo aliento
        cb->breath.phase = BREATH_RISEN, cb->breath.timer = 0.0f;
        cb->player.hp = LAST_BREATH_HP * cb->player.hp_max, cb->player.blood = LAST_BREATH_BLOOD;
    }
    if (strcmp(what, "en_pie") != 0) cb->player.hp = 0.0f, cb->player.down = true; // sin vida: de rodillas (o cae muerto)
}

// Los cuatro botones con un arma de mano (o sin armas): H ataque (suelta pronto, golpe y combo;
// mantenida, golpe pesado), J parry, K bloqueo (lo lee cb_update), L carga con escudo o patada
// (a la carrera, con inercia). Cubriendose con escudo, H es golpe de escudo.
// H junto a un abatido: rematarlo. A la tribu le pesa segun sus rasgos (src/sim/troop.h).
static void player_finish(Combat *cb, Player *p, Troop *troop, Enemy *e, char *log, size_t len) {
    p->yaw = atan2f(e->pos.x - p->pos.x, e->pos.z - p->pos.z);
    cb->move = MOVE_FINISH + 1;
    cb->move_anim = 0.9f;
    cb->attack_anim = 0.45f;
    cb->attack_cd = move_def(MOVE_FINISH)->recovery;
    e->h.down = e->h.dead = true;
    e->state = EN_DEAD;
    e->corpse = CORPSE_SECONDS;
    bool seen = !g_cave; // adentro de una cueva la tribu no lo ve (se quedo afuera)
    if (seen) troop_finish_downed(troop);
    char who[48];
    lower_name(T(edef(e)->name), who, sizeof(who));
    if (seen) snprintf(log, len, T("Rematas al %s: deja botín (F). La tribu lo ve."), who);
    else snprintf(log, len, T("Rematas al %s: deja botín (F)."), who);
}

// F junto a un abatido: lo ata y lo toma prisionero; lo que llevaba queda en el suelo, como botin.
static bool g_capture_req;
static float g_capture_d = 1e9f; // al abatido mas cercano, en el ultimo cuadro
float cb_capture_dist(void) { return g_capture_d; }
void cb_request_capture(void) { g_capture_req = true; }

static void capture(Combat *cb, GameActions *ga, Troop *troop, Player *p, char *log, size_t len) {
    Enemy *e = downed_near(cb, p->pos, CB_DOWNED_REACH);
    if (!e) return;
    if (e->kind == ENEMY_LEGEND) { // al legendario vencido se le ofrece sumarse (src/game/leyendas_game.h): se suma o muere
        p->yaw = atan2f(e->pos.x - p->pos.x, e->pos.z - p->pos.z);
        int r = lg_vencido(ga, troop, ga->terrain, e->species, e->pos, atan2f(p->pos.x - e->pos.x, p->pos.z - e->pos.z), log, len);
        if (r > 0) horse_free(cb, e), e->used = false; // va con el jugador, con lo suyo
        else if (r == 0) e->h.down = e->h.dead = true, e->state = EN_DEAD, e->corpse = CORPSE_SECONDS; // deja su botin
        return;
    }
    const EnemyDef *def = edef(e);
    char name[NAME_LEN], who[48];
    lower_name(T(def->name), who, sizeof(who));
    snprintf(name, sizeof(name), "%s %d", T(def->name), troop->next_id);
    if (troop_take_prisoner(troop, name, 0) < 0) {
        snprintf(log, len, "%s", T("La tribu no tiene sitio para más gente."));
        return;
    }
    p->yaw = atan2f(e->pos.x - p->pos.x, e->pos.z - p->pos.z);
    cb->move = MOVE_GRAPPLE + 1;
    cb->move_anim = 0.6f;
    drop_loot(cb, ga, e, p, log, len);
    if (e->city > 0 && e->city <= SETTLEMENTS_MAX) city_lose_soldiers(&ga->cities[e->city - 1], 1); // un soldado menos en su ciudad
    if (e->punitive) ga->expedition_lost++; // uno menos en la expedicion de castigo
    horse_free(cb, e);
    e->used = false;
    snprintf(log, len, T("Atas al %s y lo tomas prisionero; lo que llevaba queda en el suelo (F)."), who);
}

// ¿Lleva una lanza (un arma de asta) en la mano del arma?
static bool lance_in_hand(const GameActions *ga) {
    return hands_out(&ga->hands, HAND_RIGHT) && weapon_stats(ga->hands.right.id).spear;
}

static void player_melee_input(Combat *cb, Player *p, GameActions *ga, Troop *troop, const Terrain *t, Props *props,
                               bool can_fight, float dt, char *log, size_t len) {
    bool shield = player_has_shield(ga);
    bool running = p->stance == STANCE_RUN && p->moving;
    bool h_press = input_action_pressed(KA_ATTACK) || g_hud_attack_press;
    bool h_down = input_action_down(KA_ATTACK) || g_hud_attack_down;
    // J: el parry (con la lanza ligera en la mano, J la arroja: player_javelin; con un rehen, lo empuja).
    bool parry_press = (input_action_pressed(KA_PARRY) || g_hud_parry) && (cb->hostage || !javelin_in_hand(ga));
    bool charge_press = input_action_pressed(KA_CHARGE) || g_hud_charge; // L
    if (!can_fight) {
        cb->v_hold = 0.0f;
        return;
    }
    bool ready = cb->attack_cd <= 0.0f;
    bool riding = ga->mounted >= 0;
    // Agarradera de un animal (MODE_GRAPPLE): con K mantenida, un toque de H apuñala al que te sujeta.
    if (h_press && cb->blocking && !cb->hostage && !riding && cb->attack_cd <= 0.0f && cb->charge_timer <= 0.0f &&
        fg_grapple_on_player(ga) >= 0) {
        player_move(cb, p, ga, t, props, MOVE_LIGHT, log, len);
        return;
    }
    // A caballo: con una lanza, L la pone en ristre (la carga); el parry, la carga con escudo y las
    // patadas, a pie.
    if (riding && charge_press && lance_in_hand(ga)) {
        if (cb->couch <= 0.0f && cb->couch_cd <= 0.0f) {
            cb->couch = LANCE_COUCH_SECONDS;
            snprintf(log, len, "%s", cb->pl_speed >= LANCE_MIN_SPEED ? T("¡Lanza en ristre!") : T("Lanza en ristre: ¡al galope (Mayús)!"));
        }
        return;
    }
    if (riding && ready && (parry_press || charge_press || (cb->blocking && h_press))) {
        snprintf(log, len, "%s", T("A caballo: golpe (H) y golpe pesado (mantener H); con una lanza, L la pone en ristre."));
        return;
    }
    // Con un rehen (las hojas): H lo ejecuta, J lo empuja y cae aturdido; L no hace nada (las manos
    // estan ocupadas).
    Enemy *hostage = hostage_of(cb);
    if (hostage) {
        if (ready && h_press) {
            player_backstab(cb, p, hostage, player_ring(ga), log, len);
            return;
        }
        if (ready && parry_press) {
            release_hostage(cb, p, true, log, len);
            cb->move = MOVE_KICK + 1, cb->move_anim = 0.45f, cb->attack_cd = 0.6f;
            return;
        }
        if (h_press || h_down || parry_press || charge_press) return;
    } else if (ready && !riding && h_press && cb->charge_timer <= 0.0f) {
        // H con la espalda ganada: ejecucion silenciosa.
        Enemy *b = back_open(cb, p);
        if (b) {
            player_backstab(cb, p, b, player_ring(ga), log, len);
            return;
        }
    }
    // H junto a un abatido, sin nadie en pie a tiro: rematarlo.
    if (ready && !riding && h_press && cb->charge_timer <= 0.0f) {
        Enemy *dn = downed_near(cb, p->pos, CB_DOWNED_REACH);
        float reach = weapon_stats(hands_attack_weapon(&ga->hands, 1, NULL)).reach;
        bool foe_up = enemy_in_front(cb, p->pos, p->yaw, reach + 0.3f, NULL);
        if (dn && !foe_up) {
            player_finish(cb, p, troop, dn, log, len);
            return;
        }
    }
    if (parry_press && cb->parry_cd <= 0.0f && cb->charge_timer <= 0.0f) {
        player_parry(cb, p, ga, props, log, len);
        return;
    }
    // L: con el escudo en el brazo, carga que empuja y arrolla al primero que encuentra delante; sin
    // el escudo (o con el a la espalda), patada.
    if (ready && charge_press && cb->charge_timer <= 0.0f) {
        if (shield) {
            cb->charge_timer = 0.7f;
            cb->charge_hit = false;
            cb->move = MOVE_SHIELD_CHARGE + 1;
            cb->move_anim = 0.7f;
            cb->attack_cd = move_def(MOVE_SHIELD_CHARGE)->recovery;
            player_stamina_spend(0.12f);
        } else {
            player_move(cb, p, ga, t, props, running ? MOVE_RUN_KICK : MOVE_KICK, log, len);
        }
        return;
    }
    if (cb->charge_timer > 0.0f) {
        cb->charge_timer -= dt;
        // La carga lleva al jugador hacia adelante aunque no camine.
        float x0 = p->pos.x, z0 = p->pos.z, step = 5.5f * dt;
        p->pos.x += sinf(p->yaw) * step, p->pos.z += cosf(p->yaw) * step;
        dry_step(t, x0, z0, &p->pos.x, &p->pos.z);
        float d;
        Enemy *e = cb->charge_hit ? NULL : enemy_in_front(cb, p->pos, p->yaw, 1.6f, &d);
        if (e) {
            Fighter me = fighter_player(cb, p, ga, e->pos), foe = fighter_enemy(e, p->pos);
            MeleeResult r = melee_resolve(MOVE_SHIELD_CHARGE, &me, &foe, "", 1, &cb->rng);
            melee_sound(&r, MOVE_SHIELD_CHARGE, "", e->pos);
            hit_enemy(cb, e, MOVE_SHIELD_CHARGE, &r, props, 0, log, len);
            cb->charge_hit = true;
        }
        return;
    }
    if (!ready) return;
    if (cb->blocking && shield && h_press) { // cubierto con el escudo, el ataque es un golpe de escudo
        player_move(cb, p, ga, t, props, MOVE_SHIELD_BASH, log, len);
        return;
    }
    if (cb->blocking) {
        cb->v_hold = 0.0f;
        return;
    }
    // H: suelta pronto, golpe (combo); mantenida, golpe pesado.
    if (h_press) cb->v_hold = 0.001f;
    if (cb->v_hold > 0.0f && h_down) cb->v_hold += dt;
    if (cb->v_hold > 0.0f && !h_down) {
        player_move(cb, p, ga, t, props, cb->v_hold >= 0.45f ? MOVE_HEAVY : MOVE_LIGHT, log, len);
        cb->v_hold = 0.0f;
    }
}

// Al galope, el caballo arrolla al que este delante (salvo otro jinete, que aguanta mejor).
static void trample(Combat *cb, Player *p, GameActions *ga, Props *props, char *log, size_t len) {
    float d;
    Enemy *e = enemy_in_front(cb, p->pos, ga->animals[ga->mounted].yaw, 1.8f, &d); // delante del caballo, no del jinete
    if (!e || e->knock > 0.0f) return;
    float k = mounted_momentum(cb->pl_speed);
    MeleeResult r = { .landed = true, .damage = 10.0f * k, .wound = WOUND_BRUISE };
    r.knocked_down = !e->mounted || rng_float(&cb->rng) < 0.3f;
    r.staggered = !r.knocked_down;
    char who[48];
    lower_name(T(edef(e)->name), who, sizeof(who));
    hit_enemy(cb, e, MOVE_RUN_KICK, &r, props, 0, NULL, 0);
    if (e->state == EN_DEAD) snprintf(log, len, T("Arrollas al %s con el caballo: queda en el suelo. Deja botín (F)."), who);
    else if (e->state == EN_DOWN) snprintf(log, len, T("Arrollas al %s con el caballo: queda abatido."), who);
    else snprintf(log, len, T("¡Arrollas al %s con el caballo!"), who);
    if (e->target < 0) e->target = 0;
    cb->trample_cd = 1.2f;
}

// El siguiente en la linea de la carga: de pie, delante de from (en el rumbo) a menos de depth m,
// y que no este en hit (los ya alcanzados).
static Enemy *next_in_line(Combat *cb, Vector3 from, float heading, float depth, Enemy *const *hit, int nhit) {
    Enemy *best = NULL;
    float bd = depth;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *e = &cb->enemies[i];
        bool done = false;
        for (int j = 0; j < nhit; j++) done |= hit[j] == e;
        if (done || !standing(e)) continue;
        float d = dist2(from, e->pos);
        if (d < bd && facing_to(from, heading, e->pos) > 0.5f) bd = d, best = e;
    }
    return best;
}

// La lanza en ristre (L a caballo): al galope, el primero que este delante del caballo recibe el
// golpe con todo el peso de la carrera (src/sim/riding.h); casi siempre cae. Un golpe por carga.
// La lanza pesada derriba mas y rompe la formacion: sigue en los que esten detras, en la linea.
static void lance_charge(Combat *cb, Player *p, GameActions *ga, const Terrain *t, Props *props, char *log, size_t len) {
    float speed = cb->pl_speed;
    if (speed < LANCE_MIN_SPEED) return;
    float heading = ga->animals[ga->mounted].yaw;
    const char *weapon = ga->hands.right.id;
    WeaponStats w = weapon_stats(weapon);
    float reach = w.reach + MOUNT_REACH + 0.6f, d, ad;
    Enemy *e = enemy_in_front(cb, p->pos, heading, reach, &d);
    int an = fg_melee_target(ga, t, p->pos, heading, reach, &ad);
    if (!e && an < 0) return;
    cb->couch = 0.0f, cb->couch_cd = 2.0f, cb->attack_cd = 0.8f;
    cb->trample_cd = fmaxf(cb->trample_cd, 1.2f); // el golpe ya fue la lanza: el caballo no arrolla enseguida
    cb->move = MOVE_HEAVY + 1, cb->move_anim = 0.45f, cb->attack_anim = 0.4f;
    ga->pl_spear = true;
    if (an >= 0 && (!e || ad < d)) { // un animal: la caza a caballo
        fg_hurt(ga, an, lance_charge_damage(w.damage, speed) * (1.0f + ig_stat(ga, STAT_MELEE)), w.wound, PART_RANDOM, 0, log, len);
        return;
    }
    Fighter me = fighter_player(cb, p, ga, e->pos), foe = fighter_enemy(e, p->pos);
    me.strength *= lance_charge_damage(1.0f, speed) * player_attack_scale(cb) * (1.0f + ig_stat(ga, STAT_MELEE));
    MeleeResult r = melee_resolve(MOVE_HEAVY, &me, &foe, weapon, 1, &cb->rng);
    melee_sound(&r, MOVE_HEAVY, weapon, e->pos);
    bool heavy = w.mounted_only; // la lanza pesada
    if (r.landed) r.knocked_down = rng_float(&cb->rng) < (heavy ? heavy_lance_knock(speed, r.blocked) : lance_charge_knock(speed, r.blocked));
    char who[48];
    lower_name(T(edef(e)->name), who, sizeof(who));
    hit_enemy(cb, e, MOVE_HEAVY, &r, props, 0, NULL, 0);
    if (e->target < 0) e->target = 0;
    // Rompe la formacion: la carga sigue de largo, cada vez con la mitad de fuerza.
    Enemy *hit[1 + HEAVY_LANCE_BREAK] = { e };
    int nhit = 1;
    for (int j = 0; heavy && r.landed && !r.blocked && j < HEAVY_LANCE_BREAK; j++) {
        Enemy *n = next_in_line(cb, hit[nhit - 1]->pos, heading, HEAVY_LANCE_DEPTH, hit, nhit);
        if (!n) break;
        Fighter me2 = me, foe2 = fighter_enemy(n, p->pos);
        me2.strength *= 1.0f / (float)(2 << j); // la mitad, la cuarta parte
        MeleeResult r2 = melee_resolve(MOVE_HEAVY, &me2, &foe2, weapon, 1, &cb->rng);
        melee_sound(&r2, MOVE_HEAVY, weapon, n->pos);
        if (r2.landed) r2.knocked_down = rng_float(&cb->rng) < heavy_lance_knock(speed, r2.blocked) * (0.8f - 0.2f * (float)j);
        hit_enemy(cb, n, MOVE_HEAVY, &r2, props, 0, NULL, 0);
        if (n->target < 0) n->target = 0;
        hit[nhit++] = n;
    }
    if (nhit > 1) snprintf(log, len, T("¡La lanza pesada rompe la formación! Alcanzas a %d de una sola carga."), nhit);
    else if (!r.landed) snprintf(log, len, T("El %s esquiva la lanza."), who);
    else if (e->state == EN_DEAD) snprintf(log, len, T("¡Carga con lanza! Atraviesas al %s. Deja botín (F)."), who);
    else if (r.blocked && !r.knocked_down) snprintf(log, len, T("El %s para la lanza con el escudo."), who);
    else if (r.knocked_down) snprintf(log, len, T("¡Carga con lanza! El %s cae al suelo."), who);
    else snprintf(log, len, T("¡Carga con lanza! Alcanzas al %s."), who);
}

static int g_test_hold; // prueba (--montado parto): cuadros que se mantiene H antes de soltar

bool cb_test_ride(Combat *cb, GameActions *ga, Player *p, const Terrain *t, const char *what, char *log, size_t len) {
    int i = fg_spawn_one(ga, SPECIES_HORSE, p->pos.x, p->pos.z, p->yaw);
    if (i < 0) return false;
    Animal *a = &ga->animals[i];
    a->state = ANIMAL_SADDLED, a->ridden = true, a->yaw = p->yaw;
    ga->mounted = i;
    Vector3 f = { sinf(p->yaw), 0.0f, cosf(p->yaw) };
    bool heavy = !strcmp(what, "pesada"), lance = heavy || !strcmp(what, "lanza"), parthian = !strcmp(what, "parto");
    if (lance || parthian) {
        const char *id = heavy ? "arma.larga.lanza_pesada" : lance ? "arma.larga.lanza" : "arma.distancia.arco_compuesto";
        hands_equip(&ga->hands, inventory_find(ga->inv, id), HAND_RIGHT);
        ga->hands.sheathed = false;
        float k = lance ? 18.0f : -7.0f; // delante, o detras (a tiro: el objetivo se pierde a 25 m)
        Enemy *e = spawn_enemy(cb, ENEMY_BANDIT, (Vector3){ p->pos.x + f.x * k, 0.0f, p->pos.z + f.z * k }, t);
        for (int j = 1; heavy && j <= HEAVY_LANCE_BREAK; j++) // pesada: una fila de bandidos, uno tras otro
            spawn_enemy(cb, ENEMY_BANDIT, (Vector3){ p->pos.x + f.x * (k + 2.2f * (float)j), 0.0f, p->pos.z + f.z * (k + 2.2f * (float)j) }, t);
        if (e && parthian) cb->target_lock = (int)(e - cb->enemies) + 1;
        if (lance) cb->couch = LANCE_COUCH_SECONDS;
        else g_test_hold = 16;
    }
    if (!strcmp(what, "agotado")) a->stamina = 0.02f;
    snprintf(log, len, T("Montaste el %s (%s)."), T(species_def(a->species)->name), fg_traits_text(a));
    return true;
}

// Prueba (--choque): un bandido con su sable a un paso, que va a por el jugador; el jugador, con el suyo fuera, golpea
// cuando al golpe del bandido le falta poco para caer (cb_update): los aceros chocan.
void cb_test_clash(Combat *cb, GameActions *ga, Player *p, const Terrain *t) {
    hands_equip(&ga->hands, inventory_find(ga->inv, "arma.corta.sable"), HAND_RIGHT);
    ga->hands.sheathed = false;
    Vector3 f = { sinf(p->yaw), 0.0f, cosf(p->yaw) };
    Enemy *e = spawn_enemy(cb, ENEMY_BANDIT, (Vector3){ p->pos.x + f.x * 1.4f, 0.0f, p->pos.z + f.z * 1.4f }, t);
    if (!e) return;
    e->state = EN_CHASE, e->target = 0, e->alert = 30.0f, e->cooldown = 0.6f;
    e->yaw = atan2f(p->pos.x - e->pos.x, p->pos.z - e->pos.z);
    g_test_clash = true;
}

int cb_test_clash_seen(void) { return g_test_clash_seen; }

void cb_test_arms(Combat *cb, GameActions *ga, Player *p, const Terrain *t, Props *props, const char *how, char *log, size_t len) {
    Vector3 f = { sinf(p->yaw), 0.0f, cosf(p->yaw) }, s = { f.z, 0.0f, -f.x };
    if (!strcmp(how, "suelo")) { // tendidos en el suelo (props_draw)
        static const char *const IDS[4] = { "arma.corta.sable", "arma.larga.lanza", "escudo.mano.umbo", "arma.larga.alabarda" };
        for (int k = 0; k < 4; k++) {
            float x = p->pos.x + f.x * 3.0f + s.x * ((float)k - 1.5f) * 1.1f, z = p->pos.z + f.z * 3.0f + s.z * ((float)k - 1.5f) * 1.1f;
            props_add(props, IDS[k], (Vector3){ x, terrain_height(t, x, z), z }, p->yaw + 0.5f * (float)k);
        }
        return;
    }
    if (!strcmp(how, "lanza")) { // una lanza a 1 m: F la levanta (antes, mas de 1,2 m no se levantaba) y va atada a la mochila
        float x = p->pos.x + f.x * 1.0f, z = p->pos.z + f.z * 1.0f;
        props_add(props, "arma.larga.lanza", (Vector3){ x, terrain_height(t, x, z), z }, p->yaw + 1.2f);
        return;
    }
    hands_equip(&ga->hands, inventory_find(ga->inv, "arma.corta.sable"), HAND_RIGHT);
    ga->hands.sheathed = false;
    if (!strcmp(how, "desarmado")) { // el sable se le cae al jugador (como con una parada muy buena): F lo recoge
        if (player_drop_weapon(ga, props, p->pos)) snprintf(log, len, "%s", T("Tu arma cae al suelo (F para recogerla)."));
        return;
    }
    float face = atan2f(-f.x, -f.z); // hacia el jugador
    if (!strcmp(how, "bruto")) {
        int i = cb_spawn_brute(cb, t, 3, p->pos.x + f.x * 4.5f, p->pos.z + f.z * 4.5f, face); // el de bronce: la alabarda
        if (i >= 0) cb->enemies[i].state = EN_CHASE, cb->enemies[i].target = 0, cb->enemies[i].alert = 30.0f, cb->enemies[i].cooldown = 30.0f;
        return;
    }
    if (!strcmp(how, "perfecta")) {
        Enemy *e = spawn_enemy(cb, ENEMY_BANDIT, (Vector3){ p->pos.x + f.x * 1.4f, 0.0f, p->pos.z + f.z * 1.4f }, t);
        if (!e) return;
        e->state = EN_CHASE, e->target = 0, e->alert = 30.0f, e->armed = true, e->yaw = face;
        e->windup = 0.04f, e->windup_move = MOVE_LIGHT + 1; // a 40 ms de caer: la parada perfecta
        player_parry(cb, p, ga, props, log, len);
        e->cooldown = 30.0f;
        return;
    }
    static const EnemyKind KINDS[3] = { ENEMY_BANDIT, ENEMY_SOLDIER, ENEMY_HEAVY_INFANTRY };
    for (int k = 0; k < 3; k++) { // en guardia, de frente, sin golpear todavia
        float side = ((float)k - 1.0f) * 1.8f, x = p->pos.x + f.x * 3.2f + s.x * side, z = p->pos.z + f.z * 3.2f + s.z * side;
        Enemy *e = spawn_enemy(cb, KINDS[k], (Vector3){ x, 0.0f, z }, t);
        if (!e) continue;
        e->state = EN_CHASE, e->target = 0, e->alert = 30.0f, e->cooldown = 30.0f, e->armed = true, e->yaw = face;
        e->shield = enemy_def(KINDS[k])->shield != NULL;
    }
}

void cb_test_down_legend(Combat *cb, Player *p, const Terrain *t) {
    Enemy *best = NULL;
    float bd = 1e9f;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        Enemy *e = &cb->enemies[i];
        if (standing(e) && e->kind == ENEMY_LEGEND && dist2(e->pos, p->pos) < bd) bd = dist2(e->pos, p->pos), best = e;
    }
    if (!best) return;
    best->h.down = true;
    best->state = EN_CHASE; // el neutral tambien
    enemy_down_check(cb, best);
    float a = best->yaw;
    p->pos.x = best->pos.x + sinf(a) * 1.2f, p->pos.z = best->pos.z + cosf(a) * 1.2f;
    p->pos.y = t ? terrain_height(t, p->pos.x, p->pos.z) : p->pos.y;
    p->yaw = a + PI;
}

void cb_test_fall(Combat *cb, const Player *p, const Terrain *t, bool kill) {
    static int rider = -1;
    if (!kill) { // un jinete a 16 m delante, que viene al galope
        Vector3 f = { sinf(p->yaw), 0.0f, cosf(p->yaw) };
        Enemy *e = spawn_enemy(cb, ENEMY_RIDER, (Vector3){ p->pos.x + f.x * 16.0f, 0.0f, p->pos.z + f.z * 16.0f }, t);
        if (!e) return;
        e->state = EN_CHASE, e->target = 0, e->alert = 30.0f, e->cooldown = 5.0f;
        e->yaw = e->ride_yaw = atan2f(p->pos.x - e->pos.x, p->pos.z - e->pos.z);
        rider = (int)(e - cb->enemies);
        return;
    }
    Enemy *e = rider >= 0 ? &cb->enemies[rider] : NULL;
    if (!e || !e->used || !e->mounted) return;
    e->h.dead = true; // herido de muerte: cae de la silla
    enemy_down_check(cb, e);
}

static char g_hint[96]; // lo que se puede hacer ahi (junto a un abatido, con la espalda ganada...)
static bool g_bandage_req; // vendar pedido desde el HUD
void cb_request_bandage(void) { g_bandage_req = true; }

// Un clic corto, izquierdo o derecho, cambia de objetivo como Ctrl+Q/Ctrl+E (v0.14.0), con cualquier
// arma: el izquierdo pasa al de la izquierda y el derecho al de la derecha; sin objetivo, elige al de
// delante. Teclado, raton y dedo hacen lo mismo. Cuenta al soltar; no cuenta si empezo sobre el HUD,
// si se arrastro (la camara, con el raton o el dedo) ni si se mantuvo (target_click, sim/targeting.h).
// Lo arrastrado se mide en la pantalla virtual desde donde se apreto: en Android, GetMouseDelta no
// vuelve a cero entre un toque y otro.
#define TCLICK_DRAG 4.0f // pixeles virtuales (640x360)
static float g_tclick_held[2];
static Vector2 g_tclick_from[2];
static bool g_tclick_live[2], g_tclick_moved[2];

static void mouse_target_clicks(Combat *cb, const GameActions *ga, const Terrain *t, const Player *p, float dt, char *log, size_t len) {
    Vector2 at = ui_pointer();
    for (int b = 0; b < 2; b++) {
        int btn = b == 0 ? MOUSE_BUTTON_LEFT : MOUSE_BUTTON_RIGHT;
        if (IsMouseButtonPressed(btn)) {
            g_tclick_live[b] = !hud_pointer_over();
            g_tclick_held[b] = 0.0f;
            g_tclick_from[b] = at;
            g_tclick_moved[b] = false;
        }
        if (!g_tclick_live[b]) continue;
        bool up = IsMouseButtonReleased(btn);
        if (IsMouseButtonDown(btn)) g_tclick_held[b] += dt;
        if (Vector2Distance(at, g_tclick_from[b]) > TCLICK_DRAG) g_tclick_moved[b] = true;
        if (b == 1 && IsMouseButtonDown(btn) && !input_right_hold()) g_tclick_moved[b] = true; // ya gira la camara
        if (target_click(g_tclick_held[b], g_tclick_moved[b], up, false) == TCLICK_SELECT)
            cb_cycle_target(cb, ga, t, p, b == 0 ? TARGET_LEFT : TARGET_RIGHT, log, len);
        if (up) g_tclick_live[b] = false;
    }
}

void cb_update(Combat *cb, Player *p, GameActions *ga, Troop *troop, Props *props, const Terrain *t, Vector3 camp_fire,
               bool input_ok, bool night, bool winter, float cam_yaw, float cam_pitch, float dt, char *log, size_t log_len) {
    float time = (float)GetTime();
    if (g_death_pending && !g_cave) { // cayo muerto adentro de una cueva (D8): muere aqui, en la boca
        g_death_pending = false;
        player_dies(cb, p, ga, troop, t, camp_fire, T("Caíste sin haber sanado de tu último aliento."), log, log_len);
    }
    cb->attack_cd = fmaxf(0.0f, cb->attack_cd - dt);
    cb->attack_anim = fmaxf(0.0f, cb->attack_anim - dt);
    cb->hit_anim = fmaxf(0.0f, cb->hit_anim - dt);
    cb->reload = fmaxf(0.0f, cb->reload - dt);
    cb->combo_timer = fmaxf(0.0f, cb->combo_timer - dt);
    cb->move_anim = fmaxf(0.0f, cb->move_anim - dt);
    cb->stagger = fmaxf(0.0f, cb->stagger - dt);
    cb->parry_cd = fmaxf(0.0f, cb->parry_cd - dt);
    cb->exposed = fmaxf(0.0f, cb->exposed - dt);
    cb->guard_break = fmaxf(0.0f, cb->guard_break - dt);
    g_throw_anim = fmaxf(0.0f, g_throw_anim - dt);
    clash_tick(dt);
    player_fall_step(p, t, dt); // cayendo de la montura
    if (cb->knock > 0.0f && (cb->knock -= dt) <= 0.0f && !cb->player.down) snprintf(log, log_len, "%s", T("Te levantas."));
    cb->knock = fmaxf(0.0f, cb->knock);
    // Velocidad real (para la inercia a caballo); un salto grande es un viaje, no una carrera.
    float moved = dist2(p->pos, cb->last_pos);
    cb->pl_speed = dt > 0.0f && moved < 5.0f ? Lerp(cb->pl_speed, moved / dt, fminf(1.0f, dt * 8.0f)) : 0.0f;
    cb->last_pos = p->pos;
    cb->trample_cd = fmaxf(0.0f, cb->trample_cd - dt);
    cb->couch_cd = fmaxf(0.0f, cb->couch_cd - dt);
    if (cb->couch > 0.0f) { // la lanza en ristre: se baja sola al rato, al desmontar o sin lanza
        if (ga->mounted < 0 || cb->player.down || !lance_in_hand(ga)) cb->couch = 0.0f;
        else if ((cb->couch -= dt) > 0.0f) lance_charge(cb, p, ga, t, props, log, log_len);
        else cb->couch = 0.0f;
    }
    if (ga->mounted >= 0 && cb->pl_speed > GALLOP_SPEED && cb->trample_cd <= 0.0f && !cb->player.down && cb->couch <= 0.0f)
        trample(cb, p, ga, props, log, log_len);
    for (int i = 0; i < cb->loose_n; i++) // los caballos de los jinetes derribados quedan sueltos, donde quedaron
        fg_spawn_one(ga, SPECIES_HORSE, cb->loose_horse[i].x, cb->loose_horse[i].z, cb->loose_yaw[i]);
    cb->loose_n = 0;
    bool can_act = input_ok && !cb->player.down && !ga->climbing && cb->knock <= 0.0f;
    if (g_test_hold > 0) g_hud_attack_down = --g_test_hold > 0; // prueba: H mantenida, y suelta
    const RangedDef *rd = drawn_ranged(ga);
    // Abatidos: F junto a uno lo toma prisionero (src/game/actions_game.c lo pide); el aviso de teclas.
    {
        Enemy *dn = downed_near(cb, p->pos, 1e9f);
        g_capture_d = dn ? dist2(dn->pos, p->pos) : 1e9f;
        if (g_capture_req && input_ok) capture(cb, ga, troop, p, log, log_len);
        g_capture_req = false;
        g_hint[0] = '\0';
        if (g_capture_d <= CB_DOWNED_REACH + 0.8f && ga->mounted < 0)
            snprintf(g_hint, sizeof(g_hint), "%s",
                     dn->kind == ENEMY_LEGEND ? T("Abatido: F le ofreces sumarse a la tribu · H lo remata") : T("Abatido: F lo toma prisionero · H lo remata"));
    }
    // El objetivo se pierde a TARGET_RANGE o si muere; O pasa al siguiente (Mayus+O, al anterior).
    keep_target(cb, ga, t, p, dt);
    if (input_ok) mouse_target_clicks(cb, ga, t, p, dt, log, log_len);
    // Con objetivo, el personaje lo mira siempre y camina de costado (las hojas); corriendo, a caballo
    // o trepando, no.
    Vector3 tp;
    if (target_pos(cb, ga, t, &tp) && ga->mounted < 0 && !ga->climbing && !(p->stance == STANCE_RUN && p->moving))
        p->yaw = atan2f(tp.x - p->pos.x, tp.z - p->pos.z);
    const Animal *ta = locked_animal(cb, ga);
    ga_set_target_animal(ta ? (int)(ta - ga->animals) : -1); // el lazo lo busca primero
    int req = ga_take_target_request();
    if (req && input_ok) cb_cycle_target(cb, ga, t, p, req, log, log_len);
    // Ctrl sola (apretada y soltada sin otra tecla: Ctrl+Q, Ctrl+P o Ctrl+H no cuentan): sin objetivo,
    // elige al de delante; con objetivo, lo suelta.
    if (input_ctrl_tapped() && input_ok) {
        if (cb->target_lock) {
            cb->target_lock = 0;
            snprintf(log, log_len, "%s", T("Sueltas el objetivo."));
        } else {
            cb_cycle_target(cb, ga, t, p, TARGET_RIGHT, log, log_len);
        }
    }
    // Q/E: cambiar objetivo (izquierda/derecha)
    if (input_action_pressed(KA_TARGET_LEFT) && input_ok) cb_cycle_target(cb, ga, t, p, TARGET_LEFT, log, log_len);
    if (input_action_pressed(KA_TARGET_RIGHT) && input_ok) cb_cycle_target(cb, ga, t, p, TARGET_RIGHT, log, log_len);
    // K (mantenida): cubrirse. Con escudo, de frente; sin escudo, con el arma de mano. Los dos cansan: sostener la
    // guardia gasta aguante y cada golpe parado, segun su fuerza (src/sim/melee.h, melee_guard_cost). Sin aguante la
    // guardia cae (el golpe le aparta el escudo) y no vuelve hasta recobrar el aire. A distancia, K baja el arma y solo
    // cubre el escudo.
    bool shield = player_has_shield(ga);
    bool melee_weapon = !rd && hands_attack_weapon(&ga->hands, 1, NULL)[0] != '\0';
    bool guard_key = input_action_down(KA_BLOCK) || g_hud_block;
    int grappled = fg_grapple_on_player(ga);
    bool was_blocking = cb->blocking;
    // Agarrado por un animal: K cubre aunque no lleves arma en la mano (se forcejea con el brazo).
    cb->blocking = can_act && guard_key && (grappled >= 0 || !ga->hands.sheathed) && cb->stagger <= 0.0f && cb->exposed <= 0.0f &&
                   !cb->hostage && cb->guard_break <= 0.0f && (shield || melee_weapon || grappled >= 0) && !player_winded();
    if (was_blocking && guard_key && player_winded() && !cb->player.down) { // el brazo ya no aguanta: la guardia cae
        cb->blocking = false;
        cb->guard_break = GUARD_BREAK_SECONDS;
        cb->stagger = fmaxf(cb->stagger, GUARD_BREAK_SECONDS);
        snprintf(log, log_len, "%s", shield ? T("Se te cansa el brazo: el escudo baja y quedas sin guardia (recobra el aliento).")
                                           : T("Se te cansa el brazo: bajas el arma y quedas sin guardia (recobra el aliento)."));
    }
    player_stamina_guard(cb->blocking);
    // G: agarrar por la espalda (rehen) o soltarlo. Un golpe fuerte, caer o montar lo sueltan.
    Enemy *back = !cb->hostage && ga->mounted < 0 ? back_open(cb, p) : NULL;
    g_back = back ? (int)(back - cb->enemies) + 1 : 0;
    bool grab = (input_action_pressed(KA_GRAB) || g_hud_grab) && input_ok;
    if (cb->hostage && (g_jolt || cb->knock > 0.0f || cb->player.down || ga->mounted >= 0 || !hostage_of(cb))) {
        bool had = hostage_of(cb) != NULL;
        release_hostage(cb, p, false, NULL, 0);
        if (had) snprintf(log, log_len, "%s", ga->mounted >= 0 ? T("Sueltas al rehén para montar.") : T("¡Con el golpe se te escapa el rehén!"));
    } else if (grab && cb->hostage) {
        release_hostage(cb, p, false, log, log_len);
    } else if (grab && back && can_act && !rd) {
        take_hostage(cb, p, back, log, log_len);
    } else if (grab) {
        snprintf(log, log_len, "%s", rd ? T("Con un arma a distancia en las manos no puedes agarrar a nadie.")
                                        : T("G agarra por la espalda (sin que te vean, o a uno aturdido). La mochila va con Mayús+G."));
    }
    g_jolt = false;
    if (grappled >= 0 && !cb->player.down && can_act) {
        char who[48];
        lower_name(T(species_def(ga->animals[grappled].species)->name), who, sizeof(who));
        snprintf(g_hint, sizeof(g_hint), T("¡Un %s te agarra! K: cubrirte · H: apuñalarlo"), who);
    } else if (cb->hostage) snprintf(g_hint, sizeof(g_hint), "%s", T("Rehén: G lo suelta · H lo ejecuta · J lo empuja"));
    else if (back) snprintf(g_hint, sizeof(g_hint), "%s", T("Por la espalda: H lo ejecuta en silencio · G lo toma de rehén"));
    if (rd && can_act && input_action_pressed(KA_LIGHT_ARROW)) light_arrow(cb, ga, rd, log, log_len);
    if (cb->arrow_lit) {
        cb->arrow_lit_timer -= dt;
        if (ga->raining || cb->arrow_lit_timer <= 0.0f || !rd) {
            cb->arrow_lit = false;
            snprintf(log, log_len, "%s", ga->raining ? T("La lluvia apaga la flecha.") : T("La flecha encendida se apagó."));
        }
    }
    if (rd) {
        if (guard_key && can_act) {
            cb->aiming = false, cb->draw = 0.0f; // J baja el arma
            // Agarradera con el arma a distancia en las manos: K + H apuñala al que te sujeta.
            if (grappled >= 0 && (input_action_pressed(KA_ATTACK) || g_hud_attack_press) && cb->attack_cd <= 0.0f &&
                cb->stagger <= 0.0f && ga->mounted < 0)
                player_move(cb, p, ga, t, props, MOVE_LIGHT, log, log_len);
        } else {
            player_ranged(cb, p, ga, props, rd, can_act && cb->exposed <= 0.0f && !cb->hostage, cam_yaw, cam_pitch, dt, log, log_len);
        }
        // K con el arma a distancia: patada.
        bool kick = input_action_pressed(KA_CHARGE) || g_hud_charge;
        if (kick && can_act && cb->attack_cd <= 0.0f && cb->stagger <= 0.0f && ga->mounted < 0)
            player_move(cb, p, ga, t, props, MOVE_KICK, log, log_len);
    } else {
        // J con la lanza ligera en la mano: arrojarla, como una flecha; mientras se prepara, ni golpe ni parry.
        const RangedDef *jd = cb->hostage ? NULL : javelin_in_hand(ga);
        if (jd) player_javelin(cb, p, ga, props, jd, can_act && cb->stagger <= 0.0f && cb->exposed <= 0.0f && !cb->blocking, cam_yaw,
                               cam_pitch, dt, log, log_len);
        else cb->aiming = g_hud_throw = false;
        // Golpear, parar o cargar desde la cobertura te saca de ella (A4).
        if (p->covered && (input_action_pressed(KA_ATTACK) || input_action_pressed(KA_PARRY) || input_action_pressed(KA_CHARGE) ||
                           g_hud_attack_press || g_hud_parry || g_hud_charge))
            p->covered = p->peeking = false;
        if (!cb->aiming)
            player_melee_input(cb, p, ga, troop, t, props, can_act && cb->stagger <= 0.0f && cb->exposed <= 0.0f, dt, log, log_len);
        // Prueba (--choque): golpea cuando al golpe del bandido le falta poco para caer.
        for (int i = 0; g_test_clash && !g_test_clash_seen && can_act && cb->attack_cd <= 0.0f && i < CB_MAX_ENEMIES; i++) {
            Enemy *e = &cb->enemies[i];
            if (!standing(e) || e->target != 0 || e->windup <= 0.0f || e->windup > 0.12f) continue;
            player_move(cb, p, ga, t, props, MOVE_LIGHT, log, log_len);
            break;
        }
    }
    // Asomado con el arco: al dejar de apuntar (la flecha suelta), vuelves a cubrirte si sigues junto al
    // obstaculo (A4).
    if (p->peeking && !cb->aiming) {
        p->peeking = false;
        if (dist2(p->pos, p->cover_pos) < p->cover_radius + 1.2f) p->covered = true;
    }
    if (p->covered && !g_hint[0])
        snprintf(g_hint, sizeof(g_hint), "%s", rd ? T("A cubierto: H te asoma para tirar · C o moverte: salir") : T("A cubierto: C o moverte: salir"));
    if (input_ok && (input_action_pressed(KA_BANDAGE) || g_bandage_req)) bandage(cb, ga, troop, props, p, log, log_len);
    g_bandage_req = false;
    if (input_ok && input_debug() && IsKeyPressed(KEY_NINE)) { // prueba (con Ctrl+D): enemigos delante
        bool sh = IsKeyDown(KEY_LEFT_SHIFT), ct = IsKeyDown(KEY_LEFT_CONTROL);
        const char *what = sh && ct ? "jinetes" : sh ? "lobos" : ct ? "culto"
                           : IsKeyDown(KEY_LEFT_ALT)                                         ? "arqueros"
                                                                                             : "bandidos";
        cb_spawn_group(cb, ga, what, p, t, 14.0f, log, log_len);
    }
    if (!g_cave) natural_spawns(cb, ga, p, t, camp_fire, night, dt, log, log_len);
    (void)winter;
    if (!g_cave) update_formations(cb, t, dt);
    update_enemies(cb, p, ga, troop, props, t, night, dt, log, log_len);
    update_shots(cb, p, ga, troop, props, t, time, dt, log, log_len);
    if (!g_cave) update_companions(cb, ga, troop, props, p, t, dt, log, log_len);
    if (!cb->player.down && !g_cave) dg_track_rest(ga, props, p->pos, camp_fire, dt);
    update_player(cb, p, ga, troop, t, camp_fire, dt, log, log_len);
    // El renombre (D8): la pelea empieza cuando alguno te busca cerca y se gana cuando ya no queda nadie en pie que te
    // busque, si alguno cayo o huyo malherido y tu sigues en pie (caer corta la racha: update_player).
    int hunting = 0;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        const Enemy *e = &cb->enemies[i];
        hunting += standing(e) && e->state != EN_FLEE && e->state != EN_SLEEP && e->target == 0 && dist2(e->pos, p->pos) < 40.0f;
    }
    if (hunting > 0 && !g_fighting) {
        g_fighting = true, g_fight_falls = 0;
    } else if (hunting == 0 && g_fighting) {
        g_fighting = false;
        if (g_fight_falls > 0 && !cb->player.down && !cb->player.dead) {
            renown_win(&ga->renown);
            const char *win = TextFormat(T("Ganas el combate (racha de %d): %s."), ga->renown.streak, renown_rank_name(renown_rank(&ga->renown)));
            size_t l = strlen(log);
            if (l == 0) snprintf(log, log_len, "%s", win);
            else if (l + 2 < log_len) snprintf(log + l, log_len - l, " %s", win);
        }
    }
    // Animacion del jugador.
    ga->pl_down = cb->player.down;
    ga->pl_dead = cb->breath.phase == BREATH_DYING; // cae muerto (de rodillas, con el ultimo aliento: abatido)
    ga->pl_guard_broken = cb->guard_break > 0.0f;
    ga->pl_javelin = cb->aiming && javelin_in_hand(ga) ? 1 : g_throw_anim > 0.0f ? 2 : 0;
    ga->pl_hit = cb->hit_anim > 0.0f;
    ga->pl_attacking = cb->attack_anim > 0.0f ? cb->combo : 0;
    ga->pl_blocking = cb->blocking || cb->charge_timer > 0.0f;
    ga->pl_knocked = cb->knock > 0.0f;
    ga->pl_move = cb->move_anim > 0.0f ? cb->move : 0;
    ga->pl_stroke = ga->pl_move > 1 ? cb->move_anim : cb->attack_anim; // un movimiento (patada, escudo...) o un golpe
    ga->pl_limping = health_speed_scale(&cb->player) < 0.85f;
    ga->pl_ranged = cb->aiming ? ranged_anim(rd) : 0;
    ga->pl_holding = cb->hostage != 0;
    // En combate (algun enemigo vivo a tiro de objetivo), O elige objetivo.
    bool near = false;
    for (int i = 0; i < CB_MAX_ENEMIES && !near; i++)
        near = standing(&cb->enemies[i]) && dist2(cb->enemies[i].pos, p->pos) < TARGET_RANGE;
    ga_set_combat_near(near);
    ga->pl_thrown = g_pfall.on && !rider_fall(g_pfall.t, g_pfall.h, g_pfall.speed).landed; // en el aire, de la silla al suelo
    // A caballo: la lanza en ristre (L), o al galope hacia el enemigo con el arma fuera, en alto (la de asta, en ristre).
    bool riding = ga->mounted >= 0 && !cb->player.down;
    ga->pl_couched = riding && cb->couch > 0.0f;
    ga->pl_charging = riding && near && cb->pl_speed > GALLOP_SPEED && !cb->aiming && !drawn_ranged(ga) && !javelin_in_hand(ga) &&
                      hands_attack_weapon(&ga->hands, 1, NULL)[0] != '\0';
    if (riding && cb->attack_anim <= 0.0f && cb->move_anim <= 0.0f) ga->pl_spear = lance_in_hand(ga); // entre golpes, la de ahora
    g_hud_attack_press = g_hud_attack_down = g_hud_block = g_hud_parry = g_hud_charge = g_hud_grab = false;
    g_click_used = false;
}

void cb_new_day(Combat *cb, Troop *troop) {
    health_daily(&cb->player, troop_healer_skill(troop));
    // Las armaduras se remiendan en el campamento; con herrero, mucho mas.
    float fix = role_member(troop, ROLE_SMITH) ? 0.4f : 0.1f;
    armor_repair(&cb->armor, fix);
    for (int i = 0; i < troop->count; i++) armor_repair(&troop->members[i].armor, fix);
}

// ------------------------------------------------------------------- dibujo
static BodyColors enemy_colors(EnemyKind k, bool hit) {
    BodyColors c = { { 196, 156, 118, 255 }, { 120, 90, 60, 255 }, { 80, 64, 48, 255 } };
    if (k == ENEMY_FANATIC) c.cloth = (Color){ 96, 22, 32, 255 };
    else if (k == ENEMY_CAPTOR) c.cloth = (Color){ 60, 18, 30, 255 };
    else if (k == ENEMY_ARCHER) c.cloth = (Color){ 104, 98, 66, 255 };
    else if (k == ENEMY_RIDER) c.cloth = (Color){ 52, 66, 92, 255 };
    else if (k == ENEMY_HORSE_ARCHER) c.cloth = (Color){ 132, 92, 40, 255 };
    else if (k == ENEMY_SOLDIER) c.cloth = (Color){ 150, 40, 36, 255 }, c.legs = (Color){ 70, 52, 40, 255 }; // el rojo del reino
    else if (k == ENEMY_HEAVY_INFANTRY) c.cloth = (Color){ 116, 28, 30, 255 }, c.legs = (Color){ 58, 44, 36, 255 };
    else if (k == ENEMY_ROYAL_ARCHER) c.cloth = (Color){ 170, 72, 48, 255 }, c.legs = (Color){ 96, 74, 52, 255 };
    else if (k == ENEMY_CROSSBOWMAN) c.cloth = (Color){ 138, 52, 44, 255 }, c.legs = (Color){ 88, 68, 50, 255 };
    else if (k == ENEMY_CHARIOT) c.cloth = (Color){ 150, 40, 36, 255 }, c.legs = (Color){ 70, 52, 40, 255 };
    if (hit) c.cloth = (Color){ 236, 226, 214, 255 };
    return c;
}

// El caballo del jinete enemigo: cuerpo, cuello, cabeza y patas que trotan.
void cb_draw_horse(Vector3 pos, float yaw, float speed, float time, bool hit) {
    Color hide = hit ? (Color){ 220, 200, 180, 255 } : (Color){ 96, 64, 40, 255 };
    Color dark = { 48, 32, 22, 255 };
    Vector3 f = { sinf(yaw), 0, cosf(yaw) }, r = { cosf(yaw), 0, -sinf(yaw) };
    float y = pos.y + 1.05f;
    Vector3 back = { pos.x - f.x * 0.75f, y, pos.z - f.z * 0.75f }, front = { pos.x + f.x * 0.7f, y + 0.05f, pos.z + f.z * 0.7f };
    DrawCapsule(back, front, 0.32f, 6, 4, hide);
    Vector3 neck = { pos.x + f.x * 1.15f, y + 0.55f, pos.z + f.z * 1.15f };
    DrawCylinderEx(front, neck, 0.2f, 0.14f, 5, hide);
    DrawCapsule(neck, (Vector3){ neck.x + f.x * 0.45f, neck.y - 0.2f, neck.z + f.z * 0.45f }, 0.12f, 5, 3, hide);
    DrawCylinderEx((Vector3){ back.x - f.x * 0.2f, y + 0.1f, back.z - f.z * 0.2f }, (Vector3){ back.x - f.x * 0.5f, y - 0.5f, back.z - f.z * 0.5f },
                   0.06f, 0.03f, 4, dark); // cola
    float gait = speed > 0.2f ? time * (4.0f + speed) : 0.0f;
    for (int k = 0; k < 4; k++) {
        float side = k % 2 ? 0.2f : -0.2f, along = k < 2 ? 0.6f : -0.6f;
        float swing = sinf(gait + (float)k * 1.7f) * (speed > 0.2f ? 0.35f : 0.0f);
        Vector3 hip = { pos.x + f.x * along + r.x * side, y - 0.1f, pos.z + f.z * along + r.z * side };
        Vector3 hoof = { hip.x + f.x * swing, pos.y + 0.05f, hip.z + f.z * swing };
        DrawCylinderEx(hip, hoof, 0.08f, 0.05f, 4, hide);
    }
}

// El caballo de un jinete enemigo con su modelo (al paso, al trote o al galope, segun su velocidad) y la silla en su
// hueso asiento (tools/modelos/rigs.py), como la montura del jugador. seat: donde va la pelvis del jinete. false si el
// caballo no tiene modelo o asiento (el que llama dibuja el de capsulas).
static AnimTrack g_horse_tracks[CB_MAX_ENEMIES]; // el clip de cada caballo enemigo: al paso, y encabritado sin jinete

static bool draw_enemy_mount(Props *props, const GameActions *ga, const Enemy *e, int i, float time, Vector3 *seat) {
    const InvItem *horse = inventory_find(ga->inv, ENEMY_HORSE_ID);
    if (!horse || !props_has_model(props, horse)) return false;
    const char *gait = e->speed > 0.2f ? anim_quadruped_fight(e->speed, false, false, false) : "montado_idle";
    float yaw = e->ride_yaw - PI / 2.0f, tt = time + (float)i * 0.53f; // el modelo mira a +X
    AnimTrack *tr = &g_horse_tracks[i % CB_MAX_ENEMIES];
    if (e->speed > 0.2f) anim_track_rate(tr, gait, tt, mount_gait_rate(gait, e->speed, horse->h)); // los cascos no patinan
    AnimTrack now = anim_track_next(tr, gait, tt); // como props_draw_item_track: fundida
    if (!props_bone_point(props, horse, e->pos, yaw, &now, tt, "asiento", seat)) return false;
    props_draw_item_track(props, horse, e->pos, yaw, gait, tt, 0.0f, tr);
    fg_draw_saddle(ga, props, *seat, yaw);
    return true;
}

// El caballo que perdio al jinete: se encabrita con la silla vacia, frenando (horse_step), lo que le queda hasta quedar
// suelto (el clip entero en ese tiempo, fundido desde su marcha); sin modelo, el de capsulas, quieto.
static void draw_rearing(Props *props, const GameActions *ga, const Enemy *e, int i, float time) {
    const InvItem *horse = inventory_find(ga->inv, ENEMY_HORSE_ID);
    float yaw = e->horse_yaw - PI / 2.0f, tt = time + (float)i * 0.53f;
    if (!horse || !props_has_model(props, horse)) {
        cb_draw_horse(e->horse_at, e->horse_yaw, 0.0f, tt, false);
        return;
    }
    AnimTrack *tr = &g_horse_tracks[i % CB_MAX_ENEMIES];
    props_draw_item_track(props, horse, e->horse_at, yaw, "encabritarse", tt, e->horse_left, tr);
    Vector3 seat;
    if (props_bone_point(props, horse, e->horse_at, yaw, tr, tt, "asiento", &seat)) fg_draw_saddle(ga, props, seat, yaw);
}

static void draw_shot(const Shot *s) {
    V3 d = s->stuck ? s->dir : s->p.vel;
    float l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
    if (l < 1e-4f) return;
    Vector3 tip = to_vec(s->p.pos);
    if (s->p.kind == PROJ_JAVELIN) { // la lanza en vuelo: el asta entera (2,4 m) y la punta de hierro, sin plumas
        Vector3 butt = { tip.x - d.x / l * 2.4f, tip.y - d.y / l * 2.4f, tip.z - d.z / l * 2.4f };
        Vector3 neck = Vector3Lerp(butt, tip, 0.9f);
        DrawCylinderEx(butt, neck, 0.02f, 0.02f, 5, (Color){ 128, 94, 58, 255 });
        DrawCylinderEx(neck, tip, 0.035f, 0.0f, 5, (Color){ 150, 150, 158, 255 });
        return;
    }
    float len = s->p.kind == PROJ_STONE || s->p.kind == PROJ_BALL ? 0.0f : (s->p.kind == PROJ_BOLT ? 0.4f : 0.75f);
    if (len <= 0.0f) {
        DrawSphere(tip, s->p.kind == PROJ_STONE ? 0.04f : 0.02f, (Color){ 120, 116, 108, 255 });
        return;
    }
    // Clavada, se hunde un poco en el suelo.
    if (s->stuck) tip = (Vector3){ tip.x + d.x / l * 0.2f, tip.y + d.y / l * 0.2f, tip.z + d.z / l * 0.2f };
    Vector3 tail = { tip.x - d.x / l * len, tip.y - d.y / l * len, tip.z - d.z / l * len };
    DrawCylinderEx(tail, tip, 0.012f, 0.012f, 4, (Color){ 140, 104, 64, 255 });
    if (s->burning) { // la punta arde: la llama en gota, echada hacia atras por el aire
        Vector3 f = Vector3Lerp(tail, tip, 0.85f);
        hearth_draw_flame((Vector3){ f.x, f.y - 0.03f, f.z }, 0.18f, (float)GetTime(), -d.x / l * 0.8f, -d.z / l * 0.8f,
                          (uint32_t)(s->life * 100.0f) + 0x33u);
    }
    DrawCylinderEx(tail, Vector3Lerp(tail, tip, 0.15f), 0.03f, 0.012f, 4, (Color){ 220, 214, 200, 255 }); // plumas
}

// El pavés: un tablero alto delante del cuerpo, del lado del brazo izquierdo (en alto, mas adelante).
static void draw_pavise_on(Vector3 pos, float yaw, bool raised) {
    rlPushMatrix();
    rlTranslatef(pos.x, pos.y, pos.z);
    rlRotatef(yaw * RAD2DEG, 0.0f, 1.0f, 0.0f);
    Vector3 c = { 0.12f, raised ? 0.82f : 0.72f, raised ? 0.45f : 0.32f };
    DrawCube(c, 0.72f, 1.35f, 0.07f, (Color){ 150, 44, 38, 255 });
    DrawCube((Vector3){ c.x, c.y, c.z + 0.045f }, 0.14f, 1.3f, 0.02f, (Color){ 214, 182, 96, 255 }); // la franja del reino
    DrawCubeWires(c, 0.72f, 1.35f, 0.07f, (Color){ 60, 40, 30, 255 });
    rlPopMatrix();
}

// El carro de guerra: dos caballos lado a lado (los de un ejercito: src/sim/animals.h, mount_breed_for, con su marcha; sin
// modelo, los de capsulas), la lanza del tiro y el yugo, la caja de mimbre sobre dos ruedas que giran con la marcha, el
// conductor delante y el arquero detras: las personas que les tocan (pid y home, como los demas enemigos), o sin modelo,
// los cuerpos articulados.
static void draw_chariot(Props *props, const GameActions *ga, const Enemy *e, int i, float time, uint32_t pid, Region home) {
    static const Color WOOD = { 112, 80, 50, 255 }, DARK = { 66, 46, 32, 255 }, WICKER = { 156, 122, 74, 255 };
    bool hit = e->hit_anim > 0.0f;
    float y = e->ride_yaw;
    Vector3 f = { sinf(y), 0.0f, cosf(y) }, r = { cosf(y), 0.0f, -sinf(y) }, pos = e->pos;
    Color light = props_get_tint();
    if (hit) props_set_tint(ColorTint(light, (Color){ 255, 214, 204, 255 })); // el golpe
    for (int k = -1; k <= 1; k += 2) {
        Vector3 h = { pos.x + f.x * 2.4f + r.x * 0.6f * (float)k, pos.y, pos.z + f.z * 2.4f + r.z * 0.6f * (float)k };
        uint32_t id = (uint32_t)(i + 1) * 0x51ED27u ^ (uint32_t)(k + 2) * 0x9E3779B1u;
        const char *gait = e->speed > 0.2f ? anim_quadruped_fight(e->speed, false, false, false) : "idle";
        if (!fg_draw_deco_mount(props, ga->inv, id, mount_breed_for(REGION_STEPPE, MPLACE_ARMY, id), h, y, gait, e->speed, time, false, NULL))
            cb_draw_horse(h, y, e->speed, time + (float)k * 0.4f, hit);
    }
    props_set_tint(light);
    Vector3 pole0 = { pos.x + f.x * 0.5f, pos.y + 0.7f, pos.z + f.z * 0.5f }, pole1 = { pos.x + f.x * 3.1f, pos.y + 1.2f, pos.z + f.z * 3.1f };
    DrawCylinderEx(pole0, pole1, 0.05f, 0.05f, 4, WOOD);
    DrawCylinderEx((Vector3){ pole1.x - r.x * 0.8f, pole1.y + 0.05f, pole1.z - r.z * 0.8f },
                   (Vector3){ pole1.x + r.x * 0.8f, pole1.y + 0.05f, pole1.z + r.z * 0.8f }, 0.045f, 0.045f, 4, DARK);
    rlPushMatrix();
    rlTranslatef(pos.x, pos.y, pos.z);
    rlRotatef(y * RAD2DEG, 0.0f, 1.0f, 0.0f);
    DrawCube((Vector3){ 0.0f, 0.7f, 0.0f }, 1.3f, 0.08f, 1.0f, WOOD);        // el piso
    DrawCube((Vector3){ 0.0f, 1.0f, 0.48f }, 1.3f, 0.55f, 0.06f, WICKER);    // la baranda de adelante
    DrawCube((Vector3){ 0.63f, 0.95f, 0.05f }, 0.06f, 0.45f, 0.9f, WICKER);  // y las de los costados
    DrawCube((Vector3){ -0.63f, 0.95f, 0.05f }, 0.06f, 0.45f, 0.9f, WICKER);
    DrawCube((Vector3){ 0.0f, 0.6f, 0.0f }, 1.8f, 0.08f, 0.08f, DARK);       // el eje
    rlPopMatrix();
    float spin = e->speed > 0.2f ? time * e->speed / 0.6f : 0.0f;
    for (int k = -1; k <= 1; k += 2) {
        Vector3 c = { pos.x + r.x * 0.85f * (float)k, pos.y + 0.6f, pos.z + r.z * 0.85f * (float)k };
        DrawCylinderEx((Vector3){ c.x - r.x * 0.04f, c.y, c.z - r.z * 0.04f }, (Vector3){ c.x + r.x * 0.04f, c.y, c.z + r.z * 0.04f }, 0.6f, 0.6f,
                       14, DARK);
        Vector3 o = { c.x + r.x * 0.05f * (float)k, c.y, c.z + r.z * 0.05f * (float)k };
        for (int sp = 0; sp < 3; sp++) { // los rayos
            float a = spin + (float)sp * PI / 3.0f, ca = cosf(a) * 0.55f, sa = sinf(a) * 0.55f;
            DrawLine3D((Vector3){ o.x - f.x * ca, o.y - sa, o.z - f.z * ca }, (Vector3){ o.x + f.x * ca, o.y + sa, o.z + f.z * ca }, WICKER);
        }
    }
    // El conductor, de pie y mirando adelante; el arquero, hacia su blanco, con el arco en la mano al tirar (a la espalda si
    // no). Soldados de su reino, cada uno con su clip.
    Vector3 spot[2] = { { pos.x + f.x * 0.3f, pos.y + CHARIOT_LIFT, pos.z + f.z * 0.3f }, { pos.x - f.x * 0.3f, pos.y + CHARIOT_LIFT, pos.z - f.z * 0.3f } };
    float face[2] = { y, e->yaw };
    unsigned capas[2][GENTE_CAPAS];
    bool tinte[2] = { false, false }, dead = e->state == EN_DEAD;
    const InvItem *who[2];
    for (int k = 0; k < 2; k++)
        who[k] = ga_person(props, ga->inv, k ? pid : pid ^ 0x5BD1E995u, gente_rol_enemigo(e->look), home, false, capas[k], &tinte[k]);
    if (who[0] && who[1]) {
        static AnimTrack crew[CB_MAX_ENEMIES][2];
        const EnemyDef *def = edef(e);
        if (hit) props_set_tint(ColorTint(light, (Color){ 255, 214, 204, 255 }));
        for (int k = 0; k < 2; k++) {
            HumanoidState hs = { .grounded = true, .doing = -1, .building = -1, .dead = dead, .hit = hit, .grip = GRIP_EMPTY,
                                 .ranged = k == 1 && !dead && def->ranged && e->target >= 0 ? 1 : 0 };
            const char *clip = anim_humanoid(&hs);
            float tt = time + (float)k * 0.41f, my = face[k] - PI / 2.0f;
            AnimTrack *tr = &crew[i % CB_MAX_ENEMIES][k];
            props_set_colors(tinte[k] ? capas[k] : NULL);
            props_draw_item_track(props, who[k], spot[k], my, clip, tt, 0.0f, tr);
            props_set_colors(NULL);
            if (k == 1 && !dead && def->ranged)
                ga_draw_npc_gear(props, ga->inv, who[k], spot[k], my, tr, tt, def->ranged, NULL, hs.ranged != 0, 1.0f, light);
        }
        props_set_tint(light);
        return;
    }
    BodyColors bc = enemy_colors(e->kind, hit);
    BodyPose b;
    BodyPoseParams pp = { .scale = 1.0f };
    body_pose(&b, &pp);
    body_draw(&b, spot[0], y, bc, NULL); // sin armadura encima
    pose_enemy(&b, e, time, i);
    body_draw(&b, spot[1], e->yaw, bc, NULL);
}

void cb_draw_player_body(const Combat *cb, const GameActions *ga, Props *props, const Player *p, float time, Color light) {
    BodyPose b;
    pose_player(&b, cb, p, time);
    BodyColors c = { { 204, 164, 124, 255 }, { 150, 40, 40, 255 }, { 88, 66, 46, 255 } };
    if (cb->hit_anim > 0.0f) c.cloth = (Color){ 240, 230, 220, 255 };
    Vector3 pos = { p->pos.x, p->pos.y + p->draw_lift, p->pos.z };
    body_set_tint(light);
    body_draw(&b, pos, p->yaw, c, &cb->armor);
    body_draw_outfit(&b, pos, p->yaw, &ga->outfit);
    body_set_tint(WHITE);
    if (player_has_shield(ga)) draw_shield_on(&b, pos, p->yaw, ColorTint((Color){ 150, 112, 70, 255 }, light));
    ga_draw_held_body(ga, props, &b, pos, p->yaw, time, light); // el arma en la mano, lo guardado al cinto y a la espalda
}

void cb_draw_world(const Combat *cb, Props *props, const GameActions *ga, const Terrain *t, const Player *p,
                   bool player_has_model, float time) {
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        const Enemy *e = &cb->enemies[i];
        if (!e->used) continue;
        const EnemyDef *def = edef(e);
        const InvItem *it = inventory_find(ga->inv, def->model);
        if (!it) continue;
        bool dead = e->state == EN_DEAD, downed = e->state == EN_DOWN;
        if (g_cave) props_set_tint(cs_shade(WHITE, (Vector3){ e->pos.x, e->pos.y + 1.0f, e->pos.z })); // adentro, su luz
        if (e->kind == ENEMY_BEAST) { // la fiera de la guarida: el modelo de su especie, como la fauna (src/game/fauna_game.c)
            static AnimTrack beast_tracks[CB_MAX_ENEMIES];
            float tt = time + (float)i * 0.37f;
            bool striking = e->attack_anim > 0.0f || e->windup > 0.0f;
            const char *clip = e->state == EN_SLEEP ? ANIM_IDLE : anim_quadruped_fight(e->speed, striking, e->hit_anim > 0.0f, dead);
            AnimTrack *tr = &beast_tracks[i];
            if (dead) *tr = (AnimTrack){ .clip = clip, .start = tt - (CORPSE_SECONDS - e->corpse), .rate = 1.0f };
            if (props_has_model(props, it)) {
                float fit = !strcmp(clip, "atacar") ? (e->windup > 0.0f ? e->windup + 0.45f : e->attack_anim) : 0.0f;
                props_draw_item_track(props, it, e->pos, e->yaw - PI / 2.0f, clip, tt, fit, tr);
            } else { // sin modelo: su cuerpo de capsulas
                BodyPose b;
                pose_enemy(&b, e, time, i);
                Color fur = ColorTint((Color){ 120, 96, 70, 255 }, props_get_tint());
                for (int s = 0; s < PART_COUNT; s++) {
                    const BodySeg *sg = &b.seg[s];
                    if (sg->radius <= 0.0f) continue;
                    V3 wa = body_to_world(sg->a, to_v3(e->pos), e->yaw), wb = body_to_world(sg->b, to_v3(e->pos), e->yaw);
                    DrawCapsule(to_vec(wa), to_vec(wb), sg->radius, 5, 2, e->hit_anim > 0.0f ? (Color){ 200, 90, 80, 255 } : fur);
                }
            }
            continue;
        }
        // La gente (src/sim/gente.h): la persona que le toca por su papel y la region de donde salio, siempre la misma
        // (el id, de su casa y su hueco), con sus colores. Si no hay, su modelo propio o el cuerpo estandar, como antes.
        uint32_t pid = (uint32_t)(int)floorf(e->home.x * 4.0f) * 73856093u ^ (uint32_t)(int)floorf(e->home.z * 4.0f) * 19349663u ^
                       (uint32_t)i * 83492791u ^ (uint32_t)e->look * 2654435761u;
        Region home = g_cave ? (Region)g_cave->region : t && t->world ? world_region(t->world, e->home.x, e->home.z) : REGION_STEPPE;
        if (e->kind == ENEMY_CHARIOT) { // el carro, sus caballos y los dos que van en el
            draw_chariot(props, ga, e, i, time + (float)i, pid, home);
            continue;
        }
        Vector3 at = e->pos;
        bool struggling = e->state == EN_ICE; // en el agua helada: se agita
        if (struggling) at.y += 0.07f * sinf(time * 5.0f + (float)i);
        const InvItem *base = inventory_find(ga->inv, "personaje.base.cuerpo_comun"); // el cuerpo humano estandar
        unsigned capas[GENTE_CAPAS];
        bool tinte = false;
        // El bruto no es de la gente: va con su modelo (el de edef), que lleva los clips del cuerpo gigante.
        // El legendario, la suya (gente_leyendas), con los colores de su imagen: es unico.
        const InvItem *person = e->kind == ENEMY_BRUTE    ? NULL
                                : e->kind == ENEMY_LEGEND ? ga_person_numero(props, ga->inv, lg_numero(t ? t->world : NULL, e->species))
                                                          : ga_person(props, ga->inv, pid, gente_rol_enemigo(e->look), home, false, capas, &tinte);
        if (person) it = person;
        bool own = props_has_model(props, it), modeled = own || (base && props_has_model(props, base));
        Vector3 seat; // a caballo, con modelo: donde va su pelvis, en la silla de su caballo
        bool seated = false;
        g_seat_lift[i] = 0.0f;
        if (e->horse_left > 0.0f) draw_rearing(props, ga, e, i, time); // su caballo, sin el: se encabrita
        if (e->mounted && !dead) { // a caballo: el jinete va encima
            seated = modeled && draw_enemy_mount(props, ga, e, i, time, &seat);
            if (!seated) cb_draw_horse(e->pos, e->ride_yaw, e->speed, time + (float)i, e->hit_anim > 0.0f);
            at.y += RIDER_LIFT; // en la silla, lo cambia la pelvis en el asiento (abajo)
        } else if (e->falling) {
            at.y += enemy_lift(e); // cayendo de la silla: lo que le falta para el suelo
        }
        if (modeled) {
            HumanoidState hs = { .moving = e->speed > 0.2f, .running = e->speed > 3.5f, .grounded = true, .doing = -1,
                                 .mounted = e->mounted && !dead,
                                 .building = -1, .dead = dead, .down = downed, .hit = e->hit_anim > 0.0f || struggling,
                                 .attacking = (e->attack_anim > 0.0f || e->windup > 0.0f) && !def->ranged ? 1 + i % 3 : 0,
                                 .spear = false, // la lanza: de punta (abajo, solo en pelea)
                                 .ranged = def->ranged && e->target >= 0 && e->speed < 0.2f ? 1 : 0,
                                 .limping = health_speed_scale(&e->h) < 0.85f,
                                 .grip = GRIP_EMPTY, // abajo: la guardia de su arma, solo en pelea
                                 .blocking = e->blocking, .move = e->move_anim > 0.0f ? e->move : 0, .knocked = e->knock > 0.0f,
                                 .held = e->state == EN_HOSTAGE };
            // En pelea, la guardia de su arma y la lanza de punta; en paz, quieto como cualquiera, con todo guardado (v0.23.0).
            // El bruto, siempre con su arma grande a dos manos (quemada_bruto_arma).
            bool fighting = e->state == EN_CHASE || e->attack_anim > 0.0f || e->windup > 0.0f || e->blocking;
            if (e->kind == ENEMY_BRUTE) hs.grip = e->armed ? GRIP_TWO_HANDED : GRIP_EMPTY;
            else if (fighting) {
                hs.grip = e->shield ? GRIP_WEAPON_SHIELD : e->armed ? GRIP_ONE_HANDED : GRIP_EMPTY;
                hs.spear = e->armed && def->weapon && weapon_stats(def->weapon).spear;
            }
            if (hs.mounted) { // a caballo: el arco, tendido mientras pelea; al galope hacia su blanco, el arma en alto
                hs.ranged = def->ranged && e->target >= 0 ? 1 : 0;
                hs.charging = !def->ranged && e->armed && e->state == EN_CHASE && e->speed > 4.0f && e->windup <= 0.0f && e->attack_anim <= 0.0f;
            }
            hs.thrown = e->falling && !rider_fall(e->fall_t, e->fall_h, e->fall_speed).landed; // derribado de la silla, en el aire
            const char *clip = anim_humanoid(&hs);
            static AnimTrack tracks[CB_MAX_ENEMIES]; // el arranque del clip de cada uno (morir queda en su ultimo cuadro)
            AnimTrack *track = &tracks[i % CB_MAX_ENEMIES];
            float tt = time + (float)i * 0.31f;
            // El golpe de un enemigo empieza al levantar el arma (windup) y termina con el tajo (0,45 s).
            float stroke = hs.move > 1 ? e->move_anim : e->windup > 0.0f ? e->windup + 0.45f : e->attack_anim;
            // A caballo: las caderas con el caballo y el pecho hacia su blanco; el golpe, el tiro o el arma en alto, del
            // torso para arriba (src/sim/anim_index.h, anim_rider_layer).
            float my = e->yaw - PI / 2.0f, hold;
            track->twist = 0.0f;
            if (hs.mounted) my = e->ride_yaw - PI / 2.0f, track->twist = rider_twist(e->yaw, e->ride_yaw);
            else if (e->falling) track->twist = e->fall_twist * fmaxf(0.0f, 1.0f - e->fall_t / 0.35f); // se le va al caer
            const char *up = anim_rider_layer(&hs, &hold);
            props_track_layer(props, own ? it : base, track, up, tt, up && hold < 0.0f && anim_is_stroke(up) ? stroke : 0.0f, hold);
            if (seated) { // la pelvis en el asiento, como el jugador (ga_draw_player): sube y baja con el lomo
                AnimTrack tr = anim_track_next(track, clip, tt); // fundida, como al dibujarlo
                Vector3 pelvis;
                if (props_bone_point(props, own ? it : base, (Vector3){ 0.0f, 0.0f, 0.0f }, my, &tr, tt, "pelvis", &pelvis))
                    at = Vector3Subtract(seat, pelvis), g_seat_lift[i] = fmaxf(0.0f, at.y - e->pos.y);
            }
            Color light = props_get_tint(), cloth = enemy_colors(e->look, e->hit_anim > 0.0f).cloth;
            if (!own) props_set_tint(ColorTint(light, (Color){ (unsigned char)(96 + cloth.r * 5 / 8), (unsigned char)(96 + cloth.g * 5 / 8),
                                                              (unsigned char)(96 + cloth.b * 5 / 8), 255 }));
            else if ((person || e->kind == ENEMY_BRUTE) && e->hit_anim > 0.0f) props_set_tint(ColorTint(light, (Color){ 255, 214, 204, 255 })); // el golpe
            props_set_colors(person && tinte ? capas : NULL);
            // El que cae muerto del caballo: el clip de morir, entero mientras cae y rueda (RIDER_DEATH_SECONDS).
            float fit = anim_is_stroke(clip) ? stroke : e->falling && dead ? fmaxf(0.05f, RIDER_DEATH_SECONDS - e->fall_t) : 0.0f;
            props_draw_item_track(props, own ? it : base, at, my, clip, tt, fit, track);
            props_set_colors(NULL);
            props_set_tint(light);
            // Lo que lleva (src/sim/combat.c: su arma, su escudo, su arco; v0.23.0): en pelea, el arma en la mano y el escudo
            // embrazado; en paz, guardados (el arma al cinto o cruzada a la espalda, el escudo a la espalda); el arco, en la
            // mano al tirar y a la espalda si no. El bruto, su arma a QUEMADA_BRUTO_ESCALA. Su armadura cuenta en la pelea, pero
            // no se dibuja. Muerto, abatido o rehen, nada (lo solto: su botin).
            bool hands = !dead && !downed && e->state != EN_HOSTAGE, brute = e->kind == ENEMY_BRUTE;
            if (hands) {
                const InvItem *body = own ? it : base;
                ga_draw_npc_gear(props, ga->inv, body, at, my, track, tt, e->armed ? def->weapon : NULL, e->shield ? def->shield : NULL,
                                 (fighting && !hs.ranged) || brute, brute ? QUEMADA_BRUTO_ESCALA : 1.0f, light);
                if (def->ranged) ga_draw_npc_gear(props, ga->inv, body, at, my, track, tt, def->ranged, NULL, hs.ranged != 0, 1.0f, light);
            }
            continue;
        }
        // Sin modelo: cuerpo articulado con su escudo (sin armadura encima, como con modelo).
        BodyPose b;
        pose_enemy(&b, e, time, i);
        body_draw(&b, at, e->yaw, enemy_colors(e->look, e->hit_anim > 0.0f), NULL);
        if (e->shield && !dead && !downed && def->shield && strstr(def->shield, "paves")) draw_pavise_on(at, e->yaw, e->blocking);
        else if (e->shield && !dead) draw_shield_on(&b, at, e->yaw, (Color){ 168, 134, 84, 255 });
    }
    if (g_cave) props_set_tint(WHITE);
    // El objetivo: un anillo dorado a sus pies, que late.
    const Enemy *te = cb_target(cb);
    if (te) {
        float pulse = 0.88f + 0.12f * sinf(time * 6.0f), r = (te->kind == ENEMY_CHARIOT ? 1.9f : te->mounted ? 1.3f : 0.75f) * pulse;
        Vector3 c = { te->pos.x, te->pos.y + 0.06f, te->pos.z };
        for (int k = 0; k < 3; k++) DrawCircle3D(c, r - 0.04f * (float)k, (Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f, (Color){ 232, 196, 92, 255 });
    } else {
        const Animal *ta = cb_target_animal(cb, ga);
        if (ta) {
            float pulse = 0.88f + 0.12f * sinf(time * 6.0f);
            Vector3 c = { ta->x, terrain_height(t, ta->x, ta->z) + 0.06f, ta->z };
            for (int k = 0; k < 3; k++)
                DrawCircle3D(c, (species_def(ta->species)->size * 0.55f + 0.15f - 0.04f * (float)k) * pulse,
                             (Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f, (Color){ 232, 196, 92, 255 });
        }
    }
    for (int i = 0; i < CB_MAX_SHOTS; i++)
        if (cb->shots[i].p.alive) draw_shot(&cb->shots[i]);
    // El jugador sin modelo importado: cuerpo articulado con su armadura.
    if (!player_has_model) cb_draw_player_body(cb, ga, props, p, time, WHITE);
    // La lanza en ristre del cuerpo sin modelo: larga, bajo el brazo, hacia donde va el caballo (y la punta, de hierro).
    // Con modelo, la lleva su mano (anim_rider_layer: la estocada quieta antes de empujar).
    if (cb->couch > 0.0f && ga->mounted >= 0 && !player_has_model) {
        float h = ga->animals[ga->mounted].yaw, y = p->pos.y + p->draw_lift + 1.25f;
        Vector3 f = { sinf(h), 0.0f, cosf(h) }, r = { cosf(h), 0.0f, -sinf(h) };
        Vector3 a = { p->pos.x - f.x * 0.9f + r.x * 0.3f, y + 0.1f, p->pos.z - f.z * 0.9f + r.z * 0.3f };
        Vector3 b = { p->pos.x + f.x * 3.3f + r.x * 0.3f, y - 0.25f, p->pos.z + f.z * 3.3f + r.z * 0.3f };
        DrawCylinderEx(a, b, 0.035f, 0.025f, 5, (Color){ 120, 86, 54, 255 });
        DrawCylinderEx(b, (Vector3){ b.x + f.x * 0.35f, b.y - 0.03f, b.z + f.z * 0.35f }, 0.045f, 0.0f, 5, (Color){ 190, 190, 196, 255 });
    }
    // La mira: la curva que hara el proyectil con la tension actual (la flecha, o la lanza que se va a arrojar).
    const RangedDef *rd = drawn_ranged(ga);
    if (!rd) rd = javelin_in_hand(ga);
    if (cb->aiming && rd) {
        float charge = rd->draw_time > 0.0f ? fminf(1.0f, cb->draw / rd->draw_time) : 1.0f;
        V3 pts[90];
        int n = ballistic_trace(rd->projectile, to_v3(aim_origin(p->pos, p->yaw)), p->yaw, cb->aim_pitch,
                                ranged_muzzle_speed(rd, charge), 0.04f, p->pos.y - 40.0f, pts, 90);
        for (int i = 1; i < n; i++) {
            if (pts[i].y < ground_y(t, pts[i].x, pts[i].z)) {
                DrawSphere(to_vec(pts[i]), 0.25f, (Color){ 214, 72, 52, 255 }); // donde cae
                break;
            }
            float k = 0.06f + 0.004f * (float)i; // lejos, mas grande para que se vea
            DrawCube(to_vec(pts[i]), k, k, k, (Color){ 232, 196, 92, 255 });
        }
    }
}

// Una barra de vida sobre alguien (la del objetivo, mas ancha y con marco dorado). false si no se ve.
static bool bar_at(Camera3D cam, Vector3 pos, float h, float frac, Color fill, int w, int hgt, bool target) {
    Vector3 to = Vector3Subtract(pos, cam.position);
    if (Vector3DotProduct(to, Vector3Subtract(cam.target, cam.position)) <= 0.0f || Vector3Length(to) > (target ? TARGET_RANGE + 8.0f : 30.0f))
        return false;
    Vector2 s = GetWorldToScreenEx((Vector3){ pos.x, pos.y + h, pos.z }, cam, w, hgt);
    int half = target ? 20 : 14;
    if (target) DrawRectangleLines((int)s.x - half - 1, (int)s.y - 3, 2 * half + 2, 6, UI_GOLD_LIGHT);
    DrawRectangle((int)s.x - half, (int)s.y - 2, 2 * half, 4, UI_LEATHER_CRACK);
    DrawRectangle((int)s.x - half + 1, (int)s.y - 1, (int)((2 * half - 2) * Clamp(frac, 0.0f, 1.0f)), 2, fill);
    return true;
}

void cb_draw_overlay(const Combat *cb, const GameActions *ga, const Troop *troop, Camera3D cam, int w, int h) {
    const Enemy *te = cb_target(cb);
    float blink = sinf((float)GetTime() * 30.0f) > 0.0f ? 1.0f : 0.55f;
    for (int i = 0; i < CB_MAX_ENEMIES; i++) {
        const Enemy *e = &cb->enemies[i];
        bool target = e == te;
        if (!e->used || e->state == EN_DEAD) continue;
        if (e->state == EN_DOWN) { // abatido: una barra gris con lo que le falta para despertar
            bar_at(cam, e->pos, 0.7f, e->timer / DOWN_WAKE_MAX, UI_BONE_DIM, w, h, false);
            continue;
        }
        // Te esta viendo y aun no te reconoce: un «?» que se aviva; te acaba de reconocer: un «!» (A3).
        if ((e->target != 0 && e->spotting > 0.3f) || e->spot_flash > 0.0f) {
            Vector3 head = { e->pos.x, e->pos.y + (e->mounted ? 3.5f : 2.45f), e->pos.z };
            Vector3 to = Vector3Subtract(head, cam.position);
            if (Vector3DotProduct(to, Vector3Subtract(cam.target, cam.position)) > 0.0f && Vector3Length(to) < 45.0f) {
                Vector2 s = GetWorldToScreenEx(head, cam, w, h);
                bool seen = e->spot_flash > 0.0f;
                float k = seen ? 1.0f : Clamp(e->spotting / 3.0f, 0.25f, 1.0f);
                ui_text_centered(seen ? "!" : "?", (int)s.x, (int)s.y - 6, 20, Fade(seen ? UI_CARNELIAN : UI_GOLD_LIGHT, k));
            }
        }
        if (!target && e->shown <= 0.0f && e->target < 0) continue;
        float top = e->mounted ? 3.1f : 2.0f;
        if (!bar_at(cam, e->pos, top, e->h.hp / e->h.hp_max, UI_CARNELIAN, w, h, target)) continue;
        // Su golpe esta en la ventana del parry: un rombo que destella sobre la barra (I). En los ultimos 75 ms (la parada
        // perfecta, que lo desarma: v0.23.0), blanco y mas grande. Sobre el bruto, nada: la parada no le hace nada.
        if (e->target == 0 && e->kind != ENEMY_BRUTE && melee_parry_in_window(e->windup)) {
            Vector2 s = GetWorldToScreenEx((Vector3){ e->pos.x, e->pos.y + top + 0.35f, e->pos.z }, cam, w, h);
            bool perfect = melee_parry_quality(e->windup) >= PARRY_PERFECT;
            Color c = perfect ? WHITE : Fade(UI_GOLD_LIGHT, blink);
            float k = perfect ? 1.5f : 1.0f;
            DrawTriangle((Vector2){ s.x, s.y - 5 * k }, (Vector2){ s.x - 4 * k, s.y }, (Vector2){ s.x + 4 * k, s.y }, c);
            DrawTriangle((Vector2){ s.x - 4 * k, s.y }, (Vector2){ s.x, s.y + 5 * k }, (Vector2){ s.x + 4 * k, s.y }, c);
        }
    }
    // La espalda ganada: una daga sobre su cabeza (K lo ejecuta, G lo toma de rehen).
    if (g_back > 0 && g_back <= CB_MAX_ENEMIES && standing(&cb->enemies[g_back - 1])) {
        const Enemy *e = &cb->enemies[g_back - 1];
        Vector2 s = GetWorldToScreenEx((Vector3){ e->pos.x, e->pos.y + 2.25f, e->pos.z }, cam, w, h);
        ui_icon(ICON_DAGA, s.x - 8.0f, s.y - 8.0f, 16.0f, Fade(UI_GOLD_LIGHT, 0.75f + 0.25f * blink));
    }
    for (int k = 0; k < troop->count && k < TROOP_MAX && !g_cave; k++) { // adentro de una cueva, la tribu no esta
        const Member *m = &troop->members[k];
        const Npc *n = &ga->npcs[k];
        if (m->status != STATUS_ACTIVE || n->member_id != m->id) continue;
        if (m->health.hp >= m->health.hp_max * 0.98f && !m->health.down) continue;
        bar_at(cam, n->pos, m->health.down ? 0.7f : 2.0f, m->health.hp / m->health.hp_max,
               health_bleeding(&m->health) ? UI_CARNELIAN : UI_TURQUOISE, w, h, false);
    }
}

// El ultimo aliento (src/sim/health.h): la vista se cierra como un tunel. Anillos de oscuridad escalonados (pixel a
// pixel, como la interfaz: sin degradados ni texturas), en elipse a la medida de la pantalla; k [0, 1], cuanto se
// cierra.
static void draw_tunnel(int w, int h, float k) {
    if (k <= 0.0f) return;
    const int steps = 8;
    // El claro del centro, mas chico cuanto mas; la sombra entera desde r1 (a 0,7, el medio de los bordes ya va a la
    // mitad y las esquinas a tres cuartos).
    float r0 = (float)h * (0.46f - 0.22f * k), r1 = (float)h * 0.58f;
    rlPushMatrix();
    rlTranslatef((float)w * 0.5f, (float)h * 0.5f, 0.0f);
    rlScalef((float)w / (float)h, 1.0f, 1.0f); // los circulos, en elipse: las esquinas quedan tan oscuras como los bordes
    for (int i = 0; i < steps; i++) {
        float a = powf((float)(i + 1) / (float)steps, 1.3f) * fminf(1.0f, k * 1.1f);
        float ri = r0 + (r1 - r0) * (float)i / (float)steps;
        float ro = i == steps - 1 ? (float)h * 1.5f : r0 + (r1 - r0) * (float)(i + 1) / (float)steps;
        DrawRing((Vector2){ 0.0f, 0.0f }, ri, ro, 0.0f, 360.0f, 64, (Color){ 8, 4, 6, (unsigned char)(250.0f * a) });
    }
    rlPopMatrix();
}

void cb_draw_tunnel(const Combat *cb, int w, int h) { draw_tunnel(w, h, last_breath_vignette(&cb->breath)); }

void cb_draw_hud(const Combat *cb, const GameActions *ga, const Troop *troop, int right_x, int y, int w, int h) {
    (void)troop;
    const Health *ph = &cb->player;
    const char *txt = TextFormat("%s%s%s%s", health_state_name(ph), health_bleeding(ph) ? T(" · sangra") : "",
                                 ph->sequela > 0.0f ? T(" · secuelas") : "", // la mordida del tiburon: no se curan solas
                                 cb->breath.phase == BREATH_RISEN ? T(" · último aliento") : "");
    Color col = health_bleeding(ph) || ph->down ? UI_CARNELIAN : ph->wound_count || ph->sequela > 0.0f ? UI_GOLD : UI_BONE;
    hud_vital(health_bleeding(ph) ? ICON_SANGRE : ICON_VIDA, txt, col, fmaxf(0.0f, ph->hp) / ph->hp_max, UI_CARNELIAN, right_x, y);
    DrawRectangle(right_x - 80, y + 18, (int)(80 * ph->blood), 2, UI_LAPIS); // sangre

    // Arma a distancia: municion, tension y recarga, abajo al centro.
    const RangedDef *rd = drawn_ranged(ga);
    if (rd) {
        const InvItem *wi = inventory_find(ga->inv, rd->weapon);
        const ProjectileDef *pd = projectile_def(rd->projectile);
        const char *fire = cb->arrow_lit                   ? TextFormat(T(" · ENCENDIDA (%.0f s)"), cb->arrow_lit_timer)
                           : ga->fire_near && !ga->raining && rd->projectile <= PROJ_BOLT ? T(" · Mayús+V: encender")
                                                                                           : "";
        const char *line = TextFormat("%s · %ss: %d%s%s", wi ? T(wi->name) : T("Arma"), T(pd->name), cb->ammo_shown,
                                      cb->reload > 0.0f ? T(" · recargando") : "", fire);
        int lw = MeasureText(line, 10);
        ui_text(line, w / 2 - lw / 2, h - 82, 10, UI_BONE); // sobre la barra rapida, que no la tape
        if (cb->aiming && rd->draw_time > 0.0f)
            ui_bar(w / 2 - 50, h - 70, 100, fminf(1.0f, cb->draw / rd->draw_time), UI_GOLD, UI_METAL_GOLD);
    }

    if (g_hint[0] && !ph->down && !ga_in_cave()) ui_text_centered(g_hint, w / 2, h - 96, 10, UI_TURQUOISE); // en la cueva, el combate espera afuera

    if (cb->breath.phase == BREATH_KNEEL) { // de rodillas: cuanto falta para levantarse
        int left = (int)ceilf(LAST_BREATH_KNEEL - cb->breath.timer);
        ui_text_centered(T("Último aliento"), w / 2, h / 2 - 30, 20, UI_CARNELIAN);
        ui_text_centered(TextFormat(T("De rodillas, recobras el aliento: te levantas en %d s."), left > 0 ? left : 0), w / 2, h / 2 - 6, 10, UI_BONE);
        ui_text_centered(T("Si vuelves a quedarte sin vida antes de sanar, caerás muerto."), w / 2, h / 2 + 8, 10, UI_BONE_DIM);
    } else if (cb->breath.phase == BREATH_DYING) {
        ui_text_centered(T("Caes"), w / 2, h / 2 - 30, 20, UI_CARNELIAN);
    }
}

// Los cuatro botones de combate, abajo a la derecha (donde antes iban las habilidades): lo
// mismo que H J K L con el dedo o el raton, en ese orden (las hojas, docs/PLAN_TACTICO_Y_CUEVAS.md).
// Cada casilla dice si se puede usar y cambia con lo que esta fuera (la espada, el escudo o los dos;
// el arco: disparar y bajar el arma); el parry destella en la ventana justa.
void cb_draw_buttons(const Combat *cb, const GameActions *ga, int w, int h) {
    const int tile = 26, gap = 4, n = 4;
    const int x0 = w - 8 - n * tile - (n - 1) * gap, y = h - 52;
    const RangedDef *rd = drawn_ranged(ga);
    const char *weapon = hands_attack_weapon(&ga->hands, 1, NULL);
    bool shield = player_has_shield(ga), riding = ga->mounted >= 0;
    bool free = !cb->player.down && cb->knock <= 0.0f && !ga->climbing && cb->stagger <= 0.0f && cb->exposed <= 0.0f;
    bool ready = free && cb->attack_cd <= 0.0f, cue = !rd && !riding && cb_parry_cue(cb);
    // Con un rehen, H lo ejecuta y J lo empuja; con la espalda ganada, H ejecuta en silencio; junto a
    // un abatido, H lo remata. G (agarrar o soltar) aparece a la izquierda.
    bool holding = cb->hostage != 0, back = g_back > 0, downed = g_capture_d <= CB_DOWNED_REACH && !riding;
    if (holding || back) {
        Rectangle g = { (float)(x0 - tile - gap - 6), (float)y, (float)tile, (float)tile };
        hud_plate((int)g.x - 3, y - 3, tile + 6, tile + 6);
        bool hv = hud_hover(g);
        ui_tile(g, ICON_GUANTES, holding, free && !rd);
        ui_tile_badge(g, keymap_text(KA_GRAB), UI_GOLD_LIGHT);
        if (hv)
            ui_legend(holding ? T("Soltar al rehén") : T("Agarrar: rehén"),
                      holding ? T("G: lo sueltas.") : T("G: lo agarras por el cuello y te cubres con él; los suyos no se acercan ni disparan."));
        g_hud_grab |= ui_click(g);
    }
    hud_plate(x0 - 3, y - 3, n * tile + (n - 1) * gap + 6, tile + 6);
    for (int i = 0; i < n; i++) {
        Rectangle r = { (float)(x0 + i * (tile + gap)), (float)y, (float)tile, (float)tile };
        IconId icon;
        bool on = false, ok = ready;
        const char *key, *title, *detail;
        if (i == 0 && !rd && (holding || back)) { // H: ejecutar al rehen, o por la espalda
            key = keymap_text(KA_ATTACK);
            icon = ICON_DAGA;
            on = true;
            title = holding ? T("Ejecutar al rehén") : T("Por la espalda");
            detail = holding ? T("H: lo ejecutas delante de los suyos.") : T("H: lo matas en silencio; solo lo oyen los que están a menos de 6 m.");
        } else if (i == 0) { // H: ataque (o rematar)
            key = keymap_text(KA_ATTACK);
            icon = rd ? icon_for_item(rd->weapon) : downed ? ICON_DAGA : weapon[0] ? icon_for_item(weapon) : ICON_GOLPE;
            on = cb->attack_anim > 0.0f || cb->aiming;
            title = downed && !rd ? T("Rematar") : rd ? T("Disparar") : weapon[0] ? T("Atacar") : T("Puñetazo");
            detail = downed && !rd ? T("H junto a un abatido: lo rematas (a la tribu no le es indiferente).")
                     : rd          ? T("H: tensa y suelta. Apunta al objetivo (o al más cercano delante).")
                     : weapon[0]   ? T("H: golpe (encadena hasta tres). Mantener: golpe pesado.")
                                   : T("H: puñetazo (con el arma enfundada).");
        } else if (i == 1 && holding) { // J: empujar al rehen
            key = keymap_text(KA_PARRY);
            icon = ICON_PATADA;
            title = T("Empujar al rehén");
            detail = T("J: lo empujas y cae de bruces, aturdido.");
        } else if (i == 1 && javelin_in_hand(ga)) { // J con la lanza ligera en la mano: arrojarla
            key = keymap_text(KA_PARRY);
            icon = ICON_LANZA;
            on = cb->aiming;
            ok = free && cb->attack_cd <= 0.0f;
            title = T("Arrojar la lanza");
            detail = T("J mantener: la lanza en alto, apuntando (con objetivo, la caída se calcula sola); soltar: la arrojas. Queda donde cae: F la recoge.");
        } else if (i == 1) { // J: parry
            key = keymap_text(KA_PARRY);
            icon = ICON_PARADA;
            on = cue;
            ok = free && !rd && !riding && cb->parry_cd <= 0.0f;
            ParryKind k = hands_parry_kind(&ga->hands);
            title = k == PARRY_SHIELD ? T("Parry con escudo") : T("Parry");
            detail = rd       ? T("Con un arma a distancia no hay parry.")
                     : riding ? T("A caballo no hay parry.")
                     : k == PARRY_HOOK
                         ? T("J justo antes del golpe enemigo: enganchas su escudo y se lo arrancas. A destiempo, quedas expuesto.")
                     : k == PARRY_GRAPPLE
                         ? T("J justo antes del golpe enemigo: llave y derribo, y lo desarmas. A destiempo, quedas expuesto.")
                     : k == PARRY_SHIELD
                         ? T("J justo antes del golpe enemigo: lo desvías con el escudo y lo aturdes con el canto. A destiempo, quedas expuesto.")
                         : T("J justo antes del golpe enemigo: desvías y queda abierto un segundo. A destiempo, quedas expuesto.");
        } else if (i == 2) { // K: bloqueo
            key = keymap_text(KA_BLOCK);
            icon = shield ? ICON_ESCUDO : ICON_COBERTURA;
            on = cb->blocking;
            ok = free && !ga->hands.sheathed && !holding && (rd || ((shield || weapon[0]) && !player_winded() && cb->guard_break <= 0.0f));
            title = rd ? T("Bajar el arma") : shield ? T("Cubrirse") : T("Parar con el arma");
            detail = rd       ? T("K: baja el arma (si llevas escudo, te cubre).")
                     : shield ? T("K mantener: el escudo en alto cubre el frente; cansa (cada golpe, según su fuerza) y sin aguante la guardia cae. Con H, golpe de escudo.")
                              : T("K mantener: paras con el arma; aguanta la mitad y cansa más que el escudo.");
        } else if (riding && lance_in_hand(ga)) { // L a caballo con lanza: en ristre
            key = keymap_text(KA_CHARGE);
            icon = ICON_LANZA;
            on = cb->couch > 0.0f;
            ok = cb->couch_cd <= 0.0f;
            title = T("Lanza en ristre");
            detail = T("L: bajas la lanza. Al galope, el primero que tengas delante recibe todo el peso de la carrera y casi siempre cae.");
        } else { // L: carga o patada
            key = keymap_text(KA_CHARGE);
            bool charge = shield && !rd;
            icon = charge ? ICON_CARGA : ICON_PATADA;
            on = cb->charge_timer > 0.0f;
            ok = ready && !riding && !holding;
            title = charge ? T("Carga con escudo") : T("Patada");
            detail = riding   ? T("A caballo: golpe y golpe pesado; con una lanza, L la pone en ristre.")
                     : charge ? T("L: carga con el escudo; empuja y tumba al primero que encuentra.")
                              : T("L: patada que empuja y desequilibra. Corriendo, patada a la carrera.");
        }
        bool hover = hud_hover(r);
        ui_tile(r, icon, on, ok);
        if (i == 1 && cue && !holding && fmodf((float)GetTime(), 0.24f) < 0.12f) // la ventana justa: destella
            DrawRectangleLinesEx((Rectangle){ r.x - 2, r.y - 2, r.width + 4, r.height + 4 }, 2.0f, UI_GOLD_LIGHT);
        ui_tile_badge(r, key, ok ? UI_GOLD_LIGHT : UI_BONE_DIM);
        if (hover) ui_legend(title, detail);
        bool press = ui_click(r), down = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        if (i == 0) g_hud_attack_press |= press, g_hud_attack_down |= down;
        else if (i == 1) g_hud_parry |= press;
        else if (i == 2) g_hud_block |= down;
        else g_hud_charge |= press;
    }
}
