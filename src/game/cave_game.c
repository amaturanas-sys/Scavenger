#include "game/cave_game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/audio_game.h"
#include "game/cave_props.h"
#include "game/cave_scene.h"
#include "game/dialog.h"
#include "game/fauna_game.h"
#include "game/input.h"
#include "game/inventory_game.h"
#include "game/naufragios_game.h"
#include "game/water_game.h"
#include "raymath.h"
#include "rlgl.h"
#include "sim/cave_cine.h"
#include "sim/caves.h"
#include "sim/clock.h"
#include "sim/health.h"
#include "sim/lang.h"
#include "sim/rng.h"
#include "sim/world.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "world/hearth.h"

// GameActions guarda una casilla por cueva del mundo (su indice es el de la guarida, src/sim/world.c) y un bit por
// objeto: si cambian CAVES_MAX o CAVE_OBJECTS_MAX, esto no compila.
typedef char cave_slots_match[(GA_CAVES == CAVES_MAX && CAVE_OBJECTS_MAX <= 64 && GA_CAVES <= 64) ? 1 : -1]; // y un bit por cueva (D10)

#define EXPLORE_HALF 2.4f   // m: de costado, lo que alcanza la boca para explorar (F)
#define EXPLORE_FRONT -3.2f // m: desde cuan afuera de la boca (en el plano de la cueva, +z adentro)
#define EXPLORE_BACK 4.3f   // m: hasta el fondo del tunel oscuro de la boca (src/game/world_game.c)
#define GUARD_NEAR 38.0f  // m: a esta distancia de una cueva habitada salen sus guardias (una vez por dia; se la ve a 45)
#define GUARD_BLOCK 18.0f // m: con guardias en pie a esta distancia de la boca no se entra
#define REACH 1.9f        // m: lo que alcanza F
#define CAVE_SPEED 0.85f  // el suelo de la cueva, desparejo: un poco mas lento que afuera
#define TALK_PRISONER 400 // GameActions.talk_mode del dialogo con un prisionero (de 400 a 499: las cuevas)

static const Cave *g_cur;   // esa cueva, desde el ultimo cv_update (el agua de adentro, D6)
static int g_cave = -1;     // la cueva en la que esta el jugador (indice de World.caves), o -1
static Player g_in;         // el jugador adentro: pos en coordenadas de la cueva
static int g_obj = -1;      // lo que alcanza F (un objeto de la cueva), o -1
static char g_hint[160];    // lo que hace F (o por que no se puede)
static int g_talk = -1;     // la celda del prisionero con quien se habla
static uint32_t g_seen;     // las salas que ya viste en esta visita (el plano)
static bool g_steep_told;   // ya se dijo que la bajada no se sube (hasta pisar otra cosa)
static float g_block_told;  // s de juego del ultimo «los guardias te cierran el paso»
static Rectangle g_hint_rect; // el aviso de F, que tambien se toca
static int g_mouth = -1;      // afuera: la cueva en cuya boca esta el jugador (F: explorar), o -1
static int g_loading = -1;    // la cueva que se esta cargando (explorar), o -1
static bool g_loading_drawn;  // ya se mostro «Explorando...»: en el cuadro que sigue se arma la escena
static int g_loading_frames;  // los cuadros desde que se pulso F (si no se llega a mostrar, se arma igual)
static bool g_claimed;        // en este cuadro, F fue para explorar (src/game/actions_game.c no la usa)

// La escena de la entrada a la cueva: el negro del principio y del final se dibuja encima de todo; la camara sigue
// al jugador desde el costado, mirando hacia la boca.
typedef struct {
    bool active;
    int cave;
    CaveCine cine;
    Vector3 cam_pos, cam_target;
    bool cam_init;
    bool saved_sneak, saved_crouch;
    Stance saved_stance;
    float fade_in; // s que le quedan al negro de entrada a la cueva
} CaveEntryCine;
static CaveEntryCine g_cine;

// El combate adentro (D8): el enemigo de cada uno de los que viven alli (cave_dwellers; indice en Combat.enemies, o -1) y
// las bolsas con lo que soltaron (el botin, el arma o el escudo arrancados, las lanzas arrojadas). Las bolsas no se guardan:
// lo que no se recogio se pierde al salir.
#define CAVE_BAGS 12
#define CAVE_BAG_ITEMS 16
typedef struct {
    bool used;
    Vector3 at;
    int n;
    char id[CAVE_BAG_ITEMS][INV_ID_LEN];
    int count[CAVE_BAG_ITEMS];
    float cond[CAVE_BAG_ITEMS];
} CaveBag;
static int g_dwell_enemy[CAVE_DWELLERS_MAX];
static int g_dwell_n;
static CaveBag g_bags[CAVE_BAGS];
static int g_bag = -1; // la bolsa que alcanza F, o -1

// Las trampas (D9): las placas de esta cueva (cave_traps; lo que paso con cada una, en GameActions.cave_traps) y, en el
// reloj de esta visita, cuando disparo cada una (los dardos en el aire).
static CaveTrap g_traps[CAVE_TRAPS_MAX];
static int g_ntraps;
static int g_trap = -1;                   // la placa que alcanza F (trabarla), o -1
static float g_trap_shot[CAVE_TRAPS_MAX]; // s del reloj de la visita; < 0: no disparo en esta visita
static float g_clock;                     // s desde que se entro
static float g_now;                       // el tiempo del juego del ultimo cv_update (el mapa: cuando se marco)

// El escondite (D10): el de esta cueva (cave_hideout; si ya se abrio, en GameActions.cave_hideouts), si se lo golpeo en esta
// visita y lo que se lee un rato despues de abrirlo (lo que marca el trozo de mapa).
static CaveHideout g_hide;
static bool g_has_hide, g_hide_knocked, g_hide_near;
static char g_later[128]; // el registro del juego tiene 128 (src/main.c)
static float g_later_t;
static MemoryMap *g_mem;

// Los sonidos de adentro (D11): el reloj de las gotas (el de GetTime, como cs_draw) y lo que falta para el proximo aleteo.
static float g_drip_clock = -1.0f;
static float g_flutter_t;

// ---------------------------------------------------------------- utiles
static const Cave *cave_at(const Terrain *t, int i) { return i >= 0 && i < t->world->cave_count ? &t->world->caves[i] : NULL; }

static bool is_done(const GameActions *ga, int cave, int obj) {
    return cave >= 0 && cave < GA_CAVES && obj >= 0 && obj < CAVE_OBJECTS_MAX && ((ga->cave_done[cave] >> obj) & 1u);
}

static void set_done(GameActions *ga, int cave, int obj) {
    if (cave >= 0 && cave < GA_CAVES && obj >= 0 && obj < CAVE_OBJECTS_MAX) ga->cave_done[cave] |= (uint64_t)1 << obj;
}

static const char *name_of(const GameActions *ga, const char *id) {
    const InvItem *it = inventory_find(ga->inv, id);
    return it ? T(it->name) : id;
}

// La primera letra en minuscula (los nombres van en medio de una frase); solo ASCII, como en world_game.c.
static void lower_first(char *s) {
    if (s[0] >= 'A' && s[0] <= 'Z') s[0] = (char)(s[0] - 'A' + 'a');
}

static bool lit_kind(int k) { return k == COBJ_TORCH || k == COBJ_FIRE; }

// Lo hecho en la cueva en la que esta (un bit por objeto: tomado, encendido, liberado).
static uint64_t done_bits(const GameActions *ga) { return g_cave >= 0 && g_cave < GA_CAVES ? ga->cave_done[g_cave] : 0u; }

// Donde esta un objeto (lo de la pared, sobre la roca; src/sim/caves.c, cave_object_at).
static Vector3 obj_pos(const Cave *c, int i) {
    float x, y, z;
    cave_object_at(c, i, &x, &y, &z, NULL);
    return (Vector3){ x, y, z };
}

// ---------------------------------------------------------------- moverse adentro
static bool object_blocks(const GameActions *ga, const Cave *c, float x, float z) {
    for (int i = 0; i < c->object_count; i++) {
        const CaveObject *o = &c->objects[i];
        float r = 0.0f;
        switch (o->kind) {
        case COBJ_COLUMN: r = 0.55f; break;
        case COBJ_STALAGMITE: r = 0.3f * o->size; break;
        case COBJ_CELL: r = 0.85f; break;
        case COBJ_CHEST: r = 0.5f; break;
        case COBJ_FIRE: r = c->kind == CAVE_TRIBE ? 1.25f : 0.6f; break; // el de la tribu, con su anillo de piedras
        case COBJ_AMPHORA: r = is_done(ga, g_cave, i) ? 0.0f : 0.3f; break;
        case COBJ_ARMS: r = 0.45f; break;
        default: break;
        }
        if (r <= 0.0f) continue;
        Vector3 at = obj_pos(c, i);
        if ((x - at.x) * (x - at.x) + (z - at.z) * (z - at.z) < r * r) return true;
    }
    int nd = 0;
    const CaveDecor *d = cs_decor(&nd); // las rocas grandes del decorado (src/sim/caves.c, cave_decor)
    return cave_decor_blocked(d, nd, x, z);
}

static bool step_ok(const GameActions *ga, const Cave *c, float x, float z, float nx, float nz) {
    return cave_step_ok(c, x, z, nx, nz) && !object_blocks(ga, c, nx, nz);
}

// Como player_update, pero en la cueva: el suelo de cave_floor, la roca y la bajada sin vuelta (cave_step_ok).
static void move_inside(const GameActions *ga, const Cave *c, Player *q, PlayerInput in, float cam_yaw, float dt, char *log, size_t len) {
    if (in.toggle_sneak) q->sneaking = !q->sneaking;
    if (in.toggle_crouch) q->crouching = !q->crouching;
    float mx = in.move_x, mz = in.move_z, l = sqrtf(mx * mx + mz * mz);
    if (l > 1.0f) mx /= l, mz /= l;
    q->moving = l > 0.05f;
    if (player_winded()) in.run = false;
    if (in.run && q->moving) q->sneaking = false, q->crouching = false;
    q->stance = q->sneaking ? STANCE_SNEAK : (in.run && q->moving ? STANCE_RUN : STANCE_WALK);
    float speed = q->stance == STANCE_SNEAK ? 1.8f : q->stance == STANCE_RUN ? 8.5f : 4.0f;
    if (q->crouching) speed = q->sneaking ? 1.2f : 2.2f;
    speed *= (q->speed_scale > 0.0f ? q->speed_scale : 1.0f) * CAVE_SPEED;
    if (q->moving) {
        float fx = sinf(cam_yaw), fz = cosf(cam_yaw), vx = fx * mz - fz * mx, vz = fz * mz + fx * mx;
        float nx = q->pos.x + vx * speed * dt, nz = q->pos.z + vz * speed * dt;
        if (step_ok(ga, c, q->pos.x, q->pos.z, nx, nz)) q->pos.x = nx, q->pos.z = nz;
        else if (step_ok(ga, c, q->pos.x, q->pos.z, nx, q->pos.z)) q->pos.x = nx; // se desliza junto a la roca
        else if (step_ok(ga, c, q->pos.x, q->pos.z, q->pos.x, nz)) q->pos.z = nz;
        else {
            int where = 0;
            if (cave_floor(c, q->pos.x, q->pos.z, NULL, &where) && where == CAVE_IN_CORRIDOR && !g_steep_told) {
                g_steep_told = true;
                snprintf(log, len, "%s", T("La bajada es demasiado empinada para subirla: busca otra salida por las recámaras."));
            }
        }
        float target = atan2f(vx, vz), diff = atan2f(sinf(target - q->yaw), cosf(target - q->yaw));
        q->yaw += diff * fminf(1.0f, 10.0f * dt);
    }
    player_stamina_tick(q->stance == STANCE_RUN, q->moving, dt);
    float y = q->pos.y;
    int where = 0;
    if (cave_floor(c, q->pos.x, q->pos.z, &y, &where)) {
        q->pos.y = y;
        if (where != CAVE_IN_CORRIDOR) g_steep_told = false;
        if (where >= 0 && where < CAVE_IN_CORRIDOR) g_seen |= 1u << where;
    }
    q->grounded = true, q->vy = 0.0f;
    q->noise = !q->moving ? 0.0f : q->stance == STANCE_RUN ? 1.0f : (q->stance == STANCE_SNEAK ? 0.15f : 0.5f) * (q->crouching ? 0.6f : 1.0f);
}

