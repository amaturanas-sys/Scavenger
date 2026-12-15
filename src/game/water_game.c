#include "game/water_game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game/cave_game.h"
#include "game/gems_game.h"
#include "game/hud_game.h"
#include "game/input.h"
#include "game/inventory_game.h"
#include "sim/caves.h"
#include "sim/lang.h"
#include "ui/icons.h"
#include "ui/theme.h"

#define ODRE_ID "utileria.objeto.odre"
#define RAW_ID "utileria.consumible.agua"
#define BOILED_ID "utileria.consumible.agua_hervida"
#define PER_ODRE 3
#define DRY_FAINT 20.0f // s con la sed a cero, hasta desmayarse

// Solo lo que llevas encima (los bolsillos y la mochila): el agua del acopio o de la carreta no va en tus odres.
int wg_water_room(GameActions *ga, const Props *props, const Player *p) {
    int odres = ig_own_count(ga, props, p, ODRE_ID);
    int room = odres * PER_ODRE - ig_own_count(ga, props, p, RAW_ID) - ig_own_count(ga, props, p, BOILED_ID);
    return room > 0 ? room : 0;
}

// Un recipiente con agua a mano (el acopio del campamento, la carreta, las alforjas, la mochila de la escolta): de
// ahi a tus odres, primero la hervida. true si paso algo.
static bool fill_from_stores(GameActions *ga, const Props *props, const Player *p, int room, char *log, size_t len) {
    int boiled = ig_pour_to_own(ga, props, p, BOILED_ID, room);
    int raw = room > boiled ? ig_pour_to_own(ga, props, p, RAW_ID, room - boiled) : 0;
    if (boiled + raw <= 0) return false;
    if (raw > 0) snprintf(log, len, T("Llenas el odre de lo que hay a mano: +%d agua hervida, +%d cruda (hiérvela antes de beberla)."), boiled, raw);
    else snprintf(log, len, T("Llenas el odre de lo que hay a mano: +%d agua hervida."), boiled);
    return true;
}

bool wg_at_well(const Terrain *t, float x, float z) {
    if (!t || !t->world) return false;
    for (int i = 0; i < t->world->site_count; i++) {
        const WorldSite *st = &t->world->sites[i];
        float reach = st->kind == SITE_WELL ? 4.5f : st->kind == SITE_CARAVANSERAI ? 6.0f : 0.0f;
        float dx = x - st->x, dz = z - st->z;
        if (reach > 0.0f && dx * dx + dz * dz < reach * reach) return true;
    }
    return false;
}

bool wg_water_near(const Terrain *t, float x, float z) {
    if (!t) return false;
    for (int i = 0; t->world && i < t->world->site_count; i++) { // un pozo cerca del campamento tambien sirve
        const WorldSite *st = &t->world->sites[i];
        float dx = x - st->x, dz = z - st->z;
        if (st->kind == SITE_WELL && dx * dx + dz * dz < 60.0f * 60.0f) return true;
    }
    for (float r = 0.0f; r <= 60.0f; r += 15.0f)
        for (int k = 0; k < (r > 0.0f ? 8 : 1); k++) {
            float a = (float)k * 0.785398f, px = x + cosf(a) * r, pz = z + sinf(a) * r;
            if (terrain_water(t, px, pz) > terrain_height(t, px, pz) + 0.1f) return true;
        }
    return false;
}

const char *wg_odre_key(void) {
    int k = hud_slot_with("odre");
    return k >= 0 ? TextFormat("%d", hud_slot_number(k)) : NULL;
}
static const char *odre_key(void) { return wg_odre_key(); }

// Lo mas seguro primero; la cruda al final (con riesgo).
static const DrinkKind ORDER[] = { DRINK_BOILED, DRINK_WATERED_WINE, DRINK_AIRAG, DRINK_BEER, DRINK_MILK, DRINK_WINE, DRINK_RAW };

