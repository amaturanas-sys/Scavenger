#include "game/cave_scene.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "game/cave_look.h"
#include "raymath.h"
#include "rlgl.h"
#include "sim/clock.h"
#include "sim/world.h"
#include "world/fastnoise.h"
#include "world/hearth.h"
#include "world/shapes.h"
#include "world/voxcave.h"

#define LIGHTS_MAX 64
#define CHUNKS_MAX 320        // el vestibulo, las salas y los trozos de los pasillos, cada uno en pared, boveda y suelo
#define SEG_LEN 1.1f          // m: lo que avanza cada tramo de un pasillo (la luz se calcula en cada esquina)
#define CHUNK_STATIONS 24     // tramos de pasillo por trozo
#define WALL_HALF 1.3f        // m: las paredes de un pasillo, a cada lado del eje (se camina hasta CAVE_CORRIDOR_HALF)
#define FLOOR_RINGS 8         // el suelo de una sala, del centro a la pared (fino: la luz va por vertice)
#define WALL_ROWS 5           // la pared de una sala: el pie, media altura, el techo de los pasillos, otra vez y la boveda
#define BUILD_VERTS 4096
#define BUILD_INDS 16384

typedef struct {
    Vector3 at;
    float radius, power, r, g, b;
} CaveLight;

static CaveLight g_lights[LIGHTS_MAX];
static int g_nlights;
static Vector3 g_eye; // de donde se mide la bruma (el jugador)
static Vector3 g_cam; // la camara de este cuadro (los reflejos del lago, C6), de la vista de cs_draw
static bool g_room_fire[CAVE_ROOMS_MAX]; // las salas con algo encendido adentro (C12: la luz entre las tablas de la puerta)
// Lo que asusta a los murcielagos (D2): la antorcha del jugador encendida y lo rapido que va (correr hace ruido).
static bool g_torch, g_eye_seen;
static float g_eye_speed; // m/s
static Vector3 g_prev_eye;
static uint64_t g_done;   // lo hecho en la cueva (cs_gather_lights): las antorchas que encendio el jugador echan humo
static int g_bat_state;   // 0: colgados; 1: volando
static float g_bat_t;     // s desde que cambiaron
static bool g_bat_fly;    // D11: revolotean (se los oye) ...
static Vector3 g_bat_at;  // ... desde aqui

// La roca va en facetas, como en las referencias (low poly): cada triangulo tiene sus tres vertices (la malla no
// comparte) y su tono, segun hacia donde mira. La luz se calcula en los vertices compartidos (spos, base) y cada
// cuadro se reparte a los del triangulo (src) por su tono: la luz no cuesta mas que antes.
typedef struct {
    Mesh mesh;            // los vertices de cada triangulo y su textura; en mesh.colors, los de este cuadro
    float *spos;          // los vertices compartidos (x, y, z), donde se calcula la luz
    Color *base;          // el color de cada uno, sin luz
    unsigned short *src;  // de cada vertice de la malla, su compartido
    unsigned char *tone;  // el tono de cada triangulo (128: 1)
    int nshared;
    Vector3 center;
    float radius;
    uint8_t surface;      // ClSurface: su textura
} Chunk;

static Color g_lit[BUILD_VERTS]; // la luz de los vertices compartidos de un trozo, en este cuadro

static Chunk g_chunks[CHUNKS_MAX];
static int g_nchunks;
static int g_loaded = -1;
static CaveDecor g_decor[CAVE_DECOR_MAX];
static int g_ndecor;
static Material g_mat;
static bool g_mat_ok;
static CsStats g_stats;

static float hash01(int a, int b) {
    uint32_t h = (uint32_t)a * 0x9E3779B1u ^ (uint32_t)b * 0x85EBCA77u;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12;
    return (float)(h & 0xFFFFu) / 65535.0f;
}

// La roca, el musgo y lo mojado, con FastNoise Lite (src/world/fastnoise.h), en el lugar de cada vertice de la cueva (en
// 3D): la pared de una sala da la vuelta y empalma sola, una pared y su boveda siguen la misma roca, y un bulto o una
// mancha cruzan las filas y las columnas en vez de cambiar en cada una. Cada cueva, con los suyos (cs_load).
static FnPatches g_rock, g_moss, g_wet;

static void cave_noise(int cave) {
    g_rock = fn_patches(cave * 7919 + 11, 0.2f, 3, 0.7f, 0.25f);  // bultos de unos 2,5 m, con su detalle
    g_moss = fn_patches(cave * 7919 + 23, 0.16f, 3, 1.5f, 0.12f); // lenguas de musgo que suben por la pared
    g_wet = fn_patches(cave * 7919 + 37, 0.08f, 2, 3.0f, 0.06f);  // charcos y musgo en el suelo, de unos 6 m
}

static float clamp1(float x) { return x < -1.0f ? -1.0f : x > 1.0f ? 1.0f : x; }

static Color mixc(Color a, Color b, float t) {
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return (Color){ (unsigned char)((float)a.r + ((float)b.r - (float)a.r) * t), (unsigned char)((float)a.g + ((float)b.g - (float)a.g) * t),
                    (unsigned char)((float)a.b + ((float)b.b - (float)a.b) * t), a.a };
}

// Un punto de la pared de una sala en el angulo a: off metros hacia adentro desde la roca y h sobre su suelo.
static Vector3 wall_point(const Cave *c, int room, float a, float off, float h) {
    const CaveRoom *r = &c->rooms[room];
    float d = cave_wall_radius(c, room, a) - off;
    return (Vector3){ r->x + sinf(a) * d, r->floor_y + h, r->z + cosf(a) * d };
}

// El color de la luz que baja por un agujero de la boveda, segun la cueva (las referencias: fria sobre el lago de las
// fieras, verde entre el musgo de las abandonadas, de sol en las demas).
static void shaft_tint(int kind, float *r, float *g, float *b) {
    if (kind == CAVE_ANIMAL) *r = 0.72f, *g = 0.9f, *b = 1.0f;
    else if (kind == CAVE_ABANDONED) *r = 0.8f, *g = 1.0f, *b = 0.8f;
    else *r = 1.0f, *g = 0.95f, *b = 0.84f;
}

// Una llama (antorcha, fogon, brasero, lampara): en las cuevas frias, mas blanca (ClLook.warm), para que la roca siga
// de su color y no se vuelva parda.
static void add_fire(Vector3 at, float radius, float power, float r, float g, float b) {
    if (g_nlights >= LIGHTS_MAX) return;
    float w = cl_look()->warm;
    g_lights[g_nlights++] = (CaveLight){ at, radius, power, 1.0f - (1.0f - r) * w, 1.0f - (1.0f - g) * w, 1.0f - (1.0f - b) * w };
}

// ---------------------------------------------------------------- la luz
// La altura de la lampara colgada de una «estalactita» del imperio (en las salas labradas, en vez de la piedra cuelga
// una lampara de bronce: src/game/cave_props.c la dibuja).
float cs_lamp_height(const Cave *c, int obj) {
    const CaveObject *o = &c->objects[obj];
    return c->rooms[o->room].floor_y + (o->room == 0 ? 6.5f : 4.6f) + 0.4f * o->size;
}

void cs_gather_lights(const Cave *c, uint64_t done, Vector3 player, float player_yaw, bool torch_lit, float world_time, float time) {
    g_nlights = 0;
    g_eye = player;
    float fdt = GetFrameTime(), step = g_eye_seen ? Vector3Distance(player, g_prev_eye) : 0.0f;
    g_eye_speed = fdt > 1e-4f && step < 2.0f ? step / fdt : 0.0f; // un salto (al entrar, al cargar) no es correr
    g_prev_eye = player, g_eye_seen = true, g_torch = torch_lit, g_done = done;
    memset(g_room_fire, 0, sizeof(g_room_fire));
    for (int i = 0; i < c->object_count; i++)
        if (cs_object_lit(c, done, i) && c->objects[i].room < CAVE_ROOMS_MAX) g_room_fire[c->objects[i].room] = true;
    for (int i = 0; i < g_ndecor; i++) {
        int k = g_decor[i].kind;
        if ((k == CDEC_WALL_TORCH || k == CDEC_BRAZIER || k == CDEC_LAMP) && g_decor[i].room < CAVE_ROOMS_MAX) g_room_fire[g_decor[i].room] = true;
    }
    // La boca: de dia entra la luz de afuera; de noche, apenas la de la luna.
    float day = clock_light(world_time);
    g_lights[g_nlights++] = (CaveLight){ { 0.0f, 1.4f, 0.4f }, 6.0f + 10.0f * day, 0.12f + 0.88f * day, 0.82f, 0.9f, 1.0f };
    // Los ojos se acostumbran: alrededor del jugador siempre se ve algo.
    g_lights[g_nlights++] = (CaveLight){ { player.x, player.y + 1.3f, player.z }, 3.4f, 0.3f, 0.72f, 0.74f, 0.86f };
    if (torch_lit) { // en la mano izquierda (ga_draw_held: (0,5; 0,7 + su alto; 0,3), girado con yaw)
        float s = sinf(player_yaw), co = cosf(player_yaw), fl = 1.0f + 0.07f * sinf(time * 13.0f) * sinf(time * 7.3f);
        Vector3 hand = { player.x + 0.5f * co + 0.3f * s, player.y + 1.55f, player.z - 0.5f * s + 0.3f * co };
        add_fire(hand, 10.0f * fl, 1.3f, 1.0f, 0.72f, 0.42f);
    }
    bool carved = cave_room_sides(c, 0) > 0;
    for (int i = 0; i < c->object_count && g_nlights < LIGHTS_MAX; i++) {
        const CaveObject *o = &c->objects[i];
        float fl = 1.0f + 0.1f * sinf(time * 11.0f + (float)i * 1.7f) * sinf(time * 6.1f + (float)i), x, y, z, yaw;
        if (carved && o->kind == COBJ_STALACTITE) { // las lamparas colgadas del imperio
            add_fire((Vector3){ o->x, cs_lamp_height(c, i) - 0.1f, o->z }, 6.0f * fl, 0.9f, 1.0f, 0.7f, 0.4f);
            continue;
        }
        if (!cs_object_lit(c, done, i)) continue;
        cave_object_at(c, i, &x, &y, &z, &yaw);
        if (o->kind == COBJ_TORCH) // la llama: un poco hacia adentro y arriba del soporte
            add_fire((Vector3){ x + sinf(yaw) * 0.22f, y + 0.32f, z + cosf(yaw) * 0.22f }, 8.0f * fl, 1.15f, 1.0f, 0.66f, 0.36f);
        else add_fire((Vector3){ x, y + 0.6f, z }, 12.0f * fl, 1.35f, 1.0f, 0.62f, 0.32f);
    }
    // Lo que alumbra del decorado: braseros, lamparas y la luz del agujero de la boveda.
    for (int i = 0; i < g_ndecor && g_nlights < LIGHTS_MAX; i++) {
        const CaveDecor *d = &g_decor[i];
        float fl = 1.0f + 0.09f * sinf(time * 9.0f + (float)i * 2.3f) * sinf(time * 5.3f + (float)i);
        if (d->kind == CDEC_BRAZIER)
            add_fire((Vector3){ d->x, d->y + d->size + 0.35f, d->z }, 7.5f * fl, 1.1f, 1.0f, 0.6f, 0.3f); // alumbra cerca: entre uno y otro, la piedra gris
        else if (d->kind == CDEC_LAMP)
            add_fire((Vector3){ d->x, d->y + 0.45f, d->z }, 4.6f * fl, 0.95f, 1.0f, 0.7f, 0.38f);
        else if (d->kind == CDEC_MOSS && c->kind == CAVE_ANIMAL) // los hongos que brillan
            g_lights[g_nlights++] = (CaveLight){ { d->x, d->y + 0.5f, d->z }, 3.8f, 0.55f, 0.3f, 0.9f, 0.8f };
        else if (d->kind == CDEC_WALL_TORCH)
            add_fire(wall_point(c, d->room, d->yaw, 0.5f, 2.25f), 10.0f * fl, 1.5f, 1.0f, 0.62f, 0.3f); // las de los forajidos: la pared alrededor, encendida
        else if (d->kind == CDEC_SHAFT) { // de dia, la luz de afuera (del color de la cueva); de noche, la luna
            float tr, tg, tb;
            shaft_tint(c->kind, &tr, &tg, &tb);
            g_lights[g_nlights++] = (CaveLight){ { d->x, d->y + 4.0f, d->z }, 6.0f + 2.0f * d->size, 0.2f + 1.1f * day, 0.55f + (tr - 0.55f) * day,
                                                 0.65f + (tg - 0.65f) * day, 0.95f + (tb - 0.95f) * day };
        }
    }
}

bool cs_object_lit(const Cave *c, uint64_t done, int obj) {
    const CaveObject *o = &c->objects[obj];
    return (o->kind == COBJ_TORCH || o->kind == COBJ_FIRE) && (o->lit || ((done >> obj) & 1u));
}

// Cada vertice suma la luz de las llamas cercanas (y la de la boca) sobre la de fondo de su tipo, con su caida; a lo
// lejos, la bruma. idx: las luces que alcanzan (NULL: todas).
static Color shade_list(Color base, float x, float y, float z, const int *idx, int n) {
    const ClLook *lk = cl_look();
    float r = lk->ambient[0], g = lk->ambient[1], b = lk->ambient[2];
    for (int k = 0; k < n; k++) {
        const CaveLight *l = &g_lights[idx ? idx[k] : k];
        float dx = x - l->at.x, dy = y - l->at.y, dz = z - l->at.z, d2 = dx * dx + dy * dy + dz * dz;
        if (d2 >= l->radius * l->radius) continue;
        float f = 1.0f - sqrtf(d2) / l->radius;
        f = f * f * l->power;
        r += f * l->r, g += f * l->g, b += f * l->b;
    }
    Color lit = { (unsigned char)fminf(255.0f, (float)base.r * fminf(r, 1.5f)), (unsigned char)fminf(255.0f, (float)base.g * fminf(g, 1.5f)),
                  (unsigned char)fminf(255.0f, (float)base.b * fminf(b, 1.5f)), base.a };
    float ex = x - g_eye.x, ey = y - g_eye.y, ez = z - g_eye.z, d = sqrtf(ex * ex + ey * ey + ez * ez);
    float fog = (d - lk->fog_near) / fmaxf(lk->fog_far - lk->fog_near, 1.0f);
    return fog > 0.0f ? mixc(lit, lk->fog, fminf(fog, 1.0f) * lk->fog_max) : lit;
}

Color cs_shade(Color base, Vector3 p) { return shade_list(base, p.x, p.y, p.z, NULL, g_nlights); }
Color cs_fog(void) { return cl_look()->fog; }

// ---------------------------------------------------------------- armar la roca
// Tres armados a la vez (pared, boveda y suelo): cada uno termina en su trozo, con su textura.
typedef struct {
    Vector3 pos[BUILD_VERTS];
    Vector2 uv[BUILD_VERTS];
    Color col[BUILD_VERTS];
    unsigned short ind[BUILD_INDS];
    int nv, ni;
    bool full;
} Builder;

static Builder g_b[CL_SURFACES];

static int bv(Builder *b, Vector3 p, Vector2 uv, Color c) {
    if (b->nv >= BUILD_VERTS) return b->full = true, -1;
    b->pos[b->nv] = p, b->uv[b->nv] = uv, b->col[b->nv] = c;
    return b->nv++;
}

static void bquad(Builder *b, int v0, int v1, int v2, int v3) {
    if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0 || b->ni + 6 > BUILD_INDS) return;
    unsigned short *o = &b->ind[b->ni];
    o[0] = (unsigned short)v0, o[1] = (unsigned short)v1, o[2] = (unsigned short)v2, o[3] = (unsigned short)v0, o[4] = (unsigned short)v2,
    o[5] = (unsigned short)v3;
    b->ni += 6;
}

static void btri(Builder *b, int v0, int v1, int v2) {
    if (v0 < 0 || v1 < 0 || v2 < 0 || b->ni + 3 > BUILD_INDS) return;
    b->ind[b->ni++] = (unsigned short)v0, b->ind[b->ni++] = (unsigned short)v1, b->ind[b->ni++] = (unsigned short)v2;
}

static void b_begin(void) {
    for (int s = 0; s < CL_SURFACES; s++) g_b[s].nv = 0, g_b[s].ni = 0, g_b[s].full = false;
}

// El tono de una faceta: mas clara la que mira hacia la luz de las referencias (arriba y de frente), con un poco de azar
// para que dos vecinas no sean iguales. strength: lo marcadas (las labradas, poco).
static unsigned char facet_tone(Vector3 a, Vector3 b, Vector3 c, int seed, float strength) {
    Vector3 n = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
    float l = Vector3Length(n);
    float lit = l > 1e-6f ? fabsf(Vector3DotProduct(Vector3Scale(n, 1.0f / l), (Vector3){ 0.36f, 0.82f, 0.44f })) : 1.0f;
    float k = 1.0f - strength * 0.45f + strength * 0.5f * lit + strength * 0.16f * (hash01(seed, 7) - 0.5f);
    k = k < 0.4f ? 0.4f : k > 1.3f ? 1.3f : k;
    return (unsigned char)(k * 128.0f + 0.5f);
}

// Lo armado pasa a un trozo: su malla en facetas (en la GPU, con los colores que cambian cada cuadro) y su esfera.
static bool b_finish_one(int surface) {
    Builder *b = &g_b[surface];
    if (b->full) return false;
    if (b->nv < 3 || b->ni < 3) return true;
    if (g_nchunks >= CHUNKS_MAX) return false;
    Chunk *ch = &g_chunks[g_nchunks];
    memset(ch, 0, sizeof(*ch));
    Mesh *m = &ch->mesh;
    int nt = b->ni / 3, nv = nt * 3;
    m->vertexCount = nv, m->triangleCount = nt;
    m->vertices = MemAlloc((unsigned int)nv * 3 * sizeof(float));
    m->texcoords = MemAlloc((unsigned int)nv * 2 * sizeof(float));
    m->colors = MemAlloc((unsigned int)nv * 4);
    ch->spos = MemAlloc((unsigned int)b->nv * 3 * sizeof(float));
    ch->base = MemAlloc((unsigned int)b->nv * sizeof(Color));
    ch->src = MemAlloc((unsigned int)nv * sizeof(unsigned short));
    ch->tone = MemAlloc((unsigned int)nt);
    if (!m->vertices || !m->texcoords || !m->colors || !ch->spos || !ch->base || !ch->src || !ch->tone) {
        MemFree(m->vertices), MemFree(m->texcoords), MemFree(m->colors), MemFree(ch->spos), MemFree(ch->base), MemFree(ch->src), MemFree(ch->tone);
        return false;
    }
    Vector3 lo = b->pos[0], hi = b->pos[0];
    for (int i = 0; i < b->nv; i++) {
        ch->spos[i * 3] = b->pos[i].x, ch->spos[i * 3 + 1] = b->pos[i].y, ch->spos[i * 3 + 2] = b->pos[i].z;
        ch->base[i] = b->col[i];
        lo = Vector3Min(lo, b->pos[i]), hi = Vector3Max(hi, b->pos[i]);
    }
    ch->nshared = b->nv;
    float strength = cl_look()->facet * (surface == CL_FLOOR ? 0.35f : 1.0f);
    for (int t = 0; t < nt; t++) {
        for (int k = 0; k < 3; k++) {
            int sv = b->ind[t * 3 + k], v = t * 3 + k;
            m->vertices[v * 3] = b->pos[sv].x, m->vertices[v * 3 + 1] = b->pos[sv].y, m->vertices[v * 3 + 2] = b->pos[sv].z;
            m->texcoords[v * 2] = b->uv[sv].x, m->texcoords[v * 2 + 1] = b->uv[sv].y;
            ch->src[v] = (unsigned short)sv;
            memcpy(&m->colors[v * 4], &b->col[sv], 4);
        }
        ch->tone[t] = facet_tone(b->pos[b->ind[t * 3]], b->pos[b->ind[t * 3 + 1]], b->pos[b->ind[t * 3 + 2]], g_nchunks * 4099 + t, strength);
    }
    ch->center = Vector3Scale(Vector3Add(lo, hi), 0.5f);
    ch->radius = Vector3Distance(lo, hi) * 0.5f;
    ch->surface = (uint8_t)surface;
    UploadMesh(m, true);
    g_nchunks++;
    g_stats.vertices += nv, g_stats.triangles += nt;
    return true;
}

static bool b_finish(void) {
    bool ok = true;
    for (int s = 0; s < CL_SURFACES; s++) ok = b_finish_one(s) && ok;
    return ok;
}

static Color grain(Color base, int a, int b) {
    float k = 0.88f + 0.24f * hash01(a, b);
    return (Color){ (unsigned char)fminf(255.0f, (float)base.r * k), (unsigned char)fminf(255.0f, (float)base.g * k),
                    (unsigned char)fminf(255.0f, (float)base.b * k), 255 };
}

// La pared a la altura h, en (x, z): abajo, el musgo, lo mojado o la mugre (hasta moss_h; en las naturales, en lenguas
// que suben mas en unos tramos que en otros: g_moss; en las labradas, el zocalo parejo).
static Color wall_tone(const ClLook *lk, int seed, int k, int row, float h, float x, float z) {
    Color c = grain(lk->wall, seed * 1000 + row, k);
    float top = lk->moss_h, patchy = 1.0f;
    if (lk->jag > 0.0f) {
        float m = 0.5f + 0.7f * fn_patches3(&g_moss, x, 0.5f * h, z); // de 0 a 1, casi siempre
        m = m < 0.0f ? 0.0f : m > 1.0f ? 1.0f : m;
        top *= 0.45f + 0.9f * m, patchy = 0.3f + 0.7f * m;
    }
    if (top > 0.0f && h < top) c = mixc(c, lk->moss, (1.0f - fmaxf(h, 0.0f) / top) * patchy * 0.85f);
    return c;
}

// La boveda: t de la pared (0) a la clave (1); el hollin de las antorchas se junta arriba.
static Color vault_tone(const ClLook *lk, int seed, int k, int j, float t) {
    Color c = grain(lk->vault, seed * 1000 + 300 + j, k);
    if (lk->soot > 0.0f) c = mixc(c, (Color){ 22, 18, 14, 255 }, lk->soot * powf(t, 1.4f) * (0.7f + 0.3f * hash01(seed + k, j)));
    return c;
}

