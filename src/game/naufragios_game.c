// Los naufragios y los restos en el juego: src/game/naufragios_game.h.
#include "game/naufragios_game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game/inventory_game.h"
#include "raymath.h"
#include "sim/lang.h"
#include "sim/quemadas.h"
#include "ui/theme.h"

// Los modelos, buscados una vez por inventario.
static struct {
    const Inventory *de;
    const InvItem *pieza[WRECK_KINDS], *anforas, *esqueleto, *tablas;
} g_m;

static void modelos(const Props *props) {
    if (!props || g_m.de == props->inv) return;
    g_m.de = props->inv;
    for (int k = 0; k < WRECK_KINDS; k++) g_m.pieza[k] = inventory_find(props->inv, naufragio_pieza_id((WreckKind)k));
    g_m.anforas = inventory_find(props->inv, naufragio_pieza_id(WRECK_ANFORAS));
    g_m.esqueleto = inventory_find(props->inv, ESQUELETO_ID);
    g_m.tablas = inventory_find(props->inv, "utileria.restos.esqueleto_tablas");
}

// Lo de cada naufragio y de cada ruina, armado la primera vez que se lo ve (no cambia: sale del mundo). La semilla, por
// si el mundo es otro (world_for_seed reusa sus huecos).
static struct {
    uint32_t seed;
    bool hecho, anforas;
    Matrix pieza, pila; // la pieza y su pila de anforas, apoyadas en la orilla
    float largo;        // m: el medio largo de la pieza, a lo largo de su X (para el alcance de F)
    int restos;
    Resto resto[NAUFRAGIO_RESTOS];
} g_wreck[WRECKS_MAX];

static struct {
    uint32_t seed;
    bool hecho;
    int restos;
    Resto resto[RESTOS_SITIO];
} g_sitio[SITES_MAX];

// La matriz de algo de largo x ancho m (a lo largo de su X y de su Z) en (x, z) con el giro yaw, apoyado en el suelo: con
// la pendiente de las cuatro puntas (hasta NG_INCLINA_MAX) y hundido hundir m. Sus ejes, a mano: su X, la del giro sobre
// el suelo; su Y, la normal del suelo; su Z, la que cierra (como MatrixRotateY con la inclinacion).
static Matrix apoyar(const Terrain *t, float x, float z, float yaw, float largo, float ancho, float hundir) {
    float ex = cosf(yaw), ez = -sinf(yaw), fx = sinf(yaw), fz = cosf(yaw); // su X y su Z en el suelo
    float hl = 0.5f * largo, ha = 0.5f * ancho;
    float sx = (terrain_height(t, x + ex * hl, z + ez * hl) - terrain_height(t, x - ex * hl, z - ez * hl)) / largo;
    float sz = (terrain_height(t, x + fx * ha, z + fz * ha) - terrain_height(t, x - fx * ha, z - fz * ha)) / ancho;
    float gx = sx * ex + sz * fx, gz = sx * ez + sz * fz, g = sqrtf(gx * gx + gz * gz), tope = tanf(NG_INCLINA_MAX);
    if (g > tope) gx *= tope / g, gz *= tope / g;
    Vector3 n = Vector3Normalize((Vector3){ -gx, 1.0f, -gz });
    Vector3 ax = { ex, 0.0f, ez };
    ax = Vector3Normalize(Vector3Subtract(ax, Vector3Scale(n, Vector3DotProduct(ax, n))));
    Vector3 az = Vector3CrossProduct(ax, n);
    float y = terrain_height(t, x, z) - hundir;
    return (Matrix){ ax.x, n.x, az.x, x, ax.y, n.y, az.y, y, ax.z, n.z, az.z, z, 0.0f, 0.0f, 0.0f, 1.0f };
}

// El medio largo y el medio ancho de it (su caja), o los de respaldo.
static void medidas(Props *props, const InvItem *it, float *largo, float *ancho) {
    BoundingBox b;
    if (it && props_model_box(props, it, &b)) *largo = b.max.x - b.min.x, *ancho = b.max.z - b.min.z;
    else *largo = 6.0f, *ancho = 3.0f;
}

static void armar_naufragio(Props *props, const Terrain *t, int i) {
    const World *w = t->world;
    const Wreck *wr = &w->wrecks[i];
    float largo, ancho, ax, az, ayaw;
    g_wreck[i].seed = w->seed, g_wreck[i].hecho = true;
    medidas(props, g_m.pieza[wr->kind], &largo, &ancho);
    g_wreck[i].pieza = apoyar(t, wr->x, wr->z, wr->yaw, largo, ancho, NG_HUNDIR);
    g_wreck[i].largo = 0.5f * largo;
    g_wreck[i].anforas = naufragio_anforas(w, wr, &ax, &az, &ayaw);
    if (g_wreck[i].anforas) {
        medidas(props, g_m.anforas, &largo, &ancho);
        g_wreck[i].pila = apoyar(t, ax, az, ayaw, largo, ancho, 0.5f * NG_HUNDIR);
    }
    g_wreck[i].restos = naufragio_restos(w, wr, g_wreck[i].resto, NAUFRAGIO_RESTOS);
}

