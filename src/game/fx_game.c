#include "fx_game.h"

#include <math.h>

#include "platform.h"
#include "raymath.h"
#include "rlgl.h"
#include "sim/particles.h"

static FxSystem g_fx;
static int g_blood = -1, g_sparks = -1, g_ground[3] = { -1, -1, -1 };
static int g_anvil = -1, g_chips = -1, g_leaf = -1, g_clash = -1, g_flash = -1;
static float g_wind;                         // [0, 1], el del clima (fxg_wind)
static const Vector2 WIND_DIR = { 0.86f, 0.5f }; // el mismo viento que la lluvia y el pasto (weather.c, vegetation.c)
#define FX_IMAGE_H 360.0f                        // el alto de la imagen del juego (VIRTUAL_H, src/main.c)
#define FX_MIN_PX 2.5f                           // el tamaño mas chico de una particula en la imagen, en pixeles
static float g_walked;      // lo andado desde el ultimo polvo
static Vector3 g_last_feet; // donde estaban los pies en el cuadro anterior
static bool g_have_feet;
static Texture2D g_puff;    // la forma de cada particula: un disco blanco que se desvanece hacia el borde

void fxg_init(void) {
    // Blanco y opaco hasta casi la mitad del radio, transparente en el borde; el color lo pone cada particula. Sin el
    // disco (sin textura), cuadrados.
    Image puff = GenImageGradientRadial(16, 16, 0.45f, WHITE, (Color){ 255, 255, 255, 0 });
    g_puff = LoadTextureFromImage(puff);
    UnloadImage(puff);
    if (g_puff.id) SetTextureFilter(g_puff, TEXTURE_FILTER_BILINEAR);
    fx_init(&g_fx, 1216u);
    const char *path = platform_asset_path("assets/efectos.tsv");
    char *text = LoadFileText(path);
    int n = text ? fx_parse(&g_fx, text) : 0;
    if (n < 0) {
        TraceLog(LOG_WARNING, "ESTEPA: assets/efectos.tsv, la linea %d esta mal escrita: sin particulas", -n);
        g_fx.kinds = 0;
    }
    platform_note_asset(path, n > 0);
    if (text) UnloadFileText(text);
    g_blood = fx_find(&g_fx, "sangre"), g_sparks = fx_find(&g_fx, "chispas");
    g_ground[FXG_DUST] = fx_find(&g_fx, "polvo"), g_ground[FXG_SNOW] = fx_find(&g_fx, "nieve"), g_ground[FXG_SAND] = fx_find(&g_fx, "arena");
    g_anvil = fx_find(&g_fx, "yunque"), g_chips = fx_find(&g_fx, "esquirlas");
    g_leaf = fx_find(&g_fx, "hojas_arce");
    g_clash = fx_find(&g_fx, "choque"), g_flash = fx_find(&g_fx, "destello");
}

void fxg_anvil(Vector3 at, float floor, bool ore) {
    if (ore) { // el pico en la veta: la piedra salta y el hierro chispea
        fx_emit(&g_fx, g_chips, at.x, at.y, at.z, 0.0f, 1.0f, 0.0f, floor);
        fx_emit(&g_fx, g_sparks, at.x, at.y, at.z, 0.0f, 1.0f, 0.0f, floor);
    } else {
        fx_emit(&g_fx, g_anvil >= 0 ? g_anvil : g_sparks, at.x, at.y, at.z, 0.0f, 1.0f, 0.0f, floor);
    }
}

void fxg_wind(float wind) {
    g_wind = wind > 0.0f ? fminf(wind, 1.0f) : 0.0f;
    float speed = g_wind > 0.0f ? 0.6f + 5.0f * g_wind : 0.0f; // m/s: de la brisa al viento fuerte
    fx_set_wind(&g_fx, WIND_DIR.x * speed, WIND_DIR.y * speed);
}

// Las hojas: las copas cercanas que sueltan hojas, revisadas cada medio segundo, y las que se deben.
#define LEAF_TREES 32
#define LEAF_ALIVE 140
#define LEAF_RANGE 24.0f // m: mas lejos no se ven (ni con FX_MIN_PX)
static TreeCrown g_crowns[LEAF_TREES];
static int g_ncrowns;
static float g_crowns_age = 1e9f, g_leaf_due;
static uint32_t g_leaf_seed = 0x1EAF5EEDu;

static float leaf_rand(void) { // [0, 1): el azar de donde nace cada hoja (no importa que sea siempre el mismo)
    uint32_t s = g_leaf_seed;
    s ^= s << 13, s ^= s >> 17, s ^= s << 5;
    g_leaf_seed = s;
    return (float)(s >> 8) / 16777216.0f;
}