static Color floor_tone(const ClLook *lk, int seed, int ring, int k, float x, float z) {
    Color c = grain(lk->floor, seed * 1000 + 500 + ring, k);
    float edge = 1.0f - 0.07f * (float)ring / (float)FLOOR_RINGS;
    c = (Color){ (unsigned char)((float)c.r * edge), (unsigned char)((float)c.g * edge), (unsigned char)((float)c.b * edge), 255 };
    if (lk->jag > 0.7f) { // en las naturales, manchas mojadas o de musgo (g_wet: charcos torcidos, no un enrejado de senos)
        float n = 0.5f + 0.7f * fn_patches2(&g_wet, x, z);
        c = mixc(c, lk->moss, (n > 0.62f ? (n - 0.62f) * 1.6f : 0.0f));
    }
    return c;
}

// Lo desparejo de la roca en (x, y, z): de -1 a 1. Los bultos de g_rock (que cruzan filas y columnas) y un poco de azar
// por vertice (s, k), para que la faceta siga siendo de roca y no de arcilla. Antes, senos por columna y mas azar: una
// ondulacion pareja con pinchos.
static float rock_noise(float x, float y, float z, int s, int k) {
    return clamp1(1.3f * fn_patches3(&g_rock, x, y, z) + 0.2f * (hash01(s * 131, k) * 2.0f - 1.0f));
}

// La roca de la pared de una sala en su columna kk, con el pie en (x, y0, z) y las filas a wh sobre el: lo que sale cada
// fila (+) o entra (-), en m, antes de multiplicarlo por jag. Abajo solo hacia afuera (lo que cuelga de la pared queda
// sobre ella), arriba hacia los dos lados. La usan build_room y room_wall_at (el escondite): la misma pared.
static void column_out(int seed, int kk, float x, float y0, float z, const float *wh, float out[WALL_ROWS]) {
    for (int i = 0; i < WALL_ROWS; i++) out[i] = rock_noise(x, y0 + wh[i], z, seed * 8 + i, kk);
    out[0] = 0.0f, out[1] = 0.22f * (0.5f + 0.5f * out[1]), out[2] *= 0.08f, out[3] *= 0.35f, out[4] = -0.3f * (0.5f + 0.5f * out[4]);
}

// La pared de un pasillo en su tramo i, del lado sd, con el pie a WALL_HALF del eje en (wx, y, wz): lo lejos que esta del
// eje (w) y lo que se abre a media altura (in_mid, negativo: hacia afuera). La usan build_corridor y corridor_wall_at (las
// trampas): la misma pared.
static void corridor_side(int k, int sd, int i, float wx, float y, float wz, float jag, float *w, float *in_mid) {
    *w = WALL_HALF + jag * 0.14f * rock_noise(wx, y + 3.0f, wz, k * 7 + sd, i);
    *in_mid = -0.18f * jag * (0.5f + 0.5f * rock_noise(wx, y + CAVE_CORRIDOR_HEIGHT * 0.5f, wz, k * 7 + sd + 3, i));
}

// Las columnas de la pared de una sala: una cada 1,1 m (la roca, en menos de 20000 triangulos). Donde hay una puerta, la
// pared se abre de columna a columna (los arcos de las escaleras tapan lo que sobra, draw_arch).
static int wall_columns(float radius) {
    int segs = (int)(2.0f * PI * radius / 1.1f);
    return segs < 40 ? 40 : segs > 96 ? 96 : segs;
}

// Una sala (o el vestibulo: CAVE_VESTIBULE, con la boca abierta hacia -z): la pared (WALL_ROWS filas: el perfil hasta
// donde nace la boveda, con filas de mas para que la roca natural no sea un tabique), la boveda del perfil
// (cave_room_profile) y el suelo, cada uno en su trozo con su textura. En las naturales, la roca entra y sale (jag): abajo
// solo hacia afuera (lo que cuelga de la pared queda sobre ella), arriba tambien hacia adentro. Donde del otro lado de la
// pared hay un pasillo, la pared se abre hasta su techo.
static bool build_room(const Cave *c, int room) {
    const ClLook *lk = cl_look();
    bool vest = room == CAVE_VESTIBULE;
    float cx = vest ? 0.0f : c->rooms[room].x, cz = vest ? CAVE_VEST_Z : c->rooms[room].z, fy = vest ? 0.0f : c->rooms[room].floor_y;
    float radius = vest ? CAVE_VEST_R : c->rooms[room].radius, jag = lk->jag;
    int segs = wall_columns(radius);
    static const float FLOOR_F[FLOOR_RINGS] = { 0.0f, 0.14f, 0.28f, 0.42f, 0.56f, 0.7f, 0.85f, 1.0f };
    float step = 2.0f * PI / (float)segs, pf[CAVE_PROFILE_PTS], ph[CAVE_PROFILE_PTS], pv[CAVE_PROFILE_PTS];
    int seed = vest ? 999 : room;
    for (int j = 0; j < CAVE_PROFILE_PTS; j++) cave_room_profile(c, room, j, &pf[j], &ph[j]);
    float mean_r = radius + 0.3f + 0.05f * radius;
    pv[0] = ph[0], pv[1] = ph[1], pv[2] = ph[2]; // de la textura de la boveda: lo andado por el perfil desde el suelo
    for (int j = 3; j < CAVE_PROFILE_PTS; j++) pv[j] = pv[j - 1] + hypotf((pf[j - 1] - pf[j]) * mean_r, ph[j] - ph[j - 1]);
    const float wh[WALL_ROWS] = { ph[0], (ph[0] + ph[1]) * 0.5f, ph[1], (ph[1] + ph[2]) * 0.5f, ph[2] };
    // Las vueltas de la textura alrededor de la sala: enteras, sin costura.
    float rep_w = fmaxf(1.0f, roundf(2.0f * PI * mean_r / lk->tile[CL_WALL])), rep_v = fmaxf(1.0f, roundf(2.0f * PI * mean_r / lk->tile[CL_VAULT]));
    b_begin();
    Builder *bw = &g_b[CL_WALL], *bvt = &g_b[CL_VAULT], *bf = &g_b[CL_FLOOR];
    for (int k = 0; k <= segs; k++) {
        int kk = k % segs;
        float a = (float)kk * step, wr = cave_wall_radius(c, room, a), s = sinf(a), co = cosf(a), u = (float)k / (float)segs;
        // La pared: el pie justo en la pared (ahi termina el suelo), abajo solo hacia afuera, arriba hacia los dos lados. La
        // roca, la del lugar (rock_noise): la columna k = segs cae donde la 0 y empalma.
        float out[WALL_ROWS];
        column_out(seed, kk, cx + s * wr, fy, cz + co * wr, wh, out);
        for (int i = 0; i < WALL_ROWS; i++) {
            float rr = wr + out[i] * jag;
            bv(bw, (Vector3){ cx + s * rr, fy + wh[i], cz + co * rr }, (Vector2){ u * rep_w, -wh[i] / lk->tile[CL_WALL] },
               wall_tone(lk, seed, kk, i, wh[i], cx + s * rr, cz + co * rr));
        }
        // La boveda: desde la misma fila de arriba de la pared hasta la clave, con bultos en las naturales (hacia adentro y
        // hacia arriba: dos lugares del mismo ruido).
        for (int j = 2; j < CAVE_PROFILE_PTS; j++) {
            float r0 = wr * pf[j], qx = cx + s * r0, qy = fy + ph[j], qz = cz + co * r0;
            float rr = j == 2 ? wr + out[WALL_ROWS - 1] * jag : r0 * (1.0f - 0.07f * jag * (0.5f + 0.5f * rock_noise(qx, qy, qz, seed * 8 + 5, kk * 40 + j)));
            float hh = ph[j] + (j > 2 && j < CAVE_PROFILE_PTS - 1 ? 0.35f * jag * rock_noise(qx + 41.0f, qy, qz - 17.0f, seed * 8 + 6, kk * 40 + j) : 0.0f);
            bv(bvt, (Vector3){ cx + s * rr, fy + hh, cz + co * rr }, (Vector2){ u * rep_v, -pv[j] / lk->tile[CL_VAULT] },
               vault_tone(lk, seed, kk, j, (float)(j - 2) / (float)(CAVE_PROFILE_PTS - 3)));
        }
    }
    // El suelo: anillos del centro a la pared, cada uno con los tramos que le tocan por su largo (cerca del centro, pocos),
    // cosidos entre si: triangulos parejos, sin astillas que rayen la luz (va por vertice).
    int ring0[FLOOR_RINGS], ringn[FLOOR_RINGS];
    for (int j = 0; j < FLOOR_RINGS; j++) {
        int n = j == 0 ? 1 : j == FLOOR_RINGS - 1 ? segs : (int)((float)segs * FLOOR_F[j] + 0.5f);
        if (j > 0 && n < 8) n = 8;
        ring0[j] = bf->nv, ringn[j] = n;
        for (int k = 0; k <= (j == 0 ? 0 : n); k++) { // el ultimo repite el primero (la costura)
            float a = (float)(k % (n > 0 ? n : 1)) * 2.0f * PI / (float)n, wr = cave_wall_radius(c, room, a);
            float x = cx + sinf(a) * wr * FLOOR_F[j], z = cz + cosf(a) * wr * FLOOR_F[j];
            bv(bf, (Vector3){ x, fy, z }, (Vector2){ x / lk->tile[CL_FLOOR], z / lk->tile[CL_FLOOR] }, floor_tone(lk, seed, j, k % (n > 0 ? n : 1), x, z));
        }
    }
    for (int j = 1; j < FLOOR_RINGS; j++) {
        int i = 0, k = 0, na = j == 1 ? 1 : ringn[j - 1], nb = ringn[j];
        while (i < na || k < nb) { // se avanza por el anillo que llega antes a su proximo angulo
            int a0 = ring0[j - 1] + (j == 1 ? 0 : i), b0 = ring0[j] + k;
            bool step_a = k >= nb || (j > 1 && i < na && (float)(i + 1) / (float)na < (float)(k + 1) / (float)nb);
            if (step_a) {
                btri(bf, a0, a0 + 1, b0);
                i++;
            } else {
                btri(bf, a0, b0 + 1, b0);
                k++;
                if (j == 1 && k >= nb) i = na;
            }
        }
    }
    for (int k = 0; k < segs; k++) {
        float am = ((float)k + 0.5f) * step;
        bool door = cave_door_at(c, room, am) || (vest && cz + cosf(am) * radius < 0.6f); // el vestibulo: la boca, la luz de afuera
        for (int i = 0; i < WALL_ROWS - 1; i++) {
            if (door && i < 2) continue; // hasta el techo del pasillo
            bquad(bw, k * WALL_ROWS + i, (k + 1) * WALL_ROWS + i, (k + 1) * WALL_ROWS + i + 1, k * WALL_ROWS + i + 1);
        }
        for (int j = 0; j < CAVE_PROFILE_PTS - 3; j++) {
            int n = CAVE_PROFILE_PTS - 2;
            bquad(bvt, k * n + j, (k + 1) * n + j, (k + 1) * n + j + 1, k * n + j + 1);
        }
    }
    return b_finish();
}

// Si (x, z) esta adentro de la pared de alguna sala o del vestibulo (alli manda su boveda, no el techo del pasillo).
static bool under_room(const Cave *c, float x, float z) {
    for (int r = -1; r < c->room_count; r++) {
        bool vest = r < 0;
        float cx = vest ? 0.0f : c->rooms[r].x, cz = vest ? CAVE_VEST_Z : c->rooms[r].z, d = sqrtf((x - cx) * (x - cx) + (z - cz) * (z - cz));
        if (d < cave_wall_radius(c, vest ? CAVE_VESTIBULE : r, atan2f(x - cx, z - cz)) - 0.1f) return true;
    }
    return false;
}

// Un pasillo, a lo largo de su eje (cave_corridor_at), en trozos de CHUNK_STATIONS tramos: el suelo (un poco sobre el de
// las salas, que no titile donde se juntan), las dos paredes y el techo, con su clave en el medio (en las labradas, una
// boveda de cañon; en las naturales, despareja). Una pared con algo del otro lado (otro pasillo junto a una sala, una
// sala) no se dibuja: se abre; adentro de una sala, el techo es su boveda.
// Los escalones tallados de un pasillo del imperio (C13), del largo a0 al a1 de su eje: cada huella a la altura de su
// escalon (cave_step_height: la rampa por la que se camina la cruza por su medio) y la contrahuella, mas oscura, donde
// cambia; de pared a pared.
static void build_steps(const Cave *c, int k, float a0, float a1, int steps, const ClLook *lk) {
    Builder *bf = &g_b[CL_FLOOR];
    float len = c->corridors[k].length, run = len / (float)steps, tf = lk->tile[CL_FLOOR];
    float p = a0;
    for (int guard = 0; p < a1 - 1e-4f && guard < 4096; guard++) {
        int j = (int)floorf(p / run + 0.5f) + 1; // la proxima contrahuella, en (j - 1/2) * run
        float q = ((float)j - 0.5f) * run;
        if (q <= p + 1e-4f) q += run, j++; // p justo en una contrahuella (el redondeo): la que sigue
        bool riser = q <= a1;
        if (!riser) q = a1;
        float y = cave_step_height(c, k, (p + q) * 0.5f), x[2], z[2], nx[2], nz[2];
        for (int e = 0; e < 2; e++) {
            float dx, dz, yy;
            cave_corridor_at(c, k, (e ? q : p) / len, &x[e], &z[e], &yy, &dx, &dz);
            nx[e] = -dz, nz[e] = dx;
        }
        int v[4];
        for (int e = 0; e < 4; e++) { // la huella
            int at = e == 1 || e == 2, sd = e >= 2;
            float sg = sd ? -1.0f : 1.0f, px = x[at] + nx[at] * sg * WALL_HALF, pz = z[at] + nz[at] * sg * WALL_HALF;
            v[e] = bv(bf, (Vector3){ px, y + 0.015f, pz }, (Vector2){ (at ? q : p) / tf, sg * WALL_HALF / tf }, floor_tone(lk, k * 7 + 5, sd * 3, j, px, pz));
        }
        bquad(bf, v[0], v[1], v[2], v[3]);
        if (riser && q < len - 1e-4f) { // la contrahuella, hasta el escalon que sigue
            float y2 = cave_step_height(c, k, q + run * 0.5f);
            for (int e = 0; e < 4; e++) {
                int sd = e == 1 || e == 2, top = e >= 2;
                float sg = sd ? -1.0f : 1.0f, py = (top ? y2 : y) + 0.015f, px = x[1] + nx[1] * sg * WALL_HALF, pz = z[1] + nz[1] * sg * WALL_HALF;
                v[e] = bv(bf, (Vector3){ px, py, pz }, (Vector2){ sg * WALL_HALF / tf, -py / tf }, ColorBrightness(floor_tone(lk, k * 7 + 5, 2, j, px, pz), -0.3f));
            }
            bquad(bf, v[0], v[1], v[2], v[3]);
        }
        p = q;
    }
}

static bool build_corridor(const Cave *c, int k) {
    const ClLook *lk = cl_look();
    const CaveCorridor *cr = &c->corridors[k];
    float jag = lk->jag, tw = lk->tile[CL_WALL], tv = lk->tile[CL_VAULT], tf = lk->tile[CL_FLOOR];
    int steps = cave_corridor_steps(c, k, NULL); // C13: en vez de la rampa, escalones
    int n = (int)ceilf(cr->length / SEG_LEN);
    if (n < 2) n = 2;
    for (int i0 = 0; i0 < n; i0 += CHUNK_STATIONS) {
        int i1 = i0 + CHUNK_STATIONS < n ? i0 + CHUNK_STATIONS : n;
        b_begin();
        Builder *bw = &g_b[CL_WALL], *bvt = &g_b[CL_VAULT], *bf = &g_b[CL_FLOOR];
        for (int i = i0; i <= i1; i++) {
            float t = (float)i / (float)n, x, z, y, dx, dz, along = t * cr->length;
            cave_corridor_at(c, k, t, &x, &z, &y, &dx, &dz);
            float nx = -dz, nz = dx, top[2] = { 0.0f, 0.0f };
            for (int side = 0; side < 2; side++) {
                // La roca, la del lugar (rock_noise): un tramo que cae en dos trozos sale igual en los dos.
                float sg = side ? -1.0f : 1.0f, w, in_mid;
                corridor_side(k, side, i, x + nx * sg * WALL_HALF, y, z + nz * sg * WALL_HALF, jag, &w, &in_mid);
                for (int h = 0; h < 3; h++) {
                    float lift = (float)h * CAVE_CORRIDOR_HEIGHT * 0.5f;
                    // natural: a media altura, la roca se abre un poco; arriba, la boveda se cierra
                    float in = h == 2 ? 0.25f * jag : h == 1 ? in_mid : 0.0f;
                    float py = y + lift - (h == 0 ? 0.2f : 0.0f);
                    bv(bw, (Vector3){ x + nx * sg * (w - in), py, z + nz * sg * (w - in) }, (Vector2){ along / tw, -lift / tw },
                       wall_tone(lk, k * 7 + side, i, h, lift, x + nx * sg * (w - in), z + nz * sg * (w - in)));
                    if (h == 2) top[side] = w - in;
                }
            }
            // El techo: el borde de cada pared y la clave en el medio.
            float key = CAVE_CORRIDOR_HEIGHT +
                        (jag > 0.0f ? 0.18f + 0.22f * jag * (0.5f + 0.5f * rock_noise(x, y + CAVE_CORRIDOR_HEIGHT + 1.0f, z, k * 7 + 5, i)) : 0.45f);
            for (int p = 0; p < 3; p++) {
                float lat = p == 0 ? top[0] : p == 2 ? -top[1] : 0.0f, hy = p == 1 ? key : CAVE_CORRIDOR_HEIGHT;
                bv(bvt, (Vector3){ x + nx * lat, y + hy, z + nz * lat }, (Vector2){ along / tv, lat / tv },
                   vault_tone(lk, k * 7 + 3, i, p, p == 1 ? 0.6f : 0.2f));
            }
            for (int side = 0; side < 2 && !steps; side++) {
                float sg = side ? -1.0f : 1.0f;
                bv(bf, (Vector3){ x + nx * sg * WALL_HALF, y + 0.015f, z + nz * sg * WALL_HALF }, (Vector2){ along / tf, sg * WALL_HALF / tf },
                   floor_tone(lk, k * 7 + 5, side * 3, i, x, z));
            }
        }
        if (steps) build_steps(c, k, (float)i0 / (float)n * cr->length, (float)i1 / (float)n * cr->length, steps, lk);
        for (int i = i0; i < i1; i++) {
            int a = (i - i0) * 6, b = a + 6, av = (i - i0) * 3, bvv = av + 3, af = (i - i0) * 2, bff = af + 2;
            float t = ((float)i + 0.5f) / (float)n, x, z, y, dx, dz;
            cave_corridor_at(c, k, t, &x, &z, &y, &dx, &dz);
            if (!steps) bquad(bf, af, bff, bff + 1, af + 1); // el suelo
            if (!under_room(c, x, z)) bquad(bvt, av, bvv, bvv + 1, av + 1), bquad(bvt, av + 1, bvv + 1, bvv + 2, av + 2); // el techo
            for (int side = 0; side < 2; side++) {
                float sg = side ? -1.0f : 1.0f, d = WALL_HALF + 0.45f;
                int where = 0, o = side * 3;
                if (cave_floor(c, x - dz * sg * d, z + dx * sg * d, NULL, &where) && where != CAVE_IN_CORRIDOR + k) continue;
                for (int h = 0; h < 2; h++) bquad(bw, a + o + h, b + o + h, b + o + h + 1, a + o + h + 1);
            }
        }
        if (!b_finish()) return false;
    }
    return true;
}

// ---------------------------------------------------------------- cargar y liberar
static VoxCaveKind decor_model(int kind) {
    switch (kind) {
    case CDEC_ROCK: return VC_ROCK;
    case CDEC_STALACTITES: return VC_STALACTITES;
    case CDEC_STALAGMITES: return VC_STALAGMITES;
    case CDEC_PILLAR: return VC_PILLAR;
    case CDEC_RUBBLE: return VC_RUBBLE;
    case CDEC_CRATES: return VC_CRATES;
    case CDEC_SACKS: return VC_SACKS;
    case CDEC_STELE: return VC_STELE;
    case CDEC_SPRING: return VC_BASIN; // la pila; el agua y el hilo, con figuras (draw_spring)
    default: return VC_KINDS; // lo demas se dibuja con figuras simples
    }
}

// ---------------------------------------------------------------- las gotas (D1)
// De la punta de algunas estalactitas (los racimos del decorado y las sueltas) cae una gota cada tanto, y al llegar abre
// un anillo en el suelo mojado o en el agua. Sin estado: cada una gotea con su periodo y su fase, y el reloj dice donde va
// su gota. En las naturales, de todas; en las de los forajidos y de la tribu, de una de cada tres; en el imperio, ninguna.
#define DRIPS_MAX 64
#define DRIPS_DRAWN 32 // las que se dibujan a la vez (las mas cercanas a la lista)
typedef struct {
    Vector3 tip;   // de donde cae
    float floor_y; // donde llega
    float period, phase;
    bool water;    // cae en agua (un charco, una poza, el lago): el anillo es mas grande, y doble
} Drip;
static Drip g_drips[DRIPS_MAX];
static int g_ndrips;

static void add_drip(const Cave *c, int room, float x, float tip_y, float z, float floor_y, int seed) {
    if (g_ndrips >= DRIPS_MAX || tip_y - floor_y < 1.0f) return;
    bool water = false;
    for (int i = 0; i < g_ndecor && !water; i++) // en el agua de una poza o del lago
        water = g_decor[i].kind == CDEC_POOL && g_decor[i].room == room && hypotf(g_decor[i].x - x, g_decor[i].z - z) < g_decor[i].size * 0.5f;
    for (int o = 0; o < c->object_count && !water && c->kind <= CAVE_ABANDONED; o++) // o en un charco
        water = c->objects[o].kind == COBJ_PUDDLE && c->objects[o].room == room && hypotf(c->objects[o].x - x, c->objects[o].z - z) < 0.7f;
    float period = 2.2f + 4.5f * hash01(seed, 1);
    g_drips[g_ndrips++] = (Drip){ { x, tip_y, z }, floor_y, period, period * hash01(seed, 2), water };
}