// Los esqueletos (ESQUELETO_ID) llevan los clips del cuerpo comun (src/world/props.c, person_class): cada postura guarda su
// track (el clip congelado en su tiempo), como los soldados caidos de las tierras quemadas. Solo las de los restos
// (restos_postura): la postura de un caido de las tierras quemadas que es un esqueleto pasa a una de ellas.
static AnimTrack g_track[RESTOS_POSTURAS], g_track_sentado[RESTOS_SENTADAS];

bool ng_draw_esqueleto(Props *props, float x, float y, float z, float yaw, int postura) {
    modelos(props);
    if (!props || !g_m.esqueleto || !props_has_model(props, g_m.esqueleto)) return false;
    int po = ((postura % RESTOS_POSTURAS) + RESTOS_POSTURAS) % RESTOS_POSTURAS;
    const QuemadaPostura *post = restos_postura(po);
    AnimTrack *tr = &g_track[po];
    if (!tr->clip) tr->clip = post->clip, tr->start = -post->tiempo, tr->rate = 1.0f;
    props_draw_item_track(props, g_m.esqueleto, (Vector3){ x, y + post->sube, z }, yaw, post->clip, 0.0f, 0.0f, tr);
    return true;
}

// Lo que ocupa un esqueleto tendido en cada postura, a yaw 0 y desde su origen (de sus huesos, una vez): el medio del cuerpo
// y hacia donde queda la cabeza vista desde los pies (como el yaw del mundo: (sin, cos)). El medio, entre los talones (10 cm
// detras de los tobillos) y la coronilla (20 cm mas alla del hueso de la cabeza): 1,7 m de punta a punta.
static struct {
    bool hecho, ok;
    float mx, mz, a;
} g_tendido[RESTOS_POSTURAS];

static bool tendido(Props *props, int po) {
    if (g_tendido[po].hecho) return g_tendido[po].ok;
    g_tendido[po].hecho = true;
    const QuemadaPostura *post = restos_postura(po);
    AnimTrack tr = { 0 };
    tr.clip = post->clip, tr.start = -post->tiempo, tr.rate = 1.0f;
    Vector3 o = { 0.0f, post->sube, 0.0f }, h, fl, fr;
    if (!props_bone_point(props, g_m.esqueleto, o, 0.0f, &tr, 0.0f, "head", &h) || !props_bone_point(props, g_m.esqueleto, o, 0.0f, &tr, 0.0f, "foot_l", &fl) ||
        !props_bone_point(props, g_m.esqueleto, o, 0.0f, &tr, 0.0f, "foot_r", &fr))
        return false;
    float px = (fl.x + fr.x) * 0.5f, pz = (fl.z + fr.z) * 0.5f, a = atan2f(h.x - px, h.z - pz);
    g_tendido[po].mx = (h.x + px) * 0.5f + sinf(a) * 0.05f, g_tendido[po].mz = (h.z + pz) * 0.5f + cosf(a) * 0.05f;
    g_tendido[po].a = a, g_tendido[po].ok = true;
    return true;
}

bool ng_draw_esqueleto_tendido(Props *props, float x, float y, float z, float yaw, int postura) {
    modelos(props);
    if (!props || !g_m.esqueleto || !props_has_model(props, g_m.esqueleto)) return false;
    int po = ((postura % RESTOS_POSTURAS) + RESTOS_POSTURAS) % RESTOS_POSTURAS;
    if (!tendido(props, po)) return ng_draw_esqueleto(props, x, y, z, yaw, po);
    // El modelo, girado para que de los pies a la cabeza quede hacia yaw, y corrido para que su medio caiga en (x, z).
    float giro = yaw - g_tendido[po].a, c = cosf(giro), s = sinf(giro);
    float ox = g_tendido[po].mx * c + g_tendido[po].mz * s, oz = -g_tendido[po].mx * s + g_tendido[po].mz * c;
    return ng_draw_esqueleto(props, x - ox, y, z - oz, giro, po);
}

