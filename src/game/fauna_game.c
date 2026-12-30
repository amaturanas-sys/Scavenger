#include "game/fauna_game.h"
#include "sim/riding.h"

#include "game/audio_game.h"
#include "game/camp_game.h"
#include "game/fx_game.h"
#include "game/inventory_game.h"
#include "game/quemadas_game.h"

#define FODDER_ID "utileria.consumible.forraje"
#define WATER_ID "utileria.consumible.agua"
#define BOILED_ID "utileria.consumible.agua_hervida"
#include "game/talents_game.h"
#include "game/world_game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raymath.h"
#include "rlgl.h"
#include "sim/anim_index.h"
#include "sim/apparel.h"
#include "sim/clock.h"
#include "sim/climate.h"
#include "sim/coats.h"
#include "sim/hazards.h"
#include "world/model_light.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "sim/lang.h"
#include "world/monturas.inc" // el asiento en la silla y la holgura del jinete (tools/modelos/jinete.py)

#define SADDLE_ID "accesorio.arreo.silla_montar"
#define CORRAL_ID "estructura.campamento.corral"
#define GATE_REACH 3.0f // m de la tranquera del corral: F encierra o saca
#define PEN_CALL 18.0f  // m del jugador: los de la tribu que entran con el al corral

#define POP_TARGET 30        // animales salvajes vivos alrededor del jugador (hasta GA_MAX_ANIMALS con los de la tribu)
#define POP_RADIUS 200.0f
#define SPAWN_MIN 70.0f
#define SPAWN_MAX 150.0f
#define DESPAWN_DIST 240.0f
#define CAMP_CLEAR 50.0f     // no aparecen salvajes tan cerca del campamento
#define INTERACT_RANGE 3.0f
#define CORPSE_KEEP 300.0f   // s que se queda un cadaver entero
#define MAX_HUMANS (1 + TROOP_MAX + CB_MAX_ENEMIES)

// Personas de la ultima actualizacion: quienes son (para aplicar los ataques).
typedef struct {
    int kind; // 0 jugador, 1 integrante, 2 enemigo
    int id;   // id del integrante o indice del enemigo
} HumanRef;
static HumanRef g_refs[MAX_HUMANS];
static int g_ref_count;
static char g_hint[96];

static float adist(const Animal *a, Vector3 p) { return Vector2Distance((Vector2){ a->x, a->z }, (Vector2){ p.x, p.z }); }
static bool alive(const Animal *a) { return a->used && a->state != ANIMAL_DEAD; }
static float dist_xz(float ax, float az, float bx, float bz) { return sqrtf((ax - bx) * (ax - bx) + (az - bz) * (az - bz)); }

static const char *lower(const char *name, char *buf, size_t len) {
    snprintf(buf, len, "%s", name);
    if (buf[0] >= 'A' && buf[0] <= 'Z') buf[0] = (char)(buf[0] - 'A' + 'a');
    return buf;
}

static bool deep_water(const Terrain *t, float x, float z) {
    return terrain_deep_water(t, x, z, 0.6f);
}

// Los peces no se ven bajo el hielo ni donde el agua se fue (un cauce seco en invierno: docs/AGUA.md).
static bool fish_hidden(const Terrain *t, float x, float z) {
    return hazard_ice_walkable(terrain_ice(t, x, z)) || terrain_water(t, x, z) < terrain_height(t, x, z) + 0.3f;
}

// Profundidad del agua (para la fauna y los peces); helado, se camina por encima.
static const char *water_at_hand(const GameActions *ga, const Player *p);

// El piso de cada animal (sus pies): el suelo o, como la gente (terrain_body_y), el tablero de un puente o un muelle,
// si viene a su altura: sube por la rampa y va por arriba; el que pasa por debajo de un puente alto, no. Se recuerda de
// un cuadro al otro con donde estaba (si aparecio en otro lado, otro animal en su hueco o una partida cargada, de nuevo
// desde el suelo). g_current: el que mueve la fauna ahora (fauna_update_each), o -1.
typedef struct {
    float x, z, y;
} AnimalFloor;
static AnimalFloor g_floor[GA_MAX_ANIMALS];
static int g_current = -1;
static const GameActions *g_floor_ga;

static float floor_from(int i, float x, float z, float ground) {
    const AnimalFloor *f = &g_floor[i];
    float dx = x - f->x, dz = z - f->z;
    return dx * dx + dz * dz < 9.0f ? f->y : ground;
}

// El piso del animal i en (x, z), sin recordarlo.
static float floor_at(const Terrain *t, int i, float x, float z) {
    float ground = terrain_height(t, x, z);
    return i < 0 || i >= GA_MAX_ANIMALS ? ground : fmaxf(ground, terrain_deck(t, x, z, floor_from(i, x, z, ground)));
}

// La montura va a la altura de su jinete (los pies del jugador: en el suelo o en un tablero).
static void floor_update(const GameActions *ga, const Terrain *t, const Player *p) {
    for (int i = 0; i < ga->animal_count && i < GA_MAX_ANIMALS; i++) {
        const Animal *a = &ga->animals[i];
        if (!a->used) continue;
        g_floor[i] = (AnimalFloor){ a->x, a->z, i == ga->mounted && p ? fmaxf(p->pos.y, terrain_height(t, a->x, a->z)) : floor_at(t, i, a->x, a->z) };
    }
}

float fg_animal_ground(const GameActions *ga, const Terrain *t, int i) {
    return i >= 0 && i < GA_MAX_ANIMALS ? floor_at(t, i, ga->animals[i].x, ga->animals[i].z) : 0.0f;
}

static void current_cb(void *ud, int i) {
    (void)ud;
    g_current = i;
}

// Sobre un tablero, para el animal que va arriba (g_current), seco.
static bool on_deck(const Terrain *t, float x, float z) {
    if (g_current < 0 || !g_floor_ga) return false;
    const Animal *a = &g_floor_ga->animals[g_current];
    return terrain_deck(t, x, z, floor_from(g_current, a->x, a->z, terrain_height(t, a->x, a->z))) > -1e8f;
}

static float water_depth_cb(void *ud, float x, float z) {
    const Terrain *t = ud;
    if (hazard_ice_walkable(terrain_ice(t, x, z)) || on_deck(t, x, z)) return 0.0f;
    return terrain_water(t, x, z) - terrain_height(t, x, z);
}

// El hielo donde pisa un animal (src/sim/animals.h: puede romperse bajo el), solo sobre el agua (y no en un puente).
static float ice_cb(void *ud, float x, float z) {
    const Terrain *t = ud;
    return terrain_water(t, x, z) > terrain_height(t, x, z) + WADE_ANKLE && !on_deck(t, x, z) ? terrain_ice(t, x, z) : 0.0f;
}

// Las tierras quemadas (src/sim/quemadas.h): lo quemado del mundo, y los caidos de las manchas que estan armadas cerca
// (src/game/quemadas_game.c), que es donde andan los animales.
static float burnt_cb(void *ud, float x, float z) {
    const Terrain *t = ud;
    return t->world ? world_quemada(t->world, x, z, NULL) : 0.0f;
}

static bool carrion_cb(void *ud, float x, float z, float range, float *cx, float *cz) {
    (void)ud;
    return qg_caido_cerca(x, z, range, cx, cz);
}

// Los refugios del tiempo duro (src/world/terrain.c, terrain_shelter_near): cuevas, rocas y arboles.
static bool shelter_cb(void *ud, float x, float z, float range, float *sx, float *sz) {
    return terrain_shelter_near((const Terrain *)ud, x, z, range, sx, sz);
}

static int free_slot(GameActions *ga) {
    for (int i = 0; i < GA_MAX_ANIMALS; i++) {
        if (ga->animals[i].used) continue;
        if (i >= ga->animal_count) ga->animal_count = i + 1;
        return i;
    }
    return -1;
}

// ------------------------------------------------------------------ aparicion
int fg_spawn_group(GameActions *ga, Species s, float x, float z) {
    const SpeciesDef *d = species_def(s);
    int n = d->group_min + rng_range(&ga->rng, d->group_max - d->group_min + 1);
    int group = d->social ? ga->next_group++ : -1;
    int made = 0;
    for (int k = 0; k < n; k++) {
        int i = free_slot(ga);
        if (i < 0) break;
        float ang = rng_float(&ga->rng) * 2.0f * PI, r = k == 0 ? 0.0f : 1.5f + rng_float(&ga->rng) * 3.5f;
        Animal *a = &ga->animals[i];
        animal_init(a, s, x + cosf(ang) * r, z + sinf(ang) * r);
        a->home_x = x, a->home_z = z;
        a->group = group;
        a->yaw = rng_float(&ga->rng) * 2.0f * PI;
        a->hunger = rng_float(&ga->rng) * 0.6f;
        a->rival_timer = -rng_float(&ga->rng) * 40.0f;
        made++;
    }
    return made;
}

int fg_spawn_one(GameActions *ga, Species s, float x, float z, float yaw) {
    int i = free_slot(ga);
    if (i < 0) return -1;
    Animal *a = &ga->animals[i];
    animal_init(a, s, x, z);
    a->home_x = x, a->home_z = z;
    a->group = -1;
    a->yaw = yaw;
    return i;
}

void fg_init(GameActions *ga, const Terrain *t) {
    ga->next_group = 1;
    // Ganado del campamento y manadas en los alrededores.
    static const struct {
        Species sp;
        float x, z;
    } START[] = {
        { SPECIES_GOAT, -20.0f, 12.0f },     { SPECIES_CALF, -24.0f, 6.0f },     { SPECIES_HORSE, 55.0f, 25.0f },
        { SPECIES_DEER, -55.0f, 40.0f },     { SPECIES_ANTELOPE, 75.0f, 70.0f }, { SPECIES_HARE, 28.0f, 34.0f },
        { SPECIES_DONKEY, -45.0f, -50.0f }, { SPECIES_WOLF, 70.0f, -85.0f },    { SPECIES_BOAR, -85.0f, -25.0f },
        { SPECIES_SHEEP, -14.0f, 19.0f }, // al final: el azar de los de antes no cambia
    };
    for (size_t i = 0; i < sizeof(START) / sizeof(START[0]); i++) {
        if (deep_water(t, START[i].x, START[i].z) && !species_def(START[i].sp)->aquatic) continue;
        fg_spawn_group(ga, START[i].sp, START[i].x, START[i].z);
    }
}

static int habitat_at(const Terrain *t, float x, float z) {
    if (deep_water(t, x, z)) return HAB_WATER;
    if (terrain_height(t, x, z) < SEA_LEVEL) return 0; // bajo el nivel del mar, nada de tierra (world_submerged)
    if (terrain_height(t, x, z) > t->look.snowline - 30.0f) return HAB_COLD; // cumbres nevadas
    return region_habitat(terrain_region(t, x, z));
}

static int pick_species(GameActions *ga, int hab, bool night) {
    float w[SPECIES_COUNT], total = 0.0f;
    for (int s = 0; s < SPECIES_COUNT; s++) {
        const SpeciesDef *d = species_def((Species)s);
        w[s] = (d->habitat & hab) && d->cls != CLASS_LIVESTOCK ? d->rarity : 0.0f;
        if (night && (d->hunt_max > 0.0f || d->cls == CLASS_HOSTILE)) w[s] *= 2.5f; // la noche es de los cazadores
        total += w[s];
    }
    if (total <= 0.0f) return -1;
    float r = rng_float(&ga->rng) * total;
    for (int s = 0; s < SPECIES_COUNT; s++) {
        if (r < w[s]) return s;
        r -= w[s];
    }
    return SPECIES_HARE;
}