int cs_drip_landings(float t0, float t1, Vector3 eye, float range, Vector3 *out, int max) {
    const float G = 9.8f;
    int n = 0;
    if (g_loaded < 0 || t1 <= t0 || t1 - t0 > 1.0f) return 0;
    for (int i = 0; i < g_ndrips && n < max; i++) {
        const Drip *dp = &g_drips[i];
        Vector3 at = { dp->tip.x, dp->floor_y, dp->tip.z };
        if (Vector3Distance(eye, at) > range) continue;
        float fall = sqrtf(2.0f * (dp->tip.y - dp->floor_y) / G); // llega cuando el reloj de su gota pasa por fall
        if (floorf((t1 + dp->phase - fall) / dp->period) > floorf((t0 + dp->phase - fall) / dp->period)) out[n++] = at;
    }
    return n;
}

bool cs_bats_flying(Vector3 *at) {
    if (g_loaded < 0 || !g_bat_fly) return false;
    if (at) *at = g_bat_at;
    return true;
}

static void drips_build(const Cave *c) {
    g_ndrips = 0;
    if (c->kind == CAVE_EMPIRE) return;
    int every = c->kind <= CAVE_ABANDONED ? 1 : 3;
    for (int i = 0; i < g_ndecor; i++) { // los racimos: de la mas larga, la del medio
        const CaveDecor *d = &g_decor[i];
        if (d->kind != CDEC_STALACTITES || i % every) continue;
        float top = cave_rock_above(c, d->x, d->z, d->room, d->y) + 0.3f;
        add_drip(c, d->room, d->x, top - d->size * 0.92f, d->z, d->y, i);
    }
    for (int o = 0; o < c->object_count; o++) { // las sueltas (como stalactite_len, en cave_props.c)
        const CaveObject *ob = &c->objects[o];
        if (ob->kind != COBJ_STALACTITE || o % every) continue;
        float x, y, z;
        cave_object_at(c, o, &x, &y, &z, NULL);
        add_drip(c, ob->room, x, y - (1.2f + 1.4f * ob->size), z, c->rooms[ob->room].floor_y, 1000 + o);
    }
}

bool cs_load(const Cave *c, int cave) {
    cs_unload();
    double t0 = GetTime();
    if (!g_mat_ok) g_mat = LoadMaterialDefault(), g_mat_ok = true;
    memset(&g_stats, 0, sizeof(g_stats));
    if (!cl_load(c)) TraceLog(LOG_WARNING, "CUEVA: sin las texturas de la cueva %d (se ve sin ellas)", cave);
    const ClLook *lk = cl_look();
    // Los modelos, con la roca de las paredes (un poco mas oscura: a las paredes las oscurece su textura).
    vc_set_rock(ColorBrightness(lk->wall, -0.12f));
    // Las formaciones, del color de la cueva (en la de fieras, la calcita azulada de las referencias), y el musgo sobre los
    // bloques caidos y los cantos de las abandonadas.
    vc_set_growth(c->kind == CAVE_ANIMAL ? (Color){ 150, 196, 214, 255 } : (Color){ 0 }, c->kind == CAVE_ABANDONED ? (Color){ 66, 102, 56, 255 } : (Color){ 0 });
    cave_noise(cave);
    bool ok = build_room(c, CAVE_VESTIBULE);
    for (int r = 0; r < c->room_count && ok; r++) ok = build_room(c, r);
    for (int k = 0; k < c->corridor_count && ok; k++) ok = build_corridor(c, k);
    g_ndecor = ok ? cave_decor(c, g_decor, CAVE_DECOR_MAX) : 0;
    for (int i = 0; i < g_ndecor && ok; i++) {
        VoxCaveKind m = decor_model(g_decor[i].kind);
        if (m != VC_KINDS) vc_preload(m, (Region)c->region, g_decor[i].variant);
    }
    if (!ok) {
        TraceLog(LOG_WARNING, "CUEVA: no cupo la escena de la cueva %d", cave);
        cs_unload();
        return false;
    }
    drips_build(c);
    g_bat_state = 0, g_bat_t = 6.0f, g_eye_seen = false; // colgados, y ya se los puede espantar
    g_loaded = cave;
    g_stats.chunks = g_nchunks, g_stats.decor = g_ndecor;
    g_stats.load_ms = (float)((GetTime() - t0) * 1000.0);
    return true;
}

static void free_chunk_cpu(Chunk *ch) {
    MemFree(ch->spos), MemFree(ch->base), MemFree(ch->src), MemFree(ch->tone);
    ch->spos = NULL, ch->base = NULL, ch->src = NULL, ch->tone = NULL;
}

void cs_unload(void) {
    for (int i = 0; i < g_nchunks; i++) {
        UnloadMesh(g_chunks[i].mesh);
        free_chunk_cpu(&g_chunks[i]);
    }
    memset(g_chunks, 0, sizeof(g_chunks));
    g_nchunks = 0, g_ndecor = 0, g_ndrips = 0, g_loaded = -1;
    vc_unload();
    cl_unload();
}

bool cs_loaded(void) { return g_loaded >= 0; }
int cs_cave(void) { return g_loaded; }

void cs_forget_gpu(void) {
    for (int i = 0; i < g_nchunks; i++) { // lo de la CPU se libera; lo de la GPU ya no existe
        Mesh *m = &g_chunks[i].mesh;
        MemFree(m->vertices), MemFree(m->texcoords), MemFree(m->colors), MemFree(m->indices);
        free_chunk_cpu(&g_chunks[i]);
        MemFree(m->vboId);
    }
    memset(g_chunks, 0, sizeof(g_chunks));
    g_nchunks = 0, g_ndecor = 0, g_ndrips = 0, g_loaded = -1, g_mat_ok = false;
    vc_forget_gpu();
    cl_forget_gpu();
}

const CaveDecor *cs_decor(int *n) {
    if (n) *n = g_ndecor;
    return g_decor;
}

CsStats cs_stats(void) {
    CsStats s = g_stats;
    s.models = vc_loaded(&s.model_tris); // los del decorado y los de los objetos (src/game/cave_props.c)
    s.model_max = vc_largest();
    return s;
}

// ---------------------------------------------------------------- dibujar el decorado
static void vtx(Vector3 p, Color c) {
    rlColor4ub(c.r, c.g, c.b, c.a);
    rlVertex3f(p.x, p.y, p.z);
}

// Una mancha chata y despareja en el suelo (charcos, musgo, pieles): un abanico con el borde corrido por el ruido, con la
// luz en el centro y en cada punto del borde.
void cs_blob(Vector3 at, float radius, int seed, Color in, Color edge, bool lit) {
    enum { N = 14 };
    Vector3 rim[N];
    Color rc[N];
    for (int i = 0; i < N; i++) {
        float a = (float)i * 2.0f * PI / (float)N, r = radius * (0.78f + 0.3f * hash01(seed, i));
        rim[i] = (Vector3){ at.x + sinf(a) * r, at.y, at.z + cosf(a) * r };
        rc[i] = lit ? cs_shade(edge, rim[i]) : edge;
    }
    Color ci = lit ? cs_shade(in, at) : in;
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < N; i++) {
        vtx(at, ci);
        vtx(rim[(i + 1) % N], rc[(i + 1) % N]);
        vtx(rim[i], rc[i]);
    }
    rlEnd();
}

// Un rectangulo chato en el suelo (alfombras, jergones vistos de arriba), girado yaw, a la altura y.
static void flat_rect(Vector3 at, float yaw, float len, float wid, float y, Color col) {
    float fx = sinf(yaw), fz = cosf(yaw), sx = fz, sz = -fx, hl = len * 0.5f, hw = wid * 0.5f;
    Vector3 p[4] = { { at.x - fx * hl - sx * hw, at.y + y, at.z - fz * hl - sz * hw }, { at.x + fx * hl - sx * hw, at.y + y, at.z + fz * hl - sz * hw },
                     { at.x + fx * hl + sx * hw, at.y + y, at.z + fz * hl + sz * hw }, { at.x - fx * hl + sx * hw, at.y + y, at.z - fz * hl + sz * hw } };
    Color c[4];
    for (int i = 0; i < 4; i++) c[i] = cs_shade(col, p[i]);
    rlBegin(RL_TRIANGLES);
    vtx(p[0], c[0]), vtx(p[2], c[2]), vtx(p[1], c[1]);
    vtx(p[0], c[0]), vtx(p[3], c[3]), vtx(p[2], c[2]);
    rlEnd();
}

// Una caja girada yaw con el pie en at: (fwd, up, side) desde at en los ejes de la caja.
// ---------------------------------------------------------------- piezas con sombra por cara
// Las de src/world/shapes.c, con la luz de la cueva en el medio de la pieza y el tono de las facetas de la roca.
static Color face_tone(Color c, Vector3 n) { return shape_tone(c, n, SHAPE_SOFT); }

void cs_solid(Vector3 a, Vector3 b, float ra, float rb, int sides, Color col, bool textured, int caps) {
    shape_solid(a, b, ra, rb, sides, cs_shade(col, Vector3Lerp(a, b, 0.5f)), SHAPE_SOFT, textured ? cl_texture(CL_WALL).id : 0u, cl_look()->tile[CL_WALL],
                caps);
}

void cs_box(Vector3 c, float w, float h, float d, float yaw, Color col) { shape_box(c, w, h, d, yaw, cs_shade(col, c), SHAPE_SOFT); }

void cs_ellipsoid(Vector3 c, float rl, float rh, float rw, float yaw, Color col) { shape_ellipsoid(c, rl, rh, rw, yaw, cs_shade(col, c), SHAPE_SOFT); }

// Los huesos (docs/PLAN_CUEVAS_GRANDES.md, C7: que se reconozca un craneo desde 3 m). Eran palitos y esferas: de lejos,
// un monigote. El craneo: la boveda, la cara, las dos cuencas oscuras y la mandibula.
void cs_skull(Vector3 p, float yaw, float s, Color bone) {
    float fx = sinf(yaw), fz = cosf(yaw), sx = fz, sz = -fx;
    cs_ellipsoid((Vector3){ p.x - fx * 0.02f * s, p.y + 0.085f * s, p.z - fz * 0.02f * s }, 0.11f * s, 0.085f * s, 0.09f * s, yaw, bone);
    cs_ellipsoid((Vector3){ p.x + fx * 0.09f * s, p.y + 0.05f * s, p.z + fz * 0.09f * s }, 0.075f * s, 0.05f * s, 0.06f * s, yaw, mixc(bone, BLACK, 0.06f));
    for (int k = -1; k <= 1; k += 2) {
        Vector3 e = { p.x + fx * 0.075f * s + sx * 0.042f * s * (float)k, p.y + 0.095f * s, p.z + fz * 0.075f * s + sz * 0.042f * s * (float)k };
        DrawSphereEx(e, 0.027f * s, 3, 5, cs_shade((Color){ 40, 34, 30, 255 }, e));
    }
    cs_box((Vector3){ p.x + fx * 0.07f * s, p.y + 0.012f * s, p.z + fz * 0.07f * s }, 0.09f * s, 0.022f * s, 0.14f * s, yaw, mixc(bone, BLACK, 0.1f));
}

// Una antorcha de pared (docs/PLAN_CUEVAS_GRANDES.md, C8): la planchuela de hierro clavada en la roca (en wall), el brazo
// con su aro, el palo inclinado hacia la sala (ox, oz) y la cabeza envuelta en trapo con pez, oscura, con sus vueltas; apagada,
// la cabeza carbonizada y la ceniza arriba. Devuelve la punta de la cabeza: ahi va la llama (hearth_add_flame).
Vector3 cs_wall_torch(Vector3 wall, float ox, float oz, float s, bool lit) {
    Color iron = { 58, 56, 54, 255 }, wood = { 104, 72, 44, 255 };
    float out = atan2f(ox, oz);
    cs_box((Vector3){ wall.x + ox * 0.015f * s, wall.y, wall.z + oz * 0.015f * s }, 0.1f * s, 0.26f * s, 0.03f * s, out, iron);
    Vector3 arm = { wall.x + ox * 0.03f * s, wall.y - 0.04f * s, wall.z + oz * 0.03f * s }, ring = { wall.x + ox * 0.2f * s, wall.y - 0.02f * s, wall.z + oz * 0.2f * s };
    cs_solid(arm, ring, 0.016f * s, 0.016f * s, 4, iron, false, 0);
    cs_solid((Vector3){ ring.x, ring.y - 0.03f * s, ring.z }, (Vector3){ ring.x, ring.y + 0.03f * s, ring.z }, 0.056f * s, 0.056f * s, 6, iron, false, 0);
    Vector3 foot = { ring.x - ox * 0.08f * s, ring.y - 0.3f * s, ring.z - oz * 0.08f * s }, neck = { ring.x + ox * 0.1f * s, ring.y + 0.3f * s, ring.z + oz * 0.1f * s };
    cs_solid(foot, neck, 0.03f * s, 0.038f * s, 5, wood, false, 2);
    Vector3 top = { neck.x + ox * 0.05f * s, neck.y + 0.17f * s, neck.z + oz * 0.05f * s };
    cs_solid(neck, top, 0.056f * s, 0.064f * s, 6, lit ? (Color){ 58, 44, 32, 255 } : (Color){ 26, 24, 22, 255 }, false, 3);
    for (int k = 0; k < 2; k++) { // las vueltas del trapo
        Vector3 p = Vector3Lerp(neck, top, 0.3f + 0.38f * (float)k);
        cs_solid((Vector3){ p.x, p.y - 0.012f * s, p.z }, (Vector3){ p.x, p.y + 0.012f * s, p.z }, 0.068f * s, 0.068f * s, 6,
                 lit ? (Color){ 92, 68, 46, 255 } : (Color){ 40, 36, 32, 255 }, false, 0);
    }
    if (!lit) cs_solid(top, (Vector3){ top.x, top.y + 0.03f * s, top.z }, 0.05f * s, 0.028f * s, 6, (Color){ 96, 92, 88, 255 }, false, 1); // la ceniza
    return top;
}

void cs_long_bone(Vector3 a, Vector3 b, float r, Color bone) { // las cabezas, de pocas caras: son chicas
    cs_solid(a, b, r, r * 0.85f, 5, bone, false, 3);
    DrawSphereEx(a, r * 1.7f, 3, 5, cs_shade(bone, a));
    DrawSphereEx(b, r * 1.5f, 3, 5, cs_shade(bone, b));
}

void cs_ribcage(Vector3 p, float yaw, float s, Color bone) {
    float fx = sinf(yaw), fz = cosf(yaw);
    cs_long_bone(p, (Vector3){ p.x + fx * 0.36f * s, p.y, p.z + fz * 0.36f * s }, 0.016f * s, bone);
    for (int k = 0; k < 4; k++) { // cada costilla, un arco que se levanta hacia el costado, en dos tramos
        float t = (0.05f + 0.09f * (float)k) * s, l = (0.2f - 0.02f * (float)k) * s;
        Vector3 b = { p.x + fx * t, p.y + 0.01f * s, p.z + fz * t };
        Vector3 m = { b.x + fz * l * 0.55f, b.y + l * 0.32f, b.z - fx * l * 0.55f }, e = { b.x + fz * l, b.y + l * 0.12f, b.z - fx * l };
        cs_solid(b, m, 0.012f * s, 0.012f * s, 4, bone, false, 0);
        cs_solid(m, e, 0.012f * s, 0.009f * s, 4, bone, false, 1);
    }
}

static void box_at(Vector3 at, float yaw, float fwd, float up, float side, float len, float h, float wid, Color col) {
    float fx = sinf(yaw), fz = cosf(yaw);
    cs_box((Vector3){ at.x + fx * fwd + fz * side, at.y + up, at.z + fz * fwd - fx * side }, wid, h, len, yaw, col);
}

// Una caja contra la pared de una sala, con la textura de la pared (las pilastras): en el angulo a, su centro a rc del
// centro de la sala, dpt de fondo, w de ancho y de y0 a y1 sobre el suelo (fy). Las hiladas siguen las de la pared.
static void tex_box(float cx, float cz, float fy, float a, float rc, float dpt, float w, float y0, float y1, Color col) {
    const ClLook *lk = cl_look();
    float rx = sinf(a), rz = cosf(a), tx = rz, tz = -rx, t = lk->tile[CL_WALL], ri = rc - dpt * 0.5f, ro = rc + dpt * 0.5f, hw = w * 0.5f;
    Vector3 p[8]; // 0..3 abajo, 4..7 arriba: (adentro, -t), (adentro, +t), (afuera, +t), (afuera, -t)
    for (int k = 0; k < 8; k++) {
        float rr = (k & 3) < 2 ? ri : ro, ss = ((k & 3) == 1 || (k & 3) == 2) ? hw : -hw;
        p[k] = (Vector3){ cx + rx * rr + tx * ss, fy + (k < 4 ? y0 : y1), cz + rz * rr + tz * ss };
    }
    // Las caras que se ven: la de adelante, los dos costados y la de arriba (con su luz en el medio).
    static const int F[4][4] = { { 0, 1, 5, 4 }, { 1, 2, 6, 5 }, { 3, 0, 4, 7 }, { 4, 5, 6, 7 } };
    rlSetTexture(cl_texture(CL_WALL).id);
    rlBegin(RL_QUADS);
    for (int f = 0; f < 4; f++) {
        Vector3 m = Vector3Scale(Vector3Add(Vector3Add(p[F[f][0]], p[F[f][1]]), Vector3Add(p[F[f][2]], p[F[f][3]])), 0.25f);
        Color cc = cs_shade(col, m);
        float uw = (f == 0 ? w : dpt) / t;
        for (int k = 0; k < 4; k++) {
            const Vector3 q = p[F[f][k]];
            float u = (k == 1 || k == 2) ? uw : 0.0f, v = f == 3 ? ((k >= 2) ? dpt / t : 0.0f) : -(q.y - fy) / t;
            rlColor4ub(cc.r, cc.g, cc.b, 255);
            rlTexCoord2f(u, v);
            rlVertex3f(q.x, q.y, q.z);
        }
    }
    rlEnd();
    rlSetTexture(0);
}

// Una columna redonda contra la pared, con la textura de la pared: su centro a rc del centro de la sala en el angulo a,
// de radio rad, de y0 a y1 sobre el suelo (fy). Las caras de atras quedan en la roca.
static void tex_cyl(float cx, float cz, float fy, float a, float rc, float rad, float y0, float y1, Color col) {
    const ClLook *lk = cl_look();
    float t = lk->tile[CL_WALL], px = cx + sinf(a) * rc, pz = cz + cosf(a) * rc;
    enum { N = 10 };
    rlSetTexture(cl_texture(CL_WALL).id);
    rlBegin(RL_QUADS);
    for (int k = 0; k < N; k++) {
        float a0 = (float)k * 2.0f * PI / (float)N, a1 = (float)(k + 1) * 2.0f * PI / (float)N, am = (a0 + a1) * 0.5f;
        Vector3 m = { px + sinf(am) * rad, fy + (y0 + y1) * 0.5f, pz + cosf(am) * rad };
        Color cc = face_tone(cs_shade(col, m), (Vector3){ sinf(am), 0.0f, cosf(am) });
        float u0 = (float)k * 2.0f * PI * rad / (float)N / t, u1 = (float)(k + 1) * 2.0f * PI * rad / (float)N / t;
        Vector3 q[4] = { { px + sinf(a0) * rad, fy + y0, pz + cosf(a0) * rad }, { px + sinf(a1) * rad, fy + y0, pz + cosf(a1) * rad },
                         { px + sinf(a1) * rad, fy + y1, pz + cosf(a1) * rad }, { px + sinf(a0) * rad, fy + y1, pz + cosf(a0) * rad } };
        float uv[4][2] = { { u0, -y0 / t }, { u1, -y0 / t }, { u1, -y1 / t }, { u0, -y1 / t } };
        for (int j = 0; j < 4; j++) {
            rlColor4ub(cc.r, cc.g, cc.b, 255);
            rlTexCoord2f(uv[j][0], uv[j][1]);
            rlVertex3f(q[j].x, q[j].y, q[j].z);
        }
    }
    rlEnd();
    rlSetTexture(0);
}

