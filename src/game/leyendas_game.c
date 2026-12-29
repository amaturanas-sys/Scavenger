// Los guerreros legendarios en el juego: src/game/leyendas_game.h.
#include "game/leyendas_game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game/dialog.h"
#include "raymath.h"
#include "sim/anim_index.h"
#include "sim/combat.h"
#include "sim/lang.h"
#include "sim/storage.h"
#include "ui/icons.h"
#include "world/hearth.h"

#define TALK_LEYENDA 500 // GameActions.talk_mode del dialogo con un legendario amigo (de 500 a 599: los legendarios)

// La lista del mundo (gente_leyendas), armada una vez por semilla: no cambia, sale del mundo.
static struct {
    uint32_t seed;
    bool hecha;
    int n;
    GenteLegendario l[GENTE_LEYENDAS_MAX];
} g_lista;
static int g_talk = -1; // el amigo con quien se habla (su indice)

const GenteLegendario *lg_list(const World *w, int *n) {
    if (w && (!g_lista.hecha || g_lista.seed != w->seed)) {
        g_lista.n = gente_leyendas(w, g_lista.l);
        g_lista.seed = w->seed, g_lista.hecha = true;
    }
    if (n) *n = w && g_lista.hecha ? g_lista.n : 0;
    return g_lista.l;
}

int lg_numero(const World *w, int i) {
    int n;
    const GenteLegendario *l = lg_list(w, &n);
    return i >= 0 && i < n ? l[i].numero : 0;
}

static bool hecho(const GameActions *ga, int i) { return (ga->leyendas >> i) & 1u; }
static void marcar(GameActions *ga, int i) { ga->leyendas |= 1u << i; }

// Hacia donde mira desde su fuego (sale de su id) y donde espera el amigo: a LG_FUEGO del fuego, mirandolo; si el jugador
// anda a menos de 12 m, lo mira a el.
static float giro(const GenteLegendario *l) { return (float)(l->id % 6283u) / 1000.0f; }
static Vector3 fuego(const Terrain *t, const GenteLegendario *l) { return (Vector3){ l->x, terrain_height(t, l->x, l->z), l->z }; }
static Vector3 de_pie(const Terrain *t, const GenteLegendario *l, const Player *p, float *yaw) {
    float a = giro(l), x = l->x + sinf(a) * LG_FUEGO, z = l->z + cosf(a) * LG_FUEGO;
    Vector3 at = { x, terrain_body_y(t, x, z, terrain_height(t, x, z)), z };
    float dx = p->pos.x - x, dz = p->pos.z - z;
    if (yaw) *yaw = dx * dx + dz * dz < 144.0f ? atan2f(dx, dz) : a + PI; // al jugador, o al fuego
    return at;
}

// El amigo (no hecho) a la voz del jugador, o -1.
static int amigo_cerca(const GameActions *ga, const Terrain *t, const Player *p) {
    if (!t || !t->world) return -1;
    int n, best = -1;
    const GenteLegendario *L = lg_list(t->world, &n);
    float bd = LG_HABLAR * LG_HABLAR;
    for (int i = 0; i < n; i++) {
        if (L[i].actitud != ACTITUD_AMIGO || hecho(ga, i)) continue;
        Vector3 at = de_pie(t, &L[i], p, NULL);
        float dx = at.x - p->pos.x, dz = at.z - p->pos.z, d = dx * dx + dz * dz;
        if (d < bd) bd = d, best = i;
    }
    return best;
}

// Se suma a la tropa como gran guerrero (gente_leyenda_campeon): va con el jugador desde donde esta, de soldado. -1: la
// tropa no tiene lugar.
static int sumar(GameActions *ga, Troop *troop, const Terrain *t, const GenteLegendario *l, Vector3 at, float yaw) {
    Champion c;
    gente_leyenda_campeon(l, &c);
    int id = troop_add_champion(troop, &c, STATUS_ACTIVE);
    Member *m = troop_find(troop, id);
    if (!m) return -1;
    troop_assign_role(troop, id, ROLE_SOLDIER);
    m->camp = -1; // va con el jugador
    m->pack = PACK_SMALL;
    bag_init_pack(&m->bag, PACK_SMALL);
    m->loyalty = fminf(100.0f, m->loyalty + 15.0f); // eligio seguirte
    int k = (int)(m - troop->members);
    if (k >= 0 && k < TROOP_MAX) { // su lugar en el mundo: donde estaba (sync_npcs no lo manda al origen), en la escolta
        Npc *n = &ga->npcs[k];
        memset(n, 0, sizeof(*n));
        n->member_id = id;
        n->project = n->job = -1;
        n->pos = n->home = (Vector3){ at.x, t ? terrain_height(t, at.x, at.z) : at.y, at.z };
        n->yaw = yaw;
        n->escort = true;
    }
    return id;
}

