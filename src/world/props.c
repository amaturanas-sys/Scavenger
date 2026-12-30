#include "props.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "perf.h"
#include "platform.h"
#include "sim/anim_index.h"
#include "sim/gente.h"
#include "sim/ik.h"
#include "sim/pose.h"
#include "sim/skin.h"
#include "sim/storage.h"
#include "model_light.h"
#include "raymath.h"
#include "rlgl.h"
#include "vegetation.h"
#include "voxmodel.h"
#include "voxstruct.h"

void props_init(Props *p, const Inventory *inv) {
    memset(p, 0, sizeof(*p));
    p->inv = inv;
    p->season = -1;
}

void props_set_season(Props *p, int season) { p->season = season; }

const char *props_season_suffix(int season) {
    static const char *names[] = { "primavera", "verano", "otono", "invierno" };
    return season >= 0 && season < 4 ? names[season] : NULL;
}

static void pose_forget(void);
static void skin_prepare(Model *m);
static void skin_forget(void);
static void far_forget(void);

void props_unload(Props *p) {
    pose_forget(); // la ultima pose puede ser un cuadro de un clip que se va
    skin_forget(); // y las pieles, de mallas que se van
    far_forget();  // y las de lo lejano, copias de esas mallas
    for (int i = 0; i < p->cached; i++) {
        if (p->cache[i].anims) UnloadModelAnimations(p->cache[i].anims, p->cache[i].anim_count);
        if (p->cache[i].loaded) UnloadModel(p->cache[i].model);
    }
    p->cached = 0;
    p->count = 0;
}

int props_add(Props *p, const char *id, Vector3 pos, float yaw) {
    const InvItem *it = p->inv ? inventory_find(p->inv, id) : NULL;
    if (!it || p->count >= PROPS_MAX) return -1;
    p->items[p->count] = (Prop){ it, pos, yaw, false, { 0, 0, 0 }, 1.0f };
    return p->count++;
}

void props_remove(Props *p, int index) {
    if (index < 0 || index >= p->count) return;
    p->items[index] = p->items[--p->count];
}

bool props_takeable(const InvItem *item) { return item_takeable(item); } // y las armas largas (src/sim/storage.h)

int props_nearest(const Props *p, Vector3 from, float radius, bool takeable_only) {
    int best = -1;
    float best_d = radius;
    for (int i = 0; i < p->count; i++) {
        const Prop *pr = &p->items[i];
        if (pr->flying || (takeable_only && !props_takeable(pr->item))) continue;
        float d = Vector2Distance((Vector2){ from.x, from.z }, (Vector2){ pr->pos.x, pr->pos.z });
        if (d <= best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}

// Indice en la cache del id y la variante (cargando el modelo y sus clips una sola vez), o -1.
// Las rocas de cada region (v0.15.2): la misma roca con la piedra de su region y, en lo que mira arriba, lo que la
// cubre: liquen seco en la estepa, musgo en el bosque, nieve en el altiplano, liquen mojado en los fiordos y polvo de
// arena en el desierto, con vetas. La luz horneada y los bloques de voxeles siguen: el brillo de cada cara, sobre el medio.
#define BIOME_VARIANT 100
static void recolor_biome(Model *m, int biome) {
    static const float STONE[5][3] = { { 132, 128, 118 }, { 100, 106, 98 }, { 150, 156, 168 }, { 84, 90, 100 }, { 198, 136, 88 } };
    static const float COVER[5][3] = { { 156, 150, 96 }, { 70, 104, 54 }, { 238, 242, 248 }, { 104, 124, 92 }, { 218, 182, 128 } };
    static const float AMOUNT[5] = { 0.5f, 0.85f, 0.95f, 0.6f, 0.6f };
    if (biome < 0 || biome > 4) return;
    for (int i = 0; i < m->meshCount; i++) {
        Mesh *me = &m->meshes[i];
        if (!me->colors || !me->normals || me->vertexCount <= 0) continue;
        float lum = 0.0f, ymin = 1e9f, ymax = -1e9f;
        for (int v = 0; v < me->vertexCount; v++) {
            const unsigned char *c = &me->colors[v * 4];
            lum += 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2];
            ymin = fminf(ymin, me->vertices[v * 3 + 1]), ymax = fmaxf(ymax, me->vertices[v * 3 + 1]);
        }
        lum = fmaxf(lum / (float)me->vertexCount, 1.0f);
        int group = me->indices || me->vertexCount % 3 ? 1 : 3; // facetada (sin indices): cara por cara
        for (int v = 0; v < me->vertexCount; v += group) {
            float y = 0.0f;
            for (int g = 0; g < group; g++) y += me->vertices[(v + g) * 3 + 1] / (float)group;
            float up = me->normals[v * 3 + 1], cover = AMOUNT[biome] * fminf(fmaxf((up - 0.5f) / 0.3f, 0.0f), 1.0f);
            float band = biome == 4 && ((int)((y - ymin) / fmaxf(ymax - ymin, 0.01f) * 9.0f) & 1) ? 0.88f : 1.0f; // las vetas
            for (int g = 0; g < group; g++) {
                unsigned char *c = &me->colors[(v + g) * 4];
                float shade = fminf(fmaxf((0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2]) / lum, 0.45f), 1.5f) * band;
                for (int j = 0; j < 3; j++) c[j] = (unsigned char)fminf(255.0f, (STONE[biome][j] * (1.0f - cover) + COVER[biome][j] * cover) * shade);
            }
        }
        UpdateMeshBuffer(*me, 3, me->colors, me->vertexCount * 4, 0);
    }
}

// Las prendas, una variante por cuerpo (tools/modelos/patron.py): "dir/nombre@mujer.glb"... El comun usa la base.
#define BODY_VARIANT 200
static const char *const GEAR_BODY_IDS[GEAR_BODY_COUNT] = { "personaje.base.cuerpo_comun", "personaje.base.cuerpo_mujer",
                                                            "personaje.base.cuerpo_gigante", "personaje.narrativo.protagonista" };
static const char *const GEAR_BODY_SUFFIX[GEAR_BODY_COUNT] = { NULL, "mujer", "gigante", "protagonista" };

static int gear_body(const InvItem *body) {
    for (int i = 1; i < GEAR_BODY_COUNT; i++)
        if (body && !strcmp(body->id, GEAR_BODY_IDS[i])) return i;
    return 0;
}

// Lo que se mueve o se lleva puesto: con la luz del shader (src/world/model_light.h). Lo demas sigue con la suya
// horneada.
static bool lit_item(const InvItem *it) {
    static const char *const CATS[] = { "personaje", "animal", "armadura", "arma", "escudo", "accesorio", "vestimenta" };
    for (size_t i = 0; i < sizeof(CATS) / sizeof(CATS[0]); i++)
        if (!strcmp(it->category, CATS[i])) return true;
    return !strcmp(it->id, "utileria.objeto.aljaba") || !strcmp(it->id, "utileria.objeto.antorcha");
}

static int load_slot(Props *p, const InvItem *item, int variant) {
    for (int i = 0; i < p->cached; i++)
        if (p->cache[i].item == item && p->cache[i].variant == variant) return i;
    if (p->cached >= MODEL_CACHE_MAX) return -1;
    char path[160];
    inventory_path(item, path, sizeof(path));
    const char *suffix = variant >= 0 && variant < BIOME_VARIANT ? props_season_suffix(variant)
                         : variant > BODY_VARIANT && variant < BODY_VARIANT + GEAR_BODY_COUNT ? GEAR_BODY_SUFFIX[variant - BODY_VARIANT]
                                                                                             : NULL;
    if (suffix) { // "dir/nombre.glb" -> "dir/nombre@invierno.glb" (o @mujer: una prenda)
        char *dot = strrchr(path, '.');
        if (!dot) return -1;
        char ext[8];
        snprintf(ext, sizeof(ext), "%s", dot);
        snprintf(dot, sizeof(path) - (size_t)(dot - path), "@%s%s", suffix, ext);
    }
    const char *full = platform_asset_path(path);
    int slot = p->cached++;
    p->cache[slot].item = item;
    p->cache[slot].variant = variant;
    p->cache[slot].loaded = false;
    p->cache[slot].anims = NULL;
    p->cache[slot].anim_count = 0;
    p->cache[slot].box = (BoundingBox){ 0 };
    if (item->texture) return slot;
    if (!platform_asset_exists(full)) return slot; // en Android, dentro del APK
    if (item->voxel) { // un .vox: a la altura de sus medidas, sin animaciones
        p->cache[slot].loaded = vm_load(full, item->h, &p->cache[slot].model);
        if (p->cache[slot].loaded) p->cache[slot].box = GetModelBoundingBox(p->cache[slot].model);
        platform_note_asset(full, p->cache[slot].loaded);
        return slot;
    }
    p->cache[slot].model = LoadModel(full);
    p->cache[slot].loaded = p->cache[slot].model.meshCount > 0;
    if (p->cache[slot].loaded) p->cache[slot].box = GetModelBoundingBox(p->cache[slot].model);
    platform_note_asset(full, p->cache[slot].loaded);
    if (p->cache[slot].loaded && lit_item(item)) model_light_apply(&p->cache[slot].model);
    if (p->cache[slot].loaded && variant >= BIOME_VARIANT && variant < BODY_VARIANT)
        recolor_biome(&p->cache[slot].model, variant - BIOME_VARIANT);
    if (p->cache[slot].loaded) p->cache[slot].anims = LoadModelAnimations(full, &p->cache[slot].anim_count);
    if (p->cache[slot].loaded) skin_prepare(&p->cache[slot].model); // lo animado: sus posiciones y normales unicas
    return slot;
}