static void populate(GameActions *ga, const Player *p, const Terrain *t, bool night, float dt) {
    ga->fauna_timer += dt;
    if (ga->fauna_timer < 5.0f) return;
    ga->fauna_timer = 0.0f;
    int wild = 0;
    for (int i = 0; i < ga->animal_count; i++) {
        Animal *a = &ga->animals[i];
        if (!a->used) continue;
        float d = adist(a, p->pos);
        // Lejos: los salvajes se van (los de la tribu, nunca).
        if (d > DESPAWN_DIST && (a->state == ANIMAL_WILD || a->state == ANIMAL_DEAD) && i != ga->mounted) {
            a->used = false;
            continue;
        }
        if (a->state == ANIMAL_WILD && d < POP_RADIUS) wild++;
    }
    while (ga->animal_count > 0 && !ga->animals[ga->animal_count - 1].used) ga->animal_count--;
    if (wild >= POP_TARGET) return;
    for (int tries = 0; tries < 6; tries++) {
        float ang = rng_float(&ga->rng) * 2.0f * PI, r = SPAWN_MIN + rng_float(&ga->rng) * (SPAWN_MAX - SPAWN_MIN);
        float x = p->pos.x + cosf(ang) * r, z = p->pos.z + sinf(ang) * r;
        if (sqrtf(x * x + z * z) < CAMP_CLEAR) continue;
        // Cerca de una guarida, a menudo aparece su dueño (junto a ella).
        // Las habitadas (forajidos, tribu, imperio) ya no son de fieras: las defienden sus guardias (src/game/cave_game.c).
        int den = wd_den_near(t, p->pos.x, p->pos.z, SPAWN_MAX + 60.0f);
        if (den >= 0 && den < t->world->cave_count && t->world->caves[den].kind >= CAVE_BANDITS) den = -1;
        if (den >= 0 && rng_float(&ga->rng) < 0.5f) {
            const Den *d = &t->world->dens[den];
            float da = rng_float(&ga->rng) * 2.0f * PI;
            fg_spawn_group(ga, (Species)d->species, d->x + cosf(da) * 8.0f, d->z + sinf(da) * 8.0f);
            return;
        }
        int s = pick_species(ga, habitat_at(t, x, z), night);
        if (s >= 0) fg_spawn_group(ga, (Species)s, x, z);
        return;
    }
}

bool fg_spawn_named(GameActions *ga, const char *what, const Player *p, float dist, char *log, size_t len) {
    int s = !strcmp(what, "lobos") ? SPECIES_WOLF : species_find(what);
    if (s < 0) {
        // Tambien en plural ("tigres", "jabalies").
        char buf[48];
        snprintf(buf, sizeof(buf), "%s", what);
        size_t l = strlen(buf);
        if (l > 3 && !strcmp(buf + l - 2, "es")) buf[l - 2] = '\0', s = species_find(buf);
        if (s < 0 && l > 2 && buf[l - 1] == 's') buf[l - 1] = '\0', s = species_find(buf);
        if (s < 0) return false;
    }
    float ang = p->yaw + (rng_float(&ga->rng) - 0.5f) * 0.6f;
    fg_spawn_group(ga, (Species)s, p->pos.x + sinf(ang) * dist, p->pos.z + cosf(ang) * dist);
    snprintf(log, len, T("Aparecen cerca: %s."), T(species_def((Species)s)->name));
    return true;
}

void fg_test_hare(GameActions *ga, float px, float pz, float cam_yaw, const char *how, float dt) {
    static int hare = -1;
    static float done; // m recorridos (vuelve a empezar al cruzar)
    bool run = how && !strcmp(how, "galope");
    float v = run ? 8.0f : 1.2f, span = run ? 16.0f : 4.0f;
    float fx = sinf(cam_yaw), fz = cosf(cam_yaw), sx = fz, sz = -fx; // hacia el jugador y de costado
    float x0 = px - fx * 0.6f - sx * 0.5f * span, z0 = pz - fz * 0.6f - sz * 0.5f * span; // a los pies del jugador
    if (hare < 0) hare = fg_spawn_one(ga, SPECIES_HARE, x0, z0, atan2f(sx, sz));
    if (hare < 0) return;
    done = fmodf(done + v * dt, span);
    Animal *a = &ga->animals[hare];
    a->x = x0 + sx * done, a->z = z0 + sz * done, a->yaw = atan2f(sx, sz);
    a->tx = a->x + sx, a->tz = a->z + sz;
    a->speed = v, a->fleeing = run, a->mode = run ? MODE_FLEE : MODE_GRAZE, a->alert = 0.0f;
}

// Prueba (--corral): un corral delante del jugador, con la tranquera a 2,5 m y hacia el, y seis animales de la tribu
// que lo siguen (dos caballos, uno ensillado; un camello y tres ovejas). Con --tecla f 30 entran; con otra F, salen.
void fg_test_corral(GameActions *ga, Props *props, const Terrain *t, const Player *p) {
    float fx = sinf(p->yaw), fz = cosf(p->yaw), sx = fz, sz = -fx;
    const InvItem *it = props->inv ? inventory_find(props->inv, CORRAL_ID) : NULL;
    float reach = (it ? it->l * 0.5f : 5.0f) + 2.5f, cx = p->pos.x + fx * reach, cz = p->pos.z + fz * reach;
    props_add(props, CORRAL_ID, (Vector3){ cx, terrain_height(t, cx, cz), cz }, p->yaw + PI * 0.5f); // su +u, hacia el jugador
    fg_set_pens(props);
    static const struct {
        Species s;
        float back, side;
        int breed; // MountBreed + 1, o 0
        bool saddle;
    } AT[] = { { SPECIES_HORSE, 3.0f, -2.0f, BREED_STEPPE + 1, true }, { SPECIES_HORSE, 4.5f, 1.5f, BREED_STEPPE_2 + 1, false },
               { SPECIES_CAMEL, 7.0f, -1.0f, BREED_BACTRIAN + 1, false }, { SPECIES_SHEEP, 2.5f, 2.5f, 0, false },
               { SPECIES_SHEEP, 3.5f, 3.5f, 0, false }, { SPECIES_SHEEP, 5.5f, 3.0f, 0, false } };
    for (int k = 0; k < (int)(sizeof(AT) / sizeof(AT[0])); k++) {
        float x = p->pos.x - fx * AT[k].back + sx * AT[k].side, z = p->pos.z - fz * AT[k].back + sz * AT[k].side;
        int i = fg_spawn_one(ga, AT[k].s, x, z, p->yaw);
        if (i < 0) continue;
        Animal *a = &ga->animals[i];
        a->state = AT[k].saddle ? ANIMAL_SADDLED : ANIMAL_TAMED;
        a->mode = MODE_FOLLOW;
        a->breed = (unsigned char)AT[k].breed;
        a->hunger = a->thirst = 0.1f;
        a->alert = a->fear_humans = 0.0f;
        fg_home_camp(ga, x, z, &a->home_x, &a->home_z);
        a->tx = a->home_x, a->tz = a->home_z;
    }
}

// ------------------------------------------------------------------ combate
static float animal_ground(const GameActions *ga, const Animal *a, const Terrain *t) { return floor_at(t, (int)(a - ga->animals), a->x, a->z); }

int fg_grapple_on_player(const GameActions *ga) {
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *a = &ga->animals[i];
        if (alive(a) && a->mode == MODE_GRAPPLE && a->tkind == TGT_HUMAN && a->target == 0) return i;
    }
    return -1;
}

int fg_melee_target(const GameActions *ga, const Terrain *t, Vector3 pos, float yaw, float reach, float *dist) {
    Vector3 fwd = { sinf(yaw), 0, cosf(yaw) };
    int best = -1;
    float best_d = 1e9f;
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *a = &ga->animals[i];
        if (!alive(a) || a->ridden || (species_def(a->species)->flier && a->alt > 2.5f)) continue;
        if (fabsf(animal_ground(ga, a, t) - pos.y) > 3.0f) continue;
        float d = adist(a, pos) - species_def(a->species)->size * 0.3f;
        Vector3 to = Vector3Normalize((Vector3){ a->x - pos.x, 0, a->z - pos.z });
        // El que te tiene agarrado se puede apuñalar aunque este detras o fuera del angulo del golpe.
        bool on_me = a->mode == MODE_GRAPPLE && a->tkind == TGT_HUMAN && a->target == 0;
        if (d < (on_me ? reach + 0.8f : reach + 0.6f) && d < best_d && (on_me || d < 0.8f || Vector3DotProduct(fwd, to) > 0.3f)) best_d = d, best = i;
    }
    if (dist) *dist = best_d;
    return best;
}

int fg_raycast(const GameActions *ga, const Terrain *t, V3 a, V3 d, float *tt, int *part) {
    int best = -1;
    float best_t = 2.0f;
    Vector3 mid = { a.x + d.x * 0.5f, a.y, a.z + d.z * 0.5f };
    float reach = sqrtf(d.x * d.x + d.z * d.z) * 0.5f + 3.5f;
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *an = &ga->animals[i];
        if (!alive(an) || an->ridden || adist(an, mid) > reach) continue;
        BodyPose b;
        animal_body(an, &b);
        V3 pos = { an->x, animal_ground(ga, an, t), an->z };
        float tr;
        int hp = body_raycast(&b, body_to_local(a, pos, an->yaw), body_dir_to_local(d, an->yaw), 1.0f, &tr);
        if (hp >= 0 && tr < best_t) best_t = tr, best = i, *part = hp;
    }
    if (tt) *tt = best_t;
    return best;
}

static int human_index_of(int attacker) {
    for (int h = 0; h < g_ref_count; h++) {
        if (attacker == 0 && g_refs[h].kind == 0) return h;
        if (attacker > 0 && g_refs[h].kind == 1 && g_refs[h].id == attacker) return h;
    }
    return -1;
}

void fg_hurt(GameActions *ga, int idx, float dmg, WoundKind w, int part, int attacker, char *log, size_t len) {
    Animal *a = &ga->animals[idx];
    if (!alive(a)) return;
    const SpeciesDef *d = species_def(a->species);
    bool was_strong = !a->weakened;
    int wi = animal_hurt(ga->animals, ga->animal_count, idx, &ga->rng, dmg, w, part, attacker >= 0, human_index_of(attacker));
    if (wi >= 0 && w != WOUND_BURN && ga->terrain) { // la sangre, de la herida hacia arriba (las quemaduras no sangran)
        float ground = floor_at(ga->terrain, idx, a->x, a->z) + a->alt;
        fxg_blood((Vector3){ a->x, ground + d->size * 0.5f, a->z }, (Vector3){ 0.0f, 0.0f, 0.0f }, ground);
    }
    if (attacker != 0 || !log) return;
    char who[48], dsc[96];
    lower(T(d->name), who, sizeof(who));
    if (a->state == ANIMAL_DEAD) {
        snprintf(log, len, T("Abatiste: %s. F para despiezarlo."), who);
        tg_xp(ga, XP_HUNT, log, len);
    } else if (d->cls == CLASS_TAMEABLE && a->weakened && was_strong && a->state == ANIMAL_WILD) {
        snprintf(log, len, T("El %s está débil: ¡lánzale el lazo (menú) y dale carne!"), who);
    } else if (wi >= 0) {
        wound_describe(&a->h.wounds[wi], true, dsc, sizeof(dsc));
        if (dsc[0] >= 'A' && dsc[0] <= 'Z') dsc[0] = (char)(dsc[0] - 'A' + 'a');
        snprintf(log, len, T("Hieres al %s: %s."), who, dsc);
    }
}

