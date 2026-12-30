// SCAVENGERS THRIVE - THEY COME FROM THE STEPPES (nombre interno: estepa).
//
// El mundo se dibuja en una textura de baja resolucion (640x360) que luego
// se escala sin suavizado: es el look pixel/low-res y, a la vez, la mayor
// optimizacion de rendimiento en moviles (9 veces menos pixeles que 1080p).
//
// Uso de escritorio:  estepa [--screenshot salida.png] [--frames N] [--sin-teclado] [--galeria]
//                     [--dia N] [--minuto M] [--pos X Z] [--trampa hielo|nieve|arena|rescate|hundido|nado|agujero|tiburon|mordida]
// --galeria muestra todos los objetos del inventario de assets (modelos o marcadores).
// --ver <id> muestra de cerca un objeto del inventario, en la galeria, con el jugador al lado (la
// tuberia de modelos, tools/modelos: revisar uno recien importado). Un casco (armadura.casco.*), puesto en la
// cabeza del maniqui (el cuerpo comun, u otro con --cuerpo <id>), en su anclaje GEAR_HEAD y con la pose idle.
// --desde frente|tres_cuartos|lado|atras: de donde mira la camara de --ver (el modelo mira a +X).
// --edificios tipo[:region] muestra las variantes del kit de edificios (src/sim/buildkit.h): casa,
// palacio, fundicion, cuartel, carpinteria, granero, templo, carreta, muralla, torre, puerta, las
// ruinas (fortaleza, enterrada) o las obras de la tribu (refugio, empalizada, muro, horno,
// horno_fundicion, atalaya, corral, taller, tienda, escombros, cenizas); de cada region o de una.
// --formaciones desierto|hielo|costa muestra las cuatro variantes de las formaciones de voxeles del paisaje
// (src/world/voxstruct.c): farallones, hongos y arcos de arenisca y la creta; los bloques de hielo del glaciar y los
// tempanos; los basaltos, los farallones del mar y los cantos rodados.
// --dia y --minuto ponen el reloj (minutos desde el amanecer), p. ej. para ver la noche.
// --pos lleva al jugador a otro lugar del mundo (p. ej. a la cordillera).
// --trampa arranca en un peligro con su minijuego (prueba).
// --enemigos bandidos|culto|lobos|arqueros los pone delante; --heridas hiere al jugador y a la tribu;
// --apuntar empuña el arco tenso (pruebas).
// --manos escudo|espada|nada: la espada enfundada con el escudo en el brazo, el escudo a la espalda
// con la espada en la mano, o todo guardado (como pulsar 1, 2 o enfundar todo; prueba de los botones).
// --cubierto: junto al obstaculo mas cercano (un tronco, una roca, una peña), a cubierto (C).
// --sin-teclado simula un dispositivo Android sin teclado (prueba del aviso).
// --sin-shader dibuja el agua y el suelo sin sus shaders, como si no compilaran (prueba del respaldo).
#include <math.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>

#include "game/actions_game.h"
#include "game/audio_game.h"
#include "game/combat_game.h"
#include "game/cave_game.h"
#include "game/cave_props.h"
#include "game/cave_scene.h"
#include "game/disasters_game.h"
#include "game/fauna_game.h"
#include "game/inventory_game.h"
#include "game/save_game.h"
#include "game/settings.h"
#include "game/camp_game.h"
#include "game/place_game.h"
#include "game/talents_game.h"
#include "game/travel_game.h"
#include "game/trade_game.h"
#include "game/forge_game.h"
#include "game/city_game.h"
#include "game/apparel_game.h"
#include "game/botes_game.h"
#include "game/quemadas_game.h"
#include "game/naufragios_game.h"
#include "game/leyendas_game.h"
#include "game/water_game.h"
#include "game/world_game.h"
#include "game/title_menu.h"
#include "game/title_scene.h"
#include "game/hazards_game.h"
#include "game/player.h"
#include "platform.h"
#include "raylib.h"
#include "raymath.h"
#include "sim/anim_index.h"
#include "sim/champion.h"
#include "sim/climate.h"
#include "sim/camview.h"
#include "sim/clock.h"
#include "sim/flora.h"
#include "sim/inventory.h"
#include "sim/loadout.h"
#include "sim/memory_map.h"
#include "sim/navega.h"
#include "sim/quemadas.h"
#include "sim/troop.h"
#include "ui/minimap.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "world/camp.h"
#include "world/hearth.h"
#include "world/model_light.h"
#include "world/perf.h"
#include "game/death_game.h"
#include "game/hud_game.h"
#include "game/fx_game.h"
#include "game/nav_game.h"
#include "world/gallery.h"
#include "world/sky.h"
#include "world/clouds.h"
#include "world/voxstruct.h"
#include "game/input.h"
#include "rlgl.h"
#include "world/weather.h"
#include "sim/decor.h"
#include "world/decor_draw.h"
#include "world/terrain.h"
#include "world/trees.h"
#include "world/vegetation.h"
#include "world/worldview.h"
#include "sim/lang.h"

#ifndef ESTEPA_VERSION
#define ESTEPA_VERSION "dev"
#endif
#ifndef ESTEPA_BUILD_CODE
#define ESTEPA_BUILD_CODE 0
#endif

#define VIRTUAL_W 640
#define VIRTUAL_H 360
#define WORLD_SEED 1206u // ano de la fundacion del Imperio mongol: el mundo de las pruebas (--semilla cambia)
#define MINIMAP_RADIUS 50

static MemoryMap g_memory;
static Inventory g_inventory; // assets/inventario.tsv: lo usan las acciones y los objetos del mundo
static Props g_props;
static GameActions g_actions;
static Hazards g_hazards;   // frio, barro, hielo, socavones y rescates
static Combat g_combat;     // salud, heridas, enemigos y combate
static Disasters g_dz; // fuego, rayos y lluvia torrencial
static Climate g_climate;   // clima del cuadro anterior (lo usan los peligros)

// La camara orbita al jugador. N cambia de vista (src/sim/camview.h): cerca, sobre el hombro (la de serie),
// a media distancia y lejos; la rueda acerca y aleja, y el arrastre con el boton derecho la inclina.
typedef struct {
    float yaw, pitch, dist;
    CamView view;
    float want_pitch, want_dist; // adonde llegan, suaves, al cambiar de vista o con la rueda
    float lift;                  // el punto que mira, sobre los ojos (el de la vista)
    float eye;                   // la altura de los ojos, suave (agacharse no salta)
    float ride;                  // 0 a pie, 1 a caballo: mas alto y mas lejos
    float ride_lift;             // m: lo que sube el jinete (player.draw_lift a caballo), suave
    float bump;                  // rad: lo que sube sobre una obra que tiene detras (una yurta, una tienda)
} CameraRig;

#define RIDE_LIFT 1.1f // m: lo que sube el jinete (player.draw_lift a caballo)

static bool g_decor_census; // --censo-decorado
static bool g_no_decor; // --sin-decorado: sin el decorado de OpenGameArt (para comparar antes y despues)
static bool g_perf;     // --perf: al terminar la captura, lo que tardo cada parte del cuadro (src/world/perf.h)
static float g_drone; // --dron: la camara a tantos metros (pruebas y capturas de una ciudad entera)

// La base de los fuegos de hearth.c (el campamento, las ciudades, las tribus, las leyendas, las cuevas) con el modelo de
// la fogata del inventario, a la escala de cada fuego y girada segun su semilla: hearth_set_base. false sin modelo.
static bool fire_base_model(Vector3 pos, float s, uint32_t seed) {
    static const InvItem *fogata;
    if (!fogata) fogata = inventory_find(&g_inventory, "estructura.campamento.fogata");
    if (!fogata) return false;
    Matrix m = MatrixMultiply(MatrixMultiply(MatrixScale(s, s, s), MatrixRotateY((float)(seed % 360u) * DEG2RAD)),
                              MatrixTranslate(pos.x, pos.y, pos.z));
    return props_draw_item_matrix(&g_props, fogata, m);
}

// La vista v: la camara va hacia sus medidas (snap: llega ya, al empezar).
static void camera_set_view(CameraRig *rig, CamView v, bool snap) {
    const CamPreset *c = camview_preset(v);
    rig->view = v, rig->want_pitch = c->pitch, rig->want_dist = c->dist;
    if (snap) rig->pitch = c->pitch, rig->dist = c->dist, rig->lift = c->lift;
}

static void camera_input(CameraRig *rig, float dt) {
    // Orbita: Q/E o arrastre con boton derecho (sin arrastrar, el derecho cubre); rueda para el zoom.
    // Con Ctrl, Q/E cambian de objetivo en combate (KA_TARGET_LEFT/RIGHT): la camara no gira.
    if (IsKeyDown(KEY_Q) && !input_ctrl()) rig->yaw += 1.8f * dt;
    if (IsKeyDown(KEY_E) && !input_ctrl()) rig->yaw -= 1.8f * dt;
    float dx, dy;
    if (input_right_drag(&dx, &dy)) {
        rig->yaw -= dx * 0.006f;
        rig->pitch = rig->want_pitch = Clamp(rig->pitch + dy * 0.004f, 0.05f, 1.25f);
    }
    rig->want_dist = Clamp(rig->want_dist - GetMouseWheelMove() * 0.8f, CAMVIEW_DIST_MIN, CAMVIEW_DIST_MAX);
    if (g_drone > 0.0f) rig->want_dist = g_drone;
    float k = 1.0f - expf(-10.0f * dt); // en un cuarto de segundo
    rig->pitch += (rig->want_pitch - rig->pitch) * k;
    rig->dist += (rig->want_dist - rig->dist) * k;
    rig->lift += (camview_preset(rig->view)->lift - rig->lift) * k;
    if (g_drone > 0.0f) rig->dist = g_drone;
}

// ¿q esta adentro de la yurta del campamento inicial en y (de 2,25 m de radio: la pared de 1,5 m y el techo hasta
// 2,6 m en el centro), o de la estructura pr del inventario (una caja de sus medidas, con su yaw)? Sin mirar el alto
// (flat), solo la planta.
static bool in_yurt(Vector3 y, Vector3 q, bool flat) {
    float r = sqrtf((q.x - y.x) * (q.x - y.x) + (q.z - y.z) * (q.z - y.z));
    return r < 2.25f && (flat || (q.y > y.y - 0.5f && q.y < y.y + 2.6f - 1.1f * r / 2.25f));
}
static bool in_prop(const Prop *pr, Vector3 q, bool flat) {
    const InvItem *it = pr->item;
    float dx = q.x - pr->pos.x, dz = q.z - pr->pos.z;
    float c = cosf(pr->yaw), s = sinf(pr->yaw);
    float lx = dx * c - dz * s, lz = dx * s + dz * c; // al espacio del modelo (el largo en x, el ancho en z)
    return fabsf(lx) < it->l * 0.5f && fabsf(lz) < it->w * 0.5f && (flat || (q.y > pr->pos.y - 0.5f && q.y < pr->pos.y + it->h));
}


// Lo que puede tapar la camara en este cuadro: las yurtas del campamento inicial, las estructuras del inventario
// puestas en el mundo a menos de 25 m del jugador (salvo la que lo tiene adentro: se puede entrar en una yurta, y la
// camara no la puede esquivar; lo bajo, de menos de 1 m, no tapa) y los edificios, las ruinas y las formaciones de
// voxeles dibujados cerca (src/world/voxstruct.h: las ciudades, las aldeas, los campamentos de las tribus).
#define BLOCKERS_MAX 24
typedef struct {
    Vector3 yurt[CAMP_MAX_YURTS];
    const Prop *prop[BLOCKERS_MAX];
    int ny, np;
    Vector3 who;
    bool vox;
} Blockers;

static void blockers_near(Blockers *b, const Camp *camp, const Props *props, Vector3 who) {
    b->ny = b->np = 0;
    b->who = who;
    b->vox = voxs_near_count() > 0;
    for (int i = 0; i < camp->yurt_count; i++)
        if (!in_yurt(camp->yurts[i], who, true)) b->yurt[b->ny++] = camp->yurts[i];
    for (int i = 0; i < props->count && b->np < BLOCKERS_MAX; i++) {
        const Prop *pr = &props->items[i];
        float dx = pr->pos.x - who.x, dz = pr->pos.z - who.z;
        if (pr->flying || pr->item->h < 1.0f || dx * dx + dz * dz > 25.0f * 25.0f || strncmp(pr->item->id, "estructura.", 11) != 0) continue;
        if (!strcmp(pr->item->id, "estructura.campamento.corral")) continue; // su cerca choca tramo a tramo (collide_player)
        if (!in_prop(pr, who, true)) b->prop[b->np++] = pr;
    }
}

static bool structure_at(const Blockers *b, Vector3 q) {
    for (int i = 0; i < b->ny; i++)
        if (in_yurt(b->yurt[i], q, false)) return true;
    for (int i = 0; i < b->np; i++)
        if (in_prop(b->prop[i], q, false)) return true;
    return b->vox && voxs_solid_at(q, b->who);
}

// Las colisiones del jugador (y su montura): barre y desliza (src/sim/sweep.h; docs/PLAN_MOTOR_PRESTADO.md, paso 4).
// - Lo que esta en el suelo (los troncos, las rocas que no se trepan, el decorado: terrain_obstacles) y el campamento
//   inicial (v0.15.2: el tronco de sus pinos, sus yurtas, el fogon y sus cosas de 50 cm o mas, la caja de sus medidas
//   con su giro) son formas en la planta: el paso no los atraviesa aunque vaya al galope, y sigue a lo largo de lo
//   que toca. A una yurta no se entra desde afuera; las hierbas, los pastos y las matas se atraviesan (v0.15.3).
// - Las obras (los edificios, las ruinas y las formaciones de voxeles dibujadas cerca, y las estructuras del
//   campamento) solo se preguntan punto por punto (obra_solid): a la altura de las rodillas y del pecho, el frente del
//   cuerpo a un radio; al chocar, sigue a lo largo de la pared, o se queda.
typedef struct {
    const Blockers *b;
    Vector3 from;
} ObraCtx;

static bool obra_solid(void *ctx, float x, float z) {
    const ObraCtx *o = ctx;
    Vector3 q = { x, o->from.y, z };
    for (int i = 0; i < o->b->np; i++)
        if (in_prop(o->b->prop[i], q, true) && !in_prop(o->b->prop[i], o->from, true)) return true;
    for (int k = 0; o->b->vox && k < 2; k++) {
        float lift = k ? 1.3f : 0.5f;
        if (voxs_solid_at((Vector3){ x, o->from.y + lift, z }, (Vector3){ o->from.x, o->from.y + lift, o->from.z })) return true;
    }
    return false;
}

// El suelo de los pies (props_set_ground): afuera, el terreno; adentro de una cueva, su piso.
static bool feet_world(void *ctx, float x, float z, float *y) {
    *y = terrain_height((const Terrain *)ctx, x, z);
    return true;
}
static bool feet_cave(void *ctx, float x, float z, float *y) {
    (void)ctx;
    return cv_floor(x, z, y);
}

#define COLLIDE_SHAPES 192
static void collide_player(const Terrain *t, const Camp *camp, Vector3 from, Player *p, bool mounted) {
    float radius = mounted ? 0.55f : 0.35f, reach = p->grounded ? 0.5f : 1.9f; // saltando, se trepa una roca
    float dx = p->pos.x - from.x, dz = p->pos.z - from.z, range = sqrtf(dx * dx + dz * dz) + radius + 1.0f;
    SweepShape sh[COLLIDE_SHAPES];
    int n = terrain_obstacles(t, from.x, from.z, from.y, range, reach, sh, COLLIDE_SHAPES);
    for (int i = 0; i < camp->tree_count && n < COLLIDE_SHAPES; i++) {
        float r = 0.3f + 0.05f * camp->tree_h[i];
        if (Vector2Distance((Vector2){ camp->trees[i].x, camp->trees[i].z }, (Vector2){ from.x, from.z }) < range + r)
            sh[n++] = (SweepShape){ SWEEP_CIRCLE, camp->trees[i].x, camp->trees[i].z, 1.0f, 0.0f, 0.0f, 0.0f, r };
    }
    for (int i = 0; i < camp->yurt_count && n < COLLIDE_SHAPES; i++)
        if (!in_yurt(camp->yurts[i], from, true) &&
            Vector2Distance((Vector2){ camp->yurts[i].x, camp->yurts[i].z }, (Vector2){ from.x, from.z }) < range + 2.25f)
            sh[n++] = (SweepShape){ SWEEP_CIRCLE, camp->yurts[i].x, camp->yurts[i].z, 1.0f, 0.0f, 0.0f, 0.0f, 2.25f };
    if (n < COLLIDE_SHAPES && Vector2Distance((Vector2){ camp->fire.x, camp->fire.z }, (Vector2){ from.x, from.z }) < range + 0.5f)
        sh[n++] = (SweepShape){ SWEEP_CIRCLE, camp->fire.x, camp->fire.z, 1.0f, 0.0f, 0.0f, 0.0f, 0.5f };
    for (int i = 0; i < g_props.count && n < COLLIDE_SHAPES; i++) {
        const Prop *pr = &g_props.items[i];
        float ex = pr->pos.x - from.x, ez = pr->pos.z - from.z, far = range + 0.5f * (pr->item->l + pr->item->w);
        if (pr->flying || pr->item->h < 0.5f || !strncmp(pr->item->id, "estructura.", 11) || ex * ex + ez * ez > far * far ||
            !strncmp(pr->item->id, "mapa.vegetacion.", 16)) // la hierba alta y las matas se atraviesan (v0.15.3)
            continue;
        sh[n++] = (SweepShape){ SWEEP_BOX, pr->pos.x, pr->pos.z, cosf(pr->yaw), -sinf(pr->yaw), pr->item->l * 0.5f, pr->item->w * 0.5f, 0.0f };
    }
    int npens; // los corrales (v0.22.0): la cerca choca de los dos lados, tramo a tramo; la tranquera se cruza
    const AnimalPen *pens = fg_pens(&npens);
    for (int k = 0; k < npens; k++) {
        float w[PEN_WALLS][4], c = cosf(pens[k].yaw), s = sinf(pens[k].yaw);
        int nw = animal_pen_walls(&pens[k], w);
        for (int j = 0; j < nw && n < COLLIDE_SHAPES; j++)
            if (Vector2Distance((Vector2){ w[j][0], w[j][1] }, (Vector2){ from.x, from.z }) < range + w[j][2] + w[j][3])
                sh[n++] = (SweepShape){ SWEEP_BOX, w[j][0], w[j][1], c, -s, w[j][2], w[j][3], 0.0f };
    }
    float x = from.x, z = from.z;
    sweep_move(sh, n, radius, &x, &z, dx, dz);
    // Las obras, por el mismo camino; si lo frenaron y lo corrieron, que no quede metido en lo de antes.
    Blockers b;
    if (x != from.x || z != from.z) blockers_near(&b, camp, &g_props, from);
    else b.np = 0, b.vox = false;
    if (b.np || b.vox) {
        ObraCtx ctx = { &b, from };
        float ox = from.x, oz = from.z;
        if (sweep_move_field(obra_solid, &ctx, radius, &ox, &oz, x - from.x, z - from.z)) {
            x = ox, z = oz;
            sweep_move(sh, n, radius, &x, &z, 0.0f, 0.0f);
        }
    }
    p->pos.x = x, p->pos.z = z;
    if (p->grounded) p->pos.y = terrain_ground(t, p->pos.x, p->pos.z, p->pos.y, 0.5f);
}

// ¿El brazo de la camara (del jugador a ella) cruza una obra?
static bool arm_blocked(const Blockers *b, Vector3 target, Vector3 cam) {
    if (!b->ny && !b->np && !b->vox) return false;
    for (int k = 1; k <= 16; k++)
        if (structure_at(b, Vector3Lerp(target, cam, (float)k / 16.0f))) return true;
    return false;
}

static Vector3 camera_at(Vector3 target, float yaw, float pitch, float dist) {
    Vector3 back = { -sinf(yaw) * cosf(pitch), sinf(pitch), -cosf(yaw) * cosf(pitch) };
    return Vector3Add(target, Vector3Scale(back, dist));
}

// La camara no se mete adentro de una obra: del jugador hacia la camara, si el brazo cruza una, la camara queda
// antes (si subir por encima no alcanzo: camera_update).
static void camera_clear_structures(const Blockers *b, Vector3 target, Vector3 *cam) {
    Vector3 from = target, to = *cam;
    for (int k = 1; k <= 24 && (b->ny || b->np || b->vox); k++)
        if (structure_at(b, Vector3Lerp(from, to, (float)k / 24.0f))) {
            *cam = Vector3Lerp(from, to, fmaxf((float)(k - 1) / 24.0f - 0.04f, 0.08f)); // un poco antes de la pared
            return;
        }
}

static void camera_update(CameraRig *rig, Camera3D *cam, const Player *p, const Terrain *t, const Camp *camp, float dt) {
    camera_input(rig, dt);
    float k = 1.0f - expf(-8.0f * dt);
    rig->eye += (player_eye_height(p) - rig->eye) * k;
    rig->ride += ((p->draw_lift > 0.0f ? 1.0f : 0.0f) - rig->ride) * k;
    if (p->draw_lift > 0.0f) rig->ride_lift += (p->draw_lift - rig->ride_lift) * k; // en el elefante, mas arriba
    float dist = rig->dist + rig->ride * CAMVIEW_MOUNTED;

    Vector3 target = { p->pos.x, p->pos.y + rig->eye + rig->lift + rig->ride * rig->ride_lift, p->pos.z };
    // Con una obra detras (una yurta, una tienda), la camara sube por encima antes que meterse adentro o pegarse a la
    // nuca: la menor inclinacion de mas que deja libre el brazo; sube rapido y baja suave.
    Blockers blk;
    blockers_near(&blk, camp, &g_props, target);
    float need = 0.0f;
    while (need < 1.2f && arm_blocked(&blk, target, camera_at(target, rig->yaw, rig->pitch + need, dist))) need += 0.15f;
    rig->bump += (need - rig->bump) * (need > rig->bump ? 1.0f - expf(-14.0f * dt) : 1.0f - expf(-3.0f * dt));
    float pitch = fminf(rig->pitch + rig->bump, 1.35f);
    Vector3 back = { -sinf(rig->yaw) * cosf(pitch), sinf(pitch), -cosf(rig->yaw) * cosf(pitch) };
    cam->position = Vector3Add(target, Vector3Scale(back, dist));
    // Nunca bajo el suelo (las laderas, los muros): la camara sube sobre el terreno que tenga
    // detras y en el brazo que la une al jugador.
    float floor_y = -1e9f;
    for (int k = 1; k <= 4; k++) {
        Vector3 q = Vector3Add(target, Vector3Scale(back, dist * k / 4.0f));
        floor_y = fmaxf(floor_y, terrain_height(t, q.x, q.z) + 1.2f * k / 4.0f);
    }
    if (cam->position.y < floor_y) cam->position.y = floor_y;
    wd_camera_clear(t, target, &cam->position); // ni adentro del peñasco de una cueva
    camera_clear_structures(&blk, target, &cam->position); // ni de una yurta
    cam->target = target;
}

// Integrantes de ejemplo para la tropa inicial.
static void seed_troop(Troop *t) {
    int lt = troop_recruit(t, "Subotai", TRAIT_LOYALIST);
    troop_assign_role(t, lt, ROLE_LIEUTENANT);
    troop_assign_role(t, troop_recruit(t, "Borte", TRAIT_MERCIFUL | TRAIT_DEVOUT), ROLE_HEALER);
    troop_assign_role(t, troop_recruit(t, "Jebe", TRAIT_BLOODTHIRSTY), ROLE_HUNTER);
    troop_assign_role(t, troop_recruit(t, "Khasar", TRAIT_AMBITIOUS), ROLE_SCOUT);
    troop_assign_role(t, troop_recruit(t, "Temulun", 0), ROLE_COOK);
    troop_assign_role(t, troop_recruit(t, "Ulagan", TRAIT_DEVOUT), ROLE_DRUID);   // tatua y encanta
    troop_assign_role(t, troop_recruit(t, "Altani", 0), ROLE_GOLDSMITH);          // hace joyas
    troop_take_prisoner(t, T("Explorador enemigo"), 0);
    for (int i = 0; i < t->count; i++) { // cada uno con su mochila; el lugarteniente y el cazador, una mediana
        Member *m = &t->members[i];
        if (m->status != STATUS_ACTIVE) continue;
        m->pack = m->role == ROLE_LIEUTENANT || m->role == ROLE_HUNTER ? PACK_MEDIUM : PACK_SMALL;
        bag_init_pack(&m->bag, (PackSize)m->pack);
    }
}

static int first_with_status(const Troop *t, MemberStatus s, int skip_lieutenant) {
    for (int i = t->count - 1; i >= 0; i--) {
        const Member *m = &t->members[i];
        if (m->status == s && !(skip_lieutenant && m->role == ROLE_LIEUTENANT)) return m->id;
    }
    return -1;
}

// Un encuentro con un gran guerrero: se une a la tropa o llega como prisionero.
static int meet_champion(Troop *t, Rng *rng, MemberStatus status, char *log, size_t log_len) {
    Champion c;
    champion_generate(&c, rng);
    int id = troop_add_champion(t, &c, status);
    if (id >= 0) {
        snprintf(log, log_len, status == STATUS_ACTIVE ? T("Un gran guerrero se une: %s, %s.")
                                                       : T("Capturaste a un gran guerrero: %s, %s."),
                 c.name, T(c.epithet));
    }
    return id;
}

// Teclas de prueba para la politica del campamento (solo Fase 0).
static void debug_camp_actions(Troop *t, Rng *rng, float *world_time, int *last_champion, char *log,
                               size_t log_len) {
    static const char *names[] = { "Arslan", "Toregene", "Chilaun", "Mukhali", "Sorghaghtani", "Bo'orchu" };
    int champ = -1;
    if (input_ctrl()) return; // Ctrl+1..3: las habilidades activas
    if (IsKeyPressed(KEY_ONE)) {
        // Por azar, quien se acerca puede ser un gran guerrero.
        if (champion_appears(rng, CHAMPION_DEFAULT_CHANCE)) {
            champ = meet_champion(t, rng, STATUS_ACTIVE, log, log_len);
        } else {
            unsigned traits = 1u << rng_range(rng, 5);
            troop_recruit(t, names[rng_range(rng, 6)], traits);
            snprintf(log, log_len, "%s", T("Reclutaste un nuevo guerrero."));
        }
    } else if (IsKeyPressed(KEY_TWO)) {
        if (champion_appears(rng, CHAMPION_DEFAULT_CHANCE)) {
            champ = meet_champion(t, rng, STATUS_PRISONER, log, log_len);
        } else {
            troop_take_prisoner(t, T("Cautivo"), 0);
            snprintf(log, log_len, "%s", T("Tomaste un prisionero."));
        }
    } else if (IsKeyPressed(KEY_EIGHT)) {
        champ = meet_champion(t, rng, STATUS_ACTIVE, log, log_len); // prueba: fuerza el encuentro
    } else if (IsKeyPressed(KEY_THREE)) {
        int id = first_with_status(t, STATUS_PRISONER, 0);
        if (id >= 0 && troop_execute(t, id)) snprintf(log, log_len, "%s", T("Ejecutaste a un prisionero."));
    } else if (IsKeyPressed(KEY_FOUR)) {
        int id = first_with_status(t, STATUS_ACTIVE, 1);
        if (id >= 0 && troop_execute(t, id)) snprintf(log, log_len, "%s", T("Ejecutaste a uno de los tuyos."));
    } else if (IsKeyPressed(KEY_FIVE)) {
        int id = first_with_status(t, STATUS_ACTIVE, 1);
        if (id >= 0 && troop_banish(t, id)) snprintf(log, log_len, "%s", T("Desterraste a un integrante."));
    } else if (IsKeyPressed(KEY_SIX)) {
        troop_share_loot(t);
        snprintf(log, log_len, "%s", T("Repartiste el botin."));
    } else if (IsKeyPressed(KEY_SEVEN)) {
        int id = first_with_status(t, STATUS_PRISONER, 0);
        if (id >= 0 && troop_release_prisoner(t, id)) snprintf(log, log_len, "%s", T("Liberaste a un prisionero."));
    } else if (IsKeyPressed(KEY_ENTER)) {
        *world_time = (float)clock_day(*world_time) * GAME_SECONDS_PER_DAY; // salta al amanecer siguiente
    } else if (IsKeyPressed(KEY_N) && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))) {
        *world_time += 120.0f; // adelanta dos minutos (para ver el ocaso y la noche)
    }
    if (champ >= 0) *last_champion = champ;
}