// Entrada de cache a usar: la variante de la estacion si existe, si no el modelo base.
static int cache_slot(Props *p, const InvItem *item) {
    if (props_season_suffix(p->season)) {
        int v = load_slot(p, item, p->season);
        if (v >= 0 && p->cache[v].loaded) return v;
    }
    return load_slot(p, item, -1);
}

// Modelo del id, cargado una sola vez. NULL si todavia no fue importado.
static Model *cached_model(Props *p, const InvItem *item) {
    int slot = cache_slot(p, item);
    return slot >= 0 && p->cache[slot].loaded ? &p->cache[slot].model : NULL;
}

bool props_has_model(Props *p, const InvItem *item) { return item && cached_model(p, item) != NULL; }

bool props_model_box(Props *p, const InvItem *item, BoundingBox *out) {
    int slot = item ? cache_slot(p, item) : -1;
    if (slot < 0 || !p->cache[slot].loaded) return false;
    *out = p->cache[slot].box;
    return true;
}

// raylib muestrea los clips de un GLB cada 17 ms (GLTF_ANIMDELAY en rmodels.c): unos 59 cuadros por segundo.
#define ANIM_FPS (1000.0f / 17.0f)

// El clip del modelo con ese nombre (si no lo trae, idle; si tampoco, el primero), o NULL si no esta animado.
static ModelAnimation *anim_clip(Props *p, const InvItem *item, const char *clip, Model **model) {
    *model = cached_model(p, item);
    int slot = cache_slot(p, item);
    if (!*model || slot < 0 || p->cache[slot].anim_count <= 0) return NULL;
    ModelAnimation *anims = p->cache[slot].anims, *chosen = NULL, *idle = NULL;
    for (int i = 0; i < p->cache[slot].anim_count; i++) {
        if (clip && !strcmp(anims[i].name, clip)) chosen = &anims[i];
        if (!strcmp(anims[i].name, "idle")) idle = &anims[i];
    }
    if (!chosen) chosen = idle ? idle : &anims[0];
    return chosen->frameCount > 0 ? chosen : NULL;
}

// ---------------------------------------------------------------- las poses (src/sim/pose.h)
// Cada pose, como un cuadro de raylib (ModelAnimation.framePoses: el espacio del modelo), en arreglos fijos: la del clip
// entre sus dos cuadros vecinos y, al cambiar de clip, fundida con la del de antes (AnimTrack, POSE_FADE). raylib la pone
// en la piel con un clip de un cuadro (animate_pose), como a la gente.
_Static_assert(sizeof(PoseXf) == sizeof(Transform), "PoseXf tiene la forma del Transform de raylib");
#define POSE_BONES 64 // los esqueletos del juego: de 26 a 57 huesos
static PoseXf g_pose[POSE_BONES], g_pose_from[POSE_BONES], g_pose_mix[POSE_BONES]; // los de track_pose
static PoseXf g_pose_item[POSE_BONES];                                             // el de props_draw_item_anim
static PoseXf g_pose_over[POSE_BONES], g_pose_lay[POSE_BONES];                     // la capa de arriba, y con ella
static float g_layer_w[POSE_BONES];
static int g_pose_parent[POSE_BONES];
// La ultima pose de track_pose y de que sale: el cuerpo, cada prenda y cada arma de uno la piden igual, una tras otra,
// y la mezcla se hace una vez. Apunta a g_pose, g_pose_mix, g_pose_lay o un cuadro del clip (props_unload la olvida).
static struct {
    const ModelAnimation *a, *fa, *la; // el clip, el de antes y el de la capa de arriba
    float t, ft, k, lt, lw, tw;
    const Transform *pose;
    // Y la de despues (pose_post): de quien, donde, girado cuanto y en que cuadro.
    const Transform *post;
    const void *owner;
    Vector3 at;
    float yaw;
    unsigned frame;
} g_pose_last;

static unsigned g_frame = 1; // los cuadros, de props_frame
static Vector3 g_eye;        // el ojo de este cuadro (props_frame)
static bool g_eye_set;

// ---------------------------------------------------------------- los pies en el suelo y las colas (src/sim/ik.h)
// Despues del clip (docs/PLAN_MOTOR_PRESTADO.md, paso 9), en la pose que comparten el cuerpo, lo puesto y lo empunado:
// - los pies: si quien camina esta parado en el suelo (no en la silla, ni saltando, ni nadando) y el suelo bajo cada pie
//   no esta a la altura del de su centro (una ladera, un escalon de la cueva), la pelvis baja lo que el pie de abajo
//   necesita y cada pierna (la IK de dos huesos) lleva su pie a su suelo, con la planta como en el clip;
// - las colas (tail_*, Tail_*, cola*): se mecen con retraso al arrancar, frenar o girar, con su resorte.
// Lejos no se nota: hasta IK_NEAR y TAIL_NEAR m del ojo.
#define IK_NEAR 30.0f
#define IK_REACH 0.45f // m: lo que mas sube o baja un pie para pisar
#define TAIL_NEAR 40.0f
#define TAIL_STIFF 80.0f // el resorte de la cola (1/s^2), su freno (1/s) y lo que cuelga (m/s^2)
#define TAIL_DAMP 7.0f
#define TAIL_SAG 3.0f
static PropsGround g_ground;
static void *g_ground_ctx;
static PoseXf g_pose_post[POSE_BONES]; // la pose con los pies y la cola

void props_set_ground(PropsGround ground, void *ctx) { g_ground = ground, g_ground_ctx = ctx; }

// ---------------------------------------------------------------- el piso de adentro de los recintos (src/sim/recinto.h)
// Cada piso se arma una vez, porque recinto_piso pide la altura del suelo en cada esquina de su grilla, y eso cuesta. Se
// guarda por su centro, su radio y su suelo; con otro suelo (otra version: otro mundo), se rehace. FLOOR_SLOTS, los que
// hace mas que no se usan se reemplazan. Se dibuja oscuro y casi opaco, levantado como la calzada de los fiordos
// (src/game/city_game.c): 4 cm y algo mas con la distancia, por la profundidad de 16 bits de Android.
#define FLOOR_SLOTS 96
#define FLOOR_TRIS 192
typedef struct {
    float cx, cz, r;
    const void *ctx;
    unsigned version, used; // used: el ultimo cuadro (0: libre)
    int n;
    float tri[FLOOR_TRIS * 9];
} FloorSlot;
static FloorSlot g_floor_slot[FLOOR_SLOTS];
static RecintoGrilla g_floor_grid;
static bool g_floor_on;
static Vector3 g_floor_eye; // la camara de la escena: el piso, hasta PROPS_FLOOR_FAR m de ella
static const Color FLOOR_COLOR = { 22, 18, 14, 225 };

void props_set_floor(const RecintoGrilla *grid, Vector3 eye) {
    g_floor_on = grid && grid->alto;
    if (g_floor_on) g_floor_grid = *grid, g_floor_eye = eye;
}

static const FloorSlot *floor_slot(float cx, float cz, float r) {
    FloorSlot *oldest = &g_floor_slot[0];
    for (int i = 0; i < FLOOR_SLOTS; i++) {
        FloorSlot *s = &g_floor_slot[i];
        if (s->used && s->cx == cx && s->cz == cz && s->r == r && s->ctx == g_floor_grid.ctx && s->version == g_floor_grid.version) {
            s->used = g_frame;
            return s;
        }
        if (s->used < oldest->used) oldest = s;
    }
    FloorSlot *s = oldest;
    s->cx = cx, s->cz = cz, s->r = r, s->ctx = g_floor_grid.ctx, s->version = g_floor_grid.version, s->used = g_frame;
    s->n = recinto_piso(cx, cz, r, &g_floor_grid, 0.0f, s->tri, FLOOR_TRIS);
    return s;
}

// Lo de cada esqueleto, buscado una vez por modelo: las piernas (muslo, pantorrilla y pie; -1 si no es bipedo), la
// pelvis, la cola (de la raiz a la punta) y lo de arriba (upper: spine_01 y lo que cuelga de el, la capa de
// props_track_layer; spine -1 si no lo tiene).
typedef struct {
    const Model *model;
    int leg[2][3], pelvis, spine, spines[3]; // spines: spine_01 a spine_03 (el giro del torso, AnimTrack.twist)
    int tail[SPRING_JOINTS], ntail;
    unsigned char upper[POSE_BONES];
} RigInfo;
#define RIG_INFOS 64
static RigInfo g_rig[RIG_INFOS];
static int g_rigs;

static int bone_named(const Model *m, const char *name) {
    for (int i = 0; i < m->boneCount; i++)
        if (!strcmp(m->bones[i].name, name)) return i;
    return -1;
}