void fxg_leaves(const Terrain *t, Vector3 around, float dt) {
    if (g_leaf < 0) return;
    g_crowns_age += dt;
    if (g_crowns_age >= 0.5f) g_crowns_age = 0.0f, g_ncrowns = terrain_shedding_trees(t, around.x, around.z, LEAF_RANGE, g_crowns, LEAF_TREES);
    if (g_ncrowns <= 0) {
        g_leaf_due = 0.0f;
        return;
    }
    int alive = 0;
    for (int i = 0; i < g_fx.count; i++) alive += g_fx.p[i].kind == g_leaf;
    g_leaf_due += dt * (float)g_ncrowns * (0.3f + 1.0f * g_wind); // hojas por segundo de cada arbol: mas con viento
    while (g_leaf_due >= 1.0f) {
        g_leaf_due -= 1.0f;
        if (alive >= LEAF_ALIVE) continue;
        // De dos copas al azar, la mas cercana: caen mas donde se las ve.
        const TreeCrown *c = &g_crowns[(int)(leaf_rand() * (float)g_ncrowns) % g_ncrowns];
        const TreeCrown *o = &g_crowns[(int)(leaf_rand() * (float)g_ncrowns) % g_ncrowns];
        if (Vector2Distance((Vector2){ o->at.x, o->at.z }, (Vector2){ around.x, around.z }) <
            Vector2Distance((Vector2){ c->at.x, c->at.z }, (Vector2){ around.x, around.z }))
            c = o;
        int kind = g_leaf;
        // Del borde de abajo de la copa (de adentro no se verian hasta salir de las hojas).
        float a = leaf_rand() * 2.0f * PI, r = (0.7f + 0.3f * leaf_rand()) * c->radius;
        Vector3 at = { c->at.x + cosf(a) * r, c->at.y - (0.2f + 0.5f * leaf_rand()) * c->radius, c->at.z + sinf(a) * r };
        // Donde va a caer: lo que tarda en bajar (con lo que la frena el aire) por lo que la lleva el viento.
        const FxDef *d = &g_fx.def[kind];
        float base = terrain_height(t, at.x, at.z), sink = d->drag > 0.0f && d->gravity > 0.0f ? d->gravity / d->drag : 1.0f;
        float fall = fmaxf(at.y - base, 0.0f) / sink;
        float floor = terrain_height(t, at.x + g_fx.wind_x * fall, at.z + g_fx.wind_z * fall);
        if (floor >= at.y - 0.3f) continue; // cae en una cuesta arriba: no
        fx_emit(&g_fx, kind, at.x, at.y, at.z, 0.0f, -1.0f, 0.0f, floor);
        alive++;
    }
}

void fxg_blood(Vector3 at, Vector3 away, float floor) {
    fx_emit(&g_fx, g_blood, at.x, at.y, at.z, away.x, away.y + 0.6f, away.z, floor); // la salpicadura, un poco hacia arriba
}

void fxg_strike(Vector3 from, Vector3 to, float lift, bool blocked, bool wounded) {
    float dx = to.x - from.x, dz = to.z - from.z, l = sqrtf(dx * dx + dz * dz);
    if (l > 1e-4f) dx /= l, dz /= l;
    else dx = 0.0f, dz = 1.0f;
    if (blocked) // donde se cruzan el arma y la guardia: medio paso delante de quien para, a la altura del pecho
        fx_emit(&g_fx, g_sparks, to.x - dx * 0.4f, to.y + lift + 1.25f, to.z - dz * 0.4f, -dx, 0.5f, -dz, to.y);
    else if (wounded)
        fxg_blood((Vector3){ to.x, to.y + lift + 1.1f, to.z }, (Vector3){ dx, 0.0f, dz }, to.y);
}

void fxg_clash(Vector3 at, float floor) {
    fx_emit(&g_fx, g_flash, at.x, at.y, at.z, 0.0f, 1.0f, 0.0f, floor); // el destello donde se tocan las hojas
    fx_emit(&g_fx, g_clash >= 0 ? g_clash : g_sparks, at.x, at.y, at.z, 0.0f, 1.0f, 0.0f, floor);
}

void fxg_steps(Vector3 feet, float yaw, bool kicking, bool mounted, FxgGround ground) {
    if (!kicking) {
        g_have_feet = false;
        return;
    }
    if (!g_have_feet) {
        g_last_feet = feet, g_have_feet = true;
        return;
    }
    float dx = feet.x - g_last_feet.x, dz = feet.z - g_last_feet.z, step = sqrtf(dx * dx + dz * dz);
    g_last_feet = feet;
    if (step > 3.0f) return; // un salto de lugar (cargar, viajar): no es un paso
    g_walked += step;
    if (g_walked < (mounted ? 1.4f : 1.1f)) return;
    g_walked = 0.0f;
    int k = g_ground[ground] >= 0 ? g_ground[ground] : g_ground[FXG_DUST];
    float bx = -sinf(yaw), bz = -cosf(yaw), back = mounted ? 0.9f : 0.2f; // detras: los cascos de atras, o el talon
    fx_emit(&g_fx, k, feet.x + bx * back, feet.y + 0.05f, feet.z + bz * back, bx, 0.5f, bz, feet.y);
    if (mounted) fx_emit(&g_fx, k, feet.x - bx * 0.6f, feet.y + 0.05f, feet.z - bz * 0.6f, bx, 0.5f, bz, feet.y); // y los de adelante
}