bool ng_draw_esqueleto_sentado(Props *props, float x, float y, float z, float yaw, RestosSentada s) {
    modelos(props);
    if (!props || !g_m.esqueleto || !props_has_model(props, g_m.esqueleto)) return false;
    int k = s >= 0 && s < RESTOS_SENTADAS ? (int)s : 0;
    const QuemadaPostura *post = restos_sentada((RestosSentada)k);
    AnimTrack *tr = &g_track_sentado[k];
    if (!tr->clip) tr->clip = post->clip, tr->start = -post->tiempo, tr->rate = 1.0f;
    // Su frente (+X del modelo) hacia yaw: el giro del modelo suma al angulo (sin, cos) del mundo, y +X esta en PI/2.
    props_draw_item_track(props, g_m.esqueleto, (Vector3){ x, y + post->sube, z }, yaw - 0.5f * PI, post->clip, 0.0f, 0.0f, tr);
    return true;
}

// Un resto de un naufragio: el primero, a veces (uno de cada tres naufragios), sobre las tablas de la nave (el modelo del
// usuario, con su esqueleto y su casco); los demas, en el suelo.
static void dibujar_resto(Props *props, const Terrain *t, const Resto *r, bool tablas) {
    if (tablas && g_m.tablas && props_has_model(props, g_m.tablas)) {
        float largo, ancho;
        medidas(props, g_m.tablas, &largo, &ancho);
        props_draw_item_matrix(props, g_m.tablas, apoyar(t, r->x, r->z, r->yaw, largo, ancho, 0.05f));
        return;
    }
    ng_draw_esqueleto(props, r->x, terrain_height(t, r->x, r->z), r->z, r->yaw, r->postura);
}

static bool ruina(SiteKind k) { return k == SITE_RUINED_FORT || k == SITE_BURIED_CITY || k == SITE_KURGAN || k == SITE_ANCIENT_TOWN; }

void ng_draw_world(Props *props, const Terrain *t, Vector3 eye) {
    if (!props || !t || !t->world) return;
    const World *w = t->world;
    modelos(props);
    for (int i = 0; i < w->wreck_count && i < WRECKS_MAX; i++) {
        const Wreck *wr = &w->wrecks[i];
        float d = Vector2Distance((Vector2){ wr->x, wr->z }, (Vector2){ eye.x, eye.z });
        if (d > NG_VIEW) continue;
        if (!g_wreck[i].hecho || g_wreck[i].seed != w->seed) armar_naufragio(props, t, i);
        const InvItem *it = g_m.pieza[wr->kind];
        if (it && props_has_model(props, it)) props_draw_item_matrix(props, it, g_wreck[i].pieza);
        if (g_wreck[i].anforas && g_m.anforas && props_has_model(props, g_m.anforas)) props_draw_item_matrix(props, g_m.anforas, g_wreck[i].pila);
        if (d > NG_RESTOS_VIEW) continue;
        for (int k = 0; k < g_wreck[i].restos; k++) dibujar_resto(props, t, &g_wreck[i].resto[k], k == 0 && wr->seed % 3u == 0u);
    }
    for (int i = 0; i < w->site_count && i < SITES_MAX; i++) {
        const WorldSite *st = &w->sites[i];
        if (!ruina(st->kind) || Vector2Distance((Vector2){ st->x, st->z }, (Vector2){ eye.x, eye.z }) > NG_RESTOS_VIEW + 25.0f) continue;
        if (!g_sitio[i].hecho || g_sitio[i].seed != w->seed) {
            g_sitio[i].seed = w->seed, g_sitio[i].hecho = true;
            g_sitio[i].restos = restos_en_sitio(w, i, g_sitio[i].resto, RESTOS_SITIO);
        }
        for (int k = 0; k < g_sitio[i].restos; k++) {
            const Resto *r = &g_sitio[i].resto[k];
            ng_draw_esqueleto(props, r->x, terrain_height(t, r->x, r->z), r->z, r->yaw, r->postura);
        }
    }
}

// El naufragio sin registrar al alcance del jugador: a NAUFRAGIO_ALCANCE del eje de su pieza (a lo largo de su X, sin sus
// puntas). -1 si ninguno.
static int al_alcance(const GameActions *ga, const Terrain *t, const Player *p) {
    if (!t || !t->world) return -1;
    const World *w = t->world;
    int best = -1;
    float best_d = NAUFRAGIO_ALCANCE;
    for (int i = 0; i < w->wreck_count && i < WRECKS_MAX && i < 32; i++) {
        if ((ga->naufragios >> i) & 1u) continue;
        const Wreck *wr = &w->wrecks[i];
        float dx = p->pos.x - wr->x, dz = p->pos.z - wr->z;
        if (dx * dx + dz * dz > 12.0f * 12.0f) continue;
        float ex = cosf(wr->yaw), ez = -sinf(wr->yaw), medio = g_wreck[i].hecho && g_wreck[i].seed == w->seed ? g_wreck[i].largo : 3.0f;
        float a = Clamp(dx * ex + dz * ez, -fmaxf(medio - 1.5f, 0.0f), fmaxf(medio - 1.5f, 0.0f));
        float d = sqrtf((dx - ex * a) * (dx - ex * a) + (dz - ez * a) * (dz - ez * a));
        if (d < best_d) best_d = d, best = i;
    }
    return best;
}