static const RigInfo *rig_info(const Model *m) {
    for (int i = 0; i < g_rigs; i++)
        if (g_rig[i].model == m) return &g_rig[i];
    RigInfo *r = &g_rig[g_rigs < RIG_INFOS ? g_rigs++ : RIG_INFOS - 1];
    memset(r, 0, sizeof *r);
    r->model = m;
    static const char *LEG[2][3] = { { "thigh_l", "calf_l", "foot_l" }, { "thigh_r", "calf_r", "foot_r" } };
    for (int s = 0; s < 2; s++)
        for (int j = 0; j < 3; j++) r->leg[s][j] = bone_named(m, LEG[s][j]);
    r->pelvis = bone_named(m, "pelvis");
    r->spine = bone_named(m, "spine_01");
    r->spines[0] = r->spine, r->spines[1] = bone_named(m, "spine_02"), r->spines[2] = bone_named(m, "spine_03");
    for (int b = 0; r->spine >= 0 && b < m->boneCount && b < POSE_BONES; b++) { // los padres antes que los hijos
        int up = m->bones[b].parent;
        r->upper[b] = b == r->spine || (up >= 0 && up < b && r->upper[up]);
    }
    // Las colas de los tres esqueletos de los animales (el de 56 huesos, el de 49 y el de 26): cada hueso, hijo del de antes.
    static const char *TAILS[3][6] = { { "tail_1", "tail_2", "tail_3", "tail_4", "tail_leaf", NULL },
                                       { "Tail_Base", "Tail_Mid", "Tail_Mid001", "Tail_End", "Tail_Tip", NULL },
                                       { "cola", "cola_2", "cola_punta", NULL, NULL, NULL } };
    for (int k = 0; k < 3 && r->ntail == 0; k++) {
        int n = 0;
        for (; n < 6 && TAILS[k][n]; n++) {
            r->tail[n] = bone_named(m, TAILS[k][n]);
            if (r->tail[n] < 0 || (n > 0 && m->bones[r->tail[n]].parent != r->tail[n - 1])) break;
        }
        if (n >= 2 && (n == 6 || !TAILS[k][n])) r->ntail = n;
    }
    return r;
}

// Del espacio del modelo m (dibujado en pos, girado yaw) al mundo, y del mundo al modelo (inv: la inversa de su
// transform). dir_model: una direccion (sin correr).
static Vector3 to_world(const Model *m, Vector3 pos, float yaw, const float p[3]) {
    Vector3 q = Vector3Transform((Vector3){ p[0], p[1], p[2] }, m->transform);
    return Vector3Add(Vector3RotateByAxisAngle(q, (Vector3){ 0, 1, 0 }, yaw), pos);
}
static Vector3 to_model(const Matrix *inv, Vector3 pos, float yaw, Vector3 w) {
    return Vector3Transform(Vector3RotateByAxisAngle(Vector3Subtract(w, pos), (Vector3){ 0, 1, 0 }, -yaw), *inv);
}
static Vector3 dir_model(const Matrix *inv, Vector3 d) { return Vector3Subtract(Vector3Transform(d, *inv), Vector3Transform(Vector3Zero(), *inv)); }

static bool feet_on_ground(const Model *m, const RigInfo *r, int n, const Matrix *inv, Vector3 pos, float yaw) {
    float g0, dy[2];
    if (!g_ground(g_ground_ctx, pos.x, pos.z, &g0) || fabsf(pos.y - g0) > 0.25f) return false; // en el aire o en la silla
    for (int s = 0; s < 2; s++) {
        Vector3 w = to_world(m, pos, yaw, g_pose_post[r->leg[s][2]].t);
        float g;
        if (!g_ground(g_ground_ctx, w.x, w.z, &g)) g = g0;
        dy[s] = Clamp(g - g0, -IK_REACH, IK_REACH);
    }
    if (fabsf(dy[0]) < 0.01f && fabsf(dy[1]) < 0.01f) return false; // llano
    float drop = fminf(fminf(dy[0], dy[1]), 0.0f);
    Vector3 d = dir_model(inv, (Vector3){ 0.0f, drop, 0.0f }), pole = Vector3Normalize(dir_model(inv, (Vector3){ 0.0f, 0.0f, 1.0f }));
    pose_move_branch(g_pose_parent, n, g_pose_post, r->pelvis, (const float[3]){ d.x, d.y, d.z });
    for (int s = 0; s < 2; s++) {
        Vector3 lift = dir_model(inv, (Vector3){ 0.0f, dy[s] - drop, 0.0f });
        ik_leg(g_pose_parent, n, g_pose_post, r->leg[s][0], r->leg[s][1], r->leg[s][2], (const float[3]){ lift.x, lift.y, lift.z },
               (const float[3]){ pole.x, pole.y, pole.z });
    }
    return true;
}

// La cola de quien (owner: su AnimTrack), un paso por cuadro aunque su pose se pida varias veces.
typedef struct {
    const void *owner;
    const Model *model;
    SpringChain chain;
    unsigned frame;
    double t;
} TailSlot;
#define TAIL_SLOTS 48
static TailSlot g_tail[TAIL_SLOTS];

static TailSlot *tail_slot(const void *owner, const Model *m) {
    int free_at = -1, oldest = -1;
    for (int i = 0; i < TAIL_SLOTS; i++) {
        if (g_tail[i].owner == owner) {
            if (g_tail[i].model != m) g_tail[i].model = m, g_tail[i].chain.ok = false, g_tail[i].t = 0.0;
            return &g_tail[i];
        }
        if (!g_tail[i].owner && free_at < 0) free_at = i;
        else if (g_tail[i].owner && g_tail[i].frame != g_frame && (oldest < 0 || g_tail[i].frame < g_tail[oldest].frame)) oldest = i;
    }
    int k = free_at >= 0 ? free_at : oldest;
    if (k < 0) return NULL;
    memset(&g_tail[k], 0, sizeof g_tail[k]);
    g_tail[k].owner = owner, g_tail[k].model = m;
    return &g_tail[k];
}

static bool tail_spring(const Model *m, const RigInfo *r, int n, const Matrix *inv, Vector3 pos, float yaw, const void *owner) {
    TailSlot *s = tail_slot(owner, m);
    if (!s) return false;
    if (s->frame != g_frame) {
        float anim[SPRING_JOINTS][3];
        for (int i = 0; i < r->ntail; i++) {
            Vector3 w = to_world(m, pos, yaw, g_pose_post[r->tail[i]].t);
            anim[i][0] = w.x, anim[i][1] = w.y, anim[i][2] = w.z;
        }
        double now = GetTime();
        spring_chain_step(&s->chain, (const float(*)[3])anim, r->ntail, s->t > 0.0 ? (float)(now - s->t) : 1.0f, TAIL_STIFF,
                          TAIL_DAMP, TAIL_SAG);
        s->frame = g_frame, s->t = now;
    }
    if (!s->chain.ok || s->chain.n != r->ntail) return false;
    for (int k = 0; k + 1 < r->ntail; k++) { // de la raiz a la punta: cada hueso, hacia donde quedo su punta
        int b = r->tail[k], c = r->tail[k + 1];
        Vector3 at = { g_pose_post[b].t[0], g_pose_post[b].t[1], g_pose_post[b].t[2] };
        Vector3 cur = Vector3Subtract((Vector3){ g_pose_post[c].t[0], g_pose_post[c].t[1], g_pose_post[c].t[2] }, at);
        Vector3 tip = { s->chain.p[k + 1][0], s->chain.p[k + 1][1], s->chain.p[k + 1][2] };
        Vector3 want = Vector3Subtract(to_model(inv, pos, yaw, tip), at);
        if (Vector3Length(cur) < 1e-5f || Vector3Length(want) < 1e-5f) continue;
        Quaternion q = QuaternionFromVector3ToVector3(Vector3Normalize(cur), Vector3Normalize(want));
        pose_turn_branch(g_pose_parent, n, g_pose_post, b, (const float[3]){ at.x, at.y, at.z }, (const float[4]){ q.x, q.y, q.z, q.w });
    }
    return true;
}

// La pose del clip con los pies en el suelo y la cola con su resorte (en g_pose_post), o la del clip tal cual.
static const Transform *pose_post(const Model *m, const ModelAnimation *a, const Transform *pose, Vector3 pos, float yaw,
                                  const void *owner) {
    int n = a ? a->boneCount : 0;
    if (!pose || !m || n <= 0 || n > POSE_BONES || n != m->boneCount) return pose;
    float far2 = g_eye_set ? Vector3DistanceSqr(g_eye, pos) : 0.0f;
    const RigInfo *r = rig_info(m);
    bool legs = g_ground && r->leg[0][2] >= 0 && r->leg[1][2] >= 0 && r->pelvis >= 0 && far2 < IK_NEAR * IK_NEAR;
    bool tail = r->ntail >= 2 && owner && far2 < TAIL_NEAR * TAIL_NEAR;
    if (!legs && !tail) return pose;
    memcpy(g_pose_post, pose, sizeof(PoseXf) * (size_t)n);
    for (int b = 0; b < n; b++) g_pose_parent[b] = a->bones[b].parent;
    Matrix inv = MatrixInvert(m->transform);
    bool changed = false;
    if (legs) changed = feet_on_ground(m, r, n, &inv, pos, yaw) || changed;
    if (tail) changed = tail_spring(m, r, n, &inv, pos, yaw, owner) || changed;
    return changed ? (const Transform *)g_pose_post : pose;
}

