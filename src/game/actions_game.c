#include "game/actions_game.h"

#include "game/cave_game.h"
#include "game/combat_game.h"
#include "game/input.h"
#include "game/fauna_game.h"
#include "game/inventory_game.h"
#include "game/camp_game.h"
#include "game/place_game.h"
#include "game/gems_game.h"
#include "game/water_game.h"
#include "game/talents_game.h"
#include "game/trade_game.h"
#include "game/forge_game.h"
#include "game/naufragios_game.h"
#include "game/leyendas_game.h"
#include "game/city_game.h"
#include "game/audio_game.h"
#include "game/fx_game.h"
#include "game/nav_game.h"
#include "sim/mudas.h"
#include "sim/riding.h"
#include "sim/squad.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "raymath.h"
#include "rlgl.h"
#include "sim/anim_index.h"
#include "sim/body.h"
#include "sim/caves.h"
#include "sim/melee.h"
#include "sim/stealth.h"
#include "sim/clock.h"
#include "world/body_draw.h"
#include "world/hearth.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "sim/lang.h"

// Equipo de prueba del jugador (Fase 0): herramientas y armas para probar las acciones.
// Lo forjado en los hornos se suma a traves del acopio.
static const char *KIT[] = {
    "arma.corta.sable",          "arma.corta.daga",         "escudo.mano.mimbre",    "escudo.mano.cuero",
    "arma.larga.guja",           "arma.larga.lanza",        "arma.distancia.arco_simple",
    "utileria.objeto.antorcha",  "arma.distancia.lazo",     "utileria.herramienta.gancho_trepa",
    "utileria.herramienta.pala", "accesorio.arreo.silla_montar", "arma.distancia.ballesta", "arma.distancia.honda",
    "utileria.herramienta.picahielo",
};
// Empunaduras que recorre "cambiar empunadura" (X): derecha, izquierda. El sable
// se sustituye por el mejor que haya en el acopio (acero > bronce > comun), y el arco simple por
// el compuesto reflejo si lo tienes.
static const char *PRESETS[][2] = {
    { "arma.corta.sable", "escudo.mano.mimbre" },        // arma y escudo
    { "arma.corta.sable", "arma.corta.daga" },           // una en cada mano
    { "arma.larga.guja", NULL },                         // a dos manos
    { "arma.distancia.arco_simple", NULL },              // arco (dos manos)
    { "arma.distancia.ballesta", NULL },                 // ballesta
    { "arma.distancia.honda", NULL },                    // honda
    { "arma.larga.lanza", NULL },                        // GA_GRIP_SPEAR: la lanza sola (el escudo, aparte: casilla 2)
    { NULL, NULL },                                      // desarmado
};
#define PRESET_COUNT ((int)(sizeof(PRESETS) / sizeof(PRESETS[0])))
#define REACH 2.2f          // m: alcance para tomar objetos
#define LASSO_RANGE 14.0f  // m: alcance de la trepa y el lazo
#define SADDLE_RANGE 4.0f   // m: para ensillar o montar
#define HELP_RANGE 8.0f     // m: el jugador ayuda en una obra si esta cerca
#define AT_SITE 2.6f        // m: un NPC ya esta en la obra
#define NPC_SPEED 2.6f      // m/s
#define NPC_RADIUS 0.35f    // m: el del jugador a pie (los caminos y el esquive, src/game/nav_game.h)
#define CAMP_RADIUS 45.0f   // m: lo construido dentro de este radio cuenta para el campamento
#define MENU_ROWS 21        // filas visibles del menu (se desplaza)

static const int CAMP_YURTS = 5; // las yurtas del campamento inicial (world/camp.c)

// ---------------------------------------------------------------- utilidades
static const char *item_name(const GameActions *ga, const char *id) {
    const InvItem *it = inventory_find(ga->inv, id);
    return it ? T(it->name) : id;
}

static bool owned(const GameActions *ga, const char *id);

static bool has_item(const GameActions *ga, const char *id) {
    if (ga->pl_dropped[0] && id && !strcmp(ga->pl_dropped, id)) return owned(ga, id); // se le cayo: solo si tiene otro
    for (size_t i = 0; i < sizeof(KIT) / sizeof(KIT[0]); i++)
        if (!strcmp(KIT[i], id)) return true;
    return stock_count(ga_stock_c(ga), id) > 0;
}

// Lo tienes: en el acopio, la mochila o la armeria.
static bool owned(const GameActions *ga, const char *id) {
    return stock_count(ga_stock_c(ga), id) > 0 || bag_count(&ga->backpack, id) > 0 || bag_count(&ga->armory, id) > 0;
}

static const char *best_sable(const GameActions *ga) {
    static const char *const BEST[] = { "arma.corta.sable_wootz_templado", "arma.corta.sable_wootz", "arma.corta.sable_acero_templado",
                                        "arma.corta.sable_acero", "arma.corta.sable_bronce" }; // lo fragil no se elige solo
    for (size_t i = 0; i < sizeof(BEST) / sizeof(BEST[0]); i++)
        if (owned(ga, BEST[i])) return BEST[i];
    return "arma.corta.sable";
}

// El arco: el compuesto reflejo si lo tienes, si no el simple.
static const char *best_bow(const GameActions *ga) {
    const char *reflex = "arma.distancia.arco_compuesto";
    return owned(ga, reflex) ? reflex : "arma.distancia.arco_simple";
}

// Lo que la empuñadura pide de verdad: el mejor sable o el mejor arco que haya.
static const char *preset_weapon(const GameActions *ga, const char *id) {
    if (id && !strcmp(id, "arma.corta.sable")) return best_sable(ga);
    if (id && !strcmp(id, "arma.distancia.arco_simple")) return best_bow(ga);
    return id;
}

const char *ga_best_weapon(const GameActions *ga, const char *id) { return preset_weapon(ga, id); }

// La antorcha solo arde en la mano: guardada (o fuera de la mano), se apaga.
static void torch_check(GameActions *ga) {
    if (ga->torch_lit && !(hands_out(&ga->hands, HAND_LEFT) && strstr(ga->hands.left.id, "antorcha"))) ga->torch_lit = false;
}

static void apply_preset(GameActions *ga) {
    hands_clear(&ga->hands, HAND_RIGHT);
    hands_clear(&ga->hands, HAND_LEFT);
    ga->torch_lit = false;
    const char *r = preset_weapon(ga, PRESETS[ga->preset][0]), *l = PRESETS[ga->preset][1];
    if (r && has_item(ga, r)) hands_equip(&ga->hands, inventory_find(ga->inv, r), HAND_RIGHT); // no la que se le cayo
    if (l && has_item(ga, l)) hands_equip(&ga->hands, inventory_find(ga->inv, l), HAND_LEFT);
}

// ---------------------------------------------------------------- barra rapida
// La barra del HUD (src/game/hud_game.c) pide empuñaduras, objetos y acciones; se atienden en
// ga_update, cuando el jugador esta libre.
static int g_quick_grip = -1;          // empuñadura pedida (indice de PRESETS)
static char g_quick_wield[INV_ID_LEN]; // arma o escudo pedido por id
static int g_quick_action = -1;        // accion pedida
static bool g_quick_swap;              // pasar el arma a la otra mano (Mayus + numero)
static int g_quick_craft = -1;         // receta pedida (la prueba --forja)
static int g_target_req;               // O: 1 el enemigo siguiente, -1 el anterior (Mayus+O)
static bool g_combat_near;             // hay enemigos a tiro de objetivo (lo pone src/game/combat_game.c)
static int g_target_animal = -1;       // el animal elegido como objetivo (A3), para el lazo

static bool preset_available(const GameActions *ga, int k) {
    for (int h = 0; h < 2; h++)
        if (PRESETS[k][h] && !has_item(ga, PRESETS[k][h])) return false;
    return true;
}

int ga_grip_count(void) { return PRESET_COUNT; }

GaGrip ga_grip(const GameActions *ga, int k) {
    GaGrip g = { 0 };
    if (k < 0 || k >= PRESET_COUNT) return g;
    g.right = preset_weapon(ga, PRESETS[k][0]), g.left = PRESETS[k][1];
    g.available = preset_available(ga, k);
    // Activa: las manos tienen de verdad sus armas (empuñar otra cosa desde la barra, la espada sola de la
    // casilla 1, no la deja activa) y algo de ella esta fuera.
    bool same = !strcmp(ga->hands.right.id, g.right ? g.right : "") && !strcmp(ga->hands.left.id, g.left ? g.left : "");
    g.active = ga->preset == k && same && (hands_out(&ga->hands, HAND_RIGHT) || hands_out(&ga->hands, HAND_LEFT)) && !ga->torch_lit;
    return g;
}

bool ga_has_item(const GameActions *ga, const char *id) { return id && has_item(ga, id); }

void ga_quick_request_grip(int k) { g_quick_grip = k; }
void ga_quick_request_wield(const char *id) { snprintf(g_quick_wield, sizeof(g_quick_wield), "%s", id ? id : ""); }
void ga_quick_request_action(ActionId a) { g_quick_action = (int)a; }
void ga_quick_request_swap(void) { g_quick_swap = true; }
void ga_quick_request_craft(CraftId c) { g_quick_craft = (int)c; }
static int g_order_req = -1; // orden a la escolta pedida desde el HUD
void ga_request_escort_order(int order) { g_order_req = order; }

void ga_escort_order(GameActions *ga, int order, char *log, size_t len) {
    if (order < 0 || order >= ORDER_COUNT) return;
    ga->escort_order = order;
    snprintf(log, len, "%s", order == ORDER_ATTACK   ? T("Escolta: ¡al ataque! Van a tu objetivo o al enemigo más cercano.")
                             : order == ORDER_DEFEND ? T("Escolta: te defienden; no se alejan de tu lado.")
                                                     : T("Escolta: te siguen sin pelear."));
}
void ga_set_target_animal(int index) { g_target_animal = index; }

void ga_set_combat_near(bool near) { g_combat_near = near; }
int ga_take_target_request(void) {
    int r = g_target_req;
    g_target_req = 0;
    return r;
}

static Vector3 forward_of(float yaw) { return (Vector3){ sinf(yaw), 0.0f, cosf(yaw) }; }

static Vector3 ground_at(const Terrain *t, float x, float z) { return (Vector3){ x, terrain_height(t, x, z), z }; }

static Vector3 ground_ahead(const Terrain *t, const Player *p, float dist) {
    Vector3 f = forward_of(p->yaw);
    return ground_at(t, p->pos.x + f.x * dist, p->pos.z + f.z * dist);
}

static float dist2d(Vector3 a, Vector3 b) { return Vector2Distance((Vector2){ a.x, a.z }, (Vector2){ b.x, b.z }); }

// Esta el punto delante del jugador (dentro de ~60 grados) y a menos de range?
static bool in_front(const Player *p, float x, float z, float range) {
    Vector3 f = forward_of(p->yaw);
    float dx = x - p->pos.x, dz = z - p->pos.z, d = sqrtf(dx * dx + dz * dz);
    return d < range && (dx * f.x + dz * f.z) > d * 0.5f;
}

// Los recursos tomados van directo al acopio de la tribu.
static bool is_resource(const char *id) {
    return !strncmp(id, "utileria.material.", 18) || !strncmp(id, "utileria.consumible.", 20) ||
           !strcmp(id, "utileria.objeto.lena");
}

// Lo que al tomarlo va a la mochila (o donde quepa): materiales, comida, armas, armaduras,
// municion, amuletos, las matas de hierbas y los objetos recolectables (uso:recolectable: el odre, la
// leña, las velas, la aljaba...). Lo demas (un cofre, un caldero) se lleva en brazos.
static bool goes_to_bags(const InvItem *it) {
    if (!strcmp(it->id, "mapa.vegetacion.mata_hierbas")) return true;
    if (!item_storable(it)) return false;
    return strncmp(it->id, "utileria.objeto.", 16) != 0 || it->collect;
}

static int count_props(const Props *props, const char *id) {
    int n = 0;
    for (int i = 0; i < props->count; i++)
        if (!strcmp(props->items[i].item->id, id)) n++;
    return n;
}

// ---------------------------------------------------------------- inicio
static void scatter(Props *props, const Terrain *t, Rng *rng, const char *id, int n, float rmin, float rmax) {
    for (int i = 0; i < n; i++) {
        float a = rng_float(rng) * 6.2831853f, r = rmin + rng_float(rng) * (rmax - rmin);
        float x = cosf(a) * r, z = sinf(a) * r;
        props_add(props, id, ground_at(t, x, z), rng_float(rng) * 6.28f);
    }
}

void ga_init(GameActions *ga, const Inventory *inv, Props *props, const Terrain *t, unsigned seed) {
    memset(ga, 0, sizeof(*ga));
    ga->inv = inv;
    rng_seed(&ga->rng, seed);
    ga->doing = ga->target = ga->crafting = ga->mounted = -1;
    hands_init(&ga->hands);
    camps_init(ga->camps, CAMPS_MAX);
    camp_found(ga->camps, CAMPS_MAX, 0.0f, 0.0f, 1); // el campamento con el que empieza la tribu
    snprintf(ga->camps[0].name, CAMP_NAME_LEN, "%s", T("Campamento de las estelas"));
    stock_seed_camp(&ga->camps[0].stock);
    // Ropa de repuesto en el acopio: la gente se cambia segun el tiempo (src/game/apparel_game.c).
    static const struct { const char *id; int n; } WARDROBE[] = {
        { "vestimenta.espalda.capa", 3 }, { "vestimenta.torso.deel_invierno", 2 }, { "vestimenta.espalda.abrigo_cabra", 2 },
        { "vestimenta.cabeza.gorro_piel", 3 }, { "vestimenta.cabeza.sombrero", 2 }, { "vestimenta.torso.tunica_seda", 1 },
        { "vestimenta.cuello.panuelo_desierto", 2 }, { "vestimenta.pies.sandalias", 2 }, { "vestimenta.pies.botas_piel", 1 },
    };
    for (size_t i = 0; i < sizeof(WARDROBE) / sizeof(WARDROBE[0]); i++) stock_add(&ga->camps[0].stock, WARDROBE[i].id, WARDROBE[i].n);
    // Lo que lleva puesto el jugador al empezar.
    hydration_init(&ga->hydro);
    outfit_clear(&ga->outfit);
    static const char *const START_WEAR[] = { "vestimenta.torso.deel", "vestimenta.cabeza.gorro_piel", "vestimenta.pies.botas_fieltro",
                                              "vestimenta.espalda.capa" };
    for (size_t i = 0; i < sizeof(START_WEAR) / sizeof(START_WEAR[0]); i++) outfit_wear(&ga->outfit, garment_find(START_WEAR[i]));
    ga->here = 0;
    ga->burn_camp = ga->burn_next = -1;
    apply_preset(ga);

    // Objetos sueltos para tomar y lanzar, un tramo de empalizada para la trepa,
    // recursos para recolectar y hierba alta para esconderse.
    static const struct {
        const char *id;
        float x, z, yaw;
    } START[] = {
        { "utileria.objeto.odre", -2.2f, 17.4f, 0.0f },  { "utileria.objeto.cofre", -3.5f, 15.5f, 0.6f },
        { "utileria.objeto.caldero", 1.4f, 3.0f, 0.0f }, { "estructura.campamento.empalizada", 9.0f, 14.0f, 1.57f },
    };
    for (size_t i = 0; i < sizeof(START) / sizeof(START[0]); i++)
        props_add(props, START[i].id, ground_at(t, START[i].x, START[i].z), START[i].yaw);
    scatter(props, t, &ga->rng, "utileria.objeto.lena", 6, 14.0f, 30.0f);
    scatter(props, t, &ga->rng, "utileria.material.piedra", 4, 20.0f, 40.0f);
    scatter(props, t, &ga->rng, "utileria.material.barro", 3, 20.0f, 40.0f);
    scatter(props, t, &ga->rng, "mapa.vegetacion.hierba_alta", 28, 18.0f, 45.0f);
    // Lo que se recolecta para fabricar: matas de hierbas curativas y pedernal.
    scatter(props, t, &ga->rng, "mapa.vegetacion.mata_hierbas", 12, 16.0f, 70.0f);
    scatter(props, t, &ga->rng, "utileria.material.pedernal", 8, 20.0f, 70.0f);
    gems_scatter(ga, props, t); // rocas que romper y corales en los lagos

    // Animales: el ganado del campamento y manadas en los alrededores.
    fg_init(ga, t);
    // Lo que se lleva encima, la carreta y la armeria (src/game/inventory_game.c).
    ig_init(ga, props, t);
}

bool ga_menu_open(const GameActions *ga) { return ga->menu_open; }

Stockpile *ga_stock_at(GameActions *ga, float x, float z) {
    static Stockpile none; // sin campamentos: un acopio vacio (lo que se deje ahi se pierde)
    int k = camp_at(ga->camps, CAMPS_MAX, x, z);
    if (k < 0) k = camp_nearest(ga->camps, CAMPS_MAX, x, z, NULL);
    if (k < 0) {
        stock_init(&none);
        return &none;
    }
    return &ga->camps[k].stock;
}

// El acopio de un campamento de verdad (donde estas, el que va en marcha o el mas cercano), o NULL.
static Stockpile *camp_stock(GameActions *ga) {
    int k = ga->here >= 0 && ga->here < CAMPS_MAX && ga->camps[ga->here].used ? ga->here : ga_marching(ga);
    if (k < 0) k = camp_nearest(ga->camps, CAMPS_MAX, ga->player_pos.x, ga->player_pos.z, NULL);
    return k >= 0 ? &ga->camps[k].stock : NULL;
}

Stockpile *ga_stock(GameActions *ga) {
    if (ga->here >= 0 && ga->camps[ga->here].used) return &ga->camps[ga->here].stock;
    int k = ga_marching(ga); // en marcha, el acopio va cargado en la columna, contigo
    if (k >= 0) return &ga->camps[k].stock;
    return ga_stock_at(ga, ga->player_pos.x, ga->player_pos.z);
}