// ---------------------------------------------------------------- F
static bool interactive(const GameActions *ga, const Cave *c, int i) {
    const CaveObject *o = &c->objects[i];
    if (o->kind == COBJ_PAINTING) return true;
    if (is_done(ga, g_cave, i)) return false;
    int n = 0;
    if (cave_object_loot(c, i, &n)) return true;
    if (o->kind == COBJ_CELL) return o->prisoner != 0;
    return lit_kind(o->kind) && !o->lit;
}

static int nearest_object(const GameActions *ga, const Cave *c) {
    int best = -1;
    float bd = REACH * REACH;
    for (int i = 0; i < c->object_count; i++) {
        if (!interactive(ga, c, i)) continue;
        Vector3 at = obj_pos(c, i);
        float dx = at.x - g_in.pos.x, dz = at.z - g_in.pos.z, d = dx * dx + dz * dz;
        if (fabsf(at.y - g_in.pos.y) > 2.5f) continue;
        if (c->objects[i].kind == COBJ_CELL) d -= 0.5f; // la celda es ancha: se habla desde la reja
        if (d < bd) bd = d, best = i;
    }
    return best;
}

static void hint_for(const GameActions *ga, const Cave *c, int i) {
    g_hint[0] = '\0';
    if (i < 0) return;
    const CaveObject *o = &c->objects[i];
    int n = 0;
    const char *id = cave_object_loot(c, i, &n);
    char what[64] = "";
    if (id) {
        snprintf(what, sizeof(what), "%s", name_of(ga, id));
        lower_first(what);
    }
    switch (o->kind) {
    case COBJ_CHEST: snprintf(g_hint, sizeof(g_hint), "%s", T("F: abrir el cofre")); break;
    case COBJ_AMPHORA: snprintf(g_hint, sizeof(g_hint), T("F: tomar el ánfora (%s)"), what); break;
    case COBJ_ARMS: snprintf(g_hint, sizeof(g_hint), T("F: tomar del depósito de armas (%s)"), what); break;
    case COBJ_VEIN: snprintf(g_hint, sizeof(g_hint), T("F: arrancar la veta (%s)"), what); break;
    case COBJ_NEST: snprintf(g_hint, sizeof(g_hint), T("F: deshacer el nido (%s)"), what); break;
    case COBJ_BONES: snprintf(g_hint, sizeof(g_hint), "%s", T("F: juntar los huesos")); break;
    case COBJ_LOOT: snprintf(g_hint, sizeof(g_hint), T("F: tomar el botín de la fiera (%s)"), what); break;
    case COBJ_WEAPON: snprintf(g_hint, sizeof(g_hint), T("F: tomar el arma abandonada (%s)"), what); break;
    case COBJ_CELL: {
        char who[32];
        snprintf(who, sizeof(who), "%s", T(cave_prisoner_name((PrisonerKind)((o->prisoner - 1) % PRISONER_KINDS))));
        snprintf(g_hint, sizeof(g_hint), T("Enter: hablar con el prisionero (un %s)"), who);
        break;
    }
    case COBJ_TORCH:
        snprintf(g_hint, sizeof(g_hint), "%s", ga->torch_lit ? T("F: encender la antorcha de la pared") : T("Una antorcha apagada: enciende la tuya para prenderla"));
        break;
    case COBJ_FIRE:
        snprintf(g_hint, sizeof(g_hint), "%s", ga->torch_lit ? T("F: encender la fogata") : T("Una fogata apagada: hace falta tu antorcha encendida"));
        break;
    case COBJ_PAINTING: snprintf(g_hint, sizeof(g_hint), "%s", T("F: mirar las pinturas")); break;
    default: break;
    }
}

static const char *RESCUE_NAMES[] = { "Altan", "Bayar", "Chinua", "Dash", "Enkh", "Ganbaatar", "Jargal", "Khongor",
                                      "Mönkhbat", "Nergui", "Odval", "Saran", "Temür", "Tsetseg", "Uyanga", "Zolboo" };

static const char *prisoner_name(int cave, int obj) {
    return RESCUE_NAMES[(unsigned)(cave * 7 + obj * 3) % (sizeof(RESCUE_NAMES) / sizeof(RESCUE_NAMES[0]))];
}

static void open_prisoner(GameActions *ga, const Cave *c, int obj) {
    static const char *SAY[PRISONER_KINDS] = {
        N_("Me agarraron con mis ovejas. Sácame de aquí y te seguiré a donde vayas."),
        N_("Conozco cada sendero de esta tierra. Rompe estas cadenas y cazaré para tu tribu."),
        N_("Me tienen forjando sus armas. Libérame y forjaré las tuyas."),
        N_("No soy como ellos... ya no. Suéltame: no te vas a arrepentir."),
    };
    const CaveObject *o = &c->objects[obj];
    PrisonerKind k = (PrisonerKind)((o->prisoner - 1) % PRISONER_KINDS);
    int pct = cave_betray_percent(c, obj);
    char text[400], who[64], kind[32];
    snprintf(kind, sizeof(kind), "%s", T(cave_prisoner_name(k)));
    snprintf(text, sizeof(text), "%s %s", T(SAY[k]),
             pct < 20 ? T("Se lo ve sincero.") : pct < 40 ? T("No sabes si fiarte.") : T("Tiene mirada de lobo: puede traicionarte."));
    snprintf(who, sizeof(who), T("%s, un %s encadenado"), prisoner_name(g_cave, obj), kind);
    ga->talk_mode = TALK_PRISONER;
    g_talk = obj;
    dlg_begin(&ga->dlg, who, ICON_PERSONA, text);
    ga->dlg.cursor = 0;
    dlg_option(&ga->dlg, ICON_SOLTAR, T("Romper las cadenas"), T("Se une a la tribu, o te traiciona y huye"), true, 1);
    dlg_option(&ga->dlg, ICON_SALIR, T("Dejarlo"), T("Sigue encadenado: puedes volver"), true, 0);
}

// La traicion: te golpea, te roba algo de la mochila (o de los bolsillos) y huye.
static void steal(GameActions *ga, char *what, size_t len) {
    what[0] = '\0';
    Bag *bags[2] = { ga->pack_where == PACKW_WORN ? &ga->backpack : NULL, &ga->pockets };
    int start = (int)(rng_float(&ga->rng) * 97.0f);
    for (int b = 0; b < 2; b++) {
        Bag *g = bags[b];
        if (!g || g->n <= 0) continue;
        int slot = start % g->n, n = g->s[slot].count < 3 ? g->s[slot].count : 3;
        char name[64];
        snprintf(name, sizeof(name), "%s", name_of(ga, g->s[slot].id));
        lower_first(name);
        snprintf(what, len, "%s (%d)", name, n);
        bag_remove_slot(g, slot, n);
        return;
    }
}

static void free_prisoner(GameActions *ga, Combat *cb, Troop *troop, const Cave *c, int obj, char *log, size_t len) {
    static const Role ROLES[PRISONER_KINDS] = { ROLE_HERDER, ROLE_HUNTER, ROLE_SMITH, ROLE_SOLDIER };
    static const unsigned TRAITS[PRISONER_KINDS] = { TRAIT_MERCIFUL, 0u, TRAIT_DEVOUT, TRAIT_AMBITIOUS };
    const CaveObject *o = &c->objects[obj];
    PrisonerKind k = (PrisonerKind)((o->prisoner - 1) % PRISONER_KINDS);
    const char *name = prisoner_name(g_cave, obj);
    char kind[32];
    snprintf(kind, sizeof(kind), "%s", T(cave_prisoner_name(k)));
    set_done(ga, g_cave, obj);
    if (cave_prisoner_joins(c, obj, rng_float(&ga->rng))) {
        int id = troop_recruit(troop, name, TRAITS[k]);
        Member *m = troop_find(troop, id);
        if (!m) {
            snprintf(log, len, T("%s te da las gracias, pero la tribu está llena: se va por su cuenta."), name);
            return;
        }
        troop_assign_role(troop, id, ROLES[k]);
        m->camp = -1; // va con el jugador
        m->pack = PACK_SMALL;
        bag_init_pack(&m->bag, PACK_SMALL);
        m->loyalty = fminf(100.0f, m->loyalty + 20.0f); // le debe la vida
        snprintf(log, len, T("%s, el %s, se une a la tribu: te espera en la boca de la cueva."), name, kind);
        return;
    }
    health_hit(&cb->player, &ga->rng, 10.0f, WOUND_BRUISE, PART_FOREARM_L);
    char what[96];
    steal(ga, what, sizeof(what));
    if (what[0]) snprintf(log, len, T("¡%s (%s) te traiciona: te golpea, te roba %s y huye!"), name, kind, what);
    else snprintf(log, len, T("¡%s (%s) te traiciona: te golpea y huye a la oscuridad!"), name, kind);
}

static void painting_text(const Cave *c, char *log, size_t len) {
    const char *t = c->kind == CAVE_EMPIRE   ? T("Un relieve del imperio: soldados en fila ante un rey, y una lista de lo que guardan aquí.")
                    : c->kind == CAVE_TRIBE  ? T("Pinturas de la tribu: jinetes, ciervos y el sol; cuentan de dónde vinieron.")
                    : c->kind == CAVE_BANDITS ? T("Marcas de los forajidos: rayas por cada caravana asaltada.")
                                              : T("Pinturas muy viejas: manos en ocre y animales que ya no se ven en la estepa.");
    snprintf(log, len, "%s", t);
}

static void interact(GameActions *ga, Troop *troop, const Props *props, const Player *outside, const Cave *c, int i, char *log, size_t len) {
    (void)troop;
    const CaveObject *o = &c->objects[i];
    int n = 0;
    const char *id = cave_object_loot(c, i, &n);
    if (id) {
        int got = ig_store(ga, props, outside, id, n, 1.0f);
        char what[64];
        snprintf(what, sizeof(what), "%s", name_of(ga, id));
        if (got <= 0) {
            snprintf(log, len, T("No te cabe: %s."), what);
            return;
        }
        set_done(ga, g_cave, i);
        lower_first(what);
        if (o->kind == COBJ_CHEST) snprintf(log, len, got < n ? T("Abres el cofre: %d × %s (el resto no te cabe).") : T("Abres el cofre: %d × %s."), got, what);
        else snprintf(log, len, got < n ? T("Tomas %d × %s (el resto no te cabe).") : T("Tomas %d × %s."), got, what);
        return;
    }
    switch (o->kind) {
    case COBJ_CELL: open_prisoner(ga, c, i); break;
    case COBJ_TORCH:
    case COBJ_FIRE:
        if (!ga->torch_lit) {
            snprintf(log, len, "%s", T("Hace falta tu antorcha encendida (la barra rápida)."));
            break;
        }
        set_done(ga, g_cave, i);
        snprintf(log, len, "%s", o->kind == COBJ_TORCH ? T("Enciendes la antorcha de la pared.") : T("Enciendes la fogata: la recámara se ilumina."));
        break;
    case COBJ_PAINTING: painting_text(c, log, len); break;
    default: break;
    }
}