static void pose_forget(void) {
    memset(&g_pose_last, 0, sizeof g_pose_last);
    g_rigs = 0; // los modelos se descargan: sus punteros pueden volver con otro
    memset(g_tail, 0, sizeof g_tail);
}

// La pose del clip a a los t segundos de su arranque: entre los dos cuadros vecinos (loops: en vuelta; si no, quieta en
// el ultimo), en out; o el cuadro tal cual, si cae justo en uno o el esqueleto no cabe en POSE_BONES. NULL si no tiene
// cuadros.
static const Transform *clip_pose(const ModelAnimation *a, float t, bool loops, PoseXf *out) {
    int n = a->boneCount;
    if (n <= 0 || a->frameCount <= 0) return NULL;
    int f0, f1;
    float frac;
    pose_frames(a->frameCount, ANIM_FPS, t, loops, &f0, &f1, &frac);
    if (frac <= 0.0f || f0 == f1 || n > POSE_BONES) return a->framePoses[f0];
    for (int b = 0; b < n; b++) g_pose_parent[b] = a->bones[b].parent;
    pose_blend(g_pose_parent, n, (const PoseXf *)a->framePoses[f0], (const PoseXf *)a->framePoses[f1], frac, out);
    return (const Transform *)out;
}

// El peso de la capa de arriba de track a los time segundos: entra en PROPS_LAYER_IN y sale en PROPS_LAYER_OUT.
static float layer_weight(const AnimTrack *tr, float time) {
    if (!tr || !tr->layer) return 0.0f;
    float w = pose_fade(time - tr->layer_on, PROPS_LAYER_IN);
    if (tr->layer_off >= 0.0f) w *= 1.0f - pose_fade(time - tr->layer_off, PROPS_LAYER_OUT);
    return w;
}

// La pose de body con su track a los time segundos (lo que dibuja props_draw_item_track): la del clip y, mientras se
// funde, la del clip de antes mezclada con ella; del torso para arriba, la de su capa (props_track_layer); dibujado en pos
// y girado yaw, con los pies en el suelo y la cola con su resorte (pose_post). *clip: el clip (NULL si no esta animado);
// *bm, su modelo. NULL si body no esta animado.
static const Transform *track_pose(Props *p, const InvItem *body, const AnimTrack *track, float time, Vector3 pos, float yaw,
                                   Model **bm, ModelAnimation **clip) {
    *bm = body ? cached_model(p, body) : NULL;
    ModelAnimation *a = *bm && track && track->clip ? anim_clip(p, body, track->clip, bm) : NULL;
    *clip = a;
    if (!a) return NULL;
    float t = (time - track->start) * track->rate;
    float k = track->from ? pose_fade(time - track->fade_at, POSE_FADE) : 1.0f;
    ModelAnimation *fa = NULL;
    if (k < 1.0f && a->boneCount <= POSE_BONES) {
        Model *fm;
        fa = anim_clip(p, body, track->from, &fm);
        if (fa && fa->boneCount != a->boneCount) fa = NULL; // otro esqueleto: sin fundir
    }
    float ft = fa ? (time - track->from_start) * track->from_rate : 0.0f;
    if (!fa) k = 1.0f;
    // La capa de arriba (props_track_layer): del torso para arriba, otro clip, con el peso de este momento.
    ModelAnimation *la = NULL;
    float lt = 0.0f, lw = layer_weight(track, time), tw = track->twist;
    const RigInfo *ri = (lw > 0.0f || tw != 0.0f) && a->boneCount <= POSE_BONES ? rig_info(*bm) : NULL;
    if (ri && ri->spine < 0) ri = NULL, tw = 0.0f; // sin columna: ni capa ni giro
    if (ri && lw > 0.0f) {
        Model *lm;
        la = anim_clip(p, body, track->layer, &lm);
        if (!la || strcmp(la->name, track->layer) != 0 || la->boneCount != a->boneCount) la = NULL;
        else lt = track->layer_hold >= 0.0f ? track->layer_hold * (float)(la->frameCount - 1) / ANIM_FPS : (time - track->layer_start) * track->layer_rate;
    }
    if (!la) lw = 0.0f;
    if (!ri) tw = 0.0f;
    const Transform *pose;
    if (a == g_pose_last.a && fa == g_pose_last.fa && t == g_pose_last.t && ft == g_pose_last.ft && k == g_pose_last.k &&
        la == g_pose_last.la && lt == g_pose_last.lt && lw == g_pose_last.lw && tw == g_pose_last.tw) {
        if (g_pose_last.frame == g_frame && g_pose_last.owner == track && g_pose_last.yaw == yaw && Vector3Equals(g_pose_last.at, pos))
            return g_pose_last.post; // el cuerpo, lo puesto y lo empunado de uno, en el mismo cuadro
        pose = g_pose_last.pose;
    } else {
        pose = clip_pose(a, t, anim_loops(a->name), g_pose);
        const Transform *was = pose && fa ? clip_pose(fa, ft, anim_loops(fa->name), g_pose_from) : NULL;
        if (was) {
            for (int b = 0; b < a->boneCount; b++) g_pose_parent[b] = a->bones[b].parent;
            pose_blend(g_pose_parent, a->boneCount, (const PoseXf *)was, (const PoseXf *)pose, k, g_pose_mix);
            pose = (const Transform *)g_pose_mix;
        }
        const Transform *over = pose && la ? clip_pose(la, lt, anim_loops(la->name), g_pose_over) : NULL; // un golpe: quieto al final
        if (over) {
            for (int b = 0; b < a->boneCount; b++) g_pose_parent[b] = a->bones[b].parent, g_layer_w[b] = ri->upper[b] ? lw : 0.0f;
            pose_layer(g_pose_parent, a->boneCount, (const PoseXf *)pose, (const PoseXf *)over, g_layer_w, g_pose_lay);
            pose = (const Transform *)g_pose_lay;
        }
        if (pose && tw != 0.0f) { // el torso, girado sobre la vertical: cada vertebra un poco, de abajo arriba
            int n = a->boneCount;
            if (pose != (const Transform *)g_pose_lay) memcpy(g_pose_lay, pose, sizeof(PoseXf) * (size_t)n);
            for (int b = 0; b < n; b++) g_pose_parent[b] = a->bones[b].parent;
            Matrix inv = MatrixInvert((*bm)->transform);
            Vector3 up = Vector3Normalize(dir_model(&inv, (Vector3){ 0.0f, 1.0f, 0.0f }));
            static const float SHARE[3] = { 0.4f, 0.3f, 0.3f };
            for (int s = 0; s < 3; s++) {
                int b = ri->spines[s];
                if (b < 0) continue;
                Quaternion q = QuaternionFromAxisAngle(up, tw * SHARE[s]);
                pose_turn_branch(g_pose_parent, n, g_pose_lay, b, g_pose_lay[b].t, (const float[4]){ q.x, q.y, q.z, q.w });
            }
            pose = (const Transform *)g_pose_lay;
        }
        g_pose_last.a = a, g_pose_last.fa = fa, g_pose_last.t = t, g_pose_last.ft = ft, g_pose_last.k = k;
        g_pose_last.la = la, g_pose_last.lt = lt, g_pose_last.lw = lw, g_pose_last.tw = tw;
        g_pose_last.pose = pose;
    }
    g_pose_last.post = pose_post(*bm, a, pose, pos, yaw, track);
    g_pose_last.frame = g_frame, g_pose_last.owner = track, g_pose_last.yaw = yaw, g_pose_last.at = pos;
    return g_pose_last.post;
}

// ---------------------------------------------------------------- la piel, en la CPU
// Lo que hace UpdateModelAnimation de raylib 5.5 (cada vertice, movido por sus huesos), en una pasada y sin repetir:
// - En las mallas cara por cara (sin indices: la oveja, la liebre, los cuerpos base), cada posicion se repite unas seis
//   veces, una por cara, con el color de cada cara. Como el remapeo de vertices de meshoptimizer: al cargar
//   (skin_prepare) salen las posiciones unicas, con sus huesos, y los pares posicion-normal unicos. Cada uno se mueve
//   una vez por piel y se copia a sus vertices.
// - raylib mueve la normal con la matriz entera del hueso, con su traslacion: la luz del shader (model_light.h) saldria
//   torcida. Aca va solo girada y normalizada, y solo si la luz va en el shader. Sin el, la luz va horneada y la
//   normal no se usa.
// Lo que sale es lo mismo que antes, cuenta por cuenta (UpdateModelAnimation y despues la normal girada). Las cuentas,
// en src/sim/skin.c (con sus pruebas); aca, el mapa de cada malla, la subida a la GPU y la medida (perf.h).
_Static_assert(sizeof(Matrix) == 16 * sizeof(float), "el Matrix de raylib son 16 floats (src/sim/skin.h)");
typedef struct {
    const float *key; // la malla: sus vertices en reposo
    SkinMap map;
} SkinEntry;
#define SKIN_MAPS 256 // las mallas animadas cargadas (los modelos animados tienen una)
static SkinEntry g_skin[SKIN_MAPS];
static int g_skins;