const Stockpile *ga_stock_c(const GameActions *ga) { return ga_stock((GameActions *)ga); }
bool ga_blocks_input(const GameActions *ga) {
    return ga->menu_open || ga->climbing || ga->inv_open || ga->equip_open || ga->dlg.open || pg_active(); // ubicando una obra: la vista aerea
}

float ga_speed_scale(const GameActions *ga) {
    // Montado, la montura (y el amuleto del caballo); a pie, cuanto pesa lo que llevas.
    if (ga->mounted >= 0) { // lo heredado, y con hambre o sed corre menos (src/sim/riding.h)
        const Animal *m = &ga->animals[ga->mounted];
        return species_def(m->species)->ride_speed * (1.0f + 0.5f * ig_stat(ga, STAT_RIDING)) * mount_speed_scale(m->pace, m->hunger, m->thirst);
    }
    return ig_speed_scale(ga) * (1.0f + ig_stat(ga, STAT_SPEED)) * wg_speed_scale(ga); // a pie: la carga, tatuajes y joyas, la sed
}

// ---------------------------------------------------------------- objetivos
#define GRAPPLE_CITY_WALL (-2) // ga->target de la trepa: la muralla de una ciudad (src/game/city_game.c)

static int wall_ahead(const Props *props, const Player *p) {
    for (int i = 0; i < props->count; i++) {
        const char *id = props->items[i].item->id;
        if (!strstr(id, "empalizada") && !strstr(id, "muro") && !strstr(id, "muralla")) continue;
        if (in_front(p, props->items[i].pos.x, props->items[i].pos.z, LASSO_RANGE)) return i;
    }
    return -1;
}

static int animal_ahead(const GameActions *ga, const Player *p, AnimalState state, float range, bool need_front) {
    int best = -1;
    float best_d = range;
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *a = &ga->animals[i];
        if (!a->used || a->state != state || a->ridden) continue;
        float d = dist2d(p->pos, (Vector3){ a->x, 0, a->z });
        if (d < best_d && (!need_front || in_front(p, a->x, a->z, range))) {
            best_d = d;
            best = i;
        }
    }
    return best;
}

// ---------------------------------------------------------------- acciones del jugador
// En una cueva (src/game/cave_game.c): afuera el mundo se detiene y el jugador queda en la boca; adentro
// solo se empuña, se enfunda, se enciende la antorcha y se llena el odre en su agua (F es de la cueva).
static bool g_in_cave;
void ga_set_in_cave(bool on) { g_in_cave = on; }
bool ga_in_cave(void) { return g_in_cave; }

static void start_action(GameActions *ga, ActionId a, const Props *props, const Player *p, char *log, size_t len) {
    const ActionDef *d = action_def(a);
    if (ga->doing >= 0 || ga->climbing) return;
    if (g_in_cave && a != ACTION_CHANGE_GRIP && a != ACTION_SHEATHE && a != ACTION_LIGHT_TORCH && a != ACTION_FILL_WATER) {
        snprintf(log, len, T("En la cueva no se puede: %s."), T(d->name));
        return;
    }
    // Lo que pide la accion (el odre, la criba...): de la tribu (el acopio, lo de siempre) o encima (la mochila).
    if (d->requires && !has_item(ga, d->requires) && ig_count(ga, props, p, d->requires) <= 0) {
        snprintf(log, len, T("Te falta: %s."), item_name(ga, d->requires));
        return;
    }
    const Ingredient *miss = stock_first_missing(ga_stock(ga), d->mats);
    if (miss) {
        snprintf(log, len, T("Falta en el acopio: %s (%d de %d)."), item_name(ga, miss->id),
                 stock_count(ga_stock_c(ga), miss->id), miss->count);
        return;
    }
    ga->target = -1;
    switch (a) {
    case ACTION_TAKE: {
        if (ig_take_loot(ga, props, p, log, len)) return; // una bolsa de botin cerca: al momento
        if (gems_coral(ga, (Props *)props, p, log, len)) return; // un arrecife de coral: al momento
        if (props_nearest(props, p->pos, REACH, true) < 0 && fg_cut_grass(ga, (Props *)props, p, log, len)) return; // forraje
        if (props_nearest(props, p->pos, REACH, true) < 0 && forge_site_near(ga->terrain, p->pos.x, p->pos.z)) { // una veta de hierro
            start_action(ga, ACTION_MINE, props, p, log, len);
            return;
        }
        int near = props_nearest(props, p->pos, REACH, true);
        ga->take_all = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        if (near >= 0 && goes_to_bags(props->items[near].item)) break; // a la mochila: no hace falta mano libre
        if (ga->hands.carried[0]) {
            snprintf(log, len, "%s", T("Ya llevas algo: T para lanzarlo."));
            return;
        }
        if (!hands_can_take(&ga->hands)) {
            snprintf(log, len, "%s", T("Necesitas una mano libre (enfunda con la tecla de su casilla, 1 a 9)."));
            return;
        }
        if (near < 0) {
            snprintf(log, len, "%s", T("No hay nada que tomar al alcance."));
            return;
        }
        break;
    }
    case ACTION_THROW:
        if (!ga->hands.carried[0]) {
            snprintf(log, len, "%s", T("No llevas nada para lanzar (F para tomar)."));
            return;
        }
        break;
    case ACTION_SHEATHE:
        if (hands_grip(&ga->hands) == GRIP_EMPTY) {
            snprintf(log, len, "%s", T("No tienes armas que enfundar."));
            return;
        }
        break;
    case ACTION_THROW_GRAPPLE:
        if (ga->mounted >= 0) {
            snprintf(log, len, "%s", T("Desmonta antes de trepar (R)."));
            return;
        }
        if ((ga->target = wall_ahead(props, p)) < 0) {
            Vector3 top, over, to;
            if (ga->terrain && ct_wall_ahead(ga, ga->terrain, p, &top, &over, &to)) { // la muralla de una ciudad
                ga->target = GRAPPLE_CITY_WALL;
                break;
            }
            snprintf(log, len, "%s", T("No hay un muro a tiro de trepa delante."));
            return;
        }
        break;
    case ACTION_THROW_LASSO: {
        // El animal elegido como objetivo (O o un toque, A3), si esta a tiro; si no, el de delante.
        int tg = g_target_animal;
        bool aimed = tg >= 0 && tg < ga->animal_count && ga->animals[tg].used && ga->animals[tg].state == ANIMAL_WILD &&
                     !ga->animals[tg].ridden && dist2d(p->pos, (Vector3){ ga->animals[tg].x, 0, ga->animals[tg].z }) < LASSO_RANGE;
        if ((ga->target = aimed ? tg : animal_ahead(ga, p, ANIMAL_WILD, LASSO_RANGE, true)) < 0) {
            snprintf(log, len, "%s", T("No hay un animal salvaje a tiro de lazo delante."));
            return;
        }
        break;
    }
    case ACTION_PAN:
        if (!ga->terrain || !gems_water_ahead(ga->terrain, p)) {
            snprintf(log, len, "%s", T("Para cribar hay que estar en la orilla, mirando al agua."));
            return;
        }
        break;
    case ACTION_FILL_WATER:
        if (ga_in_cave() ? cv_water() == CAVE_WATER_NONE // adentro, la fuente o el agua quieta (D6)
                         : !ga->terrain || (!gems_water_ahead(ga->terrain, p) && !wg_at_well(ga->terrain, p->pos.x, p->pos.z))) {
            snprintf(log, len, "%s", T("Para llenar el odre hay que estar en la orilla, mirando al agua, o junto a un pozo."));
            return;
        }
        if (wg_water_room(ga, props, p) <= 0) {
            snprintf(log, len, "%s", T("Tus odres ya están llenos."));
            return;
        }
        break;
    case ACTION_ICE_HOLE: {
        Vector3 at;
        if (!ga->terrain || !fg_ice_hole_spot(ga, ga->terrain, p, &at)) {
            snprintf(log, len, "%s", T("Para abrir un agujero hay que estar sobre el hielo de un lago o un río hondo, mirando adonde lo quieres."));
            return;
        }
        break;
    }
    case ACTION_ICE_FISH:
        if (fg_ice_hole_near(ga, p) < 0) {
            snprintf(log, len, "%s", T("Para pescar en el hielo hay que estar junto a un agujero (ábrelo con el picahielo)."));
            return;
        }
        break;
    case ACTION_MINE:
        if (!forge_site_near(ga->terrain, p->pos.x, p->pos.z)) {
            snprintf(log, len, "%s", T("Para picar hay que estar junto a una veta de hierro (los exploradores las marcan en el mapa)."));
            return;
        }
        break;
    case ACTION_BOIL:
        if (!ga->fire_near || ga->fires_out) {
            snprintf(log, len, "%s", T("Para hervir el agua hace falta un fuego encendido cerca."));
            return;
        }
        if (ig_count(ga, props, p, "utileria.consumible.agua") <= 0) {
            snprintf(log, len, "%s", T("No tienes agua cruda que hervir (llena el odre en la orilla)."));
            return;
        }
        break;
    case ACTION_SADDLE:
        if ((ga->target = animal_ahead(ga, p, ANIMAL_TAMED, SADDLE_RANGE, false)) < 0) {
            snprintf(log, len, "%s", T("No hay un animal domado cerca para ensillar."));
            return;
        }
        if (!species_def(ga->animals[ga->target].species)->rideable) {
            snprintf(log, len, T("Un %s no se puede montar."), T(species_def(ga->animals[ga->target].species)->name));
            return;
        }
        if (!animal_adult(&ga->animals[ga->target])) {
            snprintf(log, len, T("Es un potro: todavía no se ensilla (crece en %.0f días)."), ceilf(ga->animals[ga->target].foal));
            return;
        }
        break;
    default: break;
    }
    stock_take_all(ga_stock(ga), d->mats);
    ga->doing = a;
    ga->timer = 0.0f;
}

void ga_climb(GameActions *ga, const Player *p, Vector3 top, Vector3 over, Vector3 to) {
    ga->climbing = true;
    ga->climb_t = 0.0f;
    ga->climb_from = p->pos;
    ga->climb_top = top;
    ga->climb_over = over;
    ga->climb_to = to;
}

static void start_climb(GameActions *ga, const Props *props, const Terrain *t, const Player *p, int wall) {
    const Prop *w = &props->items[wall];
    // Del jugador al muro, por encima y al otro lado.
    float dx = w->pos.x - p->pos.x, dz = w->pos.z - p->pos.z, d = sqrtf(dx * dx + dz * dz);
    if (d < 0.01f) d = 0.01f;
    dx /= d;
    dz /= d;
    float top = w->pos.y + w->item->h + 0.1f;
    ga->climbing = true;
    ga->climb_t = 0.0f;
    ga->climb_from = p->pos;
    ga->climb_top = (Vector3){ w->pos.x - dx * 0.5f, top, w->pos.z - dz * 0.5f };
    ga->climb_over = (Vector3){ w->pos.x + dx * 0.5f, top, w->pos.z + dz * 0.5f };
    ga->climb_to = ground_at(t, w->pos.x + dx * 1.5f, w->pos.z + dz * 1.5f);
}

static void finish_action(GameActions *ga, Props *props, const Terrain *t, const Player *p, char *log, size_t len) {
    ActionId a = (ActionId)ga->doing;
    const ActionDef *d = action_def(a);
    ga->doing = -1;
    switch (a) {
    case ACTION_TAKE: {
        int i = props_nearest(props, p->pos, REACH, true);
        if (i < 0) break;
        const InvItem *it = props->items[i].item;
        if (!strcmp(it->id, "mapa.vegetacion.mata_hierbas")) { // recolectar hierbas curativas
            int n = 1 + rng_range(&ga->rng, 2), kept = ig_store(ga, props, p, "utileria.consumible.hierbas", n, 1.0f);
            snprintf(log, len, kept ? T("Recoges %d hierbas curativas.") : T("No te caben más hierbas."), kept);
            if (kept) props_remove(props, i);
        } else if (goes_to_bags(it)) {
            // A la mochila (o donde quepa); con Mayús, todo lo que haya alrededor.
            int taken = 0, left = 0;
            const char *last = T(it->name);
            for (int k = props->count - 1; k >= 0; k--) {
                const Prop *pr = &props->items[k];
                if (k != i && (!ga->take_all || pr->flying || !goes_to_bags(pr->item) ||
                               Vector3Distance(pr->pos, p->pos) > REACH + 1.5f ||
                               !strcmp(pr->item->id, "mapa.vegetacion.mata_hierbas")))
                    continue;
                if (ig_store(ga, props, p, pr->item->id, 1, pr->condition) == 1) {
                    last = T(pr->item->name);
                    taken++;
                    props_remove(props, k);
                    if (k < i) i--;
                } else {
                    left++;
                }
            }
            if (taken > 1) snprintf(log, len, T("Tomas %d cosas%s."), taken, left ? TextFormat(T(" (%d no caben)"), left) : "");
            else if (taken) snprintf(log, len, T("Tomaste: %s."), last);
            else if (is_resource(it->id) && !ga->hands.carried[0] && hands_take(&ga->hands, it->id)) { // demasiado grande: en brazos
                snprintf(log, len, T("No cabe en la mochila: llevas %s en brazos (T para soltarlo)."), T(it->name));
                props_remove(props, i);
            } else snprintf(log, len, T("No te cabe: %s."), T(it->name));
        } else if (hands_take(&ga->hands, it->id)) {
            snprintf(log, len, T("Tomaste: %s (T para lanzarlo)."), T(it->name));
            props_remove(props, i);
        }
        break;
    }
    case ACTION_THROW: {
        char id[INV_ID_LEN];
        if (!hands_throw(&ga->hands, id, sizeof(id))) break;
        Vector3 f = forward_of(p->yaw);
        int i = props_add(props, id, (Vector3){ p->pos.x + f.x * 0.6f, p->pos.y + 1.5f, p->pos.z + f.z * 0.6f }, p->yaw);
        if (i >= 0) {
            props->items[i].flying = true;
            props->items[i].vel = (Vector3){ f.x * 9.0f, 4.0f, f.z * 9.0f };
        }
        snprintf(log, len, T("Lanzaste: %s."), item_name(ga, id));
        break;
    }
    case ACTION_CHANGE_GRIP:
        ga->preset = (ga->preset + 1) % PRESET_COUNT;
        apply_preset(ga);
        snprintf(log, len, T("Empuñadura: %s."), grip_name(hands_grip(&ga->hands)));
        break;
    case ACTION_SHEATHE:
        hands_toggle_sheathe(&ga->hands);
        torch_check(ga);
        snprintf(log, len, "%s", ga->hands.sheathed ? T("Enfundaste las armas: manos libres.") : T("Desenfundaste."));
        break;
    case ACTION_LIGHT_TORCH:
        hands_equip(&ga->hands, inventory_find(ga->inv, d->requires), HAND_LEFT);
        ga->torch_lit = true;
        snprintf(log, len, "%s", T("Encendiste la antorcha (mano izquierda)."));
        break;
    case ACTION_THROW_GRAPPLE:
        if (ga->target == GRAPPLE_CITY_WALL) {
            Vector3 top, over, to;
            if (ct_wall_ahead(ga, t, p, &top, &over, &to)) {
                ga_climb(ga, p, top, over, to);
                snprintf(log, len, "%s", T("La trepa se engancha en las almenas: ¡a escalar la muralla!"));
            }
        } else if (ga->target >= 0 && ga->target < props->count) {
            start_climb(ga, props, t, p, ga->target);
            snprintf(log, len, "%s", T("La trepa se engancha: ¡a escalar!"));
        }
        break;
    case ACTION_THROW_LASSO: {
        Animal *an = &ga->animals[ga->target];
        if (!an->used) break;
        const SpeciesDef *sd = species_def(an->species);
        char who[48];
        snprintf(who, sizeof(who), "%s", T(sd->name));
        if (who[0] >= 'A' && who[0] <= 'Z') who[0] = (char)(who[0] - 'A' + 'a');
        float hx, hz; // domado, su casa: el campamento mas cercano (antes, siempre el inicial)
        fg_home_camp(ga, an->x, an->z, &hx, &hz);
        switch (animal_lasso(an, &ga->rng, ga->mounted >= 0 ? 0.1f : 0.0f, hx, hz)) {
        case TAME_OK:
            if (an->state == ANIMAL_BOUND)
                snprintf(log, len, T("¡Atrapaste al %s con el lazo! Dale carne (F) antes de que se suelte."), who);
            else {
                snprintf(log, len, T("¡Domaste: %s! Ahora sigue a la tribu%s."), who, sd->rideable ? T(" (silla para montarlo)") : "");
                tg_xp(ga, XP_TAME, log, len);
            }
            break;
        case TAME_TOO_STRONG: snprintf(log, len, T("El %s está demasiado entero: debilítalo peleando antes del lazo."), who); break;
        case TAME_NEVER: snprintf(log, len, T("Un animal así no se doma (%s): solo se caza."), who); break;
        case TAME_ALREADY: snprintf(log, len, "%s", T("Ya es de la tribu.")); break;
        default: snprintf(log, len, T("El %s se zafó del lazo."), who); break;
        }
        break;
    }
    case ACTION_SADDLE:
        if (animal_saddle(&ga->animals[ga->target]))
            snprintf(log, len, "%s", T("Montura instalada: R para montar."));
        break;
    case ACTION_PAN: gems_pan(ga, props, p, log, len); break;
    case ACTION_MINE: forge_mine(ga, props, p, log, len); break;
    case ACTION_ICE_HOLE: {
        Vector3 at;
        if (t && fg_ice_hole_spot(ga, t, p, &at)) {
            fg_ice_hole_open(ga, at);
            snprintf(log, len, "%s", T("Abriste un agujero en el hielo. Pesca en él (Tab → Acciones), y no lo pises."));
        }
        break;
    }
    case ACTION_ICE_FISH: fg_ice_fish(ga, p, fg_ice_hole_near(ga, p), log, len); break;
    case ACTION_FILL_WATER: {
        // En tus odres (los bolsillos y la mochila), no en el acopio.
        if (ga_in_cave() && cv_water() == CAVE_WATER_SPRING) { // la fuente de una cueva (D6): sale de la roca, limpia
            int n = ig_store_own(ga, props, p, "utileria.consumible.agua_hervida", wg_water_room(ga, props, p), 1.0f);
            snprintf(log, len, T("Llenas el odre en la fuente: +%d agua limpia (sale de la roca: no hace falta hervirla)."), n);
            break;
        }
        if (!ga_in_cave() && ga->terrain && wg_at_well(ga->terrain, p->pos.x, p->pos.z)) { // el pozo: agua limpia, como hervida
            int n = ig_store_own(ga, props, p, "utileria.consumible.agua_hervida", wg_water_room(ga, props, p), 1.0f);
            snprintf(log, len, T("Sacas agua del pozo: +%d agua limpia (no hace falta hervirla)."), n);
            break;
        }
        int n = ig_store_own(ga, props, p, "utileria.consumible.agua", wg_water_room(ga, props, p), 1.0f);
        snprintf(log, len, T("Llenas el odre: +%d agua cruda. Hiérvela junto a un fuego antes de beberla (o bebe con riesgo)."), n);
        break;
    }
    case ACTION_BOIL: {
        int n = ig_count(ga, props, p, "utileria.consumible.agua");
        if (n > 4) n = 4; // una olla
        ig_use(ga, props, p, "utileria.consumible.agua", n);
        int kept = ig_store(ga, props, p, "utileria.consumible.agua_hervida", n, 1.0f);
        snprintf(log, len, T("Hierves el agua: +%d agua hervida, sin espíritus malditos."), kept);
        break;
    }
    default:
        if (d->produces) { // instalar fogata, tienda, cavar trinchera
            Vector3 at = ground_ahead(t, p, 2.5f);
            props_add(props, d->produces, at, p->yaw);
            snprintf(log, len, T("Hecho: %s."), item_name(ga, d->produces));
            if (a == ACTION_PLACE_TENT) cg_basic_structure(ga, at.x, at.z); // lejos de todo: un campamento nuevo
        }
        if (a == ACTION_DIG_TRENCH) gems_dig(ga, props, p, log, len); // a veces sale algo de la tierra
        break;
    }
}

