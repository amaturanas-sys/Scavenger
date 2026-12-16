#include "fx_game.h"

#include <math.h>

#include "platform.h"
#include "raymath.h"
#include "rlgl.h"
#include "sim/particles.h"

static FxSystem g_fx;
static int g_blood = -1, g_sparks = -1, g_ground[3] = { -1, -1, -1 };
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
}

void fxg_blood(Vector3 at, Vector3 away, float floor) {
    fx_emit(&g_fx, g_blood, at.x, at.y, at.z, away.x, away.y + 0.6f, away.z, floor); // la salpicadura, un poco hacia arriba
}

void fxg_strike(Vector3 from, Vector3 to, bool blocked, bool wounded) {
    float dx = to.x - from.x, dz = to.z - from.z, l = sqrtf(dx * dx + dz * dz);
    if (l > 1e-4f) dx /= l, dz /= l;
    else dx = 0.0f, dz = 1.0f;
    if (blocked) // donde se cruzan el arma y la guardia: medio paso delante de quien para, a la altura del pecho
        fx_emit(&g_fx, g_sparks, to.x - dx * 0.4f, to.y + 1.25f, to.z - dz * 0.4f, -dx, 0.5f, -dz, to.y);
    else if (wounded)
        fxg_blood((Vector3){ to.x, to.y + 1.1f, to.z }, (Vector3){ dx, 0.0f, dz }, to.y);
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