static void skin_forget(void) {
    for (int i = 0; i < g_skins; i++) skin_map_free(&g_skin[i].map);
    g_skins = 0;
}

// El mapa de cada malla animada, una vez, al cargar. Si no se puede (sin lugar en g_skin o mas de 65535 vertices), su
// piel va vertice por vertice (skin_apply).
static void skin_prepare(Model *m) {
    for (int i = 0; i < m->meshCount; i++) {
        const Mesh *me = &m->meshes[i];
        if (g_skins >= SKIN_MAPS || !me->boneIds || !me->boneWeights || !me->animVertices) continue;
        SkinEntry *e = &g_skin[g_skins];
        if (!skin_map_build(&e->map, me->vertexCount, me->vertices, me->animNormals ? me->normals : NULL, me->boneIds, me->boneWeights))
            continue;
        e->key = me->vertices;
        g_skins++;
    }
}

static const SkinMap *skin_find(const Mesh *me) {
    for (int i = 0; i < g_skins; i++)
        if (g_skin[i].key == me->vertices) return &g_skin[i].map;
    return NULL;
}

// ---------------------------------------------------------------- la piel de lo lejano (props_frame)
// Las mallas animadas de un modelo tienen un solo buffer en la GPU, que rehace cada uno que se dibuja con ese modelo.
// Quien esta lejos guarda la suya en un lugar propio (FarSkin: una copia en la GPU de las mallas animadas de su modelo),
// la rehace cada 2 o 4 cuadros y entre medio dibuja la guardada. Hay FAR_SLOTS lugares, de a uno por personaje (su
// AnimTrack); si no queda ninguno libre en este cuadro, la piel va como siempre. Se arman cuando alguien lejos los pide
// por primera vez y se reusan: al cambiar de dueño con el mismo modelo, la copia sirve tal cual; con otro, se rehace.
#define FAR_SLOTS 32
#define FAR_MESHES 5 // las mallas animadas de un modelo que se copian (la gente y los animales tienen una; el protagonista,
                     // cinco piezas: src/sim/mudas.h)
typedef struct {
    const void *owner;      // su AnimTrack
    const Model *model;     // el modelo que copia: el que se dibuja
    Mesh gpu[FAR_MESHES];   // de cada malla animada, solo sus buffers (vaoId y vboId; vboId NULL: no se copio)
    unsigned skinned, used; // el cuadro de su ultima piel y el de su ultimo dibujo
    bool ready;             // la copia tiene una piel suya
} FarSkin;
static FarSkin g_far[FAR_SLOTS];
static FarSkin *g_skin_into; // donde sube la piel skin_mesh: el lugar de quien se dibuja, o NULL (el buffer de la malla)
// Las mallas que se animan y se dibujan de lo que sigue (props_set_mesh_mask): el protagonista por piezas.
static unsigned g_mesh_mask = ~0u;

void props_set_mesh_mask(unsigned mask) { g_mesh_mask = mask; }

static bool mesh_shown(int i) { return i >= 32 || (g_mesh_mask & (1u << i)); }

static float g_scale = 1.0f; // props_set_scale

void props_set_scale(float scale) { g_scale = scale > 0.0f ? scale : 1.0f; }

// DrawModelEx, girado yaw alrededor de +Y en pos: solo las mallas de g_mesh_mask (un modelo con solo esas, que DrawModelEx
// dibuja con su material y su tinte como siempre).
#define MASK_MESHES 8
static void draw_model_yaw(Model m, Vector3 pos, float yaw, Color tint) {
    Mesh sel[MASK_MESHES];
    int mat[MASK_MESHES];
    if (g_mesh_mask != ~0u && m.meshCount <= MASK_MESHES) {
        int n = 0;
        for (int i = 0; i < m.meshCount; i++)
            if (mesh_shown(i)) sel[n] = m.meshes[i], mat[n] = m.meshMaterial[i], n++;
        if (!n) return;
        m.meshes = sel, m.meshMaterial = mat, m.meshCount = n;
    }
    DrawModelEx(m, pos, (Vector3){ 0, 1, 0 }, yaw * RAD2DEG, (Vector3){ g_scale, g_scale, g_scale }, tint);
}

void props_frame(Vector3 eye) {
    g_eye = eye, g_eye_set = true;
    g_frame++;
}

static void far_free(FarSkin *f) {
    for (int i = 0; i < FAR_MESHES; i++)
        if (f->gpu[i].vboId) UnloadMesh(f->gpu[i]); // solo la GPU: la copia no tiene arreglos propios
    memset(f, 0, sizeof *f);
}

static void far_forget(void) {
    for (int i = 0; i < FAR_SLOTS; i++) far_free(&g_far[i]);
}

// La copia de las mallas animadas de m: sus posiciones y normales (que cambian) y, para dibujarla sola, su textura, sus
// colores y sus indices. Sin los huesos: la piel se hace en la CPU.
static void far_build(FarSkin *f, const Model *m) {
    for (int i = 0; i < m->meshCount && i < FAR_MESHES; i++) {
        const Mesh *me = &m->meshes[i];
        if (!me->animVertices || !me->boneIds || me->vertexCount <= 0) continue; // lo quieto, con su buffer de siempre
        Mesh c = { 0 };
        c.vertexCount = me->vertexCount, c.triangleCount = me->triangleCount;
        c.vertices = me->animVertices, c.normals = me->animNormals ? me->animNormals : me->normals;
        c.texcoords = me->texcoords, c.colors = me->colors, c.indices = me->indices;
        UploadMesh(&c, true);
        f->gpu[i] = (Mesh){ .vertexCount = c.vertexCount, .vaoId = c.vaoId, .vboId = c.vboId };
    }
    f->model = m;
}

// Cada cuantos cuadros rehace su piel quien esta en pos: 1 cerca; lejos, 2; mas lejos, 4.
static int far_every(Vector3 pos) {
    float d = g_eye_set ? Vector3Distance(pos, g_eye) : 0.0f;
    return d > 2.0f * PROPS_FAR_SKIN ? 4 : d > PROPS_FAR_SKIN ? 2 : 1;
}

// El lugar de owner con el modelo m, si esta lejos; NULL si esta cerca o no queda lugar en este cuadro.
static FarSkin *far_slot(const void *owner, const Model *m, int every) {
    if (every <= 1 || !owner || !m) return NULL;
    int k = -1, oldest = -1;
    for (int i = 0; i < FAR_SLOTS; i++) {
        FarSkin *f = &g_far[i];
        if (f->owner == owner) {
            if (f->model == m) return f;
            k = i; // el mismo con otro modelo: se rehace aca
            break;
        }
        if (!f->owner) {
            if (k < 0) k = i;
        } else if (f->used != g_frame && (oldest < 0 || f->used < g_far[oldest].used)) {
            oldest = i; // el que hace mas que no se dibuja (no uno de este cuadro)
        }
    }
    if (k < 0) k = oldest;
    if (k < 0) return NULL;
    FarSkin *f = &g_far[k];
    if (f->model != m) far_free(f), far_build(f, m);
    f->owner = owner, f->ready = false, f->used = g_frame;
    f->skinned = g_frame - (unsigned)(k % every); // la proxima piel, corrida segun el lugar: no todos en el mismo cuadro
    return f;
}

// Dibuja item con la piel guardada de f: las mallas de su modelo, un momento con los buffers de la copia.
static void far_draw(Props *p, const InvItem *item, Vector3 pos, float yaw, FarSkin *f) {
    Model *m = (Model *)f->model;
    unsigned vao[FAR_MESHES];
    unsigned *vbo[FAR_MESHES];
    for (int i = 0; i < m->meshCount && i < FAR_MESHES; i++) {
        vao[i] = m->meshes[i].vaoId, vbo[i] = m->meshes[i].vboId;
        if (f->gpu[i].vboId) m->meshes[i].vaoId = f->gpu[i].vaoId, m->meshes[i].vboId = f->gpu[i].vboId;
    }
    props_draw_item(p, item, pos, yaw, 1.0f);
    for (int i = 0; i < m->meshCount && i < FAR_MESHES; i++) m->meshes[i].vaoId = vao[i], m->meshes[i].vboId = vbo[i];
}