// La gente que vive en el campamento k (activa).
static int camp_people(const GameActions *ga, int k) {
    int n = 0;
    if (k < 0 || k >= CAMPS_MAX || !ga->camps[k].used) return 0;
    for (int i = 0; ga->troop_ref && i < ga->troop_ref->count; i++)
        n += ga->troop_ref->members[i].camp == k && ga->troop_ref->members[i].status == STATUS_ACTIVE;
    return n;
}

// Una obra de campamento grande (el taller): false, con el aviso, si en k no vive bastante gente.
static bool big_enough(const GameActions *ga, const BuildDef *d, int k, char *log, size_t len) {
    if (d->min_people <= 0) return true;
    int people = camp_people(ga, k);
    if (people >= d->min_people) return true;
    snprintf(log, len, T("%s necesita un campamento grande: %d personas o más (aquí viven %d)."), T(d->name), d->min_people, people);
    return false;
}

// L -> Obras: si alcanza el acopio, la camara sube para ubicarla (src/game/place_game.c); se paga al colocarla.
static void start_build(GameActions *ga, BuildId b, const Terrain *t, const Player *p, char *log, size_t len) {
    (void)t;
    const BuildDef *d = build_def(b);
    if (g_in_cave) {
        snprintf(log, len, "%s", T("En la cueva no se construye: sal primero."));
        return;
    }
    if (ga->project_count >= GA_MAX_PROJECTS) {
        snprintf(log, len, "%s", T("Demasiadas obras a la vez."));
        return;
    }
    if (!big_enough(ga, d, ga->here, log, len)) return;
    const Ingredient *miss = stock_first_missing(ga_stock(ga), d->mats);
    if (miss) {
        snprintf(log, len, T("Falta en el acopio: %s (%d de %d)."), item_name(ga, miss->id),
                 stock_count(ga_stock_c(ga), miss->id), miss->count);
        return;
    }
    pg_begin(ga, b, ga->here >= 0 && ga->here < CAMPS_MAX && ga->camps[ga->here].used ? ga->here : -1, p->pos.x, p->pos.z);
}

// Desde el guardian: la obra va en su campamento, con su acopio.
bool ga_order_build(GameActions *ga, BuildId b, int camp, char *log, size_t len) {
    const BuildDef *d = build_def(b);
    if (camp < 0 || camp >= CAMPS_MAX || !ga->camps[camp].used) return false;
    if (ga->project_count >= GA_MAX_PROJECTS) {
        snprintf(log, len, "%s", T("Demasiadas obras a la vez."));
        return false;
    }
    if (!big_enough(ga, d, camp, log, len)) return false;
    Stockpile *st = &ga->camps[camp].stock;
    const Ingredient *miss = stock_first_missing(st, d->mats);
    if (miss) {
        snprintf(log, len, T("Falta en el acopio: %s (%d de %d)."), item_name(ga, miss->id), stock_count(st, miss->id), miss->count);
        return false;
    }
    pg_begin(ga, b, camp, ga->camps[camp].x, ga->camps[camp].z);
    return true;
}

static void start_craft(GameActions *ga, CraftId c, const Props *props, const Player *p, const Troop *troop, char *log,
                        size_t len) {
    const CraftDef *d = craft_def(c);
    if (ga->crafting >= 0) {
        snprintf(log, len, T("Ya estás fabricando algo: %s."), T(craft_def((CraftId)ga->crafting)->name));
        return;
    }
    if (d->building && !forge_station(ga, props, p, d->building, false, false)) {
        if (!strcmp(d->building, FORGE_MOBILE_ID)) snprintf(log, len, "%s", T("Hace falta una forja móvil a mano (o un horno, o el taller del herrero)."));
        else snprintf(log, len, T("Hace falta: %s."), item_name(ga, d->building));
        return;
    }
    float secs = craft_seconds(d, troop);
    if (secs < 0.0f) {
        snprintf(log, len, T("Hace falta un %s en la tribu."), T(role_name(d->role)));
        return;
    }
    // Los ingredientes: lo que llevas encima, lo que tienes cerca o el acopio (en el campamento).
    const Ingredient *miss = ig_first_missing(ga, props, p, d->mats);
    if (miss) {
        snprintf(log, len, T("Falta: %s (%d de %d)."), item_name(ga, miss->id), ig_count(ga, props, p, miss->id), miss->count);
        return;
    }
    ig_use_all(ga, props, p, d->mats);
    ga->crafting = c;
    ga->craft_timer = 0.0f;
    ga->craft_total = secs / (1.0f + fmaxf(0.0f, ig_stat(ga, STAT_CRAFT))); // las manos del clan
    snprintf(log, len, craft_by_hand(d) ? T("Fabricando: %s.") : T("Forjando: %s."), T(d->name));
}

// ---------------------------------------------------------------- NPCs
int ga_marching(const GameActions *ga) {
    for (int k = 0; k < CAMPS_MAX; k++)
        if (ga->camps[k].used && ga->camps[k].migrating) return k;
    return -1;
}

bool ga_away(const GameActions *ga, const Member *m) {
    if (m->journey > 0) return true;
    if (m->camp < 0 || m->camp >= CAMPS_MAX || !ga->camps[m->camp].used) return false;
    const CampTask *t = camp_task_of(&ga->camps[m->camp], m->id); // los que salen siguen siendo de su campamento
    return t && task_away(t->kind);
}

// Mantiene un NPC por integrante activo de la tropa (los nuevos aparecen junto al fuego).
static void sync_npcs(GameActions *ga, const Troop *troop, const Terrain *t) {
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
        Npc *n = &ga->npcs[i];
        const Member *m = &troop->members[i];
        bool fresh = n->member_id != m->id;
        if (fresh) {
            memset(n, 0, sizeof(*n));
            n->member_id = m->id;
            n->project = n->job = -1;
        }
        // La casa: en espiral dorada alrededor del fuego de su campamento.
        int camp = m->camp >= 0 && m->camp < CAMPS_MAX && ga->camps[m->camp].used ? m->camp : -1;
        if (fresh || n->home_camp != camp + 1) {
            const CampSite *c = camp >= 0 ? &ga->camps[camp] : NULL;
            float a = (float)i * 2.39996f, r = 5.5f + (float)(i % 3) * 1.5f;
            float cx = c ? c->x : n->pos.x, cz = c ? c->z : n->pos.z;
            n->home = ground_at(t, cx + cosf(a) * r, cz + sinf(a) * r);
            if (fresh) n->pos = n->home;
            n->home_camp = camp + 1;
        }
    }
}

static bool npc_walk(Npc *n, const Terrain *t, Vector3 to, float dt) {
    float d = dist2d(n->pos, to);
    n->moving = d >= 0.3f && n->sunk <= 0.0f; // en el agua helada no se mueve (src/game/hazards_game.c)
    if (d < 0.3f || n->sunk > 0.0f) {
        ng_agent(n, n->pos, 0.0f, 0.0f, NPC_RADIUS); // quieto: que lo esquiven
        return d < 0.3f;
    }
    float x0 = n->pos.x, z0 = n->pos.z;
    ng_step(n, &n->pos, to, NPC_RADIUS, NPC_SPEED, dt, NULL); // rodea lo que hay y esquiva a los demas (src/game/nav_game.h)
    terrain_wade_step(t, x0, z0, n->pos.y, &n->pos.x, &n->pos.z); // vadea y cruza un rio a nado; rodea los lagos
    terrain_water_push(t, &n->pos.x, &n->pos.z, n->pos.y, dt);     // y la corriente lo arrastra aguas abajo
    n->pos.y = terrain_body_y(t, n->pos.x, n->pos.z, n->pos.y);    // (o va por el puente)
    float mx = n->pos.x - x0, mz = n->pos.z - z0;
    if (mx * mx + mz * mz > 1e-8f) n->yaw = atan2f(mx, mz); // mira hacia donde va
    return false;
}

static Npc *npc_of(GameActions *ga, const Troop *troop, int member_id) {
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++)
        if (ga->npcs[i].member_id == member_id) return &ga->npcs[i];
    return NULL;
}

// Un NPC libre hace una accion individual (las mismas definiciones que el jugador).
static bool npc_assign_job(GameActions *ga, const Troop *troop, const Terrain *t, ActionId a, Vector3 where) {
    const ActionDef *d = action_def(a);
    if (!(d->actors & ACTOR_NPC) || !stock_has_all(ga_stock(ga), d->mats)) return false;
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
        Npc *n = &ga->npcs[i];
        if (troop->members[i].status != STATUS_ACTIVE || n->project >= 0 || n->job >= 0 || n->escort) continue;
        stock_take_all(ga_stock(ga), d->mats);
        n->job = a;
        n->job_pos = ground_at(t, where.x, where.z);
        n->job_timer = 0.0f;
        return true;
    }
    return false;
}

static void update_npcs(GameActions *ga, Props *props, const Terrain *t, const Troop *troop, float dt, char *log,
                        size_t len) {
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
        Npc *n = &ga->npcs[i];
        const Member *m = &troop->members[i];
        if (m->status != STATUS_ACTIVE || n->escort || ga_away(ga, m)) continue; // de viaje o de salida: src/game/travel_game.c, camp_game.c
        if (n->guarding || n->alarm > 0.0f) continue; // de guardia o escondiendose: lo mueve src/game/combat_game.c
        if (n->project >= 0 && n->project < ga->project_count) {
            const BuildProject *bp = &ga->projects[n->project];
            float ang = (float)i * 1.3f; // cada uno en su lado de la obra
            npc_walk(n, t, (Vector3){ bp->x + cosf(ang) * 1.6f, 0, bp->z + sinf(ang) * 1.6f }, dt);
        } else if (n->job >= 0) {
            if (npc_walk(n, t, n->job_pos, dt)) {
                n->job_timer += dt;
                const ActionDef *d = action_def((ActionId)n->job);
                if (n->job_timer >= d->seconds) {
                    if (d->produces) props_add(props, d->produces, n->job_pos, n->yaw);
                    snprintf(log, len, T("%s terminó: %s."), m->name, T(d->name));
                    n->job = -1;
                }
            }
        } else {
            npc_walk(n, t, n->home, dt);
        }
    }
}

// ---------------------------------------------------------------- menu de acciones (L): disposicion
// Lo comparten el dibujo y el raton. Pantalla virtual de 640x360.
#define TAB_W 520
#define TAB_H 312
#define TAB_X ((640 - TAB_W) / 2)
#define TAB_Y 14
#define TAB_PAD (UI_PANEL_INSET + 3)
#define GRID_COLS 6
#define GRID_ROWS 6
#define TILE 36
#define TILE_GAP 4

static const IconId TAB_ICONS[4] = { ICON_ACCIONES, ICON_OBRAS, ICON_FABRICAR, ICON_REPARAR };
static const IconId ACTION_ICONS[ACTION_COUNT] = { ICON_TOMAR,   ICON_LANZAR,   ICON_EMPUNAR, ICON_ENFUNDAR,
                                                   ICON_FOGATA,  ICON_TIENDA,   ICON_TRINCHERA, ICON_TREPA,
                                                   ICON_LAZO,    ICON_ANTORCHA, ICON_ENSILLAR, ICON_GEMA,
                                                   ICON_AGUA,    ICON_HERVIR,   ICON_MINERAL, ICON_PICAHIELO,
                                                   ICON_PESCAR };
static const IconId BUILD_ICONS[BUILD_COUNT] = { ICON_REFUGIO, ICON_OBRAS, ICON_MURO_PIEDRA, ICON_HOGUERA, ICON_TOTEM,
                                                 ICON_HORNO,   ICON_FUNDICION, ICON_FUNDICION, ICON_TORRE, ICON_CORRAL,
                                                 ICON_ESTRUCTURA, ICON_REFUGIO, ICON_TIENDA, ICON_FABRICAR };

static Rectangle tab_rect(int t) {
    return (Rectangle){ (float)(TAB_X + TAB_PAD + t * 32), (float)(TAB_Y + TAB_PAD), 28, 28 };
}

static int grid_first_row(int cur) {
    int row = cur / GRID_COLS;
    return row >= GRID_ROWS ? row - GRID_ROWS + 1 : 0; // el elegido siempre a la vista
}

static Rectangle grid_rect(int i, int first_row) {
    int c = i % GRID_COLS, r = i / GRID_COLS - first_row;
    return (Rectangle){ (float)(TAB_X + TAB_PAD + c * (TILE + TILE_GAP)), (float)(TAB_Y + TAB_PAD + 38 + r * (TILE + TILE_GAP)),
                        TILE, TILE };
}

// ---------------------------------------------------------------- actualizacion
// Una bolsa de botin a tus pies (la toma F).
static bool loot_near(const GameActions *ga, const Player *p) {
    for (int i = 0; i < GA_LOOT; i++)
        if (ga->loot_age[i] >= 0.0f && dist2d(ga->loot_pos[i], p->pos) < 2.5f) return true;
    return false;
}

// Un horno o una fundicion de la tribu a mano (para fabricar).
static bool oven_near(const Props *props, const Player *p) {
    for (int i = 0; i < props->count; i++)
        if (strstr(props->items[i].item->id, "estructura.campamento.horno") && dist2d(p->pos, props->items[i].pos) < 3.0f) return true;
    return false;
}

// F: lo que se hace con las cosas. Un enemigo abatido (lo toma prisionero, src/game/combat_game.c); los
// animales y las colmenas (src/game/fauna_game.c; Mayus+F, quieto junto al ganado, lo sacrifica); tomar
// objetos y botin (Mayus: todo lo de alrededor); la escala y la puerta de una muralla
// (src/game/city_game.c); saquear un campamento rival o los campos de una ciudad (src/game/trade_game.c);
// el pozo (sacar agua) y el horno (fabricar). Hablar y comerciar son Enter (talk).
static void interact(GameActions *ga, Troop *troop, Props *props, const Terrain *t, Player *p, char *log, size_t len) {
    if (cv_claimed_interact()) return; // en la boca de una cueva, F fue para explorar (src/game/cave_game.c)
    int near = props_nearest(props, p->pos, REACH, true);
    float prop_d = near >= 0 ? dist2d(p->pos, props->items[near].pos) : 1e9f;
    float animal_d = ga->mounted < 0 ? fg_interact_dist(ga, p) : 1e9f;
    float downed_d = ga->mounted < 0 ? cb_capture_dist() : 1e9f;
    if (downed_d <= CB_DOWNED_REACH && downed_d <= prop_d && downed_d <= animal_d) { // un abatido: prisionero
        cb_request_capture();
        return;
    }
    if (animal_d < 1e8f && animal_d <= prop_d) { // el animal esta mas cerca que lo que hay para tomar
        fg_interact(ga, p, (input_mods() & KM_SHIFT) && !p->moving, log, len);
        return;
    }
    if (near < 0 && t && ct_try_interact(ga, props, t, p, log, len)) return; // la escala, la puerta (src/game/city_game.c)
    if (near < 0 && td_try_loot(ga, t, p)) return;
    if (near < 0 && t && !loot_near(ga, p) && ng_try_search(ga, props, t, p, log, len)) return; // un naufragio (src/game/naufragios_game.c)
    if (near < 0 && t && wg_at_well(t, p->pos.x, p->pos.z)) {
        start_action(ga, ACTION_FILL_WATER, props, p, log, len);
        return;
    }
    if (near < 0 && oven_near(props, p)) {
        ga->menu_open = true;
        ga->menu_tab = 2;
        snprintf(log, len, "%s", T("El horno: elige qué fabricar."));
        return;
    }
    if (near < 0 && !loot_near(ga, p) && // nada que tomar, y alguien con quien hablar: es con Enter
        (cg_talk_target(ga, troop, p) >= 0 || tg_talk_target(ga, troop, p) >= 0 || td_can_talk(ga, t, p))) {
        snprintf(log, len, "%s", T("F es para las cosas: para hablar o comerciar, Enter."));
        return;
    }
    start_action(ga, ACTION_TAKE, props, p, log, len);
}