// La fuente (docs/PLAN_CUEVAS_GRANDES.md, C5): la pila de voxeles; de una grieta de la pared, el hilo de agua que cae en
// arco, con gotas que bajan; la mancha mojada de la roca; y el agua de la pila, con las ondas que salen de donde cae y las
// salpicaduras. Sin shader: el color de cada vertice cambia con el tiempo.
static void draw_spring(const Cave *c, const CaveDecor *d, int i, float time) {
    Vector3 at = { d->x, d->y, d->z };
    float s = d->size / 1.4f, fx = sinf(d->yaw), fz = cosf(d->yaw), ux = fz, uz = -fx; // hacia la pared y a lo largo de ella
    vc_draw(VC_BASIN, (Region)c->region, d->variant, at, d->yaw, d->size, cs_shade(WHITE, (Vector3){ at.x, at.y + 0.3f, at.z }));
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    float rw = fmaxf(cave_wall_radius(c, d->room, d->yaw), 1.0f), hc = 1.3f + 0.3f * hash01(i, 7), hw = 0.14f / rw;
    Vector3 crack = wall_point(c, d->room, d->yaw, 0.04f, hc);
    Vector3 wet[4] = { wall_point(c, d->room, d->yaw - hw, 0.03f, hc + 0.12f), wall_point(c, d->room, d->yaw + hw, 0.03f, hc + 0.12f),
                       wall_point(c, d->room, d->yaw + hw * 1.6f, 0.03f, 0.0f), wall_point(c, d->room, d->yaw - hw * 1.6f, 0.03f, 0.0f) };
    Color dark = cs_shade(ColorBrightness(cl_look()->wall, -0.5f), crack);
    rlBegin(RL_TRIANGLES); // la roca mojada, de la grieta al suelo
    vtx(wet[0], dark), vtx(wet[1], dark), vtx(wet[2], dark);
    vtx(wet[0], dark), vtx(wet[2], dark), vtx(wet[3], dark);
    rlEnd();
    DrawSphereEx(crack, 0.07f, 3, 6, cs_shade((Color){ 20, 18, 16, 255 }, crack)); // la grieta
    // El agua de la pila: un abanico chato en el hueco, oscuro en el borde, con las ondas que salen de donde cae el hilo.
    Vector3 wc = { at.x - fx * 0.08f * s, at.y + 0.2f * s, at.z - fz * 0.08f * s }, hit = { wc.x + fx * 0.12f * s, wc.y, wc.z + fz * 0.12f * s };
    float rx = 0.38f * s, rz = 0.31f * s;
    enum { RINGS = 3, SEG = 18 };
    Vector3 ring[RINGS + 1][SEG];
    Color rc[RINGS + 1][SEG];
    for (int j = 0; j <= RINGS; j++)
        for (int k = 0; k < SEG; k++) {
            float t = (float)j / (float)RINGS, a = (float)k * 2.0f * PI / (float)SEG, ox = cosf(a) * rx * t, oz = sinf(a) * rz * t;
            Vector3 p = { wc.x + ux * ox + fx * oz, wc.y, wc.z + uz * ox + fz * oz };
            float dh = Vector3Distance(p, hit), wave = 0.5f + 0.5f * sinf(dh * 38.0f - time * 7.0f);
            Color base = mixc((Color){ 40, 74, 88, 255 }, (Color){ 20, 34, 42, 255 }, t * 0.7f);
            Color lit = cs_shade(mixc(base, (Color){ 150, 196, 212, 255 }, wave * 0.45f * expf(-dh * 3.0f)), p);
            ring[j][k] = p, rc[j][k] = lit;
        }
    rlBegin(RL_TRIANGLES);
    for (int j = 0; j < RINGS; j++)
        for (int k = 0; k < SEG; k++) {
            int k1 = (k + 1) % SEG;
            vtx(ring[j][k], rc[j][k]), vtx(ring[j + 1][k], rc[j + 1][k]), vtx(ring[j + 1][k1], rc[j + 1][k1]);
            vtx(ring[j][k], rc[j][k]), vtx(ring[j + 1][k1], rc[j + 1][k1]), vtx(ring[j][k1], rc[j][k1]);
        }
    rlEnd();
    // El hilo: sale de la grieta hacia la sala y cae en arco (una curva de Bezier hasta donde pega en el agua).
    Vector3 ctl = { crack.x - fx * 0.28f, crack.y - 0.05f, crack.z - fz * 0.28f };
    Color stream = cs_shade((Color){ 150, 194, 210, 255 }, crack), drop = cs_shade((Color){ 214, 236, 244, 255 }, crack);
    Vector3 prev = crack;
    for (int k = 1; k <= 10; k++) {
        float t = (float)k / 10.0f, u = 1.0f - t;
        Vector3 p = { u * u * crack.x + 2.0f * u * t * ctl.x + t * t * hit.x, u * u * crack.y + 2.0f * u * t * ctl.y + t * t * hit.y,
                      u * u * crack.z + 2.0f * u * t * ctl.z + t * t * hit.z };
        DrawCylinderEx(prev, p, 0.022f - 0.006f * t, 0.022f - 0.006f * (t + 0.1f), 4, stream);
        prev = p;
    }
    for (int k = 0; k < 6; k++) { // las gotas que bajan por el hilo
        float t = fmodf(time * 1.3f + (float)k / 6.0f, 1.0f), u = 1.0f - t;
        Vector3 p = { u * u * crack.x + 2.0f * u * t * ctl.x + t * t * hit.x, u * u * crack.y + 2.0f * u * t * ctl.y + t * t * hit.y,
                      u * u * crack.z + 2.0f * u * t * ctl.z + t * t * hit.z };
        DrawSphereEx(p, 0.026f, 3, 4, drop);
    }
    for (int k = 0; k < 5; k++) { // las salpicaduras, donde pega
        float a = (float)k * 1.2566f + time * 0.7f, h = 0.05f * fabsf(sinf(time * 9.0f + (float)k * 1.7f));
        DrawSphereEx((Vector3){ hit.x + cosf(a) * 0.07f, hit.y + 0.01f + h, hit.z + sinf(a) * 0.07f }, 0.018f, 3, 4, drop);
    }
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}

// El reflejo en el agua del lago (C6) de algo que cuelga sobre el, en (x, z), de top a bottom: cada punto espejado en el
// plano del agua (yw) y visto desde el ojo cae donde la recta del ojo a el corta el agua. El segmento que queda se recorta
// al circulo del lago (centro cx, cz, radio r) y se dibuja como una cuña translucida (de ancho wtop arriba a wbot en la
// punta) que se apaga hacia la punta y tiembla un poco. Un falso reflejo: sin dibujar la escena de nuevo.
static void lake_reflection(float x, float z, float top, float bottom, float wtop, float wbot, float yw, float cx, float cz, float r, Color col,
                            float time, int seed) {
    Vector3 e = g_cam;
    if (e.y <= yw + 0.05f) return;
    float ys[2] = { top, bottom }, px[2], pz[2];
    for (int k = 0; k < 2; k++) {
        float t = (e.y - yw) / (e.y - (2.0f * yw - ys[k]));
        px[k] = e.x + t * (x - e.x), pz[k] = e.z + t * (z - e.z);
    }
    float ax = px[0] - cx, az = pz[0] - cz, dx = px[1] - px[0], dz = pz[1] - pz[0];
    float qa = dx * dx + dz * dz, qb = 2.0f * (ax * dx + az * dz), qc = ax * ax + az * az - r * r, disc = qb * qb - 4.0f * qa * qc;
    if (qa < 1e-6f || disc <= 0.0f) return;
    float sq = sqrtf(disc), u0 = fmaxf(0.0f, (-qb - sq) / (2.0f * qa)), u1 = fminf(1.0f, (-qb + sq) / (2.0f * qa));
    if (u1 <= u0) return;
    float len = sqrtf(qa), nx = -dz / len, nz = dx / len;
    enum { STEPS = 12 };
    rlBegin(RL_TRIANGLES); // de a franjas: clara en el eje y transparente en los bordes, cortada por las ondas
    for (int k = 0; k < STEPS; k++) {
        float ua = u0 + (u1 - u0) * (float)k / (float)STEPS, ub = u0 + (u1 - u0) * (float)(k + 1) / (float)STEPS;
        float wa = (wtop + (wbot - wtop) * ua) * 0.5f, wb = (wtop + (wbot - wtop) * ub) * 0.5f;
        float sa = 0.04f * sinf(time * 2.1f + ua * 9.0f + (float)seed), sb = 0.04f * sinf(time * 2.1f + ub * 9.0f + (float)seed);
        Vector3 ma = { px[0] + dx * ua + nx * sa, yw, pz[0] + dz * ua + nz * sa }, mb = { px[0] + dx * ub + nx * sb, yw, pz[0] + dz * ub + nz * sb };
        Vector3 a0 = { ma.x - nx * wa, yw, ma.z - nz * wa }, a1 = { ma.x + nx * wa, yw, ma.z + nz * wa };
        Vector3 b0 = { mb.x - nx * wb, yw, mb.z - nz * wb }, b1 = { mb.x + nx * wb, yw, mb.z + nz * wb };
        float fa = (1.0f - 0.7f * ua) * (0.6f + 0.4f * sinf(ua * 40.0f + time * 3.0f + (float)seed)), fb = (1.0f - 0.7f * ub) * (0.6f + 0.4f * sinf(ub * 40.0f + time * 3.0f + (float)seed));
        Color ca = { col.r, col.g, col.b, (unsigned char)((float)col.a * fmaxf(fa, 0.0f)) }, cb = { col.r, col.g, col.b, (unsigned char)((float)col.a * fmaxf(fb, 0.0f)) };
        Color ea = { col.r, col.g, col.b, 0 };
        vtx(a0, ea), vtx(ma, ca), vtx(mb, cb);
        vtx(a0, ea), vtx(mb, cb), vtx(b0, ea);
        vtx(ma, ca), vtx(a1, ea), vtx(b1, ea);
        vtx(ma, ca), vtx(b1, ea), vtx(mb, cb);
    }
    rlEnd();
}

// El lago de la Cisterna (C6): las estalactitas de la sala (los racimos del decorado y las sueltas de los objetos), en su
// agua: tambien las de mas alla del lago, cuyo reflejo cae en el agua hacia la camara (lake_reflection lo recorta).
static void lake_reflections(const Cave *c, const CaveDecor *lake, float time) {
    float r = lake->size * 0.5f, yw = lake->y + 0.036f;
    Color chalk = { 150, 196, 214, 255 };
    for (int k = 0; k < g_ndecor; k++) {
        const CaveDecor *s = &g_decor[k];
        if (s->kind != CDEC_STALACTITES || s->room != lake->room) continue;
        float top = cave_rock_above(c, s->x, s->z, s->room, s->y) + 0.3f;
        Color col = cs_shade(chalk, (Vector3){ s->x, top - s->size * 0.6f, s->z });
        lake_reflection(s->x, s->z, top, top - s->size, s->size * 0.6f, 0.08f, yw, lake->x, lake->z, r, (Color){ col.r, col.g, col.b, 150 }, time, k);
    }
    for (int o = 0; o < c->object_count; o++) {
        const CaveObject *ob = &c->objects[o];
        if (ob->kind != COBJ_STALACTITE || ob->room != lake->room) continue;
        float x, y, z;
        cave_object_at(c, o, &x, &y, &z, NULL);
        float len = 1.2f + 1.4f * ob->size; // como stalactite_len, en cave_props.c
        Color col = cs_shade(chalk, (Vector3){ x, y - len * 0.6f, z });
        lake_reflection(x, z, y, y - len, 0.36f, 0.05f, yw, lake->x, lake->z, r, (Color){ col.r, col.g, col.b, 140 }, time, 100 + o);
    }
}

// Un punto del arco de una escalera: s a lo largo de la pared (T), y de alto y dn hacia la sala (N) desde cen.
static Vector3 arch_p(Vector3 cen, Vector3 t, Vector3 n, float s, float y, float dn) {
    return (Vector3){ cen.x + t.x * s + n.x * dn, cen.y + y, cen.z + t.z * s + n.z * dn };
}

// Una cara de piedra labrada, con la luz de la cueva en su medio y mas clara si mira hacia arriba y de frente.
static void arch_quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col) {
    Vector3 nr = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a)));
    float k = 0.7f + 0.42f * fabsf(Vector3DotProduct(nr, (Vector3){ 0.36f, 0.82f, 0.44f }));
    Vector3 m = Vector3Scale(Vector3Add(Vector3Add(a, b), Vector3Add(c, d)), 0.25f);
    Color cc = cs_shade((Color){ (unsigned char)fminf(255.0f, col.r * k), (unsigned char)fminf(255.0f, col.g * k), (unsigned char)fminf(255.0f, col.b * k), 255 }, m);
    rlBegin(RL_TRIANGLES);
    vtx(a, cc), vtx(b, cc), vtx(c, cc);
    vtx(a, cc), vtx(c, cc), vtx(d, cc);
    rlEnd();
}

// El arco labrado donde una escalera del imperio entra a una sala (C13, la referencia 8), en el plano de la pared: la
// pared labrada alrededor (con la textura y las hiladas de la sala: tapa lo que la abertura de columna a columna tiene de
// mas), las jambas con su imposta y el arco de medio punto, de nueve dovelas, con la clave que sobresale. Lo alto de su
// hueco (el intrados), a la altura del techo de los pasillos (size).
static void draw_arch(const Cave *c, const CaveDecor *d) {
    const ClLook *lk = cl_look();
    const CaveRoom *r = &c->rooms[d->room];
    float lo, hi;
    cave_door_edges(c, d->room, d->yaw, &lo, &hi);
    Vector3 cen = wall_point(c, d->room, d->yaw, 0.0f, 0.0f);
    Vector3 t = Vector3Normalize(Vector3Subtract(wall_point(c, d->room, d->yaw + 0.01f, 0.0f, 0.0f), wall_point(c, d->room, d->yaw - 0.01f, 0.0f, 0.0f)));
    Vector3 n = { -t.z, 0.0f, t.x };
    if ((r->x - cen.x) * n.x + (r->z - cen.z) * n.z < 0.0f) n = Vector3Negate(n); // hacia la sala
    float half = 0.5f * Vector3Distance(wall_point(c, d->room, lo, 0.0f, 0.0f), wall_point(c, d->room, hi, 0.0f, 0.0f));
    float ri = fmaxf(half + 0.08f, WALL_HALF), ro = ri + 0.36f, hs = d->size - ri, top = CAVE_CORRIDOR_HEIGHT + 0.03f, fr = 0.1f, bk = -0.6f;
    // Lo que se abre de la pared: las columnas de la sala que dan al pasillo (build_room), hasta el techo de los pasillos.
    int segs = wall_columns(r->radius), kc = (int)floorf(fmodf(d->yaw + 4.0f * PI, 2.0f * PI) / (2.0f * PI / (float)segs)), kl = kc, kr = kc;
    float step = 2.0f * PI / (float)segs, wl = ri, wr = ri;
    for (int k = 0; k < 8 && cave_door_at(c, d->room, ((float)(kl - 1) + 0.5f) * step); k++) kl--;
    for (int k = 0; k < 8 && cave_door_at(c, d->room, ((float)(kr + 1) + 0.5f) * step); k++) kr++;
    for (int e = 0; e < 2; e++) {
        float s = Vector3DotProduct(Vector3Subtract(wall_point(c, d->room, (float)(e ? kr + 1 : kl) * step, 0.0f, 0.0f), cen), t);
        if (s < 0.0f) wl = fmaxf(wl, 0.02f - s);
        else wr = fmaxf(wr, s + 0.02f);
    }
    // Lo que el hueco del arco no ocupa de esa abertura, en una tira del borde al hueco: la pared, con la textura de la sala.
    float mean_r = r->radius + 0.3f + 0.05f * r->radius, tile = lk->tile[CL_WALL], rep = fmaxf(1.0f, roundf(2.0f * PI * mean_r / tile));
    float ang[24];
    int na = 0;
    for (int m = 0; m <= 16; m++) ang[na++] = PI - (float)m * PI / 16.0f;
    float corner[2] = { atan2f(top - hs, -wl), atan2f(top - hs, wr) };
    for (int e = 0; e < 2; e++) { // las esquinas, en su lugar (de mayor a menor)
        int at = 0;
        while (at < na && ang[at] > corner[e]) at++;
        for (int m = na; m > at; m--) ang[m] = ang[m - 1];
        ang[at] = corner[e], na++;
    }
    Vector2 in[28], out[28];
    int np = 0;
    in[np] = (Vector2){ -ri, 0.0f }, out[np++] = (Vector2){ -wl, 0.0f };
    for (int m = 0; m < na; m++) {
        float cs = cosf(ang[m]), sn = sinf(ang[m]), tt = 1e9f;
        if (fabsf(cs) > 1e-5f) tt = (cs < 0.0f ? wl : wr) / fabsf(cs);
        if (sn > 1e-5f) tt = fminf(tt, (top - hs) / sn);
        float ia = fmaxf(fminf(ang[m], PI), 0.0f);
        in[np] = (Vector2){ ri * cosf(ia), hs + ri * sinf(ia) }, out[np++] = (Vector2){ tt * cs, hs + tt * sn };
    }
    in[np] = (Vector2){ ri, 0.0f }, out[np++] = (Vector2){ wr, 0.0f };
    rlSetTexture(cl_texture(CL_WALL).id);
    rlBegin(RL_TRIANGLES);
    for (int m = 0; m + 1 < np; m++) {
        Vector2 q[4] = { in[m], out[m], out[m + 1], in[m + 1] };
        Vector3 p[4];
        Color cq[4];
        float u[4], v[4];
        for (int e = 0; e < 4; e++) {
            p[e] = arch_p(cen, t, n, q[e].x, q[e].y, 0.02f);
            float a = d->yaw + atan2f(sinf(atan2f(p[e].x - r->x, p[e].z - r->z) - d->yaw), cosf(atan2f(p[e].x - r->x, p[e].z - r->z) - d->yaw));
            u[e] = a / (2.0f * PI) * rep, v[e] = -q[e].y / tile;
            cq[e] = cs_shade(lk->wall, p[e]);
        }
        static const int TRI[6] = { 0, 1, 2, 0, 2, 3 };
        for (int e = 0; e < 6; e++) {
            int w = TRI[e];
            rlColor4ub(cq[w].r, cq[w].g, cq[w].b, 255);
            rlTexCoord2f(u[w], v[w]);
            rlVertex3f(p[w].x, p[w].y, p[w].z);
        }
    }
    rlEnd();
    rlSetTexture(0);
    // Las jambas (con su cara de adentro hasta el pasillo) y la imposta, una cornisa donde nace el arco.
    Color stone = ColorBrightness(lk->wall, 0.12f), dark = ColorBrightness(lk->wall, -0.5f);
    for (int sd = -1; sd <= 1; sd += 2) {
        float s0 = (float)sd * ri, s1 = (float)sd * ro;
        arch_quad(arch_p(cen, t, n, s0, 0.0f, fr), arch_p(cen, t, n, s1, 0.0f, fr), arch_p(cen, t, n, s1, hs, fr), arch_p(cen, t, n, s0, hs, fr), stone);
        arch_quad(arch_p(cen, t, n, s0, 0.0f, bk), arch_p(cen, t, n, s0, 0.0f, fr), arch_p(cen, t, n, s0, hs, fr), arch_p(cen, t, n, s0, hs, bk), stone);
        arch_quad(arch_p(cen, t, n, s1, 0.0f, 0.0f), arch_p(cen, t, n, s1, 0.0f, fr), arch_p(cen, t, n, s1, hs, fr), arch_p(cen, t, n, s1, hs, 0.0f), stone);
        float a0 = (float)sd * (ri - 0.05f), a1 = (float)sd * (ro + 0.1f), y0 = hs - 0.16f, f2 = fr + 0.07f;
        arch_quad(arch_p(cen, t, n, a0, y0, f2), arch_p(cen, t, n, a1, y0, f2), arch_p(cen, t, n, a1, hs, f2), arch_p(cen, t, n, a0, hs, f2), stone);
        arch_quad(arch_p(cen, t, n, a0, hs, bk), arch_p(cen, t, n, a1, hs, bk), arch_p(cen, t, n, a1, hs, f2), arch_p(cen, t, n, a0, hs, f2), stone);
        arch_quad(arch_p(cen, t, n, a0, y0, bk), arch_p(cen, t, n, a1, y0, bk), arch_p(cen, t, n, a1, y0, f2), arch_p(cen, t, n, a0, y0, f2), stone);
        arch_quad(arch_p(cen, t, n, a0, y0, bk), arch_p(cen, t, n, a0, y0, f2), arch_p(cen, t, n, a0, hs, f2), arch_p(cen, t, n, a0, hs, bk), stone);
    }
    // Las dovelas: la cara de adelante, la de abajo (el intrados, hasta el pasillo) y la de arriba; la clave, mas grande.
    for (int m = 0; m < 9; m++) {
        bool key = m == 4;
        float p0 = PI - (float)m * PI / 9.0f, p1 = p0 - PI / 9.0f, o = key ? ro + 0.14f : ro, f = key ? fr + 0.07f : fr;
        float c0 = cosf(p0), s0 = sinf(p0), c1 = cosf(p1), s1 = sinf(p1);
        Vector3 i0 = arch_p(cen, t, n, ri * c0, hs + ri * s0, f), i1 = arch_p(cen, t, n, ri * c1, hs + ri * s1, f);
        Vector3 o0 = arch_p(cen, t, n, o * c0, hs + o * s0, f), o1 = arch_p(cen, t, n, o * c1, hs + o * s1, f);
        Color sc = ColorBrightness(stone, (hash01(m, (int)(d->yaw * 100.0f)) - 0.5f) * 0.12f);
        arch_quad(i0, o0, o1, i1, sc);
        arch_quad(arch_p(cen, t, n, ri * c0, hs + ri * s0, bk), i0, i1, arch_p(cen, t, n, ri * c1, hs + ri * s1, bk), sc);
        arch_quad(arch_p(cen, t, n, o * c0, hs + o * s0, 0.0f), o0, o1, arch_p(cen, t, n, o * c1, hs + o * s1, 0.0f), sc);
        if (key) // los costados de la clave, que sobresale de las otras
            for (int e = 0; e < 2; e++) {
                float ce = e ? c1 : c0, se = e ? s1 : s0;
                arch_quad(arch_p(cen, t, n, ri * ce, hs + ri * se, 0.0f), arch_p(cen, t, n, ri * ce, hs + ri * se, f),
                          arch_p(cen, t, n, o * ce, hs + o * se, f), arch_p(cen, t, n, o * ce, hs + o * se, 0.0f), sc);
            }
        if (m > 0) { // la junta con la anterior
            Color jc = cs_shade(dark, i0);
            DrawLine3D(arch_p(cen, t, n, ri * c0, hs + ri * s0, f + 0.004f), arch_p(cen, t, n, ro * c0, hs + ro * s0, f + 0.004f), jc);
        }
    }
}