// ---------------------------------------------------------------- el combate adentro (D8)
bool cv_drop_loot(Vector3 at, const LootItem *items, int n) {
    if (g_cave < 0 || !g_cur || n <= 0) return false;
    float y = at.y; // al suelo: si dio contra la roca, hacia el jugador hasta dar con el
    for (int k = 0; k < 8 && !cave_floor(g_cur, at.x, at.z, &y, NULL); k++)
        at.x += (g_in.pos.x - at.x) * 0.3f, at.z += (g_in.pos.z - at.z) * 0.3f;
    at.y = y;
    CaveBag *b = NULL;
    for (int i = 0; i < CAVE_BAGS && !b; i++) // la de al lado (lo del mismo cuerpo), o una nueva
        if (g_bags[i].used && g_bags[i].n < CAVE_BAG_ITEMS && fabsf(g_bags[i].at.x - at.x) < 0.8f && fabsf(g_bags[i].at.z - at.z) < 0.8f)
            b = &g_bags[i];
    for (int i = 0; i < CAVE_BAGS && !b; i++)
        if (!g_bags[i].used) {
            b = &g_bags[i];
            memset(b, 0, sizeof(*b));
            b->used = true, b->at = at;
        }
    if (!b) return false;
    for (int k = 0; k < n && b->n < CAVE_BAG_ITEMS; k++) {
        if (!items[k].id || !items[k].id[0] || items[k].count <= 0) continue;
        snprintf(b->id[b->n], INV_ID_LEN, "%s", items[k].id);
        b->count[b->n] = items[k].count, b->cond[b->n] = items[k].condition, b->n++;
    }
    return true;
}

static int nearest_bag(void) {
    int best = -1;
    float bd = REACH * REACH;
    for (int i = 0; i < CAVE_BAGS; i++) {
        if (!g_bags[i].used) continue;
        float dx = g_bags[i].at.x - g_in.pos.x, dz = g_bags[i].at.z - g_in.pos.z, d = dx * dx + dz * dz;
        if (d < bd && fabsf(g_bags[i].at.y - g_in.pos.y) < 2.0f) bd = d, best = i;
    }
    return best;
}

// F junto a una bolsa: se guarda lo que cabe (como las bolsas de botin de afuera); lo demas se queda en ella.
static void take_bag(GameActions *ga, const Props *props, const Player *outside, int bi, char *log, size_t len) {
    CaveBag *b = &g_bags[bi];
    int kinds = 0, left = 0, w = 0;
    char first[64] = "";
    for (int k = 0; k < b->n; k++) {
        int put = ig_store(ga, props, outside, b->id[k], b->count[k], b->cond[k]);
        if (put > 0 && kinds++ == 0) snprintf(first, sizeof(first), "%s", name_of(ga, b->id[k]));
        b->count[k] -= put;
        left += b->count[k];
        if (b->count[k] <= 0) continue;
        if (w != k) memcpy(b->id[w], b->id[k], INV_ID_LEN), b->count[w] = b->count[k], b->cond[w] = b->cond[k];
        w++;
    }
    b->n = w, b->used = w > 0;
    lower_first(first);
    if (kinds == 0) snprintf(log, len, "%s", T("No te cabe nada de lo que hay en la bolsa."));
    else if (left > 0) snprintf(log, len, T("Recoges lo que cabe del botín (%s...): el resto queda en la bolsa."), first);
    else if (kinds > 1) snprintf(log, len, T("Recoges el botín: %s y más."), first);
    else snprintf(log, len, T("Recoges el botín: %s."), first);
}

static void draw_bags(void) {
    for (int i = 0; i < CAVE_BAGS; i++) {
        if (!g_bags[i].used) continue;
        Vector3 at = g_bags[i].at;
        Color c = cs_shade((Color){ 132, 100, 64, 255 }, (Vector3){ at.x, at.y + 0.3f, at.z });
        DrawSphereEx((Vector3){ at.x, at.y + 0.2f, at.z }, 0.24f, 5, 7, c);
        DrawCylinder((Vector3){ at.x, at.y + 0.38f, at.z }, 0.05f, 0.09f, 0.12f, 6, ColorBrightness(c, -0.25f));
    }
}

// Los que viven adentro (src/sim/caves.h, cave_dwellers): los que no murieron ni se fueron hoy; la fiera, dormida.
static void spawn_dwellers(GameActions *ga, Combat *cb, const Cave *c, int day) {
    int nd = 0;
    const CaveDecor *d = cs_decor(&nd);
    CaveDweller dw[CAVE_DWELLERS_MAX];
    if (ga->cave_fled_day[g_cave] < day) ga->cave_fled[g_cave] = 0; // los que se fueron otro dia ya volvieron
    g_dwell_n = cave_dwellers(c, d, nd, dw, CAVE_DWELLERS_MAX);
    int here = 0;
    for (int i = 0; i < g_dwell_n; i++) {
        bool gone = (((unsigned)ga->cave_dead[g_cave] | (unsigned)ga->cave_fled[g_cave]) >> i) & 1u;
        g_dwell_enemy[i] = gone ? -1 : cb_cave_spawn(cb, dw[i].kind, c->animal_species, dw[i].x, dw[i].z, dw[i].yaw, dw[i].kind == ENEMY_BEAST);
        here += g_dwell_enemy[i] >= 0;
    }
    TraceLog(LOG_INFO, "CUEVA %d: %d habitantes, %d adentro (muertos %04x, idos %04x el dia %d)", g_cave, g_dwell_n, here,
             (unsigned)ga->cave_dead[g_cave], (unsigned)ga->cave_fled[g_cave], ga->cave_fled_day[g_cave]);
}

// Lo que les pasa: el que muere (o se llevan preso) no vuelve; el que huye malherido sale por la boca y vuelve manana.
static void watch_dwellers(GameActions *ga, Combat *cb, int day, char *log, size_t len) {
    for (int i = 0; i < g_dwell_n; i++) {
        int k = g_dwell_enemy[i];
        if (k < 0) continue;
        Enemy *e = &cb->enemies[k];
        if (!e->used || e->state == EN_DEAD) {
            ga->cave_dead[g_cave] |= (uint16_t)(1u << i);
            g_dwell_enemy[i] = -1;
            TraceLog(LOG_INFO, "CUEVA %d: el habitante %d cae", g_cave, i);
        } else if (e->state == EN_FLEE && e->pos.x * e->pos.x + (e->pos.z - 0.6f) * (e->pos.z - 0.6f) < 1.4f * 1.4f) {
            ga->cave_fled[g_cave] |= (uint16_t)(1u << i), ga->cave_fled_day[g_cave] = day;
            e->used = false;
            g_dwell_enemy[i] = -1;
            snprintf(log, len, "%s", T("Sale huyendo por la boca: volverá otro día."));
            TraceLog(LOG_INFO, "CUEVA %d: el habitante %d huye por la boca", g_cave, i);
        }
    }
}

Player *cv_player_mut(void) { return g_cave >= 0 ? &g_in : NULL; }

// ---------------------------------------------------------------- las trampas (D9)
static unsigned trap_bits(const GameActions *ga) { return g_cave >= 0 && g_cave < GA_CAVES ? ga->cave_traps[g_cave] : 0u; }
static bool trap_armed(const GameActions *ga, int i) { return ((trap_bits(ga) >> (2 * i)) & 3u) == 0u; }

static void reset_traps(void) {
    g_ntraps = 0, g_trap = -1, g_clock = 0.0f;
    for (int i = 0; i < CAVE_TRAPS_MAX; i++) g_trap_shot[i] = -1.0f;
}

// Pisar una placa armada (en el paso de (px, pz) a donde quedo): la losa se hunde y de la pared de su lado salen los dardos,
// a las piernas: uno que corta y sangra un poco, otro que apenas roza. Queda disparada, vacia, en la partida.
static void step_traps(GameActions *ga, Combat *cb, float px, float pz, char *log, size_t len) {
    float mx = (px + g_in.pos.x) * 0.5f, mz = (pz + g_in.pos.z) * 0.5f;
    for (int i = 0; i < g_ntraps; i++) {
        const CaveTrap *plate = &g_traps[i];
        if (!trap_armed(ga, i) || (!cave_trap_under(plate, g_in.pos.x, g_in.pos.z) && !cave_trap_under(plate, mx, mz))) continue;
        ga->cave_traps[g_cave] |= (uint8_t)(1u << (2 * i));
        g_trap_shot[i] = g_clock;
        Vector3 out = { 0.0f, plate->y + 0.6f, 0.0f }, hit = out; // D11: el disparo, de la pared de su lado; el golpe, en la otra
        cave_trap_point(plate, 0.0f, CAVE_CORRIDOR_HALF, &out.x, &out.z);
        cave_trap_point(plate, 0.0f, -CAVE_CORRIDOR_HALF, &hit.x, &hit.z);
        au_play(SND_ARCO, &out, 1.0f);
        au_play_later(SND_FLECHA, &hit, 0.9f, 0.16f);
        bool left = rng_float(&ga->rng) < 0.5f;
        health_hit(&cb->player, &ga->rng, 14.0f, WOUND_CUT, left ? PART_THIGH_L : PART_THIGH_R);
        health_hit(&cb->player, &ga->rng, 6.0f, WOUND_CUT, left ? PART_SHIN_R : PART_SHIN_L);
        snprintf(log, len, "%s", T("¡La losa se hunde bajo tus pies y de la pared salen dardos!"));
        TraceLog(LOG_INFO, "CUEVA %d: la trampa %d se dispara", g_cave, i);
    }
}

// La placa que se alcanza para trabarla: armada, a la vista (con la antorcha encendida), delante y a un paso.
static int nearest_trap(const GameActions *ga) {
    if (!ga->torch_lit) return -1;
    int best = -1;
    float bd = REACH * REACH, fx = sinf(g_in.yaw), fz = cosf(g_in.yaw);
    for (int i = 0; i < g_ntraps; i++) {
        float x, z;
        cave_trap_point(&g_traps[i], 0.0f, (CAVE_CORRIDOR_HALF - CAVE_TRAP_OVER) * 0.5f, &x, &z); // su medio
        float dx = x - g_in.pos.x, dz = z - g_in.pos.z, d = dx * dx + dz * dz;
        if (trap_armed(ga, i) && d < bd && dx * fx + dz * fz > 0.0f && fabsf(g_traps[i].y - g_in.pos.y) < 1.5f) bd = d, best = i;
    }
    return best;
}

static void jam_trap(GameActions *ga, int i, char *log, size_t len) {
    ga->cave_traps[g_cave] |= (uint8_t)(2u << (2 * i));
    snprintf(log, len, "%s", T("Trabas la losa con una piedra: ya no se hunde."));
    TraceLog(LOG_INFO, "CUEVA %d: la trampa %d, trabada", g_cave, i);
}