int fg_threat_near(const GameActions *ga, Vector3 pos, float range, float *dist) {
    int best = -1;
    float bd = range;
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *a = &ga->animals[i];
        if (!alive(a) || a->state != ANIMAL_WILD || (species_def(a->species)->flier && a->alt > 2.5f)) continue;
        AnimalClass c = species_def(a->species)->cls;
        if (c != CLASS_HOSTILE && c != CLASS_TAMEABLE && a->tkind != TGT_HUMAN) continue;
        float d = adist(a, pos);
        if (d < bd) bd = d, best = i;
    }
    if (dist) *dist = bd;
    return best;
}

// ------------------------------------------------------------------ enjambres
#define SWARM_CELL 40.0f
#define SWARM_RANGE 3       // celdas alrededor del jugador
#define SWARM_FAR 160.0f
#define HIVE_RANGE 2.5f

static uint32_t cell_hash(unsigned seed, int cx, int cz) {
    uint32_t h = seed * 0x9E3779B1u ^ (uint32_t)cx * 0x85EBCA77u ^ (uint32_t)cz * 0xC2B2AE3Du;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12;
    return h;
}

static Swarm *new_swarm(GameActions *ga) {
    for (int i = 0; i < GA_MAX_SWARMS; i++)
        if (!ga->swarms[i].used) return &ga->swarms[i];
    return NULL;
}

static bool cell_taken(const GameActions *ga, int cx, int cz) {
    for (int i = 0; i < GA_MAX_SWARMS; i++)
        if (ga->swarms[i].used && ga->swarms[i].kind != SWARM_FLIES && ga->swarms[i].cell_x == cx && ga->swarms[i].cell_z == cz)
            return true;
    return false;
}

// Cada celda del mundo tiene (o no) su enjambre, siempre el mismo: peces y mosquitos en
// el agua, colmenas y avisperos en tierra (no en el desierto ni en la nieve).
static void seed_cell(GameActions *ga, const Terrain *t, int cx, int cz) {
    if (cell_taken(ga, cx, cz)) return;
    uint32_t h = cell_hash(t->seed, cx, cz);
    float r = (float)(h & 0xFFFF) / 65536.0f;
    float x = ((float)cx + 0.2f + 0.6f * (float)((h >> 16) & 0xFF) / 255.0f) * SWARM_CELL;
    float z = ((float)cz + 0.2f + 0.6f * (float)((h >> 24) & 0xFF) / 255.0f) * SWARM_CELL;
    if (sqrtf(x * x + z * z) < 30.0f) return; // no en el campamento
    SwarmKind k;
    float y, depth = terrain_water(t, x, z) - terrain_height(t, x, z); // tambien bajo el hielo: ahi se pesca por un agujero
    if (depth > 1.0f) {
        if (r < 0.55f) k = SWARM_FISH;
        else if (r < 0.8f && !hazard_ice_walkable(terrain_ice(t, x, z))) k = SWARM_MOSQUITOES;
        else return;
        y = terrain_water(t, x, z);
        if (k == SWARM_MOSQUITOES) y += 0.2f;
    } else {
        if (depth > 0.6f || terrain_region(t, x, z) == REGION_DESERT || terrain_height(t, x, z) > t->look.snowline - 30.0f) return;
        if (r < 0.12f) k = SWARM_BEES;
        else if (r < 0.2f) k = SWARM_WASPS;
        else return;
        y = terrain_height(t, x, z);
    }
    Swarm *s = new_swarm(ga);
    if (!s) return;
    swarm_init(s, k, x, y, z, &ga->rng);
    s->cell_x = cx, s->cell_z = cz;
}

static void flies_on_corpses(GameActions *ga, const Terrain *t) {
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *a = &ga->animals[i];
        if (!a->used || a->state != ANIMAL_DEAD || a->butchered || a->corpse < 20.0f) continue;
        bool has = false;
        for (int k = 0; k < GA_MAX_SWARMS && !has; k++) {
            const Swarm *s = &ga->swarms[k];
            has = s->used && s->kind == SWARM_FLIES && fabsf(s->hx - a->x) < 1.0f && fabsf(s->hz - a->z) < 1.0f;
        }
        if (has) continue;
        Swarm *s = new_swarm(ga);
        if (!s) return;
        swarm_init(s, SWARM_FLIES, a->x, floor_at(t, i, a->x, a->z), a->z, &ga->rng);
        s->cell_x = i; // el cadaver del que viven
    }
}

static void update_swarms(GameActions *ga, Combat *cb, const Player *p, const Terrain *t, float now, float temp, float dt,
                          char *log, size_t len) {
    ga->swarm_timer += dt;
    ga->sting_timer = fmaxf(0.0f, ga->sting_timer - dt);
    if (ga->swarm_timer > 3.0f) {
        ga->swarm_timer = 0.0f;
        for (int i = 0; i < GA_MAX_SWARMS; i++) { // lejos, o sin su cadaver: fuera
            Swarm *s = &ga->swarms[i];
            if (!s->used) continue;
            float d = dist_xz(s->hx, s->hz, p->pos.x, p->pos.z);
            bool corpse_gone = s->kind == SWARM_FLIES && (s->cell_x >= ga->animal_count || !ga->animals[s->cell_x].used ||
                                                          ga->animals[s->cell_x].state != ANIMAL_DEAD);
            if (d > SWARM_FAR || corpse_gone || (s->kind == SWARM_FISH && swarm_alive(s) == 0)) s->used = false;
        }
        int pcx = (int)floorf(p->pos.x / SWARM_CELL), pcz = (int)floorf(p->pos.z / SWARM_CELL);
        for (int dz = -SWARM_RANGE; dz <= SWARM_RANGE; dz++)
            for (int dx = -SWARM_RANGE; dx <= SWARM_RANGE; dx++) seed_cell(ga, t, pcx + dx, pcz + dz);
        flies_on_corpses(ga, t);
    }
    DayPhase ph = clock_phase(now);
    SwarmCtx c = { p->pos.x, p->pos.y, p->pos.z, cb->player.down, ga->torch_lit && !ga->hands.sheathed,
                   terrain_deep_water(t, p->pos.x, p->pos.z, 1.3f), temp,
                   ph == PHASE_NIGHT, ph == PHASE_DUSK || ph == PHASE_DAWN, water_depth_cb, (void *)t };
    for (int i = 0; i < GA_MAX_SWARMS; i++) {
        Swarm *s = &ga->swarms[i];
        if (!s->used) continue;
        if (s->kind == SWARM_FISH && fish_hidden(t, s->cx, s->cz)) continue; // bajo el hielo o sin agua
        if (s->kind == SWARM_FISH) s->hy = terrain_water(t, s->cx, s->cz);    // el nivel cambia con la estacion
        SwarmHit hit = swarm_update(s, &c, &ga->rng, dt);
        if (!hit.stings) continue;
        cb->player.hp -= hit.damage;
        health_poison(&cb->player, hit.venom);
        if (ga->sting_timer <= 0.0f) {
            char who[48];
            const char *tip = s->kind == SWARM_MOSQUITOES ? T(" (el fuego los espanta)")
                                                          : T(" ¡Corre, métete al agua o usa humo!");
            snprintf(log, len, T("Te pican: %s.%s"), lower(T(swarm_def(s->kind)->name), who, sizeof(who)), tip);
            ga->sting_timer = 4.0f;
        }
    }
}

bool fg_fish(GameActions *ga, const Terrain *t, Vector3 pos, float yaw, float reach, bool spear, char *log, size_t len) {
    float ax = pos.x + sinf(yaw) * reach * 0.8f, az = pos.z + cosf(yaw) * reach * 0.8f;
    if (fish_hidden(t, ax, az)) return false;
    Vector3 at = { ax, terrain_water(t, ax, az) - 0.3f, az };
    for (int i = 0; i < GA_MAX_SWARMS; i++) {
        Swarm *s = &ga->swarms[i];
        if (!s->used || s->kind != SWARM_FISH || dist_xz(s->cx, s->cz, at.x, at.z) > 4.0f) continue;
        if (rng_float(&ga->rng) > (spear ? 0.7f : 0.3f)) {
            snprintf(log, len, "%s", T("Los peces se escapan entre tus piernas."));
            return true;
        }
        if (swarm_catch(s, at.x, at.y, at.z, spear ? 1.4f : 1.0f, 1)) {
            bool kept = ig_store(ga, NULL, &(Player){ .pos = pos }, FRESH_MEAT_ID, 1, 1.0f) == 1;
            snprintf(log, len, "%s", kept ? T("¡Pescaste un pez! (+1 carne fresca)") : T("¡Pescaste un pez! Pero no te cabe: lo sueltas."));
            return true;
        }
    }
    return false;
}

// ------------------------------------------------------------------ la pesca en el hielo
#define ICE_HOLE_AHEAD 1.6f // m delante del jugador
#define ICE_FISH_REACH_P 2.6f // m: el agujero donde se pesca, junto al jugador

bool fg_ice_hole_spot(const GameActions *ga, const Terrain *t, const Player *p, Vector3 *at) {
    float x = p->pos.x + sinf(p->yaw) * ICE_HOLE_AHEAD, z = p->pos.z + cosf(p->yaw) * ICE_HOLE_AHEAD;
    float water = terrain_water(t, x, z);
    if (!hazard_ice_walkable(terrain_ice(t, x, z)) || water - terrain_height(t, x, z) < 1.0f) return false; // hielo sobre agua honda
    for (int i = 0; i < ga->ice_hole_count; i++)
        if (dist_xz(ga->ice_holes[i].x, ga->ice_holes[i].z, x, z) < 2.0f * ICE_HOLE_RADIUS + 0.5f) return false;
    *at = (Vector3){ x, water, z };
    return true;
}

int fg_ice_hole_near(const GameActions *ga, const Player *p) {
    int best = -1;
    float bd = ICE_FISH_REACH_P;
    for (int i = 0; i < ga->ice_hole_count; i++) {
        float d = dist_xz(ga->ice_holes[i].x, ga->ice_holes[i].z, p->pos.x, p->pos.z);
        if (d < bd) bd = d, best = i;
    }
    return best;
}

void fg_ice_hole_open(GameActions *ga, Vector3 at) {
    if (ga->ice_hole_count >= GA_ICE_HOLES) { // el mas viejo se hiela
        memmove(ga->ice_holes, ga->ice_holes + 1, sizeof(ga->ice_holes[0]) * (GA_ICE_HOLES - 1));
        ga->ice_hole_count--;
    }
    ga->ice_holes[ga->ice_hole_count++] = at;
}

bool fg_ice_fish(GameActions *ga, const Player *p, int hole, char *log, size_t len) {
    if (hole < 0 || hole >= ga->ice_hole_count) return false;
    Vector3 h = ga->ice_holes[hole];
    // El banco mas cercano bajo el hielo acude al agujero.
    Swarm *best = NULL;
    float bd = ICE_FISH_REACH;
    for (int i = 0; i < GA_MAX_SWARMS; i++) {
        Swarm *s = &ga->swarms[i];
        if (!s->used || s->kind != SWARM_FISH || swarm_alive(s) <= 0) continue;
        float d = dist_xz(s->cx, s->cz, h.x, h.z);
        if (d < bd) bd = d, best = s;
    }
    if (!best) {
        snprintf(log, len, "%s", T("No pica nada: aquí no hay peces. Prueba en otro lugar del lago, sobre lo más hondo."));
        return false;
    }
    bool spear = hands_out(&ga->hands, HAND_RIGHT) && strstr(ga->hands.right.id, "lanza") != NULL;
    if (rng_float(&ga->rng) >= hazard_ice_fish_chance(swarm_alive(best), bd, spear)) {
        snprintf(log, len, "%s", spear ? T("Nada picó esta vez: espera otro poco.") : T("Nada picó esta vez: espera otro poco (con una lanza en la mano, pican más)."));
        return false;
    }
    swarm_catch(best, best->cx, best->cy, best->cz, 50.0f, 1);
    bool kept = ig_store(ga, NULL, &(Player){ .pos = p->pos }, FRESH_MEAT_ID, 1, 1.0f) == 1;
    snprintf(log, len, "%s", kept ? T("¡Sacaste un pez por el agujero! (+1 carne fresca)") : T("¡Sacaste un pez por el agujero! Pero no te cabe: lo sueltas."));
    return true;
}