// Avanza los dias que correspondan al reloj de juego.
static void advance_days(Troop *t, Rng *rng, int *day, float world_time, const Terrain *terrain, char *log,
                         size_t log_len) {
    while (*day < clock_day(world_time)) {
        DayReport r = troop_process_day(t, rng);
        (*day)++;
        // Comida, recoleccion, efectos del campamento y trabajos de los NPCs.
        ga_new_day(&g_actions, &g_props, terrain, t, &g_memory, world_time, *day, climate_at(world_time, terrain->seed).temp_mean, log, log_len);
        hz_new_day(&g_hazards, &g_climate, &g_actions, &g_props, t, log, log_len); // las noches heladas gastan lena
        cb_new_day(&g_combat, t); // el jugador tambien descansa y sana
        fg_new_day(&g_actions, log, log_len); // el ganado se vuelve a ordeñar y se cria
        ct_new_day(&g_actions, terrain, t, *day, log, log_len); // la economia de las ciudades y el tributo
        dz_new_day(&g_dz, &g_props, &g_actions, t, g_climate.wetness > 0.4f, log, log_len); // desgaste y reparaciones
        if (r.rebellion) {
            const Member *m = troop_find(t, r.rebellion_leader);
            snprintf(log, log_len, T("Dia %d: REBELION encabezada por %s!"), *day, m ? m->name : "?");
        } else if (r.champions_deserted) {
            snprintf(log, log_len, T("Dia %d: %d desertores, %d grandes guerreros."), *day, r.deserted,
                     r.champions_deserted);
        } else if (r.deserted) {
            snprintf(log, log_len, T("Dia %d: %d desertores."), *day, r.deserted);
        }
    }
}

// El aspecto del suelo, el agua y los glaciares sigue al clima.
static void apply_climate_look(Terrain *terrain, const Climate *c) {
    TerrainLook look = {
        .greenness = c->greenness, .autumn = c->autumn, .snow_cover = c->snow_cover, .wetness = c->wetness,
        .snowline = terrain->plain + c->snowline, .glacier = c->glacier, .flood = c->water_level, .temp = c->temp_mean,
        .temp_late = c->temp_late, .melt = c->melt, .sea_ice = c->sea_ice, .floes = c->floes,
    };
    terrain_set_look(terrain, &look);
}

static void draw_champion_card(const Troop *t, int id) {
    const Champion *c = troop_champion(t, id);
    const Member *m = troop_find((Troop *)t, id);
    if (!c || !m) return;
    const int w = 380, pad = UI_PANEL_INSET + 4, x0 = (VIRTUAL_W - w) / 2, y0 = 92;
    const int x = x0 + pad, iw = w - 2 * pad;
    char story[256];
    champion_story(c, story, sizeof(story));
    // Alto segun el contenido: titulo, historia, dones, arma (si hay) y dos lineas de atributos.
    int h = 2 * pad + 30 + ui_text_wrapped_height(story, iw, 10) + 10 + 12 * (c->weapon >= 0 ? 4 : 3);
    ui_panel((Rectangle){ x0, y0, w, h }, UI_METAL_GOLD);
    int y = y0 + pad;
    ui_text(TextFormat("%s, %s", c->name, T(c->epithet)), x, y, 20, UI_GOLD_LIGHT);
    const char *st = T(status_name(m->status));
    ui_text(st, x + iw - MeasureText(st, 10), y + 6, 10, UI_BONE_DIM);
    y += 24;
    ui_divider(x, y, iw, UI_METAL_GOLD);
    y += 6;
    y += ui_text_wrapped(story, x, y, iw, 10, UI_BONE) + 4;
    ui_divider(x, y, iw, UI_METAL_GOLD);
    y += 6;
    char gifts[160] = "";
    for (int g = 0; g < GIFT_COUNT; g++) {
        if (!(c->gifts & (1u << g))) continue;
        size_t n = strlen(gifts);
        snprintf(gifts + n, sizeof(gifts) - n, "%s%s", n ? ", " : T("Dones: "), gift_name((ChampionGift)(1u << g)));
    }
    ui_text(gifts, x, y, 10, UI_TURQUOISE);
    y += 12;
    if (c->weapon >= 0) {
        ui_text(TextFormat(T("Arma: %s"), champion_weapon_name(c->weapon)), x, y, 10, UI_GOLD);
        y += 12;
    }
    const CombatStats *s = &c->stats;
    ui_text(TextFormat(T("Talla x%.2f  Rapidez x%.2f  Fuerza x%.2f  Aguante x%.2f"), s->size, s->speed, s->strength,
                       s->endurance), x, y, 10, UI_BONE_DIM);
    y += 12;
    ui_text(s->healing > 0.0f ? TextFormat(T("Puntería x%.2f  Monta x%.2f  Sanación %.0f%%"), s->aim, s->riding,
                                           s->healing * 100.0f)
                              : TextFormat(T("Puntería x%.2f  Monta x%.2f"), s->aim, s->riding),
            x, y, 10, UI_BONE_DIM);
}

// "Dia 3 · primavera · noche (8 min)": los minutos que faltan para el cambio de luz.
static const char *clock_text(float world_time) {
    int day = clock_day(world_time);
    float x = clock_seconds_into_day(world_time), light = clock_daylight_seconds(day);
    float left = x < light ? light - x : GAME_SECONDS_PER_DAY - x;
    return TextFormat(T("Día %d · %s · %s (%d min)"), day, season_name(clock_season(day)),
                      phase_name(clock_phase(world_time)), (int)ceilf(left / 60.0f));
}

// Barra del ciclo bajo el minimapa: oro la luz, lapislazuli la noche; la marca es la hora.
static void draw_clock_bar(int cx, int y, int w, float world_time) {
    int day = clock_day(world_time), x0 = cx - w / 2;
    int lw = (int)(w * clock_daylight_fraction(day) + 0.5f);
    DrawRectangle(x0 - 1, y - 1, w + 2, 6, UI_LEATHER_CRACK);
    DrawRectangle(x0, y, lw, 4, UI_GOLD);
    DrawRectangle(x0 + lw, y, w - lw, 4, UI_LAPIS);
    int mx = x0 + (int)(w * clock_seconds_into_day(world_time) / GAME_SECONDS_PER_DAY);
    DrawRectangle(mx - 1, y - 2, 3, 8, clock_is_night(world_time) ? UI_BONE : UI_CARNELIAN);
}

// Tiempo y temperatura bajo el minimapa, alineados a la derecha. Adentro de una cueva (D7), sin tiempo: la de adentro.
static void draw_weather_text(int right, int y, const Climate *c, Region rg) {
    bool cave = cv_inside();
    const char *txt = cave ? TextFormat(T("adentro · %d °C"), (int)lroundf(g_hazards.temp_here))
                           : TextFormat("%s · %s · %d °C", region_name(rg), weather_name(c->weather), (int)lroundf(c->temperature));
    Color col = !cave && (c->snow > 0.3f || c->rain > 0.3f) ? UI_TURQUOISE : UI_BONE;
    ui_text(txt, right - MeasureText(txt, 10), y, 10, col);
}

// HUD limpio: arriba a la izquierda, lo esencial (hora, tribu, animo, manos); el registro
// abajo, solo mientras es reciente; los controles, con F1.
static void draw_hud(const Troop *t, float world_time, const char *hands, const char *log, float log_age, bool menu, Rectangle dialog) {
    const int x = 4 + 8, w = 236;
    DrawRectangle(4, 4, w, 46, (Color){ 20, 14, 10, 170 });
    DrawRectangleLines(4, 4, w, 46, Fade(UI_GOLD_DARK, 0.9f));
    ui_text(clock_text(world_time), x, 8, 10, clock_is_night(world_time) ? UI_BONE_DIM : UI_GOLD_LIGHT);
    ui_text(TextFormat(T("Tropa %d"), troop_count_with_status(t, STATUS_ACTIVE)), x, 22, 10, UI_BONE);
    int prisoners = troop_count_with_status(t, STATUS_PRISONER);
    if (prisoners) ui_text(TextFormat(T("· %d cautivo%s"), prisoners, prisoners == 1 ? "" : "s"), x + 46, 22, 10, UI_BONE_DIM);
    // Animo (turquesa) y lealtad (lapislazuli), dos barras cortas.
    ui_bar(x + 128, 23, 46, troop_avg_morale(t) / 100.0f, UI_TURQUOISE, UI_METAL_GOLD);
    ui_bar(x + 178, 23, 46, troop_avg_loyalty(t) / 100.0f, UI_LAPIS, UI_METAL_GOLD);
    ui_text(hands, x, 36, 10, UI_TURQUOISE);
    float rebellion = troop_rebellion_chance(t);
    if (rebellion > 0.0f) ui_text(TextFormat(T("Riesgo de rebelión %d%%"), (int)(rebellion * 100)), x, 54, 10, UI_CARNELIAN);
    // Registro: abajo a la izquierda, se desvanece a los 8 s.
    const char *hint = T("F1 o Ctrl+H: controles · Esc o Ctrl+P: menú");
    int hx = VIRTUAL_W - 8 - MeasureText(hint, 10);
    bool hint_free = true;
    if (log[0] && log_age < 8.0f) {
        float a = log_age < 6.0f ? 1.0f : (8.0f - log_age) / 2.0f;
        int lw = MeasureText(log, 10);
        if (lw > VIRTUAL_W - 180) lw = VIRTUAL_W - 180;
        // Con un menu abierto, la leyenda ocupa la base: el registro sube encima de ella. Con un dialogo,
        // encima de su panel (lo que se compra o se vende se sigue leyendo), desde su borde y sin llegar
        // a la placa de las constantes, que empieza 126 px antes del borde derecho.
        if (dialog.height > 0 && lw > VIRTUAL_W - 136 - (int)dialog.x - 14) lw = VIRTUAL_W - 136 - (int)dialog.x - 14;
        int ly = menu ? VIRTUAL_H - 40 : VIRTUAL_H - 22, lx = menu ? (VIRTUAL_W - lw - 14) / 2 : 4;
        if (dialog.height > 0) ly = (int)dialog.y - 20, lx = (int)dialog.x;
        DrawRectangle(lx, ly, lw + 14, 18, Fade((Color){ 20, 14, 10, 255 }, 0.7f * a));
        DrawRectangle(lx, ly, 2, 18, Fade(UI_GOLD, a));
        BeginScissorMode(lx, ly, lw + 14, 18);
        ui_text(log, lx + 7, ly + 4, 10, Fade(UI_BONE, a));
        EndScissorMode();
        hint_free = lx + lw + 14 + 6 <= hx; // un registro largo tapa la leyenda mientras dura
    }
    if (menu || dialog.height > 0 || !hint_free) return;
    ui_text(hint, hx, VIRTUAL_H - 16, 10, Fade(UI_BONE_DIM, 0.8f));
}

// Cambia de mundo (otra semilla): el terreno y el campamento se rehacen.
static void world_reset(Terrain *terrain, Camp *camp, unsigned seed) {
    if (terrain->seed == seed) return;
    terrain_unload(terrain);
    TerrainLook look = terrain->look;
    terrain_init(terrain, seed);
    terrain_set_look(terrain, &look);
    camp_unload(camp);
    camp_init(camp, terrain, platform_asset_path("assets/models/estructura/vivienda/yurta_comun.glb"));
}

// Una partida de antes de la v0.11.0 (el agua cambio de lugar: docs/AGUA.md) puede dejar al jugador adentro de
// un lago o de un rio hondo: aparece en la orilla mas cercana. true si lo movio.
static bool ashore(const Terrain *t, Player *p) {
    if (!terrain_deep_water(t, p->pos.x, p->pos.z, 1.0f)) return false;
    for (float r = 4.0f; r <= 300.0f; r += 4.0f)
        for (int k = 0; k < 24; k++) {
            float a = (float)k / 24.0f * 2.0f * PI, x = p->pos.x + cosf(a) * r, z = p->pos.z + sinf(a) * r;
            if (terrain_deep_water(t, x, z, 0.2f)) continue;
            p->pos.x = x, p->pos.z = z, p->pos.y = terrain_height(t, x, z);
            return true;
        }
    return false;
}

// Una semilla nueva para cada partida: el mismo mapa de regiones, otros rios, lagos y montañas.
static unsigned fresh_seed(void) {
    unsigned s = (unsigned)time(NULL) * 2654435761u ^ (unsigned)(GetTime() * 1000003.0);
    return s ? s : WORLD_SEED;
}

// Una partida nueva: la tribu inicial en el campamento, a media mañana del dia pedido.
static void game_new(GameState *g, Terrain *terrain, Camp *camp, unsigned seed, int start_day, float start_minute, char *log, size_t len) {
    world_reset(terrain, camp, seed);
    dg_reset(); // sin restos y con el campamento como lugar de descanso
    hud_reset(); // la barra rapida de serie
    player_init(g->player, terrain);
    kingdom_init_iron_khanate(g->overlord);
    troop_init(g->troop, g->overlord);
    seed_troop(g->troop);
    rng_seed(g->rng, seed);
    *g->world_time = (float)(start_day > 1 ? start_day - 1 : 0) * GAME_SECONDS_PER_DAY +
                     fmaxf(0.0f, fminf(start_minute * 60.0f, GAME_SECONDS_PER_DAY - 1.0f));
    *g->day = clock_day(*g->world_time);
    *g->last_champion = -1;
    *g->cam_yaw = PI;
    memmap_free(g->mem);
    memmap_init(g->mem);
    g->props->count = 0; // los modelos cargados se conservan
    // El clima primero: los animales iniciales miran donde hay agua.
    g_climate = climate_at(*g->world_time, seed);
    apply_climate_look(terrain, &g_climate);
    ga_init(g->ga, g->inv, g->props, terrain, seed);
    hz_init(g->hz, seed); // la semilla del mundo viaja en la partida guardada (Hazards.seed)
    cb_init(g->cb, seed);
    dz_init(g->dz, seed);
    g->hz->body = &g->cb->player; // caidas y congelacion hieren
    snprintf(log, len, T("Tu tropa acampa en la estepa (mundo %u)."), seed);
}