static void drink(GameActions *ga, const Props *props, Player *p, const Hazards *hz, const Climate *c, char *log, size_t len) {
    if (ga->hydro.water >= THIRST_MAX - 2.0f) {
        snprintf(log, len, "%s", T("No tienes sed."));
        return;
    }
    float chance = water_spirit_chance(c->temp_mean, true);
    for (size_t k = 0; k < sizeof(ORDER) / sizeof(ORDER[0]); k++) {
        const DrinkDef *d = drink_def(ORDER[k]);
        if (ig_count(ga, props, p, d->id) <= 0) continue;
        ig_use(ga, props, p, d->id, 1);
        DrunkLevel before = drunk_level(&ga->hydro);
        hydration_drink(&ga->hydro, ORDER[k], chance, &ga->rng);
        const InvItem *it = inventory_find(ga->inv, d->id);
        const char *name = it ? T(it->name) : d->id;
        if (drunk_level(&ga->hydro) > before && drunk_level(&ga->hydro) >= DRUNK_DRUNK)
            snprintf(log, len, T("Bebes: %s. Estás %s: torpe con las armas y te cansas antes."), name, drunk_name(drunk_level(&ga->hydro)));
        else if (d->raw)
            snprintf(log, len, T("Bebes: %s. El agua cruda puede traer espíritus malditos: mejor hervida."), name);
        else
            snprintf(log, len, T("Bebes: %s."), name);
        return;
    }
    // Adentro de una cueva (D6): la fuente, limpia; el agua quieta de una poza o del lago, cruda.
    if (ga_in_cave() && cv_water() == CAVE_WATER_SPRING) {
        hydration_drink(&ga->hydro, DRINK_BOILED, 0.0f, &ga->rng);
        snprintf(log, len, "%s", T("Bebes de la fuente: agua fría que sale de la roca, limpia."));
        return;
    }
    if (ga_in_cave() && cv_water() == CAVE_WATER_STILL) {
        hydration_drink(&ga->hydro, DRINK_RAW, chance, &ga->rng);
        snprintf(log, len, "%s", T("Bebes del agua quieta de la cueva. Puede traer espíritus malditos..."));
        return;
    }
    // Junto a un pozo: agua limpia, sin espiritus.
    if (!ga_in_cave() && wg_at_well(ga->terrain, p->pos.x, p->pos.z)) {
        hydration_drink(&ga->hydro, DRINK_BOILED, 0.0f, &ga->rng);
        snprintf(log, len, "%s", T("Bebes del pozo: agua honda y limpia."));
        return;
    }
    // Sin nada que beber: del rio o del lago, si estas en la orilla.
    bool at_water = !ga_in_cave() && ((ga->terrain && gems_water_ahead(ga->terrain, p)) || hz->wading || hz->swimming);
    if (at_water) {
        hydration_drink(&ga->hydro, DRINK_RAW, chance, &ga->rng);
        snprintf(log, len, "%s", T("Bebes del agua que corre por el suelo. Puede traer espíritus malditos..."));
        return;
    }
    const char *key = odre_key();
    if (key) snprintf(log, len, T("No tienes nada que beber: llena el odre en la orilla o en un pozo (%s, mirando al agua)."), key);
    else snprintf(log, len, "%s", T("No tienes nada que beber: pon el odre en la barra rápida y llénalo en la orilla o en un pozo."));
}

bool wg_take_herbs(GameActions *ga, const Props *props, const Player *p, char *log, size_t len) {
    if (ga->hydro.curse <= 0.0f) return false; // sin la fiebre del agua, las hierbas son para vendar
    const char *id = ig_count(ga, props, p, "utileria.consumible.hierbas") > 0 ? "utileria.consumible.hierbas"
                     : ig_count(ga, props, p, "utileria.consumible.unguento") > 0 ? "utileria.consumible.unguento"
                                                                                   : NULL;
    if (!id) {
        snprintf(log, len, "%s", T("No tienes hierbas para echar a los espíritus. Descansa y bebe agua hervida."));
        return true;
    }
    ig_use(ga, props, p, id, 1);
    hydration_herbs(&ga->hydro);
    snprintf(log, len, "%s", ga->hydro.curse > 0.0f ? T("Las hierbas alivian la fiebre.") : T("Las hierbas echan a los espíritus malditos."));
    return true;
}