bool fg_shot_water(GameActions *ga, const Terrain *t, Vector3 at, bool spear, char *log, size_t len) {
    for (int i = 0; i < GA_MAX_SWARMS; i++) {
        Swarm *s = &ga->swarms[i];
        if (!s->used || s->kind != SWARM_FISH || dist_xz(s->cx, s->cz, at.x, at.z) > 4.0f) continue;
        if (swarm_catch(s, at.x, terrain_water(t, at.x, at.z) - 0.3f, at.z, 1.2f, 1)) {
            ig_store(ga, NULL, &(Player){ .pos = at }, FRESH_MEAT_ID, 1, 1.0f);
            snprintf(log, len, "%s", spear ? T("¡La lanza atraviesa un pez! (+1 carne fresca; la lanza se hunde)")
                                           : T("¡La flecha atraviesa un pez! (+1 carne fresca)"));
            return true;
        }
    }
    return false;
}

bool fg_poke_nest(GameActions *ga, Vector3 pos, float reach) {
    for (int i = 0; i < GA_MAX_SWARMS; i++) {
        Swarm *s = &ga->swarms[i];
        if (!s->used || !swarm_def(s->kind)->nest || dist_xz(s->hx, s->hz, pos.x, pos.z) > reach + 0.5f) continue;
        swarm_provoke(s);
        return true;
    }
    return false;
}

static Swarm *hive_near(GameActions *ga, const Player *p) {
    for (int i = 0; i < GA_MAX_SWARMS; i++) {
        Swarm *s = &ga->swarms[i];
        if (s->used && s->kind == SWARM_BEES && dist_xz(s->hx, s->hz, p->pos.x, p->pos.z) < HIVE_RANGE) return s;
    }
    return NULL;
}

// ------------------------------------------------------------------ los corrales (v0.22.0)
// Los que construye la tribu (BUILD_CORRAL: el prop estructura.campamento.corral), leidos de los props en cada cuadro
// (fg_set_pens). Con F en la tranquera entran los animales de la tribu que andan con el jugador; con Mayus+F salen.
static AnimalPen g_pens[PEN_MAX];
static int g_npens;

void fg_set_pens(const Props *props) {
    static const Inventory *inv;
    static const InvItem *corral;
    if (props->inv != inv) inv = props->inv, corral = inv ? inventory_find(inv, CORRAL_ID) : NULL;
    g_npens = 0;
    for (int i = 0; corral && i < props->count && g_npens < PEN_MAX; i++) {
        const Prop *pr = &props->items[i];
        if (pr->item == corral && !pr->flying) g_pens[g_npens++] = (AnimalPen){ pr->pos.x, pr->pos.z, pr->yaw, corral->l * 0.5f, corral->w * 0.5f };
    }
}

const AnimalPen *fg_pens(int *n) {
    *n = g_npens;
    return g_pens;
}

// La tranquera mas cercana al jugador, a menos de GATE_REACH: su corral, o -1.
static int gate_near(const Player *p, float *dist) {
    int best = -1;
    float bd = GATE_REACH;
    for (int k = 0; k < g_npens; k++) {
        float gx, gz;
        animal_pen_gate(&g_pens[k], &gx, &gz);
        float d = dist_xz(gx, gz, p->pos.x, p->pos.z);
        if (d < bd) bd = d, best = k;
    }
    if (dist) *dist = bd;
    return best;
}

// Los que van al corral: las monturas y el ganado de la tribu, sin jinete.
static bool pen_kind(const Animal *a) {
    AnimalClass c = species_def(a->species)->cls;
    return alive(a) && (a->state == ANIMAL_TAMED || a->state == ANIMAL_SADDLED) && !a->ridden && (c == CLASS_MOUNT || c == CLASS_LIVESTOCK);
}

static bool in_pen(const Animal *a, int k) { return alive(a) && a->penned && animal_pen_at(&g_pens[k], 1, a->home_x, a->home_z, 0.0f) == 0; }

// Cuantos entrarian con el jugador (los de la tribu sueltos, cerca) y cuantos hay adentro del corral k.
static void pen_counts(const GameActions *ga, const Player *p, int k, int *come, int *inside) {
    *come = *inside = 0;
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *a = &ga->animals[i];
        if (in_pen(a, k)) (*inside)++;
        else if (pen_kind(a) && !a->penned && adist(a, p->pos) < PEN_CALL) (*come)++;
    }
}

// F (o Mayus+F) en la tranquera: encierra a los que andan con el jugador, hasta llenarlo; sin ellos, o con Mayus, saca a
// los de adentro, que lo siguen (su casa vuelve a ser el campamento).
static void pen_interact(GameActions *ga, const Player *p, int k, bool out, char *log, size_t len) {
    int come, inside;
    pen_counts(ga, p, k, &come, &inside);
    int room = animal_pen_room(&g_pens[k]) - inside;
    if (!out && come > 0 && room > 0) {
        int n = 0;
        for (int i = 0; i < ga->animal_count && n < room; i++) {
            Animal *a = &ga->animals[i];
            if (pen_kind(a) && !a->penned && adist(a, p->pos) < PEN_CALL && animal_pen_in(a, &g_pens[k])) n++;
        }
        snprintf(log, len, n < come ? T("Encierras %d animales en el corral: ya no caben más.") : T("Encierras %d animales en el corral: ahí no los cazan ni se alejan."), n);
        return;
    }
    if (inside > 0 && (out || come == 0)) {
        float hx, hz;
        fg_home_camp(ga, g_pens[k].x, g_pens[k].z, &hx, &hz);
        for (int i = 0; i < ga->animal_count; i++)
            if (in_pen(&ga->animals[i], k)) animal_pen_out(&ga->animals[i], hx, hz);
        snprintf(log, len, T("Sacas %d animales del corral: te siguen."), inside);
        return;
    }
    snprintf(log, len, "%s", room <= 0 ? T("El corral está lleno (Mayús+F: sacar a los de adentro).") : T("Trae animales de la tribu contigo y pulsa F en la tranquera para encerrarlos."));
}

// ------------------------------------------------------------------ interaccion (F)
static int nearest_interactable(const GameActions *ga, const Player *p, int *what, float *dist) {
    // what: 1 atado (dar de comer), 2 cadaver (despiezar), 3 ganado (ordeñar / sacrificar)
    int best = -1;
    float bd = INTERACT_RANGE;
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *a = &ga->animals[i];
        if (!a->used || a->ridden || (species_def(a->species)->flier && a->alt > 2.0f && a->state != ANIMAL_DEAD)) continue;
        int w = a->state == ANIMAL_BOUND                                                              ? 1
                : a->state == ANIMAL_DEAD && !a->butchered                                             ? 2
                : animal_domestic(a) && a->thirst > 0.5f && water_at_hand(ga, p)                ? 5
                : animal_domestic(a) && a->hunger > 0.3f                                       ? 4
                : a->state == ANIMAL_TAMED && species_def(a->species)->cls == CLASS_LIVESTOCK ? 3
                                                                                                       : 0;
        if (!w) continue;
        float d = adist(a, p->pos) - species_def(a->species)->size * 0.3f;
        if (d < bd) bd = d, best = i, *what = w;
    }
    if (dist) *dist = bd;
    return best;
}

// Agua para dar de beber a un animal: cruda o hervida (a ellos no les hacen nada los espiritus).
static const char *water_at_hand(const GameActions *ga, const Player *p) {
    if (ig_count(ga, NULL, p, WATER_ID) > 0) return WATER_ID;
    if (ig_count(ga, NULL, p, BOILED_ID) > 0) return BOILED_ID;
    return NULL;
}

static void butcher(GameActions *ga, const Player *p, Animal *a, char *log, size_t len, const char *how) {
    int meat = 0, hide = 0;
    if (!animal_butcher(a, &meat, &hide)) return;
    // A lo que lleves encima (o a lo que tengas cerca); lo que no cabe se queda.
    // Los depredadores, el reno y la cabra dan su piel (ropa: src/sim/apparel.h); el resto, pieles curtidas.
    const char *pelt = hide > 0 ? species_pelt(a->species) : NULL;
    int kept = ig_store(ga, NULL, p, FRESH_MEAT_ID, meat, 1.0f) + ig_store(ga, NULL, p, HIDE_ID, pelt ? hide - 1 : hide, 1.0f);
    if (pelt) kept += ig_store(ga, NULL, p, pelt, 1, 1.0f);
    // Para fabricar: plumas de las aves; huesos y tendones de los grandes.
    const SpeciesDef *sd = species_def(a->species);
    if (sd->flier) ig_store(ga, NULL, p, "utileria.material.plumas", 3, 1.0f);
    else if (sd->size >= 1.0f) {
        int k = sd->size >= 2.0f ? 2 : 1;
        ig_store(ga, NULL, p, "utileria.material.hueso", k, 1.0f);
        ig_store(ga, NULL, p, "utileria.material.tendones", k, 1.0f);
    }
    char who[48];
    snprintf(log, len, T("%s %s: +%d carne fresca, +%d pieles%s"), how, lower(T(species_def(a->species)->name), who, sizeof(who)),
             meat, hide, kept < meat + hide ? TextFormat(T(" (no te cabe todo: %d se quedan)"), meat + hide - kept) : ".");
    if (pelt) {
        size_t used = strlen(log);
        if (used + 2 < len) snprintf(log + used, len - used, " %s", TextFormat(T("Una es %s."), lower(inventory_find(ga->inv, pelt) ? T(inventory_find(ga->inv, pelt)->name) : pelt, who, sizeof(who))));
    }
}

float fg_interact_dist(GameActions *ga, const Player *p) {
    if (hive_near(ga, p)) return 0.0f;
    int gate = gate_near(p, NULL);
    if (gate >= 0) { // en la tranquera, F es para el corral (y gana a los animales que lo siguen, que estan al lado)
        int come, inside;
        pen_counts(ga, p, gate, &come, &inside);
        if (come > 0 || inside > 0) return 0.0f;
    }
    int what = 0;
    float d;
    return nearest_interactable(ga, p, &what, &d) >= 0 ? fmaxf(0.0f, d) : 1e9f;
}