// Enter: hablar con quien este al alcance de la voz: el guardian (src/game/camp_game.c), el druida o el
// orfebre (src/game/talents_game.c); comerciar con una tribu, una aldea, una capital, un caravasar o una
// caravana, o hablar con la guardia de una puerta cerrada en guerra (src/game/trade_game.c); o con un guerrero
// legendario amigo, junto a su fuego (src/game/leyendas_game.c). Ese Enter no acepta tambien la primera opcion del
// dialogo que abre (input_use_enter).
static bool talk(GameActions *ga, const Troop *troop, const Terrain *t, const Player *p, char *log, size_t len) {
    if (!cg_try_talk(ga, troop, p) && !tg_try_talk(ga, troop, p, log, len) && !td_try_talk(ga, t, p) && !lg_try_talk(ga, troop, t, p))
        return false;
    input_use_enter();
    return true;
}

// La pista de Enter junto al guardian, el druida, el orfebre o un legendario amigo (la del comercio la pone
// src/game/trade_game.c).
static char g_talk_hint[96];
static void update_talk_hint(const GameActions *ga, const Troop *troop, const Player *p) {
    int k = cg_talk_target(ga, troop, p);
    const char *who = k >= 0 ? T("el guardián") : NULL;
    if (k < 0 && (k = tg_talk_target(ga, troop, p)) >= 0) who = troop->members[k].role == ROLE_DRUID ? T("el druida") : T("el orfebre");
    if (k >= 0) snprintf(g_talk_hint, sizeof(g_talk_hint), T("Enter: hablar con %s, %s"), troop->members[k].name, who);
    const char *leyenda = k < 0 ? lg_talk_hint(ga, ga->terrain, p) : NULL;
    if (leyenda) snprintf(g_talk_hint, sizeof(g_talk_hint), "%s", leyenda);
}

void ga_update(GameActions *ga, Props *props, const Terrain *t, Player *p, Troop *troop, float dt, char *log,
               size_t log_len) {
    ga->terrain = t;
    ga->troop_ref = troop;
    ga->here = camp_at(ga->camps, CAMPS_MAX, p->pos.x, p->pos.z);
    ga->player_pos = p->pos; // fuera de todo campamento: el acopio del mas cercano
    sync_npcs(ga, troop, t);
    ga->swap_anim = fmaxf(0.0f, ga->swap_anim - dt);
    bool other_menu = ga->inv_open || ga->equip_open || ga->dlg.open; // inventario, equipo o un dialogo
    g_talk_hint[0] = '\0';
    if (g_order_req >= 0) ga_escort_order(ga, g_order_req, log, log_len), g_order_req = -1;
    // O: el objetivo siguiente (con Mayus, el anterior); Tab: el menu de acciones; I, el
    // inventario, docs/PLAN_TACTICO_Y_CUEVAS.md).
    if (input_action_pressed(KA_TARGET) && g_combat_near && !g_in_cave && !ga->menu_open && !other_menu) g_target_req = input_mods() & KM_SHIFT ? -1 : 1;
    if (input_action_pressed(KA_MENU) && !other_menu) ga->menu_open = !ga->menu_open;
    // Lo que pide la barra rapida del HUD (teclas 1..9 o toques).
    if (ga->doing < 0 && !ga->climbing && !other_menu && !ga->menu_open) {
        if (g_quick_grip >= 0 && g_quick_grip < PRESET_COUNT) {
            int k = g_quick_grip;
            GaGrip g = ga_grip(ga, k);
            if (!g.available) snprintf(log, log_len, T("No tienes %s."), item_name(ga, g.right ? g.right : g.left));
            else if (g.active) start_action(ga, ACTION_SHEATHE, props, p, log, log_len); // otra vez: enfunda
            else {
                if (ga->hands.sheathed) hands_toggle_sheathe(&ga->hands);
                ga->preset = (k + PRESET_COUNT - 1) % PRESET_COUNT; // CHANGE_GRIP pasa a la siguiente: la pedida
                start_action(ga, ACTION_CHANGE_GRIP, props, p, log, log_len);
            }
        }
        if (g_quick_wield[0]) { // un arma o un escudo suelto: a su mano
            const char *id = preset_weapon(ga, g_quick_wield); // el mejor sable o el mejor arco que tengas
            const InvItem *it = inventory_find(ga->inv, id);
            int slot = hands_slot_of(&ga->hands, id);
            if (!it || it->hands == INV_HANDS_NONE) snprintf(log, log_len, T("%s no se empuña."), item_name(ga, id));
            else if (slot >= 0) { // ya esta en su mano: lo guarda o lo saca, y lo de la otra mano sigue igual
                hands_toggle_hand(&ga->hands, (HandSlot)slot);
                bool out = hands_out(&ga->hands, (HandSlot)slot), shield = it->hands == INV_HANDS_SHIELD;
                snprintf(log, log_len,
                         shield ? (out ? T("Te pones %s en el brazo.") : T("Te cuelgas %s a la espalda."))
                                : (out ? T("Desenfundas: %s.") : T("Enfundas: %s.")),
                         item_name(ga, id));
                ga->swap_anim = 0.5f;
            } else {
                hands_equip(&ga->hands, it, it->hands == INV_HANDS_SHIELD ? HAND_LEFT : HAND_RIGHT);
                ga->swap_anim = 0.5f;
                snprintf(log, log_len, T("Empuñas: %s."), item_name(ga, id));
            }
            torch_check(ga);
        }
        if (g_quick_craft >= 0 && g_quick_craft < CRAFT_COUNT) start_craft(ga, (CraftId)g_quick_craft, props, p, troop, log, log_len);
        if (g_quick_action >= 0) start_action(ga, (ActionId)g_quick_action, props, p, log, log_len);
        if (g_quick_swap) { // Mayus + numero: el arma empuñada, a la otra mano
            snprintf(log, log_len, hands_swap(&ga->hands) ? T("Pasas el arma a la otra mano: %s.")
                                                         : T("No se puede: el escudo va en el brazo izquierdo y las armas a dos manos, en las dos (%s)."),
                     grip_name(hands_grip(&ga->hands)));
            ga->swap_anim = 0.5f;
        }
    }
    g_quick_grip = g_quick_action = g_quick_craft = -1;
    g_quick_wield[0] = '\0';
    g_quick_swap = false;
    if (ga->menu_open) {
        // Pestañas (acciones, obras, fabricar, reparar): Q/E, Re Pág/Av Pág o un clic en su icono.
        if (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_PAGE_DOWN)) ga->menu_tab = (ga->menu_tab + 1) % 4;
        if (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_PAGE_UP)) ga->menu_tab = (ga->menu_tab + 3) % 4;
        for (int tb = 0; tb < 4; tb++)
            if (ui_click(tab_rect(tb))) ga->menu_tab = tb;
        RepairItem rep[24];
        int nrep = ga->menu_tab == 3 ? ig_repair_list(ga, props, p, rep, 24) : 0;
        int total = ga->menu_tab == 0 ? ACTION_COUNT : ga->menu_tab == 1 ? BUILD_COUNT : ga->menu_tab == 2 ? CRAFT_COUNT : nrep;
        int *cur = &ga->tab_cursor[ga->menu_tab];
        bool activate = IsKeyPressed(KEY_ENTER);
        if (total > 0) { // la cuadricula: flechas (o WASD) y el raton
            if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) *cur = (*cur + 1) % total;
            if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) *cur = (*cur + total - 1) % total;
            if ((IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) && *cur + GRID_COLS < total) *cur += GRID_COLS;
            if ((IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) && *cur >= GRID_COLS) *cur -= GRID_COLS;
            if (*cur >= total) *cur = total - 1;
            int first = grid_first_row(*cur);
            for (int i = first * GRID_COLS; i < total && i < (first + GRID_ROWS) * GRID_COLS; i++) {
                Rectangle r = grid_rect(i, first);
                if (ui_pointer_moved() && ui_hover(r)) *cur = i;
                if (ui_click(r)) { // un clic elige; otro sobre el elegido, lo hace
                    if (*cur == i) activate = true;
                    *cur = i;
                }
            }
        }
        if (activate && total > 0) {
            if (ga->menu_tab != 3) ga->menu_open = false;
            switch (ga->menu_tab) {
            case 0: start_action(ga, (ActionId)*cur, props, p, log, log_len); break;
            case 1: start_build(ga, (BuildId)*cur, t, p, log, log_len); break;
            case 2: start_craft(ga, (CraftId)*cur, props, p, troop, log, log_len); break;
            default: ig_repair(ga, props, p, troop, &rep[*cur], log, log_len); break;
            }
        }
    } else if (ga->doing < 0 && !ga->climbing && !other_menu && !g_in_cave) { // en la cueva, F es de src/game/cave_game.c
        bool talked = false;
        if (!pg_active()) { // ubicando una obra, Enter la confirma (src/game/place_game.c)
            update_talk_hint(ga, troop, p);
            if (input_action_pressed(KA_TALK)) talked = talk(ga, troop, t, p, log, log_len);
        }
        if (!talked && input_action_pressed(KA_INTERACT)) interact(ga, troop, props, t, p, log, log_len);
        if (input_action_pressed(KA_THROW)) start_action(ga, ACTION_THROW, props, p, log, log_len);
        if (input_action_pressed(KA_MOUNT)) { // montar / desmontar
            if (ga->mounted >= 0) {
                ga->animals[ga->mounted].ridden = false;
                ga->mounted = -1;
                snprintf(log, log_len, "%s", T("Desmontaste."));
            } else {
                int a = -1;
                for (int i = 0; i < ga->animal_count; i++)
                    if (animal_can_ride(&ga->animals[i]) && !ga->animals[i].h.down &&
                        dist2d(p->pos, (Vector3){ ga->animals[i].x, 0, ga->animals[i].z }) < SADDLE_RANGE)
                        a = i;
                if (a >= 0) {
                    if (ga->animals[a].penned) { // sale del corral montado: ya no vuelve a el solo
                        float hx, hz;
                        fg_home_camp(ga, ga->animals[a].x, ga->animals[a].z, &hx, &hz);
                        animal_pen_out(&ga->animals[a], hx, hz);
                    }
                    ga->mounted = a;
                    ga->animals[a].ridden = true;
                    snprintf(log, log_len, T("Montaste el %s (%s)."), T(species_def(ga->animals[a].species)->name), fg_traits_text(&ga->animals[a]));
                } else {
                    snprintf(log, log_len, "%s", T("No hay una montura ensillada cerca (lazo + silla)."));
                }
            }
        }
    }

    if (ga->doing >= 0) {
        ga->timer += dt;
        if (ga->timer >= action_def((ActionId)ga->doing)->seconds) finish_action(ga, props, t, p, log, log_len);
    }

    // Objetos en vuelo.
    for (int i = 0; i < props->count; i++) {
        Prop *pr = &props->items[i];
        if (!pr->flying) continue;
        pr->vel.y -= 18.0f * dt;
        pr->pos = Vector3Add(pr->pos, Vector3Scale(pr->vel, dt));
        float ground = terrain_height(t, pr->pos.x, pr->pos.z);
        if (pr->pos.y <= ground) {
            pr->pos.y = ground;
            pr->flying = false;
        }
    }

    // Obras: cada una elige su cuadrilla (sin repetir gente) y avanza con los que ya llegaron.
    int busy[TROOP_MAX], n_busy = 0;
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
        ga->npcs[i].project = -1;
        if (ga->npcs[i].escort) busy[n_busy++] = ga->npcs[i].member_id; // la escolta no trabaja en obras
    }
    for (int i = 0; i < ga->project_count; i++) {
        BuildProject *bp = &ga->projects[i];
        const BuildDef *d = build_def(bp->def);
        Vector3 site = { bp->x, 0, bp->z };
        bool player_near = dist2d(p->pos, site) < HELP_RANGE;
        // Trabajan los del campamento de la obra (los que estan ocupados en tareas, no); fuera de todo
        // campamento (fundando uno), la escolta que este cerca.
        int site_camp = camp_at(ga->camps, CAMPS_MAX, bp->x, bp->z);
        int excl[TROOP_MAX * 2], n_excl = 0;
        for (int k = 0; k < n_busy; k++)
            if (site_camp >= 0) excl[n_excl++] = busy[k];
        for (int k = 0; k < troop->count && k < TROOP_MAX; k++) {
            const Member *m = &troop->members[k];
            const Npc *nk = &ga->npcs[k];
            bool ok = site_camp >= 0 ? m->camp == site_camp && !nk->escort && !camp_member_busy(&ga->camps[site_camp], m->id)
                                     : nk->escort && dist2d(nk->pos, site) < 40.0f;
            if (!ok) excl[n_excl++] = m->id;
        }
        for (int k = 0; site_camp < 0 && k < n_busy; k++) { // ya en otra obra
            bool esc = false;
            for (int j = 0; j < troop->count && j < TROOP_MAX; j++)
                if (ga->npcs[j].member_id == busy[k] && ga->npcs[j].escort) esc = true;
            if (!esc) excl[n_excl++] = busy[k];
        }
        CrewPlan plan = build_plan_excluding(d, troop, player_near, excl, n_excl);
        bool present[TROOP_MAX + 1] = { false };
        ga->crew_present[i] = 0;
        ga->crew_size[i] = plan.check == BUILD_READY ? plan.workers : 0;
        for (int k = 0; plan.check == BUILD_READY && k < plan.workers; k++) {
            if (plan.ids[k] < 0) {
                present[k] = player_near;
            } else {
                Npc *n = npc_of(ga, troop, plan.ids[k]);
                if (!n || n->job >= 0) continue;
                n->project = i;
                busy[n_busy++] = plan.ids[k];
                present[k] = dist2d(n->pos, site) < (n->escort ? 12.0f : AT_SITE); // la escolta trabaja a tu lado
            }
            ga->crew_present[i] += present[k];
        }
        if (build_advance(bp, build_rate_present(d, &plan, present), dt)) {
            props_add(props, d->produces, ground_at(t, bp->x, bp->z), bp->yaw);
            snprintf(log, log_len, T("Obra terminada: %s."), T(d->name));
            if (bp->def == BUILD_SHELTER) cg_basic_structure(ga, bp->x, bp->z);
            tg_xp(ga, XP_BUILD, log, log_len);
            ga->projects[i] = ga->projects[--ga->project_count];
            ga->crew_present[i] = ga->crew_present[ga->project_count];
            ga->crew_size[i] = ga->crew_size[ga->project_count];
            i--;
        }
    }
    update_npcs(ga, props, t, troop, dt, log, log_len);

    // Forja.
    if (ga->crafting >= 0) {
        ga->craft_timer += dt;
        if (ga->craft_timer >= ga->craft_total) {
            const CraftDef *c = craft_def((CraftId)ga->crafting);
            int n = c->amount > 0 ? c->amount : 1;
            Stockpile *rack = c->to_stock ? camp_stock(ga) : NULL; // el arco encolado se cuelga a secar
            if (rack) {
                stock_add(rack, c->produces, n);
                snprintf(log, log_len, T("Hecho: %s. Queda colgado en el acopio del campamento: tarda %d días en secarse."), T(c->name),
                         BOW_DRY_DAYS);
            } else {
                // El temple (src/sim/forge.h): sale templada o, si sale mal, fragil.
                bool spoiled = c->fails && !forge_temper_roll(ga, troop);
                const char *out = spoiled ? c->fails : c->produces;
                // A lo que llevas (o al acopio, si no cabe).
                int kept = ig_store(ga, props, p, out, n, 1.0f);
                if (kept < n) stock_add(ga_stock(ga), out, n - kept);
                if (c->fails)
                    snprintf(log, log_len, spoiled ? T("El temple salió mal: %s. Puede quebrarse en un golpe.")
                                                   : T("Templado: %s. Filo duro y lomo flexible: pega más."),
                             item_name(ga, out));
                else
                    snprintf(log, log_len, "%s: %s%s.", craft_by_hand(c) ? T("Hecho") : T("Forjado"), T(c->name),
                             kept < n ? T(" (lo que no cabe, al acopio)") : "");
            }
            tg_xp(ga, XP_CRAFT, log, log_len);
            ga->crafting = -1;
        }
    }
}

// La cobertura (C, A4): lo solido de los objetos colocados (rocas, arboles, matas, ruinas, muros y
// viviendas) y, en el mundo, los mismos troncos, rocas, matas altas y peñas que se dibujan
// (terrain_cover_near). radius: lo que tapa (de un arbol, el tronco).
static bool cover_prop(const InvItem *item, float *radius) {
    if (!item) return false;
    const char *id = item->id;
    float half = 0.5f * fmaxf(item->l, item->w);
    if (!strncmp(id, "mapa.vegetacion.", 16)) {
        if (strstr(id, "arbusto") || strstr(id, "mata")) {
            *radius = fminf(0.8f * half, 1.2f);
            return *radius >= 0.3f;
        }
        *radius = 0.35f; // el tronco
        return true;
    }
    if (!strncmp(id, "mapa.roca.", 10) || !strncmp(id, "estructura.ruina.", 17) || !strncmp(id, "estructura.defensa.", 19) ||
        !strncmp(id, "estructura.vivienda.", 20)) {
        *radius = Clamp(half, 0.4f, 3.0f);
        return true;
    }
    return false;
}

// El obstaculo mas cercano, a menos de 1,6 m de su borde: su centro (en el suelo) y su radio.
static bool cover_find(const Props *props, const Terrain *t, Vector3 pos, Vector3 *center, float *radius) {
    float best = 1.6f;
    bool found = false;
    for (int i = 0; props && i < props->count; i++) {
        float r = 0.0f;
        if (!cover_prop(props->items[i].item, &r)) continue;
        float d = dist2d(pos, props->items[i].pos) - r;
        if (d < best) best = d, *center = props->items[i].pos, *radius = r, found = true;
    }
    Vector3 c = { 0 };
    float r = 0.0f;
    if (t && terrain_cover_near(t, pos.x, pos.z, best, &c, &r)) *center = c, *radius = r, found = true;
    return found;
}