// ---------------------------------------------------------------- el escondite (D10)
void cv_set_memory(MemoryMap *m) { g_mem = m; }

static bool hide_open(const GameActions *ga) { return g_cave >= 0 && g_cave < 64 && ((ga->cave_hideouts >> g_cave) & 1u); }

// La grieta: en la roca, a media altura de la pared falsa.
static Vector3 hide_crack(const Cave *c) {
    const CaveRoom *r = &c->rooms[g_hide.room];
    float wr = cave_wall_radius(c, g_hide.room, g_hide.a) - 0.1f;
    return (Vector3){ r->x + sinf(g_hide.a) * wr, r->floor_y + 1.0f, r->z + cosf(g_hide.a) * wr };
}

// La pared falsa a mano: cerrada, a la vista (con la antorcha encendida se ve la grieta) y el jugador delante, mirandola.
static bool near_hideout(const GameActions *ga) {
    if (!g_has_hide || hide_open(ga) || !ga->torch_lit) return false;
    float dx = g_hide.x - g_in.pos.x, dz = g_hide.z - g_in.pos.z;
    return dx * dx + dz * dz < 1.2f * 1.2f && sinf(g_in.yaw) * sinf(g_hide.a) + cosf(g_in.yaw) * cosf(g_hide.a) > 0.3f;
}

static const char *dist_text(float d) {
    if (d < 1000.0f) return TextFormat(T("%d m"), (int)(d / 10.0f + 0.5f) * 10);
    return TextFormat(T("%d,%d km"), (int)(d / 1000.0f), (int)(fmodf(d, 1000.0f) / 100.0f));
}

// Romperla: lo del nicho va a lo que se lleva (lo que no cabe queda en una bolsa, delante); el trozo de mapa marca su lugar
// en el mapa (M), y lo que marca se lee un rato despues. Queda abierto y vacio en la partida.
static void open_hideout(GameActions *ga, const Props *props, const Player *outside, const Terrain *t, float now, char *log, size_t len) {
    const Cave *c = g_cur;
    CaveLoot lt[CAVE_HIDEOUT_ITEMS];
    LootItem rest[CAVE_HIDEOUT_ITEMS];
    int n = cave_hideout_loot(c, lt, CAVE_HIDEOUT_ITEMS), left = 0;
    ga->cave_hideouts |= (uint64_t)1 << g_cave;
    for (int i = 0; i < n; i++) {
        float cond = !strncmp(lt[i].id, "arma.", 5) || !strncmp(lt[i].id, "armadura.", 9) ? 0.7f : 1.0f; // viejas, pero sirven
        int put = ig_store(ga, props, outside, lt[i].id, lt[i].count, cond);
        if (put < lt[i].count) rest[left++] = (LootItem){ lt[i].id, lt[i].count - put, cond };
    }
    if (left) cv_drop_loot((Vector3){ g_hide.x, g_hide.y, g_hide.z }, rest, left);
    snprintf(log, len, "%s", left ? T("Rompes la pared falsa: plata, armas, un trozo de mapa... Lo que no cabe queda ahí.")
                                  : T("Rompes la pared falsa y vacías el nicho: plata, armas y un trozo de mapa."));
    float skip[2 * MEMMAP_MAX_MARKERS], x = 0.0f, z = 0.0f;
    int ns = 0;
    for (int i = 0; g_mem && i < g_mem->marker_count; i++) skip[2 * ns] = g_mem->markers[i].x, skip[2 * ns + 1] = g_mem->markers[i].z, ns++;
    MapPieceKind k = MAP_PIECE_RUIN;
    if (g_mem && t && t->world && world_map_piece_place(t->world, g_cave, skip, ns, &x, &z, &k) && memmap_add_marker(g_mem, x, z, MARKER_INTEREST, 30.0f) >= 0) {
        memmap_reveal(g_mem, x, z, 45.0f, 90.0f, now);
        float dx = x - c->x, dz = z - c->z;
        snprintf(g_later, sizeof(g_later), T("Lees el trozo de mapa: marca %s a %s al %s (M)."), T(cave_map_piece_name(k)),
                 dist_text(sqrtf(dx * dx + dz * dz)), world_compass(dx, dz));
        TraceLog(LOG_INFO, "CUEVA %d: el trozo de mapa marca %s en (%.0f, %.0f)", g_cave, cave_map_piece_name(k), (double)x, (double)z);
    } else snprintf(g_later, sizeof(g_later), "%s", T("Lees el trozo de mapa: lo que marca ya lo conocías."));
    g_later_t = g_clock + 3.5f;
    TraceLog(LOG_INFO, "CUEVA %d: el escondite, abierto (%d cosas, %d quedan en la bolsa)", g_cave, n, left);
}

static void knock_hideout(GameActions *ga, const Props *props, const Player *outside, const Terrain *t, float now, char *log, size_t len) {
    if (!g_hide_knocked) {
        g_hide_knocked = true;
        snprintf(log, len, "%s", T("La pared suena hueca."));
        return;
    }
    open_hideout(ga, props, outside, t, now, log, len);
}

// ---------------------------------------------------------------- entrar y salir
// Entrar: primero se arma la escena de la cueva (src/game/cave_scene.c, aparte del mundo); si no cupo, no se entra.
static bool enter(GameActions *ga, Combat *cb, Player *p, const Terrain *t, int idx, float *cam_yaw, int day, char *log, size_t len) {
    const Cave *c = cave_at(t, idx);
    if (!c) return false;
    if (!cs_load(c, idx)) {
        snprintf(log, len, "%s", T("No hay memoria para explorar esta cueva."));
        return false;
    }
    cp_preload(c);
    CsStats st = cs_stats();
    TraceLog(LOG_INFO, "CUEVA %d: %d trozos de roca (%d vertices, %d triangulos), %d del decorado, %d modelos de voxeles (%d triangulos, el mayor %d), %.0f ms",
             idx, st.chunks, st.vertices, st.triangles, st.decor, st.models, st.model_tris, st.model_max, (double)st.load_ms);
    g_cave = idx;
    g_in = *p;
    float x = 0.0f, z = 0.0f, yaw = 0.0f, y = 0.0f;
    cave_entry(c, &x, &z, &yaw);
    cave_floor(c, x, z, &y, NULL);
    (void)yaw;
    g_in.pos = (Vector3){ x, y, z };
    // Sin girar de golpe: el jugador y la camara siguen mirando adonde miraban (en la cueva, el angulo se cuenta
    // desde su eje: el del mundo menos el de la boca).
    g_in.yaw = p->yaw - c->yaw, g_in.vy = 0.0f, g_in.grounded = true, g_in.covered = g_in.peeking = false, g_in.draw_lift = 0.0f;
    *cam_yaw -= c->yaw;
    // Para el mundo, el jugador queda en la boca, del lado de afuera.
    cave_to_world(c, 0.0f, -0.8f, &p->pos.x, &p->pos.z);
    p->pos.y = terrain_height(t, p->pos.x, p->pos.z);
    p->yaw = c->yaw, p->covered = p->peeking = false, p->moving = false;
    g_seen = 0, g_obj = -1, g_talk = -1, g_steep_told = false, g_hint[0] = '\0';
    ga_set_in_cave(true);
    // El combate, adentro (D8): los de afuera esperan aparte; aparecen los que viven alli.
    g_cur = c;
    memset(g_bags, 0, sizeof(g_bags)), g_bag = -1;
    int nd = 0;
    const CaveDecor *d = cs_decor(&nd);
    cb_cave_enter(cb, c, d, nd, p);
    spawn_dwellers(ga, cb, c, day);
    reset_traps();
    g_ntraps = cave_traps(c, g_traps, CAVE_TRAPS_MAX); // D9: como quedaron (GameActions.cave_traps)
    g_has_hide = cave_hideout(c, d, nd, &g_hide), g_hide_knocked = g_hide_near = false, g_later[0] = '\0'; // D10
    char kind[48];
    snprintf(kind, sizeof(kind), "%s", T(cave_kind_name(c->kind)));
    const char *how = c->kind == CAVE_ANIMAL      ? T("Huele a fiera.")
                      : c->kind == CAVE_ABANDONED ? T("Hace mucho que nadie vive aquí.")
                                                  : T("Hay antorchas al fondo: alguien vive aquí.");
    if (ga->torch_lit) snprintf(log, len, T("Cueva: %s. %s"), kind, how);
    else snprintf(log, len, T("Cueva: %s. Está oscuro: enciende la antorcha."), kind);
    return true;
}

static void leave(GameActions *ga, Combat *cb, Player *p, const Terrain *t, float *cam_yaw, char *log, size_t len) {
    const Cave *c = cave_at(t, g_cave);
    cb_cave_leave(cb); // los de afuera vuelven; los de adentro quedan alli (los vivos aparecen otra vez al volver)
    memset(g_bags, 0, sizeof(g_bags)), g_bag = -1, g_dwell_n = 0;
    reset_traps();
    g_has_hide = g_hide_near = false, g_later[0] = '\0';
    ga_set_flame_draft(0.0f, 0.0f);
    if (c) {
        cave_to_world(c, 0.0f, -1.6f, &p->pos.x, &p->pos.z);
        p->pos.y = terrain_height(t, p->pos.x, p->pos.z);
        p->yaw = g_in.yaw + c->yaw; // como al entrar: sin girar de golpe
        *cam_yaw += c->yaw;
    }
    p->sneaking = g_in.sneaking, p->crouching = g_in.crouching, p->stance = g_in.stance;
    if (ga->dlg.open && ga->talk_mode == TALK_PRISONER) dlg_close(&ga->dlg);
    g_cave = -1, g_talk = -1, g_obj = -1, g_hint[0] = '\0';
    ga_set_in_cave(false);
    cp_unload(), cs_unload(); // afuera, la cueva no ocupa nada
    snprintf(log, len, "%s", T("Sales de la cueva."));
}

// La escena de la entrada (src/sim/cave_cine.h): el jugador se para delante de la boca, guarda lo que llevaba y
// empuna la mejor espada en la derecha y la antorcha en la izquierda (guardadas); el cuerpo recibe el clip de cada fase.
static void place_cutscene_player(Player *p, const Terrain *t, const Cave *c) {
    float wx = 0.0f, wz = 0.0f;
    cave_to_world(c, 0.0f, g_cine.cine.z, &wx, &wz);
    p->pos = (Vector3){ wx, terrain_height(t, wx, wz), wz };
    p->yaw = c->yaw, p->vy = 0.0f, p->grounded = true, p->covered = p->peeking = false;
    p->moving = g_cine.cine.phase == CAVE_CINE_WALK, p->stance = STANCE_WALK;
}

static void cutscene_hands(GameActions *ga) {
    Hands *h = &ga->hands;
    bool r = g_cine.cine.sword_out, l = g_cine.cine.torch_out;
    h->sheathed = !r && !l;
    h->right_away = !h->sheathed && h->right.id[0] && !r;
    h->left_away = !h->sheathed && h->left.id[0] && !l;
    ga->torch_lit = g_cine.cine.torch_lit && l && strstr(h->left.id, "antorcha") != NULL;
}