static bool g_drink_req; // beber, pedido por una casilla de la barra rapida (vino, airag, agua...)
void wg_request_drink(void) { g_drink_req = true; }
static bool g_odre_req; // el odre de la barra rapida: junto al agua o a un pozo lo llena, si no bebe
void wg_request_odre(void) { g_odre_req = true; }

void wg_update(GameActions *ga, Troop *troop, Player *p, const Props *props, const Hazards *hz, const Climate *c, Vector3 camp_fire,
               const Terrain *t, bool input_ok, float dt, char *log, size_t len) {
    bool was_sick = hydration_sick(&ga->hydro);
    ThirstLevel was_thirst = thirst_level(&ga->hydro);
    hydration_update(&ga->hydro, heat_thirst_scale(&hz->heat) * (p->stance == STANCE_RUN && p->moving ? 1.3f : 1.0f), !p->moving, dt);
    if (input_ok && g_drink_req) drink(ga, props, p, hz, c, log, len);
    // La casilla del odre (las hojas: «3 para beber; 3 junto a un punto de agua, llenar»): si queda lugar
    // en tus odres, lo llena junto a un pozo o en la orilla mirando al agua (la accion, con su tiempo), o al
    // momento de un recipiente con agua a mano (el acopio, la carreta, las alforjas); si no, bebe (sin odre,
    // del rio o del pozo).
    if (input_ok && g_odre_req) {
        bool water = ga_in_cave() ? cv_water() != CAVE_WATER_NONE // en una cueva, su fuente o su agua quieta (D6)
                                  : ga->terrain && (wg_at_well(ga->terrain, p->pos.x, p->pos.z) || gems_water_ahead(ga->terrain, p));
        int room = wg_water_room(ga, props, p);
        if (water && room > 0) ga_quick_request_action(ACTION_FILL_WATER);
        else if (room <= 0 || !fill_from_stores(ga, props, p, room, log, len)) drink(ga, props, p, hz, c, log, len);
    }
    g_drink_req = g_odre_req = false;
    if (!was_sick && hydration_sick(&ga->hydro))
        snprintf(log, len, "%s", T("Fiebre y retortijones: espíritus malditos del agua. Toma hierbas (B), descansa y bebe agua hervida."));
    else if (thirst_level(&ga->hydro) > was_thirst && thirst_level(&ga->hydro) >= THIRST_THIRSTY) {
        const char *key = odre_key();
        if (key) snprintf(log, len, T("Estás %s: bebe con el odre (%s)."), thirst_name(thirst_level(&ga->hydro)), key);
        else snprintf(log, len, T("Estás %s: pon el odre en la barra rápida para beber."), thirst_name(thirst_level(&ga->hydro)));
    }
    // Borracho: se tambalea al andar.
    float clumsy = hydration_clumsy(&ga->hydro);
    if (clumsy > 0.2f && p->moving && ga->mounted < 0) {
        float sway = sinf((float)GetTime() * 1.9f) * clumsy * 0.9f * dt;
        p->pos.x += cosf(p->yaw) * sway;
        p->pos.z -= sinf(p->yaw) * sway;
    }
    // Sin agua: desmayo; la tribu lo lleva al campamento y le da de beber (el jugador no muere).
    if (ga->hydro.water <= 0.0f) {
        if ((ga->dry_t += dt) > DRY_FAINT) {
            ga->dry_t = 0.0f;
            bool column = ga_marching(ga) >= 0; // en marcha, la columna te atiende ahi mismo
            if (!column) p->pos = (Vector3){ camp_fire.x + 2.0f, terrain_height(t, camp_fire.x + 2.0f, camp_fire.z - 2.0f), camp_fire.z - 2.0f };
            p->vy = 0.0f;
            ga->hydro.water = 60.0f;
            troop_adjust_morale(troop, -3.0f);
            snprintf(log, len, "%s", column ? T("Te desmayaste de sed; en la columna te dieron de beber (moral -3).")
                                            : T("Te desmayaste de sed; la tribu te llevó al campamento y te dio de beber (moral -3)."));
        }
    } else {
        ga->dry_t = 0.0f;
    }
}

float wg_speed_scale(const GameActions *ga) { return hydration_speed_scale(&ga->hydro); }
float wg_clumsy(const GameActions *ga) { return hydration_clumsy(&ga->hydro); }
float wg_stamina(const GameActions *ga) { return hydration_stamina_scale(&ga->hydro); }