// La piel de una malla (la index de su modelo) con las matrices de sus huesos (boneMatrices): sus posiciones y, con la
// luz en el shader, sus normales, subidas una vez (a la copia de g_skin_into, si hay). Devuelve cuanto se movio.
static int skin_mesh(Mesh *me, int index, bool lit) {
    int n = me->vertexCount;
    if (!me->boneMatrices || !me->animVertices || !me->boneIds || !me->boneWeights || n <= 0) return 0;
    const float *bones = (const float *)me->boneMatrices;
    bool normals = lit && me->normals && me->animNormals;
    const SkinMap *s = skin_find(me);
    int moved = s ? skin_map_apply(s, bones, me->animVertices, normals ? me->animNormals : NULL)
                  : skin_apply(n, bones, me->vertices, normals ? me->normals : NULL, me->boneIds, me->boneWeights,
                               me->animVertices, normals ? me->animNormals : NULL);
    const unsigned *vbo = me->vboId;
    if (g_skin_into && index < FAR_MESHES && g_skin_into->gpu[index].vboId) vbo = g_skin_into->gpu[index].vboId;
    rlUpdateVertexBuffer(vbo[0], me->animVertices, n * 3 * (int)sizeof(float), 0);
    if (normals && vbo[2]) rlUpdateVertexBuffer(vbo[2], me->animNormals, n * 3 * (int)sizeof(float), 0);
    return moved;
}

static void animate(Model *m, const ModelAnimation *a, int frame) {
    perf_begin(PERF_SKIN);
    UpdateModelAnimationBones(*m, *a, frame); // las matrices de los huesos, en cada malla
    bool lit = model_light_ready();
    int verts = 0, moved = 0;
    for (int i = 0; i < m->meshCount; i++) {
        if (!mesh_shown(i)) continue; // lo que no se dibuja, sin piel
        verts += m->meshes[i].vertexCount, moved += skin_mesh(&m->meshes[i], i, lit);
    }
    perf_skin(verts, moved);
    perf_end(PERF_SKIN);
}

// La piel de m con una pose (como un cuadro: el espacio del modelo) del esqueleto bones, en un clip de un cuadro.
static void animate_pose(Model *m, BoneInfo *bones, int count, const Transform *pose) {
    Transform *frames[1] = { (Transform *)pose };
    ModelAnimation one;
    memset(&one, 0, sizeof one);
    one.boneCount = count;
    one.frameCount = 1;
    one.bones = bones;
    one.framePoses = frames;
    animate(m, &one, 0);
}

// ---------------------------------------------------------------- la gente (src/sim/gente.h)
// Las personas (personaje.gente.pNN, de tools/modelos/personajes.py) no traen clips: llevan los del cuerpo de su clase
// (el comun o el de la mujer) a su medida, como posar de personajes.py. Cada hueso gira lo que gira el de la clase desde
// su reposo; sus articulaciones siguen sus propios largos, y la cadera se corre lo que la de la clase, a la escala de su
// altura. La pose va en un clip de un cuadro, en arreglos fijos (nada se pide por cuadro), y raylib la pone en su piel.
#define PERSON_BONES 64
static Transform g_person_pose[PERSON_BONES];
static Quaternion g_person_turn[PERSON_BONES];
static const unsigned *g_person_colors; // las capas de la que se dibuja (props_set_colors), o NULL: las de su imagen

void props_set_colors(const unsigned *colors) { g_person_colors = colors; }

// El numero de la persona del id (personaje.gente.pNN), o 0 si no es una persona.
static int person_number(const InvItem *it) {
    if (!it || strncmp(it->id, "personaje.gente.p", 17) != 0) return 0;
    int n = atoi(it->id + 17);
    return n >= 1 && n <= GENTE_MALLAS ? n : 0;
}

// El cuerpo de la clase de la persona, el que trae sus clips; NULL si it no es una persona. Los brutos de las tierras
// quemadas (personaje.bruto.*, de tools/modelos/brutos.py) son de la clase del gigante: su esqueleto, a 2,7 m; los restos
// (personaje.restos.*, el esqueleto de los naufragios: tambien de brutos.py), de la del cuerpo comun. Los tres cuerpos se
// buscan una vez por inventario (se pide varias veces por persona en cada cuadro).
static const InvItem *person_class(Props *p, const InvItem *it) {
    static const Inventory *de;
    static const InvItem *clase[3];
    int n = person_number(it);
    bool bruto = it && !strncmp(it->id, "personaje.bruto.", 16), restos = it && !strncmp(it->id, "personaje.restos.", 17);
    if ((!n && !bruto && !restos) || !p->inv) return NULL;
    if (de != p->inv) {
        clase[0] = inventory_find(p->inv, "personaje.base.cuerpo_comun");
        clase[1] = inventory_find(p->inv, "personaje.base.cuerpo_mujer");
        clase[2] = inventory_find(p->inv, "personaje.base.cuerpo_gigante");
        de = p->inv;
    }
    return bruto ? clase[2] : restos ? clase[0] : clase[gente_malla(n).mujer ? 1 : 0];
}

// La pose de la persona pm con la pose pose (de bones huesos: track_pose) de su clase cm, en g_person_pose. false si
// el esqueleto no es el mismo (los 56 huesos del maniqui, en el mismo orden: los padres antes que los hijos).
static bool person_pose(const Model *pm, const Model *cm, const Transform *pose, int bones) {
    int n = pm->boneCount;
    if (!pose || n <= 0 || n > PERSON_BONES || n != cm->boneCount || n != bones || !pm->bindPose || !cm->bindPose) return false;
    for (int b = 0; b < n; b++) {
        Transform pb = pm->bindPose[b], cb = cm->bindPose[b], fr = pose[b];
        Quaternion turn = QuaternionMultiply(fr.rotation, QuaternionInvert(cb.rotation));
        int up = pm->bones[b].parent;
        Vector3 t = pb.translation;
        if (up >= 0 && up < b) {
            if (!strcmp(pm->bones[b].name, "pelvis") && fabsf(cb.translation.y) > 1e-4f)
                t = Vector3Add(pb.translation, Vector3Scale(Vector3Subtract(fr.translation, cb.translation),
                                                            pb.translation.y / cb.translation.y));
            else
                t = Vector3Add(g_person_pose[up].translation,
                               Vector3RotateByQuaternion(Vector3Subtract(pb.translation, pm->bindPose[up].translation),
                                                         g_person_turn[up]));
        }
        g_person_turn[b] = turn;
        g_person_pose[b] = (Transform){ t, QuaternionMultiply(turn, pb.rotation), (Vector3){ 1.0f, 1.0f, 1.0f } };
    }
    return true;
}

// La piel de pm con la pose de g_person_pose.
static void person_apply(Model *pm) { animate_pose(pm, pm->bones, pm->boneCount, g_person_pose); }

void props_draw_item_anim(Props *p, const InvItem *item, Vector3 pos, float yaw, const char *clip, float time) {
    Model *m;
    ModelAnimation *a = anim_clip(p, item, clip, &m);
    const Transform *pose = a ? clip_pose(a, time, true, g_pose_item) : NULL; // en vuelta, aunque sea un golpe
    if (pose) animate_pose(m, a->bones, a->boneCount, pose);
    props_draw_item(p, item, pos, yaw, 1.0f);
}

// El cambio de clip: el nuevo, desde time a rate; el de antes (si habia), se funde mientras sigue a su ritmo. Morir,
// desde el suelo (abatido o derribado), ya termino: anim_switch_start.
static void track_switch(AnimTrack *t, const char *clip, float time, float rate) {
    float start = anim_switch_start(t->clip, clip, time);
    if (t->clip && clip) t->from = t->clip, t->from_start = t->start, t->from_rate = t->rate, t->fade_at = time;
    else t->from = NULL;
    t->clip = clip, t->start = start, t->rate = rate;
}

AnimTrack anim_track_next(const AnimTrack *track, const char *clip, float time) {
    AnimTrack t = *track;
    if (!t.clip || !clip || strcmp(t.clip, clip) != 0) {
        track_switch(&t, clip, time, 1.0f);
        t.left = 0.0f;
    }
    return t;
}

void props_draw_item_track(Props *p, const InvItem *item, Vector3 pos, float yaw, const char *clip, float time, float fit,
                           AnimTrack *track) {
    const InvItem *klass = person_class(p, item); // una persona: con los clips de su clase
    const InvItem *body = klass ? klass : item;
    Model *m;
    ModelAnimation *a = anim_clip(p, body, clip, &m);
    bool again = fit > track->left + 0.05f; // otro golpe con el mismo clip (la lanza, el mismo golpe de la serie)
    track->left = fit;
    if (again || !track->clip || !clip || strcmp(track->clip, clip) != 0) {
        track_switch(track, clip, time, 1.0f);
        // Un golpe entero en lo que el juego le da (0,4 s el del jugador; los clips duran de 0,5 a 2 s).
        if (a && fit > 0.0f && !anim_loops(a->name)) track->rate = Clamp((float)a->frameCount / ANIM_FPS / fit, 0.5f, 5.0f);
    }
    // Lejos, su piel guardada mientras no le toque rehacerla (props_frame).
    int every = far_every(pos);
    Model *drawn = cached_model(p, item); // el que se dibuja: el de la persona, o el del modelo animado
    FarSkin *f = far_slot(track, drawn, every);
    if (f && f->ready && g_frame - f->skinned < (unsigned)every) {
        perf_skin_kept();
    } else {
        ModelAnimation *ta;
        const Transform *pose = track_pose(p, body, track, time, pos, yaw, &m, &ta);
        bool skinned = false;
        g_skin_into = f; // la piel de este, a su copia
        if (klass) {
            if (drawn && pose && person_pose(drawn, m, pose, ta->boneCount)) person_apply(drawn), skinned = true;
        } else if (pose) {
            animate_pose(m, ta->bones, ta->boneCount, pose), skinned = true;
        }
        g_skin_into = NULL;
        if (f && skinned) f->ready = true, f->skinned = g_frame;
    }
    if (f) f->used = g_frame;
    if (klass && g_person_colors) model_light_layers(g_person_colors, gente_base(person_number(item)));
    if (f && f->ready) far_draw(p, item, pos, yaw, f);
    else props_draw_item(p, item, pos, yaw, 1.0f);
    if (klass && g_person_colors) model_light_layers(NULL, NULL);
}