// La camara de costado en el espacio de la cueva: a un lado del jugador, un poco atras, mas alta que el y mirando
// delante de el hacia la boca (el angulo inclinado hacia la entrada).
static void cutscene_camera_goal(const Terrain *t, const Cave *c, const Player *p, Vector3 *pos, Vector3 *tgt) {
    float side, back, ahead, height, look_h;
    cave_cine_camera(&g_cine.cine, &side, &back, &ahead, &height, &look_h);
    float wx = 0.0f, wz = 0.0f, tx = 0.0f, tz = 0.0f;
    cave_to_world(c, side, g_cine.cine.z - back, &wx, &wz);
    cave_to_world(c, 0.0f, g_cine.cine.z + ahead, &tx, &tz);
    *pos = (Vector3){ wx, fmaxf(terrain_height(t, wx, wz) + 1.1f, p->pos.y + height), wz };
    // A la altura del medio entre los pies del jugador y el suelo de adelante: la boca suele estar en una ladera que sube.
    *tgt = (Vector3){ tx, 0.5f * (p->pos.y + terrain_height(t, tx, tz)) + look_h, tz };
}

static bool start_cutscene(GameActions *ga, Player *p, const Terrain *t, int idx, float *cam_yaw) {
    const Cave *c = cave_at(t, idx);
    if (!c || g_cine.active) return false;
    const InvItem *sword = inventory_find(ga->inv, ga_best_weapon(ga, "arma.corta.sable"));
    if (!sword) sword = inventory_find(ga->inv, "arma.corta.sable");
    const InvItem *torch = inventory_find(ga->inv, "utileria.objeto.antorcha");
    Hands *h = &ga->hands;
    hands_clear(h, HAND_RIGHT), hands_clear(h, HAND_LEFT);
    if (sword) hands_equip(h, sword, HAND_RIGHT);
    if (torch) hands_equip(h, torch, HAND_LEFT);
    h->sheathed = true, h->right_away = h->left_away = false;
    ga->torch_lit = false;
    g_cine.active = true, g_cine.cave = idx, g_cine.cam_init = false, g_cine.fade_in = 0.0f;
    g_cine.saved_sneak = p->sneaking, g_cine.saved_crouch = p->crouching, g_cine.saved_stance = p->stance;
    cave_cine_start(&g_cine.cine, 0.0f, 0.0f);
    place_cutscene_player(p, t, c);
    cutscene_hands(ga);
    ga_set_forced_clip(cave_cine_clip(&g_cine.cine));
    cutscene_camera_goal(t, c, p, &g_cine.cam_pos, &g_cine.cam_target);
    g_cine.cam_init = true;
    *cam_yaw = c->yaw;
    g_mouth = -1, g_loading = -1, g_hint[0] = '\0';
    return true;
}

static void update_cutscene(GameActions *ga, Combat *cb, Player *p, const Terrain *t, const Cave *c, float *cam_yaw,
                            float world_time, float dt, char *log, size_t len) {
    cave_cine_advance(&g_cine.cine, dt);
    place_cutscene_player(p, t, c);
    cutscene_hands(ga);
    ga_set_forced_clip(cave_cine_clip(&g_cine.cine));
    Vector3 want_pos, want_tgt;
    cutscene_camera_goal(t, c, p, &want_pos, &want_tgt);
    if (!g_cine.cam_init) g_cine.cam_pos = want_pos, g_cine.cam_target = want_tgt, g_cine.cam_init = true;
    else {
        float k = 1.0f - expf(-4.5f * dt);
        g_cine.cam_pos = Vector3Lerp(g_cine.cam_pos, want_pos, k);
        g_cine.cam_target = Vector3Lerp(g_cine.cam_target, want_tgt, k);
    }
    if (!g_cine.cine.done) return;
    p->moving = false;
    p->sneaking = g_cine.saved_sneak, p->crouching = g_cine.saved_crouch, p->stance = g_cine.saved_stance;
    int idx = g_cine.cave;
    g_cine.active = false, g_cine.cave = -1;
    ga_set_forced_clip(NULL);
    if (enter(ga, cb, p, t, idx, cam_yaw, clock_day(world_time), log, len)) g_cine.fade_in = CAVE_CINE_IN_S;
    else g_cine.fade_in = 0.0f;
}

// Afuera: los guardias de las cuevas habitadas cercanas y la boca. En el umbral o en el tunel de la boca, F explora: se
// juega la escena de la entrada (desenfundar, encender la antorcha, acercarse) y el negro del final da el cambio adentro.
static void outside(GameActions *ga, Combat *cb, const Props *props, Player *p, const Terrain *t, float *cam_yaw, float world_time,
                    bool input_ok, char *log, size_t len) {
    const World *w = t->world;
    int day = clock_day(world_time);
    for (int i = 0; i < w->cave_count && i < GA_CAVES; i++) {
        const Cave *c = &w->caves[i];
        float dx = c->x - p->pos.x, dz = c->z - p->pos.z, d2 = dx * dx + dz * dz;
        if (c->kind < CAVE_BANDITS || d2 > GUARD_NEAR * GUARD_NEAR || ga->cave_guards_day[i] == day) continue;
        ga->cave_guards_day[i] = day; // una vez por dia
        float gx = 0.0f, gz = 0.0f;
        cave_to_world(c, 0.0f, -4.0f, &gx, &gz);
        cb_spawn_party_at(cb, c->kind == CAVE_EMPIRE ? "guardia_imperial" : c->kind == CAVE_TRIBE ? "guerreros_cueva" : "guardia_cueva",
                          (Vector3){ gx, terrain_height(t, gx, gz), gz }, t, log, len);
    }
    g_mouth = -1;
    g_hint[0] = '\0';
    if (ga->climbing || ga->dlg.open || cb->player.down) return;
    for (int i = 0; i < w->cave_count && i < GA_CAVES && g_mouth < 0; i++) {
        float lx = 0.0f, lz = 0.0f;
        cave_from_world(&w->caves[i], p->pos.x, p->pos.z, &lx, &lz);
        if (lz >= EXPLORE_FRONT && lz <= EXPLORE_BACK && fabsf(lx) <= EXPLORE_HALF) g_mouth = i;
    }
    if (g_mouth < 0) return;
    const Cave *c = &w->caves[g_mouth];
    Vector3 mouth = { c->x, 0.0f, c->z };
    bool guarded = cb_hostiles_near(cb, mouth, GUARD_BLOCK) > 0;
    bool held = fg_grapple_on_player(ga) >= 0; // un animal agarrado al jugador no entra con el a la escena
    snprintf(g_hint, sizeof(g_hint), "%s", ga->mounted >= 0 ? T("A caballo no se entra en la cueva: desmonta primero.")
                                           : held          ? T("Un animal te tiene agarrado: quítatelo de encima primero.")
                                           : guarded       ? T("Hay enemigos en pie junto a la boca: no te dejan entrar.")
                                                           : T("F: explorar la cueva"));
    bool press = input_ok && ga->doing < 0 && (input_action_pressed(KA_INTERACT) || ui_click(g_hint_rect));
    if (!press || props_nearest(props, p->pos, REACH, true) >= 0) return; // con algo a mano, F lo toma (actions_game.c)
    g_claimed = true;
    if (ga->mounted >= 0 || held || guarded) {
        if (world_time - g_block_told > 2.0f) g_block_told = world_time, snprintf(log, len, "%s", g_hint);
        return;
    }
    start_cutscene(ga, p, t, g_mouth, cam_yaw);
}

// ---------------------------------------------------------------- lo publico
const Player *cv_player(void) { return g_cave >= 0 ? &g_in : NULL; }
bool cv_inside(void) { return g_cave >= 0; }
int cv_cave(void) { return g_cave; }
bool cv_floor(float x, float z, float *y) { return g_cave >= 0 && g_cur && cave_floor(g_cur, x, z, y, NULL); }

int cv_water(void) {
    if (g_cave < 0 || !g_cur) return CAVE_WATER_NONE;
    int where = -1, n = 0;
    if (!cave_floor(g_cur, g_in.pos.x, g_in.pos.z, NULL, &where) || where < 0 || where >= CAVE_IN_CORRIDOR) return CAVE_WATER_NONE;
    const CaveDecor *d = cs_decor(&n);
    return (int)cave_water_at(d, n, where, g_in.pos.x, g_in.pos.z, sinf(g_in.yaw), cosf(g_in.yaw));
}

float cv_air(float outside, float *fire) {
    if (fire) *fire = 0.0f;
    if (g_cave < 0 || !g_cur) return outside;
    int n = 0;
    const CaveDecor *d = cs_decor(&n);
    return cave_temperature(g_cur, d, n, outside, g_in.pos.x, g_in.pos.z, fire);
}

bool cv_loading(void) { return g_loading >= 0; }
bool cv_claimed_interact(void) { return g_claimed; }
bool cv_cutscene_active(void) { return g_cine.active; }
void cv_cutscene_skip(void) {
    if (g_cine.active) cave_cine_skip(&g_cine.cine);
}
bool cv_cutscene_transition(void) { return g_cine.active || g_cine.fade_in > 0.0f; }
void cv_cutscene_camera(Camera3D *cam) {
    if (!g_cine.cam_init) return;
    cam->position = g_cine.cam_pos;
    cam->target = g_cine.cam_target;
}
void cv_draw_transition(int w, int h, bool touch) {
    float a = 0.0f;
    if (g_cine.active) a = g_cine.cine.fade;
    else if (g_cine.fade_in > 0.0f) a = g_cine.fade_in / CAVE_CINE_IN_S;
    if (a > 1.0f) a = 1.0f;
    if (a > 0.0f) DrawRectangle(0, 0, w, h, (Color){ 0, 0, 0, (unsigned char)(255.0f * a + 0.5f) });
    // Mientras la escena se ve (no en el negro del final), como saltarla (cv_cutscene_skip).
    if (g_cine.active && a < 0.5f && g_cine.cine.phase != CAVE_CINE_DONE) {
        const char *s = touch ? T("Toca la pantalla para saltar") : T("Esc, Enter o F: saltar");
        int tw = MeasureText(s, 10);
        ui_text(s, w - tw - 12, h - 18, 10, UI_BONE_DIM);
    }
}

void cv_reset(void) {
    g_cave = -1, g_talk = -1, g_obj = -1, g_hint[0] = '\0', g_cur = NULL;
    g_mouth = -1, g_loading = -1, g_loading_drawn = false, g_claimed = false;
    g_cine = (CaveEntryCine){ 0 }, g_cine.cave = -1;
    ga_set_forced_clip(NULL);
    g_block_told = -100.0f;
    ga_set_in_cave(false);
    props_set_tint(WHITE);
    cb_cave_leave(NULL); // el combate, afuera (la partida cargada trae a los de afuera)
    memset(g_bags, 0, sizeof(g_bags)), g_bag = -1, g_dwell_n = 0;
    reset_traps();
    g_has_hide = g_hide_near = false, g_later[0] = '\0';
    ga_set_flame_draft(0.0f, 0.0f);
    cp_unload(), cs_unload();
}