// La puerta del calabozo (C12, la referencia 7): el marco a los lados de la abertura (dos postes y el dintel) y sus hojas
// de tablas, abiertas contra la roca, con sus travesaños, la riostra, los herrajes (en la tribu, ataduras de cuero; en el
// imperio, con clavos de bronce) y la argolla. Entre cada hoja y la roca, si hay fuego en la sala, su luz: se ve entre
// las tablas y tiembla.
static void draw_door(const Cave *c, const CaveDecor *d, int i, float time) {
    const CaveRoom *r = &c->rooms[d->room];
    bool empire = c->kind == CAVE_EMPIRE, tribe = c->kind == CAVE_TRIBE;
    Color wood = empire ? (Color){ 96, 62, 42, 255 } : tribe ? (Color){ 134, 108, 80, 255 } : (Color){ 118, 86, 58, 255 };
    Color dark = ColorBrightness(wood, -0.3f), iron = { 58, 56, 54, 255 }, bronze = { 158, 116, 62, 255 };
    Color strap = tribe ? (Color){ 112, 78, 50, 255 } : iron, frame = empire ? ColorBrightness(cl_look()->wall, -0.1f) : dark;
    float h = d->size, lo, hi;
    cave_door_edges(c, d->room, d->yaw, &lo, &hi);
    Vector3 post[2];
    for (int s = 0; s < 2; s++) { // los postes, 10 cm afuera del borde de la abertura (el imperio: jambas de piedra)
        float a = s ? hi + 0.1f / cave_wall_radius(c, d->room, hi) : lo - 0.1f / cave_wall_radius(c, d->room, lo);
        post[s] = wall_point(c, d->room, a, 0.1f, 0.0f);
        float pw = empire ? 0.26f : 0.18f;
        cs_box((Vector3){ post[s].x, post[s].y + (h + 0.18f) * 0.5f, post[s].z }, pw, h + 0.18f, pw, a, frame);
    }
    Vector3 pm = Vector3Lerp(post[0], post[1], 0.5f);
    float span = Vector3Distance(post[0], post[1]), py = atan2f(post[1].x - post[0].x, post[1].z - post[0].z);
    cs_box((Vector3){ pm.x, pm.y + h + 0.29f, pm.z }, empire ? 0.3f : 0.22f, 0.22f, span + (empire ? 0.5f : 0.4f), py, frame); // el dintel
    for (int side = 0; side < 2; side++) {
        float hg, tp;
        if (!cave_door_leaf(c, d, side, &hg, &tp)) continue;
        // La hoja: de la bisagra (12 cm de la roca) a la punta, que no llega a tocarla (24 cm).
        Vector3 p0 = wall_point(c, d->room, hg, 0.12f, 0.0f), p1 = wall_point(c, d->room, tp, 0.24f, 0.0f);
        Vector3 u = Vector3Normalize(Vector3Subtract(p1, p0)), nr = { -u.z, 0.0f, u.x };
        float wl = Vector3Distance(p0, p1), yaw = atan2f(u.x, u.z);
        if ((r->x - p0.x) * nr.x + (r->z - p0.z) * nr.z < 0.0f) nr = Vector3Negate(nr); // hacia la sala
        if (g_room_fire[d->room]) { // la luz del fuego de la sala, sobre la roca detras de la hoja
            float fl = 0.78f + 0.22f * sinf(time * 9.0f + (float)side * 1.7f) * sinf(time * 5.3f + (float)i);
            Color glow = { 255, 150, 70, (unsigned char)(185.0f * fl) }, edge = { 255, 150, 70, 0 };
            Vector3 q0 = wall_point(c, d->room, hg, 0.05f, 0.05f), q1 = wall_point(c, d->room, tp, 0.05f, 0.05f);
            Vector3 q2 = { q1.x, q1.y + h - 0.15f, q1.z }, q3 = { q0.x, q0.y + h - 0.15f, q0.z };
            Vector3 qm = Vector3Lerp(Vector3Lerp(q0, q1, 0.5f), Vector3Lerp(q3, q2, 0.5f), 0.5f);
            rlDrawRenderBatchActive();
            rlDisableDepthMask();
            BeginBlendMode(BLEND_ADDITIVE);
            rlBegin(RL_TRIANGLES); // un abanico desde el medio, que se apaga hacia los bordes
            Vector3 ring[4] = { q0, q1, q2, q3 };
            for (int k = 0; k < 4; k++) vtx(qm, glow), vtx(ring[k], edge), vtx(ring[(k + 1) & 3], edge);
            rlEnd();
            EndBlendMode();
            rlDrawRenderBatchActive();
            rlEnableDepthMask();
        }
        // Las tablas, de unos 21 cm, con una rendija de 2,5 cm entre una y otra; arriba, desparejas (menos en el imperio).
        int np = (int)(wl / 0.21f + 0.5f);
        np = np < 4 ? 4 : np;
        float pw = wl / (float)np;
        for (int k = 0; k < np; k++) {
            float th = h - (empire ? 0.0f : 0.07f * hash01(i * 7 + side, k)), cx = ((float)k + 0.5f) * pw;
            Color pc = ColorBrightness(wood, (hash01(k + 3, i + side) - 0.5f) * 0.22f);
            cs_box((Vector3){ p0.x + u.x * cx, p0.y + th * 0.5f, p0.z + u.z * cx }, 0.05f, th, pw - 0.025f, yaw, pc);
        }
        // Del lado de la sala: los travesaños y la riostra, que sube desde abajo junto a la bisagra.
        float yb[2] = { 0.34f, h - 0.38f }, f = 0.05f;
        for (int b = 0; b < 2; b++)
            cs_box((Vector3){ p0.x + u.x * wl * 0.5f + nr.x * f, p0.y + yb[b], p0.z + u.z * wl * 0.5f + nr.z * f }, 0.045f, 0.17f, wl - 0.1f, yaw, dark);
        Vector3 b0 = { p0.x + u.x * 0.16f + nr.x * f, p0.y + yb[0] + 0.09f, p0.z + u.z * 0.16f + nr.z * f };
        Vector3 b1 = { p0.x + u.x * (wl - 0.16f) + nr.x * f, p0.y + yb[1] - 0.09f, p0.z + u.z * (wl - 0.16f) + nr.z * f };
        cs_solid(b0, b1, 0.04f, 0.04f, 4, dark, false, 3);
        // Los herrajes: las bisagras largas sobre los travesaños (en la tribu, una atadura de cuero en cada cruce).
        for (int b = 0; b < 2; b++) {
            float sl = tribe ? 0.1f : wl * 0.6f, at = tribe ? wl * 0.5f : sl * 0.5f;
            Vector3 sc = { p0.x + u.x * at + nr.x * (f + 0.03f), p0.y + yb[b], p0.z + u.z * at + nr.z * (f + 0.03f) };
            cs_box(sc, 0.014f, tribe ? 0.24f : 0.075f, sl, yaw, strap);
            cs_solid((Vector3){ p0.x, p0.y + yb[b] - 0.07f, p0.z }, (Vector3){ p0.x, p0.y + yb[b] + 0.07f, p0.z }, 0.035f, 0.035f, 6, strap, false, 3); // el gozne
            for (int q = 0; empire && q < 4; q++) { // los clavos de bronce
                float qx = 0.1f + (float)q * (sl - 0.16f) / 3.0f;
                cs_box((Vector3){ p0.x + u.x * qx + nr.x * (f + 0.05f), p0.y + yb[b], p0.z + u.z * qx + nr.z * (f + 0.05f) }, 0.025f, 0.035f, 0.035f, yaw, bronze);
            }
        }
        // La argolla, cerca de la punta, colgada de su clavo.
        Vector3 rc = { p0.x + u.x * (wl - 0.17f) + nr.x * 0.06f, p0.y + 1.0f, p0.z + u.z * (wl - 0.17f) + nr.z * 0.06f };
        Color rcol = empire ? bronze : iron;
        for (int k = 0; k < 8; k++) {
            float a0 = (float)k * PI / 4.0f, a1 = a0 + PI / 4.0f, rr = 0.075f;
            Vector3 e0 = { rc.x + u.x * sinf(a0) * rr, rc.y - (1.0f - cosf(a0)) * rr, rc.z + u.z * sinf(a0) * rr };
            Vector3 e1 = { rc.x + u.x * sinf(a1) * rr, rc.y - (1.0f - cosf(a1)) * rr, rc.z + u.z * sinf(a1) * rr };
            cs_solid(e0, e1, 0.013f, 0.013f, 4, rcol, false, 0);
        }
        cs_box((Vector3){ rc.x - nr.x * 0.01f, rc.y + 0.01f, rc.z - nr.z * 0.01f }, 0.03f, 0.05f, 0.05f, yaw, rcol);
    }
}

static void draw_decor(const Cave *c, const CaveDecor *d, int i, float world_time, float time) {
    Vector3 at = { d->x, d->y, d->z };
    int kind = c->kind;
    Region rg = (Region)c->region;
    switch (d->kind) {
    case CDEC_ROCK:
    case CDEC_STALAGMITES:
    case CDEC_RUBBLE:
    case CDEC_CRATES:
    case CDEC_SACKS:
    case CDEC_STELE: {
        Color tint = cs_shade(WHITE, (Vector3){ d->x, d->y + fminf(d->size, 1.6f) * 0.5f, d->z });
        vc_draw(decor_model(d->kind), rg, d->variant, at, d->yaw, d->size, tint);
        break;
    }
    case CDEC_STALACTITES: { // de la boveda, tal como esta sobre ese punto del suelo
        float top = cave_rock_above(c, d->x, d->z, d->room, d->y) + 0.3f;
        vc_draw(VC_STALACTITES, rg, d->variant, (Vector3){ d->x, top, d->z }, d->yaw, d->size, cs_shade(WHITE, (Vector3){ d->x, top - d->size * 0.6f, d->z }));
        break;
    }
    case CDEC_PILLAR: { // del suelo a la boveda (mas baja junto a la pared): se estira a lo alto
        float h = cave_rock_above(c, d->x, d->z, d->room, d->y) - d->y + 0.5f;
        vc_draw_scaled(VC_PILLAR, rg, d->variant, (Vector3){ d->x, d->y - 0.1f, d->z }, d->yaw, d->size, h, cs_shade(WHITE, (Vector3){ d->x, d->y + 1.6f, d->z }));
        break;
    }
    case CDEC_POOL: { // el borde mojado, el agua en el medio y el reflejo (en el lago de las fieras, la luz que baja)
        bool green = kind == CAVE_ABANDONED;
        float r = d->size * 0.5f;
        Color deep = green ? (Color){ 16, 34, 26, 255 } : (Color){ 14, 36, 50, 255 }, shore = green ? (Color){ 54, 80, 56, 255 } : (Color){ 44, 78, 92, 255 };
        cs_blob((Vector3){ at.x, at.y + 0.018f, at.z }, r * 1.12f, i * 7 + 1, (Color){ 46, 52, 54, 255 }, (Color){ 58, 62, 62, 255 }, true);
        cs_blob((Vector3){ at.x, at.y + 0.03f, at.z }, r, i * 7 + 2, deep, shore, true);
        if (d->blocks) { // el lago (C6): lo hondo, casi negro, y lo que cuelga encima, en su agua
            cs_blob((Vector3){ at.x, at.y + 0.033f, at.z }, r * 0.55f, i * 7 + 3, (Color){ 6, 18, 28, 255 }, deep, true);
            rlDrawRenderBatchActive();
            rlDisableDepthMask();
            lake_reflections(c, d, time);
            rlDrawRenderBatchActive();
            rlEnableDepthMask();
        } else
            cs_blob((Vector3){ at.x + r * 0.2f, at.y + 0.034f, at.z - r * 0.15f }, r * 0.5f, i * 7 + 3,
                    green ? (Color){ 110, 150, 120, 255 } : (Color){ 112, 156, 172, 255 }, deep, true);
        break;
    }
    case CDEC_BONES: { // la osamenta de la guarida: huesos largos tirados, un costillar y un craneo o dos (cs_skull)
        Color bone = (Color){ 214, 204, 180, 255 };
        float spread = d->size * 0.45f, ry = hash01(i, 30) * 2.0f * PI;
        for (int k = 0; k < 6; k++) {
            float a = hash01(i, k) * 2.0f * PI, r = spread * hash01(k, i + 3), l = 0.12f + 0.16f * hash01(i + k, 9), b = hash01(k, i) * 2.0f * PI;
            Vector3 p = { at.x + sinf(a) * r, at.y + 0.025f, at.z + cosf(a) * r };
            cs_long_bone((Vector3){ p.x - sinf(b) * l, p.y, p.z - cosf(b) * l }, (Vector3){ p.x + sinf(b) * l, p.y, p.z + cosf(b) * l }, 0.022f, bone);
        }
        cs_ribcage((Vector3){ at.x - sinf(ry) * spread * 0.4f, at.y + 0.02f, at.z - cosf(ry) * spread * 0.4f }, ry, 1.2f, bone);
        for (int k = 0; k < 1 + (d->variant & 1); k++) {
            Vector3 p = { at.x + (hash01(i, 20 + k) - 0.5f) * spread, at.y, at.z + (hash01(20 + k, i) - 0.5f) * spread };
            cs_skull(p, hash01(i, 40 + k) * 2.0f * PI, 1.25f, k ? mixc(bone, BLACK, 0.08f) : bone);
        }
        break;
    }
    case CDEC_MOSS:
        if (kind == CAVE_ANIMAL) { // hongos que brillan (se ven sin luz): la mancha oscura y los sombreritos
            cs_blob((Vector3){ at.x, at.y + 0.02f, at.z }, d->size * 0.5f, i * 5, (Color){ 34, 42, 36, 255 }, (Color){ 40, 46, 42, 255 }, true);
            float pulse = 0.85f + 0.15f * sinf(time * 1.3f + (float)i);
            for (int k = 0; k < 9; k++) {
                float a = hash01(i, k + 40) * 2.0f * PI, r = d->size * 0.42f * hash01(k + 40, i);
                Vector3 p = { at.x + sinf(a) * r, at.y + 0.04f + 0.03f * hash01(i, k), at.z + cosf(a) * r };
                DrawSphereEx(p, 0.035f + 0.02f * hash01(k, i + 1), 4, 5,
                             (Color){ (unsigned char)(70 * pulse), (unsigned char)(220 * pulse), (unsigned char)(196 * pulse), 255 });
            }
        } else { // musgo: dos manchas verdes
            cs_blob((Vector3){ at.x, at.y + 0.02f, at.z }, d->size * 0.5f, i * 5, (Color){ 64, 92, 46, 255 }, (Color){ 58, 78, 48, 255 }, true);
            cs_blob((Vector3){ at.x + d->size * 0.12f, at.y + 0.026f, at.z - d->size * 0.1f }, d->size * 0.28f, i * 5 + 1, (Color){ 84, 116, 58, 255 },
                 (Color){ 70, 98, 52, 255 }, true);
        }
        break;
    case CDEC_BEDROLL: { // el colchon, la manta encima y la cabecera (enrollada)
        bool felt = kind == CAVE_TRIBE;
        static const Color TRIBE_BLANKET[4] = { { 146, 50, 38, 255 }, { 48, 66, 112, 255 }, { 178, 128, 60, 255 }, { 120, 44, 52, 255 } };
        // Los de los forajidos (las referencias: «straw bedrolls and grey wool blankets»): un colchon de arpillera relleno de
        // paja, chato, sobre un bastidor bajo de madera, con una manta de lana gris. Eran de lona casi blanca y abultados:
        // con la luz del fuego se veian como panes amarillos.
        static const Color BANDIT_BLANKET[4] = { { 112, 108, 102, 255 }, { 92, 88, 84, 255 }, { 128, 120, 108, 255 }, { 104, 92, 80, 255 } };
        Color mat = felt ? (Color){ 186, 172, 148, 255 } : (Color){ 120, 102, 76, 255 }, blanket = felt ? TRIBE_BLANKET[d->variant] : BANDIT_BLANKET[d->variant];
        if (!felt) { // el bastidor bajo, el colchon, la manta que lo tapa casi entero y la almohada
            float fx = sinf(d->yaw), fz = cosf(d->yaw), l = d->size;
            box_at(at, d->yaw, 0.0f, 0.06f, 0.0f, l + 0.1f, 0.12f, 0.92f, (Color){ 92, 64, 42, 255 });
            cs_ellipsoid((Vector3){ at.x, at.y + 0.19f, at.z }, l * 0.5f, 0.085f, 0.44f, d->yaw, mat);
            cs_ellipsoid((Vector3){ at.x - fx * l * 0.1f, at.y + 0.235f, at.z - fz * l * 0.1f }, l * 0.38f, 0.065f, 0.47f, d->yaw, blanket);
            cs_ellipsoid((Vector3){ at.x + fx * (l * 0.5f - 0.22f), at.y + 0.27f, at.z + fz * (l * 0.5f - 0.22f) }, 0.17f, 0.065f, 0.32f, d->yaw,
                         (Color){ 150, 140, 122, 255 });
            break;
        }
        box_at(at, d->yaw, 0.0f, 0.08f, 0.0f, d->size, 0.16f, 0.8f, mat); // los de la tribu: el fieltro, la manta y la cabecera enrollada
        box_at(at, d->yaw, -d->size * 0.12f, 0.19f, 0.0f, d->size * 0.7f, 0.07f, 0.88f, blanket);
        box_at(at, d->yaw, -d->size * 0.12f, 0.12f, 0.43f, d->size * 0.7f, 0.12f, 0.04f, blanket); // el borde que cae a un costado
        float fx = sinf(d->yaw), fz = cosf(d->yaw), hd = d->size * 0.5f - 0.16f;
        Vector3 hp = { at.x + fx * hd, at.y + 0.17f, at.z + fz * hd };
        cs_solid((Vector3){ hp.x - fz * 0.34f, hp.y, hp.z + fx * 0.34f }, (Vector3){ hp.x + fz * 0.34f, hp.y, hp.z - fx * 0.34f }, 0.1f, 0.1f, 6,
                 (Color){ 150, 110, 70, 255 }, false, 3);
        break;
    }
    case CDEC_RUG:
        if (kind == CAVE_TRIBE) { // fieltro con su guarda y un rombo al medio
            static const Color BASE[4] = { { 150, 48, 36, 255 }, { 44, 62, 110, 255 }, { 182, 132, 62, 255 }, { 206, 192, 166, 255 } };
            static const Color TRIM[4] = { { 214, 168, 72, 255 }, { 196, 72, 48, 255 }, { 120, 40, 34, 255 }, { 52, 70, 120, 255 } };
            Color b = BASE[d->variant], t = TRIM[d->variant];
            float l = d->size, w = d->size * 0.62f;
            flat_rect(at, d->yaw, l, w, 0.012f, b);
            flat_rect(at, d->yaw, l * 0.86f, w * 0.78f, 0.016f, t);
            flat_rect(at, d->yaw, l * 0.8f, w * 0.7f, 0.02f, b);
            flat_rect(at, d->yaw + PI * 0.25f, w * 0.42f, w * 0.42f, 0.024f, t);
        } else { // una piel tendida
            cs_blob((Vector3){ at.x, at.y + 0.015f, at.z }, d->size * 0.45f, i * 3, (Color){ 128, 92, 60, 255 }, (Color){ 104, 74, 50, 255 }, true);
            cs_blob((Vector3){ at.x - d->size * 0.1f, at.y + 0.02f, at.z + d->size * 0.08f }, d->size * 0.16f, i * 3 + 1, (Color){ 90, 64, 42, 255 },
                 (Color){ 100, 72, 48, 255 }, true);
        }
        break;
    case CDEC_RACK: { // dos postes, el travesaño y las pieles colgadas
        float fx = sinf(d->yaw), fz = cosf(d->yaw), h = d->size;
        Color wood = cs_shade((Color){ 104, 76, 50, 255 }, (Vector3){ at.x, at.y + h * 0.5f, at.z });
        Vector3 l = { at.x - fx * 0.95f, at.y, at.z - fz * 0.95f }, r = { at.x + fx * 0.95f, at.y, at.z + fz * 0.95f };
        DrawCylinderEx(l, (Vector3){ l.x, l.y + h, l.z }, 0.05f, 0.045f, 5, wood);
        DrawCylinderEx(r, (Vector3){ r.x, r.y + h, r.z }, 0.05f, 0.045f, 5, wood);
        DrawCylinderEx((Vector3){ l.x, l.y + h - 0.1f, l.z }, (Vector3){ r.x, r.y + h - 0.1f, r.z }, 0.04f, 0.04f, 5, wood);
        for (int k = 0; k < 2; k++) {
            float off = k ? 0.42f : -0.42f, len = 0.9f + 0.3f * hash01(i, k);
            box_at(at, d->yaw, off, h - 0.12f - len * 0.5f, 0.0f, 0.7f, len, 0.03f, k ? (Color){ 150, 110, 72, 255 } : (Color){ 128, 92, 60, 255 });
        }
        break;
    }
    case CDEC_LAMP: { // la piedra, el cuenco de barro y la llama (que se ve sin luz)
        DrawCylinder(at, 0.26f, 0.3f, 0.14f, 7, cs_shade((Color){ 112, 104, 96, 255 }, at));
        Vector3 b = { at.x, at.y + 0.14f, at.z };
        DrawCylinderEx(b, (Vector3){ b.x, b.y + 0.07f, b.z }, 0.08f, 0.12f, 7, cs_shade((Color){ 164, 92, 60, 255 }, b));
        float fl = 0.85f + 0.15f * sinf(time * 15.0f + (float)i * 1.3f);
        DrawSphereEx((Vector3){ b.x + 0.06f, b.y + 0.12f, b.z }, 0.045f * fl, 4, 5, (Color){ 255, 170, 70, 255 });
        DrawSphereEx((Vector3){ b.x + 0.06f, b.y + 0.14f, b.z }, 0.022f * fl, 4, 5, (Color){ 255, 236, 180, 255 });
        break;
    }
    case CDEC_POTS: { // vasijas: las del imperio, tinajas altas con su tapa; las demas, ollas con una franja
        int n = kind == CAVE_EMPIRE ? 2 + (d->variant & 1) : 2 + d->variant % 3;
        for (int k = 0; k < n; k++) {
            float a = (float)k * 2.0f * PI / (float)n + d->yaw, r = n > 1 ? d->size * 0.28f : 0.0f;
            Vector3 p = { at.x + sinf(a) * r, at.y, at.z + cosf(a) * r };
            float h = kind == CAVE_EMPIRE ? 0.8f + 0.2f * hash01(i, k) : 0.35f + 0.25f * hash01(i, k), w = kind == CAVE_EMPIRE ? 0.26f : 0.16f + 0.08f * hash01(k, i);
            Color clay = cs_shade(kind == CAVE_EMPIRE ? (Color){ 118, 98, 84, 255 } : (Color){ 140, 82, 58, 255 }, (Vector3){ p.x, p.y + h * 0.5f, p.z });
            DrawCylinderEx(p, (Vector3){ p.x, p.y + h * 0.18f, p.z }, w * 0.5f, w, 7, clay);
            DrawSphereEx((Vector3){ p.x, p.y + h * 0.48f, p.z }, w * 1.08f, 6, 7, clay);
            DrawCylinderEx((Vector3){ p.x, p.y + h * 0.78f, p.z }, (Vector3){ p.x, p.y + h, p.z }, w * 0.5f, w * 0.55f, 7, clay);
            if (kind == CAVE_EMPIRE) DrawCylinder((Vector3){ p.x, p.y + h, p.z }, w * 0.62f, w * 0.62f, 0.04f, 7, cs_shade((Color){ 120, 96, 70, 255 }, p));
            else DrawCylinder((Vector3){ p.x, p.y + h * 0.5f, p.z }, w * 1.1f, w * 1.1f, 0.05f, 7, cs_shade((Color){ 52, 34, 28, 255 }, p));
        }
        break;
    }
    case CDEC_BRAZIER: { // el tripode, el cuenco de bronce y el fuego (las llamas, con las de los fogones)
        float h = d->size;
        Color bronze = cs_shade((Color){ 104, 78, 46, 255 }, (Vector3){ at.x, at.y + h * 0.4f, at.z });
        for (int k = 0; k < 3; k++) {
            float a = (float)k * 2.094f + d->yaw;
            DrawCylinderEx((Vector3){ at.x + sinf(a) * 0.34f, at.y, at.z + cosf(a) * 0.34f }, (Vector3){ at.x + sinf(a) * 0.16f, at.y + h - 0.18f, at.z + cosf(a) * 0.16f },
                           0.03f, 0.03f, 4, bronze);
        }
        DrawCylinderEx((Vector3){ at.x, at.y + h - 0.22f, at.z }, (Vector3){ at.x, at.y + h, at.z }, 0.22f, 0.4f, 9, bronze);
        DrawCylinder((Vector3){ at.x, at.y + h - 0.02f, at.z }, 0.34f, 0.34f, 0.02f, 9, (Color){ 196, 74, 30, 255 }); // las brasas
        hearth_draw_base((Vector3){ at.x, at.y + h - 0.02f, at.z }, 0.5f, 700u + (uint32_t)i, true);
        break;
    }
    case CDEC_PILASTER: { // contra la esquina, de sillares como la pared: el plinto, la columna adosada y el capitel
        const CaveRoom *r = &c->rooms[d->room];
        float a = d->yaw, wr = cave_wall_radius(c, d->room, a), h = d->size;
        Color stone = ColorBrightness(cl_look()->wall, 0.05f), dark = ColorBrightness(cl_look()->wall, -0.12f);
        tex_box(r->x, r->z, d->y, a, wr - 0.3f, 0.6f, 1.1f, 0.0f, 0.6f, dark);
        tex_cyl(r->x, r->z, d->y, a, wr - 0.32f, 0.46f, 0.6f, h - 0.7f, stone);
        tex_box(r->x, r->z, d->y, a, wr - 0.32f, 0.64f, 1.16f, h - 0.7f, h, dark);
        break;
    }
    case CDEC_RUIN_COLUMN: { // en pie, en tambores, rota o con su capitel, el musgo encima y las enredaderas; un tambor caido
        float h = d->size, top = h - ((d->variant & 1) ? 0.55f : 0.0f);
        Color st = { 150, 166, 150, 255 }, dk = { 108, 122, 108, 255 }, moss = { 88, 150, 72, 255 };
        cs_box((Vector3){ at.x, at.y + 0.18f, at.z }, 1.0f, 0.36f, 1.0f, d->yaw, dk); // el plinto y la basa
        cs_solid((Vector3){ at.x, at.y + 0.36f, at.z }, (Vector3){ at.x, at.y + 0.56f, at.z }, 0.52f, 0.46f, 10, st, true, 1);
        int drum = 0;
        for (float y = 0.56f; y < top - 0.05f; y += 0.9f, drum++) { // los tambores, cada uno de su tono, y sus juntas
            float hh = fminf(0.86f, top - y);
            Vector3 b0 = { at.x, at.y + y, at.z }, b1 = { at.x, at.y + y + hh, at.z };
            cs_solid(b0, b1, 0.4f, 0.4f, 10, ColorBrightness(st, (drum & 1) ? -0.06f : 0.03f), true, 0);
            if (y + 0.9f < top - 0.05f) cs_solid(b1, (Vector3){ b1.x, b1.y + 0.04f, b1.z }, 0.37f, 0.37f, 10, dk, false, 0);
        }
        Vector3 tp = { at.x, at.y + top, at.z };
        if (d->variant & 1) { // el capitel tallado y el abaco, con el musgo encima
            cs_solid(tp, (Vector3){ tp.x, tp.y + 0.35f, tp.z }, 0.4f, 0.6f, 10, st, true, 0);
            cs_box((Vector3){ tp.x, tp.y + 0.45f, tp.z }, 1.3f, 0.2f, 1.3f, d->yaw, dk);
            cs_box((Vector3){ tp.x, tp.y + 0.59f, tp.z }, 1.16f, 0.1f, 1.16f, d->yaw + 0.2f, moss);
        } else { // rota: el borde despedazado, con musgo
            cs_solid(tp, (Vector3){ tp.x + 0.1f, tp.y + 0.3f, tp.z }, 0.36f, 0.12f, 7, st, true, 1);
            cs_solid((Vector3){ tp.x, tp.y - 0.04f, tp.z }, (Vector3){ tp.x, tp.y + 0.08f, tp.z }, 0.44f, 0.3f, 9, moss, false, 1);
        }
        Color vine = cs_shade((Color){ 60, 108, 50, 255 }, (Vector3){ at.x, at.y + h * 0.5f, at.z });
        for (int k = 0; k < 5; k++) { // las enredaderas que bajan por el fuste
            float va = hash01(i, k + 50) * 2.0f * PI, len = 0.8f + 1.8f * hash01(k + 50, i);
            Vector3 v0 = { at.x + sinf(va) * 0.42f, at.y + top + 0.3f, at.z + cosf(va) * 0.42f };
            DrawLine3D(v0, (Vector3){ v0.x, v0.y - len, v0.z }, vine);
        }
        if (d->variant & 2) { // un tambor caido al lado, con musgo arriba
            float a2 = d->yaw, ex = cosf(a2) * 0.42f, ez = -sinf(a2) * 0.42f;
            Vector3 dr = { at.x + sinf(a2) * 1.05f, at.y + 0.36f, at.z + cosf(a2) * 1.05f };
            cs_solid((Vector3){ dr.x - ex, dr.y, dr.z - ez }, (Vector3){ dr.x + ex, dr.y, dr.z + ez }, 0.36f, 0.36f, 10, st, true, 3);
            cs_box((Vector3){ dr.x, dr.y + 0.34f, dr.z }, 0.46f, 0.06f, 0.46f, a2, moss);
        }
        break;
    }
    case CDEC_TIMBER: { // el marco de madera contra la roca: dos postes, el dintel y un puntal (como en una mina)
        const CaveRoom *r = &c->rooms[d->room];
        float a = d->yaw, h = d->size, da = 1.05f / r->radius;
        Color wood = { 124, 88, 56, 255 }, dark = { 96, 68, 44, 255 };
        Vector3 p0 = wall_point(c, d->room, a - da, 0.3f, 0.0f), p1 = wall_point(c, d->room, a + da, 0.3f, 0.0f);
        Vector3 t0 = wall_point(c, d->room, a - da, 0.36f, h), t1 = wall_point(c, d->room, a + da, 0.36f, h);
        cs_solid(p0, t0, 0.16f, 0.14f, 6, wood, false, 1);
        cs_solid(p1, t1, 0.16f, 0.14f, 6, wood, false, 1);
        Vector3 dx = Vector3Scale(Vector3Normalize(Vector3Subtract(t1, t0)), 0.3f);
        cs_solid(Vector3Subtract(t0, dx), Vector3Add(t1, dx), 0.15f, 0.15f, 6, dark, false, 3);
        cs_solid((Vector3){ p0.x, p0.y + h * 0.62f, p0.z }, Vector3Lerp(t0, t1, 0.3f), 0.07f, 0.07f, 5, dark, false, 0); // el puntal en diagonal
        break;
    }
    case CDEC_WALL_TORCH: { // en su soporte de hierro (cs_wall_torch) y la llama (las de los fogones: se ve sin luz)
        Vector3 tip = cs_wall_torch(wall_point(c, d->room, d->yaw, 0.03f, 1.85f), -sinf(d->yaw), -cosf(d->yaw), 1.2f, true);
        hearth_add_flame((Vector3){ tip.x, tip.y + 0.02f, tip.z }, 0.42f, 900u + (uint32_t)i);
        (void)time;
        break;
    }
    case CDEC_TAPESTRY: { // un fieltro con su guarda y sus rombos, colgado de una vara
        static const Color BASE[4] = { { 40, 62, 122, 255 }, { 150, 46, 34, 255 }, { 34, 46, 92, 255 }, { 172, 116, 50, 255 } };
        static const Color TRIM[4] = { { 176, 52, 36, 255 }, { 44, 66, 124, 255 }, { 200, 150, 64, 255 }, { 120, 36, 30, 255 } };
        float a = d->yaw, h = d->size, w = h * 0.6f, top = 2.75f;
        Vector3 ctr = wall_point(c, d->room, a, 0.07f, top - h * 0.5f);
        float tx = cosf(a), tz = -sinf(a), nx = -sinf(a) * 0.012f, nz = -cosf(a) * 0.012f; // a lo largo de la pared y hacia adentro
        Color b = BASE[d->variant], t = TRIM[d->variant];
        for (int layer = 0; layer < 4; layer++) {
            float sw = layer == 0 ? 1.0f : layer == 1 ? 0.86f : layer == 2 ? 0.78f : 0.0f, sh = layer == 0 ? 1.0f : layer == 1 ? 0.9f : 0.84f;
            if (layer == 3) break;
            Color col = layer == 1 ? t : b;
            Vector3 q[4];
            for (int k = 0; k < 4; k++) {
                float u = (k == 1 || k == 2 ? 0.5f : -0.5f) * w * sw, v = (k >= 2 ? 0.5f : -0.5f) * h * sh;
                q[k] = (Vector3){ ctr.x + tx * u + nx * (float)layer, ctr.y + v, ctr.z + tz * u + nz * (float)layer };
            }
            Color cq = cs_shade(col, ctr);
            rlBegin(RL_TRIANGLES);
            vtx(q[0], cq), vtx(q[1], cq), vtx(q[2], cq);
            vtx(q[0], cq), vtx(q[2], cq), vtx(q[3], cq);
            rlEnd();
        }
        for (int k = 0; k < 3; k++) { // los rombos
            float cy = ctr.y + (float)(k - 1) * h * 0.26f, rr = w * 0.2f;
            Vector3 m = { ctr.x + nx * 3.5f, cy, ctr.z + nz * 3.5f };
            Vector3 q[4] = { { m.x + tx * rr, m.y, m.z + tz * rr }, { m.x, m.y + rr, m.z }, { m.x - tx * rr, m.y, m.z - tz * rr }, { m.x, m.y - rr, m.z } };
            Color cq = cs_shade(t, m);
            rlBegin(RL_TRIANGLES);
            vtx(q[0], cq), vtx(q[1], cq), vtx(q[2], cq);
            vtx(q[0], cq), vtx(q[2], cq), vtx(q[3], cq);
            rlEnd();
        }
        Vector3 v0 = { ctr.x - tx * w * 0.6f, ctr.y + h * 0.52f, ctr.z - tz * w * 0.6f }, v1 = { ctr.x + tx * w * 0.6f, ctr.y + h * 0.52f, ctr.z + tz * w * 0.6f };
        DrawCylinderEx(v0, v1, 0.03f, 0.03f, 5, cs_shade((Color){ 104, 74, 48, 255 }, v0)); // la vara
        break;
    }
    case CDEC_POST: { // del suelo a la boveda, con franjas pintadas de azul, rojo, ocre y negro
        static const Color BAND[4] = { { 40, 64, 130, 255 }, { 160, 48, 34, 255 }, { 210, 170, 80, 255 }, { 34, 30, 28, 255 } };
        float h = cave_rock_above(c, d->x, d->z, d->room, d->y) - d->y + 0.2f;
        cs_solid(at, (Vector3){ at.x, at.y + h, at.z }, 0.21f, 0.19f, 7, (Color){ 116, 84, 54, 255 }, false, 0);
        for (int k = 0; k < 7; k++) {
            Vector3 b = { at.x, at.y + 0.7f + 0.42f * (float)k, at.z };
            cs_solid(b, (Vector3){ b.x, b.y + 0.13f, b.z }, 0.225f, 0.225f, 7, BAND[(k + d->variant) % 4], false, 0);
        }
        break;
    }
    case CDEC_SPRING: draw_spring(c, d, i, time); break;
    case CDEC_DOOR: draw_door(c, d, i, time); break;
    case CDEC_ARCH: draw_arch(c, d); break;
    default: break; // la luz del agujero va aparte (draw_shafts: transparente, al final)
    }
    (void)world_time;
}