bool fxg_fire(const char *name, Vector3 at, Vector3 dir, float floor) {
    int k = fx_find(&g_fx, name);
    if (k < 0) return false;
    fx_emit(&g_fx, k, at.x, at.y, at.z, dir.x, dir.y, dir.z, floor);
    return true;
}

void fxg_unload(void) {
    if (g_puff.id) UnloadTexture(g_puff);
    g_puff = (Texture2D){ 0 };
}

void fxg_update(float dt) { fx_update(&g_fx, dt); }

void fxg_clear(void) {
    g_fx.count = 0;
    g_have_feet = false;
}

int fxg_alive(void) { return g_fx.count; }

void fxg_draw(Camera3D cam, Color (*shade)(Color base, Vector3 at)) {
    if (!g_fx.count) return;
    // De frente a la camara: su derecha y su arriba (las de la vista, como DrawBillboardPro).
    Matrix view = MatrixLookAt(cam.position, cam.target, cam.up);
    Vector3 right = { view.m0, view.m4, view.m8 }, up = { view.m1, view.m5, view.m9 };
    // Lo que mide un pixel a 1 m de la camara (la imagen tiene FX_IMAGE_H de alto): ninguna se dibuja mas chica que
    // FX_MIN_PX, o de lejos las hojas y las chispas desaparecen entre los pixeles.
    float px_per_m = cam.projection == CAMERA_PERSPECTIVE ? 2.0f * tanf(cam.fovy * 0.5f * DEG2RAD) / FX_IMAGE_H : 0.0f;
    rlDrawRenderBatchActive();
    rlDisableDepthMask(); // translucidas: no tapan lo que viene despues
    rlSetTexture(g_puff.id ? g_puff.id : rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    for (int i = 0; i < g_fx.count; i++) {
        const FxParticle *p = &g_fx.p[i];
        float size;
        unsigned char c[4];
        fx_look(&g_fx, p, &size, c);
        if (c[3] == 0 || size <= 0.0f) continue;
        if (px_per_m > 0.0f) {
            float dx = p->x - cam.position.x, dy = p->y - cam.position.y, dz = p->z - cam.position.z;
            size = fmaxf(size, FX_MIN_PX * px_per_m * sqrtf(dx * dx + dy * dy + dz * dz));
        }
        float h = size * 0.5f, trail = g_fx.def[p->kind].trail;
        Vector3 ax = right, ay = up, at = { p->x, p->y, p->z }; // los ejes del cartel: el largo y el ancho
        float back = 0.0f;                                       // lo que se estira hacia atras
        if (trail > 0.0f && !p->landed) { // con estela: el largo, a lo largo de la velocidad vista desde la camara
            float vr = p->vx * right.x + p->vy * right.y + p->vz * right.z, vu = p->vx * up.x + p->vy * up.y + p->vz * up.z;
            float vs = sqrtf(vr * vr + vu * vu);
            if (vs > 0.05f) {
                ax = Vector3Scale(Vector3Add(Vector3Scale(right, vr), Vector3Scale(up, vu)), 1.0f / vs);
                ay = Vector3Scale(Vector3Add(Vector3Scale(right, -vu), Vector3Scale(up, vr)), 1.0f / vs);
                back = vs * trail;
            }
        }
        Vector3 head = Vector3Add(at, Vector3Scale(ax, h)), tail = Vector3Subtract(at, Vector3Scale(ax, h + back));
        Vector3 w = Vector3Scale(ay, h);
        Vector3 q[4] = { Vector3Subtract(tail, w), Vector3Subtract(head, w), Vector3Add(head, w), Vector3Add(tail, w) };
        Color col = { c[0], c[1], c[2], c[3] };
        if (shade) col = shade(col, at), col.a = c[3]; // la luz del lugar, sin tocar lo transparente que es
        rlColor4ub(col.r, col.g, col.b, col.a);
        for (int k = 0; k < 4; k++) {
            rlTexCoord2f(k == 1 || k == 2 ? 1.0f : 0.0f, k >= 2 ? 0.0f : 1.0f);
            rlVertex3f(q[k].x, q[k].y, q[k].z);
        }
    }
    rlEnd();
    rlSetTexture(0);
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}