void cv_update(GameActions *ga, Combat *cb, Troop *troop, const Props *props, Player *p, const Terrain *t, PlayerInput in, float *cam_yaw,
               float world_time, bool input_ok, float dt, char *log, size_t len) {
    g_claimed = false;
    if (g_cine.fade_in > 0.0f) g_cine.fade_in = fmaxf(0.0f, g_cine.fade_in - dt);
    if (g_cine.active) { // la escena de la entrada: el mundo espera y el jugador la vive
        const Cave *cc = cave_at(t, g_cine.cave);
        if (cc) update_cutscene(ga, cb, p, t, cc, cam_yaw, world_time, dt, log, len);
        else g_cine.active = false, g_cine.cave = -1, ga_set_forced_clip(NULL);
        return;
    }
    if (g_loading >= 0) { // explorar: la escena se arma despues de que se vio «Explorando...» (cv_draw_loading)
        if (!g_loading_drawn && ++g_loading_frames < 3) return;
        int idx = g_loading;
        g_loading = -1, g_mouth = -1;
        enter(ga, cb, p, t, idx, cam_yaw, clock_day(world_time), log, len);
        return;
    }
    if (g_cave < 0) {
        outside(ga, cb, props, p, t, cam_yaw, world_time, input_ok, log, len);
        return;
    }
    const Cave *c = cave_at(t, g_cave);
    if (!c) {
        cv_reset();
        return;
    }
    g_cur = c;
    // El dialogo con un prisionero.
    if (ga->dlg.open && ga->talk_mode == TALK_PRISONER) {
        int v = dlg_update(&ga->dlg);
        if (v == DLG_BACK || v == 0) dlg_close(&ga->dlg), g_talk = -1;
        else if (v == 1 && g_talk >= 0) {
            dlg_close(&ga->dlg);
            free_prisoner(ga, cb, troop, c, g_talk, log, len);
            g_talk = -1;
        }
        return;
    }
    // Las heridas, el ultimo aliento y la pelea los lleva el combate, que adentro corre en la cueva (cb_update, D8): de
    // rodillas se queda aqui (nadie remata a quien esta asi); si cae muerto, sale a la boca y alli muere.
    if (cb_cave_died()) {
        leave(ga, cb, p, t, cam_yaw, log, len);
        return;
    }
    watch_dwellers(ga, cb, clock_day(world_time), log, len);
    g_in.speed_scale = p->speed_scale;
    float px = g_in.pos.x, pz = g_in.pos.z;
    g_clock += dt, g_now = world_time;
    move_inside(ga, c, &g_in, in, *cam_yaw, dt, log, len);
    p->sneaking = g_in.sneaking, p->crouching = g_in.crouching, p->stance = g_in.stance; // el HUD
    if (cave_at_exit(c, g_in.pos.x, g_in.pos.z)) {
        leave(ga, cb, p, t, cam_yaw, log, len);
        return;
    }
    step_traps(ga, cb, px, pz, log, len);
    if (g_later[0] && g_clock >= g_later_t) { // D10: lo que marca el trozo de mapa, al leerlo
        snprintf(log, len, "%s", g_later);
        TraceLog(LOG_INFO, "CUEVA %d: %s", g_cave, g_later);
        g_later[0] = '\0';
    }
    float draft_x = 0.0f, draft_z = 0.0f; // D10: la corriente de la grieta tira de la llama de la antorcha (hasta 3,5 m)
    if (g_has_hide && !hide_open(ga)) {
        Vector3 k = hide_crack(c);
        float dx = k.x - g_in.pos.x, dz = k.z - g_in.pos.z, d = sqrtf(dx * dx + dz * dz), f = 1.0f - d / 3.5f;
        if (f > 0.0f && d > 1e-3f && fabsf(k.y - 1.0f - g_in.pos.y) < 2.0f) draft_x = dx / d * f, draft_z = dz / d * f;
    }
    ga_set_flame_draft(draft_x, draft_z);
    float now = (float)GetTime(); // D11: las gotas que llegan, cerca, y el aleteo de los murcielagos mientras revolotean
    Vector3 drops[3], bats;
    int nd = g_drip_clock >= 0.0f ? cs_drip_landings(g_drip_clock, now, g_in.pos, 16.0f, drops, 3) : 0;
    for (int i = 0; i < nd; i++) au_play(SND_GOTA, &drops[i], 1.0f);
    g_drip_clock = now;
    if (cs_bats_flying(&bats)) {
        if ((g_flutter_t -= dt) <= 0.0f) au_play(SND_ALETEO, &bats, 1.0f), g_flutter_t = 1.5f;
    } else g_flutter_t = 0.0f;
    g_obj = nearest_object(ga, c);
    hint_for(ga, c, g_obj);
    // Un abatido a mano: F lo toma prisionero (el aviso es del combate). Si no, una bolsa de botin: F la recoge; si no, una
    // placa a la vista: F la traba.
    bool downed = cb_capture_dist() <= CB_DOWNED_REACH;
    g_bag = downed ? -1 : nearest_bag();
    g_trap = downed || g_bag >= 0 ? -1 : nearest_trap(ga);
    if (downed) g_obj = -1, g_hint[0] = '\0';
    else if (g_bag >= 0) g_obj = -1, snprintf(g_hint, sizeof(g_hint), "%s", T("F: recoger el botín"));
    else if (g_trap >= 0) g_obj = -1, snprintf(g_hint, sizeof(g_hint), "%s", T("F: trabar la losa suelta con una piedra"));
    g_hide_near = !downed && g_bag < 0 && g_trap < 0 && near_hideout(ga); // D10: la pared falsa
    if (g_hide_near)
        g_obj = -1, snprintf(g_hint, sizeof(g_hint), "%s", g_hide_knocked ? T("F: romper la pared falsa") : T("F: golpear la pared (el aire pasa por una grieta)"));
    int water = cv_water();
    if (!g_hint[0] && water != CAVE_WATER_NONE) { // D6: con el odre se carga o se bebe, como afuera
        const char *key = wg_odre_key();
        const char *what = water == CAVE_WATER_SPRING ? T("agua de la fuente, limpia") : T("agua quieta, cruda");
        if (key) snprintf(g_hint, sizeof(g_hint), T("%s: llenar el odre o beber (%s)"), key, what);
        else snprintf(g_hint, sizeof(g_hint), T("Agua (%s): pon el odre en la barra rápida"), what);
    }
    bool tap = g_hint[0] && ui_click(g_hint_rect);
    bool cell = g_obj >= 0 && c->objects[g_obj].kind == COBJ_CELL; // al prisionero se le habla (Enter); lo demas, F
    if (cell && input_ok && !ga->dlg.open && input_action_pressed(KA_INTERACT))
        snprintf(log, len, "%s", T("F es para las cosas: para hablar con el prisionero, Enter."));
    if (downed && input_ok && !ga->dlg.open && input_action_pressed(KA_INTERACT)) {
        cb_request_capture(); // en el proximo cb_update
    } else if (g_bag >= 0 && input_ok && ga->doing < 0 && !ga->dlg.open && (input_action_pressed(KA_INTERACT) || tap)) {
        take_bag(ga, props, p, g_bag, log, len);
    } else if (g_trap >= 0 && input_ok && ga->doing < 0 && !ga->dlg.open && (input_action_pressed(KA_INTERACT) || tap)) {
        jam_trap(ga, g_trap, log, len);
        g_trap = -1;
    } else if (g_hide_near && input_ok && ga->doing < 0 && !ga->dlg.open && (input_action_pressed(KA_INTERACT) || tap)) {
        knock_hideout(ga, props, p, t, world_time, log, len);
    } else if (g_obj >= 0 && input_ok && ga->doing < 0 && !ga->dlg.open && (input_action_pressed(cell ? KA_TALK : KA_INTERACT) || tap)) {
        if (cell) input_use_enter(); // ese Enter no elige tambien «Romper las cadenas»
        interact(ga, troop, props, p, c, g_obj, log, len);
    }
}

void cv_camera(const Terrain *t, Camera3D *cam, float yaw, float pitch, float dist, float lift) {
    const Cave *c = cave_at(t, g_cave);
    if (!c) return;
    Vector3 target = { g_in.pos.x, g_in.pos.y + player_eye_height(&g_in) + lift, g_in.pos.z };
    Vector3 back = { -sinf(yaw) * cosf(pitch), sinf(pitch), -cosf(yaw) * cosf(pitch) };
    float want = fminf(dist, 5.5f), ok = 0.5f;
    // Hacia atras hasta la roca: la camara no sale de la cueva (ni por el techo ni por el suelo).
    for (float d = 0.5f; d <= want; d += 0.15f) {
        Vector3 q = Vector3Add(target, Vector3Scale(back, d));
        float fy = 0.0f;
        int where = 0;
        if (!cave_floor(c, q.x, q.z, &fy, &where) || q.z < -0.5f) break; // ni detras de la boca (su luz, en z = -0,95)
        if (q.y > cave_rock_above(c, q.x, q.z, where, fy) - 0.4f || q.y < fy + 0.3f) break;
        ok = d;
    }
    cam->position = Vector3Add(target, Vector3Scale(back, ok));
    cam->target = target;
}

// Un esqueleto tendido (los restos, src/game/naufragios_game.h), con la luz de donde esta: el medio del cuerpo en (x, z) y la
// cabeza hacia yaw. Sin su modelo, unos huesos (las piernas, el costillar y el craneo), como la osamenta de las guaridas.
static void draw_remains(Props *props, float x, float y, float z, float yaw, int pose) {
    if (Vector3Distance((Vector3){ x, y, z }, g_in.pos) > CS_VIEW) return;
    props_set_tint(cs_shade(WHITE, (Vector3){ x, y + 0.3f, z }));
    bool drawn = ng_draw_esqueleto_tendido(props, x, y, z, yaw, pose);
    props_set_tint(WHITE);
    if (drawn) return;
    Color bone = (Color){ 214, 204, 180, 255 };
    float hx = sinf(yaw), hz = cosf(yaw), sx = hz * 0.11f, sz = -hx * 0.11f;
    for (int side = -1; side <= 1; side += 2)
        cs_long_bone((Vector3){ x + sx * (float)side, y + 0.04f, z + sz * (float)side },
                     (Vector3){ x - hx * 0.78f + sx * 1.8f * (float)side, y + 0.04f, z - hz * 0.78f + sz * 1.8f * (float)side }, 0.028f, bone);
    cs_ribcage((Vector3){ x + hx * 0.3f, y + 0.03f, z + hz * 0.3f }, yaw, 1.4f, bone);
    cs_skull((Vector3){ x + hx * 0.72f, y, z + hz * 0.72f }, yaw, 1.3f, bone);
}

// Un esqueleto sentado contra la pared, con la luz de donde esta (x, z: donde su espalda toca la roca): el preso que murio
// en su celda (cave_cell_remains), encogido, o el de la pared de una sala (CDEC_SKELETON_SEATED), recostado. Sin su modelo,
// los huesos tendidos a lo largo de la pared.
static void draw_seated_remains(Props *props, float x, float y, float z, float yaw, RestosSentada s) {
    if (Vector3Distance((Vector3){ x, y, z }, g_in.pos) > CS_VIEW) return;
    props_set_tint(cs_shade(WHITE, (Vector3){ x + sinf(yaw) * 0.3f, y + 0.4f, z + cosf(yaw) * 0.3f }));
    bool drawn = ng_draw_esqueleto_sentado(props, x, y, z, yaw, s);
    props_set_tint(WHITE);
    if (!drawn) draw_remains(props, x + sinf(yaw) * 0.3f, y, z + cosf(yaw) * 0.3f, yaw + PI * 0.5f, 0);
}