// La luz del agujero de la boveda: el agujero (el cielo), el haz con su polvo y el charco de luz en el suelo. Se suma a lo
// que ya esta dibujado, sin escribir la profundidad.
static void draw_shafts(const Cave *c, float world_time, float time) {
    float day = clock_light(world_time);
    Color sky = { (unsigned char)(30.0f + 200.0f * day), (unsigned char)(38.0f + 196.0f * day), (unsigned char)(60.0f + 176.0f * day), 255 };
    for (int i = 0; i < g_ndecor; i++) {
        const CaveDecor *d = &g_decor[i];
        if (d->kind != CDEC_SHAFT || Vector3Distance(g_eye, (Vector3){ d->x, d->y, d->z }) > CS_VIEW) continue;
        float top = cave_rock_above(c, d->x, d->z, d->room, d->y), r = d->size * 0.5f, tr, tg, tb;
        shaft_tint(c->kind, &tr, &tg, &tb);
        Color tint = { (unsigned char)(255.0f * tr), (unsigned char)(255.0f * tg), (unsigned char)(255.0f * tb), 255 };
        if (c->kind == CAVE_EMPIRE) // el oculo: su anillo de piedra alrededor del cielo
            DrawCylinder((Vector3){ d->x, top - 0.04f, d->z }, r * 0.64f, r * 0.64f, 0.03f, 16, cs_shade(ColorBrightness(cl_look()->vault, -0.25f), (Vector3){ d->x, top, d->z }));
        DrawCylinder((Vector3){ d->x, top - 0.08f, d->z }, r * 0.5f, r * 0.5f, 0.06f, 12, sky); // el agujero
        if (c->kind == CAVE_ABANDONED || c->kind == CAVE_ANIMAL) { // el borde con musgo y las enredaderas que cuelgan
            Color vine = cs_shade(c->kind == CAVE_ABANDONED ? (Color){ 70, 124, 58, 255 } : (Color){ 60, 84, 90, 255 }, (Vector3){ d->x, top - 1.0f, d->z });
            for (int k = 0; k < 14; k++) {
                float a = (float)k * 2.0f * PI / 14.0f + hash01(i, k) * 0.3f, rr = r * (0.48f + 0.06f * hash01(k, i)), len = 0.6f + 2.6f * hash01(i + k, 3);
                Vector3 v0 = { d->x + sinf(a) * rr, top - 0.1f, d->z + cosf(a) * rr };
                DrawLine3D(v0, (Vector3){ v0.x + 0.1f * sinf(a), v0.y - len, v0.z + 0.1f * cosf(a) }, vine);
                if (c->kind == CAVE_ABANDONED) DrawCube((Vector3){ v0.x, v0.y - 0.05f, v0.z }, 0.35f, 0.18f, 0.35f, vine);
            }
        }
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        BeginBlendMode(BLEND_ADDITIVE);
        bool rays = c->kind == CAVE_ABANDONED || c->kind == CAVE_ANIMAL; // las referencias: rayos marcados que bajan abriendose
        float al = (8.0f + 30.0f * day) * (rays ? 2.6f : 1.4f);
        // El haz: planos cruzados, claros en su eje y apagados hacia los bordes (sin cantos), mas claros arriba; en las
        // naturales, tres rayos finos mas, corridos del medio.
        rlBegin(RL_TRIANGLES);
        for (int k = 0; k < (rays ? 6 : 3); k++) {
            bool main = k < 3;
            float a = (float)k * PI / 3.0f + (main ? 0.3f : 0.8f), sx = sinf(a), sz = cosf(a), w = main ? 1.0f : 0.6f;
            float off = main ? 0.0f : r * (0.3f + 0.25f * hash01(i, k)), ox = cosf(a) * off, oz = -sinf(a) * off;
            float rt = r * (main ? 0.45f : 0.14f), rb = r * (main ? 0.9f : 0.3f);
            Color ct = { tint.r, tint.g, tint.b, (unsigned char)(al * w) }, cb = { tint.r, tint.g, tint.b, (unsigned char)(al * 0.35f * w) }, ce = { tint.r, tint.g, tint.b, 0 };
            Vector3 tc = { d->x + ox, top - 0.1f, d->z + oz }, bc = { d->x + ox * 1.7f, d->y + 0.05f, d->z + oz * 1.7f };
            Vector3 t0 = { tc.x - sx * rt, tc.y, tc.z - sz * rt }, t1 = { tc.x + sx * rt, tc.y, tc.z + sz * rt };
            Vector3 b0 = { bc.x - sx * rb, bc.y, bc.z - sz * rb }, b1 = { bc.x + sx * rb, bc.y, bc.z + sz * rb };
            vtx(t0, ce), vtx(b0, ce), vtx(bc, cb);
            vtx(t0, ce), vtx(bc, cb), vtx(tc, ct);
            vtx(tc, ct), vtx(bc, cb), vtx(b1, ce);
            vtx(tc, ct), vtx(b1, ce), vtx(t1, ce);
        }
        rlEnd();
        // En el lago de abajo (C6), el reflejo del haz: una franja clara que va del pie del haz hacia la camara, como la de una
        // lampara en el agua (con la boveda tan alta, el reflejo de las estalactitas cae casi siempre fuera del lago).
        for (int k = 0; k < g_ndecor; k++) {
            const CaveDecor *lk = &g_decor[k];
            if (lk->kind == CDEC_POOL && lk->blocks && lk->room == d->room && hypotf(lk->x - d->x, lk->z - d->z) < lk->size * 0.5f)
                lake_reflection(d->x, d->z, lk->y + 0.05f, top, r * 0.9f, r * 0.3f, lk->y + 0.04f, lk->x, lk->z, lk->size * 0.5f,
                                (Color){ tint.r, tint.g, tint.b, (unsigned char)fminf(255.0f, al * 0.7f) }, time, k);
        }
        cs_blob((Vector3){ d->x, d->y + 0.05f, d->z }, r * 1.05f, i * 11, (Color){ tint.r, tint.g, tint.b, (unsigned char)(al * 1.6f) },
                (Color){ tint.r, tint.g, tint.b, 0 }, false);
        for (int k = 0; k < 14; k++) { // el polvo que baja despacio por el haz
            float u = fmodf(hash01(i, k) + time * (0.012f + 0.01f * hash01(k, i)), 1.0f), a = hash01(i, k + 30) * 2.0f * PI + time * 0.2f;
            float rr = r * 0.7f * hash01(k + 30, i) * (0.5f + u * 0.5f);
            Vector3 p = { d->x + sinf(a) * rr, top - (top - d->y) * u, d->z + cosf(a) * rr };
            DrawCube(p, 0.03f, 0.03f, 0.03f, (Color){ 255, 236, 200, (unsigned char)fminf(255.0f, al * 3.0f) });
        }
        EndBlendMode();
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
    }
}

// ---------------------------------------------------------------- dibujar
// La boca vista desde adentro (C14, la referencia 11). Detras de la abertura del vestibulo, la roca de la boca en sombra y
// el hueco con la forma de un arco natural, de borde desparejo: de dia, encandilado (casi blanco, mas calido abajo y en
// los bordes); de noche, el azul oscuro del cielo. La luz que entra, en draw_mouth_light.
#define MOUTH_PTS 22
static void mouth_outline(Vector2 *p) { // del pie izquierdo al derecho: el lado, el arco y el otro lado
    p[0] = (Vector2){ -1.95f, -0.4f };
    for (int k = 0; k <= MOUTH_PTS - 3; k++) {
        float th = PI - (float)k * PI / (float)(MOUTH_PTS - 3), n = k > 0 && k < MOUTH_PTS - 3 ? 1.0f + 0.08f * (hash01(k, 31) - 0.5f) : 1.0f;
        p[1 + k] = (Vector2){ 1.95f * cosf(th) * n, 1.35f + 1.45f * sinf(th) * n };
    }
    p[MOUTH_PTS - 1] = (Vector2){ 1.95f, -0.4f };
}

static void draw_mouth(float world_time) {
    float day = clock_light(world_time);
    Color rock = mixc((Color){ 8, 8, 11, 255 }, (Color){ 44, 37, 33, 255 }, day), rock_top = mixc(rock, (Color){ 7, 6, 6, 255 }, 0.6f);
    Color core = mixc((Color){ 30, 40, 72, 255 }, (Color){ 254, 249, 243, 255 }, day), edge = mixc((Color){ 14, 20, 40, 255 }, (Color){ 236, 194, 155, 255 }, day);
    Color low = mixc((Color){ 12, 14, 22, 255 }, (Color){ 228, 190, 148, 255 }, day); // abajo, el suelo de afuera
    rlBegin(RL_TRIANGLES);
    Vector3 a = { -2.8f, -0.4f, -0.97f }, b = { 2.8f, -0.4f, -0.97f }, cc = { 2.8f, 3.4f, -0.97f }, d = { -2.8f, 3.4f, -0.97f };
    vtx(a, rock), vtx(b, rock), vtx(cc, rock_top);
    vtx(a, rock), vtx(cc, rock_top), vtx(d, rock_top);
    Vector2 p[MOUTH_PTS];
    mouth_outline(p);
    Vector3 ctr = { 0.0f, 1.1f, -0.95f };
    for (int k = 0; k < MOUTH_PTS; k++) { // el abanico, cerrado por abajo (del pie derecho al izquierdo)
        int k1 = (k + 1) % MOUTH_PTS;
        Vector3 p0 = { p[k].x, p[k].y, -0.95f }, p1 = { p[k1].x, p[k1].y, -0.95f };
        vtx(ctr, core), vtx(p0, p[k].y < 0.4f ? low : edge), vtx(p1, p[k1].y < 0.4f ? low : edge);
    }
    rlEnd();
}