void fg_interact(GameActions *ga, const Player *p, bool shift, char *log, size_t len) {
    Swarm *hive = hive_near(ga, p);
    if (hive) { // la miel: con humo, las abejas se calman
        if (ga->torch_lit && !ga->hands.sheathed) {
            swarm_smoke(hive);
            if (hive->honey_taken) {
                snprintf(log, len, "%s", T("Esta colmena ya no tiene miel hoy."));
            } else {
                hive->honey_taken = true;
                ig_store(ga, NULL, p, "utileria.consumible.miel", 2, 1.0f);
                snprintf(log, len, "%s", T("El humo calma a las abejas: tomas miel (+2)."));
            }
        } else {
            swarm_provoke(hive);
            snprintf(log, len, "%s", T("¡Las abejas defienden la colmena! Hace falta humo (antorcha encendida)."));
        }
        return;
    }
    int gate = gate_near(p, NULL);
    if (gate >= 0) {
        int come, inside;
        pen_counts(ga, p, gate, &come, &inside);
        if (come > 0 || inside > 0) {
            pen_interact(ga, p, gate, shift, log, len);
            return;
        }
    }
    int what = 0, i = nearest_interactable(ga, p, &what, NULL);
    if (i < 0) {
        snprintf(log, len, "%s", T("No hay ningún animal con el que hacer algo aquí."));
        return;
    }
    Animal *a = &ga->animals[i];
    char who[48];
    lower(T(species_def(a->species)->name), who, sizeof(who));
    if (what == 1) {
        const char *food = ig_count(ga, NULL, p, FRESH_MEAT_ID) > 0 ? FRESH_MEAT_ID
                           : ig_count(ga, NULL, p, FOOD_ID) > 0    ? FOOD_ID
                                                                   : NULL;
        if (!food) {
            snprintf(log, len, T("Necesitas llevar carne para darle de comer al %s."), who);
            return;
        }
        ig_use(ga, NULL, p, food, 1);
        float hx, hz; // su casa: el campamento mas cercano (antes, siempre el inicial)
        fg_home_camp(ga, a->x, a->z, &hx, &hz);
        animal_feed(a, hx, hz);
        snprintf(log, len, T("Le das carne al %s: ¡ahora es de la tribu y te defenderá!"), who);
        tg_xp(ga, XP_TAME, log, len);
    } else if (what == 5) { // un animal de la tribu con sed: un trago del odre
        const char *w = water_at_hand(ga, p);
        if (w && animal_give_water(a)) {
            ig_use(ga, NULL, p, w, 1);
            snprintf(log, len, T("Das de beber al %s."), who);
        }
    } else if (what == 4) { // un animal de la tribu con hambre: carne o forraje
        bool meat = species_eats_meat(a->species);
        const char *food = meat ? (ig_count(ga, NULL, p, FRESH_MEAT_ID) > 0 ? FRESH_MEAT_ID : ig_count(ga, NULL, p, FOOD_ID) > 0 ? FOOD_ID : NULL)
                                : (ig_count(ga, NULL, p, FODDER_ID) > 0 ? FODDER_ID : NULL);
        if (!food) {
            snprintf(log, len, meat ? T("El %s tiene hambre: necesitas carne, o déjalo cazar.") : T("El %s tiene hambre: necesitas forraje (corta hierba alta con F), o llévalo a pastar."), who);
            return;
        }
        ig_use(ga, NULL, p, food, 1);
        animal_feed_tamed(a, meat);
        snprintf(log, len, T("Das de comer al %s."), who);
    } else if (what == 2) {
        butcher(ga, p, a, log, len, T("Despiezas"));
    } else if (shift) {
        if (animal_slaughter(a)) butcher(ga, p, a, log, len, T("Sacrificas"));
    } else {
        int milk = animal_milk(a);
        if (milk > 0) {
            ig_store(ga, NULL, p, MILK_ID, milk, 1.0f);
            snprintf(log, len, T("Ordeñas la %s: +%d leche."), who, milk);
        } else {
            snprintf(log, len, "%s", species_def(a->species)->milk > 0 ? T("Ya ordeñaste hoy a este animal.")
                                                                 : T("Este animal no da leche (Mayús+F: sacrificar)."));
        }
    }
}

// ------------------------------------------------------------------ la montura
static bool g_mount_winded;
bool fg_mount_winded(void) { return g_mount_winded; }

const char *fg_traits_text(const Animal *a) {
    static char buf[96];
    snprintf(buf, sizeof(buf), T("%s · velocidad %+d %% · aguante %+d %%"), a->sex == SEX_MALE ? T("macho") : T("hembra"),
             (int)lroundf(a->pace * 100.0f), (int)lroundf(a->grit * 100.0f));
    return buf;
}

// El caballo montado se cansa al galope y se repone al paso (src/sim/riding.h).
static void ride_tick(GameActions *ga, const Player *p, float dt, char *log, size_t len) {
    if (ga->mounted < 0) {
        g_mount_winded = false;
        return;
    }
    Animal *a = &ga->animals[ga->mounted];
    bool was = g_mount_winded;
    a->stamina = mount_stamina_step(a->stamina, p->moving && p->stance == STANCE_RUN, p->moving, a->hunger, a->thirst, a->grit, dt);
    g_mount_winded = mount_winded(a->stamina, was);
    if (g_mount_winded && !was) snprintf(log, len, "%s", T("Tu montura está agotada: no galopa hasta recobrar el aliento."));
    else if (was && !g_mount_winded) snprintf(log, len, "%s", T("Tu montura recobró el aliento."));
}

static void update_hint(GameActions *ga, const Player *p) {
    int what = 0, i = nearest_interactable(ga, p, &what, NULL);
    g_hint[0] = '\0';
    if (hive_near(ga, p)) {
        snprintf(g_hint, sizeof(g_hint), "%s", ga->torch_lit ? T("F: tomar miel (el humo calma a las abejas)")
                                                       : T("Colmena: enciende la antorcha (humo) antes de tomar la miel"));
        return;
    }
    int gate = gate_near(p, NULL);
    if (gate >= 0) {
        int come, inside;
        pen_counts(ga, p, gate, &come, &inside);
        int room = animal_pen_room(&g_pens[gate]) - inside;
        if (come > 0 && room > 0 && inside > 0)
            snprintf(g_hint, sizeof(g_hint), T("F: encerrar %d animales · Mayús+F: sacar los %d de adentro"), come < room ? come : room, inside);
        else if (come > 0 && room > 0) snprintf(g_hint, sizeof(g_hint), T("F: encerrar %d animales en el corral"), come < room ? come : room);
        else if (inside > 0) snprintf(g_hint, sizeof(g_hint), come > 0 ? T("Corral lleno · Mayús+F: sacar los %d de adentro") : T("F: sacar los %d animales del corral"), inside);
        if (g_hint[0]) return;
    }
    if (i < 0) return;
    char who[48];
    lower(T(species_def(ga->animals[i].species)->name), who, sizeof(who));
    if (what == 1) snprintf(g_hint, sizeof(g_hint), T("F: dar de comer al %s atado (%.0f s)"), who, ga->animals[i].bound_timer);
    else if (what == 2) snprintf(g_hint, sizeof(g_hint), T("F: despiezar (%s)"), who);
    else if (what == 5) snprintf(g_hint, sizeof(g_hint), T("F: dar de beber al %s (tiene sed)"), who);
    else if (what == 4)
        snprintf(g_hint, sizeof(g_hint), species_eats_meat(ga->animals[i].species) ? T("F: dar carne al %s (tiene hambre)") : T("F: dar forraje al %s (tiene hambre)"), who);
    else if (species_def(ga->animals[i].species)->milk > 0 && !ga->animals[i].milked)
        snprintf(g_hint, sizeof(g_hint), T("F: ordeñar · Mayús+F: sacrificar (%s)"), who);
    else snprintf(g_hint, sizeof(g_hint), T("Mayús+F: sacrificar (%s)"), who);
}