// Los esqueletos de la cueva: los del suelo (CDEC_SKELETON, en una de las cuatro posturas de las cuevas: las primeras de
// restos_postura), el sentado contra la pared de una sala (CDEC_SKELETON_SEATED: su espalda, a size / 2 detras de su medio)
// y los presos que murieron en su celda.
static void draw_skeletons(const Cave *c, Props *props) {
    int nd = 0;
    const CaveDecor *d = cs_decor(&nd);
    for (int i = 0; i < nd; i++) {
        if (d[i].kind == CDEC_SKELETON) draw_remains(props, d[i].x, d[i].y, d[i].z, d[i].yaw, d[i].variant);
        if (d[i].kind != CDEC_SKELETON_SEATED) continue;
        float back = d[i].size * 0.5f;
        draw_seated_remains(props, d[i].x - sinf(d[i].yaw) * back, d[i].y, d[i].z - cosf(d[i].yaw) * back, d[i].yaw, RESTOS_SENTADO);
    }
    for (int i = 0; i < c->object_count; i++) {
        float x, z, yaw;
        if (cave_cell_remains(c, i, &x, &z, &yaw)) draw_seated_remains(props, x, c->rooms[c->objects[i].room].floor_y, z, yaw, RESTOS_ENCOGIDO);
    }
}

void cv_draw(GameActions *ga, const Combat *cb, Props *props, const Terrain *t, float world_time, float time) {
    const Cave *c = cave_at(t, g_cave);
    if (!c || cs_cave() != g_cave) return;
    uint64_t done = done_bits(ga);
    cs_gather_lights(c, done, g_in.pos, g_in.yaw, ga->torch_lit, world_time, time);
    hearth_frame_begin();
    cs_draw(c, g_in.pos, world_time); // la roca, la boca y el decorado (src/game/cave_scene.c)
    // Lo de adentro y el jugador, sin descartar las caras de atras (como antes). El lote de raylib se dibuja despues, al
    // llenarse o al cerrar el modo 3D, asi que se vacia antes de cambiar el estado (si no, el cambio llega tarde).
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    cp_draw(c, done, g_in.pos, time, props); // src/game/cave_props.c
    draw_skeletons(c, props);
    float age[CAVE_TRAPS_MAX];
    for (int i = 0; i < CAVE_TRAPS_MAX; i++) age[i] = g_trap_shot[i] >= 0.0f ? g_clock - g_trap_shot[i] : -1.0f;
    cs_draw_traps(c, g_traps, g_ntraps, trap_bits(ga), age, ga->torch_lit, g_in.pos); // D9
    if (g_has_hide) cs_draw_hideout(c, &g_hide, hide_open(ga), ga->torch_lit, g_in.pos, time); // D10
    // El jugador, con la luz de donde esta (la llama de su antorcha, no).
    Color here = cs_shade(WHITE, (Vector3){ g_in.pos.x, g_in.pos.y + 1.0f, g_in.pos.z });
    props_set_tint(here);
    if (!ga_draw_player(ga, props, &g_in, NULL, time)) cb_draw_player_body(cb, ga, props, &g_in, time, here);
    props_set_tint(WHITE);
    ga_draw_held(ga, props, &g_in, time, here);
    // Los de adentro, con la luz de donde estan, sus tiros y la mira (D8); el jugador ya esta dibujado.
    cb_draw_world(cb, props, ga, t, &g_in, true, time);
    draw_bags();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    hearth_draw_flames(time, 0.0f);
}

void cv_draw_plan(const Terrain *t, int cx, int cy, int r) {
    const Cave *c = cave_at(t, g_cave);
    if (!c) return;
    // La medida de la cueva: de la boca al fondo y de lado a lado.
    float minx = -2.0f, maxx = 2.0f, minz = -2.0f, maxz = 2.0f;
    for (int i = 0; i < c->room_count; i++) {
        const CaveRoom *rm = &c->rooms[i];
        minx = fminf(minx, rm->x - rm->radius), maxx = fmaxf(maxx, rm->x + rm->radius);
        minz = fminf(minz, rm->z - rm->radius), maxz = fmaxf(maxz, rm->z + rm->radius);
    }
    for (int i = 0; i < c->corridor_count; i++) // las vueltas de los pasillos, tambien
        for (int j = 0; j < CAVE_PATH_PTS; j++) {
            const CaveCorridor *cr = &c->corridors[i];
            minx = fminf(minx, cr->px[j] - 1.5f), maxx = fmaxf(maxx, cr->px[j] + 1.5f);
            minz = fminf(minz, cr->pz[j] - 1.5f), maxz = fmaxf(maxz, cr->pz[j] + 1.5f);
        }
    float span = fmaxf(maxx - minx, maxz - minz), k = (float)(2 * r - 12) / fmaxf(span, 1.0f);
    float ox = (minx + maxx) * 0.5f, oz = (minz + maxz) * 0.5f;
    DrawCircle(cx, cy, (float)r, (Color){ 14, 12, 12, 235 });
    DrawCircleLines(cx, cy, (float)r, UI_GOLD_DARK);
#define PLAN(px, pz) (Vector2){ (float)cx + ((px) - ox) * k, (float)cy - ((pz) - oz) * k }
    for (int i = 0; i < c->corridor_count; i++) {
        const CaveCorridor *cr = &c->corridors[i];
        bool seen = cr->from == CAVE_MOUTH || (cr->from >= 0 && ((g_seen >> cr->from) & 1u)) || (cr->to >= 0 && ((g_seen >> cr->to) & 1u));
        Color col = seen ? (cr->one_way ? (Color){ 150, 92, 60, 255 } : (Color){ 120, 108, 92, 255 }) : (Color){ 40, 36, 32, 255 };
        for (int j = 0; j < CAVE_PATH_PTS - 1; j++)
            DrawLineEx(PLAN(cr->px[j], cr->pz[j]), PLAN(cr->px[j + 1], cr->pz[j + 1]), fmaxf(1.0f, CAVE_CORRIDOR_HALF * 2.0f * k), col);
    }
    for (int i = 0; i < c->room_count; i++) {
        const CaveRoom *rm = &c->rooms[i];
        bool seen = (g_seen >> i) & 1u;
        Vector2 p = PLAN(rm->x, rm->z);
        DrawCircleV(p, rm->radius * k, seen ? (Color){ 128, 114, 96, 255 } : (Color){ 40, 36, 32, 255 });
    }
    DrawCircleV(PLAN(0.0f, CAVE_VEST_Z), CAVE_VEST_R * k, (Color){ 128, 114, 96, 255 }); // el vestibulo
    Vector2 mouth = PLAN(0.0f, 0.0f), me = PLAN(g_in.pos.x, g_in.pos.z);
    DrawRectangle((int)mouth.x - 3, (int)mouth.y - 1, 6, 3, UI_GOLD_LIGHT);
    DrawCircleV(me, 2.5f, UI_TURQUOISE);
    DrawLineV(me, (Vector2){ me.x + sinf(g_in.yaw) * 6.0f, me.y - cosf(g_in.yaw) * 6.0f }, UI_TURQUOISE);
#undef PLAN
}

void cv_draw_hud(const GameActions *ga, int w, int h) {
    if ((g_cave < 0 && g_mouth < 0) || g_loading >= 0 || ga->dlg.open || !g_hint[0]) {
        g_hint_rect = (Rectangle){ 0 };
        return;
    }
    int tw = MeasureText(g_hint, 10);
    g_hint_rect = (Rectangle){ (float)(w / 2 - tw / 2 - 6), (float)(h - 99), (float)(tw + 12), 16 };
    ui_text_centered(g_hint, w / 2, h - 96, 10, UI_GOLD);
}

void cv_draw_loading(const Terrain *t, int w, int h) {
    const Cave *c = cave_at(t, g_loading);
    DrawRectangle(0, 0, w, h, BLACK);
    char kind[64];
    snprintf(kind, sizeof(kind), "%s", c ? T(cave_kind_name(c->kind)) : "");
    ui_text_centered(T("Explorando la cueva..."), w / 2, h / 2 - 10, 20, UI_GOLD);
    if (kind[0]) ui_text_centered(kind, w / 2, h / 2 + 16, 10, UI_BONE_DIM);
    g_loading_drawn = true;
}

bool cv_test_explore(GameActions *ga, Player *p, const Terrain *t, float *cam_yaw) {
    const World *w = t->world;
    int best = -1;
    float bd = 30.0f * 30.0f;
    for (int i = 0; i < w->cave_count && i < GA_CAVES; i++) {
        float dx = w->caves[i].x - p->pos.x, dz = w->caves[i].z - p->pos.z;
        if (dx * dx + dz * dz < bd) bd = dx * dx + dz * dz, best = i;
    }
    if (best < 0) return false;
    cave_to_world(&w->caves[best], 0.0f, -1.5f, &p->pos.x, &p->pos.z); // en el umbral, de cara a la boca
    p->pos.y = terrain_height(t, p->pos.x, p->pos.z);
    p->yaw = w->caves[best].yaw;
    return start_cutscene(ga, p, t, best, cam_yaw);
}

bool cv_test_explore_at(GameActions *ga, Combat *cb, Player *p, const Terrain *t, float *cam_yaw, float world_time, float at,
                        char *log, size_t len) {
    const World *w = t->world;
    int best = -1;
    float bd = 30.0f * 30.0f;
    for (int i = 0; i < w->cave_count && i < GA_CAVES; i++) {
        float dx = w->caves[i].x - p->pos.x, dz = w->caves[i].z - p->pos.z;
        if (dx * dx + dz * dz < bd) bd = dx * dx + dz * dz, best = i;
    }
    if (best < 0) return false;
    const Cave *c = cave_at(t, best);
    cave_to_world(c, 0.0f, -1.5f, &p->pos.x, &p->pos.z);
    p->pos.y = terrain_height(t, p->pos.x, p->pos.z);
    p->yaw = c->yaw;
    if (!start_cutscene(ga, p, t, best, cam_yaw)) return false;
    if (at > 0.0f) update_cutscene(ga, cb, p, t, c, cam_yaw, world_time, at, log, len);
    return true;
}