// Prueba: lleva al jugador a un sitio del mundo, mirando hacia lo que interesa. Lugares:
// estepa, bosque, altiplano, fiordos, desierto (en su region); canal, muro, mar, hielo (el
// borde); muro-canal (en la orilla del canal, mirando el muro de roca de enfrente); lengua (el pie del glaciar, donde avanza y retrocede); meandro, trenzado, arroyo, rapidos (los rios);
// cascada (la mas alta), cascada-helada (la de un rio que en invierno se hiela), cascada-pie (la mas alta, de
// cerca: la cortina, la espuma y la bruma); lago, desborde (el lago mas
// grande y su punto de desborde); capital, aldea, guarida. De la v0.17.0: arrecife (en la playa, mirando el arrecife y el
// mar hondo), linde-bosque y linde-desierto (la mitad de la transicion de la estepa, mirando afuera) y bosque-seco (adentro
// de lo seco de la frontera del bosque con el desierto, mirando a lo largo). bote y bote-lado: la nave del primer puerto,
// donde este a la hora world_time (amarrada, de camino o pescando), de atras o de costado. mercante: la nave mercante del
// primer embarcadero, desde el agua de su ruta, donde este a esa hora (llegando, amarrada o yendose; sin visita, su
// amarre vacio).
// puente-largo y puente-canal:
// el primer puente largo sobre un rio (o el primero del canal), de costado desde la primera orilla; puente-tablero: arriba
// del primero sobre un rio, al pie de su primera rampa, mirando a lo largo (puente-canal-tablero: el del canal, para
// cruzarlo hasta el pie del muro); puente-arco: nadando a su costado, frente al medio (el arco); puente-pila: nadando, de
// tres cuartos frente a la junta mas honda (la pila alta y sus cimientos, si los tiene). puente-arroyo: el
// primero sobre un arroyo (el completo, o rampas y tramos en una quebrada), desde su primera orilla;
// puente-arroyo-tablero: al pie de su primera rampa, mirando a lo largo.
// El bosque desde arriba (docs/MUNDO.md), cerca del punto de --ir bosque: claro, en el borde de un claro, mirando al
// claro; sendero, sobre un sendero de un claro; lago-bosque, en la orilla del lago del bosque mas cerca, mirando al
// agua; curva, del lado de adentro de la curva de rio mas cerrada del bosque, mirando al rio.
static void go_to(const Terrain *t, Player *p, const char *what, float world_time) {
    const World *w = t->world;
    static const char *REG[REGION_COUNT] = { "estepa", "bosque", "altiplano", "fiordos", "desierto" };
    float x = 0, z = 0, lx = 0, lz = 0; // donde y hacia donde mira
    bool ok = false;
    for (int r = 1; r < REGION_COUNT; r++)
        if (!strcmp(what, REG[r])) world_region_point(w, (Region)r, 0.62f * WORLD_RADIUS, &x, &z), lx = x * 1.1f, lz = z * 1.1f, ok = true;
    if (!strcmp(what, "estepa")) x = 260.0f, z = -180.0f, lx = 600.0f, lz = -400.0f, ok = true;
    if (!strcmp(what, "claro") || !strcmp(what, "sendero")) {
        float bx, bz, best = 1e30f;
        bool claro = !strcmp(what, "claro");
        world_region_point(w, REGION_FOREST, 0.62f * WORLD_RADIUS, &bx, &bz);
        for (float sx = bx - 600.0f; sx <= bx + 600.0f; sx += 6.0f)
            for (float sz = bz - 600.0f; sz <= bz + 600.0f; sz += 6.0f) {
                float d = (sx - bx) * (sx - bx) + (sz - bz) * (sz - bz), k[REGION_COUNT];
                if (d >= best) continue;
                world_region_weights_soft(w, sx, sz, k);
                if (k[REGION_FOREST] < 0.9f || world_water(w, sx, sz, 0.0f, NULL) > world_height(w, sx, sz) - 1.0f) continue;
                float o = world_forest_open(w, sx, sz);
                if (claro ? fabsf(o - 0.5f) > 0.05f : o < 0.9f || world_trail(w, sx, sz) < 0.9f) continue;
                best = d, x = sx, z = sz, ok = true;
            }
        // Hacia donde crece lo abierto (al claro); en el sendero, igual.
        float gx = world_forest_open(w, x + 12.0f, z) - world_forest_open(w, x - 12.0f, z), gz = world_forest_open(w, x, z + 12.0f) - world_forest_open(w, x, z - 12.0f);
        float gl = sqrtf(gx * gx + gz * gz);
        lx = x + (gl > 1e-3f ? gx / gl : 1.0f) * 40.0f, lz = z + (gl > 1e-3f ? gz / gl : 0.0f) * 40.0f;
    }
    if (!strcmp(what, "lago-bosque")) {
        float bx, bz, best = 1e30f;
        world_region_point(w, REGION_FOREST, 0.62f * WORLD_RADIUS, &bx, &bz);
        for (int i = 0; i < w->lake_count; i++) {
            const Lake *l = &w->lakes[i];
            float k[REGION_COUNT], d = (l->x - bx) * (l->x - bx) + (l->z - bz) * (l->z - bz);
            world_region_weights_soft(w, l->x, l->z, k);
            if (k[REGION_FOREST] < 0.8f || d >= best) continue;
            // De su centro hacia el punto del bosque, hasta salir del agua (y unos metros mas).
            float ux = bx - l->x, uz = bz - l->z, ul = sqrtf(ux * ux + uz * uz);
            ux = ul > 1.0f ? ux / ul : 1.0f, uz = ul > 1.0f ? uz / ul : 0.0f;
            float r = l->r;
            while (r < l->r * 3.0f && world_water(w, l->x + ux * r, l->z + uz * r, 0.0f, NULL) > world_height(w, l->x + ux * r, l->z + uz * r) - 0.5f) r += 4.0f;
            best = d, x = l->x + ux * (r + 10.0f), z = l->z + uz * (r + 10.0f), lx = l->x, lz = l->z, ok = true;
        }
    }
    if (!strcmp(what, "curva")) {
        float best = 0.0f;
        for (int i = 0; i < w->river_count; i++) {
            const River *r = &w->rivers[i];
            if (r->kind == RIVER_BRAIDED) continue;
            for (int k = 1; k + 2 < r->n; k++) {
                float kw[REGION_COUNT];
                world_region_weights_soft(w, r->x[k], r->z[k], kw);
                if (kw[REGION_FOREST] < 0.6f) continue;
                float ux = r->x[k] - r->x[k - 1], uz = r->z[k] - r->z[k - 1], vx = r->x[k + 2] - r->x[k + 1], vz = r->z[k + 2] - r->z[k + 1];
                float dx = r->x[k + 1] - r->x[k], dz = r->z[k + 1] - r->z[k], l = sqrtf(dx * dx + dz * dz);
                float turn = (ux * vz - uz * vx) / (sqrtf(ux * ux + uz * uz) * sqrtf(vx * vx + vz * vz) + 1e-6f);
                if (fabsf(turn) <= best || l < 1.0f) continue;
                // Del lado de adentro (hacia donde dobla), a tres anchos del medio del tramo, mirando al rio.
                float sg = turn > 0.0f ? 1.0f : -1.0f, mx = 0.5f * (r->x[k] + r->x[k + 1]), mz = 0.5f * (r->z[k] + r->z[k + 1]), rw = fmaxf(r->width, r->wide[k]);
                best = fabsf(turn), lx = mx, lz = mz, x = mx - dz / l * sg * rw * 3.0f, z = mz + dx / l * sg * rw * 3.0f, ok = true;
            }
        }
    }
    if (!strcmp(what, "bote") || !strcmp(what, "bote-lado")) { // la nave del primer embarcadero de la costa (SITE_HARBOR)
        NavegaAmarre am[NAVEGA_PUESTOS_MAX];
        int n = navega_amarres_sitio(w, am, NAVEGA_PUESTOS_MAX);
        for (int i = 0; i < n && !ok; i++) {
            NavegaPuesto np;
            NavegaEstado es;
            if (!navega_puesto(w, &am[i], w->seed ^ (uint32_t)(i + 1) * 0x9E3779B1u, &np)) continue; // la semilla de bg_draw
            navega_estado(w, &np, world_time, 0.0f, &es);
            navega_varar(&np, terrain_ice(t, np.bote_x, np.bote_z), &es); // con el amarre helado, varada
            if (!es.valido) continue;
            // bote: en el agua, 8 m detras de la popa y un poco a estribor, mirando a la proa (la nave y sus remeros, de
            // atras); bote-lado: 7 m a un costado (estribor, o babor si ahi no hay agua), mirando al centro de la nave.
            float fx = sinf(es.bote_yaw), fz = cosf(es.bote_yaw); // la proa; estribor, (-fz, fx)
            if (!strcmp(what, "bote")) {
                x = es.bote_x - fx * 8.0f - fz * 1.5f, z = es.bote_z - fz * 8.0f + fx * 1.5f;
                lx = es.bote_x + fx * 20.0f, lz = es.bote_z + fz * 20.0f;
            } else {
                float lado = 7.0f, sx = es.bote_x - fz * lado, sz = es.bote_z + fx * lado;
                if (world_water(w, sx, sz, 0.0f, NULL) <= world_height(w, sx, sz)) lado = -lado; // estribor da a tierra
                x = es.bote_x - fz * lado, z = es.bote_z + fx * lado, lx = es.bote_x, lz = es.bote_z;
            }
            ok = true;
        }
    }
    if (!strcmp(what, "mercante")) { // la nave mercante del primer embarcadero de la costa (donde este a esa hora), de costado
        NavegaAmarre am[NAVEGA_PUESTOS_MAX];
        int n = navega_amarres_sitio(w, am, NAVEGA_PUESTOS_MAX);
        for (int i = 0; i < n && !ok; i++) {
            NavegaPuesto np;
            NavegaMercante nm;
            MercanteEstado me;
            if (!navega_puesto(w, &am[i], w->seed ^ (uint32_t)(i + 1) * 0x9E3779B1u, &np) || !navega_mercante(w, &np, &nm)) continue;
            navega_mercante_estado(&nm, world_time, 0.0f, &me);
            float mx = me.visible ? me.x : nm.x, mz = me.visible ? me.z : nm.z;
            // En el agua, 16 m mar adentro por la ruta por donde llega (agua abierta: navega_mercante la busco asi), mirando
            // su medio: llegando, la nave que viene; amarrada, con el embarcadero detras.
            float rx = nm.lejos_x - mx, rz = nm.lejos_z - mz, rl = sqrtf(rx * rx + rz * rz) + 1e-6f;
            x = mx + rx / rl * 16.0f, z = mz + rz / rl * 16.0f, lx = mx, lz = mz, ok = true;
        }
    }
    float deck_y = -1e9f; // puente-tablero: arriba
    if (!strncmp(what, "puente-", 7) && strcmp(what, "puente-")) {
        bool canal = !strncmp(what, "puente-canal", 12), tablero = strstr(what, "tablero") != NULL, arroyo = !strncmp(what, "puente-arroyo", 13);
        const PuenteLargo *pl = arroyo ? NULL : terrain_find_long_bridge(t, canal);
        for (int i = TERRAIN_PUENTES_ARROYO; i < TERRAIN_PUENTES && arroyo && !pl; i++) // el primero sobre un arroyo
            if (t->has_puente[i]) pl = &t->puente[i];
        if (pl) {
            float h = 0.5f * pl->luz, nx = -pl->uz, nz = pl->ux, punta = h + puente_forma(PUENTE_RAMPA)->largo;
            if (tablero) { // al pie de la primera rampa, mirando a lo largo (subiendo)
                float pie = punta - 0.3f;
                x = pl->x - pl->ux * pie, z = pl->z - pl->uz * pie, deck_y = puente_tablero(pl, x, z, NULL);
                lx = pl->x, lz = pl->z;
            } else if (arroyo) { // en la primera orilla, 2 m mas alla de la punta y 5 m al costado, mirando el medio
                x = pl->x - pl->ux * (punta + 2.0f) + nx * 5.0f, z = pl->z - pl->uz * (punta + 2.0f) + nz * 5.0f, lx = pl->x, lz = pl->z;
            } else if (!strcmp(what, "puente-arco")) { // en el agua, 16 m al costado del medio: el puente entero, de lado
                x = pl->x + nx * 16.0f, z = pl->z + nz * 16.0f, lx = pl->x, lz = pl->z;
            } else if (!strcmp(what, "puente-pila")) { // en el agua, de tres cuartos: 18 m al costado y 10 m a lo largo de la
                float fondo = 1e9f, px = pl->x, pz = pl->z; // junta mas honda, mirandola (con la fila de pilas detras)
                for (int k = 0; k < pl->piezas; k++) {
                    const PuentePieza *q = &pl->pieza[k];
                    if (puente_soporte(q->modulo) && q->y < fondo) fondo = q->y, px = q->x, pz = q->z;
                }
                x = px + nx * 18.0f - pl->ux * 10.0f, z = pz + nz * 18.0f - pl->uz * 10.0f, lx = px, lz = pz;
            } else { // 12 m al costado de la punta alta de la primera rampa, mirando el medio del cruce
                x = pl->x - pl->ux * (h + 1.0f) + nx * 12.0f, z = pl->z - pl->uz * (h + 1.0f) + nz * 12.0f;
                lx = pl->x + nx * 4.0f, lz = pl->z + nz * 4.0f;
            }
            ok = true;
        }
    }
    if (!strcmp(what, "puente") || !strcmp(what, "muelle")) { // el decorado del agua cerca de un pueblo (src/world/terrain.c)
        float bx, bz, ux, uz;
        if (terrain_find_water_decor(t, !strcmp(what, "muelle"), &bx, &bz, &ux, &uz)) {
            bool pier = !strcmp(what, "muelle");
            x = bx + (pier ? -ux * 9.0f : 0.0f) - uz * 11.0f, z = bz + (pier ? -uz * 9.0f : 0.0f) + ux * 11.0f; // de costado
            lx = bx + (pier ? ux * 4.0f : 0.0f), lz = bz + (pier ? uz * 4.0f : 0.0f), ok = true;
        }
    }
    if (!strcmp(what, "canal") || !strcmp(what, "muro-canal")) { // muro-canal: en la orilla, mirando el muro de enfrente
        float x0, z0;
        world_edge_point(w, REGION_FOREST, 0.0f, &x0, &z0);
        float a = atan2f(z0, x0), r = world_edge_radius(w, a) - world_canal_offset(w, a) - (!strcmp(what, "canal") ? 62.0f : 40.0f);
        x = cosf(a) * r, z = sinf(a) * r, lx = x * 1.2f, lz = z * 1.2f, ok = true;
    }
    if (!strcmp(what, "muro")) world_edge_point(w, REGION_DESERT, 210.0f, &x, &z), lx = x * 1.2f, lz = z * 1.2f, ok = true;
    if (!strcmp(what, "mar")) { // en la orilla, mirando al mar abierto
        for (float in = 200.0f; in < 1200.0f; in += 20.0f) {
            world_edge_point(w, REGION_FJORD, in, &x, &z);
            if (world_height(w, x, z) > SEA_LEVEL + 1.5f && world_water(w, x, z, 0.0f, NULL) < -1e8f) break;
        }
        lx = x * 1.2f, lz = z * 1.2f, ok = true;
    }
    if (!strcmp(what, "arrecife")) { // en el agua, sobre la pradera de pasto marino mas tupida frente a la playa
        float x0, z0, best = 0.0f;
        world_edge_point(w, REGION_FJORD, 0.0f, &x0, &z0);
        for (float da = -0.4f; da <= 0.4f; da += 0.02f) {
            float a = atan2f(z0, x0) + da, r0 = world_edge_radius(w, a), beach = -1.0f;
            for (float in = 120.0f; in < 600.0f && beach < 0.0f; in += 2.0f) // la playa: lo primero seco desde el mar
                if (world_height(w, cosf(a) * (r0 - in), sinf(a) * (r0 - in)) > SEA_LEVEL + 1.0f) beach = in;
            for (float in = beach - 40.0f; beach > 0.0f && in < beach; in += 4.0f) {
                float px = cosf(a) * (r0 - in), pz = sinf(a) * (r0 - in), d = SEA_LEVEL - world_height(w, px, pz), reef = 0.0f;
                if (d < 0.8f || d > 1.5f) continue;
                for (int j = -2; j <= 2; j++) // lo que crece alrededor (10 x 10 m)
                    for (int i = -2; i <= 2; i++) {
                        FloraTuft tf[FLORA_PER_CELL];
                        reef += (float)flora_cell(w, w->seed, (int)floorf(px / FLORA_CELL) + i, (int)floorf(pz / FLORA_CELL) + j, tf);
                    }
                bool shoal = true; // alrededor (12 m), sin hondo de mas de 1,5 m: ahi no salen farallones que tapen
                for (float oz = -12.0f; oz <= 12.0f && shoal; oz += 3.0f)
                    for (float ox = -12.0f; ox <= 12.0f && shoal; ox += 3.0f)
                        shoal = world_height(w, px + ox, pz + oz) > SEA_LEVEL - 1.5f;
                if (shoal) reef *= 4.0f; // si no hay ninguno asi, el de mas pasto igual
                if (reef > best) best = reef, x = px, z = pz, lx = cosf(a) * r0, lz = sinf(a) * r0, ok = true;
            }
        }
    }
    if (!strcmp(what, "linde-bosque") || !strcmp(what, "linde-desierto")) {
        float x0, z0;
        world_edge_point(w, what[6] == 'b' ? REGION_FOREST : REGION_DESERT, 0.0f, &x0, &z0);
        float a = atan2f(z0, x0);
        for (float r = 600.0f; r < WORLD_RADIUS && !ok; r += 10.0f) {
            float k[REGION_COUNT];
            world_region_weights_soft(w, cosf(a) * r, sinf(a) * r, k);
            if (k[REGION_STEPPE] < 0.5f) x = cosf(a) * (r - 60.0f), z = sinf(a) * (r - 60.0f), lx = cosf(a) * (r + 200.0f), lz = sinf(a) * (r + 200.0f), ok = true;
        }
    }
    if (!strcmp(what, "bosque-seco")) { // del bosque hacia el desierto, a 0,58 radios: donde ya nada es fresco
        float fx, fz, dx, dz;
        world_edge_point(w, REGION_FOREST, 0.0f, &fx, &fz);
        world_edge_point(w, REGION_DESERT, 0.0f, &dx, &dz);
        float a0 = atan2f(fz, fx), a1 = atan2f(dz, dx), r = 0.58f * WORLD_RADIUS;
        if (a1 - a0 > PI) a1 -= 2.0f * PI;
        if (a0 - a1 > PI) a1 += 2.0f * PI;
        float s = a1 > a0 ? 1.0f : -1.0f;
        for (int i = 0; i <= 400 && !ok; i++) {
            float a = a0 + (a1 - a0) * (float)i / 400.0f, k[REGION_COUNT];
            world_region_weights_soft(w, cosf(a) * r, sinf(a) * r, k);
            if (flora_arid(k, 0.0f) > 0.99f) // adentro de lo seco, mirando a lo largo de la frontera
                x = cosf(a + s * 0.015f) * r, z = sinf(a + s * 0.015f) * r, lx = cosf(a + s * 0.08f) * r, lz = sinf(a + s * 0.08f) * r, ok = true;
        }
    }
    if (!strcmp(what, "fogata")) x = 1.8f, z = 0.0f, lx = 1.8f, lz = 10.0f, ok = true; // la del campamento, de cerca
    if (!strcmp(what, "hoguera")) x = 6.5f, z = -2.0f, lx = 6.5f, lz = 10.0f, ok = true; // una hoguera junto a la fogata
    if (!strcmp(what, "hielo")) world_edge_point(w, REGION_HIGHLAND, 230.0f, &x, &z), lx = x * 1.2f, lz = z * 1.2f, ok = true;
    // Los muros enteros, de lejos (la silueta: macizos, cumbres, agujas y carcavas; src/sim/world.c): a 520 m del borde,
    // donde lo que hay hasta el pie del muro tapa menos (en el altiplano, las crestas tapan casi todo).
    if (!strcmp(what, "panorama-hielo") || !strcmp(what, "panorama-muro")) {
        Region rg = what[9] == 'h' ? REGION_HIGHLAND : REGION_DESERT;
        float x0, z0, best = 1e9f;
        world_edge_point(w, rg, 0.0f, &x0, &z0);
        for (float da = -0.3f; da <= 0.3f; da += 0.01f) {
            float a = atan2f(z0, x0) + da, r = world_edge_radius(w, a), px = cosf(a) * (r - 520.0f), pz = sinf(a) * (r - 520.0f);
            if (world_region(w, px, pz) != rg) continue;
            float eye = world_height(w, px, pz) + 6.0f, block = -1e9f; // lo que sobresale de la linea hasta el pie del muro
            for (float in = 500.0f; in > 150.0f; in -= 10.0f) {
                float k = (520.0f - in) / 370.0f;
                block = fmaxf(block, world_height(w, cosf(a) * (r - in), sinf(a) * (r - in)) - eye - k * 20.0f);
            }
            if (block < best) best = block, x = px, z = pz, lx = px * 1.2f, lz = pz * 1.2f, ok = true;
        }
    }
    if (!strcmp(what, "lengua")) { // lo mas bajo junto al muro de hielo, mirandolo: ahi se ve avanzar y retroceder el glaciar
        float best = 1e9f, x0, z0;
        world_edge_point(w, REGION_HIGHLAND, 0.0f, &x0, &z0);
        for (float da = -0.5f; da <= 0.5f; da += 0.01f) {
            float a = atan2f(z0, x0) + da, r = world_edge_radius(w, a) - 330.0f, px = cosf(a) * r, pz = sinf(a) * r;
            float h = world_height(w, px, pz);
            if (world_region(w, px, pz) == REGION_HIGHLAND && world_glacier_reach(w, px, pz) < 0.8f && h < best)
                best = h, x = px, z = pz, lx = px * 1.2f, lz = pz * 1.2f, ok = true;
        }
    }
    if (!strncmp(what, "naufragio", 9)) { // los naufragios (src/sim/naufragios.h): naufragio, el mas cercano al campamento;
        // naufragio-<n>, el n de World.wrecks; naufragio-mar, -canal, -lago o -rio, el mas cercano de esa orilla. Desde la
        // tierra, a 9 m (con -cerca al final, a 4), un poco al costado, mirandolo
        static const char *const ORILLA[WRECK_SHORES] = { "mar", "canal", "lago", "rio" };
        const char *resto = what[9] == '-' ? what + 10 : "";
        int cual = -1;
        float best = 1e30f;
        for (int i = 0; i < w->wreck_count; i++) {
            const Wreck *wr = &w->wrecks[i];
            float d = wr->x * wr->x + wr->z * wr->z;
            size_t n = strlen(ORILLA[wr->shore]);
            bool vale = resto[0] >= '0' && resto[0] <= '9'     ? atoi(resto) == i
                        : !resto[0] || !strcmp(resto, "cerca") ? d < best
                                                                : !strncmp(resto, ORILLA[wr->shore], n) && (!resto[n] || resto[n] == '-') && d < best;
            if (vale) best = d, cual = i;
        }
        if (cual >= 0) {
            const Wreck *wr = &w->wrecks[cual];
            float lejos = strstr(what, "-cerca") ? 4.0f : 9.0f, tx = cosf(wr->yaw), tz = -sinf(wr->yaw);
            x = wr->x - wr->ux * lejos + tx * 0.4f * lejos, z = wr->z - wr->uz * lejos + tz * 0.4f * lejos, lx = wr->x, lz = wr->z, ok = true;
        }
    }
    if (!strncmp(what, "leyenda", 7)) { // los guerreros legendarios (src/game/leyendas_game.h): leyenda, el mas cercano al
        // campamento; leyenda-hostil, -neutral o -amigo, el mas cercano de esa actitud; leyenda-<n>, el n de gente_leyendas.
        // A 12 m de su fuego (con -cerca al final, a 5), del lado del campamento, mirandolo
        const char *act = what[7] == '-' ? what + 8 : "";
        int actitud = !strncmp(act, "hostil", 6) ? ACTITUD_HOSTIL : !strncmp(act, "neutral", 7) ? ACTITUD_NEUTRAL : !strncmp(act, "amigo", 5) ? ACTITUD_AMIGO : -1;
        float fx, fz;
        int nl;
        const GenteLegendario *L = lg_list(w, &nl);
        bool hay = act[0] >= '0' && act[0] <= '9' ? atoi(act) < nl : lg_punto(w, actitud, &fx, &fz, NULL);
        if (hay && act[0] >= '0' && act[0] <= '9') fx = L[atoi(act)].x, fz = L[atoi(act)].z;
        if (hay) {
            float l = fmaxf(sqrtf(fx * fx + fz * fz), 1.0f), lejos = strstr(what, "-cerca") ? 5.0f : 12.0f;
            x = fx - fx / l * lejos, z = fz - fz / l * lejos, lx = fx, lz = fz, ok = true;
        }
    }
    if (!strcmp(what, "veta") || !strcmp(what, "pantano")) { // el hierro (src/sim/forge.h): la mas cercana de esa clase, a dos pasos
        int n;
        const IronSite *s = forge_sites(t, &n);
        float best = 1e30f;
        for (int i = 0; i < n; i++) {
            float d = s[i].x * s[i].x + s[i].z * s[i].z;
            if ((s[i].kind == IRON_VEIN) == !strcmp(what, "veta") && d < best)
                best = d, x = s[i].x - 4.0f, z = s[i].z - 2.0f, lx = s[i].x, lz = s[i].z, ok = true;
        }
    }
    static const struct { const char *name; SiteKind kind; } SITE_PLACES[] = {
        { "kurgan", SITE_KURGAN },       { "balbales", SITE_BALBALS },        { "piedra", SITE_DEER_STONE }, { "fortaleza", SITE_RUINED_FORT }, { "fuerte", SITE_FORT },
        { "ciudad", SITE_BURIED_CITY },  { "petroglifos", SITE_PETROGLYPHS }, { "caravasar", SITE_CARAVANSERAI },
        { "torre", SITE_WATCHTOWER },    { "ovoo", SITE_OVOO },               { "pozo", SITE_WELL },         { "embarcadero", SITE_HARBOR },
        { "asentamiento", SITE_ANCIENT_TOWN },
    };
    for (int i = 0; i < t->murallas && !ok; i++) { // fuerte-<region>: en el medio del primer fuerte de esa region (con el dron,
        // desde arriba), mirando su puerta; terrazas-<region>: del lado de su puerta, mirando hacia atras (sus terrazas)
        const Muralla *m = &t->muralla[i];
        bool terrazas = !strncmp(what, "terrazas-", 9);
        if (m->sitio < 0 || (strncmp(what, "fuerte-", 7) && !terrazas) || w->sites[m->sitio].kind != SITE_FORT ||
            (unsigned)w->sites[m->sitio].region >= REGION_COUNT || strcmp(what + (terrazas ? 9 : 7), REG[w->sites[m->sitio].region]))
            continue;
        float mx, mz, ox, oz;
        city_line_gate_mid(&m->linea, 0, &mx, &mz, &ox, &oz);
        if (terrazas) x = m->x + mx * 0.15f, z = m->z + mz * 0.15f, lx = m->x - mx * 0.4f, lz = m->z - mz * 0.4f, ok = true;
        else x = m->x + mx * 0.3f, z = m->z + mz * 0.3f, lx = m->x + mx, lz = m->z + mz, ok = true;
    }
    for (int i = 0; i < w->site_count && !ok; i++) { // quemada-<region>: la tierra quemada de esa region (src/sim/quemadas.h),
        // adentro de su borde, mirando la fortaleza que arde en el medio; quemada-<region>-cerca: a unos pasos de ella;
        // quemada-<region>-bruto: a unos pasos de donde empieza a rondar su primer bruto, mirandolo; quemada-<region>-ruina-<n>:
        // a unos pasos de su ruina n (desde el lado del medio de la mancha), mirandola; quemada-<region>-caidos: a unos pasos del
        // soldado caido con mas caidos alrededor (desde el lado del medio), mirandolo
        const WorldSite *st = &w->sites[i];
        if (st->kind != SITE_QUEMADA || strncmp(what, "quemada-", 8) || (unsigned)st->region >= REGION_COUNT) continue;
        size_t n = strlen(REG[st->region]);
        int cual = -1;
        bool bruto = what[8 + n] && !strcmp(what + 8 + n, "-bruto"), ruina = what[8 + n] && sscanf(what + 8 + n, "-ruina-%d", &cual) == 1;
        bool caidos = what[8 + n] && !strcmp(what + 8 + n, "-caidos");
        if (strncmp(what + 8, REG[st->region], n) || (what[8 + n] && strcmp(what + 8 + n, "-cerca") && !bruto && !ruina && !caidos)) continue;
        static Quemada q; // grande: fuera de la pila
        if (caidos && quemada_armar(w, i, &q)) {
            int mejor = -1, mas = 0;
            for (int k = 0; k < q.cosas; k++) {
                if (q.cosa[k].kind != QCOSA_CUERPO) continue;
                int cerca = 0; // los soldados caidos a menos de 8 m (el mismo, tambien)
                for (int j = 0; j < q.cosas; j++) {
                    float dx = q.cosa[j].x - q.cosa[k].x, dz = q.cosa[j].z - q.cosa[k].z;
                    cerca += q.cosa[j].kind == QCOSA_CUERPO && dx * dx + dz * dz < 64.0f;
                }
                if (cerca > mas) mas = cerca, mejor = k;
            }
            if (mejor >= 0) {
                float cx = q.cosa[mejor].x, cz = q.cosa[mejor].z, dx = st->x - cx, dz = st->z - cz, l = fmaxf(sqrtf(dx * dx + dz * dz), 1.0f);
                x = cx + dx / l * 6.0f, z = cz + dz / l * 6.0f, lx = cx, lz = cz, ok = true;
                continue;
            }
        }
        if ((bruto || ruina) && quemada_armar(w, i, &q) && (bruto ? q.brutos > 0 : cual >= 0 && cual < q.ruinas)) {
            float bx = bruto ? q.bruto_x[0] : q.ruina[cual].x, bz = bruto ? q.bruto_z[0] : q.ruina[cual].z, dx = st->x - bx, dz = st->z - bz;
            float l = fmaxf(sqrtf(dx * dx + dz * dz), 1.0f), lejos = bruto ? 9.0f : quemada_ruina_forma(q.ruina[cual].kind)->radio + 12.0f;
            x = bx + dx / l * lejos, z = bz + dz / l * lejos, lx = bx, lz = bz, ok = true;
            continue;
        }
        float d = what[8 + n] ? 45.0f : 0.6f * quemada_radio(w, i);
        x = st->x + cosf(st->yaw) * d, z = st->z + sinf(st->yaw) * d, lx = st->x, lz = st->z, ok = true;
    }
    for (size_t k = 0; k < sizeof(SITE_PLACES) / sizeof(SITE_PLACES[0]) && !ok; k++) { // restos-<estructura>: a unos pasos del
        // primer esqueleto de la primera de esa clase que tiene restos (src/sim/naufragios.h), del lado de afuera, mirandolo
        if (strncmp(what, "restos-", 7) || strcmp(what + 7, SITE_PLACES[k].name)) continue;
        for (int i = 0; i < w->site_count && !ok; i++) {
            Resto r[RESTOS_SITIO];
            if (w->sites[i].kind != SITE_PLACES[k].kind || restos_en_sitio(w, i, r, RESTOS_SITIO) < 1) continue;
            float dx = r[0].x - w->sites[i].x, dz = r[0].z - w->sites[i].z, l = fmaxf(sqrtf(dx * dx + dz * dz), 0.1f);
            x = r[0].x + dx / l * 4.0f - dz / l * 1.5f, z = r[0].z + dz / l * 4.0f + dx / l * 1.5f, lx = r[0].x, lz = r[0].z, ok = true;
        }
    }
    for (size_t k = 0; k < sizeof(SITE_PLACES) / sizeof(SITE_PLACES[0]) && !ok; k++) // una estructura: a unos pasos, mirandola
        for (int i = 0; i < w->site_count && !ok; i++)
            if (!strcmp(what, SITE_PLACES[k].name) && w->sites[i].kind == SITE_PLACES[k].kind)
                x = w->sites[i].x + 30.0f, z = w->sites[i].z + 12.0f, lx = w->sites[i].x, lz = w->sites[i].z, ok = true;
    for (int i = 0; i < w->tribe_count && !ok; i++) { // una tribu (tribu: amiga; rival; neutral), desde fuera de su alcance;
        // tribu-cerca: la amiga, a 11 m de su fuego del lado de su gente (ct_draw_camp_folk, hacia los 4,8 rad), en el hueco
        // entre dos yurtas (draw_tribe las pone cada 2 pi / 5 desde i rad): asi la camara, detras, no queda tras una
        bool cerca = !strcmp(what, "tribu-cerca");
        TribeAttitude want = !strcmp(what, "rival") ? TRIBE_RIVAL : !strcmp(what, "neutral") ? TRIBE_NEUTRAL : TRIBE_FRIENDLY;
        if ((!strcmp(what, "tribu") || cerca || !strcmp(what, "rival") || !strcmp(what, "neutral")) && w->tribes[i].attitude == want) {
            float a = 4.8f, best = 1e9f;
            for (int k = 0; k < 5 && cerca; k++) {
                float g = fmodf((float)i + PI / 5.0f + (float)k * 2.0f * PI / 5.0f, 2.0f * PI), d = fabsf(g - 4.8f);
                d = fminf(d, 2.0f * PI - d);
                if (d < best) best = d, a = g;
            }
            x = w->tribes[i].x + (cerca ? cosf(a) * 11.0f : 30.0f), z = w->tribes[i].z + (cerca ? sinf(a) * 11.0f : 12.0f),
            lx = w->tribes[i].x, lz = w->tribes[i].z, ok = true;
        }
    }
    if (!strcmp(what, "cumbre")) { // la cumbre mas alta (suele tocar las nubes)
        float best = -1e9f;
        for (int i = 0; i < w->peak_count; i++) {
            float h = world_height(w, w->peaks[i].x, w->peaks[i].z);
            if (h > best) best = h, x = w->peaks[i].x + 6.0f, z = w->peaks[i].z, lx = 0.0f, lz = 0.0f, ok = true;
        }
    }
    if (!strcmp(what, "cascada") || !strcmp(what, "cascada-helada") || !strcmp(what, "cascada-pie")) { // la cascada mas grande tierra
        // adentro (de alto por ancho): abajo, mirandola caer; cascada-helada: la mas grande de un rio que en invierno no se
        // seca (se hiela); cascada-pie: la misma que cascada, de cerca (la cortina, la espuma y la bruma)
        int best = -1;
        bool frozen = !strcmp(what, "cascada-helada");
        for (int i = 0; i < w->fall_count; i++) {
            const Waterfall *a = &w->falls[i], *b = best >= 0 ? &w->falls[best] : NULL;
            if (a->bottom < SEA_LEVEL + 1.0f || world_region(w, a->bx, a->bz) == REGION_DESERT) continue; // ni al mar ni al cañon
            if (frozen && (a->river < 0 || w->rivers[a->river].melt > 1.0f - WORLD_DRY_SHARE - 0.02f)) continue;
            if (!b || (a->top - a->bottom) * fminf(a->width, 12.0f) > (b->top - b->bottom) * fminf(b->width, 12.0f)) best = i;
        }
        if (best >= 0) {
            const Waterfall *f = &w->falls[best];
            bool close = !strcmp(what, "cascada-pie");
            float dx = sinf(f->yaw), dz = cosf(f->yaw), side = 0.5f * f->width + (close ? 6.0f : 12.0f), back = close ? 15.0f : 35.0f;
            x = f->bx + dx * back - dz * side, z = f->bz + dz * back + dx * side;
            lx = 0.5f * (f->x + f->bx), lz = 0.5f * (f->z + f->bz), ok = true;
        }
    }
    if (!strcmp(what, "lago") || !strcmp(what, "desborde")) { // el lago mas grande (no el del campamento): en su orilla o en su desborde
        int best = -1;
        for (int i = 1; i < w->lake_count; i++) // sin el bosque delante
            if (!w->lakes[i].oasis && world_region(w, w->lakes[i].x, w->lakes[i].z) != REGION_FOREST && (best < 0 || w->lakes[i].r > w->lakes[best].r))
                best = i;
        if (best >= 0) {
            const Lake *l = &w->lakes[best];
            float dx = l->spill_x - l->x, dz = l->spill_z - l->z, d = sqrtf(dx * dx + dz * dz) + 1e-3f;
            if (!strcmp(what, "lago")) x = l->x - dx / d * l->r * 1.3f, z = l->z - dz / d * l->r * 1.3f; // del otro lado del desborde
            else x = l->spill_x + dx / d * 25.0f, z = l->spill_z + dz / d * 25.0f;                    // pasando el desborde, mirando el lago
            lx = l->x, lz = l->z, ok = true;
        }
    }
    for (int i = 0; i < w->river_count && !ok; i++) { // rapidos: en la orilla de un arroyo, mirando aguas abajo
        const River *rv = &w->rivers[i];
        if (strcmp(what, "rapidos") || rv->kind != RIVER_CREEK || rv->n < 12) continue;
        int k = rv->n / 3;
        float dx = rv->x[k + 4] - rv->x[k], dz = rv->z[k + 4] - rv->z[k], l = sqrtf(dx * dx + dz * dz) + 1e-3f;
        x = rv->x[k] - dz / l * (rv->width + 5.0f), z = rv->z[k] + dx / l * (rv->width + 5.0f);
        lx = rv->x[k + 6], lz = rv->z[k + 6], ok = true;
    }
    for (int i = 0; i < w->river_count && !ok; i++) { // un rio: a su orilla, mirandolo
        const River *rv = &w->rivers[i];
        bool want = (!strcmp(what, "meandro") && rv->kind == RIVER_MEANDER) || (!strcmp(what, "trenzado") && rv->kind == RIVER_BRAIDED) ||
                    (!strcmp(what, "arroyo") && rv->kind == RIVER_CREEK);
        if (!want || rv->n < 8) continue; // un tramo largo
        if (rv->kind == RIVER_MEANDER && world_region(w, rv->x[rv->n / 2], rv->z[rv->n / 2]) != REGION_STEPPE) continue; // el de la estepa
        int k = rv->n / 2;
        float dx = rv->x[k + 1] - rv->x[k], dz = rv->z[k + 1] - rv->z[k], l = sqrtf(dx * dx + dz * dz) + 1e-3f;
        float off = rv->width + 25.0f;
        x = rv->x[k] - dz / l * off, z = rv->z[k] + dx / l * off, lx = rv->x[k], lz = rv->z[k], ok = true;
    }
    for (int i = 0; i < w->settlement_count && !ok; i++) { // el kanato (la capital de la estepa) y sus campos (src/sim/city.h)
        const Settlement *s = &w->settlements[i];
        bool plaza = !strncmp(what, "plaza-", 6) && (unsigned)s->region < REGION_COUNT && !strcmp(what + 6, REG[s->region]); // plaza-region
        bool fields = !strncmp(what, "campos-", 7) && (unsigned)s->region < REGION_COUNT && !strcmp(what + 7, REG[s->region]); // campos-region
        bool palace = !strncmp(what, "palacio-", 8) && (unsigned)s->region < REGION_COUNT && !strcmp(what + 8, REG[s->region]); // palacio-region
        bool corral_rg = !strncmp(what, "corral-", 7) && (unsigned)s->region < REGION_COUNT && !strcmp(what + 7, REG[s->region]); // corral-region
        bool corral = corral_rg || !strcmp(what, "corral");
        if (s->kind != SETTLE_CAPITAL || (s->region != REGION_STEPPE && !plaza && !fields && !palace && !corral_rg)) continue;
        CityLot lots[CITY_LOTS_MAX];
        int n = city_layout(w, i, NULL, lots, CITY_LOTS_MAX), f = 0;
        if ((!strcmp(what, "kanato") || plaza || palace) && n > 0) { // en la plaza (o a 11 m de la puerta del palacio: palacio-region),
            // mirando al palacio (lots[0]: su puerta mira a la puerta principal)
            float r = palace ? 11.0f : 24.0f;
            x = s->x + cosf(lots[0].yaw) * r, z = s->z + sinf(lots[0].yaw) * r, lx = s->x, lz = s->z, ok = true;
        }
        if (corral) { // a 9 m del primer corral, mirandolo (sus monturas: src/game/city_game.c, draw_corral)
            int c = 0;
            while (c < n && lots[c].kind != LOT_CORRAL) c++;
            if (c < n) x = lots[c].x + cosf(lots[c].yaw) * 9.0f, z = lots[c].z + sinf(lots[c].yaw) * 9.0f, lx = lots[c].x, lz = lots[c].z, ok = true;
        }
        if (!strcmp(what, "campos") || fields) { // en el primer campo, mirando a la ciudad
            while (f < n && lots[f].kind != LOT_FIELD) f++;
            if (f < n) x = lots[f].x + cosf(lots[f].yaw) * 3.0f, z = lots[f].z + sinf(lots[f].yaw) * 3.0f, lx = s->x, lz = s->z, ok = true;
        }
    }
    for (int i = 0; i < w->settlement_count && !ok; i++) { // capital y aldea; capital-region y aldea-region (p. ej. aldea-fiordos)
        const Settlement *s = &w->settlements[i];
        bool want = (!strcmp(what, "capital") && s->kind == SETTLE_CAPITAL && s->region == REGION_FOREST) ||
                    (!strcmp(what, "aldea") && s->kind == SETTLE_VILLAGE && s->region == REGION_DESERT);
        const char *dash = strchr(what, '-');
        if (dash && !strncmp(what, s->kind == SETTLE_CAPITAL ? "capital" : "aldea", (size_t)(dash - what)) &&
            strlen(s->kind == SETTLE_CAPITAL ? "capital" : "aldea") == (size_t)(dash - what) && (unsigned)s->region < REGION_COUNT)
            want = !strcmp(dash + 1, REG[s->region]);
        if (want) x = s->x + 58.0f, z = s->z + 20.0f, lx = s->x, lz = s->z, ok = true;
        // casas-<region>: en el medio de la primera aldea de esa region, mirando su tercer lote de casa (en las del
        // desierto y del altiplano, el templo del fuego), con las casas de alrededor
        if (dash && (size_t)(dash - what) == 5 && !strncmp(what, "casas", 5) && s->kind == SETTLE_VILLAGE && (unsigned)s->region < REGION_COUNT &&
            !strcmp(dash + 1, REG[s->region])) {
            CityLot lots[CITY_LOTS_MAX];
            int n = city_layout(w, i, NULL, lots, CITY_LOTS_MAX), h = 0;
            for (int k = 0; k < n && !ok; k++)
                if (lots[k].kind == LOT_HOUSE && h++ == 2) x = s->x, z = s->z, lx = lots[k].x, lz = lots[k].z, ok = true;
        }
    }
    if (!strncmp(what, "boca-", 5)) { // la boca de la cueva de ese tipo mas cercana al campamento, de frente, a 6 m
        static const char *KINDS[CAVE_KINDS] = { "animal", "abandonada", "forajidos", "tribu", "imperio" };
        char kind[24];
        snprintf(kind, sizeof(kind), "%s", what + 5);
        char *side = strstr(kind, "-lado"); // boca-<tipo>-lado: a un costado del peñasco, mirandolo
        if (side) *side = '\0';
        char *slope = strstr(kind, "-ladera"); // boca-<tipo>-ladera: la de ese tipo con mas desnivel en la boca
        if (slope) *slope = '\0';
        float best = 1e30f;
        for (int i = 0; i < w->cave_count; i++) {
            const Cave *c = &w->caves[i];
            float d = slope ? -wd_cave_drop(t, c) : c->x * c->x + c->z * c->z;
            if (strcmp(kind, KINDS[c->kind]) != 0 || d > best) continue;
            best = d, ok = true;
            cave_to_world(c, side ? 8.0f : 0.0f, side ? 3.0f : -6.0f, &x, &z);
            if (side) cave_to_world(c, 0.0f, 3.0f, &lx, &lz);
            else lx = c->x, lz = c->z;
        }
    }
    for (int i = 0; i < w->den_count && !ok; i++)
        if (!strcmp(what, "guarida") && w->dens[i].region == REGION_FOREST)
            x = w->dens[i].x + 16.0f, z = w->dens[i].z + 6.0f, lx = w->dens[i].x, lz = w->dens[i].z, ok = true;
    for (int i = 0; i < w->settlement_count && i < SETTLEMENTS_MAX && !ok; i++) { // la muralla de piezas de una capital
        const Settlement *s = &w->settlements[i];
        const char *dash = strchr(what, '-');
        if (!dash || s->kind != SETTLE_CAPITAL || (unsigned)s->region >= REGION_COUNT || strcmp(dash + 1, REG[s->region]) || t->muralla_de[i] < 0)
            continue;
        const Muralla *m = &t->muralla[t->muralla_de[i]];
        size_t n = (size_t)(dash - what);
        if (n == 9 && !strncmp(what, "ciudadela", 9)) { // ciudadela-<region>: en el camino del centro a su primera puerta
            // (con el dron, desde arriba), mirandola
            float mx, mz, ox, oz;
            city_line_gate_mid(&m->linea, 0, &mx, &mz, &ox, &oz);
            x = s->x + mx * 0.4f, z = s->z + mz * 0.4f, lx = s->x + mx, lz = s->z + mz, ok = true;
        } else if (n == 7 && !strncmp(what, "muralla", 7)) { // muralla-<region>: afuera, frente a la primera puerta (y su antemuro)
            float mx, mz, ox, oz, r = (m->linea.barbican ? CITY_BARBICAN_OUT : 0.0f) + 16.0f;
            city_line_gate_mid(&m->linea, 0, &mx, &mz, &ox, &oz);
            x = s->x + mx + ox * r - oz * 7.0f, z = s->z + mz + oz * r + ox * 7.0f;
            lx = s->x + mx, lz = s->z + mz, ok = true;
        } else if (n == 6 && !strncmp(what, "adarve", 6)) { // adarve-<region>: arriba del muro de la primera escalera,
            // en su medio y mirando hacia la punta mas cerca de una torre (la camara, del otro lado: las torres son mas
            // altas que el adarve).
            for (int k = 0; k < m->piezas && !ok; k++) {
                if (m->pieza[k].modulo != MURO_ESCALERA) continue;
                int best = -1;
                float bd = 1e30f, at[3], to[3], other[3];
                for (int j = 0; j < m->piezas; j++) {
                    float dx = m->pieza[j].x - m->pieza[k].x, dz = m->pieza[j].z - m->pieza[k].z;
                    if (m->pieza[j].modulo <= MURO_ADOBE_CORTO && dx * dx + dz * dz < bd) bd = dx * dx + dz * dz, best = j;
                }
                if (best < 0 || !muralla_punto_adarve(m, best, 0.0f, at) || !muralla_punto_adarve(m, best, 0.6f, to) ||
                    !muralla_punto_adarve(m, best, -0.6f, other))
                    continue;
                float dt = 1e30f, dother = 1e30f;
                for (int j = 0; j < m->piezas; j++) {
                    const MurallaPieza *q = &m->pieza[j];
                    if (!muralla_es_torre(q->modulo)) continue;
                    dt = fminf(dt, (q->x - to[0]) * (q->x - to[0]) + (q->z - to[2]) * (q->z - to[2]));
                    dother = fminf(dother, (q->x - other[0]) * (q->x - other[0]) + (q->z - other[2]) * (q->z - other[2]));
                }
                if (dother < dt) to[0] = other[0], to[2] = other[2];
                x = at[0], z = at[2], deck_y = at[1], lx = to[0], lz = to[2], ok = true;
            }
        } else if (n == 5 && !strncmp(what, "torre", 5)) { // torre-<region>: en la puerta de la tercera torre, mirandola
            float at[3];
            muralla_torre_puerta(m, 2, at);
            x = at[0], z = at[2], lx = m->pieza[2].x, lz = m->pieza[2].z, ok = true;
        } else if (n == 7 && !strncmp(what, "torreon", 7)) { // torreon-<region>: en la puerta del torreon (el de los fiordos), mirandolo
            for (int k = 0; k < m->piezas && !ok; k++) {
                if (m->pieza[k].modulo != MURO_TORREON) continue;
                float at[3];
                muralla_torre_puerta(m, k, at);
                x = at[0], z = at[2], lx = m->pieza[k].x, lz = m->pieza[k].z, ok = true;
            }
        } else if ((n == 10 && !strncmp(what, "escalonada", 10)) || (n == 6 && !strncmp(what, "ladera", 6))) {
            // escalonada-<region> y ladera-<region>: afuera, a 20 m del medio de la primera escalonada (o de la primera
            // empalizada de ladera) de su muralla, mirandola de frente; si no la hay, nada
            for (int k = 0; k < m->piezas && !ok; k++) {
                const MurallaPieza *q = &m->pieza[k];
                bool esc = q->modulo == MURO_EMPALIZADA_ESCALONADA || q->modulo == MURO_PIEDRA_ESCALONADO || q->modulo == MURO_ADOBE_ESCALONADO;
                if (n == 10 ? !esc : q->modulo != MURO_EMPALIZADA_PENDIENTE) continue;
                x = q->x + cosf(q->yaw) * 20.0f, z = q->z - sinf(q->yaw) * 20.0f, lx = q->x, lz = q->z, ok = true;
            }
        }
    }
    if (!ok) return;
    // En seco: si cayo en el agua, el punto seco mas cercano (en espiral). Sobre el arrecife y junto a la nave, no:
    // ahi se nada.
    bool swim = !strcmp(what, "arrecife") || !strcmp(what, "bote") || !strcmp(what, "bote-lado") || !strcmp(what, "puente-arco") ||
                !strcmp(what, "puente-pila") || !strcmp(what, "mercante");
    for (float r = 0.0f; !swim && r < 400.0f && terrain_water(t, x, z) > terrain_height(t, x, z) - 0.2f; r += 6.0f) {
        bool found = false;
        for (int k = 0; k < 12 && !found; k++) {
            float a = (float)k / 12.0f * 2.0f * PI, nx = x + cosf(a) * r, nz = z + sinf(a) * r;
            if (terrain_water(t, nx, nz) <= terrain_height(t, nx, nz) - 0.2f) lx += nx - x, lz += nz - z, x = nx, z = nz, found = true;
        }
    }
    p->pos = (Vector3){ x, terrain_height(t, x, z), z };
    float water = terrain_water(t, x, z);
    if (water > p->pos.y) p->pos.y = water;
    if (deck_y > p->pos.y) p->pos.y = deck_y;
    p->yaw = atan2f(lx - x, lz - z);
}