void ga_toggle_cover(GameActions *ga, const Props *props, const Terrain *t, Player *p) {
    if (p->covered) { // C otra vez: sales de la cobertura (el sigilo lo alterna player_update)
        p->covered = p->peeking = false;
        return;
    }
    Vector3 c = { 0 };
    float r = 0.0f;
    if (ga->mounted >= 0 || ga->climbing || !cover_find(props, t, p->pos, &c, &r)) return; // lejos de todo: C es sigilo
    // Te pegas al obstaculo, del lado en que estabas.
    float dx = p->pos.x - c.x, dz = p->pos.z - c.z, len = sqrtf(dx * dx + dz * dz);
    if (len < 0.01f) dx = -sinf(p->yaw), dz = -cosf(p->yaw), len = 1.0f;
    float snap = r + 0.45f;
    p->pos.x = c.x + dx / len * snap, p->pos.z = c.z + dz / len * snap;
    if (t) p->pos.y = terrain_height(t, p->pos.x, p->pos.z);
    p->covered = true, p->peeking = false;
    p->cover_pos = c, p->cover_radius = r;
    p->sneaking = true;
    p->noise = 0.0f;
}

bool ga_cover_blocks(const GameActions *ga, const Player *p, Vector3 observer) {
    (void)ga;
    return p && p->covered &&
           stealth_cover_blocks(p->pos.x, p->pos.z, p->cover_pos.x, p->cover_pos.z, p->cover_radius, observer.x, observer.z);
}

void ga_after_player(GameActions *ga, Props *props, const Terrain *t, Player *p, float dt) {
    // Trepar: subir por la cuerda, pasar por encima del muro y bajar del otro lado.
    if (ga->climbing) {
        const float up = 1.6f, over = 0.6f, down = 0.4f;
        ga->climb_t += GetFrameTime();
        float c = ga->climb_t;
        if (c < up) p->pos = Vector3Lerp(ga->climb_from, ga->climb_top, c / up);
        else if (c < up + over) p->pos = Vector3Lerp(ga->climb_top, ga->climb_over, (c - up) / over);
        else if (c < up + over + down) p->pos = Vector3Lerp(ga->climb_over, ga->climb_to, (c - up - over) / down);
        else {
            p->pos = ga->climb_to;
            ga->climbing = false;
        }
        p->vy = 0.0f;
        p->grounded = !ga->climbing;
    }
    // Montado: el animal va debajo del jugador y mira hacia donde va (su rumbo), aunque el jinete
    // se gire en la montura para apuntar (el disparo parto: src/sim/riding.h). Quieto, gira con el.
    // Su velocidad, medida, elige y acompasa el clip de su marcha (antes quedaba en 0: se deslizaba quieto).
    if (ga->mounted >= 0) {
        Animal *a = &ga->animals[ga->mounted];
        mount_follow(&a->x, &a->z, &a->yaw, &a->speed, p->pos.x, p->pos.z, p->moving, p->yaw, dt);
    }
    // Esconderse: agachado junto a la hierba alta, una roca o una mata (o en sigilo dentro de la
    // hierba alta) no se hace ruido y cuesta mucho verlo (player_visibility).
    ga->hidden = p->covered;
    if ((p->sneaking || p->crouching) && ga->mounted < 0) {
        for (int i = 0; i < props->count; i++) {
            const char *id = props->items[i].item->id;
            bool grass = !strcmp(id, "mapa.vegetacion.hierba_alta");
            bool cover = grass || (p->crouching && (!strncmp(id, "mapa.roca.", 10) || !strncmp(id, "mapa.vegetacion.mata", 20)));
            if (cover && dist2d(p->pos, props->items[i].pos) < (grass ? 1.3f : 1.6f)) {
                ga->hidden = true;
                p->noise = 0.0f;
                break;
            }
        }
    }
    (void)t;
}

// ---------------------------------------------------------------- dia nuevo
void ga_new_day(GameActions *ga, Props *props, const Terrain *t, Troop *troop, MemoryMap *mem, float now, int day, float temp_mean,
                char *log, size_t log_len) {
    // Comida y recoleccion: cada campamento con su gente y su acopio; la escolta (y quien no
    // tiene casa) come de lo del campamento mas cercano al jugador.
    UpkeepReport up = { 0, 0, 0 };
    WaterReport wr = { 0, 0, 0, 0, 0 };
    int work_batches = 0;
    int near_camp = ga_marching(ga); // en marcha, la escolta y la columna comen de lo que va cargado
    if (near_camp < 0) near_camp = camp_nearest(ga->camps, CAMPS_MAX, ga->player_pos.x, ga->player_pos.z, NULL);
    static Troop sub; // grande: fuera de la pila
    for (int k = 0; k < CAMPS_MAX; k++) {
        if (!ga->camps[k].used) continue;
        int idx[TROOP_MAX];
        sub = *troop;
        sub.count = 0;
        for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
            const Member *m = &troop->members[i];
            int home = ga->npcs[i].escort || m->camp < 0 || !ga->camps[m->camp].used ? near_camp : m->camp;
            if (home != k) continue;
            idx[sub.count] = i;
            sub.members[sub.count++] = *m;
        }
        if (!sub.count) continue;
        UpkeepReport r = economy_daily_upkeep(&ga->camps[k].stock, &sub);
        // Los oficios: cada uno, una tanda con lo que haya (src/sim/economy.h). Va a los informes del campamento.
        WorkReport wk = economy_daily_work(&ga->camps[k].stock, &sub);
        if (wk.batches) {
            char rep[240];
            int rl = snprintf(rep, sizeof(rep), "%s", T("Lo que hicieron los oficios:"));
            for (int j = 0; j < wk.n && rl < (int)sizeof(rep); j++)
                rl += snprintf(rep + rl, sizeof(rep) - (size_t)rl, "%s %s %d", j ? "," : "", item_name(ga, wk.made[j].id), wk.made[j].count);
            if (rl < (int)sizeof(rep)) snprintf(rep + rl, sizeof(rep) - (size_t)rl, ".");
            cg_news(ga, k, rep);
            work_batches += wk.batches;
        }
        // El agua: del acopio, o del rio cercano (hervida si hay leña; cruda, con los espiritus).
        CampSite *cs = &ga->camps[k];
        float wx = cs->migrating ? ga->player_pos.x : cs->x, wz = cs->migrating ? ga->player_pos.z : cs->z; // en marcha: donde va la columna
        WaterReport w = water_daily(&cs->stock, &sub, wg_water_near(t, wx, wz), water_spirit_chance(temp_mean, false), &ga->rng);
        for (int j = 0; j < sub.count; j++) { // el hambre, la sed y la fiebre bajan el animo (y la vida)
            troop->members[idx[j]].morale = sub.members[j].morale;
            troop->members[idx[j]].health.hp = sub.members[j].health.hp;
        }
        up.eaten += r.eaten, up.hungry += r.hungry, up.gathered += r.gathered;
        wr.safe += w.safe, wr.boiled += w.boiled, wr.raw += w.raw, wr.sick += w.sick, wr.dry += w.dry;
        // Los pastos de la estacion (src/sim/camps.h): pobres, el ganado del campamento pasa hambre;
        // buenos, los pastores juntan mas forraje. Al cambiar la estacion, el guardian avisa.
        if (!cs->migrating && t && t->world) {
            Season season = clock_season(day);
            float q = pasture_quality(world_region(t->world, cs->x, cs->z), season), hunger = pasture_hunger(q);
            int herders = 0;
            for (int j = 0; j < sub.count; j++) herders += sub.members[j].role == ROLE_HERDER && sub.members[j].status == STATUS_ACTIVE;
            if (pasture_forage(q) * herders > 0) stock_add(&cs->stock, "utileria.consumible.forraje", pasture_forage(q) * herders);
            for (int i = 0; hunger > 0.0f && i < ga->animal_count; i++) {
                Animal *an = &ga->animals[i];
                if (an->used && animal_domestic(an) && !species_eats_meat(an->species) &&
                    dist2d((Vector3){ an->x, 0.0f, an->z }, (Vector3){ cs->x, 0.0f, cs->z }) < CAMP_RADIUS_M + 15.0f)
                    an->hunger += hunger;
            }
            if (day > 1 && clock_season(day - 1) != season)
                cg_news(ga, k, TextFormat(hunger > 0.0f ? T("Cambia la estación (%s): aquí el pasto no alcanza y el ganado pasará hambre. Conviene migrar.")
                                          : pasture_forage(q) > 0 ? T("Cambia la estación (%s): aquí hay buen pasto; los pastores juntan más forraje.")
                                                                  : T("Cambia la estación (%s): el pasto de aquí alcanza."),
                                          T(season_name(season))));
        }
    }
    // El secado: lo colgado en el acopio de cada campamento avanza un dia (el arco encolado).
    for (int k = 0; k < CAMPS_MAX; k++) {
        if (!ga->camps[k].used) continue;
        Stockpile *st = &ga->camps[k].stock;
        int before = stock_count(st, "utileria.material.arco_seco");
        if (stock_dry_day(st) <= 0) continue;
        int dry = stock_count(st, "utileria.material.arco_seco") - before;
        if (dry > 0) cg_news(ga, k, TextFormat(T("Ya se secó el arco encolado (%d): termínalo con cola de hueso y tendón (Tab, Fabricar)."), dry));
    }
    // Efectos de lo construido en el campamento.
    const char *ids[PROPS_MAX + 8];
    int n = 0;
    // Las yurtas del campamento inicial (si no migro: entonces son objetos en su sitio nuevo). En marcha, nada.
    for (int i = 0; i < CAMP_YURTS && !ga->camps[0].moved; i++) ids[n++] = "estructura.vivienda.yurta_comun";
    bool marching = ga->camps[0].used && ga->camps[0].migrating;
    Vector3 c0 = ga->camps[0].used ? (Vector3){ ga->camps[0].x, 0.0f, ga->camps[0].z } : (Vector3){ 0, 0, 0 };
    for (int i = 0; i < props->count && !marching; i++)
        if (dist2d(props->items[i].pos, c0) < CAMP_RADIUS) ids[n++] = props->items[i].item->id;
    CampEffects fx = camp_effects(ids, n);
    troop_adjust_morale(troop, fx.morale_per_day);
    troop->rebellion_scale = fx.rebellion_scale;
    if (fx.reveal_radius > 0.0f) // la torre deja ver los alrededores
        for (int i = 0; i < props->count; i++)
            if (!strcmp(props->items[i].item->id, "estructura.campamento.atalaya"))
                memmap_reveal(mem, props->items[i].pos.x, props->items[i].pos.z, fx.reveal_radius, 30.0f, now);
    // Trabajos de los NPCs: una fogata si no hay ninguna, una tienda si faltan techos.
    int active = troop_count_with_status(troop, STATUS_ACTIVE);
    float a = (float)day * 1.7f;
    if (!marching && count_props(props, "estructura.campamento.fogata") == 0) // alrededor del campamento inicial (donde este)
        npc_assign_job(ga, troop, t, ACTION_PLACE_FIRE, (Vector3){ c0.x + cosf(a) * 12.0f, 0, c0.z + sinf(a) * 12.0f });
    if (!marching && fx.shelters < active)
        npc_assign_job(ga, troop, t, ACTION_PLACE_TENT, (Vector3){ c0.x + cosf(a + 1.0f) * 16.0f, 0, c0.z + sinf(a + 1.0f) * 16.0f });
    // Carisma de los amuletos: la tribu confia mas en quien los lleva.
    float charisma = ig_stat(ga, STAT_CHARISMA);
    if (charisma > 0.0f) troop_adjust_morale(troop, charisma * 10.0f);
    snprintf(log, log_len, T("Día %d: comieron %d%s, recolectaron %d. Ánimo del campamento %+.0f."), day, up.eaten,
             up.hungry ? TextFormat(T(" (%d sin ración)"), up.hungry) : "", up.gathered, fx.morale_per_day);
    size_t used = strlen(log);
    if (work_batches && !wr.sick && !wr.dry && used < log_len)
        snprintf(log + used, log_len - used, T(" Los oficios: %d tandas."), work_batches), used = strlen(log);
    if (wr.sick || wr.dry) // el agua: solo si algo salio mal
        snprintf(log + used, log_len - used, " %s",
                 wr.dry ? TextFormat(T("%d pasaron sed: no hay agua cerca ni en el acopio."), wr.dry)
                        : TextFormat(T("%d bebieron agua cruda y les cayeron los espíritus malditos (hace falta leña para hervirla)."), wr.sick));
}

// ---------------------------------------------------------------- dibujo
static AnimTrack g_troop_track[TROOP_MAX]; // el clip de cada uno de la tropa y desde cuando (props_draw_item_track)

static Color role_color(Role r) {
    switch (r) {
    case ROLE_HUNTER: return (Color){ 110, 140, 70, 255 };
    case ROLE_COOK: return (Color){ 200, 150, 80, 255 };
    case ROLE_SMITH: return (Color){ 90, 90, 100, 255 };
    case ROLE_HEALER: return (Color){ 230, 230, 220, 255 };
    case ROLE_SCOUT: return (Color){ 70, 110, 150, 255 };
    case ROLE_LIEUTENANT: return (Color){ 160, 50, 40, 255 };
    case ROLE_BUILDER: return (Color){ 150, 110, 60, 255 };
    default: return (Color){ 140, 120, 100, 255 };
    }
}

void ga_draw_world(GameActions *ga, Props *props, const Terrain *t, const Troop *troop, const Player *p, float time, bool night) {
    props_draw(props);
    for (int i = 0; i < props->count; i++) { // fogatas y hogueras: piedras, leños, llamas y humo
        const Prop *pr = &props->items[i];
        float scale;
        if (!props_is_fire(pr->item, &scale)) continue;
        uint32_t seed = (uint32_t)(int)(pr->pos.x * 13.0f + pr->pos.z * 7.0f);
        if (!props_has_model(props, pr->item))
            hearth_draw_base(pr->pos, scale, seed, !ga->fires_out);
        else if (!ga->fires_out) // su modelo (props_draw) trae las piedras y los leños: la llama y el humo, de hearth.c
            hearth_add_flame(pr->pos, scale, seed);
    }
    for (int i = 0; i < ga->project_count; i++) {
        const BuildProject *bp = &ga->projects[i];
        const InvItem *it = inventory_find(ga->inv, build_def(bp->def)->produces);
        if (it) props_draw_item(props, it, ground_at(t, bp->x, bp->z), bp->yaw, bp->progress);
    }

    // Integrantes de la tribu: capsulas del color de su funcion; los grandes guerreros, a su talla.
    for (int i = 0; i < troop->count && i < TROOP_MAX; i++) {
        const Member *m = &troop->members[i];
        const Npc *n = &ga->npcs[i];
        if (m->status != STATUS_ACTIVE || n->member_id != m->id) continue;
        if (ga_away(ga, m) && n->leave_t >= 14.0f) continue; // ya se perdio en el horizonte
        if (m->journey > 0 && ga->journeys[m->journey - 1].mode == TRAVEL_MOUNTED) continue; // parte a caballo: trv_draw_world
        if (n->sheltered || dist2d(n->pos, p->pos) > 150.0f) continue; // escondido en una yurta, o lejos (no se ve)
        float s = m->champion >= 0 ? troop->champions[m->champion].stats.size : 1.0f;
        bool working = n->project >= 0 && n->project < ga->project_count &&
                       dist2d(n->pos, (Vector3){ ga->projects[n->project].x, 0, ga->projects[n->project].z }) < AT_SITE;
        float bob = working || (n->job >= 0 && n->job_timer > 0.0f) ? fabsf(sinf(time * 6.0f + (float)i)) * 0.15f : 0.0f;
        const InvItem *body = inventory_find(ga->inv, s >= 1.2f ? "personaje.base.cuerpo_gigante" : "personaje.base.cuerpo_comun");
        const InvItem *mujer = s < 1.2f && troop_name_is_woman(m->name) ? inventory_find(ga->inv, "personaje.base.cuerpo_mujer") : NULL;
        if (mujer && props_has_model(props, mujer)) body = mujer; // las mujeres de la tribu, con su cuerpo
        // La gente (src/sim/gente.h): cada uno, la persona que le toca por su id, su oficio y su sexo, con sus colores;
        // la tribu es de la estepa. El legendario que se sumo, la suya (ga_member_person). Los grandes guerreros, el gigante.
        unsigned capas[GENTE_CAPAS];
        bool tinte = false;
        const InvItem *person = s < 1.2f ? ga_member_person(props, ga->inv, troop, m, capas, &tinte) : NULL;
        if (person) body = person;
        if (body && props_has_model(props, body)) { // modelo importado: con su animacion (assets/animaciones.tsv)
            HumanoidState hs = { .moving = n->moving, .grounded = true, .doing = -1, .building = -1 };
            hs.down = m->health.down;
            hs.hit = n->hurt_anim > 0.0f;
            hs.attacking = n->fight_anim > 0.0f ? 1 + n->combo % 3 : 0;
            hs.move = n->move_anim > 0.0f ? n->move : 0;
            hs.knocked = n->knock > 0.0f;
            hs.limping = health_speed_scale(&m->health) < 0.85f;
            if (working) hs.building = ga->projects[n->project].def;
            if (n->job >= 0 && !n->moving) hs.doing = n->job;
            // Sus armas (v0.23.0, squad_arms): peleando, la guardia de su arma (con escudo, la del escudo; la de asta, a dos
            // manos; la lanza, de punta); en paz, quieto como cualquiera.
            SquadArms arms = squad_arms(m->role, m->champion >= 0, m->id);
            const char *weapon = n->disarmed ? NULL : arms.weapon;
            if (n->fighting && !m->health.down) {
                const InvItem *wi = weapon ? inventory_find(ga->inv, weapon) : NULL;
                hs.grip = arms.shield ? GRIP_WEAPON_SHIELD : wi && wi->hands == INV_HANDS_TWO ? GRIP_TWO_HANDED : weapon ? GRIP_ONE_HANDED : GRIP_EMPTY;
                hs.spear = weapon && weapon_stats(weapon).spear && hs.grip != GRIP_TWO_HANDED;
            }
            Color light = props_get_tint(), role = role_color(m->role); // el maniqui, con el color de su oficio
            if (!person)
                props_set_tint(ColorTint(light, (Color){ (unsigned char)(96 + role.r * 5 / 8), (unsigned char)(96 + role.g * 5 / 8),
                                                         (unsigned char)(96 + role.b * 5 / 8), 255 }));
            const char *clip = anim_humanoid(&hs);
            props_set_colors(person && tinte ? capas : NULL);
            props_draw_item_track(props, body, n->pos, n->yaw - PI / 2.0f, clip, time + (float)i,
                                  anim_is_stroke(clip) ? (hs.move > 1 ? n->move_anim : n->fight_anim) : 0.0f, &g_troop_track[i]);
            props_set_colors(NULL);
            props_set_tint(light);
            // Nada puesto encima: la gente lleva la ropa de su malla, y el maniqui, el color de su oficio. Su armadura
            // cuenta en la pelea, pero el equipo por partes es solo del jugador. Sus armas, si (v0.23.0): en la mano al
            // pelear, guardadas en paz; el desarmado, sin la suya (quedo en el suelo). Abatido, las solto.
            if (!m->health.down)
                ga_draw_npc_gear(props, ga->inv, body, n->pos, n->yaw - PI / 2.0f, &g_troop_track[i], time + (float)i, weapon,
                                 arms.shield, n->fighting, 1.0f, light);
            continue;
        }
        // Sin modelo: cuerpo articulado (src/sim/body.h), del color de su funcion y con su armadura.
        Vector3 base = { n->pos.x, n->pos.y + bob, n->pos.z };
        bool kicking = n->move_anim > 0.0f && (n->move == MOVE_KICK + 1 || n->move == MOVE_RUN_KICK + 1);
        BodyPoseParams bp = { .walk_phase = time * 9.0f + (float)i, .walk = n->moving ? 1.0f : 0.0f,
                              .attack = kicking ? 0.0f : n->fight_anim / 0.4f, .down = m->health.down || n->knock > 0.0f,
                              .scale = s, .kick = kicking ? n->move_anim / 0.45f : 0.0f,
                              .grab = n->move_anim > 0.0f && n->move == MOVE_GRAPPLE + 1 ? n->move_anim / 0.45f : 0.0f };
        if (working || (n->job >= 0 && n->job_timer > 0.0f)) bp.attack = 0.5f + 0.5f * sinf(time * 6.0f + (float)i);
        BodyPose pose;
        body_pose(&pose, &bp);
        BodyColors bc = { { 200, 160, 120, 255 }, role_color(m->role), { 84, 64, 46, 255 } };
        if (n->hurt_anim > 0.0f) bc.cloth = (Color){ 236, 226, 214, 255 };
        body_draw(&pose, base, n->yaw, bc, NULL); // sin armadura encima, como con modelo
        body_draw_outfit(&pose, base, n->yaw, &m->outfit);
        if (m->health.down) continue;
        if (m->champion >= 0) DrawSphere((Vector3){ base.x, base.y + 1.85f * s, base.z }, 0.08f, UI_GOLD);
    }
    // De noche, los guardias hacen la ronda con antorcha (su luz la da ga_lights).
    for (int i = 0; i < troop->count && i < TROOP_MAX && night; i++) {
        const Npc *n = &ga->npcs[i];
        if (!n->guarding || troop->members[i].status != STATUS_ACTIVE || dist2d(n->pos, p->pos) > 150.0f) continue;
        Vector3 hand = { n->pos.x + cosf(n->yaw) * 0.3f, n->pos.y + 1.05f, n->pos.z - sinf(n->yaw) * 0.3f };
        DrawCylinderEx(hand, (Vector3){ hand.x, hand.y + 0.55f, hand.z }, 0.025f, 0.03f, 5, (Color){ 96, 70, 44, 255 });
        hearth_draw_flame((Vector3){ hand.x, hand.y + 0.54f, hand.z }, 0.38f, time, 0.0f, 0.0f, 0x900u + (uint32_t)i);
    }

    ga_draw_held(ga, props, p, time, WHITE);
}