bool cv_test_enter(GameActions *ga, Combat *cb, Player *p, const Terrain *t, const char *spec, float *cam_yaw, float world_time) {
    static const char *KINDS[CAVE_KINDS] = { "animal", "abandonada", "forajidos", "tribu", "imperio" };
    static const struct { const char *name; CaveObjectKind kind; } SPOTS[] = {
        { "celda", COBJ_CELL },   { "dialogo", COBJ_CELL },  { "nido", COBJ_NEST },     { "huevos", COBJ_EGGS },  { "presa", COBJ_PREY },
        { "botin", COBJ_LOOT },   { "arma", COBJ_WEAPON },   { "cofre", COBJ_CHEST },   { "anfora", COBJ_AMPHORA }, { "deposito", COBJ_ARMS },
        { "pintura", COBJ_PAINTING }, { "fogata", COBJ_FIRE }, { "antorcha", COBJ_TORCH }, { "veta", COBJ_VEIN }, { "columna", COBJ_COLUMN },
        { "estalactita", COBJ_STALACTITE }, { "estalagmita", COBJ_STALAGMITE }, { "huesos", COBJ_BONES },
    };
    // Ante algo del decorado (src/sim/caves.h, cave_decor): las tareas de docs/PLAN_CUEVAS_GRANDES.md agregan aqui el suyo.
    static const struct { const char *name; CaveDecorKind kind; } DECOR_SPOTS[] = {
        { "roca", CDEC_ROCK },          { "racimo", CDEC_STALACTITES }, { "estalagmitas", CDEC_STALAGMITES }, { "columna_natural", CDEC_PILLAR },
        { "poza", CDEC_POOL },          { "osamenta", CDEC_BONES },     { "musgo", CDEC_MOSS },               { "derrumbe", CDEC_RUBBLE },
        { "claraboya", CDEC_SHAFT },    { "cajas", CDEC_CRATES },       { "sacos", CDEC_SACKS },              { "jergon", CDEC_BEDROLL },
        { "alfombra", CDEC_RUG },       { "bastidor", CDEC_RACK },      { "lampara", CDEC_LAMP },             { "vasijas", CDEC_POTS },
        { "brasero", CDEC_BRAZIER },    { "estela", CDEC_STELE },       { "pilastra", CDEC_PILASTER },
        { "pilar", CDEC_PILLAR },       { "lago", CDEC_POOL },          { "escombro", CDEC_RUBBLE }, // los nombres del plan
        { "columna_rota", CDEC_RUIN_COLUMN }, { "marco", CDEC_TIMBER }, { "antorcha_pared", CDEC_WALL_TORCH }, { "tapiz", CDEC_TAPESTRY },
        { "poste", CDEC_POST },         { "fuente", CDEC_SPRING },      { "puerta", CDEC_DOOR },              { "arco", CDEC_ARCH },
        { "murcielagos", CDEC_BATS },   { "esqueleto", CDEC_SKELETON },   { "esqueleto_sentado", CDEC_SKELETON_SEATED },
    };
    char kind[48]; // «forajidos:antorcha_pared» no cabia en 24: se cortaba y se quedaba en la boca
    snprintf(kind, sizeof(kind), "%s", spec);
    char *colon = strchr(kind, ':');
    const char *where = colon ? colon + 1 : "";
    if (colon) *colon = '\0';
    int want = -1; // el objeto pedido: la cueva mas cercana que lo tenga
    for (size_t k = 0; k < sizeof(SPOTS) / sizeof(SPOTS[0]); k++)
        if (!strcmp(where, SPOTS[k].name)) want = (int)SPOTS[k].kind;
    bool remains = !strcmp(where, "esqueleto_celda"); // el preso que murio en su celda (cave_cell_remains)
    bool seated = !strcmp(where, "esqueleto_sentado"); // el sentado contra la pared: solo lo tiene la mitad de las abandonadas
    const World *w = t->world;
    int best = -1;
    float bd = 1e30f;
    for (int i = 0; i < w->cave_count && i < GA_CAVES; i++) {
        const Cave *c = &w->caves[i];
        bool has = want < 0 && !remains && !seated;
        for (int o = 0; o < c->object_count && !has && !seated; o++)
            has = remains ? cave_cell_remains(c, o, NULL, NULL, NULL) : c->objects[o].kind == want && (want != COBJ_CELL || c->objects[o].prisoner);
        if (seated && !strcmp(KINDS[c->kind], kind)) { // su decorado: solo al elegir la cueva (--cueva)
            static CaveDecor dec[CAVE_DECOR_MAX];
            int nd = cave_decor(c, dec, CAVE_DECOR_MAX);
            for (int k = 0; k < nd && !has; k++) has = dec[k].kind == CDEC_SKELETON_SEATED;
        }
        if (strcmp(KINDS[c->kind], kind) != 0 || !has) continue;
        float d = c->x * c->x + c->z * c->z;
        if (d < bd) bd = d, best = i;
    }
    if (best < 0) return false;
    const Cave *c = &w->caves[best];
    char tmp[256];
    if (!enter(ga, cb, p, t, best, cam_yaw, clock_day(world_time), tmp, sizeof(tmp))) return false;
    g_in.yaw = 0.0f, *cam_yaw = 0.0f; // como quien entra caminando: mirando hacia adentro
    if (!strcmp(where, "boca")) { // junto a la boca, de cara a la salida
        g_in.pos.z = 1.6f;
        g_in.yaw = PI, *cam_yaw = PI;
        return true;
    }
    if (!strcmp(where, "fiera") || !strcmp(where, "habitante")) { // D8: a 5 m de la fiera (o del primero que vive alli), de
        bool beast = !strcmp(where, "fiera");                       // frente, con la camara de costado
        for (int i = 0; i < g_dwell_n; i++) {
            int k = g_dwell_enemy[i], room = -1;
            if (k < 0 || (beast && cb->enemies[k].kind != ENEMY_BEAST)) continue;
            const Enemy *e = &cb->enemies[k];
            if (!cave_floor(c, e->pos.x, e->pos.z, NULL, &room) || room < 0 || room >= CAVE_IN_CORRIDOR) continue;
            const CaveRoom *rm = &c->rooms[room];
            float a = atan2f(rm->x - e->pos.x, rm->z - e->pos.z), x = e->pos.x + sinf(a) * 5.0f, z = e->pos.z + cosf(a) * 5.0f, y = rm->floor_y;
            if (!cave_floor(c, x, z, &y, NULL)) x = rm->x, z = rm->z, y = rm->floor_y; // contra la pared: desde el centro
            g_in.pos = (Vector3){ x, y, z };
            g_in.yaw = atan2f(e->pos.x - x, e->pos.z - z);
            *cam_yaw = g_in.yaw + 0.9f;
            g_seen |= 1u << room;
            return true;
        }
        return true;
    }
    if (!strcmp(where, "trampa") || !strcmp(where, "trampa_encima")) { // D9: por el medio del pasillo, a un paso de la primera
        if (g_ntraps <= 0) return true;                                   // placa y mirando hacia ella; o encima (se dispara)
        const CaveTrap *plate = &g_traps[0];
        bool on = !strcmp(where, "trampa_encima");
        float x, z, y;
        cave_corridor_at(c, plate->corridor, (plate->along - (on ? 0.0f : 1.6f)) / c->corridors[plate->corridor].length, &x, &z, &y, NULL, NULL);
        if (on) cave_trap_point(plate, 0.0f, 0.4f, &x, &z);
        g_in.pos = (Vector3){ x, y, z };
        g_in.yaw = atan2f(plate->dx, plate->dz), *cam_yaw = g_in.yaw + (on ? 0.7f * plate->side : 0.0f);
        return true;
    }
    if (!strcmp(where, "escondite")) { // D10: delante de la pared falsa, mirandola, con la camara de costado
        if (!g_has_hide) return true;
        g_in.pos = (Vector3){ g_hide.x, g_hide.y, g_hide.z };
        g_in.yaw = g_hide.a, *cam_yaw = g_hide.a + 0.6f;
        g_seen |= 1u << g_hide.room;
        return true;
    }
    if (!strncmp(where, "pasillo", 7)) { // a mitad de un pasillo (pasillo1: el 1; de serie, el 1), mirando a lo largo
        int k = where[7] ? atoi(where + 7) : 1;
        if (k < 0 || k >= c->corridor_count) return true;
        float x, z, y, dx, dz;
        cave_corridor_at(c, k, 0.5f, &x, &z, &y, &dx, &dz);
        g_in.pos = (Vector3){ x, y, z };
        g_in.yaw = atan2f(dx, dz), *cam_yaw = g_in.yaw;
        return true;
    }
    if (where[0] >= '0' && where[0] <= '9') { // al borde de la sala, mirando su centro
        int room = atoi(where);
        if (room < 0 || room >= c->room_count) return true;
        const CaveRoom *rm = &c->rooms[room];
        float a = atan2f(-rm->x, -rm->z), d = rm->radius * 0.7f;
        g_in.pos = (Vector3){ rm->x + sinf(a) * d, rm->floor_y, rm->z + cosf(a) * d };
        g_in.yaw = a + PI;
        *cam_yaw = g_in.yaw;
        g_seen |= 1u << room;
        return true;
    }
    if (remains) { // ante la celda, de costado, como «celda»
        for (int i = 0; i < c->object_count; i++) {
            if (!cave_cell_remains(c, i, NULL, NULL, NULL)) continue;
            const CaveRoom *rm = &c->rooms[c->objects[i].room];
            Vector3 at = obj_pos(c, i);
            float a = atan2f(rm->x - at.x, rm->z - at.z);
            g_in.pos = (Vector3){ at.x + sinf(a) * 1.5f, rm->floor_y, at.z + cosf(a) * 1.5f };
            g_in.yaw = a + PI;
            *cam_yaw = g_in.yaw + 0.6f;
            g_seen |= 1u << c->objects[i].room;
            return true;
        }
        return true;
    }
    for (size_t k = 0; k < sizeof(DECOR_SPOTS) / sizeof(DECOR_SPOTS[0]); k++) { // ante lo primero de ese decorado, mirandolo
        if (strcmp(where, DECOR_SPOTS[k].name) != 0) continue;
        int nd = 0;
        const CaveDecor *d = cs_decor(&nd);
        for (int i = 0; i < nd; i++) {
            if (d[i].kind != DECOR_SPOTS[k].kind) continue;
            const CaveRoom *rm = &c->rooms[d[i].room];
            float a = atan2f(rm->x - d[i].x, rm->z - d[i].z), dd = d[i].radius + 1.6f; // del lado del centro de la sala
            g_in.pos = (Vector3){ d[i].x + sinf(a) * dd, rm->floor_y, d[i].z + cosf(a) * dd };
            g_in.yaw = a + PI;
            *cam_yaw = g_in.yaw + 0.6f;
            g_seen |= 1u << d[i].room;
            return true;
        }
        return true;
    }
    for (size_t k = 0; k < sizeof(SPOTS) / sizeof(SPOTS[0]); k++) { // ante el primer objeto de esa clase, mirandolo de costado
        if (strcmp(where, SPOTS[k].name) != 0) continue;
        for (int i = 0; i < c->object_count; i++) {
            const CaveObject *o = &c->objects[i];
            if (o->kind != SPOTS[k].kind || (o->kind == COBJ_CELL && !o->prisoner)) continue;
            const CaveRoom *rm = &c->rooms[o->room];
            Vector3 at = obj_pos(c, i);
            float a = atan2f(rm->x - at.x, rm->z - at.z), d = o->kind == COBJ_CELL ? 1.5f : 1.6f; // hacia el centro de la sala
            g_in.pos = (Vector3){ at.x + sinf(a) * d, rm->floor_y, at.z + cosf(a) * d };
            g_in.yaw = a + PI;
            *cam_yaw = g_in.yaw + 0.6f;
            g_seen |= 1u << o->room;
            if (!strcmp(where, "dialogo")) open_prisoner(ga, c, i);
            return true;
        }
    }
    return true;
}

void cv_test_press(GameActions *ga, Combat *cb, Troop *troop, const Props *props, Player *p, const Terrain *t, char *log, size_t len) {
    const Cave *c = cave_at(t, g_cave);
    if (!c) return;
    if (ga->dlg.open && ga->talk_mode == TALK_PRISONER && g_talk >= 0) { // como elegir «Romper las cadenas»
        dlg_close(&ga->dlg);
        free_prisoner(ga, cb, troop, c, g_talk, log, len);
        g_talk = -1;
        return;
    }
    int plate = nearest_trap(ga); // D9: una placa a la vista, delante, se traba
    if (plate >= 0) {
        jam_trap(ga, plate, log, len);
        return;
    }
    if (near_hideout(ga)) { // D10: la pared falsa se golpea (y, otra vez, se rompe)
        knock_hideout(ga, props, p, t, g_now, log, len);
        return;
    }
    g_obj = nearest_object(ga, c);
    if (g_obj >= 0) interact(ga, troop, props, p, c, g_obj, log, len);
}