// ------------------------------------------------------------------ actualizacion
void fg_update(GameActions *ga, Combat *cb, Player *p, Troop *troop, const Terrain *t, MemoryMap *mem, float now,
               float temp, bool input_ok, float dt, char *log, size_t len) {
    bool night = clock_is_night(now);
    // El tiempo duro (ventisca o tormenta): los animales de tierra buscan refugio en cuevas, rocas y arboles.
    Climate clim = climate_at(now, t->seed);
    bool harsh = climate_harsh(&clim);
    // Las personas que ven los animales.
    FaunaHuman hu[MAX_HUMANS];
    int n = 0;
    hu[n] = (FaunaHuman){ p->pos.x, p->pos.z, cb->player.down, p->sneaking || p->crouching || ga->hidden, false,
                          cb->player.hp < 0.6f * cb->player.hp_max || health_bleeding(&cb->player), ga->mounted >= 0 };
    g_refs[n++] = (HumanRef){ 0, 0 };
    for (int k = 0; k < troop->count && k < TROOP_MAX; k++) {
        const Member *m = &troop->members[k];
        const Npc *np = &ga->npcs[k];
        if (m->status != STATUS_ACTIVE || np->member_id != m->id || ga_away(ga, m)) continue; // de viaje o de salida: fuera del mundo
        hu[n] = (FaunaHuman){ np->pos.x, np->pos.z, m->health.down, false, false,
                              m->health.hp < 0.6f * m->health.hp_max || health_bleeding(&m->health), false };
        g_refs[n++] = (HumanRef){ 1, m->id };
    }
    for (int e = 0; e < CB_MAX_ENEMIES; e++) {
        const Enemy *en = &cb->enemies[e];
        if (!en->used || en->state == EN_DEAD) continue;
        hu[n] = (FaunaHuman){ en->pos.x, en->pos.z, false, false, true, false, en->mounted };
        g_refs[n++] = (HumanRef){ 2, e };
    }
    g_ref_count = n;
    bool caravan = ga_marching(ga) >= 0; // la tribu migra: el rebaño va con ella (src/sim/camps.h)
    FaunaCtx ctx = { hu, n, p->pos.x, p->pos.z, p->moving && ga->mounted < 0, 0.0f, 0.0f, night, water_depth_cb, (void *)t, ga->grass, caravan, ice_cb,
                     burnt_cb, carrion_cb, g_pens, g_npens, harsh, shelter_cb };
    // El agua la decide la fauna (src/sim/animals.c): vadean hasta su talla, cruzan nadando un rio al huir, al
    // perseguir o siguiendo a la tribu, rodean los lagos y pueden romper el hielo.
    FaunaEvents ev = { .n = 0 };
    g_floor_ga = ga;
    fauna_update_each(ga->animals, ga->animal_count, &ctx, current_cb, &ga->rng, dt, &ev);
    floor_update(ga, t, p); // donde quedo cada uno: en el suelo o sobre un tablero

    for (int e = 0; e < ev.n; e++) {
        const FaunaEvent *f = &ev.ev[e];
        Animal *a = &ga->animals[f->animal];
        char who[48], other[48];
        lower(T(species_def(a->species)->name), who, sizeof(who));
        switch (f->kind) {
        case FEV_BITE_HUMAN: {
            if (f->other < 0 || f->other >= g_ref_count) break;
            const HumanRef *r = &g_refs[f->other];
            Vector3 from = { a->x, floor_at(t, f->animal, a->x, a->z), a->z };
            cb_beast_strike(cb, p, ga, troop, r->kind, r->id, from, f->damage, f->wound, f->venom,
                            T(species_def(a->species)->name), log, len, false);
            break;
        }
        case FEV_GRAPPLE_START: {
            if (f->other < 0 || f->other >= g_ref_count) break;
            const HumanRef *r = &g_refs[f->other];
            if (r->kind == 0 && adist(a, p->pos) < 30.0f)
                snprintf(log, len, T("¡Un %s se te echa encima y te agarra! Mantén K para cubrirte · H para apuñalarlo."), who);
            break;
        }
        case FEV_GRAPPLE_BITE: {
            if (f->other < 0 || f->other >= g_ref_count) break;
            const HumanRef *r = &g_refs[f->other];
            Vector3 from = { a->x, floor_at(t, f->animal, a->x, a->z), a->z };
            cb_beast_strike(cb, p, ga, troop, r->kind, r->id, from, f->damage, f->wound, f->venom,
                            T(species_def(a->species)->name), log, len, true);
            break;
        }
        case FEV_DEATH_HOWL: {
            // El aullido de muerte se oye fuerte, pero no avisa a las personas: solo es un sonido (no se propaga a la IA).
            Vector3 at = { a->x, floor_at(t, f->animal, a->x, a->z), a->z };
            au_play(SND_QUEJIDO, &at, 1.0f);
            if (adist(a, p->pos) < 45.0f) snprintf(log, len, T("El %s aúlla al morir; el grito no alerta a la gente."), who);
            break;
        }
        case FEV_KILL: {
            Animal *v = &ga->animals[f->other];
            lower(T(species_def(v->species)->name), other, sizeof(other));
            if (a->state == ANIMAL_TAMED || a->state == ANIMAL_SADDLED) {
                char msg[96];
                snprintf(msg, sizeof(msg), T("Tu %s caza: %s."), who, other);
                butcher(ga, p, v, log, len, msg);
            } else if (adist(a, p->pos) < 45.0f) {
                snprintf(log, len, T("Cerca de ti, un cazador (%s) abate a su presa (%s)."), who, other);
            }
            break;
        }
        case FEV_RIVAL_WON:
            if (adist(a, p->pos) < 45.0f) snprintf(log, len, T("Rivales (%s) pelean por el territorio: el perdedor se retira."), who);
            break;
        case FEV_BREAK_FREE:
            if (adist(a, p->pos) < 60.0f) snprintf(log, len, T("Se soltó del lazo sin comer: %s. ¡Cuidado!"), who);
            break;
        case FEV_HUNGRY:
            snprintf(log, len, species_eats_meat(a->species) ? T("El %s de la tribu tiene hambre: dale carne (F) o déjalo cazar.")
                                                           : T("El %s de la tribu tiene hambre: llévalo a pastar o dale forraje (F)."),
                     who);
            break;
        case FEV_STARVED: snprintf(log, len, T("El %s se fue: pasó demasiada hambre y vuelve a ser salvaje."), who); break;
        case FEV_THIRSTY: snprintf(log, len, T("El %s de la tribu tiene sed: llévalo al agua o dale de beber (F, con agua)."), who); break;
        case FEV_PARCHED: snprintf(log, len, T("El %s se fue: pasó demasiada sed y vuelve a ser salvaje."), who); break;
        case FEV_ICE:
            if (animal_domestic(a)) snprintf(log, len, T("¡El %s de la tribu rompió el hielo y cayó al agua helada!"), who);
            else if (adist(a, p->pos) < 45.0f) snprintf(log, len, T("El hielo se rompe bajo un %s: forcejea en el agua."), who);
            break;
        case FEV_DROWNED:
            if (animal_domestic(a) || adist(a, p->pos) < 45.0f) snprintf(log, len, T("El %s se ahogó bajo el hielo."), who);
            break;
        default: break;
        }
    }

    // Los pastores alimentan a los animales de la tribu que esten en su campamento (con el acopio).
    static float herd_t = 0.0f;
    if ((herd_t += dt) > 15.0f) {
        herd_t = 0.0f;
        for (int k = 0; k < CAMPS_MAX; k++) {
            CampSite *c = &ga->camps[k];
            if (!c->used || c->migrating) continue; // en marcha, los pastores van en la columna
            int herders = 0;
            for (int m = 0; m < troop->count; m++)
                herders += troop->members[m].status == STATUS_ACTIVE && troop->members[m].camp == k && troop->members[m].role == ROLE_HERDER;
            for (int i = 0; herders > 0 && i < ga->animal_count; i++) {
                Animal *a = &ga->animals[i];
                if (!animal_domestic(a) || a->hunger < 0.5f || adist(a, (Vector3){ c->x, 0, c->z }) > CAMP_RADIUS_M) continue;
                bool meat = species_eats_meat(a->species);
                const char *food = meat ? (stock_count(&c->stock, FRESH_MEAT_ID) > 0 ? FRESH_MEAT_ID : FOOD_ID) : FODDER_ID;
                if (stock_take(&c->stock, food, 1)) animal_feed_tamed(a, meat);
            }
            for (int i = 0; herders > 0 && i < ga->animal_count; i++) { // y les dan de beber
                Animal *a = &ga->animals[i];
                if (!animal_domestic(a) || a->thirst < 0.5f || adist(a, (Vector3){ c->x, 0, c->z }) > CAMP_RADIUS_M) continue;
                if (stock_take(&c->stock, WATER_ID, 1) || stock_take(&c->stock, BOILED_ID, 1)) animal_give_water(a);
            }
        }
    }
    // Cada dia los pastores esquilan las cabras y las ovejas de su campamento: lana para fieltro y abrigos.
    static int shear_day = -1;
    if (clock_day(now) != shear_day) {
        bool first = shear_day < 0;
        shear_day = clock_day(now);
        for (int k = 0; k < CAMPS_MAX && !first; k++) {
            CampSite *c = &ga->camps[k];
            bool herder = false;
            for (int m = 0; c->used && !c->migrating && m < troop->count; m++)
                herder |= troop->members[m].status == STATUS_ACTIVE && troop->members[m].camp == k && troop->members[m].role == ROLE_HERDER;
            for (int i = 0; herder && i < ga->animal_count; i++) {
                const Animal *a = &ga->animals[i];
                if (alive(a) && (a->species == SPECIES_GOAT || a->species == SPECIES_SHEEP) && a->state == ANIMAL_TAMED &&
                    adist(a, (Vector3){ c->x, 0, c->z }) < CAMP_RADIUS_M)
                    stock_add(&c->stock, "utileria.piel.cabra", 1);
            }
        }
    }

    // La montura cayo.
    if (ga->mounted >= 0 && !alive(&ga->animals[ga->mounted])) {
        ga->mounted = -1;
        snprintf(log, len, "%s", T("¡Tu montura cayó! Sigues a pie."));
    }
    // El cuervo domado explora: revela el mapa por donde vuela.
    ga->reveal_timer += dt;
    if (ga->reveal_timer > 2.0f) {
        ga->reveal_timer = 0.0f;
        for (int i = 0; i < ga->animal_count; i++) {
            const Animal *a = &ga->animals[i];
            if (alive(a) && a->species == SPECIES_RAVEN && a->state == ANIMAL_TAMED) memmap_reveal(mem, a->x, a->z, 26.0f, 40.0f, now);
        }
    }
    // Cadaveres: despiezados se retiran enseguida; enteros, al rato.
    for (int i = 0; i < ga->animal_count; i++) {
        Animal *a = &ga->animals[i];
        if (a->used && a->state == ANIMAL_DEAD && ((a->butchered && a->corpse > 4.0f) || a->corpse > CORPSE_KEEP)) a->used = false;
    }
    populate(ga, p, t, night, dt);
    update_swarms(ga, cb, p, t, now, temp, dt, log, len);

    (void)input_ok; // F (src/game/actions_game.c) llama a fg_interact
    ride_tick(ga, p, dt, log, len);
    update_hint(ga, p);
}

#define DOMESTIC_MAX 24  // los de la tribu, entre todos (el resto del arreglo queda para la fauna)
#define CAMP_HERD_MAX 14 // por campamento: con mas, no paren (esperan lugar)

// La cria (src/sim/animals.h): un dia del rebaño de cada campamento, con sus informes. Los potros
// que andan fuera de los campamentos (siguiendote) tambien crecen. Devuelve cuantos nacieron.
static int breed_day(GameActions *ga) {
    bool in_camp[GA_MAX_ANIMALS] = { false };
    int domestic = 0, born_all = 0;
    for (int i = 0; i < ga->animal_count; i++) domestic += alive(&ga->animals[i]) && animal_domestic(&ga->animals[i]);
    for (int k = 0; k < CAMPS_MAX; k++) {
        const CampSite *c = &ga->camps[k];
        if (!c->used || c->migrating) continue; // en marcha no se crian
        int idx[GA_MAX_ANIMALS], n = 0;
        bool was_pregnant[GA_MAX_ANIMALS], was_foal[GA_MAX_ANIMALS];
        for (int i = 0; i < ga->animal_count; i++) {
            const Animal *a = &ga->animals[i];
            if (!alive(a) || !animal_domestic(a) || a->ridden || in_camp[i] || dist_xz(a->x, a->z, c->x, c->z) > CAMP_RADIUS_M + 15.0f) continue;
            was_pregnant[n] = a->pregnant > 0.0f, was_foal[n] = a->foal > 0.0f;
            in_camp[i] = true;
            idx[n++] = i;
        }
        if (!n) continue;
        int room = DOMESTIC_MAX - domestic < CAMP_HERD_MAX - n ? DOMESTIC_MAX - domestic : CAMP_HERD_MAX - n;
        Animal births[4];
        int born = herd_breed_day(ga->animals, idx, n, &ga->rng, BREED_CHANCE, births, room < 0 ? 0 : room > 4 ? 4 : room);
        char who[48];
        for (int j = 0; j < n; j++) {
            const Animal *a = &ga->animals[idx[j]];
            lower(T(species_def(a->species)->name), who, sizeof(who));
            if (!was_pregnant[j] && a->pregnant > 0.0f)
                cg_news(ga, k, TextFormat(T("Quedó preñada una hembra de %s: pare en %.0f días."), who, ceilf(a->pregnant)));
            if (was_foal[j] && animal_adult(a))
                cg_news(ga, k, TextFormat(species_def(a->species)->rideable ? T("La cría de %s ya es adulta: se puede ensillar.") : T("La cría de %s ya es adulta."), who));
        }
        for (int b = 0; b < born; b++) {
            int s = free_slot(ga);
            if (s < 0) break;
            ga->animals[s] = births[b];
            domestic++, born_all++;
            lower(T(species_def(births[b].species)->name), who, sizeof(who));
            cg_news(ga, k, TextFormat(T("Nació una cría de %s (%s)."), who, fg_traits_text(&births[b])));
        }
    }
    for (int i = 0; i < ga->animal_count; i++) { // los potros de viaje tambien crecen
        Animal *a = &ga->animals[i];
        if (!in_camp[i] && alive(a) && a->foal > 0.0f) a->foal = fmaxf(0.0f, a->foal - 1.0f);
    }
    return born_all;
}

void fg_new_day(GameActions *ga, char *log, size_t len) {
    for (int i = 0; i < GA_MAX_SWARMS; i++) ga->swarms[i].honey_taken = false;
    for (int i = 0; i < ga->animal_count; i++)
        if (alive(&ga->animals[i])) {
            animal_new_day(&ga->animals[i]);
            if (ga->animals[i].state != ANIMAL_WILD) health_daily(&ga->animals[i].h, 0.0f); // los de la tribu sanan
        }
    int born = breed_day(ga);
    size_t used = log ? strlen(log) : 0;
    if (born && log && used < len) snprintf(log + used, len - used, T(" Nacieron %d crías (informes del guardián)."), born);
}

// ------------------------------------------------------------------ dibujo
static Color animal_color(const Animal *a) {
    static const Color by_class[] = {
        [CLASS_MOUNT] = { 128, 92, 60, 255 },   [CLASS_TAMEABLE] = { 118, 110, 100, 255 },
        [CLASS_HOSTILE] = { 84, 62, 46, 255 },  [CLASS_PREY] = { 176, 140, 96, 255 },
        [CLASS_LIVESTOCK] = { 214, 204, 184, 255 },
    };
    Color c = by_class[species_def(a->species)->cls];
    if (a->species == SPECIES_TIGER) c = (Color){ 214, 128, 44, 255 };
    if (a->species == SPECIES_RAVEN) c = (Color){ 30, 30, 36, 255 };
    if (a->species == SPECIES_ELEPHANT) c = (Color){ 120, 118, 116, 255 };
    if (a->hit_anim > 0.0f) c = (Color){ 240, 230, 220, 255 };
    if (a->state == ANIMAL_DEAD) c = ColorBrightness(c, a->butchered ? -0.6f : -0.3f);
    return c;
}

static void draw_swarm(const Swarm *s, Props *props, const InvItem *nest, const Terrain *t, float time);

// El clip de cada animal y desde cuando (props_draw_item_track): el ataque, entero; muerto, desde que murio.
static AnimTrack g_animal_track[GA_MAX_ANIMALS];
// La liebre al paso, a saltos (anim_hop_frame): si esta saltando, la vuelta de su salto y lo que su dibujo va corrido de
// la simulacion; y el tiempo del cuadro anterior, para avanzarla.
static bool g_hopping[GA_MAX_ANIMALS];
static float g_hop_cycle[GA_MAX_ANIMALS], g_hop_ahead[GA_MAX_ANIMALS];
static float g_hop_time = -1.0f;