static bool g_force_touch; // --tactil: los botones de Android tambien en escritorio (pruebas)

static void draw_keyboard_notice(void) {
    DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, (Color){ 8, 6, 5, 200 });
    const int w = 480, h = 84;
    ui_panel((Rectangle){ (VIRTUAL_W - w) / 2, (VIRTUAL_H - h) / 2, w, h }, UI_METAL_GOLD);
    ui_text_centered(T("Conecta un teclado para jugar"), VIRTUAL_W / 2, VIRTUAL_H / 2 - 18, 20, UI_GOLD_LIGHT);
    ui_text_centered(T("Scavengers Thrive se juega con teclado físico (ratón o mando opcionales)."), VIRTUAL_W / 2,
                     VIRTUAL_H / 2 + 8, 10, UI_BONE);
    ui_text_centered(T("Si ya tienes uno, pulsa una tecla o toca la pantalla para jugar igual."), VIRTUAL_W / 2,
                     VIRTUAL_H / 2 + 22, 10, UI_BONE_DIM);
}

// El puntero en la pantalla virtual (raton o dedo).
static Vector2 virtual_pointer(void) {
    float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
    float k = fminf(sw / VIRTUAL_W, sh / VIRTUAL_H);
    Vector2 m = GetMousePosition();
    return (Vector2){ (m.x - (sw - VIRTUAL_W * k) * 0.5f) / k, (m.y - (sh - VIRTUAL_H * k) * 0.5f) / k };
}

// Android: dos botones tactiles arriba, junto al minimapa (pausa y controles), por si el teclado
// de la tablet no trae Esc ni F1. Abajo a la derecha van los botones de combate. Un toque
// inyecta la accion (se lee en el proximo cuadro).
static void draw_touch_buttons(void) {
    const int s = 22, y = 6, x = VIRTUAL_W - 2 * MINIMAP_RADIUS - 16 - s;
    const Rectangle pause = { (float)x, (float)y, (float)s, (float)s }, help = { (float)(x - 6 - s), (float)y, (float)s, (float)s };
    Vector2 m = virtual_pointer();
    bool tap = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    for (int i = 0; i < 2; i++) {
        Rectangle r = i ? help : pause;
        hud_hover(r); // un toque aqui no es un golpe
        bool over = CheckCollisionPointRec(m, r);
        DrawRectangleRec(r, Fade((Color){ 20, 16, 12, 255 }, over ? 0.85f : 0.6f));
        DrawRectangleLinesEx(r, 1.0f, UI_GOLD);
        if (i) ui_text_centered("?", (int)(r.x + r.width / 2), (int)r.y + 6, 10, UI_GOLD_LIGHT);
        else DrawRectangle((int)r.x + 7, (int)r.y + 6, 3, 10, UI_GOLD_LIGHT), DrawRectangle((int)r.x + 12, (int)r.y + 6, 3, 10, UI_GOLD_LIGHT);
        if (tap && over) input_inject(i ? IN_HELP : IN_PAUSE);
    }
}

// Diagnostico (Ctrl+D): version de OpenGL, pantalla, teclado y assets que no cargaron.
static void draw_diagnostics(bool has_keyboard) {
    static const char *GL[] = { "?", "1.1", "2.1", "3.3", "4.3", "ES 2.0", "ES 3.0" };
    int v = rlGetVersion();
    const char *fails[8];
    int nf = platform_asset_failures(fails, 8);
    bool cave = cs_loaded(); // adentro de una cueva: las cifras de su escena (C15, para medir en la tableta)
    int h = 70 + 11 * (nf < 8 ? nf : 8) + (cave ? 36 : 0) + 48;
    DrawRectangle(8, 60, 340, h, (Color){ 8, 6, 5, 220 });
    DrawRectangleLines(8, 60, 340, h, UI_GOLD);
    int y = 66;
    ui_text(TextFormat(T("Diagnóstico · OpenGL %s · %dx%d · %d fps"), (v >= 0 && v < 7) ? GL[v] : "?", GetScreenWidth(), GetScreenHeight(), GetFPS()), 14, y, 10, UI_GOLD_LIGHT);
    y += 12;
    ui_text(TextFormat(T("Teclado: %s · última tecla: %d"), has_keyboard ? T("sí") : T("no"), input_last_key()), 14, y, 10, UI_BONE);
    y += 12;
    ui_text(TextFormat(T("Assets cargados: %d · fallidos: %d"), platform_asset_loaded(), nf), 14, y, 10, UI_BONE);
    y += 12;
    { // lo que tarda cada parte del cuadro en la CPU, en ms (src/world/perf.h; el paso 3 de docs/PLAN_MOTOR_PRESTADO.md)
        PerfStats ps = perf_recent();
        const float *ms = ps.ms;
        ui_text(TextFormat(T("CPU por cuadro: simulación %.1f ms · dibujo %.1f ms"), ms[PERF_SIM], ms[PERF_DRAW]), 14, y, 10, UI_BONE);
        y += 12;
        if (cave) ui_text(TextFormat(T("Cueva %.1f ms, con su gente"), ms[PERF_CAVE]), 14, y, 10, UI_BONE);
        else ui_text(TextFormat(T("Suelo %.1f · árboles %.1f · decorado %.1f · hierba %.1f · agua %.1f"), ms[PERF_GROUND], ms[PERF_TREES], ms[PERF_DECOR], ms[PERF_GRASS], ms[PERF_WATER]), 14, y, 10, UI_BONE);
        y += 12;
        ui_text(TextFormat(T("Gente %.1f · lugares %.1f · fauna %.1f"), ms[PERF_PEOPLE], ms[PERF_PLACES], ms[PERF_FAUNA]), 14, y, 10, UI_BONE);
        y += 12;
        ui_text(TextFormat(T("Piel %.1f ms · %.0f pieles (%.0f guardadas) · %.1f mil vértices (%.1f mil calculados)"), ms[PERF_SKIN], ps.skins, ps.kept, ps.vertices / 1000.0f, ps.moved / 1000.0f), 14, y, 10, UI_BONE);
        y += 12;
    }
    if (cave) {
        CsStats s = cs_stats();
        ui_text(TextFormat(T("Cueva: trozos %d de %d · decorado %d de %d"), s.drawn_chunks, s.chunks, s.drawn_decor, s.decor), 14, y, 10, UI_BONE);
        y += 12;
        ui_text(TextFormat(T("Triángulos de roca: %d de %d"), s.drawn_tris, s.triangles), 14, y, 10, UI_BONE);
        y += 12;
        ui_text(TextFormat(T("Modelos: %d (%d tri., el mayor %d) · %.0f ms"), s.models, s.model_tris, s.model_max, (double)s.load_ms), 14, y, 10, UI_BONE);
        y += 12;
    }
    for (int i = 0; i < nf && i < 8; i++, y += 11) ui_text(fails[i], 20, y, 10, (Color){ 230, 120, 100, 255 });
    ui_text(T("Ctrl+D: cerrar"), 14, y + 2, 10, UI_BONE_DIM);
}

// La vista del kit de edificios (--edificios tipo[:region]).
static const char *KIT_TYPES[BK_KINDS] = { "casa",       "palacio",    "fundicion", "cuartel", "carpinteria",     "granero", "templo",  "carreta",
                                           "muralla",    "torre",      "puerta",    "fortaleza", "enterrada",      "refugio", "empalizada", "muro",
                                           "horno",      "horno_fundicion", "atalaya", "corral", "taller",        "tienda",  "escombros", "cenizas",
                                           "asentamiento" };
static const char *KIT_NAMES[BK_KINDS] = { N_("las casas"),         N_("los palacios"),       N_("las fundiciones"),       N_("los cuarteles"),
                                           N_("las carpinterías"), N_("los graneros"),       N_("los templos del fuego"), N_("las carretas-casa"),
                                           N_("las murallas"),      N_("las torres"),         N_("las puertas acodadas"),  N_("las fortalezas derruidas"),
                                           N_("las ciudades enterradas"), N_("los refugios"), N_("las empalizadas"),       N_("los muros de piedra seca"),
                                           N_("los hornos de cocina"), N_("los hornos de fundición"), N_("las atalayas"),  N_("los corrales"),
                                           N_("los talleres del herrero"), N_("las tiendas y las chozas de fieltro"), N_("los escombros y los muros en ruinas"),
                                           N_("las cenizas y las yurtas quemadas"), N_("los asentamientos antiguos") };
static const char *KIT_REGIONS[REGION_COUNT] = { "estepa", "bosque", "altiplano", "fiordos", "desierto" };

static void kit_parse(const char *arg, int *type, int *region) {
    char buf[48];
    snprintf(buf, sizeof(buf), "%s", arg);
    char *colon = strchr(buf, ':');
    if (colon) *colon = 0;
    for (int i = 0; i < BK_KINDS; i++)
        if (!strcmp(buf, KIT_TYPES[i])) *type = i;
    for (int r = 0; colon && r < REGION_COUNT; r++)
        if (!strcmp(colon + 1, KIT_REGIONS[r])) *region = r;
    if (*type < 0) {
        printf("--edificios:");
        for (int i = 0; i < BK_KINDS; i++) printf(" %s%s", KIT_TYPES[i], i + 1 < BK_KINDS ? "," : " (y :region)\n");
        return;
    }
    int only = -1, n = 0; // lo que hay en una sola region (la ciudad enterrada, las obras de la tribu): esa fila
    for (int r = 0; r < REGION_COUNT; r++)
        if (bk_available((BkType)*type, (Region)r)) only = r, n++;
    if (*region < 0 && n == 1) *region = only;
}

// Donde va cada uno: las variantes a lo largo de x, las regiones (filas) a lo largo de z.
static Vector3 kit_spot(const Terrain *t, int type, int row, int variant) {
    float sp = type == BK_RUIN_TOWN                         ? 52.0f // la planta, de 44 m
             : type == BK_RUIN_FORT || type == BK_RUIN_CITY ? 34.0f
             : type == BK_PALACE || type == BK_GATE         ? 24.0f
             : type == BK_BARRACKS                          ? 18.0f
             : type == BK_CORRAL                            ? 14.0f
             : type == BK_WATCHTOWER || type == BK_SMITHY   ? 8.0f
             : type >= BK_SHELTER                           ? 6.0f
                                                            : 15.0f;
    float x = 34.0f + (float)variant * sp, z = 30.0f + (float)row * sp;
    return (Vector3){ x, terrain_height(t, x, z), z };
}

// La vista de las formaciones del paisaje (--formaciones desierto|hielo|costa): las cuatro variantes de cada una, en
// filas, como el kit de edificios.
static const struct {
    const char *arg;
    int n;
    VoxFeature kind[4];
    const char *name[4];
} FEAT_GROUPS[] = {
    { "desierto", 4, { VF_MESA, VF_HOODOO, VF_ARCH, VF_CHALK }, { N_("los farallones de arenisca"), N_("los hongos de arenisca"), N_("los arcos de arenisca"), N_("la creta blanca") } },
    { "hielo", 3, { VF_SERAC, VF_ICEBERG, VF_FLOE }, { N_("los bloques de hielo del glaciar"), N_("los témpanos de los lagos"), N_("los témpanos del mar") } },
    { "costa", 3, { VF_BASALT, VF_SEA_STACK, VF_BOULDER }, { N_("los basaltos"), N_("los farallones del mar"), N_("los cantos rodados") } },
};

static Vector3 feat_spot(const Terrain *t, int row, int variant) {
    float x = 34.0f + (float)variant * 26.0f, z = 30.0f + (float)row * 26.0f;
    return (Vector3){ x, terrain_height(t, x, z), z };
}

// --desde: hacia donde queda la camara de --ver (el modelo mira a +X): de frente, de tres cuartos (adelante, a un
// costado y un poco arriba), de lado (de canto, a la altura del objeto) o de atras; sin --desde, la de siempre.
static Vector3 view_from_dir(const char *from, Vector3 fallback) {
    if (!from) return fallback;
    if (!strcmp(from, "frente")) return (Vector3){ 1.0f, 0.0f, 0.0f };
    if (!strcmp(from, "tres_cuartos")) return (Vector3){ 1.0f, 0.25f, 0.8f };
    if (!strcmp(from, "lado")) return (Vector3){ 0.0f, 0.0f, 1.0f };
    if (!strcmp(from, "atras")) return (Vector3){ -1.0f, 0.0f, 0.0f };
    return fallback;
}