// La luz que entra por la boca (C14), sumada a lo dibujado y sin escribir la profundidad (el jugador, que se dibuja
// despues, queda delante): el resplandor que se come los bordes de la abertura, unos rayos que bajan hasta el suelo del
// vestibulo, el charco de luz y, de dia, el polvo que flota en ella. De noche, la luna: apenas un azul.
static void draw_mouth_light(float world_time, float time) {
    if (Vector3Distance(g_eye, (Vector3){ 0.0f, 1.2f, 0.5f }) > CS_VIEW) return;
    // Se ve desde adentro: con la camara en la boca (al entrar, mirando hacia adentro), el resplandor le quedaria delante y
    // lavaria todo; se enciende a medida que la camara entra al vestibulo.
    float inside = (g_cam.z - 1.0f) / 1.5f;
    inside = inside < 0.0f ? 0.0f : inside > 1.0f ? 1.0f : inside;
    if (inside <= 0.0f) return;
    float day = clock_light(world_time);
    Color tint = mixc((Color){ 110, 140, 255, 255 }, (Color){ 255, 232, 196, 255 }, day);
    float glow = (16.0f + 120.0f * day) * inside, ray = (8.0f + 52.0f * day) * inside;
    day *= inside; // el polvo, igual
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ADDITIVE);
    rlBegin(RL_TRIANGLES);
    // El resplandor: un abanico delante de la abertura, que se apaga hacia afuera.
    Vector3 gc = { 0.0f, 1.25f, 0.7f };
    Color gi = { tint.r, tint.g, tint.b, (unsigned char)glow }, go = { tint.r, tint.g, tint.b, 0 };
    for (int k = 0; k < 20; k++) {
        float a0 = (float)k * 2.0f * PI / 20.0f, a1 = (float)(k + 1) * 2.0f * PI / 20.0f;
        Vector3 e0 = { gc.x + cosf(a0) * 2.7f, gc.y + sinf(a0) * 2.1f, gc.z }, e1 = { gc.x + cosf(a1) * 2.7f, gc.y + sinf(a1) * 2.1f, gc.z };
        vtx(gc, gi), vtx(e0, go), vtx(e1, go);
    }
    // Los rayos: del alto de la abertura hacia adentro y abajo, mas anchos al bajar; claros en su eje, sin cantos.
    for (int r = 0; r < 5; r++) {
        float x0 = -1.25f + 0.62f * (float)r + 0.2f * (hash01(r, 5) - 0.5f), w0 = 0.16f + 0.14f * hash01(r, 6), w1 = 0.5f + 0.4f * hash01(r, 7);
        float x1 = x0 * 1.3f + 0.3f * (hash01(r, 8) - 0.5f), z1 = 3.2f + 0.9f * hash01(r, 9), y0 = 2.3f + 0.4f * hash01(r, 10);
        float al = ray * (0.65f + 0.35f * sinf(time * 0.37f + (float)r * 1.9f)); // el aire que se mueve
        Color ct = { tint.r, tint.g, tint.b, (unsigned char)al }, cb = { tint.r, tint.g, tint.b, (unsigned char)(al * 0.25f) }, ce = go;
        Vector3 tc = { x0, y0, -0.5f }, t0 = { x0 - w0, y0, -0.5f }, t1 = { x0 + w0, y0, -0.5f };
        Vector3 bc = { x1, 0.04f, z1 }, b0 = { x1 - w1, 0.04f, z1 }, b1 = { x1 + w1, 0.04f, z1 };
        vtx(t0, ce), vtx(b0, ce), vtx(bc, cb);
        vtx(t0, ce), vtx(bc, cb), vtx(tc, ct);
        vtx(tc, ct), vtx(bc, cb), vtx(b1, ce);
        vtx(tc, ct), vtx(b1, ce), vtx(t1, ce);
    }
    rlEnd();
    // El charco de luz en el suelo del vestibulo, delante de la boca.
    cs_blob((Vector3){ 0.0f, 0.035f, 1.4f }, 2.0f, 77, (Color){ tint.r, tint.g, tint.b, (unsigned char)(ray * 1.4f) }, go, false);
    for (int k = 0; k < 28 && day > 0.05f; k++) { // el polvo, que flota despacio y brilla al cruzar la luz
        float u = fmodf(hash01(k, 40) + time * (0.008f + 0.008f * hash01(k, 41)), 1.0f);
        Vector3 p = { -1.6f + 3.2f * hash01(k, 42) + 0.15f * sinf(time * 0.3f + (float)k), 0.3f + 2.2f * (1.0f - u), -0.2f + 3.0f * hash01(k, 43) };
        float tw = 0.5f + 0.5f * sinf(time * 1.3f + (float)k * 2.1f);
        DrawCube(p, 0.02f, 0.02f, 0.02f, (Color){ 255, 240, 210, (unsigned char)(110.0f * day * tw) });
    }
    EndBlendMode();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

// ---------------------------------------------------------------- el humo y la niebla (D3)
static Vector3 g_cam_right, g_cam_up; // los ejes de la camara de este cuadro (para lo que se dibuja de frente)

static float smooth01(float x) {
    x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x;
    return x * x * (3.0f - 2.0f * x);
}

// Una mancha translucida de frente a la camara: el centro con su color y el borde transparente.
static void soft_disc(Vector3 c, float r, Color in) {
    enum { N = 10 };
    Color out = { in.r, in.g, in.b, 0 };
    rlBegin(RL_TRIANGLES);
    for (int k = 0; k < N; k++) {
        float a0 = (float)k * 2.0f * PI / (float)N, a1 = (float)(k + 1) * 2.0f * PI / (float)N;
        Vector3 p0 = Vector3Add(c, Vector3Add(Vector3Scale(g_cam_right, cosf(a0) * r), Vector3Scale(g_cam_up, sinf(a0) * r)));
        Vector3 p1 = Vector3Add(c, Vector3Add(Vector3Scale(g_cam_right, cosf(a1) * r), Vector3Scale(g_cam_up, sinf(a1) * r)));
        vtx(c, in), vtx(p0, out), vtx(p1, out);
    }
    rlEnd();
}

// Las volutas de una llama: suben despacio, crecen y se aclaran; bajo la boveda se abren y se pierden. Sin estado: cada
// una sale del reloj (su edad), como las gotas.
static void smoke_from(const Cave *c, Vector3 at, int room, float time, int seed, float strength) {
    if (Vector3Distance(g_eye, at) > 30.0f) return;
    float top = cave_rock_above(c, at.x, at.z, room, c->rooms[room].floor_y) - 0.5f;
    for (int k = 0; k < 6; k++) {
        float life = 6.0f + 3.0f * hash01(seed, k), age = fmodf(time + life * (float)k / 6.0f + 7.0f * hash01(k, seed), life), u = age / life;
        float y = at.y + age * (0.55f + 0.2f * hash01(seed + 1, k)), spread = 0.0f;
        if (y > top) spread = (y - top) * 0.8f, y = top;
        float ang = hash01(seed + 2, k) * 2.0f * PI + age * 0.3f;
        Vector3 p = { at.x + sinf(ang) * (0.15f * age + spread) + 0.25f * sinf(time * 0.4f + (float)k), y, at.z + cosf(ang) * (0.15f * age + spread) };
        float alpha = fminf(200.0f, strength * 115.0f * smooth01(u / 0.15f) * (1.0f - smooth01((u - 0.5f) / 0.5f)));
        Color col = cs_shade((Color){ 120, 112, 104, 255 }, p);
        soft_disc(p, 0.3f + 1.1f * u, (Color){ col.r, col.g, col.b, (unsigned char)alpha });
    }
}

// La niebla de las salas hondas de las de fieras y de las abandonadas: manchas chatas a ras del suelo de la Cisterna que
// se mueven despacio y se abren alrededor del jugador.
static void draw_fog(const Cave *c, float time) {
    if (c->kind > CAVE_ABANDONED) return;
    const CaveRoom *r = &c->rooms[0];
    if (Vector3Distance(g_eye, (Vector3){ r->x, r->floor_y, r->z }) > r->radius + CS_VIEW * 0.5f) return;
    Color base = c->kind == CAVE_ANIMAL ? (Color){ 124, 146, 164, 255 } : (Color){ 112, 142, 112, 255 };
    for (int k = 0; k < 12; k++) {
        float a = hash01(k, 61) * 2.0f * PI + time * 0.01f * (hash01(k, 62) - 0.5f), d = r->radius * 0.8f * sqrtf(hash01(k, 63));
        float rad = 3.0f + 2.5f * hash01(k, 64), h = 0.15f + 0.3f * hash01(k, 65);
        Vector3 cen = { r->x + sinf(a) * d + 0.6f * sinf(time * 0.07f + (float)k), r->floor_y + h, r->z + cosf(a) * d };
        enum { N = 12 };
        Vector3 rim[N];
        Color rc[N];
        for (int i = 0; i < N; i++) {
            float aa = (float)i * 2.0f * PI / (float)N, rr = rad * (0.75f + 0.3f * hash01(k * 31 + i, 66));
            rim[i] = (Vector3){ cen.x + sinf(aa) * rr, cen.y, cen.z + cosf(aa) * rr };
            Color cl = cs_shade(base, rim[i]);
            float near = hypotf(rim[i].x - g_eye.x, rim[i].z - g_eye.z);
            rc[i] = (Color){ cl.r, cl.g, cl.b, (unsigned char)(45.0f * smooth01((near - 1.0f) / 2.5f)) };
        }
        Color cc = cs_shade(base, cen);
        float near = hypotf(cen.x - g_eye.x, cen.z - g_eye.z);
        cc.a = (unsigned char)(115.0f * smooth01((near - 1.0f) / 2.5f)); // alrededor del jugador, se abre
        rlBegin(RL_TRIANGLES);
        for (int i = 0; i < N; i++) vtx(cen, cc), vtx(rim[i], rc[i]), vtx(rim[(i + 1) % N], rc[(i + 1) % N]);
        rlEnd();
    }
}