// El modelo de un animal: el de su raza (la montura comprada: Animal.breed), o el de su especie o, si la especie tiene
// variante con modelo (id_2: el ibice, el camello bactriano), la variante para la mitad de ellos (siempre los mismos: por
// su hueco en ga->animals).
static const InvItem *animal_item(const GameActions *ga, Props *props, const Animal *a, int i) {
    static const InvItem *alt[SPECIES_COUNT];
    static bool looked[SPECIES_COUNT];
    const BreedDef *b = a->breed > 0 ? breed_def((MountBreed)(a->breed - 1)) : NULL; // la montura comprada: su raza
    const InvItem *own = b && b->species == a->species ? inventory_find(ga->inv, b->model) : NULL;
    if (own && props_has_model(props, own)) return own;
    const SpeciesDef *d = species_def(a->species);
    const InvItem *it = inventory_find(ga->inv, d->model);
    if ((unsigned)a->species >= SPECIES_COUNT) return it;
    if (!looked[a->species]) {
        char id[96];
        snprintf(id, sizeof id, "%s_2", d->model);
        alt[a->species] = inventory_find(ga->inv, id);
        looked[a->species] = true;
    }
    const InvItem *v2 = alt[a->species];
    if (v2 && (((unsigned)i * 2654435761u) >> 7 & 1u) && props_has_model(props, v2)) return v2;
    return it;
}

// Donde se dibuja un animal (sus pies): en el suelo (o en un tablero) o, en el agua, flotando o vadeando (top: su alto).
static Vector3 animal_pos(const Animal *a, const SpeciesDef *d, const Terrain *t, float top, float time, int i) {
    Vector3 pos = { a->x, floor_at(t, i, a->x, a->z), a->z };
    if (pos.y > terrain_height(t, a->x, a->z) + 0.05f) return pos; // sobre un tablero: en seco
    // En el agua, los anfibios flotan: solo asoma el lomo (el cocodrilo, los ojos). Los de tierra que nadan, el
    // lomo y la cabeza; el que cayo por el hielo, la cabeza, forcejeando.
    float depth = water_depth_cb((void *)t, a->x, a->z);
    if (d->aquatic && depth > 0.3f && a->state != ANIMAL_DEAD)
        pos.y = terrain_water(t, a->x, a->z) - (a->species == SPECIES_CROCODILE && a->mode != MODE_CHASE ? 0.42f : 0.25f);
    else if (a->sunk > 0.0f && a->state != ANIMAL_DEAD)
        pos.y = fmaxf(pos.y, terrain_water(t, a->x, a->z) - top * (0.7f + 0.08f * sinf(time * 6.0f + (float)i)));
    else if (!d->aquatic && !d->flier && depth > species_wade(d) && a->state != ANIMAL_DEAD)
        pos.y = terrain_water(t, a->x, a->z) - top * 0.62f;
    return pos;
}

// La liebre al paso salta (anim_hop_frame): el cuadro del salto en su clip y el dibujo corrido hacia donde mira, sobre
// el suelo de alli. Al empezar, la vuelta arranca sentada donde el dibujo queda en su lugar; al dejar de saltar, lo
// corrido vuelve de a poco.
static void hop_draw(const Animal *a, int i, Props *props, const InvItem *it, const Terrain *t, const char *clip, float tt,
                     float dt, AnimTrack *tr, Vector3 *at) {
    if (a->state == ANIMAL_DEAD || a->ridden) { // quieta en su lugar (y el hueco, limpio para el proximo)
        g_hopping[i] = false, g_hop_ahead[i] = 0.0f;
        return;
    }
    float secs = anim_hops(a->species, clip) && a->speed > 0.0f ? props_clip_seconds(props, it, clip) : 0.0f;
    if (secs > 0.0f) {
        if (!g_hopping[i]) // sentada: ahead = (lo de la vuelta 0) - HOP_STRIDE * vuelta
            g_hop_cycle[i] = fmaxf(0.0f, (anim_hop_frame(0.0f, a->speed, secs).ahead - g_hop_ahead[i]) / HOP_STRIDE);
        g_hopping[i] = true;
        g_hop_cycle[i] += a->speed * dt / HOP_STRIDE;
        g_hop_cycle[i] -= floorf(g_hop_cycle[i]);
        HopFrame f = anim_hop_frame(g_hop_cycle[i], a->speed, secs);
        *tr = (AnimTrack){ .clip = clip, .start = tt - f.clip * secs, .rate = 1.0f }; // ese cuadro, sin fundir
        g_hop_ahead[i] = f.ahead;
    } else {
        g_hopping[i] = false;
        g_hop_ahead[i] *= expf(-8.0f * dt);
    }
    if (fabsf(g_hop_ahead[i]) < 1e-3f) return;
    float x = at->x + sinf(a->yaw) * g_hop_ahead[i], z = at->z + cosf(a->yaw) * g_hop_ahead[i];
    if (fabsf(at->y - a->alt - terrain_height(t, a->x, a->z)) < 1e-3f) at->y = terrain_height(t, x, z) + a->alt; // en tierra
    at->x = x, at->z = z;
}

// El asiento de un animal con el clip de este cuadro (el hueso asiento de las monturas: tools/modelos/rigs.py), donde
// va la pelvis del jinete. Como props_draw_item_track: si cambio de clip, el nuevo desde ahora.
static bool animal_seat(Props *props, const InvItem *it, const Animal *a, Vector3 at, float tt, const AnimTrack *last,
                        Vector3 *seat) {
    const char *clip = anim_animal(a);
    AnimTrack tr = anim_track_next(last, clip, tt); // fundida, como al dibujarlo
    return props_bone_point(props, it, at, a->yaw - PI / 2.0f, &tr, tt, "asiento", seat);
}

bool fg_mount_seat(const GameActions *ga, Props *props, const Terrain *t, float time, Vector3 *seat) {
    if (ga->mounted < 0) return false;
    int i = ga->mounted;
    const Animal *a = &ga->animals[i];
    const InvItem *it = animal_item(ga, props, a, i);
    if (!it || !props_has_model(props, it)) return false;
    Vector3 pos = animal_pos(a, species_def(a->species), t, it->h, time, i);
    return animal_seat(props, it, a, (Vector3){ pos.x, pos.y + a->alt, pos.z }, time + (float)i * 0.37f, &g_animal_track[i], seat);
}

// La silla (tools/modelos/jinete.py) en el asiento de su montura: su asiento, la holgura del jinete debajo de la pelvis.
static bool draw_saddle(Props *props, const InvItem *saddle, Vector3 seat, float yaw) {
    if (!saddle || !props_has_model(props, saddle)) return false;
    Vector3 off = Vector3RotateByAxisAngle((Vector3){ SADDLE_SEAT_X, SADDLE_SEAT_Y + RIDER_SEAT_CLEARANCE, 0.0f }, (Vector3){ 0, 1, 0 }, yaw);
    props_draw_item(props, saddle, Vector3Subtract(seat, off), yaw, 1.0f);
    return true;
}

bool fg_draw_saddle(const GameActions *ga, Props *props, Vector3 seat, float yaw) {
    return draw_saddle(props, inventory_find(ga->inv, SADDLE_ID), seat, yaw);
}

bool fg_draw_saddle_item(Props *props, const Inventory *inv, Vector3 seat, float yaw) {
    return draw_saddle(props, inv ? inventory_find(inv, SADDLE_ID) : NULL, seat, yaw);
}

// Las monturas de adorno: el lugar del clip de cada una (por su id), para fundir el cambio de quieta a pastando o de
// parada a al paso. Uno que no se dibujo en DECO_STALE s queda libre para otra; si no queda ninguno, va sin fundir.
#define DECO_SLOTS 64
#define DECO_STALE 0.5f
typedef struct {
    uint32_t id;
    double drawn; // cuando se dibujo por ultima vez (GetTime); 0: libre
    AnimTrack track;
} DecoSlot;
static DecoSlot g_deco[DECO_SLOTS];

static AnimTrack *deco_track(uint32_t id) {
    double now = GetTime();
    int k = -1;
    for (int i = 0; i < DECO_SLOTS; i++) {
        DecoSlot *s = &g_deco[i];
        if (s->drawn > 0.0 && s->id == id) {
            s->drawn = now;
            return &s->track;
        }
        if (k < 0 && (s->drawn <= 0.0 || now - s->drawn > DECO_STALE)) k = i;
    }
    if (k < 0) return NULL;
    memset(&g_deco[k], 0, sizeof g_deco[k]);
    g_deco[k].id = id, g_deco[k].drawn = now;
    return &g_deco[k].track;
}

void fg_home_camp(const GameActions *ga, float x, float z, float *hx, float *hz) {
    int k = camp_nearest(ga->camps, CAMPS_MAX, x, z, NULL);
    *hx = k >= 0 ? ga->camps[k].x : x, *hz = k >= 0 ? ga->camps[k].z : z;
}

const char *fg_deco_rest_clip(uint32_t id, float time) {
    uint32_t h = id * 2654435761u;
    float span = 8.0f + (float)(h >> 24) / 255.0f * 12.0f; // de 8 a 20 s cada cosa
    return ((int)floorf(time / span + (float)(h & 255u) / 255.0f) & 1) ? "pastar" : "idle";
}

bool fg_draw_deco_mount(Props *props, const Inventory *inv, uint32_t id, MountBreed breed, Vector3 pos, float yaw,
                        const char *clip, float speed, float time, bool saddle, Vector3 *seat) {
    const BreedDef *b = breed_def(breed);
    const InvItem *it = b && inv ? inventory_find(inv, b->model) : NULL;
    if (!it || !props_has_model(props, it)) return false;
    float my = yaw - PI / 2.0f, tt = time + (float)(id & 1023u) * 0.0137f; // cada una a su tiempo; el modelo mira a +X
    float rate = speed > 0.2f ? mount_gait_rate(clip, speed, it->h) : 1.0f;
    AnimTrack *tr = deco_track(id);
    if (!tr) { // sin lugar: sin fundir, y sin asiento (el jinete, a la altura del lomo)
        props_draw_item_anim(props, it, pos, my, clip, tt * rate);
        if (seat) *seat = (Vector3){ pos.x, pos.y + it->h * 0.72f, pos.z };
        return true;
    }
    anim_track_rate(tr, clip, tt, rate);
    props_draw_item_track(props, it, pos, my, clip, tt, 0.0f, tr);
    if (!saddle && !seat) return true;
    Vector3 s;
    if (!props_bone_point(props, it, pos, my, tr, tt, "asiento", &s)) s = (Vector3){ pos.x, pos.y + it->h * 0.72f, pos.z };
    else if (saddle) draw_saddle(props, inventory_find(inv, SADDLE_ID), s, my);
    if (seat) *seat = s;
    return true;
}