// Lo que se encontro, en medio de la frase: «plata (9), anillo de oro, ámbar (2)», con la primera letra de cada uno en
// minuscula (tambien las con tilde, en UTF-8).
static void lista_botin(const Props *props, const CaveLoot *b, int n, char *out, size_t len) {
    size_t at = 0;
    out[0] = '\0';
    for (int k = 0; k < n && at + 1 < len; k++) {
        const InvItem *it = props && props->inv ? inventory_find(props->inv, b[k].id) : NULL;
        const char *nombre = it ? T(it->name) : b[k].id;
        size_t de = at + (k ? 2 : 0);
        int w = b[k].count > 1 ? snprintf(out + at, len - at, "%s%s (%d)", k ? ", " : "", nombre, b[k].count)
                               : snprintf(out + at, len - at, "%s%s", k ? ", " : "", nombre);
        if (w < 0 || (size_t)w >= len - at) { // no entra: hasta el anterior
            out[at] = '\0';
            break;
        }
        unsigned char *c = (unsigned char *)out + de;
        if (c[0] >= 'A' && c[0] <= 'Z') c[0] = (unsigned char)(c[0] + 32);
        else if (c[0] == 0xC3 && c[1] >= 0x80 && c[1] <= 0x9E && c[1] != 0x97) c[1] = (unsigned char)(c[1] + 0x20);
        at += (size_t)w;
    }
}

bool ng_try_search(GameActions *ga, const Props *props, const Terrain *t, const Player *p, char *log, size_t len) {
    int i = al_alcance(ga, t, p);
    if (i < 0) return false;
    const Wreck *wr = &t->world->wrecks[i];
    CaveLoot b[NAUFRAGIO_BOTIN];
    LootItem rest[NAUFRAGIO_BOTIN];
    int n = naufragio_botin(t->world, wr, b, NAUFRAGIO_BOTIN), left = 0;
    ga->naufragios |= 1u << i;
    for (int k = 0; k < n; k++) {
        float cond = !strncmp(b[k].id, "arma.", 5) || !strncmp(b[k].id, "armadura.", 9) ? 0.6f : 1.0f; // del agua y la sal
        int put = ig_store(ga, props, p, b[k].id, b[k].count, cond);
        if (put < b[k].count) rest[left++] = (LootItem){ b[k].id, b[k].count - put, cond };
    }
    if (left) ig_drop_loot(ga, p->pos, rest, left);
    char lista[192];
    lista_botin(props, b, n, lista, sizeof(lista));
    snprintf(log, len, left ? T("Registras el naufragio: %s. Lo que no cabe queda a tus pies.") : T("Registras el naufragio: %s."), lista);
    TraceLog(LOG_INFO, "NAUFRAGIO %d: registrado (%d cosas, %d quedan en la bolsa)", i, n, left);
    return true;
}

void ng_update(const Terrain *t, const Player *p, MemoryMap *mem, char *log, size_t len) {
    if (!t || !t->world || !mem) return;
    const World *w = t->world;
    for (int i = 0; i < w->wreck_count; i++) {
        const Wreck *wr = &w->wrecks[i];
        float dx = wr->x - p->pos.x, dz = wr->z - p->pos.z;
        if (dx * dx + dz * dz > NG_DESCUBRE * NG_DESCUBRE) continue;
        bool marked = false;
        for (int m = 0; m < mem->marker_count && !marked; m++)
            marked = (mem->markers[m].x - wr->x) * (mem->markers[m].x - wr->x) + (mem->markers[m].z - wr->z) * (mem->markers[m].z - wr->z) < 30.0f * 30.0f;
        if (marked || memmap_add_marker(mem, wr->x, wr->z, MARKER_INTEREST, 30.0f) < 0) continue;
        snprintf(log, len, "%s", T("Los restos de un naufragio en la orilla: los marcas en tu mapa (M). F para registrarlos."));
    }
}

void ng_draw_hud(const GameActions *ga, const Terrain *t, const Player *p, int w, int h) {
    if (al_alcance(ga, t, p) < 0) return;
    ui_text_centered(T("F: registrar el naufragio"), w / 2, h - 96, 10, UI_GOLD);
}