static void draw_smoke_and_fog(const Cave *c, uint64_t done, float time) {
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    for (int i = 0; i < c->object_count; i++) { // las antorchas y los fogones encendidos
        const CaveObject *o = &c->objects[i];
        if (!cs_object_lit(c, done, i)) continue;
        float x, y, z, yaw;
        cave_object_at(c, i, &x, &y, &z, &yaw);
        Vector3 at = o->kind == COBJ_TORCH ? (Vector3){ x + sinf(yaw) * 0.22f, y + 0.45f, z + cosf(yaw) * 0.22f } : (Vector3){ x, y + 0.9f, z };
        smoke_from(c, at, o->room, time, 200 + i, o->kind == COBJ_FIRE ? 1.6f : 0.8f);
    }
    for (int i = 0; i < g_ndecor; i++) { // las de la pared, los braseros y las lamparas
        const CaveDecor *d = &g_decor[i];
        if (d->kind == CDEC_WALL_TORCH) smoke_from(c, wall_point(c, d->room, d->yaw, 0.45f, 2.35f), d->room, time, 400 + i, 0.8f);
        else if (d->kind == CDEC_BRAZIER) smoke_from(c, (Vector3){ d->x, d->y + d->size + 0.5f, d->z }, d->room, time, 400 + i, 1.0f);
        else if (d->kind == CDEC_LAMP) smoke_from(c, (Vector3){ d->x, d->y + 0.55f, d->z }, d->room, time, 400 + i, 0.4f);
    }
    draw_fog(c, time);
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

// ---------------------------------------------------------------- lo verde de la boca (D4)
// Donde llega la luz de afuera (el vestibulo y el primer tramo de los pasillos que salen de el): helechos y musgo al pie
// de la roca y raices que cuelgan; en las abandonadas, enredaderas con sus hojas. Mas cerca de la boca, mas. Sale de la
// cueva y del azar de cada lugar, sin decorado nuevo; con la luz de donde esta (de noche, apenas se ve).
static void fern(Vector3 b, float yaw, float s, int seed) {
    const Color dk = { 46, 88, 40, 255 }, lt = { 96, 146, 68, 255 };
    Color c0 = cs_shade(dk, b), c1 = cs_shade(lt, (Vector3){ b.x, b.y + 0.3f * s, b.z });
    rlBegin(RL_TRIANGLES);
    for (int k = 0; k < 6; k++) { // las hojas en abanico, arqueadas hacia afuera
        float a = yaw + ((float)k - 2.5f) * 0.42f + 0.2f * (hash01(seed, k) - 0.5f), len = s * (0.5f + 0.35f * hash01(k, seed)), w = 0.06f * s;
        Vector3 d = { sinf(a), 0.0f, cosf(a) }, n = { cosf(a) * w, 0.0f, -sinf(a) * w };
        Vector3 mid = { b.x + d.x * len * 0.5f, b.y + len * 0.55f, b.z + d.z * len * 0.5f }, tip = { b.x + d.x * len, b.y + len * 0.22f, b.z + d.z * len };
        Vector3 ml = Vector3Add(mid, n), mr = Vector3Subtract(mid, n);
        vtx(b, c0), vtx(ml, c0), vtx(mr, c0);
        vtx(ml, c1), vtx(tip, c1), vtx(mr, c1);
    }
    rlEnd();
}

static void draw_mouth_green(const Cave *c) {
    if (Vector3Distance(g_eye, (Vector3){ 0.0f, 1.0f, CAVE_VEST_Z }) > CS_VIEW) return;
    bool ruin = c->kind == CAVE_ABANDONED;
    float few = c->kind == CAVE_EMPIRE ? 0.35f : 1.0f; // en la piedra labrada del imperio, menos
    const Color moss_in = { 52, 86, 44, 255 }, moss_out = { 70, 96, 54, 255 };
    for (int k = 0; k < 20; k++) { // al pie de la pared del vestibulo, menos donde se abre (la boca y los pasillos)
        float a = (float)k * 2.0f * PI / 20.0f + 0.12f * hash01(k, 70), wr = cave_wall_radius(c, CAVE_VESTIBULE, a);
        float x = sinf(a) * (wr - 0.35f), z = CAVE_VEST_Z + cosf(a) * (wr - 0.35f);
        if (cave_door_at(c, CAVE_VESTIBULE, a) || z < 0.8f) continue;
        if (hash01(k, 71) > few * (1.15f - smooth01((z - 0.6f) / 5.0f))) continue; // mas cerca de la boca, mas
        cs_blob((Vector3){ x + 0.1f * sinf(a), 0.02f, z + 0.1f * cosf(a) }, 0.45f + 0.35f * hash01(k, 73), k * 5 + 1, moss_in, moss_out, true);
        fern((Vector3){ x, 0.0f, z }, atan2f(-sinf(a), -cosf(a)), 0.8f + 0.5f * hash01(k, 72), k);
    }
    for (int k = 0; k < 16; k++) { // lo que cuelga de la roca, cerca de la boca
        float x = -2.0f + 4.0f * hash01(k, 81), z = 0.7f + 3.4f * hash01(k, 82) * hash01(k, 83), fy = 0.0f;
        int where = 0;
        if (hash01(k, 84) > few || !cave_floor(c, x, z, &fy, &where)) continue;
        float top = cave_rock_above(c, x, z, where, fy) + 0.05f, len = ruin ? 1.0f + 1.5f * hash01(k, 85) : 0.3f + 0.9f * hash01(k, 85);
        Color col = cs_shade(ruin ? (Color){ 60, 100, 48, 255 } : (Color){ 96, 72, 50, 255 }, (Vector3){ x, top - len * 0.5f, z });
        for (int s = 0; s < 3; s++) {
            float ox = 0.09f * ((float)s - 1.0f) + 0.04f * hash01(k * 3 + s, 86), l = len * (0.55f + 0.45f * hash01(s, k));
            Vector3 p0 = { x + ox, top, z + 0.05f * (float)s }, p1 = { p0.x + 0.06f * sinf((float)(k + s)), top - l * 0.5f, p0.z + 0.04f }, p2 = { p0.x - 0.03f, top - l, p0.z };
            DrawLine3D(p0, p1, col), DrawLine3D(p1, p2, col);
            if (ruin) // las hojas de la enredadera
                for (int h = 1; h <= 3; h++) {
                    Vector3 q = Vector3Lerp(p0, p2, (float)h / 3.5f);
                    cs_box(q, 0.09f, 0.03f, 0.07f, (float)(h + k), (Color){ 70, 120, 56, 255 });
                }
        }
    }
    for (int kc = 0; kc < c->corridor_count; kc++) { // el primer tramo de los pasillos que salen del vestibulo
        const CaveCorridor *cr = &c->corridors[kc];
        if (cr->from != CAVE_MOUTH) continue;
        for (int j = 0; j < 4; j++) {
            float x, z, y, dx, dz;
            cave_corridor_at(c, kc, (0.8f + 1.1f * (float)j) / cr->length, &x, &z, &y, &dx, &dz);
            for (int side = 0; side < 2; side++) {
                float sg = side ? -1.0f : 1.0f;
                if (hash01(kc * 10 + j, 90 + side) > few * (0.7f - 0.15f * (float)j)) continue;
                Vector3 b = { x - dz * sg * (WALL_HALF - 0.25f), y, z + dx * sg * (WALL_HALF - 0.25f) };
                fern(b, atan2f(dz * sg, -dx * sg), 0.7f + 0.4f * hash01(kc + j, side), kc * 31 + j * 2 + side);
            }
        }
    }
}

// Los murcielagos (D2): la colonia colgada de la boveda (cabeza abajo, con las alas plegadas, del color de la roca a
// oscuras). La antorcha encendida a menos de 8 m, o correr a menos de 6, los espanta: despegan, dan vueltas por la sala
// a distinta altura y velocidad, con las alas que baten, y a los BATS_FLIGHT segundos vuelven a colgarse; colgados, no se
// los espanta de nuevo hasta 6 s despues. Lo que vuelan sale del reloj, sin estado por murcielago.
#define BATS_N 20
#define BATS_FLIGHT 22.0f

static void draw_bats(const Cave *c, float time) {
    g_bat_fly = false;
    const CaveDecor *col = NULL;
    for (int i = 0; i < g_ndecor && !col; i++)
        if (g_decor[i].kind == CDEC_BATS) col = &g_decor[i];
    if (!col) return;
    const CaveRoom *r = &c->rooms[col->room];
    float dt = GetFrameTime(), near = hypotf(g_eye.x - col->x, g_eye.z - col->z);
    bool scare = (g_torch && near < 8.0f) || (g_eye_speed > 4.0f && near < 6.0f);
    g_bat_t += dt > 0.0f && dt < 0.5f ? dt : 0.0f;
    if (g_bat_state == 0 && scare && g_bat_t > 6.0f) g_bat_state = 1, g_bat_t = 0.0f;
    else if (g_bat_state == 1 && g_bat_t > BATS_FLIGHT) g_bat_state = 0, g_bat_t = 0.0f;
    // Donde se los oye (D11): en medio de su ronda, entre la colonia y quien los espanto, mientras vuelan.
    g_bat_at = (Vector3){ col->x + (g_eye.x - col->x) * 0.4f, r->floor_y + 4.0f, col->z + (g_eye.z - col->z) * 0.4f };
    g_bat_fly = g_bat_state == 1 && g_bat_t < BATS_FLIGHT - 2.5f;
    if (Vector3Distance(g_eye, (Vector3){ col->x, col->y, col->z }) > CS_VIEW) return;
    const Color fur = { 52, 40, 34, 255 }, skin = { 36, 28, 26, 255 };
    for (int k = 0; k < BATS_N; k++) {
        float ra = hash01(k, 11) * 2.0f * PI, rr = col->size * 0.4f * sqrtf(hash01(k, 12)), t = g_bat_t;
        Vector3 roost = { col->x + sinf(ra) * rr, 0.0f, col->z + cosf(ra) * rr }, p;
        roost.y = cave_rock_above(c, roost.x, roost.z, col->room, col->y) - 0.07f;
        float w = g_bat_state ? smooth01(t / 1.5f) * (1.0f - smooth01((t - (BATS_FLIGHT - 2.5f)) / 2.5f)) : 0.0f, yaw = hash01(k, 13) * 2.0f * PI;
        p = roost;
        if (w > 0.0f) { // revolotean en ronda entre la colonia y quien los espanto, con su temblor de murcielago
            float om = (0.8f + 0.9f * hash01(k, 14)) * (hash01(k, 15) < 0.5f ? -1.0f : 1.0f), th = hash01(k, 16) * 2.0f * PI + om * t;
            float rad = 2.0f + 4.0f * hash01(k, 17), jit = 0.35f * sinf(t * 5.3f + (float)k * 2.1f);
            float ox = col->x + (g_eye.x - col->x) * 0.4f, oz = col->z + (g_eye.z - col->z) * 0.4f;
            Vector3 orb = { ox + sinf(th) * (rad + jit), r->floor_y + 2.5f + 3.5f * hash01(k, 18) + 0.6f * sinf(t * 1.3f + (float)k), oz + cosf(th) * (rad + jit) };
            p = Vector3Lerp(roost, orb, w);
            yaw = atan2f(cosf(th) * om, -sinf(th) * om);
        }
        if (w < 0.02f) { // colgado
            cs_box((Vector3){ p.x, p.y - 0.05f, p.z }, 0.06f, 0.11f, 0.05f, yaw, fur);
            continue;
        }
        float flap = sinf(time * 24.0f + (float)k * 1.7f);
        Vector3 fw = { sinf(yaw), 0.0f, cosf(yaw) }, sd = { cosf(yaw), 0.0f, -sinf(yaw) };
        cs_box(p, 0.05f, 0.045f, 0.11f, yaw, fur);
        Color wc = cs_shade(skin, p);
        rlBegin(RL_TRIANGLES);
        for (int s = -1; s <= 1; s += 2) { // las alas: del cuerpo a la punta, que sube y baja
            float sg = (float)s;
            Vector3 rf = Vector3Add(p, Vector3Scale(fw, 0.04f)), rb = Vector3Subtract(p, Vector3Scale(fw, 0.05f));
            Vector3 tip = { p.x + sd.x * sg * 0.26f, p.y + flap * 0.12f, p.z + sd.z * sg * 0.26f };
            Vector3 mid = { p.x + sd.x * sg * 0.15f - fw.x * 0.08f, p.y + flap * 0.06f - 0.01f, p.z + sd.z * sg * 0.15f - fw.z * 0.08f };
            vtx(rf, wc), vtx(tip, wc), vtx(mid, wc);
            vtx(rf, wc), vtx(mid, wc), vtx(rb, wc);
        }
        rlEnd();
    }
}

// Las gotas (D1): la que cae, un trazo corto que se alarga con la velocidad; al llegar, el anillo que se abre (en el agua,
// mas grande, con otro detras) y, en el suelo, la salpicadura. Con la luz de donde estan: con la antorcha cerca, brillan;
// a oscuras, apenas. Se suman a lo dibujado, sin escribir la profundidad.
static void draw_drips(float time) {
    if (!g_ndrips) return;
    const float G = 9.8f, RING = 0.7f;
    int drawn = 0;
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < g_ndrips && drawn < DRIPS_DRAWN; i++) {
        const Drip *dp = &g_drips[i];
        if (Vector3Distance(g_eye, (Vector3){ dp->tip.x, dp->floor_y, dp->tip.z }) > 24.0f) continue;
        float fall = sqrtf(2.0f * (dp->tip.y - dp->floor_y) / G), tau = fmodf(time + dp->phase, dp->period);
        if (tau < fall) { // cayendo
            float y = dp->tip.y - 0.5f * G * tau * tau, len = fminf(0.05f + G * tau * 0.03f, 0.4f);
            Vector3 p = { dp->tip.x, y, dp->tip.z };
            Color cl = cs_shade((Color){ 190, 220, 250, 255 }, p);
            DrawLine3D(p, (Vector3){ p.x, p.y + len, p.z }, (Color){ cl.r, cl.g, cl.b, 230 });
            drawn++;
        } else if (tau < fall + RING) { // el anillo
            float u = (tau - fall) / RING, a = 1.0f - u;
            Vector3 g = { dp->tip.x, dp->floor_y + (dp->water ? 0.05f : 0.03f), dp->tip.z };
            Color cl = cs_shade((Color){ 170, 205, 240, 255 }, g);
            Color rc = { cl.r, cl.g, cl.b, (unsigned char)(220.0f * a) };
            DrawCircle3D(g, 0.03f + (dp->water ? 0.5f : 0.2f) * u, (Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f, rc);
            if (dp->water && u > 0.25f) DrawCircle3D(g, 0.03f + 0.5f * (u - 0.25f), (Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f, (Color){ rc.r, rc.g, rc.b, (unsigned char)(150.0f * a) });
            if (!dp->water && u < 0.35f) // la salpicadura: tres gotitas que saltan
                for (int k = 0; k < 3; k++) {
                    float ang = (float)k * 2.1f + (float)i, r = 0.12f * u / 0.35f, hy = 0.09f * sinf(u / 0.35f * PI);
                    Vector3 s = { g.x + sinf(ang) * r, g.y + hy, g.z + cosf(ang) * r };
                    DrawLine3D(s, (Vector3){ s.x, s.y + 0.03f, s.z }, rc);
                }
            drawn++;
        }
    }
    EndBlendMode();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

// ---------------------------------------------------------------- las trampas (D9)
// Un punto de la pared de un pasillo, del lado sd (0: el de (-dz, dx); 1: el otro), a along m de su comienzo y h m sobre su
// suelo (hasta media altura): donde la pone build_corridor, entre sus tramos.
static Vector3 corridor_wall_at(const Cave *c, int k, int sd, float along, float h) {
    const ClLook *lk = cl_look();
    const CaveCorridor *cr = &c->corridors[k];
    int n = (int)ceilf(cr->length / SEG_LEN);
    if (n < 2) n = 2;
    float fi = fminf(fmaxf(along / cr->length * (float)n, 0.0f), (float)n - 1e-3f), sg = sd ? -1.0f : 1.0f;
    int i0 = (int)fi;
    Vector3 p[2];
    for (int e = 0; e < 2; e++) {
        int i = i0 + e;
        float x, z, y, dx, dz;
        cave_corridor_at(c, k, (float)i / (float)n, &x, &z, &y, &dx, &dz);
        float w, in;
        corridor_side(k, sd, i, x - dz * sg * WALL_HALF, y, z + dx * sg * WALL_HALF, lk->jag, &w, &in);
        float f = fminf(fmaxf((h + 0.2f) / (CAVE_CORRIDOR_HEIGHT * 0.5f + 0.2f), 0.0f), 1.0f), lat = w - in * f;
        p[e] = (Vector3){ x - dz * sg * lat, y + h, z + dx * sg * lat };
    }
    return Vector3Lerp(p[0], p[1], fi - (float)i0);
}

// Un rectangulo en el suelo de la placa: de a0 a a1 a lo largo y de s0 a s1 de costado (cave_trap_point), a lift sobre la
// rampa del pasillo; con la textura del suelo o lisa.
static void trap_quad(const Cave *c, const CaveTrap *t, float a0, float a1, float s0, float s1, float lift, Color col, bool textured) {
    const CaveCorridor *cr = &c->corridors[t->corridor];
    float A[4] = { a0, a1, a1, a0 }, S[4] = { s0, s0, s1, s1 }, tf = cl_look()->tile[CL_FLOOR];
    rlSetTexture(textured ? cl_texture(CL_FLOOR).id : rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    for (int i = 0; i < 4; i++) {
        float y = t->y;
        Vector3 p;
        cave_corridor_at(c, t->corridor, (t->along + A[i]) / cr->length, NULL, NULL, &y, NULL, NULL);
        cave_trap_point(t, A[i], S[i], &p.x, &p.z);
        p.y = y + lift;
        Color cc = cs_shade(col, p);
        rlColor4ub(cc.r, cc.g, cc.b, 255);
        rlTexCoord2f((t->along + A[i]) / tf, S[i] * t->side / tf);
        rlVertex3f(p.x, p.y, p.z);
    }
    rlEnd();
    rlSetTexture(0);
}

// Un dardo: el asta de madera de tail a tip, que se afina, y las plumas, claras, junto a tail.
static void dart(Vector3 tail, Vector3 tip) {
    Vector3 d = Vector3Subtract(tip, tail), f = Vector3Add(tail, Vector3Scale(d, 0.25f));
    cs_solid(tail, tip, 0.011f, 0.005f, 4, (Color){ 92, 66, 42, 255 }, false, 0);
    Color pc = cs_shade((Color){ 214, 200, 170, 255 }, tail);
    rlBegin(RL_TRIANGLES);
    vtx(tail, pc), vtx(f, pc), vtx((Vector3){ tail.x, tail.y + 0.045f, tail.z }, pc);
    vtx(tail, pc), vtx(f, pc), vtx((Vector3){ tail.x, tail.y - 0.045f, tail.z }, pc);
    rlEnd();
}

void cs_draw_traps(const Cave *c, const CaveTrap *t, int n, unsigned bits, const float *age, bool torch, Vector3 eye) {
    if (g_loaded < 0) return;
    const ClLook *lk = cl_look();
    static const float ROW[2] = { 0.35f, 0.8f }; // las dos hileras de agujeros: a las canillas y a los muslos
    const float hl = CAVE_TRAP_LEN * 0.5f, s0 = -CAVE_TRAP_OVER, s1 = CAVE_CORRIDOR_HALF, FLY = 14.0f; // m/s
    for (int i = 0; i < n; i++) {
        const CaveTrap *tr = &t[i];
        bool fired = (bits >> (2 * i)) & 1u, jammed = (bits >> (2 * i + 1)) & 1u;
        bool seen = torch && Vector3Distance(eye, (Vector3){ tr->x, tr->y, tr->z }) < 12.0f;
        int sd = tr->side > 0.0f ? 0 : 1;
        if (seen) {
            // La junta, oscura, y la losa, mas clara que el suelo; ya disparada, hundida: la junta mas ancha y la losa en sombra.
            float j = fired ? 0.06f : 0.035f;
            trap_quad(c, tr, -hl - j, hl + j, s0 - j, s1 + 0.1f, 0.022f, (Color){ 30, 26, 22, 255 }, false);
            trap_quad(c, tr, -hl, hl, s0, s1, 0.03f, fired ? ColorBrightness(lk->floor, -0.4f) : ColorBrightness(lk->floor, 0.3f), true);
            if (jammed) { // la piedra que la traba, metida en la junta del lado libre
                float x, z;
                cave_trap_point(tr, 0.1f, s0 - 0.03f, &x, &z);
                cs_ellipsoid((Vector3){ x, tr->y + 0.07f, z }, 0.14f, 0.09f, 0.11f, atan2f(tr->dx, tr->dz), (Color){ 124, 118, 108, 255 });
            }
        }
        for (int r = 0; r < 2; r++)
            for (int k = 0; k < 4; k++) {
                float a = -0.45f + 0.3f * (float)k;
                Vector3 h = corridor_wall_at(c, tr->corridor, sd, tr->along + a, ROW[r]), o = corridor_wall_at(c, tr->corridor, 1 - sd, tr->along + a, ROW[r]);
                Vector3 in = Vector3Normalize(Vector3Subtract(o, h)), along = { tr->dx, 0.0f, tr->dz };
                if (seen) { // el agujero, un cuadrito oscuro sobre la roca
                    Vector3 m = Vector3Add(h, Vector3Scale(in, 0.012f)), u = Vector3Scale(along, 0.035f), v = { 0.0f, 0.035f, 0.0f };
                    Color hc = cs_shade((Color){ 16, 12, 10, 255 }, m);
                    Vector3 q0 = Vector3Subtract(Vector3Subtract(m, u), v), q1 = Vector3Subtract(Vector3Add(m, u), v);
                    Vector3 q2 = Vector3Add(Vector3Add(m, u), v), q3 = Vector3Add(Vector3Subtract(m, u), v);
                    rlBegin(RL_TRIANGLES);
                    vtx(q0, hc), vtx(q1, hc), vtx(q2, hc);
                    vtx(q0, hc), vtx(q2, hc), vtx(q3, hc);
                    rlEnd();
                }
                if (!fired) continue;
                // Los dardos: en el aire, de los agujeros a la otra pared (se ven siempre, un instante); despues, clavados en ella.
                float cross = Vector3Distance(h, o), go = age && age[i] >= 0.0f ? age[i] * FLY : 1e9f;
                if (go < cross) {
                    Vector3 tip = Vector3Add(h, Vector3Scale(in, go));
                    dart(Vector3Add(h, Vector3Scale(in, fmaxf(go - 0.24f, 0.0f))), tip);
                } else if (seen && ((r + k) & 1)) { // la mitad, clavados (los otros se rompieron contra la roca)
                    Vector3 tip = Vector3Add(o, Vector3Scale(in, 0.02f));
                    dart(Vector3Add(tip, Vector3Scale(in, -0.22f)), tip);
                }
            }
    }
}

// ---------------------------------------------------------------- el escondite (D10)
// La distancia del centro de una sala a su pared en el angulo a y a h sobre su suelo, como la arma build_room (la columna
// de cada lado, con su roca que entra y sale, y la cuerda entre ellas).
static float room_wall_at(const Cave *c, int room, float a, float h) {
    const ClLook *lk = cl_look();
    int segs = wall_columns(c->rooms[room].radius);
    float step = 2.0f * PI / (float)segs, pf[3], ph[3];
    for (int j = 0; j < 3; j++) cave_room_profile(c, room, j, &pf[j], &ph[j]);
    const float wh[WALL_ROWS] = { ph[0], (ph[0] + ph[1]) * 0.5f, ph[1], (ph[1] + ph[2]) * 0.5f, ph[2] };
    int i = 0;
    while (i < WALL_ROWS - 2 && h > wh[i + 1]) i++;
    float t = wh[i + 1] > wh[i] ? fminf(fmaxf((h - wh[i]) / (wh[i + 1] - wh[i]), 0.0f), 1.0f) : 0.0f;
    float fa = fmodf(a, 2.0f * PI);
    if (fa < 0.0f) fa += 2.0f * PI;
    int k0 = (int)(fa / step) % segs;
    float r[2];
    for (int e = 0; e < 2; e++) {
        int kk = (k0 + e) % segs;
        float aa = (float)kk * step, wr = cave_wall_radius(c, room, aa), out[WALL_ROWS];
        column_out(room, kk, c->rooms[room].x + sinf(aa) * wr, c->rooms[room].floor_y, c->rooms[room].z + cosf(aa) * wr, wh, out);
        r[e] = wr + (out[i] + (out[i + 1] - out[i]) * t) * lk->jag;
    }
    float a0 = (float)k0 * step, a1 = a0 + step, dx = sinf(a), dz = cosf(a);
    float p0x = sinf(a0) * r[0], p0z = cosf(a0) * r[0], ex = sinf(a1) * r[1] - p0x, ez = cosf(a1) * r[1] - p0z;
    float den = dx * ez - dz * ex, s = fabsf(den) > 1e-6f ? -(dx * p0z - dz * p0x) / den : 0.5f;
    return dx * (p0x + s * ex) + dz * (p0z + s * ez);
}

// Un punto sobre la pared de la sala del escondite: off m hacia adentro de la roca, along m de costado y h sobre el suelo.
static Vector3 hide_point(const Cave *c, const CaveHideout *hd, float along, float h, float off) {
    const CaveRoom *r = &c->rooms[hd->room];
    float a = hd->a + along / r->radius, d = room_wall_at(c, hd->room, a, h) - off;
    return (Vector3){ r->x + sinf(a) * d, r->floor_y + h, r->z + cosf(a) * d };
}

static void quad_lit(Vector3 a, Vector3 b, Vector3 c2, Vector3 d, Color col) {
    Color ca = cs_shade(col, a), cb = cs_shade(col, b), cc = cs_shade(col, c2), cd = cs_shade(col, d);
    rlBegin(RL_TRIANGLES);
    vtx(a, ca), vtx(b, cb), vtx(c2, cc);
    vtx(a, ca), vtx(c2, cc), vtx(d, cd);
    rlEnd();
}

void cs_draw_hideout(const Cave *c, const CaveHideout *hd, bool open, bool torch, Vector3 eye, float time) {
    if (g_loaded < 0 || !hd || hd->room <= 0 || hd->room >= c->room_count) return;
    const ClLook *lk = cl_look();
    float dist = Vector3Distance(eye, (Vector3){ hd->x, hd->y, hd->z });
    if (dist > CS_VIEW) return;
    const CaveRoom *rm = &c->rooms[hd->room];
    Vector3 out = { -sinf(hd->a), 0.0f, -cosf(hd->a) }, side = { cosf(hd->a), 0.0f, -sinf(hd->a) }; // hacia la sala; a lo largo
    if (open) { // el nicho: el hueco oscuro, su borde de piedras rotas y el escombro delante
        static const float RIM[10][2] = { { -0.46f, 0.3f }, { -0.5f, 0.62f }, { -0.44f, 0.98f }, { -0.3f, 1.3f }, { 0.0f, 1.38f },
                                          { 0.28f, 1.31f }, { 0.45f, 1.0f }, { 0.5f, 0.64f }, { 0.44f, 0.3f }, { 0.0f, 0.26f } };
        Vector3 ctr = hide_point(c, hd, 0.0f, 0.82f, 0.03f);
        Color hole = { 14, 11, 10, 255 };
        rlBegin(RL_TRIANGLES);
        for (int k = 0; k < 10; k++) {
            Vector3 p = hide_point(c, hd, RIM[k][0], RIM[k][1], 0.03f), q = hide_point(c, hd, RIM[(k + 1) % 10][0], RIM[(k + 1) % 10][1], 0.03f);
            vtx(ctr, hole), vtx(p, hole), vtx(q, hole);
        }
        rlEnd();
        Vector3 l0 = hide_point(c, hd, -0.4f, 0.3f, 0.035f), l1 = hide_point(c, hd, 0.4f, 0.3f, 0.035f); // el piso del nicho
        quad_lit(l0, l1, Vector3Add(l1, (Vector3){ 0.0f, 0.07f, 0.0f }), Vector3Add(l0, (Vector3){ 0.0f, 0.07f, 0.0f }), ColorBrightness(lk->floor, -0.55f));
        for (int k = 0; k < 10; k++) { // las piedras del borde, salidas de la roca
            Vector3 p = hide_point(c, hd, RIM[k][0] * 1.12f, RIM[k][1] + (RIM[k][1] > 0.8f ? 0.06f : -0.03f), 0.06f);
            float s = 0.1f + 0.06f * hash01(hd->room * 31 + k, 7);
            cs_box(p, s * 1.3f, s, s, hd->a + 0.4f * hash01(k, 3), ColorBrightness(lk->wall, -0.1f + 0.2f * hash01(k, 5)));
        }
        for (int k = 0; k < 7; k++) { // el escombro, en el suelo
            float al = (hash01(k, 11) - 0.5f) * 1.4f, fr = 0.25f + 0.7f * hash01(k, 13), s = 0.08f + 0.1f * hash01(k, 17);
            Vector3 p = hide_point(c, hd, al, 0.0f, fr);
            p.y = rm->floor_y + s * 0.4f;
            cs_box(p, s * 1.4f, s * 0.8f, s, hash01(k, 19) * 6.28f, ColorBrightness(lk->wall, -0.15f + 0.25f * hash01(k, 23)));
        }
        return;
    }
    if (!torch || dist > 12.0f) return; // la grieta y el polvo, solo con la luz de la antorcha
    enum { CRACK = 9 };
    Vector3 lft[CRACK], rgt[CRACK];
    for (int k = 0; k < CRACK; k++) { // la grieta: un trazo oscuro que zigzaguea, mas fino en las puntas
        float h = 0.22f + 1.5f * (float)k / (float)(CRACK - 1), zig = 0.06f * sinf((float)k * 2.1f + (float)hd->room), w = 0.03f * sinf(PI * (float)k / (float)(CRACK - 1)) + 0.006f;
        lft[k] = hide_point(c, hd, zig - w, h, 0.02f), rgt[k] = hide_point(c, hd, zig + w, h, 0.02f);
    }
    Color dark = { 12, 10, 9, 255 };
    rlBegin(RL_TRIANGLES);
    for (int k = 0; k + 1 < CRACK; k++) {
        vtx(lft[k], dark), vtx(rgt[k], dark), vtx(rgt[k + 1], dark);
        vtx(lft[k], dark), vtx(rgt[k + 1], dark), vtx(lft[k + 1], dark);
    }
    for (int b = 0; b < 3; b++) { // tres ramas cortas, que se afinan
        int k = 2 + b * 2;
        float h = 0.22f + 1.5f * (float)k / (float)(CRACK - 1), zig = 0.06f * sinf((float)k * 2.1f + (float)hd->room), dir = b & 1 ? -1.0f : 1.0f;
        Vector3 r0 = hide_point(c, hd, zig, h + 0.02f, 0.02f), r1 = hide_point(c, hd, zig, h - 0.03f, 0.02f);
        Vector3 tip = hide_point(c, hd, zig + dir * (0.14f + 0.06f * (float)b), h - 0.12f - 0.05f * (float)b, 0.02f);
        vtx(r0, dark), vtx(r1, dark), vtx(tip, dark);
    }
    rlEnd();
    // El polvo que la corriente lleva hacia la grieta: motas que se acercan y se meten en ella.
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    for (int k = 0; k < 18; k++) {
        float ph = fmodf(time * 0.3f + (float)k * 0.137f, 1.0f), go = ph * ph;
        Vector3 end = hide_point(c, hd, 0.06f * sinf((float)k), 0.4f + 1.1f * hash01(k, 41), 0.02f);
        Vector3 from = Vector3Add(Vector3Add(end, Vector3Scale(out, 1.0f + 0.8f * hash01(k, 43))), Vector3Add(Vector3Scale(side, (hash01(k, 47) - 0.5f) * 1.6f), (Vector3){ 0.0f, (hash01(k, 53) - 0.5f) * 0.8f, 0.0f }));
        Vector3 p = Vector3Lerp(from, end, go);
        Color dc = cs_shade((Color){ 214, 200, 176, 255 }, p);
        dc.a = (unsigned char)(200.0f * sinf(PI * ph));
        DrawCube(p, 0.018f, 0.018f, 0.018f, dc);
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

void cs_draw(const Cave *c, Vector3 eye, float world_time) {
    if (g_loaded < 0) return;
    float time = (float)GetTime();
    g_stats.drawn_chunks = g_stats.drawn_tris = g_stats.drawn_decor = 0;
    Matrix mv = rlGetMatrixModelview(), iv = MatrixInvert(mv); // de donde se mira: la inversa de la vista
    g_cam = (Vector3){ iv.m12, iv.m13, iv.m14 };
    g_cam_right = (Vector3){ mv.m0, mv.m4, mv.m8 }, g_cam_up = (Vector3){ mv.m1, mv.m5, mv.m9 }; // lo que se ve de frente (D3)
    // Se ve desde adentro: sin descartar las caras de atras. El lote de raylib se vacia antes de cambiar el estado.
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    int near[LIGHTS_MAX];
    for (int i = 0; i < g_nchunks; i++) {
        Chunk *ch = &g_chunks[i];
        if (Vector3Distance(eye, ch->center) - ch->radius > CS_VIEW) continue;
        int nl = 0; // las luces que alcanzan este trozo
        for (int l = 0; l < g_nlights; l++)
            if (Vector3Distance(g_lights[l].at, ch->center) < g_lights[l].radius + ch->radius) near[nl++] = l;
        Mesh *m = &ch->mesh;
        for (int v = 0; v < ch->nshared; v++) // la luz, en los vertices compartidos
            g_lit[v] = shade_list(ch->base[v], ch->spos[v * 3], ch->spos[v * 3 + 1], ch->spos[v * 3 + 2], near, nl);
        for (int v = 0; v < m->vertexCount; v++) { // y a cada triangulo, con su tono
            const Color c = g_lit[ch->src[v]];
            unsigned int k = ch->tone[v / 3];
            unsigned char *o = &m->colors[v * 4];
            unsigned int r = (c.r * k) >> 7, g = (c.g * k) >> 7, bb = (c.b * k) >> 7;
            o[0] = (unsigned char)(r > 255 ? 255 : r), o[1] = (unsigned char)(g > 255 ? 255 : g), o[2] = (unsigned char)(bb > 255 ? 255 : bb), o[3] = 255;
        }
        UpdateMeshBuffer(*m, RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, m->colors, m->vertexCount * 4, 0);
        g_mat.maps[MATERIAL_MAP_DIFFUSE].texture = cl_texture((ClSurface)ch->surface);
        DrawMesh(*m, g_mat, MatrixIdentity());
        g_stats.drawn_chunks++, g_stats.drawn_tris += m->triangleCount;
    }
    draw_mouth(world_time);
    // El decorado: modelos de voxeles teñidos con la luz de donde estan, y figuras simples con la luz en cada punto.
    for (int i = 0; i < g_ndecor; i++) {
        const CaveDecor *d = &g_decor[i];
        if (Vector3Distance(eye, (Vector3){ d->x, d->y, d->z }) > CS_VIEW) continue;
        if (decor_model(d->kind) != VC_KINDS) {
            rlDrawRenderBatchActive();
            rlEnableBackfaceCulling();
        }
        draw_decor(c, d, i, world_time, time);
        g_stats.drawn_decor++;
        if (decor_model(d->kind) != VC_KINDS) {
            rlDrawRenderBatchActive();
            rlDisableBackfaceCulling();
        }
    }
    draw_bats(c, time);
    draw_mouth_green(c);
    rlDrawRenderBatchActive();
    draw_shafts(c, world_time, time);
    draw_mouth_light(world_time, time);
    draw_drips(time);
    draw_smoke_and_fog(c, g_done, time);
    rlEnableBackfaceCulling();
}