int main(int argc, char **argv) {
    const char *shot_path = NULL;
    int shot_frames = 90;
    int shot_seq = 0, shot_step = 1; // --secuencia K [cada]: K fotos antes de la final, una cada `cada` cuadros (<foto>_00.png...)
    bool simulate_no_keyboard = false;
    bool gallery_mode = false;
    const char *view_id = NULL; // --ver: el id a mirar de cerca
    int patron_demo = 0;        // --patron guardado|empunado (con --ver <cuerpo>): el equipo del patron puesto, de cerca
    bool patron_back = false;   // --patron-atras: de espaldas
    const char *view_from = NULL; // --desde: la camara de --ver de frente, de tres cuartos, de lado o de atras
    const char *view_body = "personaje.base.cuerpo_comun"; // --cuerpo: el maniqui que lleva el casco de --ver
    int kit_type = -1, kit_region = -1; // --edificios: el tipo del kit y la region (-1: todas)
    int feat_group = -1;                // --formaciones: el grupo (FEAT_GROUPS)
    int start_day = 1;
    float start_minute = 4.0f; // la partida empieza a media manana
    bool start_pos = false;
    const char *start_trap = NULL, *start_enemies = NULL;
    bool start_wounds = false, start_aim = false, start_lake = false, start_fire = false, start_menu = false;
    bool start_crouch = false, start_target = false;
    int start_back = 0; // prueba: 1 a la espalda del primer enemigo, 2 ademas con el de rehen
    const char *start_breath = NULL; // prueba: --ultimo-aliento rodillas|en_pie|muerte (al cuadro 20)
    float start_stamina = -1.0f;     // prueba: --aguante 0..1 (al cuadro 20): la guardia que se cansa (K)
    const char *start_hands = NULL; // prueba: "escudo" (la espada enfundada), "espada" (el escudo a la espalda) o "nada"
    bool start_cover = false; // prueba: junto al obstaculo mas cercano, a cubierto (C, A4)
    const char *start_cave = NULL; // prueba: --cueva tipo[:lugar] (src/game/cave_game.h, cv_test_enter)
    int start_renown = 0;          // prueba: --renombre N (D8): N combates ganados seguidos
    bool start_torch = false;      // prueba: --antorcha, encendida en la mano izquierda
    bool start_cave_f = false;     // prueba: --cueva-f, como pulsar F adentro (al cuadro 20)
    bool start_explore = false;    // prueba: --explorar, F en la boca de la cueva mas cercana (al cuadro 8)
    float start_explore_at = -1.0f; // prueba: --entrada-fase s, la escena de entrada ya en ese segundo
    float start_walk = 0.0f;       // prueba: --caminar adelante|atras (desde el cuadro 7)
    int start_escort = -1; // prueba: con la escolta fuera y esa orden (SquadOrder)
    bool start_raid = false, start_guards = false; // prueba: un asalto al campamento; dos soldados de guardia
    MenuScreen start_menu_screen = MENU_TITLE;
    int start_help_page = 0; // prueba: --pagina N del instructivo
    unsigned start_seed = WORLD_SEED; // --semilla N: el mundo (sin ella, cada partida nueva del menu sortea uno)
    const char *map_path = NULL;      // --mapa-mundo archivo.png: el mapa general del mundo, y sale
    const char *start_goto = NULL;    // --ir lugar: a un sitio del mundo (ver go_to)
    const char *start_trade = NULL;   // --comerciar: raiz, vender, comprar, ciudad, caravana, asaltar, saquear o campos (src/game/trade_game.h)
    const char *start_siege = NULL;   // --asedio: puerta, trepa, escala, fuego, quemada, salida, rendicion, tomada, expedicion o ejercito (src/game/city_game.h)
    const char *start_ride = NULL;    // --montado: lanza, pesada, parto, agotado (sin correr), trote (con sigilo), galope o quieto (src/game/combat_game.h); sigue derecho
    float start_cam_turn = 0.0f;      // --giro-camara grados: la camara girada respecto del jinete (--montado) o del jugador (90: de lado)
    bool start_breed = false;         // --cria: en el campamento inicial, una yegua por parir, un semental y un potro por crecer
    const char *start_hare = NULL;    // --liebre paso|galope: una liebre que cruza de lado delante de la camara (fg_test_hare)
    const char *start_effect = NULL;  // --efecto <nombre>: ese efecto de assets/efectos.tsv delante del jugador, cada 15 cuadros
    bool start_clash = false;         // --choque: un bandido y el jugador golpean a la vez (cb_test_clash); la foto, en el choque
    const char *start_arms = NULL;    // --armas pelea|bruto|suelo|perfecta|lanza|desarmado: las armas de la gente (cb_test_arms)
    int start_fall = -1;              // --caida <cuadro>: un jinete viene al galope y en ese cuadro cae herido de muerte
    int start_legend_down = -1;       // --leyenda-vencida <cuadro>: el legendario cercano cae abatido, con el jugador al lado
    int start_legend_talk = 0;        // --hablar leyenda: frente al amigo, hablandole (2: leyenda-sumar, y acepta)
    bool start_forge = false;         // --forja: la forja movil, hierro, carbon y un sable fragil empuñado; pica la veta y hace puntas
    const char *start_migrate = NULL; // --migrar: marcha (levanta el campamento inicial y camina) o plantar (y lo planta a 170 m)
    bool start_diag = false;          // --diagnostico: el panel de Ctrl+D abierto
    int start_picker = -1;
    int start_slot = -1;              // --usar-casilla N: pulsa la casilla N de la barra rapida (1..9, 0 la decima) en el cuadro 30
    int start_slot_frame = 30;
    struct { KeyAction a; int frame, hold; } start_keys[6]; // --tecla h|j|k|l|f|t cuadro [cuadros abajo]
    int start_key_n = 0;
    float start_heading = -1.0f;      // --rumbo grados: hacia donde mira la camara (0 sur, 90 este, 180 norte, 270 oeste)
    float start_pitch = -1.0f;        // --camara inclinacion: 0.05 casi de canto (se ve el cielo), 1.25 desde arriba
    int start_view = -1;              // --vista cerca|media|lejos (src/sim/camview.h); si no, la guardada
    int map_size = 1024;
    bool start_orbital = false;       // --orbital [grados] [inclinacion]: la vista orbital
    float start_orbit_deg = 30.0f, start_orbit_tilt = 0.55f;
    bool seed_given = false;
    int start_save = -1, start_load = -1;
    const char *selftest_dir = NULL; // --probar-partidas dir: las partidas de referencia (tests/partidas), y sale
    bool selftest_rewrite = false;   // --rehacer-resumenes: reescribe los resumenes esperados
    const char *convert_from = NULL, *convert_to = NULL; // --convertir-partida a b: la reescribe en el formato de hoy, y sale
    int start_pause = 0;  // prueba: 1 pausa, 2 guardar, 3 controles (F1), sobre la partida
    int start_tab = -1;
    bool start_tasks = false; // prueba: la tribu sale a cazar, explorar, pastorear y hacer guardia
    const char *start_place = NULL; // prueba: ubicar una obra en el campamento inicial (la vista aerea)
    bool start_corral = false; // prueba: un corral delante, con seis animales de la tribu que siguen al jugador
    int start_talk = 0;      // prueba: 1 hablar con el druida, 2 con el orfebre
    int start_equip_tab = -1; // prueba: pestaña del equipo (1 ropa, 2 joyas, 3 tatuajes)   // prueba: menu de acciones (L) abierto en esa pestaña
    bool start_loot = false; // prueba: bolsas de botin delante
    bool start_inv = false, start_equip = false; // pruebas: guardar al final en ese hueco / cargar al empezar
    const char *start_wear[8];  // --puesto id (prueba): lo que se pone el jugador, armadura o ropa (hasta 8)
    int start_wears = 0;
    bool start_bare = false;    // --desnudo (prueba): sin armadura ni ropa, salvo lo de --puesto (las mudas del protagonista)
    float start_x = 0.0f, start_z = 0.0f;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--screenshot") && i + 1 < argc) shot_path = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) shot_frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--secuencia") && i + 1 < argc) {
            shot_seq = atoi(argv[++i]);
            if (i + 1 < argc && argv[i + 1][0] >= '1' && argv[i + 1][0] <= '9') shot_step = atoi(argv[++i]);
        }
        else if (!strcmp(argv[i], "--sin-teclado")) simulate_no_keyboard = true;
        else if (!strcmp(argv[i], "--galeria")) gallery_mode = true;
        else if (!strcmp(argv[i], "--ver") && i + 1 < argc) gallery_mode = true, view_id = argv[++i];
        else if (!strcmp(argv[i], "--patron") && i + 1 < argc) patron_demo = !strcmp(argv[++i], "empunado") ? 2 : 1;
        else if (!strcmp(argv[i], "--patron-atras")) patron_back = true;
        else if (!strcmp(argv[i], "--desde") && i + 1 < argc) {
            view_from = argv[++i];
            if (strcmp(view_from, "frente") && strcmp(view_from, "tres_cuartos") && strcmp(view_from, "lado") && strcmp(view_from, "atras")) {
                printf("--desde: frente, tres_cuartos, lado o atras\n");
                view_from = NULL;
            }
        }
        else if (!strcmp(argv[i], "--cuerpo") && i + 1 < argc) view_body = argv[++i];
        else if (!strcmp(argv[i], "--edificios") && i + 1 < argc) {
            gallery_mode = true;
            kit_parse(argv[++i], &kit_type, &kit_region);
        }
        else if (!strcmp(argv[i], "--formaciones") && i + 1 < argc) {
            gallery_mode = true, i++;
            for (int k = 0; k < (int)(sizeof(FEAT_GROUPS) / sizeof(FEAT_GROUPS[0])); k++)
                if (!strcmp(argv[i], FEAT_GROUPS[k].arg)) feat_group = k;
            if (feat_group < 0) printf("--formaciones: desierto, hielo o costa\n");
        }
        else if (!strcmp(argv[i], "--dia") && i + 1 < argc) start_day = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--minuto") && i + 1 < argc) start_minute = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--trampa") && i + 1 < argc) start_trap = argv[++i];
        else if (!strcmp(argv[i], "--enemigos") && i + 1 < argc) start_enemies = argv[++i];
        else if (!strcmp(argv[i], "--heridas")) start_wounds = true;
        else if (!strcmp(argv[i], "--apuntar")) start_aim = true;
        else if (!strcmp(argv[i], "--agachado")) start_crouch = true;
        else if (!strcmp(argv[i], "--objetivo")) start_target = true;
        else if (!strcmp(argv[i], "--espalda")) start_back = 1;
        else if (!strcmp(argv[i], "--rehen")) start_back = 2;
        else if (!strcmp(argv[i], "--ultimo-aliento") && i + 1 < argc) start_breath = argv[++i];
        else if (!strcmp(argv[i], "--aguante") && i + 1 < argc) start_stamina = fminf(1.0f, fmaxf(0.0f, (float)atof(argv[++i])));
        else if (!strcmp(argv[i], "--manos") && i + 1 < argc) start_hands = argv[++i];
        else if (!strcmp(argv[i], "--cueva") && i + 1 < argc) start_cave = argv[++i];
        else if (!strcmp(argv[i], "--renombre") && i + 1 < argc) start_renown = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--antorcha")) start_torch = true;
        else if (!strcmp(argv[i], "--cueva-f")) start_cave_f = true;
        else if (!strcmp(argv[i], "--explorar")) start_explore = true;
        else if (!strcmp(argv[i], "--entrada-fase") && i + 1 < argc) start_explore = true, start_explore_at = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--caminar") && i + 1 < argc) start_walk = !strcmp(argv[++i], "atras") ? -1.0f : 1.0f;
        else if (!strcmp(argv[i], "--cubierto")) start_cover = true;
        else if (!strcmp(argv[i], "--asalto")) start_raid = true;
        else if (!strcmp(argv[i], "--guardias")) start_guards = true;
        else if (!strcmp(argv[i], "--escolta")) { // [atacar|defender|seguir]
            start_escort = ORDER_ATTACK;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                const char *o = argv[++i];
                start_escort = !strcmp(o, "defender") ? ORDER_DEFEND : !strcmp(o, "seguir") ? ORDER_FOLLOW : ORDER_ATTACK;
            }
        }
        else if (!strcmp(argv[i], "--lago")) start_lake = true;
        else if (!strcmp(argv[i], "--mapa-mundo") && i + 1 < argc) map_path = argv[++i];
        else if (!strcmp(argv[i], "--ir") && i + 1 < argc) start_goto = argv[++i];
        else if (!strcmp(argv[i], "--diagnostico")) start_diag = true;
        else if (!strcmp(argv[i], "--tactil")) g_force_touch = true;
        else if (!strcmp(argv[i], "--sin-shader")) terrain_water_shader_off(), terrain_ground_shader_off(); // el agua y el suelo de antes (prueba del respaldo)
        else if (!strcmp(argv[i], "--sin-decorado")) g_no_decor = true; // sin el decorado de OpenGameArt (src/sim/decor.h)
        else if (!strcmp(argv[i], "--perf")) g_perf = true; // lo que tarda cada parte del cuadro, desde el cuadro 10
        else if (!strcmp(argv[i], "--censo-decorado")) g_decor_census = true; // cuantos de cada modelo en el mundo entero, y sale
        else if (!strcmp(argv[i], "--selector") && i + 1 < argc) start_picker = atoi(argv[++i]) - 1; // prueba: el selector de una casilla
        else if (!strcmp(argv[i], "--tecla") && i + 2 < argc && start_key_n < 6) { // prueba: una accion de combate o F/T en un cuadro
            const char *k = argv[++i];
            int at = atoi(argv[++i]), hold = 1;
            if (i + 1 < argc && argv[i + 1][0] != '-') hold = atoi(argv[++i]);
            KeyAction a = !strcmp(k, "h") ? KA_ATTACK : !strcmp(k, "j") ? KA_PARRY : !strcmp(k, "k") ? KA_BLOCK : !strcmp(k, "l") ? KA_CHARGE
                        : !strcmp(k, "t") ? KA_THROW : KA_INTERACT;
            start_keys[start_key_n].a = a, start_keys[start_key_n].frame = at, start_keys[start_key_n].hold = hold;
            start_key_n++;
        }
        else if (!strcmp(argv[i], "--usar-casilla") && i + 1 < argc) { // prueba: la tecla de una casilla (el odre, 3); [cuadro]
            int n = atoi(argv[++i]);
            start_slot = n == 0 ? 9 : n - 1;
            if (i + 1 < argc && argv[i + 1][0] != '-') start_slot_frame = atoi(argv[++i]);
        }
        else if (!strcmp(argv[i], "--rumbo") && i + 1 < argc) start_heading = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--camara") && i + 1 < argc) start_pitch = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--vista") && i + 1 < argc) {
            start_view = camview_parse(argv[++i]);
            if (start_view < 0) printf("--vista: cerca, media o lejos\n");
        }
        else if (!strcmp(argv[i], "--dron") && i + 1 < argc) g_drone = (float)atof(argv[++i]); // la camara lejos, para ver una ciudad entera
        else if (!strcmp(argv[i], "--mapa-tam") && i + 1 < argc) map_size = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--orbital")) {
            start_orbital = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') start_orbit_deg = (float)atof(argv[++i]);
            if (i + 1 < argc && argv[i + 1][0] != '-') start_orbit_tilt = (float)atof(argv[++i]);
        }
        else if (!strcmp(argv[i], "--incendio")) start_fire = true;
        else if (!strcmp(argv[i], "--menu")) start_menu = true;
        else if (!strcmp(argv[i], "--inventario")) start_inv = true;
        else if (!strcmp(argv[i], "--pestana") && i + 1 < argc) start_tab = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--botin")) start_loot = true;
        else if (!strcmp(argv[i], "--comerciar") && i + 1 < argc) start_trade = argv[++i];
        else if (!strcmp(argv[i], "--asedio") && i + 1 < argc) start_siege = argv[++i];
        else if (!strcmp(argv[i], "--montado") && i + 1 < argc) start_ride = argv[++i];
        else if (!strcmp(argv[i], "--giro-camara") && i + 1 < argc) start_cam_turn = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--cria")) start_breed = true;
        else if (!strcmp(argv[i], "--liebre") && i + 1 < argc) start_hare = argv[++i];
        else if (!strcmp(argv[i], "--efecto") && i + 1 < argc) start_effect = argv[++i];
        else if (!strcmp(argv[i], "--choque")) start_clash = true;
        else if (!strcmp(argv[i], "--armas") && i + 1 < argc) start_arms = argv[++i];
        else if (!strcmp(argv[i], "--caida") && i + 1 < argc) start_fall = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--leyenda-vencida") && i + 1 < argc) start_legend_down = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--forja")) start_forge = true; // con --ir veta, la pica
        else if (!strcmp(argv[i], "--migrar") && i + 1 < argc) start_migrate = argv[++i];
        else if (!strcmp(argv[i], "--hablar") && i + 1 < argc && !strncmp(argv[i + 1], "leyenda", 7)) {
            start_legend_talk = strstr(argv[++i], "-sumar") ? 2 : 1;
        } else if (!strcmp(argv[i], "--hablar") && i + 1 < argc) {
            i++;
            start_talk = !strcmp(argv[i], "orfebre") ? 2 : !strcmp(argv[i], "guardian") ? 3 : 1;
        } else if (!strcmp(argv[i], "--fundar")) start_talk = 4;
        else if (!strcmp(argv[i], "--ordenes")) start_talk = 5;
        else if (!strcmp(argv[i], "--despachar")) start_talk = 6;
        else if (!strcmp(argv[i], "--pobladores")) start_talk = 7;
        else if (!strcmp(argv[i], "--tareas")) start_tasks = true;
        else if (!strcmp(argv[i], "--corral")) start_corral = true; // con --tecla f 30, entran; con otra F, salen
        else if (!strcmp(argv[i], "--ubicar") && i + 1 < argc) start_place = argv[++i]; // refugio, empalizada, muro, torre...
        else if (!strcmp(argv[i], "--ropa")) start_equip = true, start_equip_tab = 1;
        else if (!strcmp(argv[i], "--joyas")) start_equip = true, start_equip_tab = 2;
        else if (!strcmp(argv[i], "--tatuajes")) start_equip = true, start_equip_tab = 3;
        else if (!strcmp(argv[i], "--pausa")) start_pause = 1;
        else if (!strcmp(argv[i], "--guardar")) start_pause = 2;
        else if (!strcmp(argv[i], "--controles")) start_pause = 3;
        else if (!strcmp(argv[i], "--equipo")) start_equip = true;
        else if (!strcmp(argv[i], "--puesto") && i + 1 < argc) {
            if (start_wears < 8) start_wear[start_wears++] = argv[i + 1];
            i++;
        } else if (!strcmp(argv[i], "--desnudo")) start_bare = true;
        else if (!strcmp(argv[i], "--autoguardar") && i + 1 < argc) start_save = atoi(argv[++i]) - 1;
        else if (!strcmp(argv[i], "--cargar") && i + 1 < argc) start_load = atoi(argv[++i]) - 1;
        else if (!strcmp(argv[i], "--probar-partidas") && i + 1 < argc) selftest_dir = argv[++i];
        else if (!strcmp(argv[i], "--rehacer-resumenes")) selftest_rewrite = true;
        else if (!strcmp(argv[i], "--convertir-partida") && i + 2 < argc) convert_from = argv[++i], convert_to = argv[++i];
        else if (!strcmp(argv[i], "--instructivo")) start_menu = true, start_menu_screen = MENU_HELP;
        else if (!strcmp(argv[i], "--semilla") && i + 1 < argc) start_seed = (unsigned)strtoul(argv[++i], NULL, 10), seed_given = true;
        else if (!strcmp(argv[i], "--pagina") && i + 1 < argc) start_menu = true, start_menu_screen = MENU_HELP, start_help_page = atoi(argv[++i]) - 1;
        else if (!strcmp(argv[i], "--huecos")) start_menu = true, start_menu_screen = MENU_LOAD;
        else if (!strcmp(argv[i], "--pos") && i + 2 < argc) {
            start_pos = true;
            start_x = (float)atof(argv[++i]);
            start_z = (float)atof(argv[++i]);
        }
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
#if defined(__ANDROID__)
    InitWindow(0, 0, GAME_TITLE " - " GAME_SUBTITLE); // pantalla completa del dispositivo
#else
    InitWindow(VIRTUAL_W * 2, VIRTUAL_H * 2, GAME_TITLE " - " GAME_SUBTITLE);
    { // el logo en la barra de la ventana (en Android, el icono va en el APK)
        Image icon = LoadImage(platform_asset_path("assets/ui/icono.png"));
        if (icon.data) SetWindowIcon(icon), UnloadImage(icon);
    }