// ¿El jugador va con el cuerpo articulado (sin modelo del protagonista)? Entonces lo que lleva en las manos lo
// dibuja ga_draw_held_body, sobre la pose.
// La escena de la entrada a la cueva (src/game/cave_game.c) le pide al cuerpo un clip fijo (desenfundar, encender,
// acechar) aunque las manos y el paso digan otra cosa; NULL: el de siempre (anim_humanoid).
static const char *g_forced_clip;

void ga_set_forced_clip(const char *clip) { g_forced_clip = clip; }

static bool body_drawn(const GameActions *ga, Props *props) {
    const InvItem *body = inventory_find(ga->inv, "personaje.narrativo.protagonista");
    return !body || !props_has_model(props, body);
}

static void draw_held_model(const GameActions *ga, Props *props, const Player *p, float time, Color light);

// La llama de la antorcha que se lleva: si tira el aire (la grieta de un escondite, D10), se inclina hacia alla y le sale
// una lengua.
static float g_draft_x, g_draft_z;
void ga_set_flame_draft(float dx, float dz) { g_draft_x = dx, g_draft_z = dz; }

static void torch_flame(Vector3 tip, float time) {
    hearth_draw_flame((Vector3){ tip.x, tip.y - 0.03f, tip.z }, 0.4f, time, g_draft_x * 0.75f, g_draft_z * 0.75f, 0x701u);
}

void ga_draw_held(const GameActions *ga, Props *props, const Player *p, float time, Color light) {
    // Lo que el jugador tiene en las manos: con el modelo del protagonista, en sus manos (draw_held_model).
    if (!body_drawn(ga, props)) draw_held_model(ga, props, p, time, light);
    rlPushMatrix();
    rlTranslatef(p->pos.x, p->pos.y + p->draw_lift, p->pos.z);
    rlRotatef(p->yaw * RAD2DEG, 0, 1, 0);
    const Hands *h = &ga->hands; // lo que se carga en brazos (un fardo, un cuerpo), adelante del pecho
    if (h->carried[0]) {
        const InvItem *c = inventory_find(ga->inv, h->carried);
        if (c) {
            Vector3 size = { fmaxf(c->l, 0.1f), fmaxf(c->h, 0.1f), fmaxf(c->w, 0.1f) };
            DrawCubeV((Vector3){ 0, 1.15f, 0.45f }, size, ColorTint((Color){ 190, 150, 100, 255 }, light));
            DrawCubeWiresV((Vector3){ 0, 1.15f, 0.45f }, size, ColorTint((Color){ 80, 60, 40, 255 }, light));
        }
    }
    rlPopMatrix();
    // La cuerda de la trepa mientras se escala.
    if (ga->climbing) DrawLine3D(ga->climb_top, (Vector3){ p->pos.x, p->pos.y + 1.2f, p->pos.z }, (Color){ 140, 110, 70, 255 });
}

// La base de un objeto: su +X a lo largo de x, su +Y a lo largo de y (x se endereza contra y) y su origen en at.
static Matrix held_frame(Vector3 at, Vector3 x, Vector3 y) {
    y = Vector3Normalize(y);
    x = Vector3Subtract(x, Vector3Scale(y, Vector3DotProduct(x, y)));
    if (Vector3Length(x) < 1e-3f) x = Vector3Perpendicular(y);
    x = Vector3Normalize(x);
    Vector3 z = Vector3CrossProduct(x, y);
    return (Matrix){ x.x, y.x, z.x, at.x, x.y, y.y, z.y, at.y, x.z, y.z, z.z, at.z, 0, 0, 0, 1 };
}

// Un objeto con esa base: su modelo (las armas: la empuñadura en el origen, la hoja hacia +Y y el filo hacia +Z;
// los escudos miran a +X) o, sin modelo, una vara de su largo (el escudo, una tabla de sus medidas).
static void held_item(Props *props, const InvItem *it, Matrix m, Color light) {
    if (!it || props_draw_item_matrix(props, it, m)) return;
    bool shield = it->hands == INV_HANDS_SHIELD;
    float len = fmaxf(fmaxf(it->h, it->l), 0.2f);
    Vector3 size = shield ? (Vector3){ 0.06f, fmaxf(it->h, 0.3f) * 0.9f, fmaxf(it->l, 0.3f) * 0.85f } : (Vector3){ 0.035f, len, 0.035f };
    Vector3 c = shield ? (Vector3){ 0.03f, 0, 0 } : (Vector3){ 0, len * 0.5f, 0 };
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(m));
    DrawCubeV(c, size, ColorTint(shield ? (Color){ 150, 112, 70, 255 } : (Color){ 150, 150, 155, 255 }, light));
    DrawCubeWiresV(c, size, ColorTint((Color){ 60, 55, 50, 255 }, light));
    rlPopMatrix();
}

// El equipo en los anclajes del cuerpo con modelo (src/world/anclajes.inc, del patron: tools/modelos/patron.py).
static bool is_bow(const InvItem *it) { return it && !strncmp(it->id, "arma.distancia.arco", 19); }

// Guardado: el escudo a la espalda; lo largo (mas de 1,3 m) y el arco, cruzados a la espalda; lo de la derecha,
// enfundado al costado izquierdo (el sable del patron); lo de la izquierda (la daga, la antorcha), al derecho.
static GearSocket stowed_socket(const InvItem *it, bool left_hand) {
    if (it->hands == INV_HANDS_SHIELD) return GEAR_BACK_SHIELD;
    if (fmaxf(it->h, it->l) > 1.3f || is_bow(it)) return GEAR_BACK_LONG;
    return left_hand ? GEAR_HIP_RIGHT : GEAR_HIP_LEFT;
}

// Empunado: el escudo embrazado en el antebrazo izquierdo; el arco, en la izquierda (la derecha tira de la cuerda); lo
// demas, en su mano.
static GearSocket wielded_socket(const InvItem *it, bool left_hand) {
    if (it->hands == INV_HANDS_SHIELD) return GEAR_FOREARM_LEFT;
    if (is_bow(it)) return GEAR_HAND_LEFT;
    return left_hand ? GEAR_HAND_LEFT : GEAR_HAND_RIGHT;
}

void ga_draw_gear(Props *props, const Inventory *inv, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track,
                  float time, const Armor *armor, const InvItem *right, bool right_out, const InvItem *left, bool left_out,
                  Color light) {
    bool piezas = body && !strcmp(body->id, muda_id(MUDA_BASE)); // el protagonista: lo de una muda ya esta en su cuerpo
    for (int s = 0; armor && s < SLOT_COUNT; s++) { // la armadura: el casco, rigido en la cabeza; lo demas, con su piel
        if (!armor->slot[s].id[0]) continue;
        const InvItem *it = inventory_find(inv, armor->slot[s].id);
        if (!it || (piezas && muda_de_prenda(it->id, NULL))) continue;
        if (s == SLOT_HELMET) props_draw_socket(props, it, body, pos, yaw, track, time, GEAR_HEAD);
        else props_draw_worn(props, it, body, pos, yaw, track, time);
    }
    const InvItem *hand[2] = { right, left };
    bool out[2] = { right_out, left_out };
    for (int k = 0; k < 2; k++) {
        if (!hand[k]) continue;
        GearSocket s = out[k] ? wielded_socket(hand[k], k == 1) : stowed_socket(hand[k], k == 1);
        held_item(props, hand[k], props_socket_matrix(props, body, pos, yaw, track, time, s), light);
    }
    if (is_bow(right) || is_bow(left)) { // con el arco, la aljaba (el gorytos del patron)
        const InvItem *q = inventory_find(inv, "utileria.objeto.aljaba");
        if (q) props_draw_socket(props, q, body, pos, yaw, track, time, GEAR_BACK_QUIVER);
    }
}

const char *ga_gear_shown(Props *props, const Inventory *inv, const char *id) {
    const InvItem *it = id ? inventory_find(inv, id) : NULL;
    if (!it || props_has_model(props, it)) return id;
    const char *sub = inv_stand_in(id);
    const InvItem *st = sub ? inventory_find(inv, sub) : NULL;
    return st && props_has_model(props, st) ? sub : id;
}

void ga_draw_npc_gear(Props *props, const Inventory *inv, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track,
                      float time, const char *weapon, const char *shield, bool out, float scale, Color light) {
    const char *ids[2] = { weapon, shield };
    for (int k = 0; k < 2; k++) {
        const InvItem *it = ids[k] ? inventory_find(inv, ga_gear_shown(props, inv, ids[k])) : NULL;
        if (!it) continue;
        if (!out && !props_has_model(props, it)) continue; // guardado, solo lo que tiene modelo (nada de cajas a la espalda)
        GearSocket s = out ? wielded_socket(it, false) : stowed_socket(it, false);
        Matrix m = props_socket_matrix(props, body, pos, yaw, track, time, s);
        if (k == 0 && out && fabsf(scale - 1.0f) > 1e-3f) m = MatrixMultiply(MatrixScale(scale, scale, scale), m); // desde el agarre
        held_item(props, it, m, light);
    }
}

void ga_draw_wielded(Props *props, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track, float time,
                     const InvItem *right, const InvItem *left, Color light) {
    const InvItem *hand[2] = { right, left };
    for (int k = 0; k < 2; k++)
        if (hand[k])
            held_item(props, hand[k], props_socket_matrix(props, body, pos, yaw, track, time, wielded_socket(hand[k], k == 1)),
                      light);
}

static const Armor *g_player_armor;
void ga_set_player_armor(const Armor *armor) { g_player_armor = armor; }

// Las personas, por numero, buscadas una sola vez: el id del inventario y si tienen modelo (0 sin mirar, 1 si, -1 no).
static const InvItem *g_gente_item[GENTE_MALLAS + 1];
static signed char g_gente_hay[GENTE_MALLAS + 1];

static const InvItem *gente_item(Props *props, const Inventory *inv, int n) {
    if (n < 1 || n > GENTE_MALLAS) return NULL;
    if (!g_gente_hay[n]) {
        char id[32];
        snprintf(id, sizeof id, "personaje.gente.p%02d", n);
        g_gente_item[n] = inventory_find(inv, id);
        g_gente_hay[n] = g_gente_item[n] && props_has_model(props, g_gente_item[n]) ? 1 : -1;
    }
    return g_gente_hay[n] > 0 ? g_gente_item[n] : NULL;
}

const InvItem *ga_person_numero(Props *props, const Inventory *inv, int numero) { return gente_item(props, inv, numero); }

static const InvItem *person_for(Props *props, const Inventory *inv, uint32_t id, GenteRol rol, Region region, bool mujer,
                                 bool nino, unsigned capas[GENTE_CAPAS], bool *tinte) {
    *tinte = false;
    // Las 67 estan armadas (tools/modelos/personajes.py); si a la que le toca le falta el modelo (un archivo que no
    // esta), otra eleccion del reparto con otra tirada.
    for (uint32_t k = 0; k < 8; k++) {
        const InvItem *it = gente_item(props, inv, gente_cuerpo(id + k * 0x9e3779b9u, rol, region, mujer, nino).numero);
        if (!it) continue;
        *tinte = gente_colores(id, rol, region, capas);
        return it;
    }
    return NULL;
}

const InvItem *ga_person(Props *props, const Inventory *inv, uint32_t id, GenteRol rol, Region region, bool mujer,
                         unsigned capas[GENTE_CAPAS], bool *tinte) {
    return person_for(props, inv, id, rol, region, mujer, false, capas, tinte);
}

const InvItem *ga_child(Props *props, const Inventory *inv, uint32_t id, GenteRol rol, Region region, bool mujer,
                        unsigned capas[GENTE_CAPAS], bool *tinte) {
    return person_for(props, inv, id, rol, region, mujer, true, capas, tinte);
}

const InvItem *ga_member_person(Props *props, const Inventory *inv, const Troop *troop, const Member *m, unsigned capas[GENTE_CAPAS],
                                bool *tinte) {
    int persona = m->champion >= 0 && m->champion < TROOP_MAX ? troop->champions[m->champion].persona : 0;
    const InvItem *it = persona > 0 ? ga_person_numero(props, inv, persona) : NULL;
    if (it) {
        *tinte = false; // los colores de su imagen: es unico
        return it;
    }
    return ga_person(props, inv, (uint32_t)m->id, gente_rol_oficio(m->role), REGION_STEPPE, troop_name_is_woman(m->name), capas, tinte);
}

bool ga_draw_rider(Props *props, const Inventory *inv, uint32_t id, GenteRol rol, Region region, bool mujer, Vector3 seat,
                   float yaw, const char *clip, float time, AnimTrack *track) {
    unsigned capas[GENTE_CAPAS];
    bool tinte = false;
    const InvItem *it = ga_person(props, inv, id, rol, region, mujer, capas, &tinte);
    return ga_draw_rider_as(props, inv, it, tinte ? capas : NULL, seat, yaw, clip, time, track);
}

bool ga_draw_rider_as(Props *props, const Inventory *inv, const InvItem *it, const unsigned *capas, Vector3 seat, float yaw,
                      const char *clip, float time, AnimTrack *track) {
    if (!it) it = inventory_find(inv, "personaje.base.cuerpo_comun");
    if (!it || !props_has_model(props, it)) return false;
    // La pelvis en el asiento (como el jinete enemigo en src/game/combat_game.c): donde queda con este clip, fundido.
    float my = yaw - PI / 2.0f;
    AnimTrack now = anim_track_next(track, clip, time);
    Vector3 pelvis, at = seat;
    if (props_bone_point(props, it, (Vector3){ 0.0f, 0.0f, 0.0f }, my, &now, time, "pelvis", &pelvis)) at = Vector3Subtract(seat, pelvis);
    props_set_colors(capas);
    props_draw_item_track(props, it, at, my, clip, time, 0.0f, track);
    props_set_colors(NULL);
    return true;
}