void fg_draw_world(const GameActions *ga, Props *props, const Terrain *t, float time) {
    for (int i = 0; i < GA_MAX_SWARMS; i++) {
        const Swarm *s = &ga->swarms[i];
        if (!s->used) continue;
        const char *nest = swarm_def(s->kind)->nest;
        draw_swarm(s, props, nest ? inventory_find(ga->inv, nest) : NULL, t, time);
    }
    const InvItem *saddle = inventory_find(ga->inv, SADDLE_ID);
    float hop_dt = g_hop_time >= 0.0f ? Clamp(time - g_hop_time, 0.0f, 0.1f) : 0.0f;
    g_hop_time = time;
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *a = &ga->animals[i];
        if (!a->used) continue;
        const SpeciesDef *d = species_def(a->species);
        const InvItem *it = animal_item(ga, props, a, i);
        float top = it ? it->h : d->size * 0.6f;
        Vector3 pos = animal_pos(a, d, t, top, time, i);
        bool saddled = false; // la silla, en su asiento (si no tiene, el marcador de siempre)
        if (it && props_has_model(props, it)) {
            // El modelo mira a +X; el animal avanza segun yaw (0 = +Z). El ataque, entero en lo que dura (attack_anim);
            // muerto, el clip desde que murio (corpse): cae una vez y queda en el suelo.
            const char *clip = anim_animal(a);
            float tt = time + (float)i * 0.37f;
            AnimTrack *tr = &g_animal_track[i];
            if (a->state == ANIMAL_DEAD) *tr = (AnimTrack){ .clip = clip, .start = tt - a->corpse, .rate = 1.0f };
            // Montado, la marcha va al ritmo de su velocidad (mount_follow la mide): los cascos no patinan.
            else if (a->ridden) anim_track_rate(tr, clip, tt, mount_gait_rate(clip, a->speed, top));
            Vector3 at = { pos.x, pos.y + a->alt, pos.z };
            hop_draw(a, i, props, it, t, clip, tt, hop_dt, tr, &at); // la liebre al paso, a saltos
            // Su pelaje (src/sim/coats.h): el de su hueco; la liebre, blanca con nieve.
            const Coat *coat = coat_pick(a->species, i, coat_snowy(t->look.snow_cover, pos.y, t->look.snowline));
            if (coat) model_light_coat(coat->rgb, coat_base(a->species)->rgb);
            props_draw_item_track(props, it, at, a->yaw - PI / 2.0f, clip, tt, !strcmp(clip, "atacar") ? a->attack_anim : 0.0f, tr);
            if (coat) model_light_coat(NULL, NULL);
            Vector3 seat;
            if (a->state == ANIMAL_SADDLED && animal_seat(props, it, a, at, tt, tr, &seat))
                saddled = draw_saddle(props, saddle, seat, a->yaw - PI / 2.0f);
        } else {
            // Sin modelo: el mismo cuerpo de capsulas que reciben los impactos.
            BodyPose b;
            animal_body(a, &b);
            Color c = animal_color(a);
            for (int s = 0; s < PART_COUNT; s++) {
                const BodySeg *sg = &b.seg[s];
                if (sg->radius <= 0.0f) continue;
                V3 wa = body_to_world(sg->a, (V3){ pos.x, pos.y, pos.z }, a->yaw);
                V3 wb = body_to_world(sg->b, (V3){ pos.x, pos.y, pos.z }, a->yaw);
                Color sc = s == PART_HEAD ? ColorBrightness(c, -0.15f) : c;
                DrawCapsule((Vector3){ wa.x, wa.y, wa.z }, (Vector3){ wb.x, wb.y, wb.z }, sg->radius, 5, 2, sc);
            }
            if (a->attack_anim > 0.0f && a->state != ANIMAL_DEAD) { // el golpe: un destello hacia delante
                Vector3 f = { sinf(a->yaw), 0, cosf(a->yaw) };
                float y = pos.y + a->alt + d->size * 0.3f;
                DrawLine3D((Vector3){ pos.x, y, pos.z }, (Vector3){ pos.x + f.x * d->reach, y, pos.z + f.z * d->reach },
                           (Color){ 240, 230, 200, 255 });
            }
        }
        if (a->state == ANIMAL_DEAD) continue;
        float y = pos.y + a->alt + top;
        // La marca de los de la tribu, encima; en la que monta el jugador no (asomaba por la cadera del jinete).
        if (a->state != ANIMAL_WILD && i != ga->mounted) DrawCube((Vector3){ pos.x, y + 0.1f, pos.z }, 0.12f, 0.12f, 0.12f, UI_TURQUOISE);
        if (a->state == ANIMAL_SADDLED && !saddled)
            DrawCube((Vector3){ pos.x, pos.y + top * 0.75f, pos.z }, 0.5f, 0.15f, 0.6f, (Color){ 120, 70, 40, 255 });
        if (a->state == ANIMAL_BOUND) { // la cuerda del lazo, a una estaca
            Vector3 stake = { pos.x + 1.2f, pos.y, pos.z + 1.2f };
            DrawCylinderEx(stake, (Vector3){ stake.x, stake.y + 0.5f, stake.z }, 0.04f, 0.04f, 4, (Color){ 110, 80, 50, 255 });
            DrawLine3D((Vector3){ stake.x, stake.y + 0.45f, stake.z }, (Vector3){ pos.x, pos.y + top * 0.7f, pos.z },
                       (Color){ 200, 170, 110, 255 });
        }
        if (a->mode == MODE_SLEEP && animal_sleeps_at_bowl(a)) { // su cuenco de comida, al lado
            float bx = pos.x + sinf(a->yaw + 1.3f) * 0.78f, bz = pos.z + cosf(a->yaw + 1.3f) * 0.78f;
            Vector3 base = { bx, floor_at(t, i, bx, bz) + 0.02f, bz };
            DrawCylinderEx(base, (Vector3){ bx, base.y + 0.09f, bz }, 0.17f, 0.21f, 8, (Color){ 128, 86, 52, 255 });
            DrawCylinderEx((Vector3){ bx, base.y + 0.09f, bz }, (Vector3){ bx, base.y + 0.1f, bz }, 0.18f, 0.18f, 8, (Color){ 64, 44, 28, 255 });
        }
        if (a->state == ANIMAL_WILD && a->weakened && d->cls == CLASS_TAMEABLE) // debil: se puede atar
            DrawCube((Vector3){ pos.x, y + 0.15f, pos.z }, 0.1f, 0.1f, 0.1f, UI_GOLD);
    }
}

static void draw_swarm(const Swarm *s, Props *props, const InvItem *nest, const Terrain *t, float time) {
    if (s->kind == SWARM_FISH && fish_hidden(t, s->cx, s->cz)) return; // bajo el hielo o sin agua
    if (nest) { // colmena o avispero, colgando de un poste
        Vector3 at = { s->hx, s->hy, s->hz };
        if (props_has_model(props, nest)) {
            props_draw_item(props, nest, at, 0.0f, 1.0f);
        } else {
            DrawCylinderEx(at, (Vector3){ at.x, at.y + 1.2f, at.z }, 0.05f, 0.05f, 4, (Color){ 96, 72, 48, 255 });
            Color c = s->kind == SWARM_BEES ? (Color){ 196, 160, 92, 255 } : (Color){ 150, 140, 120, 255 };
            DrawSphere((Vector3){ at.x, at.y + 1.35f, at.z }, 0.22f, c);
        }
    }
    if (!s->active && s->kind != SWARM_FISH) return;
    Color c;
    float sz;
    switch (s->kind) {
    case SWARM_FISH: c = (Color){ 34, 44, 52, 255 }, sz = 0.0f; break; // lomos oscuros
    case SWARM_BEES: c = s->anger > 0.0f ? (Color){ 250, 200, 40, 255 } : (Color){ 220, 180, 60, 255 }, sz = 0.07f; break;
    case SWARM_WASPS: c = (Color){ 230, 150, 30, 255 }, sz = 0.07f; break;
    case SWARM_MOSQUITOES: c = (Color){ 40, 36, 32, 255 }, sz = 0.05f; break;
    default: c = (Color){ 20, 20, 24, 255 }, sz = 0.05f; break;
    }
    for (int i = 0; i < s->n; i++) {
        const SwarmBody *b = &s->b[i];
        if (!b->alive) continue;
        if (s->kind == SWARM_FISH) { // un pez: alargado en la direccion en que nada
            float v = sqrtf(b->vx * b->vx + b->vz * b->vz);
            float dx = v > 0.01f ? b->vx / v : 1.0f, dz = v > 0.01f ? b->vz / v : 0.0f;
            float wig = sinf(time * 9.0f + (float)i) * 0.04f;
            DrawCapsule((Vector3){ b->x - dx * 0.15f + dz * wig, b->y, b->z - dz * 0.15f - dx * wig },
                        (Vector3){ b->x + dx * 0.15f, b->y, b->z + dz * 0.15f }, 0.07f, 4, 2, c);
        } else {
            DrawCube((Vector3){ b->x, b->y, b->z }, sz, sz, sz, c);
        }
    }
}

void fg_draw_overlay(const GameActions *ga, const Terrain *t, Camera3D cam, int w, int h) {
    for (int i = 0; i < ga->animal_count; i++) { // los de la tribu con hambre: un cuenco sobre la cabeza
        const Animal *a = &ga->animals[i];
        bool hungry = a->hunger >= 0.8f, thirsty = a->thirst >= 0.8f;
        if (!animal_domestic(a) || (!hungry && !thirsty) || a->ridden) continue;
        Vector3 pos = { a->x, floor_at(t, i, a->x, a->z) + a->alt + species_def(a->species)->size * 0.55f + 0.9f, a->z };
        Vector3 to = Vector3Subtract(pos, cam.position);
        if (Vector3DotProduct(to, Vector3Subtract(cam.target, cam.position)) <= 0.0f || Vector3Length(to) > 35.0f) continue;
        Vector2 s = GetWorldToScreenEx(pos, cam, w, h);
        float x0 = hungry && thirsty ? s.x - 17 : s.x - 8;
        if (hungry) ui_icon(ICON_ALIMENTAR, x0, s.y - 8, 16, a->hunger > 1.0f ? UI_CARNELIAN : UI_GOLD);
        if (thirsty) ui_icon(ICON_AGUA, hungry ? x0 + 18 : x0, s.y - 8, 16, a->thirst > 1.0f ? UI_CARNELIAN : UI_TURQ_LIGHT);
    }
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *a = &ga->animals[i];
        if (!alive(a) || a->h.hp >= a->h.hp_max * 0.98f) continue;
        Vector3 pos = { a->x, floor_at(t, i, a->x, a->z) + a->alt + species_def(a->species)->size * 0.55f + 0.3f, a->z };
        Vector3 to = Vector3Subtract(pos, cam.position);
        if (Vector3DotProduct(to, Vector3Subtract(cam.target, cam.position)) <= 0.0f || Vector3Length(to) > 30.0f) continue;
        Vector2 s = GetWorldToScreenEx(pos, cam, w, h);
        float frac = Clamp(a->h.hp / a->h.hp_max, 0.0f, 1.0f);
        DrawRectangle((int)s.x - 12, (int)s.y - 2, 24, 4, UI_LEATHER_CRACK);
        DrawRectangle((int)s.x - 11, (int)s.y - 1, (int)(22 * frac), 2, a->state == ANIMAL_WILD ? UI_GOLD : UI_TURQUOISE);
    }
}

void fg_draw_hud(const GameActions *ga, int w, int h) {
    (void)ga;
    if (g_hint[0]) ui_text_centered(g_hint, w / 2, h - 84, 10, UI_TURQUOISE);
}

bool fg_cut_grass(GameActions *ga, Props *props, const Player *p, char *log, size_t len) {
    int best = -1;
    float bd = 2.2f;
    for (int i = 0; i < props->count; i++) {
        if (strcmp(props->items[i].item->id, "mapa.vegetacion.hierba_alta") != 0) continue;
        float d = Vector2Distance((Vector2){ props->items[i].pos.x, props->items[i].pos.z }, (Vector2){ p->pos.x, p->pos.z });
        if (d < bd) bd = d, best = i;
    }
    if (best < 0 || ga->grass == false) return false; // con nieve no hay hierba que cortar
    int kept = ig_store(ga, props, p, FODDER_ID, 2, 1.0f);
    if (!kept) {
        snprintf(log, len, "%s", T("No te cabe más forraje."));
        return true;
    }
    props_remove(props, best);
    snprintf(log, len, T("Cortas hierba alta: +%d forraje para los animales."), kept);
    return true;
}