#endif
    SetTargetFPS(60);

    // Contexto nuevo: lo que los modulos guardaban de una corrida anterior (Android) ya no vale.
    terrain_forget_gpu();
    trees_forget_gpu();
    clouds_forget_gpu();
    model_light_init(); // la luz de los cuerpos, los animales y el equipo: antes de cargar sus modelos
    voxs_forget_gpu();
    cs_forget_gpu(); // la escena de una cueva (y sus modelos de voxeles)
    cp_forget_gpu();
    hearth_forget_gpu();
    RenderTexture2D lowres = LoadRenderTexture(VIRTUAL_W, VIRTUAL_H);
    SetTextureFilter(lowres.texture, TEXTURE_FILTER_POINT); // pixeles nitidos al escalar

    static Terrain terrain; // unos 0,9 MB: fuera de la pila (la del hilo del juego es de 1 MB en Windows y en Android)
    terrain_init(&terrain, start_seed);
    if (g_decor_census) { // el decorado natural en todo el mundo (src/sim/decor.h), sin abrir la ventana del juego
        int per_kind[DECOR_KINDS], why[DECOR_CLASSES][5];
        terrain_decor_census(&terrain, per_kind, why);
        static const char *CLS[3] = { "crestas", "grandes", "medianos" };
        for (int c = 0; c < 3; c++)
            printf("Censo %s: %d van; descartadas por la zona %d, ceden %d, sin suelo %d, pisan un arbol %d\n", CLS[c], why[c][4], why[c][0], why[c][1],
                   why[c][2], why[c][3]);
        for (int k = 0; k < DECOR_KINDS; k++)
            if (decor_norm((DecorKind)k)->cls <= DECOR_CLASS_MEDIUM) printf("  %-58s %d\n", decor_norm((DecorKind)k)->id, per_kind[k]);
        return 0;
    }
    if (map_path) { // el mapa general del mundo (con la nieve de verano) y nada mas
        bool ok = worldmap_export(terrain.world, map_path, map_size > 64 ? map_size : 1024, terrain.plain + 40.0f);
        printf("%s %s\n", ok ? "Mapa escrito:" : "No se pudo escribir", map_path);
        CloseWindow();
        return ok ? 0 : 1;
    }
    Camp camp;
    camp_init(&camp, &terrain, platform_asset_path("assets/models/estructura/vivienda/yurta_comun.glb"));
    WorldView view = { 0 };
    bool orbital = start_orbital;
    float orbit_angle = start_orbit_deg * DEG2RAD, orbit_tilt = start_orbit_tilt;
    Player player;
    player_init(&player, &terrain);

    Kingdom overlord;
    Troop troop;
    Rng rng;
    float world_time = 0.0f;
    int day = 1;
    Sky sky;
    sky_init(&sky, WORLD_SEED);
    hearth_init();
    WeatherFx weather;
    weather_init(&weather, WORLD_SEED);
    int last_champion = -1;  // id del ultimo gran guerrero encontrado
    bool show_card = false;
    memmap_init(&g_memory);
    cv_set_memory(&g_memory); // D10: lo que marcan los trozos de mapa de los escondites
    Minimap minimap;
    minimap_init(&minimap, MINIMAP_RADIUS, 3.0f); // 3 m por pixel: 150 m de radio
    char log[128] = "";
    char *inv_text = LoadFileText(platform_asset_path("assets/inventario.tsv"));
    if (inv_text) {
        inventory_parse(&g_inventory, inv_text);
        UnloadFileText(inv_text);
    }
    fxg_init(); // las particulas: assets/efectos.tsv
    props_init(&g_props, &g_inventory);
    hearth_set_base(fire_base_model); // las fogatas de hearth.c, con el modelo de la fogata
    ga_set_player_armor(&g_combat.armor); // lo que lleva puesto el protagonista (sobre su modelo)
    trees_init(&g_inventory); // los arboles del mundo: su .vox y su alto, del inventario
    CameraRig rig = { .yaw = PI, .eye = 1.6f };
    settings_init(); // idioma (y sus traducciones), antes del primer texto de la partida
    au_init(); // el sonido: el ambiente natural y lo que pasa (src/game/audio_game.c)
    au_set_volume(settings_volume());
    camera_set_view(&rig, (CamView)(start_view >= 0 ? start_view : settings_camera()), true); // --vista, o la guardada
    GameState gs = { &world_time, &day, &last_champion, &rig.yaw, &rng, &player, &overlord, &troop, &g_actions,
                     &g_props, &g_combat, &g_hazards, &g_dz, &g_memory, &g_inventory };
    game_new(&gs, &terrain, &camp, start_seed, start_day, start_minute, log, sizeof(log));
    if (selftest_dir) { // prueba: las partidas de referencia cargan igual que siempre
        int fails = save_selftest(selftest_dir, &gs, selftest_rewrite);
        CloseWindow();
        return fails ? 1 : 0;
    }
    if (convert_from) { // una partida (de cualquier version que este build lea) al formato de hoy
        SaveInfo info;
        char err[256] = "";
        bool ok = save_peek(convert_from, &info) && save_read_file(convert_from, &gs, err, sizeof(err)) &&
                  save_write_file(convert_to, &gs, info.saved_at, err, sizeof(err));
        printf("%s %s -> %s %s\n", ok ? "Convertida:" : "No se pudo convertir:", convert_from, convert_to, err);
        CloseWindow();
        return ok ? 0 : 1;
    }
    if (gallery_mode) world_time = 4.0f * 60.0f;
    if (start_pos) {
        player.pos = (Vector3){ start_x, terrain_height(&terrain, start_x, start_z), start_z };
    }
    if (start_lake && !gallery_mode) { // prueba: en la orilla del lago mas cercano, mirando al agua
        for (float r = 20.0f; r < 400.0f; r += 6.0f) {
            bool found = false;
            for (int k = 0; k < 24 && !found; k++) {
                float a = (float)k * PI / 12.0f, x = cosf(a) * r, z = sinf(a) * r;
                if (terrain_water(&terrain, x, z) < terrain_height(&terrain, x, z) + 2.0f) continue;
                for (float back = 0.0f; back < r; back += 1.0f) { // hacia el campamento, hasta la orilla
                    float bx = cosf(a) * (r - back), bz = sinf(a) * (r - back);
                    if (terrain_water(&terrain, bx, bz) < terrain_height(&terrain, bx, bz) - 0.1f) {
                        player.pos = (Vector3){ bx, terrain_height(&terrain, bx, bz), bz };
                        player.yaw = atan2f(cosf(a), sinf(a));
                        found = true;
                        break;
                    }
                }
            }
            if (found) break;
        }
    }

    if (start_goto && !gallery_mode) go_to(&terrain, &player, start_goto, world_time);
    if (start_goto && !gallery_mode && !strcmp(start_goto, "hoguera"))
        props_add(&g_props, "estructura.campamento.hoguera", (Vector3){ 3.0f, terrain_height(&terrain, 3.0f, -2.0f), -2.0f }, 0.0f);

    Gallery gallery = { 0 };
    const GalleryEntry *seen = NULL; // --ver
    const InvItem *helmet_body = NULL; // --ver <casco>: el maniqui que lo lleva puesto
    const float helmet_time = 1.0f;    // el instante de su pose idle (el dibujo y la camara, el mismo)
    if (gallery_mode && gallery_init(&gallery, &terrain, (Vector3){ 100.0f, 0.0f, 60.0f })) {
        player.pos = gallery.start;
        player.pos.y = terrain_height(&terrain, player.pos.x, player.pos.z);
        player.yaw = PI; // mirando a -Z, hacia las filas
        snprintf(log, sizeof(log), T("Galeria: %d objetos (%d con modelo)."), gallery.count, gallery.loaded);
        seen = view_id ? gallery_find(&gallery, view_id) : NULL;
        if (kit_type >= 0 || feat_group >= 0) { // fuera de cuadro, y el suelo de verano
            player.pos = (Vector3){ 10.0f, terrain_height(&terrain, 10.0f, 12.0f), 12.0f };
            Climate summer = climate_at(10.0f * GAME_SECONDS_PER_DAY + 400.0f, terrain.seed);
            apply_climate_look(&terrain, &summer);
        }
        if (seen) { // solo ese, y el jugador al costado (-Z), para comparar el tamaño
            const InvItem *it = seen->item;
            gallery.solo = seen;
            player.pos = (Vector3){ seen->pos.x, seen->pos.y, seen->pos.z - fmaxf(it->w, 0.4f) * 0.5f - 1.2f };
            player.yaw = PI * 0.5f; // mirando a +X, como el modelo
            printf("Ver: %s (%s)\n", it->id, seen->loaded ? "modelo" : "marcador: sin modelo");
            if (!strncmp(it->id, "armadura.casco.", 15)) { // un casco: en la cabeza del maniqui, no en el suelo
                helmet_body = inventory_find(&g_inventory, view_body);
                if (!helmet_body || !props_has_model(&g_props, helmet_body)) {
                    printf("Ver: el cuerpo %s no tiene modelo; el casco va solo\n", view_body);
                    helmet_body = NULL;
                }
            }
        } else if (view_id) {
            printf("Ver: %s no esta en el inventario\n", view_id);
        }
    } else {
        gallery_mode = false;
    }

    Camera3D cam = { .up = { 0, 1, 0 }, .fovy = 55.0f, .projection = CAMERA_PERSPECTIVE };
    if (start_lake || start_goto) rig.yaw = player.yaw; // mirando al agua (o a lo que interesa)
    if (start_pitch >= 0.0f) rig.pitch = rig.want_pitch = start_pitch;
    if (start_heading >= 0.0f) rig.yaw = player.yaw = start_heading * DEG2RAD;

    // Menu de entrada: al arrancar normalmente; las pruebas (--screenshot, --galeria...) van
    // directo a la partida salvo que pidan el menu (--menu, --instructivo, --huecos).
    TitleMenu menu;
    menu_init(&menu);
    static TitleScene title_scene; // la pantalla de inicio: el video, la loma con la yurta y el logo en 3D
    menu.scene = ts_init(&title_scene, &g_props, &g_inventory);
    menu.scene_logo = ts_has_logo(&title_scene);
    icons_load();
    bool in_game = gallery_mode || (shot_path && !start_menu);
    if (!in_game) menu_open(&menu, MENU_TITLE);
    if (start_menu && start_menu_screen != MENU_TITLE) menu_open(&menu, start_menu_screen);
    if (start_help_page > 0) menu.page = start_help_page;
    bool show_controls = false, quit = false;
    char last_log[128] = "";
    float log_age = 99.0f;
    Image pause_shot = { 0 }; // la partida al pausar (minifoto de la partida guardada)
    char err[120];

    int frame = 0;
    bool has_keyboard = platform_has_keyboard() && !simulate_no_keyboard;
    bool keyboard_override = false; // «jugar igual»: un toque sobre el aviso, o cualquier tecla que llegue
    bool show_diag = start_diag;
    SetExitKey(KEY_NULL); // Esc abre el menu
    while (!WindowShouldClose() && !quit) {
        float dt = fminf(GetFrameTime(), 0.05f);
        perf_begin(PERF_SIM);
        input_update();
        if (input_last_key() && !simulate_no_keyboard) {
            keyboard_override = true;
            has_keyboard = true;
        } // llego una tecla: hay teclado; no bloquear esta misma entrada
        if (!has_keyboard && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) keyboard_override = true;
        if (input_pressed(IN_DIAG)) show_diag = !show_diag;
        input_set_debug(show_diag);
        { // el puntero (raton o dedo) en la pantalla virtual de 640x360
            float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
            float k = fminf(sw / VIRTUAL_W, sh / VIRTUAL_H);
            Vector2 m = GetMousePosition();
            Vector2 v = { (m.x - (sw - VIRTUAL_W * k) * 0.5f) / k, (m.y - (sh - VIRTUAL_H * k) * 0.5f) / k };
            // Se movio si cambio de sitio desde el cuadro anterior (al menos medio pixel). No sirve
            // GetMouseDelta: en Android raylib solo la renueva con cada evento tactil y queda fija
            // en lo ultimo, asi que los menus creian que el puntero se movia siempre y le
            // devolvian el cursor a lo que tenia debajo (las flechas parecian enloquecidas).
            static Vector2 last_v = { -1000.0f, -1000.0f };
            bool moved = fabsf(v.x - last_v.x) + fabsf(v.y - last_v.y) >= 0.5f && last_v.x > -999.0f;
            last_v = v;
            ui_pointer_frame(v, moved, IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
        }
        if (frame % 30 == 0) has_keyboard = (platform_has_keyboard() && !simulate_no_keyboard) || keyboard_override; // conexion en caliente
        frame++;
        if (frame == 10) perf_restart(); // --perf: lo de despues de cargar
        hud_frame_begin();
        if (start_picker >= 0 && frame == 10) hud_open_picker(start_picker), start_picker = -1;
        if (start_slot >= 0 && frame == start_slot_frame) hud_test_press(start_slot), start_slot = -1;
        for (int k = 0; k < start_key_n; k++)
            if (frame == start_keys[k].frame) input_test_hold(start_keys[k].a, start_keys[k].hold);
        if (start_pause && frame == 10 && in_game) { // prueba: la pausa (o guardar) sobre la partida
            if (start_pause == 3) {
                show_controls = true;
            } else {
                pause_shot = LoadImageFromTexture(lowres.texture);
                ImageFlipVertical(&pause_shot);
                menu_open(&menu, MENU_PAUSE);
                if (start_pause == 2) menu_open(&menu, MENU_SAVE);
            }
            start_pause = 0;
        }
        // Esc en la partida: pausa (antes, una foto para la partida guardada).
        if (in_game && !gallery_mode && !orbital && !menu_visible(&menu) && !ig_blocks_input(&g_actions) && !cv_cutscene_active() && input_pressed(IN_PAUSE)) {
            if (ga_menu_open(&g_actions)) {
                g_actions.menu_open = false;
            } else {
                if (pause_shot.data) UnloadImage(pause_shot);
                pause_shot = LoadImageFromTexture(lowres.texture);
                ImageFlipVertical(&pause_shot);
                menu_open(&menu, MENU_PAUSE);
            }
        } else if (menu_visible(&menu) && has_keyboard) {
            switch (menu_update(&menu, dt)) {
            case MENU_NEW_GAME:
                game_new(&gs, &terrain, &camp, seed_given ? start_seed : fresh_seed(), 1, 4.0f, log, sizeof(log));
                cv_reset(); // afuera de toda cueva
                in_game = true;
                menu.screen = MENU_HIDDEN;
                break;
            case MENU_CONTINUE: menu.screen = MENU_HIDDEN; break;
            case MENU_LOAD_SLOT:
                if (save_read(menu.slot, &gs, err, sizeof(err))) {
                    world_reset(&terrain, &camp, g_hazards.seed); // el mundo de esa partida
                    cv_reset(); // se guardo en la boca: aparece afuera
                    in_game = true;
                    menu.screen = MENU_HIDDEN;
                    snprintf(log, sizeof(log), T("Partida cargada (hueco %d)."), menu.slot + 1);
                    if (ashore(&terrain, &player))
                        snprintf(log, sizeof(log), T("Partida cargada (hueco %d): donde estabas ahora hay agua y apareces en la orilla."), menu.slot + 1);
                } else {
                    menu_message(&menu, err);
                }
                break;
            case MENU_SAVE_SLOT:
                if (save_write(menu.slot, &gs, pause_shot, err, sizeof(err))) {
                    menu_open(&menu, MENU_SAVE);
                    menu_message(&menu, TextFormat(T("Partida guardada en el hueco %d."), menu.cursor + 1));
                } else {
                    menu_message(&menu, err);
                }
                break;
            case MENU_TO_TITLE:
                in_game = false;
                menu_open(&menu, MENU_TITLE);
                break;
            case MENU_QUIT: quit = true; break;
            case MENU_LANG: settings_next_lang(); break;
            case MENU_SOUND: settings_next_volume(), au_set_volume(settings_volume()); break;
            default: break;
            }
        }
        if (in_game && input_pressed(IN_HELP)) show_controls = !show_controls;
        if ((start_bare || start_wears) && frame == 2) { // prueba: lo que lleva puesto el jugador (src/sim/mudas.h)
            if (start_bare) memset(&g_combat.armor, 0, sizeof g_combat.armor), outfit_clear(&g_actions.outfit);
            for (int k = 0; k < start_wears; k++)
                if (!armor_equip(&g_combat.armor, start_wear[k]) && garment_find(start_wear[k]) >= 0)
                    outfit_wear(&g_actions.outfit, garment_find(start_wear[k]));
            start_bare = false, start_wears = 0;
        }
        if ((start_inv || start_equip) && frame == 3) { // prueba: menus de inventario y equipo
            g_actions.inv_open = start_inv;
            g_actions.inv_cont[1] = 99; // a la derecha, el ultimo a mano (el acopio, en el campamento)
            g_actions.equip_open = start_equip;
            start_inv = start_equip = false;
        }
        if (start_equip_tab >= 0 && frame == 4) {
            g_actions.equip_tab = start_equip_tab;
            start_equip_tab = -1;
        }
        if (start_talk == 4 && frame == 6) { // prueba: con dos de escolta, lejos, y una tienda: fundar un campamento
            for (int k = 1; k <= 2 && k < troop.count; k++) g_actions.npcs[k].escort = true;
            player.pos = (Vector3){ 120.0f, terrain_height(&terrain, 120.0f, 40.0f), 40.0f };
            cg_basic_structure(&g_actions, 122.0f, 40.0f);
            start_talk = 0;
        }
        if ((start_talk == 5 || start_talk == 6) && frame == 6) { // prueba: ordenes a la escolta (o elegir destino)
            for (int k = 1; k <= 3 && k < troop.count; k++) g_actions.npcs[k].escort = true;
            g_actions.travel_npick = 0;
            for (int k = 1; k <= 2 && k < troop.count; k++) g_actions.travel_pick[g_actions.travel_npick++] = troop.members[k].id;
            memmap_toggle_marker(&g_memory, 140.0f, -60.0f, MARKER_INTEREST, 5.0f); // un sitio marcado que nadie conoce
            g_actions.talk_mode = start_talk == 5 ? 200 : 202;
            g_actions.talk_member = -1;
            g_actions.dlg.cursor = 0;
            g_actions.dlg.open = true;
            start_talk = 0;
        }
        if (start_place && frame == 6) { // prueba: la vista aerea, ubicando una obra en el campamento inicial
            static const char *NAMES[BUILD_COUNT] = { "refugio", "empalizada", "muro",   "hoguera", "totem", "horno", "bronce",
                                                      "acero",   "torre",      "corral", "adobe",   "cabana", "choza", "taller" };
            for (int b = 0; b < BUILD_COUNT; b++)
                if (!strcmp(start_place, NAMES[b])) pg_begin(&g_actions, (BuildId)b, 0, player.pos.x, player.pos.z);
            start_place = NULL;
        }
        if (start_corral && frame == 6) { // prueba: el corral (src/game/fauna_game.c, fg_test_corral)
            fg_test_corral(&g_actions, &g_props, &terrain, &player);
            start_corral = false;
        }
        if (start_tasks && frame == 6) { // prueba: dos a cazar, uno a explorar, uno a pastorear y uno de guardia
            int free[5], nf = 0;
            for (int k = 0; k < troop.count && k < TROOP_MAX && nf < 5; k++)
                if (troop.members[k].status == STATUS_ACTIVE && troop.members[k].camp == 0 && troop.members[k].id != g_actions.camps[0].guardian &&
                    !camp_member_busy(&g_actions.camps[0], troop.members[k].id))
                    free[nf++] = troop.members[k].id;
            static const CampTaskKind KINDS[] = { TASK_HUNT, TASK_SCOUT_RESOURCES, TASK_HERD, TASK_GUARD };
            stock_add(&g_actions.camps[0].stock, "utileria.consumible.carne_seca", 6); // provisiones
            for (int j = 0, f = 0; j < 4 && f < nf; j++) {
                int a = free[f++], b = j == 0 && f < nf ? free[f++] : 0;
                cg_start_task(&g_actions, &troop, &terrain, 0, KINDS[j], a, b, log, sizeof(log));
            }
            start_tasks = false;
        }
        if (start_migrate && frame == 6) { // prueba: levantar el campamento inicial
            rig.yaw = player.yaw;
            cg_test_migrate(&g_actions, &troop, &g_props, &terrain, &player, 1, log, sizeof(log));
        }
        if (start_migrate && !strcmp(start_migrate, "plantar") && frame == 10) { // la tribu (y el rebaño) a 170 m, al este
            float dx = 170.0f;
            player.pos.x += dx, player.pos.y = terrain_height(&terrain, player.pos.x, player.pos.z);
            for (int k = 0; k < troop.count && k < TROOP_MAX; k++)
                if (g_actions.npcs[k].escort) g_actions.npcs[k].pos.x += dx;
            for (int k = 0; k < g_actions.animal_count; k++)
                if (g_actions.animals[k].used && animal_domestic(&g_actions.animals[k])) g_actions.animals[k].x += dx;
        }
        if (start_migrate && !strcmp(start_migrate, "plantar") && frame == 40) {
            cg_test_migrate(&g_actions, &troop, &g_props, &terrain, &player, 2, log, sizeof(log));
            rig.yaw = player.yaw = PI;
        }
        if (start_forge && frame == 8) { // prueba: la forja (src/game/forge_game.h); con --enemigos, el sable fragil se quiebra
            bag_init_pack(&g_actions.backpack, PACK_LARGE), g_actions.pack_size = PACK_LARGE; // que entre todo
            ig_store(&g_actions, &g_props, &player, FORGE_MOBILE_ID, 1, 1.0f);
            ig_store(&g_actions, &g_props, &player, "utileria.material.hierro", 1, 1.0f);
            ig_store(&g_actions, &g_props, &player, "utileria.material.carbon", 1, 1.0f);
            ig_store(&g_actions, &g_props, &player, "arma.corta.sable_acero_fragil", 1, 1.0f);
            ga_quick_request_wield("arma.corta.sable_acero_fragil");
            ga_quick_request_craft(CRAFT_IRON_POINTS);
            if (forge_site_near(&terrain, player.pos.x, player.pos.z)) ga_quick_request_action(ACTION_MINE);
            start_forge = false;
        }
        if (start_breed && frame == 4) { // prueba: la cria (con --minuto 29.9, el dia cambia enseguida)
            static const float AT[3][2] = { { 14.0f, -16.0f }, { 17.0f, -14.0f }, { 12.0f, -12.0f } };
            for (int k = 0; k < 3; k++) {
                int i = fg_spawn_one(&g_actions, SPECIES_HORSE, AT[k][0], AT[k][1], 0.6f * (float)k);
                if (i < 0) continue;
                Animal *a = &g_actions.animals[i];
                a->state = ANIMAL_TAMED, a->hunger = 0.1f;
                a->sex = k == 1 ? SEX_MALE : SEX_FEMALE;
                a->pace = 0.12f, a->grit = 0.06f;
                if (k == 0) a->pregnant = 1.0f; // pare al amanecer
                if (k == 2) a->foal = 1.0f;     // y este crece
            }
            start_breed = false;
        }
        if (start_ride && frame == 6) { // prueba: a caballo (la lanza en ristre, el disparo parto o la montura agotada)
            rig.yaw = player.yaw + start_cam_turn * DEG2RAD; // --giro-camara: de lado, para ver la silla y el jinete
            cb_test_ride(&g_combat, &g_actions, &player, &terrain, start_ride, log, sizeof(log));
        }
        if (start_arms && frame == 6) { // prueba: las armas de la gente (src/game/combat_game.c, cb_test_arms)
            rig.yaw = player.yaw + start_cam_turn * DEG2RAD;
            cb_test_arms(&g_combat, &g_actions, &player, &terrain, &g_props, start_arms, log, sizeof(log));
            start_arms = NULL;
        }
        if (start_clash && frame == 6) { // prueba: el choque de aceros (--giro-camara 90: de costado, los dos a la vista)
            rig.yaw = player.yaw + start_cam_turn * DEG2RAD;
            cb_test_clash(&g_combat, &g_actions, &player, &terrain);
        }
        if (start_fall >= 0 && (frame == 6 || frame == start_fall)) { // prueba: el jinete que cae herido de muerte
            if (frame == 6) rig.yaw = player.yaw + start_cam_turn * DEG2RAD;
            cb_test_fall(&g_combat, &player, &terrain, frame == start_fall);
        }
        if (start_trade && frame == 6) { // prueba: el comercio, una caravana, su asalto o el saqueo de un campamento rival
            td_test(&g_actions, &g_combat, &troop, &g_props, &terrain, &player, start_trade, clock_day(world_time), log, sizeof(log));
            rig.yaw = player.yaw;
        }
        if (start_siege && frame == 6) { // prueba: el ejercito y el asedio (la capital del kanato en guerra)
            ct_test(&g_actions, &g_combat, &troop, &g_props, &terrain, &player, start_siege, clock_day(world_time), log, sizeof(log));
            rig.yaw = player.yaw;
        }
        if (start_siege && !strcmp(start_siege, "trepa") && frame == 60) // la trepa, ya cargada la ciudad (un cuadro lento no la salta)
            ct_test(&g_actions, &g_combat, &troop, &g_props, &terrain, &player, "trepar", clock_day(world_time), log, sizeof(log));
        if (start_trade && !strcmp(start_trade, "asaltar") && frame == 200) // prueba: la escolta de la caravana, vencida
            for (int k = 0; k < CB_MAX_ENEMIES; k++)
                if (g_combat.enemies[k].used) g_combat.enemies[k].h.down = g_combat.enemies[k].h.dead = true;
        if (start_talk == 7 && frame == 6) { // prueba: la ventana de pobladores, con dos elegidos
            int pick[2] = { 0, 0 }, np = 0;
            for (int k = 0; k < troop.count && k < TROOP_MAX; k++) {
                const Member *m = &troop.members[k];
                if (m->id == g_actions.camps[0].guardian) {
                    Vector3 at = g_actions.npcs[k].pos;
                    player.pos = (Vector3){ at.x + 1.5f, terrain_height(&terrain, at.x + 1.5f, at.z), at.z };
                } else if (np < 2 && m->status == STATUS_ACTIVE && m->camp == 0 && !camp_member_busy(&g_actions.camps[0], m->id)) {
                    pick[np++] = m->id;
                }
            }
            if (cg_try_talk(&g_actions, &troop, &player)) cg_show_people(&g_actions, pick[0], pick[1]);
            start_talk = 0;
        }
        if (start_talk == 3 && frame == 6) { // prueba: hablando con el guardian del campamento inicial
            for (int k = 0; k < troop.count && k < TROOP_MAX; k++)
                if (troop.members[k].id == g_actions.camps[0].guardian) {
                    Vector3 at = g_actions.npcs[k].pos;
                    player.pos = (Vector3){ at.x + 1.5f, terrain_height(&terrain, at.x + 1.5f, at.z), at.z };
                }
            cg_try_talk(&g_actions, &troop, &player);
            start_talk = 0;
        }
        if (start_legend_talk && frame == 6) { // prueba: frente al legendario amigo, hablandole (o ya sumado)
            lg_test_talk(&g_actions, &troop, &terrain, &player, start_legend_talk == 2, log, sizeof(log));
            start_legend_talk = 0;
        }
        if (start_legend_down >= 0 && frame == start_legend_down) { // prueba: el legendario cercano, abatido (F: --tecla f)
            cb_test_down_legend(&g_combat, &player, &terrain);
            start_legend_down = -1;
        }
        if (start_talk && frame == 6) { // prueba: al lado del druida (u orfebre), hablando
            Role want = start_talk == 2 ? ROLE_GOLDSMITH : ROLE_DRUID;
            for (int k = 0; k < troop.count && k < TROOP_MAX; k++)
                if (troop.members[k].role == want) {
                    Vector3 at = g_actions.npcs[k].pos;
                    player.pos = (Vector3){ at.x + 1.5f, terrain_height(&terrain, at.x + 1.5f, at.z), at.z };
                }
            tg_try_talk(&g_actions, &troop, &player, log, sizeof(log));
            start_talk = 0;
        }
        if (start_tab >= 0 && frame == 3) { // prueba: menu de acciones, Tab (0 acciones, 1 obras, 2 fabricar, 3 reparar)
            g_actions.menu_open = true;
            g_actions.menu_tab = start_tab;
            start_tab = -1;
        }
        if (start_loot && frame == 3) { // prueba: un par de bolsas de botin delante del jugador
            LootItem a[] = { { "arma.corta.sable", 1, 0.6f }, { "proyectil.flecha.comun", 6, 1.0f }, { "armadura.casco.laminar_cuero", 1, 0.4f } };
            LootItem b[] = { { "utileria.consumible.carne_seca", 2, 1.0f }, { "accesorio.amuleto.caballo", 1, 1.0f } };
            float fx = sinf(player.yaw), fz = cosf(player.yaw);
            ig_drop_loot(&g_actions, (Vector3){ player.pos.x + fx * 3.0f, player.pos.y, player.pos.z + fz * 3.0f }, a, 3);
            ig_drop_loot(&g_actions, (Vector3){ player.pos.x + fx * 4.5f + fz * 1.5f, player.pos.y, player.pos.z + fz * 4.5f - fx * 1.5f }, b, 2);
            start_loot = false;
        }
        if (start_load >= 0 && frame == 2) { // prueba: cargar un hueco al empezar
            if (save_read(start_load, &gs, err, sizeof(err))) {
                world_reset(&terrain, &camp, g_hazards.seed);
                cv_reset();
                snprintf(log, sizeof(log), T("Partida cargada (hueco %d)."), start_load + 1);
                if (ashore(&terrain, &player))
                    snprintf(log, sizeof(log), T("Partida cargada (hueco %d): donde estabas ahora hay agua y apareces en la orilla."), start_load + 1);
            }
            else snprintf(log, sizeof(log), "%s", err);
            start_load = -1;
        }
        if (strcmp(log, last_log) != 0) snprintf(last_log, sizeof(last_log), "%s", log), log_age = 0.0f;
        log_age += dt;
        // Sin teclado el juego queda en pausa (Android: tablets sin teclado conectado); con el menu, tambien.
        // F5: la vista orbital del mundo (las flechas la giran y la inclinan).
        if (in_game && !menu_visible(&menu) && !cv_cutscene_active() && input_pressed(IN_ORBITAL)) orbital = !orbital;
        if (orbital) {
            orbit_angle += (IsKeyDown(KEY_RIGHT) ? 1.0f : IsKeyDown(KEY_LEFT) ? -1.0f : 0.06f) * dt;
            if (IsKeyDown(KEY_UP)) orbit_tilt = fminf(1.0f, orbit_tilt + 0.5f * dt);
            if (IsKeyDown(KEY_DOWN)) orbit_tilt = fmaxf(0.0f, orbit_tilt - 0.5f * dt);
            if (input_pressed(IN_BACK)) orbital = false;
        }
        if (has_keyboard && in_game && !menu_visible(&menu)) {
            // Con el menu de acciones abierto el jugador no se mueve (las flechas eligen).
            bool menu = ga_menu_open(&g_actions) || hud_picker_open();
            bool cutscene = cv_cutscene_active();
            // La escena de la entrada a la cueva se salta con Esc, Enter, F, un clic o un toque. Se mira antes de
            // cv_update: la F que exploro (y empezo la escena en este cuadro) no la salta.
            if (cutscene && (input_pressed(IN_PAUSE) || input_enter_pressed() || input_action_pressed(KA_INTERACT) ||
                             IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))
                cv_cutscene_skip();
            bool blocked = cutscene || hud_picker_open() || ga_blocks_input(&g_actions) || hz_blocks_input(&g_hazards) || cb_blocks_input(&g_combat) || orbital;
            PlayerInput in = blocked ? (PlayerInput){ 0 } : player_read_input();
            if (start_ride && strcmp(start_ride, "quieto") && frame > 6 && g_actions.mounted >= 0) { // prueba: al galope, por su rumbo
                bool pace = !strcmp(start_ride, "trote");                                             // (trote: con sigilo, a 4 m/s)
                in.move_x = sinf(start_cam_turn * DEG2RAD), in.move_z = cosf(start_cam_turn * DEG2RAD), in.run = !pace;
                if (pace) player.sneaking = true; // --giro-camara 90: la camara de lado y el jinete sigue derecho
            }
            if (start_migrate && !strcmp(start_migrate, "marcha") && frame > 8) in.move_z = 1.0f; // prueba: en marcha, al paso
            if (start_walk != 0.0f && frame > 6 && !cutscene) in.move_z = start_walk; // prueba: caminar (por la boca de una cueva, adentro)
            if (g_actions.mounted >= 0 && fg_mount_winded()) in.run = false; // la montura agotada no galopa
            player.speed_scale = ga_speed_scale(&g_actions) * hz_speed_scale(&g_hazards) * cb_speed_scale(&g_combat);
            // Las secuelas (el tiburon) y el ultimo aliento (src/sim/health.h) cansan mas.
            player_set_endurance(health_endurance_scale(&g_combat.player) * last_breath_endurance_scale(&g_combat.breath));
            // Montado, lo que el asiento de la montura subio al jinete en el ultimo cuadro (sin asiento, RIDE_LIFT); cayendo
            // de la silla, lo que le falta para el suelo (cb_player_fall_lift).
            player.draw_lift = g_actions.mounted < 0 ? cb_player_fall_lift() : ga_seat_lift() > 0.0f ? ga_seat_lift() : RIDE_LIFT;
            // N: la vista de la camara siguiente (Mayus+N: la anterior); queda para la proxima partida.
            if (!menu && !ig_blocks_input(&g_actions) && !g_actions.dlg.open && !orbital && !pg_active() &&
                input_action_pressed(KA_CAMERA)) {
                camera_set_view(&rig, (input_mods() & KM_SHIFT) ? camview_prev(rig.view) : camview_next(rig.view), false);
                settings_set_camera((int)rig.view);
                snprintf(log, sizeof(log), T("Cámara: %s (N cambia)."), T(camview_name(rig.view)));
            }
            // Adentro de una cueva se mueve alli (src/game/cave_game.c) y el mundo de afuera espera: el combate, la
            // fauna, los peligros y los desastres; el reloj, la sed, el inventario, la barra rapida y la antorcha siguen, y
            // el frio, con el aire de la cueva (hz_update_cave).
            bool cave = cv_inside();
            Vector3 before_move = player.pos;
            ng_frame(cave || cutscene ? NULL : &terrain, &camp, &g_props, (float)GetTime()); // los caminos (src/game/nav_game.h); en la cueva, sin grilla
            if (!cutscene && !g_actions.climbing && !cave) player_update(&player, &terrain, in, rig.yaw, dt);
            if (!cutscene && !g_actions.climbing && !cave) collide_player(&terrain, &camp, before_move, &player, g_actions.mounted >= 0); // troncos, rocas, decorado y obras
            if (!cutscene && !cave && dt > 0.0f) // el jugador, para que lo esquiven (montado, mas ancho)
                ng_agent(&player, player.pos, (player.pos.x - before_move.x) / dt, (player.pos.z - before_move.z) / dt,
                         g_actions.mounted >= 0 ? 0.8f : 0.35f);
            if (!cutscene && !cave) wd_keep_out_of_rock(&terrain, &player.pos); // el peñasco de la boca de una cueva no se atraviesa
            if (!cutscene && !cave) { // el polvo de los pasos al correr, y de los cascos al trote y al galope (src/game/fx_game.h)
                bool mounted = g_actions.mounted >= 0;
                bool kicking = player.moving && player.grounded && !g_hazards.wading && !g_hazards.swimming &&
                               (mounted ? g_actions.animals[g_actions.mounted].speed > 5.0f : player.stance == STANCE_RUN);
                FxgGround ground = g_climate.snow_cover > 0.5f ? FXG_SNOW
                                   : terrain_region(&terrain, player.pos.x, player.pos.z) == REGION_DESERT ? FXG_SAND
                                                                                                           : FXG_DUST;
                fxg_steps(player.pos, player.yaw, kicking, mounted, ground);
                fxg_leaves(&terrain, player.pos, dt); // las hojas de los arces de otoño
            }
            fxg_wind(cave ? 0.0f : g_climate.wind); // el viento que las lleva (en la cueva, el aire quieto)
            if (start_effect && !cutscene && frame >= 20 && frame % 15 == 0) { // prueba: el efecto a 2 m delante y 1 m a la derecha, a la altura del pecho
                const Player *pp = cave && cv_player() ? cv_player() : &player; // adentro, el de la cueva
                float fx = sinf(pp->yaw), fz = cosf(pp->yaw);
                Vector3 at = { pp->pos.x + fx * 2.0f - fz, pp->pos.y + 1.2f, pp->pos.z + fz * 2.0f + fx };
                if (!fxg_fire(start_effect, at, (Vector3){ fx * 0.3f, 1.0f, fz * 0.3f }, pp->pos.y)) {
                    printf("--efecto: %s no esta en assets/efectos.tsv\n", start_effect);
                    start_effect = NULL;
                }
            }
            fxg_update(dt);
            if (in.toggle_sneak && !cutscene && !cave) ga_toggle_cover(&g_actions, &g_props, &terrain, &player); // C: junto a un obstaculo, cobertura
            cv_update(&g_actions, &g_combat, &troop, &g_props, &player, &terrain, in, &rig.yaw, world_time,
                      !menu && !hz_blocks_input(&g_hazards) && !ig_blocks_input(&g_actions) && !cutscene, dt, log, sizeof(log)); // la boca: entrar y salir
            if (cv_inside() != cave) fxg_clear(); // adentro es un espacio aparte: lo que volaba afuera no entra
            cave = cv_inside();
            cutscene = cv_cutscene_active();
            bool live = !gallery_mode && !cutscene; // la escena de la entrada: el mundo espera
            if (!cave && terrain_clamp(&terrain, &player.pos.x, &player.pos.z)) { // la frontera invisible del gran circulo (y el paso de los puentes del canal)
                static float told = -100.0f;
                if (world_time - told > 30.0f) {
                    told = world_time;
                    Region rg = terrain_region(&terrain, player.pos.x, player.pos.z);
                    snprintf(log, sizeof(log), "%s",
                             rg == REGION_FJORD    ? T("Más allá solo hay mar abierto: la tropa no se aventura.")
                             : rg == REGION_DESERT ? T("El gran muro del cañón cierra el desierto: no hay paso.")
                             : rg == REGION_HIGHLAND ? T("El muro de hielo del glaciar cierra el altiplano: no hay paso.")
                                                   : T("Del otro lado del gran canal se alza un muro de roca: no hay vado."));
                }
            }
            world_time += dt;
            int prev_champion = last_champion;
            if (!menu && show_diag) debug_camp_actions(&troop, &rng, &world_time, &last_champion, log, sizeof(log)); // teclas de prueba: con Ctrl+D
            g_actions.player_armor = &g_combat.armor; // para reparar lo que llevas puesto
            g_actions.player_health = &g_combat.player; // el druida cura sus secuelas
            if (live) // la barra rapida (1..9) y su selector, antes que las acciones
                hud_update(&g_actions, &g_props, &player, !hz_blocks_input(&g_hazards) && !ig_blocks_input(&g_actions), log, sizeof(log));
            if (live) ga_update(&g_actions, &g_props, &terrain, &player, &troop, dt, log, sizeof(log));
            if (live && !cave) ga_after_player(&g_actions, &g_props, &terrain, &player, dt);
            if (start_trap && frame == 3 && live) { // prueba: la tribu ya esta ubicada
                hz_force(&g_hazards, start_trap, &player, &g_actions, &troop, &terrain);
                start_trap = NULL;
            }
            if (start_enemies && frame == 3 && live) {
                cb_spawn_group(&g_combat, &g_actions, start_enemies, &player, &terrain, 7.0f, log, sizeof(log));
                start_enemies = NULL;
            }
            if (start_fire && frame == 3 && live) { // prueba: fuego en el pasto, 12 m delante
                float fx = player.pos.x + sinf(player.yaw) * 12.0f, fz = player.pos.z + cosf(player.yaw) * 12.0f;
                fire_ignite_hot(&g_dz.fire, fx, fz, FUEL_GRASS, -1, 1.0f);
                start_fire = false;
            }
            if (start_wounds && frame == 3 && live) { // prueba: heridas a la vista
                health_hit(&g_combat.player, &rng, 28.0f, WOUND_CUT, PART_THIGH_L);
                health_hit(&g_combat.player, &rng, 14.0f, WOUND_BRUISE, PART_FOREARM_R);
                for (int i = 0; i < 2 && i < troop.count; i++)
                    health_hit(&troop.members[i].health, &rng, i ? 110.0f : 30.0f, WOUND_BITE, PART_ABDOMEN);
                g_actions.equip_open = true;
                start_wounds = false;
            }
            // El fuego de la tribu (calor, abrigo, adonde te lleva la tribu, descanso): el del campamento
            // inicial; si migro, el fogon que arman en su sitio nuevo (src/game/camp_game.c).
            Vector3 tribe_fire = camp.fire;
            if (g_actions.camps[0].used && g_actions.camps[0].moved) {
                float fx = g_actions.camps[0].x + 2.0f, fz = g_actions.camps[0].z;
                tribe_fire = (Vector3){ fx, terrain_height(&terrain, fx, fz), fz };
            }
            if (live && !cave)
                hz_update(&g_hazards, &g_climate, &terrain, &player, &g_actions, &g_props, &troop, tribe_fire, world_time,
                          dt, log, sizeof(log));
            else if (live) hz_update_cave(&g_hazards, &g_climate, &terrain, &player, &g_actions, world_time, dt); // la cueva abriga (D7)
            if (live)
                ig_update(&g_actions, &g_combat, &g_props, &player, !menu && !hz_blocks_input(&g_hazards) && !g_actions.dlg.open, log,
                          sizeof(log));
            // El campamento inicial levantado (migro) o ya quemado: sus yurtas ya no estan alli (van cargadas,
            // en el sitio nuevo o en cenizas).
            if (g_actions.camps[0].moved && camp.yurt_count) camp.yurt_count = 0;
            g_actions.start_yurts = camp.yurt_count; // para cargarlas al levantar el campamento (src/game/camp_game.c)
            if (live) cg_update(&g_actions, &troop, &g_props, &player, &terrain, &g_memory, world_time, dt, log, sizeof(log));
            if (live)
                trv_update(&g_actions, &troop, &g_memory, &player, &terrain, clock_is_night(world_time),
                           !menu && !hz_blocks_input(&g_hazards) && !ig_blocks_input(&g_actions), dt, log, sizeof(log));
            if (live && !cave) td_update(&g_actions, &g_combat, &troop, &g_props, &terrain, &player, world_time, dt, log, sizeof(log));
            if (live) ag_update(&g_actions, &troop, &g_climate, g_hazards.seed, world_time, dt, log, sizeof(log));
            if (live && !cave) forge_update(&terrain, &player, &g_memory, log, sizeof(log)); // las vetas de hierro que pasas
            if (live && !cave) ng_update(&terrain, &player, &g_memory, log, sizeof(log)); // los naufragios que ves, al mapa
            if (live && !cave) wd_update(&g_actions, &g_combat, &terrain, &player, &g_memory, log, sizeof(log));
            if (live)
                wg_update(&g_actions, &troop, &player, &g_props, &g_hazards, &g_climate, tribe_fire, &terrain,
                          !menu && !hz_blocks_input(&g_hazards) && !ig_blocks_input(&g_actions), dt, log, sizeof(log));
            if (!g_actions.camps[0].used && camp.yurt_count) { // el campamento inicial se disolvio: sus yurtas arden
                for (int i = 0; i < camp.yurt_count; i++) {
                    bool ruin = false;
                    for (int k = 0; k < g_props.count; k++)
                        if (!strcmp(g_props.items[k].item->id, "estructura.ruina.yurta_quemada") &&
                            Vector3Distance(g_props.items[k].pos, camp.yurts[i]) < 1.0f)
                            ruin = true;
                    if (!ruin) props_add(&g_props, "estructura.ruina.yurta_quemada", camp.yurts[i], camp.yurt_rot[i] * DEG2RAD);
                    if (g_actions.ignite_n < 8) g_actions.ignite_at[g_actions.ignite_n++] = camp.yurts[i];
                }
                camp.yurt_count = 0;
                g_actions.camps[0].moved = true; // ya no estan: al cargar la partida no vuelven a arder
            }
            if (live)
                tg_update(&g_actions, &g_combat, &troop, &g_props, &player,
                          !menu && !hz_blocks_input(&g_hazards) && !ig_blocks_input(&g_actions), dt, log, sizeof(log));
            cb_set_shelters(camp.yurts, camp.yurt_count); // en un asalto, los pobladores corren a las yurtas
            if (live) // adentro de una cueva, con el jugador de adentro y en sus coordenadas (D8)
                cb_update(&g_combat, cave && cv_player_mut() ? cv_player_mut() : &player, &g_actions, &troop, &g_props, &terrain, tribe_fire,
                          !menu && !hz_blocks_input(&g_hazards) && !ig_blocks_input(&g_actions), clock_is_night(world_time),
                          g_climate.temp_mean < 0.0f,
                          rig.yaw, camview_aim_pitch(rig.view, rig.pitch), dt, log, sizeof(log)); // la mira, como en la vista lejana
            if (live && !cave) // las ciudades: armarlas, sus bajas, la expedicion de castigo, la guarnicion que sale, la muralla y el fuego
                ct_update(&g_actions, &g_combat, &troop, &g_props, &terrain, &player, clock_day(world_time), dt, log, sizeof(log));
            g_actions.grass = g_climate.snow_cover < 0.3f; // con nieve no hay pasto
            fg_set_pens(&g_props); // los corrales de la tribu, para la fauna y la cerca (v0.22.0)
            if (live && !cave)
                fg_update(&g_actions, &g_combat, &player, &troop, &terrain, &g_memory, world_time, g_climate.temperature,
                          !menu && !hz_blocks_input(&g_hazards) && !ig_blocks_input(&g_actions), dt, log, sizeof(log));
            if (start_hare && live && !cave && frame >= 4) // prueba: la liebre que salta (o huye), de lado
                fg_test_hare(&g_actions, player.pos.x, player.pos.z, rig.yaw, start_hare, dt);
            if (live && !cave)
                dz_update(&g_dz, &g_climate, &camp, &g_actions, &g_props, &troop, &g_combat, &player, &terrain, world_time,
                          dt, log, sizeof(log));
            if (live && !cave) qg_update(&g_actions, &g_combat, &troop, &player, &terrain, dt, log, sizeof(log)); // las brasas queman
            if (live && !cave) lg_update(&g_actions, &g_combat, &troop, &player, &terrain, log, sizeof(log)); // los legendarios
            if (start_aim && live) { // prueba: arco tenso, para ver la curva de la mira
                snprintf(g_actions.hands.right.id, sizeof(g_actions.hands.right.id), "arma.distancia.arco_compuesto");
                g_actions.hands.right.kind = INV_HANDS_TWO;
                g_actions.hands.left.id[0] = '\0';
                g_actions.hands.sheathed = g_actions.hands.right_away = g_actions.hands.left_away = false;
                g_combat.aiming = true;
                g_combat.draw = 0.8f;
                g_combat.aim_pitch = 0.12f;
                player.yaw = rig.yaw;
            }
            if (start_target && frame == 30 && live) // prueba: como pulsar O con enemigos cerca
                cb_cycle_target(&g_combat, &g_actions, &terrain, &player, 1, log, sizeof(log));
            if (start_guards && frame == 3 && live) // prueba: dos integrantes sin oficio clave pasan a soldados
                for (int i = 0, k = 0; i < troop.count && k < 2; i++)
                    if (troop.members[i].role == ROLE_COOK || troop.members[i].role == ROLE_SCOUT || troop.members[i].role == ROLE_NONE)
                        troop_assign_role(&troop, troop.members[i].id, ROLE_SOLDIER), k++;
            if (start_raid && frame == 30 && live) cb_test_raid(&g_combat, &g_actions, &player, &terrain, log, sizeof(log));
            if (start_escort >= 0 && frame == 5 && live) { // prueba: la escolta fuera, con su orden
                hz_force(&g_hazards, "escolta", &player, &g_actions, &troop, &terrain);
                g_actions.escort_order = start_escort;
            }
            if (start_back && frame == 30 && live) // prueba: la espalda ganada (y el rehen)
                cb_test_back(&g_combat, &player, start_back == 2, log, sizeof(log));
            if (start_breath && frame == 20 && live) // prueba: el ultimo aliento (de rodillas, en pie o la muerte)
                cb_test_breath(&g_combat, start_breath);
            if (start_stamina >= 0.0f && frame == 20 && live) // prueba: el aguante que queda (sano, rinde 1)
                player_stamina_spend(player_stamina() - start_stamina);
            if (start_cover && frame == 25 && live) { // prueba: el obstaculo mas cercano (un tronco, una roca, una peña), y C
                Vector3 cc;
                float cr;
                for (float d = 2.0f; d < 90.0f && !player.covered; d += 2.0f)
                    for (int k = 0; k < 12 && !player.covered; k++) {
                        float a = (float)k * PI / 6.0f, x = player.pos.x + sinf(a) * d, z = player.pos.z + cosf(a) * d;
                        if (!terrain_cover_near(&terrain, x, z, 1.0f, &cc, &cr)) continue;
                        player.pos.x = x, player.pos.z = z, player.pos.y = terrain_height(&terrain, x, z);
                        ga_toggle_cover(&g_actions, &g_props, &terrain, &player);
                    }
            }
            if (start_torch && frame == 3 && live) { // prueba: la antorcha encendida en la mano izquierda
                const InvItem *torch = inventory_find(&g_inventory, "utileria.objeto.antorcha");
                if (torch) hands_equip(&g_actions.hands, torch, HAND_LEFT), g_actions.hands.sheathed = g_actions.hands.left_away = false, g_actions.torch_lit = true;
            }
            if (start_renown > 0 && frame == 3 && live) // prueba: con renombre (D8), los malheridos huyen antes
                g_actions.renown = (Renown){ start_renown, start_renown, start_renown };
            if (start_cave && frame == 4 && live) { // prueba: adentro de una cueva de ese tipo, en una sala o ante un objeto
                if (!cv_test_enter(&g_actions, &g_combat, &player, &terrain, start_cave, &rig.yaw, world_time)) snprintf(log, sizeof(log), "--cueva %s: no hay", start_cave);
                start_cave = NULL;
            }
            if (start_explore && frame == 8 && live) { // prueba: explorar la cueva mas cercana (--entrada-fase: ya a ese segundo)
                bool ok = start_explore_at >= 0.0f
                              ? cv_test_explore_at(&g_actions, &g_combat, &player, &terrain, &rig.yaw, world_time, start_explore_at, log, sizeof(log))
                              : cv_test_explore(&g_actions, &player, &terrain, &rig.yaw);
                if (!ok) snprintf(log, sizeof(log), "%s", "--explorar: no hay una cueva a menos de 30 m");
            }
            if (start_cave_f && frame == 20 && live) // prueba: F en la cueva (tomar, encender, liberar)
                cv_test_press(&g_actions, &g_combat, &troop, &g_props, &player, &terrain, log, sizeof(log));
            if (start_hands && frame == 30 && live) { // prueba: como pulsar 1 (la espada) o 2 (el escudo)
                if (!strcmp(start_hands, "escudo")) hands_toggle_hand(&g_actions.hands, HAND_RIGHT);
                else if (!strcmp(start_hands, "espada")) hands_toggle_hand(&g_actions.hands, HAND_LEFT);
                else if (!strcmp(start_hands, "nada")) hands_toggle_sheathe(&g_actions.hands);
            }
            if (start_crouch && live) { // prueba: agachado (X), de perfil para ver la postura
                player.crouching = true;
                if (frame == 3) player.yaw = rig.yaw + PI / 2;
            }
            if (start_cam_turn != 0.0f && !start_ride && frame == 6 && live) // --giro-camara a pie: gira el jugador
                player.yaw = rig.yaw - start_cam_turn * DEG2RAD;                      // (de lado: la guardia o la estocada)
            if (last_champion != prev_champion) show_card = true; // ficha al conocerlo
            if (live) advance_days(&troop, &rng, &day, world_time, &terrain, log, sizeof(log));
            if (!cutscene && input_action_pressed(KA_CARD) && !ig_blocks_input(&g_actions)) // U: la ficha del gran guerrero (en el inventario, U cambia la mochila)
                show_card = !show_card && last_champion >= 0;
            if (live && !cave) memmap_visit(&g_memory, player.pos.x, player.pos.z, dt, world_time);
            if (live && !cave) { // la vista (tatuajes del grifo, lapislazuli): el mapa se descubre mas lejos
                static float reveal_t = 0.0f;
                float per = ig_stat(&g_actions, STAT_PERCEPTION);
                if (per > 0.0f && (reveal_t += dt) > 1.0f) {
                    reveal_t = 0.0f;
                    memmap_reveal(&g_memory, player.pos.x, player.pos.z, 30.0f * per, 30.0f, world_time);
                }
            }
            if (!cutscene && !cave && input_action_pressed(KA_MARK)) { // M: marcar el lugar (Ctrl+M es la vista orbital)
                MarkerKind kind = IsKeyDown(KEY_LEFT_SHIFT) ? MARKER_DANGER : MARKER_INTEREST;
                bool placed = memmap_toggle_marker(&g_memory, player.pos.x, player.pos.z, kind, 6.0f);
                snprintf(log, sizeof(log), "%s", placed ? T("Marcaste este lugar en el mapa.") : T("Quitaste la marca."));
            }
        }
        if (pg_active() && (g_combat.player.down || g_combat.player.dead)) pg_cancel(); // abatido: se acabo el ubicar
        if (cv_cutscene_active()) { // la escena de la entrada a la cueva: de costado, mirando a la boca
            cv_cutscene_camera(&cam);
        } else if (pg_active()) { // ubicando una obra: la vista aerea del campamento (src/game/place_game.c)
            pg_camera(&cam);
            pg_set_world(camp.yurts, camp.yurt_count, camp.fire, g_actions.camps[0].used, camp.trees, camp.tree_count);
            pg_update(&g_actions, &g_props, &terrain, cam, VIRTUAL_W, VIRTUAL_H, dt, log, sizeof(log));
            pg_camera(&cam);
        } else if (cv_inside()) { // la camara de la cueva: la misma orbita, sin salir de la roca
            camera_input(&rig, dt);
            cv_camera(&terrain, &cam, rig.yaw, rig.pitch, rig.dist, rig.lift);
        } else {
            camera_update(&rig, &cam, &player, &terrain, &camp, dt);
            if (kit_type >= 0) { // --edificios: todas las variantes de un tipo, desde el frente y arriba
                int rows = kit_region >= 0 ? 1 : REGION_COUNT;
                Vector3 a = kit_spot(&terrain, kit_type, 0, 0), b = kit_spot(&terrain, kit_type, rows - 1, BK_VARIANTS - 1);
                Vector3 c = { (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f + 2.0f, (a.z + b.z) * 0.5f };
                float span = fmaxf(b.x - a.x, b.z - a.z) + fminf(12.0f, kit_spot(&terrain, kit_type, 0, 1).x - a.x); // las obras chicas, mas cerca
                cam.target = c;
                Vector3 dir = rows > 1 ? (Vector3){ 1.0f, 0.75f, 0.55f } : (Vector3){ 0.5f, 0.62f, 1.0f }; // una sola fila: de costado
                cam.position = Vector3Add(c, Vector3Scale(Vector3Normalize(dir), g_drone > 0.0f ? g_drone : span * (rows > 1 ? 0.95f : 0.8f))); // --dron: mas cerca
            }
            if (feat_group >= 0) { // --formaciones: las filas, de tres cuartos
                Vector3 a = feat_spot(&terrain, 0, 0), b = feat_spot(&terrain, FEAT_GROUPS[feat_group].n - 1, VF_VARIANTS - 1);
                Vector3 c = { (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f + 4.0f, (a.z + b.z) * 0.5f };
                cam.target = c;
                cam.position = Vector3Add(c, Vector3Scale(Vector3Normalize((Vector3){ 1.0f, 0.42f, 0.5f }), fmaxf(b.x - a.x, b.z - a.z) * 0.72f + 10.0f));
            }
            if (seen) { // --ver: la camara de tres cuartos, desde el frente (+X), arriba y a la derecha (o la de --desde)
                const InvItem *it = seen->item;
                float size = fmaxf(fmaxf(it->w, it->h), it->l), hgt = fmaxf(it->h, 0.05f);
                Vector3 from_dir = Vector3Normalize(view_from_dir(view_from, (Vector3){ 1.0f, 0.55f, 0.75f }));
                cam.target = (Vector3){ seen->pos.x, seen->pos.y + hgt * 0.5f, seen->pos.z };
                cam.position = Vector3Add(cam.target, Vector3Scale(from_dir, g_drone > 0.0f ? g_drone : fmaxf(0.45f, size * 2.2f))); // --dron: a tantos m
                if (helmet_body) { // un casco puesto: la cabeza de cerca, con su pose (el origen del casco es el centro del craneo)
                    Matrix hm = ga_helmet_demo_matrix(&g_props, helmet_body, seen->pos, helmet_time);
                    float head = sqrtf(hm.m0 * hm.m0 + hm.m1 * hm.m1 + hm.m2 * hm.m2); // la escala de la cabeza (1: el comun)
                    cam.target = (Vector3){ hm.m12, hm.m13, hm.m14 };
                    cam.position = Vector3Add(cam.target, Vector3Scale(from_dir, 0.62f * head));
                } else if (patron_demo && strcmp(it->category, "personaje") != 0) { // un animal: los dos en fila, de costado
                    float span = 2.0f * fmaxf(it->l, 0.3f) + 0.6f;
                    cam.target.x += (span - fmaxf(it->l, 0.3f)) * 0.5f;
                    cam.position = Vector3Add(cam.target, Vector3Scale(Vector3Normalize((Vector3){ 0.25f, 0.3f, 1.0f }), span * 1.05f));
                } else if (patron_demo) { // --patron: de cerca, el guardado o el empunado (ga_draw_patron_demo), de frente o de espaldas
                    cam.target.z += patron_demo == 2 ? 0.95f : -0.95f;
                    Vector3 dir = patron_back ? (Vector3){ -1.0f, 0.3f, -0.55f } : (Vector3){ 1.0f, 0.3f, 0.55f };
                    cam.position = Vector3Add(cam.target, Vector3Scale(Vector3Normalize(dir), hgt * 1.25f));
                }
            }
        }
        terrain_update(&terrain, player.pos);
        if (!gallery_mode) vegetation_update(&terrain, player.pos); // las matas de las celdas nuevas
        // Clima: estacion, tiempo, nieve, lagos y glaciares (la galeria se ve siempre igual).
        Climate climate = climate_at(world_time, terrain.seed);
        if (gallery_mode) climate = (Climate){ .clouds = 0.1f, .temperature = 20.0f };
        if (!gallery_mode) {
            apply_climate_look(&terrain, &climate);
            props_set_season(&g_props, clock_season(clock_day(world_time)));
            weather_update(&weather, &climate, dt);
        }
        g_climate = climate;
        terrain_set_haze(&terrain, sky_clear_color(climate.clouds)); // la bruma del horizonte, del color del cielo
        { // lo que se oye: el ambiente de donde esta (o el de la cueva) y sus pasos
            const Player *ear = cv_inside() ? cv_player() : &player;
            AuFrame af = { .terrain = &terrain, .climate = &climate, .world_time = world_time, .pos = ear->pos, .cam = cam,
                           .playing = in_game && !orbital && !gallery_mode, .paused = in_game && (menu_visible(&menu) || !has_keyboard),
                           .cave = cv_inside(), .moving = ear->moving && ear->grounded, .running = ear->stance == STANCE_RUN,
                           .noise = ear->noise, .mounted = g_actions.mounted >= 0, .wading = g_hazards.wading && !cv_inside(),
                           .swimming = g_hazards.swimming && !cv_inside() };
            au_update(&af, dt);
        }

        perf_end(PERF_SIM);
        perf_begin(PERF_DRAW);
        props_frame(cam.position); // la piel de lo lejano, menos seguido (props.h)
        props_set_ground(cv_inside() ? feet_cave : feet_world, &terrain); // los pies en el suelo (la IK, props.h)
        // El piso de adentro de las yurtas, sobre el suelo como se dibuja: la grilla del terreno (src/sim/recinto.h).
        RecintoGrilla floor_grid = { feet_world, &terrain, CHUNK_SIZE / CHUNK_CELLS, 0.0f, 0.0f, terrain.world ? terrain.world->seed : 0u };
        props_set_floor(cv_inside() ? NULL : &floor_grid, cam.position);
        BeginTextureMode(lowres);
        ClearBackground(sky_clear_color(climate.clouds));
        if (in_game && orbital) { // el mundo entero desde lo alto
            ClearBackground((Color){ 14, 18, 28, 255 });
            worldview_build(&view, terrain.world, terrain.plain + 40.0f);
            worldview_draw(&view, terrain.world, orbit_angle, orbit_tilt, player.pos, (float)GetTime());
            char rg[48];
            snprintf(rg, sizeof(rg), "%s", region_name(terrain_region(&terrain, player.pos.x, player.pos.z)));
            ui_text(TextFormat(T("Vista orbital · mundo %u · estás en: %s"), terrain.seed, rg), 10, 10, 10, UI_GOLD_LIGHT);
            ui_text(T("Rojo: guaridas y cuevas · pardo: ruinas · gris: estructuras · torres: pueblos"), 10, VIRTUAL_H - 30, 10, UI_BONE_DIM);
            ui_text(T("Flechas: girar e inclinar · F5 o Esc: volver"), 10, VIRTUAL_H - 18, 10, UI_BONE_DIM);
        } else if (in_game) {
        if (cv_inside()) { // adentro de una cueva: su roca, su oscuridad y su luz (src/game/cave_game.c)
            ClearBackground(cs_loaded() ? cs_fog() : BLACK); // detras de todo, la bruma de la cueva
            rlSetClipPlanes(0.05, 600.0);
            BeginMode3D(cam);
            perf_begin(PERF_CAVE);
            cv_draw(&g_actions, &g_combat, &g_props, &terrain, world_time, (float)GetTime());
            fxg_draw(cam, cs_shade); // la sangre y las chispas de adentro, con la luz de las llamas
            perf_end(PERF_CAVE);
            EndMode3D();
            cb_draw_overlay(&g_combat, &g_actions, &troop, cam, VIRTUAL_W, VIRTUAL_H); // las barras de los de adentro (D8)
        } else {
        // El firmamento: degradado, resplandor y sol (la galeria, siempre a media mañana).
        float sky_time = gallery_mode ? 400.0f : world_time;
        sky_draw_background(cam, sky_time, climate.clouds, VIRTUAL_W, VIRTUAL_H);
        rlSetClipPlanes(0.1, 3300.0); // el horizonte lejano y el cielo, a ~3 km
        hearth_frame_begin();
        voxs_set_lod(cam.position, gallery_mode ? 1e9f : VOXS_KIT_NEAR); // la galeria y el kit, todo de cerca
        BeginMode3D(cam);
        perf_begin(PERF_GROUND);
        terrain_draw(&terrain);
        perf_end(PERF_GROUND);
        perf_begin(PERF_TREES);
        terrain_draw_trees(&terrain, cam); // el pino, el sauce y el arce de voxeles (src/world/trees.h)
        perf_end(PERF_TREES);
        perf_begin(PERF_DECOR);
        if (!gallery_mode && !g_no_decor) decor_draw(&terrain, &g_props, &g_inventory, cam); // el decorado de OpenGameArt (src/sim/decor.h)
        camp_draw(&camp, (float)GetTime(), climate.snow_cover, !g_actions.fires_out && g_actions.camps[0].used && !g_actions.camps[0].moved,
                  g_dz.tree_burn); // migrado, su fogata queda apagada
        perf_end(PERF_DECOR);
        if (!gallery_mode) { // el pasto, la stipa, las flores, los helechos y los juncos cercanos
            VegClearing clear[CAMPS_MAX + 8 + CT_FIELD_CLEARINGS];
            int nclear = 0;
            for (int i = 0; i < CAMPS_MAX; i++) // los campamentos de la tribu: el pasto pisoteado
                if (g_actions.camps[i].used && !g_actions.camps[i].migrating)
                    clear[nclear++] = (VegClearing){ .x = g_actions.camps[i].x, .z = g_actions.camps[i].z, .r = 16.0f };
            for (int i = 0; i < TERRAIN_PUENTES && nclear + 2 <= CAMPS_MAX + 8; i++) { // las rampas de los puentes largos cercanos
                const PuenteLargo *pl = &terrain.puente[i];
                float dx = pl->x - cam.position.x, dz = pl->z - cam.position.z, h = 0.5f * pl->luz + 0.5f * puente_forma(PUENTE_RAMPA)->largo;
                if (!terrain.has_puente[i] || dx * dx + dz * dz > (h + 60.0f) * (h + 60.0f)) continue;
                for (int e = -1; e <= 1; e += 2)
                    clear[nclear++] = (VegClearing){ .x = pl->x + pl->ux * h * (float)e, .z = pl->z + pl->uz * h * (float)e, .r = 2.2f };
            }
            nclear += ct_field_clearings(&g_actions, &terrain, player.pos, 52.0f, clear + nclear, CT_FIELD_CLEARINGS); // la tierra arada
            perf_begin(PERF_GRASS);
            vegetation_draw(&terrain, cam, &climate, (float)GetTime(), &g_dz.fire, clear, nclear, &player.pos, 1);
            perf_end(PERF_GRASS);
        } else {
            vegetation_look(cam, &climate, (float)GetTime()); // las matas del inventario en la galeria (props)
        }
        if (gallery_mode && kit_type < 0 && feat_group < 0 && !helmet_body) gallery_draw(&gallery);
        if (patron_demo && seen) ga_draw_patron_demo(&g_props, &g_inventory, seen->item->id, seen->pos, 1.0f);
        if (helmet_body) ga_draw_helmet_demo(&g_props, helmet_body, seen->item, seen->pos, helmet_time); // --ver <casco>: puesto
        if (feat_group >= 0)
            for (int row = 0; row < FEAT_GROUPS[feat_group].n; row++)
                for (int v = 0; v < VF_VARIANTS; v++) {
                    VoxFeature f = FEAT_GROUPS[feat_group].kind[row];
                    Vector3 at = feat_spot(&terrain, row, v);
                    if (f == VF_ICEBERG || f == VF_FLOE) at.y += 1.0f; // a flote (aca, sobre el suelo)
                    voxs_draw_feature(f, v, at, 0.0f, 1.0f, WHITE);
                }
        if (kit_type >= 0)
            for (int row = 0; row < (kit_region >= 0 ? 1 : REGION_COUNT); row++)
                for (int v = 0; v < BK_VARIANTS; v++)
                    voxs_draw_kit((BkType)kit_type, (Region)(kit_region >= 0 ? kit_region : row), v, kit_spot(&terrain, kit_type, row, v), 0.0f, 1.0f, WHITE);
        perf_begin(PERF_PEOPLE);
        Vector3 seat; // montado: la pelvis del jinete, en el asiento de la montura (con su clip, antes de dibujarla)
        bool seated = !gallery_mode && fg_mount_seat(&g_actions, &g_props, &terrain, (float)GetTime(), &seat);
        bool player_model = !gallery_mode && ga_draw_player(&g_actions, &g_props, &player, seated ? &seat : NULL, (float)GetTime());
        if (gallery_mode && !patron_demo && !helmet_body) player_draw(&player); // con --patron o un casco puesto, sin el jugador (tapaba la prueba)
        else if (!gallery_mode && !cv_cutscene_active()) cb_draw_world(&g_combat, &g_props, &g_actions, &terrain, &player, player_model, (float)GetTime());
        if (!gallery_mode) forge_draw_world(&terrain, player.pos); // las vetas de hierro cercanas
        if (!gallery_mode) ga_draw_world(&g_actions, &g_props, &terrain, &troop, &player, (float)GetTime(), clock_is_night(world_time));
        perf_end(PERF_PEOPLE);
        perf_begin(PERF_PLACES);
        if (!gallery_mode) ct_draw_world(&g_actions, &g_props, &terrain, &player, (float)GetTime(), world_time); // las ciudades y aldeas
        if (!gallery_mode) wd_draw_world(&g_actions, &g_props, &terrain, &player, (float)GetTime()); // despues: su gente (ct_draw_camp_folk)
        if (!gallery_mode) qg_draw_world(&g_props, &terrain, player.pos); // las tierras quemadas: sus focos arden
        if (!gallery_mode) ng_draw_world(&g_props, &terrain, player.pos); // los naufragios y los esqueletos de las ruinas
        if (!gallery_mode) lg_draw_world(&g_props, &g_actions, &terrain, &player, (float)GetTime()); // el fuego de los legendarios
        perf_end(PERF_PLACES);
        if (!gallery_mode) dg_draw_world(&terrain); // calaveras y huesos donde murio el jugador
        perf_begin(PERF_PEOPLE); // las naves de los embarcaderos, con sus remeros y el pescador
        if (!gallery_mode) bg_draw(&g_props, &terrain, (float)GetTime());
        perf_end(PERF_PEOPLE);
        perf_begin(PERF_FAUNA);
        if (!gallery_mode) fg_draw_world(&g_actions, &g_props, &terrain, (float)GetTime());
        perf_end(PERF_FAUNA);
        if (!gallery_mode) ig_draw_world(&g_actions, &terrain, (float)GetTime());
        if (!gallery_mode) trv_draw_world(&g_actions, &g_props, &troop, (float)GetTime());
        perf_begin(PERF_PEOPLE); // las caravanas, con su gente y sus animales
        if (!gallery_mode) td_draw_world(&g_actions, &g_props, &terrain, &player, (float)GetTime()); // las caravanas
        perf_end(PERF_PEOPLE);
        if (!gallery_mode) dz_draw_world(&g_dz, &terrain, (float)GetTime());
        perf_begin(PERF_WATER);
        if (!gallery_mode) { // translucida: despues de lo opaco; con la espuma de quien esta en el agua
            Vector4 ripples[TERRAIN_RIPPLES];
            terrain_set_ripples(ripples, wg_ripples(&g_actions, &troop, &g_combat, &player, &terrain, ripples, TERRAIN_RIPPLES));
            terrain_draw_water(&terrain, (float)GetTime());
        }
        if (!gallery_mode) terrain_draw_falls(&terrain, (float)GetTime());
        perf_end(PERF_WATER);
        if (!gallery_mode) pg_draw_world(&g_actions, &g_props, &terrain, (float)GetTime()); // la obra por ubicar, translucida
        hearth_draw_smoke(cam, (float)GetTime(), climate.wind, gallery_mode ? 1.0f : clock_light(world_time)); // el humo, oscurecido de noche como todo
        if (gallery_mode) hearth_draw_flames((float)GetTime(), climate.wind);
        if (!gallery_mode) hz_draw_world(&g_hazards, &terrain, &g_actions, &troop, (float)GetTime());
        if (!gallery_mode) fxg_draw(cam, NULL); // las particulas: la sangre, las chispas y el polvo
        if (!gallery_mode) clouds_draw(&terrain, cam, world_time, climate.clouds, climate.wind, sky_clear_color(climate.clouds));
        EndMode3D();
        if (!gallery_mode) { // la galeria se ve siempre de dia
            // Dentro de una nube (en una cumbre alta): niebla.
            clouds_draw_mist(clouds_mist(&terrain, cam.position, world_time, climate.clouds), VIRTUAL_W, VIRTUAL_H);
            qg_draw_niebla(&terrain, cam.position, VIRTUAL_W, VIRTUAL_H); // y el humo de las tierras quemadas
            // Noche: se oscurece todo y se suman las estrellas, las llamas y el brillo de los fuegos.
            // Desde arriba, para ubicar una obra, se ve como de dia.
            sky_apply_tint(pg_active() ? (float)(clock_day(world_time) - 1) * GAME_SECONDS_PER_DAY + 400.0f : world_time, climate.clouds,
                           VIRTUAL_W, VIRTUAL_H);
            BeginMode3D(cam);
            sky_draw_stars(&sky, cam, world_time, climate.clouds);
            sky_draw_moon(cam, world_time, climate.clouds);
            hearth_draw_flames((float)GetTime(), climate.wind); // los fuegos encendidos de este cuadro
            qg_draw_glow(&terrain, cam.position, (float)GetTime());       // y las grietas de lava de las tierras quemadas
            weather_draw(&weather, &climate, cam, (float)GetTime(), clock_light(world_time));
            EndMode3D();
            Vector3 light_pos[SKY_MAX_LIGHTS];
            float light_radius[SKY_MAX_LIGHTS];
            light_pos[0] = (Vector3){ camp.fire.x, camp.fire.y + 0.4f, camp.fire.z };
            // Como se dibuja: la lluvia apaga la fogata; disuelto o migrado, quedo apagada.
            light_radius[0] = !g_actions.fires_out && g_actions.camps[0].used && !g_actions.camps[0].moved ? 9.0f : 0.0f;
            int lights = 1 + ga_lights(&g_actions, &g_props, &troop, &player, clock_is_night(world_time), light_pos + 1, light_radius + 1,
                                       SKY_MAX_LIGHTS - 1);
            lights += wd_cave_lights(&terrain, &player, light_pos + lights, light_radius + lights, SKY_MAX_LIGHTS - lights); // las bocas habitadas
            lights += qg_lights(player.pos, light_pos + lights, light_radius + lights, SKY_MAX_LIGHTS - lights); // las tierras quemadas
            sky_draw_lights(cam, light_pos, light_radius, lights, world_time, (float)GetTime(), VIRTUAL_W, VIRTUAL_H);
            weather_draw_screen(&weather, &climate, VIRTUAL_W, VIRTUAL_H);
            cb_draw_overlay(&g_combat, &g_actions, &troop, cam, VIRTUAL_W, VIRTUAL_H);
            fg_draw_overlay(&g_actions, &terrain, cam, VIRTUAL_W, VIRTUAL_H);
            ag_draw_overlay(&g_actions, &troop, cam, VIRTUAL_W, VIRTUAL_H);
        }
        } // afuera
        rlSetClipPlanes(RL_CULL_DISTANCE_NEAR, RL_CULL_DISTANCE_FAR);
        if (kit_type >= 0) { // el nombre de cada fila (region) y lo que se ve
            ui_strip((Rectangle){ 0, 0, (float)VIRTUAL_W, 30 }, UI_METAL_GOLD);
            bool ruins = kit_type == BK_RUIN_FORT || kit_type == BK_RUIN_CITY || kit_type == BK_RUIN_TOWN;
            const char *what = kit_type >= BK_SHELTER && !ruins ? T("Kit de edificios: %s · las obras de la tribu sin modelo: 0 y 1, las chicas; 2 y 3, las grandes")
                             : ruins ? T("Kit de edificios: %s · cuatro ruinas, una por sitio")
                                                                                     : T("Kit de edificios: %s · variantes 0 y 1, chicas (aldeas y tribus); 2 y 3, grandes (capitales)");
            ui_text(TextFormat(what, kit_region >= 0 ? T(bk_name((BkType)kit_type, (Region)kit_region)) : T(KIT_NAMES[kit_type])), 6, 7, 10, UI_GOLD_LIGHT);
            for (int row = 0; row < (kit_region >= 0 ? 1 : REGION_COUNT); row++) {
                Region rg = kit_region >= 0 ? (Region)kit_region : (Region)row;
                Vector3 p = kit_spot(&terrain, kit_type, row, 0);
                p.x -= 9.0f, p.y += 1.0f;
                Vector2 sc = GetWorldToScreenEx(p, cam, VIRTUAL_W, VIRTUAL_H);
                const char *name = bk_available((BkType)kit_type, rg) ? TextFormat("%s: %s", T(region_name(rg)), T(bk_name((BkType)kit_type, rg)))
                                                                    : TextFormat(T("%s: no tiene"), T(region_name(rg)));
                ui_text(name, (int)sc.x, (int)sc.y, 10, UI_BONE);
            }
        } else if (feat_group >= 0) { // el nombre de cada fila
            ui_strip((Rectangle){ 0, 0, (float)VIRTUAL_W, 30 }, UI_METAL_GOLD);
            ui_text(T("Formaciones del paisaje · cuatro variantes de cada una"), 6, 7, 10, UI_GOLD_LIGHT);
            for (int row = 0; row < FEAT_GROUPS[feat_group].n; row++) {
                Vector3 p = feat_spot(&terrain, row, 0);
                p.x -= 12.0f, p.y += 1.0f;
                Vector2 sc = GetWorldToScreenEx(p, cam, VIRTUAL_W, VIRTUAL_H);
                ui_text(T(FEAT_GROUPS[feat_group].name[row]), (int)sc.x, (int)sc.y, 10, UI_BONE);
            }
        } else if (gallery_mode) {
            gallery_draw_labels(&gallery, cam, player.pos, VIRTUAL_W, VIRTUAL_H);
        } else if (!menu_visible(&menu) && pg_active()) {
            pg_draw_hud(&g_actions, VIRTUAL_W, VIRTUAL_H); // la vista aerea: solo lo de la obra
        } else if (!menu_visible(&menu) && !cv_cutscene_transition()) {
            cb_draw_tunnel(&g_combat, VIRTUAL_W, VIRTUAL_H); // el ultimo aliento: el halo, debajo de todo el HUD
            draw_hud(&troop, world_time, ga_hands_text(&g_actions), log, log_age,
                     g_actions.menu_open || g_actions.inv_open || g_actions.equip_open, dlg_panel(&g_actions.dlg, VIRTUAL_H));
            if (cv_inside()) cv_draw_plan(&terrain, VIRTUAL_W - MINIMAP_RADIUS - 10, MINIMAP_RADIUS + 13, MINIMAP_RADIUS); // el plano de la cueva
            else {
                minimap_set_world(&minimap, terrain.world, terrain.plain);
                minimap_draw(&minimap, &g_memory, (Vector2){ VIRTUAL_W - MINIMAP_RADIUS - 10, MINIMAP_RADIUS + 13 },
                             player.pos, rig.yaw, player.yaw, world_time);
            }
            draw_clock_bar(VIRTUAL_W - MINIMAP_RADIUS - 10, 2 * MINIMAP_RADIUS + 19, 2 * MINIMAP_RADIUS - 8, world_time);
            draw_weather_text(VIRTUAL_W - 14, 2 * MINIMAP_RADIUS + 27, &climate, terrain_region(&terrain, player.pos.x, player.pos.z));
            ga_draw_hud(&g_actions, &g_props, &troop, &player, VIRTUAL_W, VIRTUAL_H);
            // La placa de las constantes bajo el minimapa: vida, calor del cuerpo, sed y aguante.
            const int vy = 2 * MINIMAP_RADIUS + 40;
            hud_vitals_frame(VIRTUAL_W - 10, vy - 3, 4);
            cb_draw_hud(&g_combat, &g_actions, &troop, VIRTUAL_W - 14, vy, VIRTUAL_W, VIRTUAL_H);
            hz_draw_hud(&g_hazards, &troop, VIRTUAL_W - 14, vy + 22, VIRTUAL_W, VIRTUAL_H);
            wg_draw_hud(&g_actions, VIRTUAL_W - 14, vy + 44);
            if (g_actions.mounted >= 0) hud_mount(&g_actions, VIRTUAL_W - 14, vy + 66); // a caballo corre la montura
            else hud_stamina(VIRTUAL_W - 14, vy + 66);
            // La barra rapida (1..9) abajo a la izquierda. Las acciones, las obras y fabricar van en Tab.
            if (!ig_blocks_input(&g_actions) && !ga_menu_open(&g_actions) && !g_actions.dlg.open) {
                hud_quickbar(&g_actions, &g_props, &player, 6, VIRTUAL_H - 54);
                hud_escort_orders(&g_actions, &troop, 42, VIRTUAL_H - 84); // atacar, defender, seguir (con la escolta fuera)
                cb_draw_buttons(&g_combat, &g_actions, VIRTUAL_W, VIRTUAL_H); // H J K L, abajo a la derecha (adentro de una cueva tambien: D8)
            }
            cg_draw_hud(&g_actions, &troop, VIRTUAL_W); // la tribu en marcha
            cv_draw_hud(&g_actions, VIRTUAL_W, VIRTUAL_H); // F en la cueva, o en su boca: explorar
            if (!cv_inside()) { // lo que hace F afuera
                fg_draw_hud(&g_actions, VIRTUAL_W, VIRTUAL_H);
                td_draw_hud(VIRTUAL_W, VIRTUAL_H);
                ct_draw_hud(VIRTUAL_W, VIRTUAL_H); // F junto a la muralla: la escala, la puerta
                forge_draw_hud(&terrain, &player, VIRTUAL_W, VIRTUAL_H); // F junto a una veta
                ng_draw_hud(&g_actions, &terrain, &player, VIRTUAL_W, VIRTUAL_H); // F junto a un naufragio
            }
            ig_draw(&g_actions, &g_combat, &g_props, &player, VIRTUAL_W, VIRTUAL_H);
            if (!ig_blocks_input(&g_actions) && !ga_menu_open(&g_actions)) tg_draw_hud(&g_actions, VIRTUAL_W, VIRTUAL_H);
            hud_draw_picker(&g_actions, &g_props, &player, VIRTUAL_W, VIRTUAL_H); // elegir que va en una casilla
            tg_draw(&g_actions, VIRTUAL_W, VIRTUAL_H);
            if (show_card) draw_champion_card(&troop, last_champion);
            if (show_controls) menu_draw_controls(VIRTUAL_W / 2 - 200, 90, 400, 140);
            hz_draw_fade(&g_hazards, VIRTUAL_W, VIRTUAL_H); // al despertar en la playa (el tiburon), sobre todo
            if (cv_loading()) cv_draw_loading(&terrain, VIRTUAL_W, VIRTUAL_H); // explorar: la cueva se carga aparte
        }
        }
        if (cv_cutscene_transition()) cv_draw_transition(VIRTUAL_W, VIRTUAL_H, platform_touch_ui() || g_force_touch); // el negro de la entrada (o el fade-in de adentro)
        if (!in_game && menu_visible(&menu)) ts_draw(&title_scene, (float)GetTime(), VIRTUAL_W, VIRTUAL_H, menu.screen == MENU_TITLE);
        menu_draw(&menu, in_game,
                  TextFormat("v%s (build %d) · %d fps%s", ESTEPA_VERSION, ESTEPA_BUILD_CODE, GetFPS(),
                             in_game ? TextFormat(" · %s: %+d", T(overlord.name), (int)overlord.relation) : ""),
                  VIRTUAL_W, VIRTUAL_H);
        ui_legend_draw(VIRTUAL_W, VIRTUAL_H); // la leyenda de lo que esta bajo el puntero
        if (in_game && !menu_visible(&menu) && !cv_cutscene_transition() && (platform_touch_ui() || g_force_touch)) draw_touch_buttons();
        if (show_diag) draw_diagnostics(has_keyboard);
        if (!has_keyboard) draw_keyboard_notice();
        // Lo translucido (humo, agua, nubes) baja el alfa del cuadro: se deja opaco para que la
        // captura y la minifoto de la partida se vean como en pantalla.
        rlDrawRenderBatchActive();
        rlColorMask(false, false, false, true);
        DrawRectangle(0, 0, VIRTUAL_W, VIRTUAL_H, WHITE);
        rlDrawRenderBatchActive();
        rlColorMask(true, true, true, true);
        EndTextureMode();

        // Escala a la ventana conservando la proporcion (con bandas si hace falta).
        float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
        float scale = fminf(sw / VIRTUAL_W, sh / VIRTUAL_H);
        Rectangle src = { 0, 0, (float)VIRTUAL_W, -(float)VIRTUAL_H };
        Rectangle dst = { (sw - VIRTUAL_W * scale) * 0.5f, (sh - VIRTUAL_H * scale) * 0.5f, VIRTUAL_W * scale, VIRTUAL_H * scale };
        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(lowres.texture, src, dst, (Vector2){ 0, 0 }, 0.0f, WHITE);
        perf_end(PERF_DRAW);
        EndDrawing();
        perf_frame();

        if (start_save >= 0 && frame >= shot_frames) { // prueba: guardar con la foto del ultimo cuadro
            Image shot = LoadImageFromTexture(lowres.texture);
            ImageFlipVertical(&shot);
            if (!save_write(start_save, &gs, shot, err, sizeof(err))) TraceLog(LOG_WARNING, "%s", err);
            UnloadImage(shot);
            start_save = -1;
        }
        int seq_k = shot_frames - frame; // --secuencia: las fotos de antes de la final, <foto>_00.png, _01...
        if (shot_path && shot_seq > 0 && seq_k > 0 && seq_k % shot_step == 0 && seq_k / shot_step <= shot_seq) {
            char seq[512];
            size_t n = strlen(shot_path);
            int cut = n > 4 && !strcmp(shot_path + n - 4, ".png") ? (int)n - 4 : (int)n;
            snprintf(seq, sizeof(seq), "%.*s_%02d.png", cut, shot_path, shot_seq - seq_k / shot_step);
            Image img = LoadImageFromTexture(lowres.texture);
            ImageFlipVertical(&img);
            ExportImage(img, seq);
            UnloadImage(img);
        }
        if (start_clash && cb_test_clash_seen() >= 2) shot_frames = frame; // --choque: la foto, con las chispas en el aire
        if (shot_path && frame >= shot_frames) {
            Image img = LoadImageFromTexture(lowres.texture);
            ImageFlipVertical(&img);
            ExportImage(img, shot_path);
            UnloadImage(img);
            int planted, drawn;
            vegetation_stats(&planted, &drawn);
            printf("Vegetacion: %d matas sembradas, %d dibujadas (en %.0f, %.0f)\n", planted, drawn, player.pos.x, player.pos.z);
            int lods[3];
            int trees = trees_drawn(lods);
            printf("Arboles: %d dibujados (%d de cerca, %d a media distancia, %d de lejos)\n", trees, lods[0], lods[1], lods[2]);
            int dc[DECOR_CLASSES];
            int decor = terrain_decor_count(&terrain, dc);
            printf("Decorado: %d en los trozos cargados (%d crestas, %d grandes, %d medianos, %d al pie de los arboles, %d hechos por el hombre)%s\n",
                   decor, dc[DECOR_CLASS_RIDGE], dc[DECOR_CLASS_BIG], dc[DECOR_CLASS_MEDIUM], dc[DECOR_CLASS_FOOT], dc[DECOR_CLASS_HUMAN],
                   g_no_decor ? ", sin dibujar (--sin-decorado)" : "");
            {
                float lv[AMB_COUNT];
                au_levels(lv);
                char sl[256] = "";
                for (int i = 0, n = 0; i < AMB_COUNT; i++)
                    if (lv[i] >= 0.01f) n += snprintf(sl + n, sizeof(sl) - (size_t)n, "%s%s %.2f", n ? ", " : "", au_layer_name(i), lv[i]);
                float dr, dc, dm;
                au_near(&dr, &dc, &dm);
                printf("Sonido: %s (el rio a %.0f m, la cascada a %.0f, el mar a %.0f)\n", sl[0] ? sl : "nada", fminf(dr, 9999.0f),
                       fminf(dc, 9999.0f), fminf(dm, 9999.0f));
                sl[0] = 0;
                for (int i = 0, n = 0; i < SND_COUNT; i++)
                    if (au_played(i) && n < (int)sizeof(sl) - 40) n += snprintf(sl + n, sizeof(sl) - (size_t)n, "%s%s x%d", n ? ", " : "", au_sound_name(i), au_played(i));
                printf("Sonidos sueltos: %s\n", sl[0] ? sl : "ninguno");
            }
            printf("Jugador: (%.2f, %.2f, %.2f)%s\n", player.pos.x, player.pos.y, player.pos.z,
                   g_hazards.swimming ? ", nadando" : g_hazards.wading ? ", vadeando" : ""); // (las colisiones, al caminar)
            printf("Particulas: %d vivas (assets/efectos.tsv)\n", fxg_alive());
            int nav_grid = 0, nav_straight = 0;
            ng_stats(&nav_grid, &nav_straight);
            printf("Caminos: %d con la grilla, %d derechos (src/game/nav_game.h)\n", nav_grid, nav_straight);
            if (g_perf) { // --perf: ms de CPU por cuadro, desde el cuadro 10
                PerfStats ps = perf_total();
                char sl[400] = "";
                for (int i = 0, n = 0; i < PERF_PARTS; i++)
                    if (i != PERF_SKIN && i != PERF_DRAW && ps.ms[i] >= 0.005f)
                        n += snprintf(sl + n, sizeof(sl) - (size_t)n, "%s%s %.2f", n ? ", " : "", perf_name((PerfPart)i), ps.ms[i]);
                printf("Rendimiento: %d cuadros; ms de CPU por cuadro: dibujo %.2f (%s); piel %.2f (%.1f pieles, %.0f vertices, %.0f calculados; "
                       "%.1f guardadas)\n",
                       ps.frames, ps.ms[PERF_DRAW], sl, ps.ms[PERF_SKIN], ps.skins, ps.vertices, ps.moved, ps.kept);
            }
            if (g_actions.mounted >= 0) { // --montado: la marcha de la montura (mount_follow y anim_quadruped)
                const Animal *m = &g_actions.animals[g_actions.mounted];
                printf("Montura: %s a %.2f m/s\n", anim_quadruped(m), m->speed);
            }
            break;
        }
    }

    if (pause_shot.data) UnloadImage(pause_shot);
    icons_unload();
    settings_free();
    menu_unload(&menu);
    ts_unload(&title_scene);
    if (gallery_mode) gallery_unload(&gallery);
    props_unload(&g_props);
    fxg_unload();
    inventory_free(&g_inventory);
    minimap_unload(&minimap);
    memmap_free(&g_memory);
    camp_unload(&camp);
    terrain_unload(&terrain);
    clouds_unload();
    hearth_unload();
    terrain_unload_gpu();
    cp_unload(), cs_unload();
    voxs_unload();
    trees_unload();
    au_unload();
    model_light_unload();
    UnloadRenderTexture(lowres);
    CloseWindow();
    return 0;
}