// El cuerpo con su track (props_draw_item_track). El protagonista, por piezas (src/sim/mudas.h, mp): de la base, las
// que van con lo puesto; de las otras mudas, las suyas, con la misma pose (props_draw_worn). Los demas cuerpos, enteros.
static void draw_body(Props *props, const Inventory *inv, const InvItem *body, const MudasPuestas *mp, Vector3 pos, float yaw,
                      const char *clip, float time, float fit, AnimTrack *track) {
    bool piezas = mp && !strcmp(body->id, muda_id(MUDA_BASE));
    if (piezas) props_set_mesh_mask(mudas_mallas(mp, MUDA_BASE));
    props_draw_item_track(props, body, pos, yaw, clip, time, fit, track);
    props_set_mesh_mask(~0u);
    for (int m = MUDA_BASE + 1; piezas && m < MUDA_COUNT; m++) {
        unsigned mallas = mudas_mallas(mp, (Muda)m);
        const InvItem *it = mallas && inv ? inventory_find(inv, muda_id((Muda)m)) : NULL;
        if (!it) continue;
        props_set_mesh_mask(mallas);
        props_draw_worn(props, it, body, pos, yaw, track, time);
        props_set_mesh_mask(~0u);
    }
}

void ga_draw_patron_demo(Props *props, const Inventory *inv, const char *body_id, Vector3 pos, float time) {
    const InvItem *body = inventory_find(inv, body_id);
    if (!body || !props_has_model(props, body)) return;
    static Armor armor;
    static AnimTrack tracks[2];
    if (strcmp(body->category, "personaje") != 0) { // un animal: delante del de la galeria, con la luz del shader y su clip
        props_draw_item_track(props, body, (Vector3){ pos.x + fmaxf(body->l, 0.3f) + 0.6f, pos.y, pos.z }, 0.0f, "idle", time,
                              0.0f, &tracks[0]);
        return;
    }
    if (!armor.slot[SLOT_HELMET].id[0]) {
        armor_equip(&armor, "armadura.casco.oro_padre");
        armor_equip(&armor, "armadura.torso.laminar_cuero");
        armor_equip(&armor, "armadura.botas.laminar_cuero");
    }
    const InvItem *sable = inventory_find(inv, "arma.corta.sable"), *escudo = inventory_find(inv, "escudo.mano.cuero");
    const InvItem *arco = inventory_find(inv, "arma.distancia.arco_simple"), *daga = inventory_find(inv, "arma.corta.daga");
    bool npc = strncmp(body->id, "personaje.gente.", 16) == 0; // una persona de la gente: nada puesto ni guardado encima
    MudasPuestas mp = mudas_puestas(&armor, NULL); // el protagonista, con las piezas de lo puesto
    for (int k = 0; k < 2; k++) { // a la izquierda de la camara, guardado; a la derecha, empunado
        bool out = k == 1;
        Vector3 p = { pos.x, pos.y, pos.z + (out ? 0.95f : -0.95f) };
        draw_body(props, inv, body, &mp, p, 0.0f, out ? "empunar_escudo" : "idle", time, 0.0f, &tracks[k]);
        if (npc) {
            ga_draw_wielded(props, body, p, 0.0f, &tracks[k], time, out ? sable : NULL, out ? escudo : NULL, WHITE);
            continue;
        }
        ga_draw_gear(props, inv, body, p, 0.0f, &tracks[k], time, &armor, sable, out, escudo, out, WHITE);
        props_draw_socket(props, arco, body, p, 0.0f, &tracks[k], time, GEAR_BACK_LONG); // el arco, la aljaba y la daga
        props_draw_socket(props, inventory_find(inv, "utileria.objeto.aljaba"), body, p, 0.0f, &tracks[k], time, GEAR_BACK_QUIVER);
        props_draw_socket(props, daga, body, p, 0.0f, &tracks[k], time, GEAR_HIP_RIGHT);
    }
}

static AnimTrack helmet_demo_track; // el clip del maniqui de ga_draw_helmet_demo (ga_helmet_demo_matrix lo sigue)

void ga_draw_helmet_demo(Props *props, const InvItem *body, const InvItem *helmet, Vector3 pos, float time) {
    if (!body || !helmet) return;
    MudasPuestas mp = mudas_puestas(NULL, NULL);
    mp.mono = false; // el protagonista, sin el moño bajo el casco rigido
    draw_body(props, NULL, body, &mp, pos, 0.0f, "idle", time, 0.0f, &helmet_demo_track);
    props_draw_socket(props, helmet, body, pos, 0.0f, &helmet_demo_track, time, GEAR_HEAD);
}

Matrix ga_helmet_demo_matrix(Props *props, const InvItem *body, Vector3 pos, float time) {
    return props_socket_matrix(props, body, pos, 0.0f, &helmet_demo_track, time, GEAR_HEAD);
}

// Un punto y una direccion del cuerpo (espacio local: +X a su izquierda, +Y arriba, +Z adelante) en el mundo.
static Vector3 body_point(V3 l, Vector3 pos, float yaw) {
    V3 w = body_to_world(l, (V3){ pos.x, pos.y, pos.z }, yaw);
    return (Vector3){ w.x, w.y, w.z };
}
static Vector3 body_dir(V3 l, float yaw) {
    float c = cosf(yaw), s = sinf(yaw);
    return (Vector3){ l.x * c + l.z * s, l.y, -l.x * s + l.z * c };
}

// En la mano del antebrazo seg: la empuñadura en la mano y la hoja hacia adelante y abajo del antebrazo,
// como se lleva un arma en reposo; al golpear, el antebrazo la lleva. Devuelve la punta (la llama de la antorcha).
// En la mano, del codo a la muneca: la hoja, adelante y un poco hacia arriba del antebrazo. Devuelve la punta.
static Vector3 held_between(Props *props, const InvItem *it, Vector3 elbow, Vector3 hand, float yaw, Color light) {
    Vector3 d = Vector3Normalize(Vector3Subtract(hand, elbow)), fwd = body_dir((V3){ 0, 0, 1 }, yaw);
    Vector3 ahead = Vector3Subtract(fwd, Vector3Scale(d, Vector3DotProduct(fwd, d))); // lo de adelante, perpendicular al antebrazo
    Vector3 blade = Vector3Length(ahead) > 1e-3f ? Vector3Normalize(Vector3Add(Vector3Scale(d, 0.55f), Vector3Normalize(ahead))) : d;
    Vector3 side = Vector3CrossProduct(blade, fwd); // el plano de la hoja: el del golpe
    held_item(props, it, held_frame(hand, side, blade), light);
    return Vector3Add(hand, Vector3Scale(blade, fmaxf(it->h, 0.3f)));
}

static Vector3 held_in_hand(Props *props, const InvItem *it, const BodySeg *seg, Vector3 pos, float yaw, Color light) {
    return held_between(props, it, body_point(seg->a, pos, yaw), body_point(seg->b, pos, yaw), yaw, light);
}

// El clip del protagonista y desde cuando (ga_draw_player): para su cuerpo y sus manos. g_player_at: donde se dibujo
// (montado, con la pelvis en el asiento); g_seat_lift: cuanto lo subio el asiento sobre el jugador (-1: a pie o sin).
static AnimTrack g_player_track;
static float g_player_time, g_player_yaw; // y girado cuanto (montado, con el caballo)
static Vector3 g_player_at;
static float g_seat_lift = -1.0f;

float ga_seat_lift(void) { return g_seat_lift; }

// Lo que lleva el jugador con el modelo del protagonista: su armadura y lo de sus manos, en los anclajes del patron,
// con la pose de su animacion (ga_draw_gear); con la antorcha encendida, la llama en su punta.
static void draw_held_model(const GameActions *ga, Props *props, const Player *p, float time, Color light) {
    const InvItem *body = inventory_find(ga->inv, "personaje.narrativo.protagonista");
    const Hands *h = &ga->hands;
    // Lo que no tiene modelo todavia (el escudo de mimbre, la guja), con el de su suplente (v0.23.0, ga_gear_shown): no una caja.
    const InvItem *r = h->right.id[0] ? inventory_find(ga->inv, ga_gear_shown(props, ga->inv, h->right.id)) : NULL;
    const InvItem *l = h->left.id[0] ? inventory_find(ga->inv, ga_gear_shown(props, ga->inv, h->left.id)) : NULL;
    bool r_out = hands_out(h, HAND_RIGHT), l_out = hands_out(h, HAND_LEFT);
    Vector3 pos = g_player_at; // donde se dibujo el cuerpo (ga_draw_player): montado, en el asiento
    float my = g_player_yaw;
    (void)p;
    ga_draw_gear(props, ga->inv, body, pos, my, &g_player_track, g_player_time, g_player_armor, r, r_out, l, l_out, light);
    if (l && l_out && l->hands != INV_HANDS_SHIELD && ga->torch_lit) { // la llama, en la punta de lo que lleva
        Matrix m = props_socket_matrix(props, body, pos, my, &g_player_track, g_player_time, GEAR_HAND_LEFT);
        Vector3 tip = Vector3Transform((Vector3){ 0, fmaxf(l->h, 0.3f) * 0.75f, 0 }, m);
        torch_flame(tip, time);
    }
}

void ga_draw_held_body(const GameActions *ga, Props *props, const BodyPose *b, Vector3 pos, float yaw, float time, Color light) {
    const Hands *h = &ga->hands;
    const InvItem *r = h->right.id[0] ? inventory_find(ga->inv, h->right.id) : NULL;
    const InvItem *l = h->left.id[0] ? inventory_find(ga->inv, h->left.id) : NULL;
    bool r_out = hands_out(h, HAND_RIGHT), l_out = hands_out(h, HAND_LEFT);
    Vector3 up = body_dir((V3){ 0, 1, 0 }, yaw), left = body_dir((V3){ 1, 0, 0 }, yaw), back = body_dir((V3){ 0, 0, -1 }, yaw);
    if (r && r_out) held_in_hand(props, r, &b->seg[PART_FOREARM_R], pos, yaw, light);
    else if (r && h->right.kind == INV_HANDS_TWO) // a la espalda, cruzada
        held_item(props, r, held_frame(body_point((V3){ -0.15f, 0.75f, -0.2f }, pos, yaw), back, body_dir((V3){ 0.45f, 1.0f, 0 }, yaw)), light);
    else if (r) // al cinto, del lado izquierdo: la empuñadura adelante y la hoja hacia atras y abajo
        held_item(props, r, held_frame(body_point((V3){ 0.2f, 0.95f, 0.12f }, pos, yaw), left, body_dir((V3){ 0, -0.55f, -1.0f }, yaw)), light);
    if (l && l_out && l->hands != INV_HANDS_SHIELD) { // la antorcha o un arma corta (el escudo en el brazo: combat_game.c)
        Vector3 tip = held_in_hand(props, l, &b->seg[PART_FOREARM_L], pos, yaw, light);
        if (ga->torch_lit) torch_flame(tip, time);
    } else if (l && !l_out && l->hands == INV_HANDS_SHIELD) // a la espalda, mirando atras
        held_item(props, l, held_frame(body_point((V3){ 0, 1.15f, -0.2f }, pos, yaw), back, up), light);
    else if (l && !l_out) // al cinto, del lado derecho
        held_item(props, l, held_frame(body_point((V3){ -0.2f, 0.95f, 0.1f }, pos, yaw), left, body_dir((V3){ 0, -0.55f, -1.0f }, yaw)), light);
}

int ga_lights(const GameActions *ga, const Props *props, const Troop *troop, const Player *p, bool night, Vector3 *pos, float *radius,
              int max) {
    static const struct { const char *id; float radius, height; } emitters[] = {
        { "estructura.campamento.fogata", 9.0f, 0.4f },      { "estructura.campamento.hoguera", 16.0f, 0.8f },
        { "estructura.campamento.horno_cocina", 4.0f, 0.6f }, { "estructura.campamento.horno_bronce", 7.0f, 1.0f },
        { "estructura.campamento.horno_acero", 8.0f, 1.0f },
    };
    int n = 0;
    for (int i = 0; i < props->count && n < max && !ga->fires_out; i++) { // la lluvia apaga los fuegos
        const Prop *pr = &props->items[i];
        for (size_t e = 0; e < sizeof(emitters) / sizeof(emitters[0]); e++) {
            if (strcmp(pr->item->id, emitters[e].id) != 0) continue;
            pos[n] = (Vector3){ pr->pos.x, pr->pos.y + emitters[e].height, pr->pos.z };
            radius[n++] = emitters[e].radius;
            break;
        }
    }
    if (ga->torch_lit && hands_out(&ga->hands, HAND_LEFT) && n < max) {
        pos[n] = (Vector3){ p->pos.x, p->pos.y + p->draw_lift + 1.6f, p->pos.z };
        radius[n++] = 6.0f;
    }
    // Las antorchas de los guardias de noche (las cercanas: hay pocas luces).
    for (int i = 0; i < troop->count && i < TROOP_MAX && night && n < max; i++) {
        const Npc *g = &ga->npcs[i];
        if (!g->guarding || troop->members[i].status != STATUS_ACTIVE || dist2d(g->pos, p->pos) > 80.0f) continue;
        pos[n] = (Vector3){ g->pos.x, g->pos.y + 1.7f, g->pos.z };
        radius[n++] = 6.0f;
    }
    return n;
}

// El martillo (el clip forjar: al forjar y al picar una veta). Cuando la mano derecha baja al menos 12 cm y vuelve a
// subir, dio el golpe: las chispas del yunque (o las esquirlas de la veta) y su sonido, donde dio la cabeza del martillo,
// un poco delante de la mano. Asi van con el clip, sea cual sea su ritmo.
static struct {
    bool valid, falling;
    float y, top; // la altura de la mano en el cuadro anterior y la mas alta desde el ultimo golpe
    Vector3 low;  // donde estaba al bajar
} g_hammer;

static void hammer_watch(GameActions *ga, Props *props, const InvItem *body, const Player *p, Vector3 pos, float my,
                         const char *clip, float time) {
    Vector3 hand;
    if (strcmp(clip, "forjar") != 0 || !props_bone_point(props, body, pos, my, &g_player_track, time, "hand_r", &hand)) {
        g_hammer.valid = false;
        return;
    }
    if (!g_hammer.valid) {
        g_hammer.valid = true, g_hammer.falling = false, g_hammer.y = g_hammer.top = hand.y, g_hammer.low = hand;
        return;
    }
    if (hand.y < g_hammer.y - 1e-4f) {
        g_hammer.falling = true, g_hammer.low = hand;
    } else if (hand.y > g_hammer.y + 1e-4f) {
        if (g_hammer.falling && g_hammer.top - g_hammer.y > 0.12f) { // dio
            float fx = sinf(p->yaw), fz = cosf(p->yaw);
            Vector3 at = { g_hammer.low.x + fx * 0.22f, g_hammer.low.y - 0.04f, g_hammer.low.z + fz * 0.22f };
            fxg_anvil(at, fminf(p->pos.y, at.y), ga->doing == ACTION_MINE);
            au_play(SND_MARTILLO, &at, 1.0f);
            g_hammer.top = hand.y;
        }
        g_hammer.falling = false;
        g_hammer.top = fmaxf(g_hammer.top, hand.y);
    }
    g_hammer.y = hand.y;
}

bool ga_draw_player(GameActions *ga, Props *props, const Player *p, const Vector3 *seat, float time) {
    const InvItem *body = inventory_find(ga->inv, "personaje.narrativo.protagonista");
    g_seat_lift = -1.0f;
    if (!body || !props_has_model(props, body)) return false;
    Hands drawn = hands_drawn(&ga->hands); // la animacion, segun lo que esta fuera (el escudo solo, la espada sola)
    HumanoidState hs = {
        .moving = p->moving, .running = p->stance == STANCE_RUN, .sneaking = p->sneaking, .crouching = p->crouching || p->covered, .grounded = p->grounded,
        .hidden = ga->hidden, .climbing = ga->climbing, .climb_top = ga->climbing && ga->climb_t > 1.6f,
        .mounted = ga->mounted >= 0, .carrying = ga->hands.carried[0] != '\0', .sheathed = drawn.sheathed,
        .grip = hands_grip(&drawn), .doing = ga->doing, .building = -1,
        // Quieto, martilla en el yunque: lo que pide una estacion (la forja movil, los hornos o el taller), aunque no un oficio.
        .forging = ga->crafting >= 0 && craft_def((CraftId)ga->crafting)->building != NULL,
        .down = ga->pl_down, .hit = ga->pl_hit, .attacking = ga->pl_attacking, .spear = ga->pl_spear,
        .blocking = ga->pl_blocking, .limping = ga->pl_limping, .ranged = ga->pl_ranged, .move = ga->pl_move, .holding = ga->pl_holding,
        .knocked = ga->pl_knocked, .swapping = ga->swap_anim > 0.0f,
        .dead = ga->pl_dead, .guard_broken = ga->pl_guard_broken, .javelin = ga->pl_javelin,
        .couched = ga->pl_couched, .charging = ga->pl_charging, .thrown = ga->pl_thrown,
    };
    if (hs.mounted) hs.mount_speed = ga->animals[ga->mounted].speed; // la de la montura (mount_follow): van juntos
    Vector3 pos = { p->pos.x, p->pos.y + p->draw_lift, p->pos.z };
    const char *clip = g_forced_clip ? g_forced_clip : anim_humanoid(&hs);
    float my = p->yaw - PI / 2.0f;
    g_player_track.twist = 0.0f;
    if (hs.mounted) { // las caderas, con el caballo; el pecho, hacia donde mira (src/sim/riding.h, rider_twist)
        float hy = ga->animals[ga->mounted].yaw;
        my = hy - PI / 2.0f;
        g_player_track.twist = rider_twist(p->yaw, hy);
    }
    g_player_yaw = my;
    // A caballo, el golpe, el tiro o la lanza en ristre, del torso para arriba (las piernas, en los estribos).
    float hold;
    const char *up = anim_rider_layer(&hs, &hold);
    props_track_layer(props, body, &g_player_track, up, time, up && hold < 0.0f && anim_is_stroke(up) ? ga->pl_stroke : 0.0f, hold);
    if (hs.mounted && seat) { // la pelvis en el asiento de la montura (fg_mount_seat): sube y baja con su lomo
        AnimTrack tr = anim_track_next(&g_player_track, clip, time); // como props_draw_item_track: fundida
        Vector3 pelvis;
        if (props_bone_point(props, body, (Vector3){ 0.0f, 0.0f, 0.0f }, my, &tr, time, "pelvis", &pelvis)) {
            pos = Vector3Subtract(*seat, pelvis);
            g_seat_lift = pos.y - p->pos.y;
        }
    }
    g_player_time = time;
    g_player_at = pos;
    MudasPuestas mp = mudas_puestas(g_player_armor, &ga->outfit); // cada pieza, de la muda de lo puesto
    draw_body(props, ga->inv, body, &mp, pos, my, clip, time, anim_is_stroke(clip) ? ga->pl_stroke : 0.0f, &g_player_track);
    hammer_watch(ga, props, body, p, pos, my, clip, time);
    return true;
}