int lg_vencido(GameActions *ga, Troop *troop, const Terrain *t, int i, Vector3 at, float yaw, char *log, size_t len) {
    int n;
    const GenteLegendario *L = lg_list(t ? t->world : NULL, &n);
    if (i < 0 || i >= n) return 0;
    const GenteLegendario *l = &L[i];
    Champion c;
    gente_leyenda_campeon(l, &c);
    if (gente_prefiere_morir(l->id)) {
        marcar(ga, i);
        snprintf(log, len, T("%s, %s, no acepta servirte: prefiere morir con su arma en la mano."), c.name, T(c.epithet));
        return 0;
    }
    if (sumar(ga, troop, t, l, at, yaw) < 0) {
        snprintf(log, len, "%s", T("La tribu no tiene sitio para más gente."));
        return -1;
    }
    marcar(ga, i);
    snprintf(log, len, T("%s, %s, acepta tu mano: se suma a la tribu como gran guerrero."), c.name, T(c.epithet));
    return 1;
}

bool lg_try_talk(GameActions *ga, const Troop *troop, const Terrain *t, const Player *p) {
    int i = amigo_cerca(ga, t, p);
    if (i < 0) return false;
    const GenteLegendario *l = &lg_list(t->world, NULL)[i];
    Champion c;
    gente_leyenda_campeon(l, &c);
    char who[96], story[320], text[420];
    snprintf(who, sizeof(who), "%s, %s", c.name, T(c.epithet));
    champion_story(&c, story, sizeof(story));
    snprintf(text, sizeof(text), "%s %s", story, T("Anda solo desde entonces, y busca una tribu digna de su brazo."));
    ga->talk_mode = TALK_LEYENDA;
    g_talk = i;
    dlg_begin(&ga->dlg, who, ICON_PERSONA, text);
    ga->dlg.cursor = 0;
    bool lugar = troop->count < TROOP_MAX;
    dlg_option(&ga->dlg, ICON_TRIBU, T("Ofrecerle un lugar en la tribu"),
               lugar ? T("Se suma como gran guerrero y te sigue") : T("La tribu no tiene sitio para más gente"), lugar, 1);
    dlg_option(&ga->dlg, ICON_SALIR, T("Despedirse"), T("Sigue junto a su fuego: puedes volver"), true, 0);
    return true;
}

const char *lg_talk_hint(const GameActions *ga, const Terrain *t, const Player *p) {
    int i = amigo_cerca(ga, t, p);
    if (i < 0 || ga->dlg.open) return NULL;
    static char hint[96];
    Champion c;
    gente_leyenda_campeon(&lg_list(t->world, NULL)[i], &c);
    snprintf(hint, sizeof(hint), T("Enter: hablar con %s, %s"), c.name, T(c.epithet));
    return hint;
}

// El amigo con quien se habla acepta el lugar en la tribu: se suma desde donde esta, y su fuego se apaga.
static void aceptar(GameActions *ga, Troop *troop, const Terrain *t, const Player *p, char *log, size_t len) {
    int n;
    const GenteLegendario *L = lg_list(t->world, &n);
    if (g_talk < 0 || g_talk >= n) return;
    float yaw;
    Vector3 at = de_pie(t, &L[g_talk], p, &yaw);
    Champion c;
    gente_leyenda_campeon(&L[g_talk], &c);
    if (sumar(ga, troop, t, &L[g_talk], at, yaw) < 0) {
        snprintf(log, len, "%s", T("La tribu no tiene sitio para más gente."));
    } else {
        marcar(ga, g_talk);
        snprintf(log, len, T("%s, %s, apaga su fuego y se suma a la tribu como gran guerrero."), c.name, T(c.epithet));
    }
    g_talk = -1;
}

void lg_test_talk(GameActions *ga, Troop *troop, const Terrain *t, Player *p, bool sumarse, char *log, size_t len) {
    if (!t || !t->world) return;
    int n, best = -1;
    const GenteLegendario *L = lg_list(t->world, &n);
    float bd = 1e30f;
    for (int i = 0; i < n; i++) {
        float dx = L[i].x - p->pos.x, dz = L[i].z - p->pos.z;
        if (L[i].actitud == ACTITUD_AMIGO && !hecho(ga, i) && dx * dx + dz * dz < bd) bd = dx * dx + dz * dz, best = i;
    }
    if (best < 0) return;
    // Del otro lado de el, a 1,6 m, mirandolo (de espaldas al fuego).
    float a = giro(&L[best]), x = L[best].x + sinf(a) * (LG_FUEGO + 1.6f), z = L[best].z + cosf(a) * (LG_FUEGO + 1.6f);
    p->pos = (Vector3){ x, terrain_height(t, x, z), z };
    p->yaw = a + PI;
    if (!lg_try_talk(ga, troop, t, p) || !sumarse) return;
    dlg_close(&ga->dlg);
    aceptar(ga, troop, t, p, log, len);
}