float props_clip_seconds(Props *p, const InvItem *item, const char *clip) {
    const InvItem *klass = person_class(p, item);
    Model *m;
    const ModelAnimation *a = clip ? anim_clip(p, klass ? klass : item, clip, &m) : NULL;
    return a && !strcmp(a->name, clip) ? (float)a->frameCount / ANIM_FPS : 0.0f; // no el idle que lo reemplaza
}

void props_track_layer(Props *p, const InvItem *item, AnimTrack *tr, const char *clip, float time, float fit, float hold) {
    if (!clip) { // la capa se va, fundida; despues, nada
        if (tr->layer && tr->layer_off < 0.0f) tr->layer_off = time;
        if (tr->layer && time - tr->layer_off >= PROPS_LAYER_OUT) tr->layer = NULL;
        tr->layer_left = 0.0f;
        return;
    }
    const InvItem *klass = person_class(p, item); // una persona: los clips de su clase
    Model *m;
    const ModelAnimation *a = anim_clip(p, klass ? klass : item, clip, &m);
    if (!a || strcmp(a->name, clip) != 0) { // el modelo no lo trae (no el idle que lo reemplaza)
        tr->layer = NULL;
        return;
    }
    bool again = fit > tr->layer_left + 0.05f; // otro golpe, aunque sea el mismo clip
    tr->layer_left = fit;
    if (!tr->layer || tr->layer_off >= 0.0f) { // entra, o vuelve mientras se iba: desde el peso que le quedaba
        float w0 = layer_weight(tr, time);
        tr->layer_on = time - w0 * PROPS_LAYER_IN, tr->layer_off = -1.0f;
        again = true;
    }
    if (again || strcmp(tr->layer, clip) != 0) {
        tr->layer = clip, tr->layer_start = time;
        tr->layer_rate = fit > 0.0f ? Clamp((float)a->frameCount / ANIM_FPS / fit, 0.5f, 5.0f) : 1.0f;
    }
    tr->layer_hold = hold;
}

void anim_track_rate(AnimTrack *track, const char *clip, float time, float rate) {
    if (!clip || rate <= 0.0f) return;
    if (!track->clip || strcmp(track->clip, clip) != 0) {
        track_switch(track, clip, time, rate); // la marcha nueva, fundida con la de antes
        track->left = 0.0f;
        return;
    }
    if (fabsf(rate - track->rate) < 1e-3f) return;
    float phase = (time - track->start) * track->rate; // los segundos del clip que ya van
    track->start = time - phase / rate;
    track->rate = rate;
}

bool props_bone_point(Props *p, const InvItem *item, Vector3 pos, float yaw, const AnimTrack *track, float time, const char *bone,
                      Vector3 *out) {
    const InvItem *klass = person_class(p, item);
    Model *m;
    ModelAnimation *a;
    const Transform *pose = track_pose(p, klass ? klass : item, track, time, pos, yaw, &m, &a); // la que dibuja (fundida)
    if (!pose) return false;
    Model *pm = klass ? cached_model(p, item) : m; // una persona: sus huesos, con el clip de su clase
    if (!pm || (klass && !person_pose(pm, m, pose, a->boneCount))) return false;
    for (int b = 0; b < pm->boneCount && b < a->boneCount; b++) {
        if (strcmp(pm->bones[b].name, bone) != 0) continue;
        Transform t = klass ? g_person_pose[b] : pose[b];
        Vector3 q = Vector3RotateByAxisAngle(Vector3Transform(t.translation, pm->transform), (Vector3){ 0, 1, 0 }, yaw);
        *out = Vector3Add(q, pos);
        return true;
    }
    return false;
}

// Color del marcador segun la categoria del inventario (igual que en la galeria).
static Color category_color(const char *cat) {
    if (!strcmp(cat, "mapa")) return (Color){ 120, 140, 80, 255 };
    if (!strcmp(cat, "animal")) return (Color){ 160, 115, 75, 255 };
    if (!strcmp(cat, "utileria")) return (Color){ 165, 135, 100, 255 };
    if (!strcmp(cat, "totem")) return (Color){ 125, 75, 45, 255 };
    return (Color){ 190, 160, 120, 255 };
}

static Color g_tint = { 255, 255, 255, 255 }; // la luz de alrededor (props_set_tint)

void props_set_tint(Color tint) { g_tint = tint; }
Color props_get_tint(void) { return g_tint; }

bool props_draw_item_biome(Props *p, const InvItem *item, Matrix transform, int biome) {
    int slot = load_slot(p, item, BIOME_VARIANT + biome);
    if (slot < 0 || !p->cache[slot].loaded) return props_draw_item_matrix(p, item, transform);
    Model *m = &p->cache[slot].model;
    Matrix saved = m->transform;
    m->transform = MatrixMultiply(saved, transform);
    DrawModel(*m, (Vector3){ 0, 0, 0 }, 1.0f, g_tint);
    m->transform = saved;
    return true;
}

void props_draw_floor(const char *id, Vector3 center, float scale) {
    if (!g_floor_on) return;
    float r = recinto_radio(id) * scale;
    if (!(r > 0.0f)) return;
    float d = Vector3Distance(g_floor_eye, center);
    if (d > PROPS_FLOOR_FAR + r) return;
    const FloorSlot *s = floor_slot(center.x, center.z, r);
    if (s->n <= 0) return;
    float lift = 0.04f + 0.0004f * d;
    Color c = ColorTint(FLOOR_COLOR, g_tint);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(c.r, c.g, c.b, c.a);
    for (int i = 0; i < s->n * 3; i++) rlVertex3f(s->tri[i * 3], s->tri[i * 3 + 1] + lift, s->tri[i * 3 + 2]);
    rlEnd();
}

bool props_draw_item_matrix(Props *p, const InvItem *item, Matrix transform) {
    Model *m = cached_model(p, item);
    if (!m) return false;
    Matrix saved = m->transform;
    m->transform = MatrixMultiply(saved, transform);
    DrawModel(*m, (Vector3){ 0, 0, 0 }, 1.0f, g_tint);
    m->transform = saved;
    // El piso de adentro (si es un recinto): con la base donde la lleva transform, a su escala (el largo de su eje X).
    props_draw_floor(item->id, (Vector3){ transform.m12, transform.m13, transform.m14 },
                     sqrtf(transform.m0 * transform.m0 + transform.m1 * transform.m1 + transform.m2 * transform.m2));
    return true;
}

// ---------------------------------------------------------------- el equipo puesto
// Los anclajes de cada cuerpo (src/world/anclajes.inc, de tools/modelos/patron.py): el hueso y la matriz que lleva el
// objeto, en su marco, a la pose de reposo del cuerpo.
typedef struct {
    const char *bone;
    Matrix m;
} GearSocketDef;
// Cada casco en GEAR_HEAD: su escala en cada cuerpo, relativa a la del anclaje (la del casco que mas pide).
typedef struct {
    const char *id;
    float k[GEAR_BODY_COUNT];
} GearHelmetFit;
#include "anclajes.inc"

// La escala de item en GEAR_HEAD del cuerpo body (GEAR_HELMET_FIT): 1 si no esta en la tabla (la del anclaje, con la
// que ningun casco se mete en esa cabeza).
static float helmet_fit(const InvItem *item, int body) {
    for (size_t i = 0; i < sizeof(GEAR_HELMET_FIT) / sizeof(GEAR_HELMET_FIT[0]); i++)
        if (!strcmp(item->id, GEAR_HELMET_FIT[i].id)) return GEAR_HELMET_FIT[i].k[body];
    return 1.0f;
}

// La matriz de la piel de un hueso que va del reposo in a la pose out: la misma cuenta que UpdateModelAnimationBones
// (raylib 5.5), para que lo rigido siga al hueso igual que la piel.
static Matrix skin_matrix(Transform in, Transform out) {
    Quaternion inv_r = QuaternionInvert(in.rotation);
    Vector3 inv_t = Vector3RotateByQuaternion(Vector3Negate(in.translation), inv_r);
    Vector3 inv_s = Vector3Divide((Vector3){ 1.0f, 1.0f, 1.0f }, in.scale);
    Vector3 t = Vector3Add(Vector3RotateByQuaternion(Vector3Multiply(out.scale, inv_t), out.rotation), out.translation);
    Quaternion r = QuaternionMultiply(out.rotation, inv_r);
    Vector3 s = Vector3Multiply(out.scale, inv_s);
    return MatrixMultiply(MatrixMultiply(QuaternionToMatrix(r), MatrixTranslate(t.x, t.y, t.z)), MatrixScale(s.x, s.y, s.z));
}