void wg_draw_hud(const GameActions *ga, int right_x, int y) {
    const Hydration *h = &ga->hydro;
    ThirstLevel tl = thirst_level(h);
    DrunkLevel dl = drunk_level(h);
    const char *txt = TextFormat("%s%s%s", thirst_name(tl), dl > DRUNK_SOBER ? TextFormat(" · %s", drunk_name(dl)) : "",
                                 hydration_sick(h) ? T(" · fiebre") : "");
    Color col = tl >= THIRST_PARCHED || hydration_sick(h) ? UI_CARNELIAN : tl == THIRST_THIRSTY ? UI_GOLD_LIGHT : UI_TURQ_LIGHT;
    IconId icon = hydration_sick(h) ? ICON_ESPIRITUS : dl >= DRUNK_DRUNK ? ICON_JARRA : ICON_BEBER;
    hud_vital(icon, txt, col, h->water / THIRST_MAX, UI_TURQUOISE, right_x, y);
}

// ------------------------------------------------------------------ la espuma de quien esta en el agua
typedef struct {
    float x, z, r, w, d;
} Ripple;

static void ripple_add(Ripple *list, int *n, int cap, const Terrain *t, Vector3 from, float x, float z, float size, bool moving) {
    float d = sqrtf((x - from.x) * (x - from.x) + (z - from.z) * (z - from.z));
    if (d > 70.0f) return;
    WaterStep ws = terrain_water_step(t, x, z);
    if (ws != WSTEP_WADE && ws != WSTEP_SWIM) return;
    Ripple r = { x, z, 0.45f + 0.35f * size, (ws == WSTEP_SWIM ? 0.8f : 0.55f) + (moving ? 0.2f : 0.0f), d };
    if (*n < cap) {
        list[(*n)++] = r;
        return;
    }
    int far = 0; // lleno: reemplaza al mas lejano, si este esta mas cerca
    for (int i = 1; i < cap; i++)
        if (list[i].d > list[far].d) far = i;
    if (r.d < list[far].d) list[far] = r;
}

int wg_ripples(const GameActions *ga, const Troop *troop, const Combat *cb, const Player *p, const Terrain *t, Vector4 *out, int max) {
    enum { CAP = 16 };
    Ripple list[CAP];
    int n = 0;
    ripple_add(list, &n, CAP, t, p->pos, p->pos.x, p->pos.z, 1.0f, p->moving);
    for (int i = 0; troop && i < troop->count && i < TROOP_MAX; i++) {
        const Npc *np = &ga->npcs[i];
        const Member *m = &troop->members[i];
        if (m->status != STATUS_ACTIVE || np->member_id != m->id || ga_away(ga, m)) continue;
        ripple_add(list, &n, CAP, t, p->pos, np->pos.x, np->pos.z, 1.0f, np->moving);
    }
    for (int i = 0; cb && i < CB_MAX_ENEMIES; i++) {
        const Enemy *e = &cb->enemies[i];
        if (!e->used || e->state == EN_DEAD) continue;
        ripple_add(list, &n, CAP, t, p->pos, e->pos.x, e->pos.z, e->mounted || e->kind == ENEMY_CHARIOT ? 2.0f : 1.0f, e->speed > 0.2f);
    }
    for (int i = 0; i < ga->animal_count; i++) {
        const Animal *a = &ga->animals[i];
        const SpeciesDef *d = species_def(a->species);
        if (!a->used || a->state == ANIMAL_DEAD || d->flier) continue;
        ripple_add(list, &n, CAP, t, p->pos, a->x, a->z, fminf(2.5f, d->size), a->speed > 0.2f);
    }
    for (int i = 1; i < n; i++) // los mas cercanos primero
        for (int k = i; k > 0 && list[k].d < list[k - 1].d; k--) {
            Ripple tmp = list[k];
            list[k] = list[k - 1], list[k - 1] = tmp;
        }
    int count = n < max ? n : max;
    for (int i = 0; i < count; i++) out[i] = (Vector4){ list[i].x, list[i].z, list[i].r, list[i].w };
    return count;
}