void lg_update(GameActions *ga, Combat *cb, Troop *troop, const Player *p, const Terrain *t, char *log, size_t len) {
    if (!t || !t->world) return;
    int n;
    const GenteLegendario *L = lg_list(t->world, &n);
    // El dialogo con el amigo.
    if (ga->dlg.open && ga->talk_mode == TALK_LEYENDA) {
        int v = dlg_update(&ga->dlg);
        if (v == DLG_BACK || v == 0) dlg_close(&ga->dlg), g_talk = -1;
        else if (v == 1) dlg_close(&ga->dlg), aceptar(ga, troop, t, p, log, len);
    }
    // El hostil y el neutral: entran al combate cerca de su punto (como los brutos, src/game/quemadas_game.c); el que murio
    // (en la pelea, rematado o porque prefirio morir) queda hecho.
    for (int i = 0; i < n; i++) {
        const GenteLegendario *l = &L[i];
        if (l->actitud == ACTITUD_AMIGO || hecho(ga, i)) continue;
        int esta = -1;
        for (int k = 0; k < CB_MAX_ENEMIES && esta < 0; k++)
            if (cb->enemies[k].used && cb->enemies[k].kind == ENEMY_LEGEND && cb->enemies[k].species == i) esta = k;
        if (esta >= 0) {
            if (cb->enemies[esta].state == EN_DEAD) marcar(ga, i);
            continue;
        }
        float dx = l->x - p->pos.x, dz = l->z - p->pos.z;
        if (dx * dx + dz * dz > LG_CERCA * LG_CERCA) continue;
        float a = giro(l);
        cb_spawn_legend(cb, t, i, l->x + sinf(a) * LG_FUEGO, l->z + cosf(a) * LG_FUEGO, a + PI, l->actitud == ACTITUD_NEUTRAL);
    }
}

void lg_draw_world(Props *props, const GameActions *ga, const Terrain *t, const Player *p, float time) {
    if (!t || !t->world || !props) return;
    static AnimTrack tracks[GENTE_LEYENDAS_MAX];
    int n;
    const GenteLegendario *L = lg_list(t->world, &n);
    for (int i = 0; i < n; i++) {
        const GenteLegendario *l = &L[i];
        float dx = l->x - p->pos.x, dz = l->z - p->pos.z;
        if (hecho(ga, i) || dx * dx + dz * dz > LG_VIEW * LG_VIEW) continue;
        hearth_draw_base(fuego(t, l), HEARTH_SCALE_CAMPFIRE * 0.8f, l->id, true); // su fuego: se lo ve de lejos, con su humo
        if (l->actitud != ACTITUD_AMIGO) continue; // el hostil y el neutral los dibuja el combate
        const InvItem *it = ga_person_numero(props, ga->inv, l->numero);
        if (!it) continue;
        float yaw;
        Vector3 at = de_pie(t, l, p, &yaw);
        bool hablando = ga->dlg.open && ga->talk_mode == TALK_LEYENDA && g_talk == i;
        const char *clip = hablando ? "hablar" : ANIM_IDLE;
        float tt = time + (float)i * 1.7f;
        props_set_colors(NULL); // los colores de su imagen: es unico
        props_draw_item_track(props, it, at, yaw - PI / 2.0f, clip, tt, 0.0f, &tracks[i]);
        ga_draw_npc_gear(props, ga->inv, it, at, yaw - PI / 2.0f, &tracks[i], tt, enemy_def(ENEMY_LEGEND)->weapon, NULL, false, 1.0f,
                         props_get_tint());
    }
}

bool lg_punto(const World *w, int actitud, float *x, float *z, int *index) {
    int n, best = -1;
    const GenteLegendario *L = lg_list(w, &n);
    float bd = 1e30f;
    for (int i = 0; i < n; i++) {
        float d = L[i].x * L[i].x + L[i].z * L[i].z;
        if ((actitud < 0 || (int)L[i].actitud == actitud) && d < bd) bd = d, best = i;
    }
    if (best < 0) return false;
    *x = L[best].x, *z = L[best].z;
    if (index) *index = best;
    return true;
}