const char *ga_hands_text(const GameActions *ga) {
    static char buf[128];
    const Hands *h = &ga->hands;
    Hands d = hands_drawn(h);
    const char *away = h->sheathed ? T(" (enfundado)") : h->right_away && h->right.id[0] ? T(" (arma enfundada)")
                       : h->left_away && h->left.id[0] ? (h->left.kind == INV_HANDS_SHIELD ? T(" (escudo a la espalda)") : T(" (izquierda guardada)"))
                                                       : "";
    snprintf(buf, sizeof(buf), T("Empuñe: %s%s%s%s%s%s"), grip_name(hands_grip(h->sheathed ? h : &d)), away,
             ga->torch_lit ? T(", antorcha") : "", h->carried[0] ? T(", lleva algo") : "",
             ga->mounted >= 0 ? T(" · montado") : "", ga->hidden ? T(" · OCULTO") : "");
    return buf;
}

// Ingredientes como iconos con lo que hay a mano / lo que hace falta (rojo si falta).
// Devuelve la altura usada; el nombre de cada uno sale en la leyenda al pasar por encima.
static int draw_materials(const GameActions *ga, const Props *props, const Player *p, const Ingredient *mats, bool at_hand,
                          int x, int y, int w) {
    if (!mats[0].id) return 0;
    int cx = x, cy = y;
    for (const Ingredient *m = mats; m->id; m++) {
        int have = at_hand ? ig_count((GameActions *)ga, props, p, m->id) : stock_count(ga_stock_c(ga), m->id);
        const char *txt = TextFormat("%d/%d", have, m->count);
        int cw = 20 + MeasureText(txt, 10) + 8;
        if (cx + cw > x + w) cx = x, cy += 20;
        Rectangle r = { (float)cx, (float)cy, 18, 18 };
        bool ok = have >= m->count;
        DrawRectangleRec(r, ok ? UI_LEATHER : (Color){ 70, 24, 18, 236 });
        DrawRectangleLinesEx(r, 1, ok ? UI_GOLD_DARK : UI_CARNELIAN);
        ui_icon(icon_for_item(m->id), r.x + 1, r.y + 1, 16, ok ? UI_GOLD : UI_CARNELIAN);
        ui_text(txt, cx + 21, cy + 4, 10, ok ? UI_BONE : UI_CARNELIAN);
        if (ui_hover((Rectangle){ r.x, r.y, (float)cw, 18 }))
            ui_legend(item_name(ga, m->id), TextFormat(T("tienes %d %s, hacen falta %d"), have, at_hand ? T("a mano") : T("en el acopio"), m->count));
        cx += cw;
    }
    return cy - y + 22;
}

// Un dato con su icono (tiempo, cuadrilla, artesano...). Devuelve el ancho usado.
static int chip(IconId icon, const char *text, int x, int y, Color c) {
    ui_icon(icon, (float)x, (float)y, 16, c);
    ui_text(text, x + 19, y + 4, 10, c);
    return 19 + MeasureText(text, 10) + 10;
}

static const char *TAB_NAMES[4] = { N_("Acciones"), N_("Obras"), N_("Fabricar"), N_("Reparar") };

static void draw_menu(const GameActions *ga, const Props *props, const Troop *troop, const Player *p, int width) {
    (void)width;
    const int x0 = TAB_X, y0 = TAB_Y, w = TAB_W, h = TAB_H, pad = TAB_PAD;
    const int grid_w = GRID_COLS * (TILE + TILE_GAP), desc_x = x0 + pad + grid_w + 10, desc_w = w - 2 * pad - grid_w - 10;
    ui_panel((Rectangle){ (float)x0, (float)y0, (float)w, (float)h }, UI_METAL_GOLD);
    // Pestañas: solo iconos; su nombre en la leyenda y en grande el de la abierta.
    for (int t = 0; t < 4; t++) {
        Rectangle r = tab_rect(t);
        if (ui_tile(r, TAB_ICONS[t], t == ga->menu_tab, true)) ui_legend(T(TAB_NAMES[t]), T("Q / E cambia de pestaña"));
    }
    ui_text(T(TAB_NAMES[ga->menu_tab]), x0 + pad + 4 * 32 + 6, y0 + pad + 6, 20, UI_GOLD_LIGHT);
    ui_divider(x0 + pad, y0 + pad + 32, w - 2 * pad, UI_METAL_GOLD);
    RepairItem rep[24];
    int nrep = ga->menu_tab == 3 ? ig_repair_list((GameActions *)ga, props, p, rep, 24) : 0;
    int total = ga->menu_tab == 0 ? ACTION_COUNT : ga->menu_tab == 1 ? BUILD_COUNT : ga->menu_tab == 2 ? CRAFT_COUNT : nrep;
    int cur = ga->tab_cursor[ga->menu_tab];
    if (cur >= total) cur = total ? total - 1 : 0;
    if (!total) {
        ui_icon(ICON_OK, (float)(x0 + pad + 8), (float)(y0 + pad + 46), 32, UI_BONE_DIM);
        ui_legend_default(ga->menu_tab == 3 ? T("Nada que reparar") : T("Vacío"), ga->menu_tab == 3 ? T("Ninguna pieza gastada a mano") : "");
        return;
    }
    // La cuadricula de botones.
    int first = grid_first_row(cur);
    for (int i = first * GRID_COLS; i < total && i < (first + GRID_ROWS) * GRID_COLS; i++) {
        Rectangle r = grid_rect(i, first);
        IconId icon;
        bool enabled = true;
        if (ga->menu_tab == 0) icon = ACTION_ICONS[i];
        else if (ga->menu_tab == 1) {
            const BuildDef *d = build_def((BuildId)i);
            icon = BUILD_ICONS[i], enabled = build_plan(d, troop, true).check == BUILD_READY && big_enough(ga, d, ga->here, NULL, 0);
        }
        else if (ga->menu_tab == 2) {
            const CraftDef *d = craft_def((CraftId)i);
            icon = icon_for_item(d->produces);
            enabled = !ig_first_missing((GameActions *)ga, props, p, d->mats) && craft_seconds(d, troop) >= 0.0f;
        } else {
            icon = icon_for_item(rep[i].id);
            enabled = ig_can_repair((GameActions *)ga, props, p, troop, &rep[i], NULL, 0);
        }
        ui_tile(r, icon, i == cur, enabled);
        if (ga->menu_tab == 2) {
            const CraftDef *d = craft_def((CraftId)i);
            if (d->amount > 1) ui_tile_badge(r, TextFormat("x%d", d->amount), UI_BONE);
            if (craft_by_hand(d)) DrawCircle((int)r.x + 5, (int)r.y + 5, 2, UI_TURQUOISE); // a mano, en cualquier sitio
        } else if (ga->menu_tab == 3) {
            ui_tile_bar(r, rep[i].cond, rep[i].cond < 0.3f ? UI_CARNELIAN : UI_GOLD);
        }
    }
    if (total > (first + GRID_ROWS) * GRID_COLS || first > 0) // hay mas filas
        ui_text(TextFormat("%d/%d", cur + 1, total), x0 + pad, y0 + h - pad - 10, 10, UI_BONE_DIM);
    // Detalle del elegido: icono grande, nombre e iconos de lo que pide.
    Rectangle big = { (float)desc_x, (float)(y0 + pad + 38), 68, 68 };
    int tx = desc_x + 76, dy = y0 + pad + 40;
    switch (ga->menu_tab) {
    case 0: {
        const ActionDef *d = action_def((ActionId)cur);
        ui_tile(big, ACTION_ICONS[cur], true, true);
        ui_text_wrapped(T(d->name), tx, dy, desc_w - 76, 10, UI_GOLD_LIGHT);
        chip(ICON_TIEMPO, TextFormat("%.1f s", d->seconds), tx, dy + 26, UI_BONE_DIM);
        int my = (int)(big.y + big.height) + 8;
        if (d->requires) {
            bool has = has_item(ga, d->requires);
            Rectangle rq = { (float)desc_x, (float)my, 18, 18 };
            ui_icon(icon_for_item(d->requires), rq.x + 1, rq.y + 1, 16, has ? UI_GOLD : UI_CARNELIAN);
            ui_icon(has ? ICON_OK : ICON_FALTA, rq.x + 20, rq.y + 1, 16, has ? UI_TURQUOISE : UI_CARNELIAN);
            if (ui_hover((Rectangle){ rq.x, rq.y, 40, 18 })) ui_legend(TextFormat(T("Requiere: %s"), item_name(ga, d->requires)), has ? T("lo tienes") : T("no lo tienes a mano"));
            my += 22;
        }
        draw_materials(ga, props, p, d->mats, false, desc_x, my, desc_w);
        ui_legend_default(T(d->name), T(d->desc));
        break;
    }
    case 1: {
        const BuildDef *d = build_def((BuildId)cur);
        CrewPlan plan = build_plan(d, troop, true);
        bool crowd = big_enough(ga, d, ga->here, NULL, 0), ok = plan.check == BUILD_READY && crowd;
        ui_tile(big, BUILD_ICONS[cur], true, ok);
        ui_text_wrapped(T(d->name), tx, dy, desc_w - 76, 10, UI_GOLD_LIGHT);
        chip(ICON_TRIBU, TextFormat("%d-%d", d->min_workers, d->max_workers), tx, dy + 26, UI_BONE_DIM);
        if (ok) chip(ICON_TIEMPO, TextFormat("%.0f s", d->work / plan.rate), tx, dy + 44, UI_TURQUOISE);
        int my = (int)(big.y + big.height) + 8;
        if (d->required_role != ROLE_NONE || d->min_people > 0) { // el oficio y, en una obra grande, la gente del campamento
            Color rc = plan.check == BUILD_READY ? UI_BONE : UI_CARNELIAN;
            int cw = d->required_role != ROLE_NONE ? chip(ICON_PERSONA, T(role_name(d->required_role)), desc_x, my, rc) : 0;
            if (d->min_people > 0) chip(ICON_TRIBU, TextFormat(T("%d+ personas"), d->min_people), desc_x + cw, my, crowd ? UI_BONE : UI_CARNELIAN);
            my += 20;
        }
        my += draw_materials(ga, props, p, d->mats, false, desc_x, my, desc_w);
        ui_icon(ok ? ICON_OK : ICON_FALTA, (float)desc_x, (float)my + 4, 16, ok ? UI_TURQUOISE : UI_CARNELIAN);
        const char *why = plan.check != BUILD_READY ? build_check_text(d, plan.check)
                          : TextFormat(T("Campamento grande: %d personas o más (aquí viven %d)"), d->min_people, camp_people(ga, ga->here));
        if (!ok) ui_text_wrapped(why, desc_x + 20, my + 6, desc_w - 20, 10, UI_CARNELIAN);
        ui_legend_default(T(d->name), ok ? TextFormat(T("Cuadrilla de %d · se levanta 6 m delante de ti"), plan.workers) : why);
        break;
    }
    case 2: {
        const CraftDef *d = craft_def((CraftId)cur);
        float secs = craft_seconds(d, troop);
        const Ingredient *miss = ig_first_missing((GameActions *)ga, props, p, d->mats);
        ui_tile(big, icon_for_item(d->produces), true, !miss && secs >= 0.0f);
        if (d->amount > 1) ui_tile_badge(big, TextFormat("x%d", d->amount), UI_BONE);
        ui_text_wrapped(T(d->name), tx, dy, desc_w - 76, 10, UI_GOLD_LIGHT);
        if (secs >= 0.0f) chip(ICON_TIEMPO, TextFormat("%.0f s", secs), tx, dy + 26, UI_BONE_DIM);
        int my = (int)(big.y + big.height) + 8;
        if (d->building) { // horno y artesano
            bool oven = forge_station(ga, props, p, d->building, false, false);
            int cw = chip(icon_for_item(d->building), oven ? "" : T("falta"), desc_x, my, oven ? UI_GOLD : UI_CARNELIAN);
            chip(ICON_PERSONA, T(role_name(d->role)), desc_x + cw, my, secs >= 0.0f ? UI_BONE : UI_CARNELIAN);
            if (ui_hover((Rectangle){ (float)desc_x, (float)my, (float)desc_w, 18 })) ui_legend(item_name(ga, d->building), TextFormat(T("y un %s en la tribu"), T(role_name(d->role))));
            my += 22;
        } else {
            chip(ICON_ACCIONES, T("a mano"), desc_x, my, UI_TURQ_LIGHT);
            my += 22;
        }
        draw_materials(ga, props, p, d->mats, true, desc_x, my, desc_w);
        const InvItem *out = inventory_find(ga->inv, d->produces);
        ui_legend_default(T(d->name), TextFormat(d->to_stock ? T("da %d x %s · se seca en el acopio")
                                                             : T("da %d x %s · va a la mochila (o al acopio)"),
                                                 d->amount > 0 ? d->amount : 1, out ? T(out->name) : d->produces));
        break;
    }
    default: {
        const RepairItem *r = &rep[cur];
        const RepairDef *d = ig_repair_way((GameActions *)ga, props, p, r); // sin pieles, el cuero y el fieltro se untan con grasa
        char why[128];
        bool ok = ig_can_repair((GameActions *)ga, props, p, troop, r, why, sizeof(why));
        ui_tile(big, icon_for_item(r->id), true, ok);
        ui_tile_bar(big, r->cond, UI_GOLD);
        ui_text_wrapped(item_name(ga, r->id), tx, dy, desc_w - 76, 10, UI_GOLD_LIGHT);
        chip(ICON_COBERTURA, TextFormat("%d%% > %d%%", (int)(r->cond * 100), (int)(fminf(1.0f, r->cond + d->restore) * 100)), tx, dy + 26,
             UI_BONE);
        int my = (int)(big.y + big.height) + 8;
        if (d->building || d->role != ROLE_NONE) {
            int cw = d->building ? chip(icon_for_item(d->building), "", desc_x, my, UI_GOLD) : 0;
            if (d->role != ROLE_NONE) chip(ICON_PERSONA, T(role_name(d->role)), desc_x + cw, my, UI_BONE);
            my += 22;
        }
        my += draw_materials(ga, props, p, d->mats, true, desc_x, my, desc_w);
        ui_icon(ok ? ICON_OK : ICON_FALTA, (float)desc_x, (float)my + 4, 16, ok ? UI_TURQUOISE : UI_CARNELIAN);
        if (!ok) ui_text_wrapped(why, desc_x + 20, my + 6, desc_w - 20, 10, UI_CARNELIAN);
        ui_legend_default(item_name(ga, r->id), ok ? TextFormat(T("%s · Enter o clic otra vez: reparar"), r->worn ? T("puesta") : T("guardada")) : why);
        break;
    }
    }
}

void ga_draw_hud(const GameActions *ga, const Props *props, const Troop *troop, const Player *p, int width, int height) {
    if (g_talk_hint[0]) ui_text_centered(g_talk_hint, width / 2, height - 108, 10, UI_GOLD); // sobre las pistas de F
    if (ga->doing >= 0) {
        const ActionDef *d = action_def((ActionId)ga->doing);
        int w = 160, x = (width - w) / 2, y = height - 64;
        ui_text_centered(TextFormat("%s...", T(d->name)), width / 2, y - 12, 10, UI_BONE);
        ui_bar(x, y, w, ga->timer / d->seconds, UI_TURQUOISE, UI_METAL_GOLD);
    }
    int lines = ga->project_count + (ga->crafting >= 0);
    if (lines > 0 && !ga->stock_open) {
        // Bajo la placa de las constantes (src/game/hud_game.c).
        int x = width - 236, y = 234, w = 230, h = 20 + 12 * lines;
        ui_panel((Rectangle){ (float)x, (float)y, (float)w, (float)h + UI_PANEL_INSET }, UI_METAL_SILVER);
        int ty = y + UI_PANEL_INSET;
        for (int i = 0; i < ga->project_count; i++, ty += 12) {
            const BuildProject *bp = &ga->projects[i];
            const BuildDef *d = build_def(bp->def);
            bool stalled = ga->crew_size[i] == 0;
            const char *crew = stalled ? T("sin cuadrilla") : TextFormat("%d/%d", ga->crew_present[i], ga->crew_size[i]);
            ui_text(TextFormat("%s %d%% · %s", T(d->name), (int)(bp->progress * 100.0f), crew), x + UI_PANEL_INSET, ty,
                    10, stalled ? UI_CARNELIAN : UI_BONE);
        }
        if (ga->crafting >= 0) {
            const char *name = T(craft_def((CraftId)ga->crafting)->name);
            int pct = (int)(100.0f * ga->craft_timer / ga->craft_total);
            const char *line = TextFormat(T("Haciendo: %s %d%%"), name, pct);
            if (MeasureText(line, 10) > w - 2 * UI_PANEL_INSET) line = TextFormat("%s %d%%", name, pct); // un nombre largo: sin el prefijo
            ui_text(line, x + UI_PANEL_INSET, ty, 10, UI_GOLD);
        }
    }
    if (ga->menu_open) draw_menu(ga, props, troop, p, width);
}