// Una prenda sin animar (su cuerpo no lo esta): de vuelta a su reposo, que la malla guarda la pose del ultimo que la
// llevo (la misma prenda la llevan muchos, un cuadro cada uno).
static void rest_pose(Model *m) {
    for (int i = 0; i < m->meshCount; i++) {
        Mesh *me = &m->meshes[i];
        if (!me->boneMatrices || !me->animVertices) continue;
        rlUpdateVertexBuffer(me->vboId[0], me->vertices, me->vertexCount * 3 * (int)sizeof(float), 0);
        if (me->normals) rlUpdateVertexBuffer(me->vboId[2], me->normals, me->vertexCount * 3 * (int)sizeof(float), 0);
    }
}

bool props_draw_worn(Props *p, const InvItem *wear, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track,
                     float time) {
    if (!wear || person_class(p, body)) return false; // la gente lleva su ropa en su malla (lo puesto es del jugador)
    int bi = gear_body(body);
    int slot = bi ? load_slot(p, wear, BODY_VARIANT + bi) : -1;
    if (slot < 0 || !p->cache[slot].loaded) slot = load_slot(p, wear, -1); // sin su variante: la del comun
    if (slot < 0 || !p->cache[slot].loaded) return false;
    Model *wm = &p->cache[slot].model;
    Model *bm;
    ModelAnimation *a;
    const Transform *pose = track_pose(p, body, track, time, pos, yaw, &bm, &a); // la del cuerpo (fundida)
    // El mismo esqueleto que el cuerpo (si no, UpdateModelAnimation no puede: los 56 huesos de humanoide.py).
    bool same = pose && wm->meshCount > 0 && wm->meshes[0].boneMatrices && wm->meshes[0].boneCount == a->boneCount;
    if (same) animate_pose(wm, a->bones, a->boneCount, pose);
    else rest_pose(wm);
    draw_model_yaw(*wm, pos, yaw, g_tint);
    return true;
}

Matrix props_socket_matrix(Props *p, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track, float time,
                           GearSocket socket) {
    // Una persona: el anclaje de su clase, llevado de su reposo al hueso de la persona en este cuadro (lo empunado va
    // en su mano, con sus largos).
    const InvItem *klass = person_class(p, body);
    const GearSocketDef *d = &GEAR_SOCKETS[gear_body(klass ? klass : body)][socket];
    Model *bm;
    ModelAnimation *a;
    const Transform *pose = track_pose(p, klass ? klass : body, track, time, pos, yaw, &bm, &a); // la del cuerpo (fundida)
    Model *pm = klass ? cached_model(p, body) : NULL;
    bool person = pm && pose && person_pose(pm, bm, pose, a->boneCount);
    Matrix bone = MatrixIdentity(), body_t = person ? pm->transform : bm ? bm->transform : MatrixIdentity();
    for (int b = 0; pose && b < bm->boneCount && b < a->boneCount; b++) {
        if (strcmp(bm->bones[b].name, d->bone) != 0) continue;
        bone = skin_matrix(bm->bindPose[b], person ? g_person_pose[b] : pose[b]);
        break;
    }
    Matrix world = MatrixMultiply(MatrixRotate((Vector3){ 0, 1, 0 }, yaw), MatrixTranslate(pos.x, pos.y, pos.z));
    return MatrixMultiply(MatrixMultiply(MatrixMultiply(d->m, bone), body_t), world);
}

bool props_draw_socket(Props *p, const InvItem *item, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track,
                       float time, GearSocket socket) {
    Model *im = item ? cached_model(p, item) : NULL;
    if (!im) return false;
    Matrix m = props_socket_matrix(p, body, pos, yaw, track, time, socket);
    if (socket == GEAR_HEAD) { // el casco, a su escala en esa cabeza (alrededor de su origen: el centro del craneo)
        float k = helmet_fit(item, gear_body(body));
        m = MatrixMultiply(MatrixScale(k, k, k), m);
    }
    Matrix saved = im->transform;
    im->transform = MatrixMultiply(saved, m);
    DrawModel(*im, (Vector3){ 0, 0, 0 }, 1.0f, g_tint);
    im->transform = saved;
    return true;
}

void props_draw_item(Props *p, const InvItem *item, Vector3 pos, float yaw, float grow) {
    Model *m = cached_model(p, item);
    if (m && grow >= 1.0f) {
        draw_model_yaw(*m, pos, yaw, g_tint);
        props_draw_floor(item->id, pos, g_scale); // el piso de adentro, si es un recinto
        return;
    }
    if (!m && grow >= 1.0f && vegetation_draw_prop(item->id, item->w, item->l, pos, yaw)) return; // las matas, con sus hojas
    if (!m && grow >= 1.0f && voxs_draw_item(item, pos, yaw)) return; // las obras de la tribu, con el kit
    // Marcador: caja con las medidas del inventario (largo en X local, ancho en Z), girada con yaw.
    float h = (item->texture || item->h <= 0.0f ? 0.03f : item->h) * fmaxf(grow, 0.05f);
    Color c = grow < 1.0f ? (Color){ 150, 120, 80, 255 } : category_color(item->category);
    rlPushMatrix();
    rlTranslatef(pos.x, pos.y, pos.z);
    rlRotatef(yaw * RAD2DEG, 0, 1, 0);
    Vector3 size = { fmaxf(item->l, 0.05f), h, fmaxf(item->w, 0.05f) };
    Vector3 center = { 0, h * 0.5f, 0 };
    DrawCubeV(center, size, c);
    DrawCubeWiresV(center, size, ColorBrightness(c, -0.5f));
    if (grow < 1.0f) { // andamio: el volumen final, en alambre
        Vector3 full = { size.x, fmaxf(item->h, 0.05f), size.z };
        DrawCubeWiresV((Vector3){ 0, full.y * 0.5f, 0 }, full, (Color){ 90, 70, 50, 255 });
    }
    rlPopMatrix();
}

void props_draw_ghost(Props *p, const InvItem *item, Vector3 pos, float yaw, Color tint) {
    Model *m = cached_model(p, item);
    if (m) {
        DrawModelEx(*m, pos, (Vector3){ 0, 1, 0 }, yaw * RAD2DEG, (Vector3){ 1, 1, 1 }, tint);
        return;
    }
    rlPushMatrix();
    rlTranslatef(pos.x, pos.y, pos.z);
    rlRotatef(yaw * RAD2DEG, 0, 1, 0);
    Vector3 size = { fmaxf(item->l, 0.05f), fmaxf(item->h, 0.05f), fmaxf(item->w, 0.05f) };
    DrawCubeV((Vector3){ 0, size.y * 0.5f, 0 }, size, tint);
    DrawCubeWiresV((Vector3){ 0, size.y * 0.5f, 0 }, size, ColorAlpha(tint, 1.0f));
    rlPopMatrix();
}

bool props_is_fire(const InvItem *item, float *scale) {
    if (!item) return false;
    bool bon = !strcmp(item->id, "estructura.campamento.hoguera");
    if (!bon && strcmp(item->id, "estructura.campamento.fogata")) return false;
    if (scale) *scale = bon ? 2.0f : 1.0f;
    return true;
}

// Un arma o un escudo en el suelo (v0.23.0: el que se le cae a alguien, el que se deja), tendido: el arma, con la hoja
// (su +Y) a lo largo de yaw y apoyada en su canto; el escudo, de cara al cielo (su +X arriba). false si no es uno de ellos
// o no tiene modelo (la caja del inventario, como antes).
static bool draw_lying(Props *p, const InvItem *it, Vector3 pos, float yaw) {
    bool weapon = !strncmp(it->id, "arma.", 5), shield = !strncmp(it->id, "escudo.", 7);
    BoundingBox b;
    if ((!weapon && !shield) || !props_model_box(p, it, &b)) return false;
    // De costado: el arma gira -90 grados sobre su Z (+Y pasa a +X) y lo mas bajo queda en -max.x; el escudo, +90 (+X
    // pasa a +Y) y lo mas bajo, min.x. Se sube eso, y un poco.
    Matrix m = weapon ? MatrixMultiply(MatrixRotateZ(-0.5f * PI), MatrixTranslate(0.0f, b.max.x + 0.01f, 0.0f))
                      : MatrixMultiply(MatrixRotateZ(0.5f * PI), MatrixTranslate(0.0f, -b.min.x + 0.01f, 0.0f));
    m = MatrixMultiply(MatrixMultiply(m, MatrixRotateY(yaw)), MatrixTranslate(pos.x, pos.y, pos.z));
    return props_draw_item_matrix(p, it, m);
}

void props_draw(Props *p) {
    for (int i = 0; i < p->count; i++) {
        const InvItem *it = p->items[i].item;
        if (props_is_fire(it, NULL) && !props_has_model(p, it)) continue; // los dibuja hearth.c
        if (!p->items[i].flying && draw_lying(p, it, p->items[i].pos, p->items[i].yaw)) continue;
        props_draw_item(p, it, p->items[i].pos, p->items[i].yaw, 1.0f);
    }
}
