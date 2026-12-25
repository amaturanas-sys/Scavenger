#include "world/vegetation.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "platform.h"
#include "raymath.h"
#include "rlgl.h"
#include "sim/flora.h"

#define VEG_GRID 50            // celdas por lado de la ventana (100 m)
#define VEG_SLOTS (VEG_GRID * VEG_GRID)
#define VEG_RADIUS 48.0f       // hasta donde se dibuja
#define VEG_RADIUS_TOUCH 24.0f // en Android
#define VEG_FADE 5.0f          // los ultimos metros crecen de a poco: no aparecen de golpe
// Lejos se dibujan menos matas, pero mas anchas: cubren lo mismo y cuestan menos. Desde VEG_THIN m (en Android,
// VEG_THIN_TOUCH) quedan cada vez menos, hasta VEG_KEEP (VEG_KEEP_TOUCH) de ellas en el borde; las que se van, se
// encogen en VEG_THIN_FADE (de su turno, cut) antes de irse.
#define VEG_THIN 24.0f
#define VEG_THIN_FADE 0.08f
#define VEG_KEEP 0.5f
#define VEG_THIN_TOUCH 8.0f
#define VEG_KEEP_TOUCH 0.3f
#define VEG_BUDGET 48          // celdas que se siembran por cuadro (en Android, la mitad)
#define VEG_BURNT 48           // focos y tierra calcinada cerca que se miran por cuadro

static const Vector2 WIND_DIR = { 0.86f, 0.5f }; // el mismo viento que la lluvia (weather.c)

typedef struct {
    int gx, gz; // la celda que tiene (INT_MIN: ninguna)
    int n;
    FloraTuft tuft[FLORA_PER_CELL];
} VegSlot;

static VegSlot g_slots[VEG_SLOTS];
static signed char g_order[VEG_SLOTS][2]; // las celdas de la ventana, de la mas cercana a la mas lejana
static const World *g_world;
static uint32_t g_seed;
static int g_cx, g_cz; // la celda del centro
static int g_drawn;

static float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

static float smooth(float a, float b, float x) {
    float t = clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

static Color mixc(Color a, Color b, float k) {
    k = clamp01(k);
    return (Color){ (unsigned char)Lerp(a.r, b.r, k), (unsigned char)Lerp(a.g, b.g, k), (unsigned char)Lerp(a.b, b.b, k), 255 };
}

static Color shade(Color c, float k) {
    return (Color){ (unsigned char)fminf(255.0f, c.r * k), (unsigned char)fminf(255.0f, c.g * k), (unsigned char)fminf(255.0f, c.b * k), 255 };
}

static int by_dist(const void *a, const void *b) {
    const signed char *p = a, *q = b;
    return (p[0] * p[0] + p[1] * p[1]) - (q[0] * q[0] + q[1] * q[1]);
}

static int slot_of(int gx, int gz) { return ((gx % VEG_GRID + VEG_GRID) % VEG_GRID) + VEG_GRID * ((gz % VEG_GRID + VEG_GRID) % VEG_GRID); }

void vegetation_update(const Terrain *t, Vector3 pos) {
    if (g_world != t->world || g_seed != t->seed) { // otro mundo (otra partida): de cero
        if (!g_world) {
            for (int j = 0, i = 0; j < VEG_GRID; j++)
                for (int k = 0; k < VEG_GRID; k++, i++) g_order[i][0] = (signed char)(k - VEG_GRID / 2), g_order[i][1] = (signed char)(j - VEG_GRID / 2);
            qsort(g_order, VEG_SLOTS, sizeof(g_order[0]), by_dist);
        }
        for (int i = 0; i < VEG_SLOTS; i++) g_slots[i].gx = g_slots[i].gz = INT_MIN, g_slots[i].n = 0;
        g_world = t->world, g_seed = t->seed;
    }
    g_cx = (int)floorf(pos.x / FLORA_CELL), g_cz = (int)floorf(pos.z / FLORA_CELL);
    int budget = platform_touch_ui() ? VEG_BUDGET / 2 : VEG_BUDGET;
    for (int i = 0; i < VEG_SLOTS && budget > 0; i++) {
        int gx = g_cx + g_order[i][0], gz = g_cz + g_order[i][1];
        VegSlot *s = &g_slots[slot_of(gx, gz)];
        if (s->gx == gx && s->gz == gz) continue;
        s->gx = gx, s->gz = gz;
        s->n = flora_cell(t->world, t->seed, gx, gz, s->tuft);
        budget--;
    }
}

void vegetation_stats(int *planted, int *drawn) {
    int n = 0;
    for (int i = 0; i < VEG_SLOTS; i++)
        if (g_slots[i].gx != INT_MIN) n += g_slots[i].n;
    if (planted) *planted = g_world ? n : 0;
    if (drawn) *drawn = g_drawn;
}

// ---------------------------------------------------------------- el dibujo
// Los colores de la estacion (los de cada mata salen de aca, con su region y su azar).
typedef struct {
    float year, plume, snow;
    bool cattail; // los juncos con su espiga parda: del verano al invierno
    Color stipa_tip, fern, reed, herb;
} VegLook;

// Lo seco de la transicion al desierto (v0.17.0, flora_arid) y de lo chamuscado de las tierras quemadas: paja todo el año;
// en lo negro de ellas, carbonizado (FloraTuft.quemada).
static Color dry_of(Color c, const FloraTuft *t, float v) {
    Color d = mixc(c, shade((Color){ 178, 156, 102, 255 }, v), t->arid / 255.0f);
    return t->quemada ? mixc(d, shade((Color){ 46, 40, 35, 255 }, v), t->quemada / 255.0f) : d;
}

// El pasto: el color del suelo de su region y su estacion (src/world/terrain.c: ground_color).
static Color grass_color(const Climate *c, const FloraTuft *t) {
    const Color green = { 112, 150, 70, 255 }, dry = { 188, 168, 106, 255 }, ochre = { 172, 124, 68, 255 };
    const Color dormant = { 140, 128, 98, 255 }, needles = { 72, 96, 54, 255 }, tundra = { 132, 136, 104, 255 };
    const Color moss = { 96, 124, 92, 255 }, desert = { 170, 150, 100, 255 };
    Color g = mixc(dry, green, c->greenness);
    g = mixc(g, ochre, c->autumn * 0.85f);
    g = mixc(dormant, g, 0.35f + 0.65f * clamp01(c->greenness + c->autumn));
    g = mixc(g, mixc(needles, ochre, c->autumn * 0.3f), t->forest / 255.0f);
    g = mixc(g, tundra, t->high / 255.0f);
    g = mixc(g, moss, t->fjord / 255.0f);
    return dry_of(mixc(g, desert, t->desert / 255.0f * 0.6f), t, 1.0f);
}

static void tri(Vector3 a, Color ca, Vector3 b, Color cb, Vector3 c, Color cc) {
    rlColor4ub(ca.r, ca.g, ca.b, 255);
    rlVertex3f(a.x, a.y, a.z);
    rlColor4ub(cb.r, cb.g, cb.b, 255);
    rlVertex3f(b.x, b.y, b.z);
    rlColor4ub(cc.r, cc.g, cc.b, 255);
    rlVertex3f(c.x, c.y, c.z);
}

// Una hoja de alto h desde b: se abre hacia (ox, oz) (open: m por m de alto) y la dobla (bx, bz) (el
// viento y quien pasa); el largo se conserva: doblada, baja. w: medio ancho de la base, de costado a
// (sx, sz). mid: un quiebre a esa altura (0: una sola pieza), que se dobla menos; wmid: el ancho ahi
// (por el de la base: la pluma de la stipa es mas ancha que su tallo).
static void blade(Vector3 b, float h, float ox, float oz, float open, float bx, float bz, float w, float sx, float sz, Color cb,
                  Color ct, float mid, float wmid, Color cm) {
    float dx = ox * open + bx, dz = oz * open + bz, f2 = dx * dx + dz * dz;
    if (f2 > 0.8f) {
        float k = sqrtf(0.8f / f2);
        dx *= k, dz *= k, f2 = 0.8f;
    }
    Vector3 tip = { b.x + dx * h, b.y + h * sqrtf(1.0f - f2), b.z + dz * h };
    Vector3 l = { b.x - sx * w, b.y, b.z - sz * w }, r = { b.x + sx * w, b.y, b.z + sz * w };
    if (mid <= 0.0f) {
        tri(l, cb, r, cb, tip, ct);
        return;
    }
    // El quiebre: la mitad de abajo casi derecha, la de arriba se dobla.
    float k = mid * mid, wm = w * wmid;
    Vector3 m = { b.x + dx * h * k, b.y + h * mid * sqrtf(1.0f - f2 * k), b.z + dz * h * k };
    Vector3 ml = { m.x - sx * wm, m.y, m.z - sz * wm }, mr = { m.x + sx * wm, m.y, m.z + sz * wm };
    tri(l, cb, r, cb, mr, cm);
    tri(l, cb, mr, cm, ml, cm);
    tri(ml, cm, mr, cm, tip, ct);
}

// Una flor: un rombo doble (de dos lados que se cruzan) en (c), de radio r.
static void blossom(Vector3 c, float r, Color col) {
    Color dark = shade(col, 0.7f);
    Vector3 top = { c.x, c.y + 1.5f * r, c.z }, bot = { c.x, c.y - 0.7f * r, c.z };
    tri((Vector3){ c.x - r, c.y, c.z }, col, (Vector3){ c.x + r, c.y, c.z }, col, top, col);
    tri((Vector3){ c.x - r, c.y, c.z }, dark, bot, dark, (Vector3){ c.x + r, c.y, c.z }, dark);
    tri((Vector3){ c.x, c.y, c.z - r }, col, (Vector3){ c.x, c.y, c.z + r }, col, top, col);
    tri((Vector3){ c.x, c.y, c.z - r }, dark, bot, dark, (Vector3){ c.x, c.y, c.z + r }, dark);
}

// Una mata. h: su alto; lod: 3 de cerca, 2 a media distancia, 1 lejos; (bx, bz): cuanto la doblan
// el viento y quien pasa (m por m de alto); (fx, fz): de costado a la camara (las de una sola hoja
// la miran de frente); wide: cuanto mas anchas las hojas (lejos, donde se dibujan menos matas).
static void draw_tuft(const FloraTuft *t, const Climate *c, const VegLook *L, float h, int lod, float bx, float bz, float fx, float fz,
                      float wide) {
    Vector3 b = { t->x, t->y - 0.03f, t->z };
    float a0 = t->rnd * 6.2832f, v = 0.88f + 0.24f * t->rnd, s = t->size * wide;
    Color snow = { 232, 236, 242, 255 };
    switch ((FloraKind)t->kind) {
    case FLORA_GRASS: {
        // La base, a la sombra; las puntas, al sol (en primavera y verano, de un verde mas claro).
        Color g = grass_color(c, t), cb = shade(g, 0.7f * v);
        Color ct = mixc(mixc(shade(g, 1.18f * v), (Color){ 200, 208, 120, 255 }, 0.22f * c->greenness * (1.0f - t->arid / 255.0f)), snow, L->snow * 0.5f);
        int n = lod == 3 ? 4 : lod;
        for (int j = 0; j < n; j++) {
            float a = a0 + (float)j * 6.2832f / (float)n, ox = cosf(a), oz = sinf(a);
            float hj = h * (0.72f + 0.28f * fmodf(t->rnd * 7.3f + (float)j * 0.37f, 1.0f));
            Vector3 bj = { b.x + ox * 0.05f, b.y, b.z + oz * 0.05f };
            if (n == 1) blade(bj, hj, ox, oz, 0.22f, bx, bz, 0.1f * s, fx, fz, cb, ct, 0.0f, 1.0f, cb);
            else blade(bj, hj, ox, oz, 0.3f, bx, bz, 0.065f * s, -oz, ox, cb, ct, 0.0f, 1.0f, cb);
        }
        break;
    }
    case FLORA_STIPA: { // tallos finos que el viento dobla mas; arriba, la pluma
        Color g = mixc(grass_color(c, t), (Color){ 196, 184, 140, 255 }, 0.35f);
        Color cb = shade(g, 0.6f * v), cm = shade(g, 0.95f * v), ct = mixc(mixc(cm, L->stipa_tip, L->plume), snow, L->snow * 0.6f);
        int n = lod == 3 ? 3 : lod;
        for (int j = 0; j < n; j++) {
            float a = a0 + (float)j * 2.094f + 0.4f, ox = cosf(a), oz = sinf(a);
            float hj = h * (0.8f + 0.2f * fmodf(t->rnd * 5.1f + (float)j * 0.61f, 1.0f));
            if (n == 1) blade(b, hj, ox, oz, 0.18f, bx * 1.3f, bz * 1.3f, 0.06f * s, fx, fz, cb, ct, 0.0f, 1.0f, cm);
            else blade(b, hj, ox, oz, 0.2f, bx * 1.3f, bz * 1.3f, 0.03f * s, -oz, ox, cb, ct, lod == 3 ? 0.6f : 0.0f, 1.8f, cm);
        }
        break;
    }
    case FLORA_FLOWER: { // un tallo, dos hojas y la flor (tulipanes y lirios; en el altiplano, azules y blancas)
        static const Color STEPPE[4] = { { 204, 58, 52, 255 }, { 232, 196, 64, 255 }, { 136, 96, 190, 255 }, { 214, 86, 120, 255 } };
        static const Color HIGH[4] = { { 70, 110, 200, 255 }, { 236, 232, 222, 255 }, { 232, 196, 64, 255 }, { 120, 100, 200, 255 } };
        int pick = (int)(t->rnd * 997.0f) % 4;
        Color petal = t->high > 128 || t->fjord > 128 ? HIGH[pick] : t->forest > 128 ? HIGH[(pick + 1) % 4] : STEPPE[pick];
        Color g = shade(grass_color(c, t), 0.9f), cb = shade(g, 0.6f);
        float f2 = bx * bx + bz * bz, k = f2 > 0.8f ? sqrtf(0.8f / f2) : 1.0f; // la flor, en la punta del tallo (como blade)
        Vector3 head = { b.x + bx * k * h, b.y + h * sqrtf(1.0f - fminf(f2, 0.8f)), b.z + bz * k * h };
        if (lod > 1) {
            blade(b, h, 0.0f, 0.0f, 0.0f, bx, bz, 0.025f * s, fx, fz, cb, g, 0.0f, 1.0f, g);
            blade(b, h * 0.45f, cosf(a0), sinf(a0), 0.5f, bx, bz, 0.04f * s, -sinf(a0), cosf(a0), cb, g, 0.0f, 1.0f, g);
            if (lod == 3) blade(b, h * 0.4f, -cosf(a0), -sinf(a0), 0.5f, bx, bz, 0.04f * s, sinf(a0), -cosf(a0), cb, g, 0.0f, 1.0f, g);
        }
        blossom(head, (0.055f + 0.02f * t->rnd) * s * (lod == 1 ? 1.3f : 1.0f), shade(petal, v));
        break;
    }
    case FLORA_FERN: { // frondas anchas que se abren hacia afuera
        Color cb = shade(L->fern, 0.55f * v), ct = mixc(shade(L->fern, 1.05f * v), snow, L->snow * 0.5f);
        int n = lod == 3 ? 5 : lod == 2 ? 3 : 2;
        for (int j = 0; j < n; j++) {
            float a = a0 + (float)j * 6.2832f / (float)n, ox = cosf(a), oz = sinf(a);
            blade(b, h, ox, oz, 0.7f, bx * 0.6f, bz * 0.6f, 0.09f * s, -oz, ox, cb, ct, 0.0f, 1.0f, cb);
        }
        break;
    }
    case FLORA_HERB: { // hojas anchas grises que se abren desde el pie; en flor, una o dos espigas moradas
        Color herb = dry_of(L->herb, t, 0.85f), cb = shade(herb, 0.62f * v), ct = mixc(shade(herb, 1.15f * v), snow, L->snow * 0.5f);
        int n = lod == 3 ? 6 : lod == 2 ? 4 : 2;
        for (int j = 0; j < n; j++) {
            float a = a0 + (float)j * 6.2832f / (float)n, ox = cosf(a), oz = sinf(a);
            float hj = h * (0.5f + 0.15f * fmodf(t->rnd * 4.3f + (float)j * 0.53f, 1.0f));
            blade(b, hj, ox, oz, 0.55f, bx * 0.5f, bz * 0.5f, 0.07f * s, -oz, ox, cb, ct, 0.0f, 1.0f, cb);
        }
        if (L->plume > 0.05f && lod > 1 && t->arid < 128) { // las espigas: el tomillo y la salvia moradas, algun ajenjo amarillo
            static const Color BLOOM[3] = { { 150, 108, 196, 255 }, { 116, 104, 200, 255 }, { 206, 186, 92, 255 } };
            Color petal = mixc(cb, shade(BLOOM[(int)(t->rnd * 613.0f) % 3], v), L->plume);
            int spikes = lod == 3 ? 2 : 1;
            for (int j = 0; j < spikes; j++) {
                float a = a0 + 1.1f + (float)j * 2.6f, ox = cosf(a) * 0.12f, oz = sinf(a) * 0.12f;
                float f2 = (ox + bx) * (ox + bx) + (oz + bz) * (oz + bz), k = f2 > 0.8f ? sqrtf(0.8f / f2) : 1.0f;
                float hs = h * (0.95f - 0.15f * (float)j);
                blade(b, hs, ox / 0.12f, oz / 0.12f, 0.12f, bx, bz, 0.012f * s, fx, fz, cb, cb, 0.0f, 1.0f, cb);
                Vector3 tip = { b.x + (ox + bx) * k * hs, b.y + hs * sqrtf(1.0f - fminf(f2, 0.8f)), b.z + (oz + bz) * k * hs };
                blossom(tip, 0.03f * s, petal);
                blossom((Vector3){ tip.x, tip.y - 0.05f * s, tip.z }, 0.035f * s, shade(petal, 0.85f));
            }
        }
        break;
    }
    case FLORA_REED: { // tallos altos casi derechos; del verano al invierno, la espiga parda
        Color cb = shade(L->reed, 0.6f * v), cm = shade(L->reed, 0.9f * v), ct = mixc(shade(L->reed, 1.05f * v), snow, L->snow * 0.6f);
        int n = lod == 3 ? 4 : lod == 2 ? 3 : 1;
        for (int j = 0; j < n; j++) {
            float a = a0 + (float)j * 1.5708f, ox = cosf(a), oz = sinf(a);
            float hj = h * (0.75f + 0.25f * fmodf(t->rnd * 3.7f + (float)j * 0.29f, 1.0f));
            Vector3 bj = { b.x + ox * 0.12f, b.y, b.z + oz * 0.12f };
            float w = (n == 1 ? 0.05f : 0.03f) * s, sx = n == 1 ? fx : -oz, sz = n == 1 ? fz : ox;
            blade(bj, hj, ox, oz, 0.07f, bx * 0.7f, bz * 0.7f, w, sx, sz, cb, ct, lod == 3 ? 0.55f : 0.0f, 0.8f, cm);
            if (L->cattail && (j & 1) == 0) { // la espiga, cerca de la punta
                float f = 0.8f, dx = (ox * 0.07f + bx * 0.7f) * hj * f * f, dz = (oz * 0.07f + bz * 0.7f) * hj * f * f;
                Vector3 e = { bj.x + dx, bj.y + hj * f, bj.z + dz };
                Color brown = { 92, 60, 36, 255 };
                float r = 0.045f * s, len = 0.14f * hj;
                tri((Vector3){ e.x - sx * r, e.y, e.z - sz * r }, brown, (Vector3){ e.x + sx * r, e.y, e.z + sz * r }, brown,
                    (Vector3){ e.x, e.y + len * 0.5f, e.z }, brown);
                tri((Vector3){ e.x - sx * r, e.y, e.z - sz * r }, brown, (Vector3){ e.x, e.y - len * 0.5f, e.z }, brown,
                    (Vector3){ e.x + sx * r, e.y, e.z + sz * r }, brown);
            }
        }
        break;
    }
    case FLORA_SEAGRASS: { // cintas finas y largas, verdes, que el mar mece
        Color cb = shade((Color){ 38, 82, 50, 255 }, v), ct = shade((Color){ 96, 152, 82, 255 }, v), cm = mixc(cb, ct, 0.5f);
        int n = lod == 3 ? 5 : lod == 2 ? 3 : 2;
        for (int j = 0; j < n; j++) {
            float a = a0 + (float)j * 6.2832f / (float)n, ox = cosf(a), oz = sinf(a);
            float hj = h * (0.7f + 0.3f * fmodf(t->rnd * 6.1f + (float)j * 0.41f, 1.0f));
            blade(b, hj, ox, oz, 0.12f, bx, bz, 0.035f * s, -oz, ox, cb, ct, lod == 3 ? 0.5f : 0.0f, 1.0f, cm);
        }
        break;
    }
    case FLORA_KELP: { // las algas: cintas anchas con un quiebre, pardas abajo y oliva arriba
        Color cb = shade((Color){ 62, 54, 28, 255 }, v), cm = shade((Color){ 100, 92, 40, 255 }, v), ct = shade((Color){ 132, 122, 54, 255 }, v);
        int n = lod == 3 ? 3 : lod == 2 ? 2 : 1;
        for (int j = 0; j < n; j++) {
            float a = a0 + (float)j * 2.094f, ox = cosf(a), oz = sinf(a), lag = 1.0f + 0.3f * (float)j; // cada cinta, a su ritmo
            float hj = h * (0.8f + 0.2f * fmodf(t->rnd * 3.3f + (float)j * 0.57f, 1.0f));
            float w = (n == 1 ? 0.12f : 0.09f) * s, sx = n == 1 ? fx : -oz, sz = n == 1 ? fz : ox;
            blade(b, hj, ox, oz, 0.08f, bx * lag, bz * lag, w, sx, sz, cb, ct, lod > 1 ? 0.45f : 0.0f, 1.4f, cm);
        }
        break;
    }
    default: break;
    }
}

typedef struct {
    float x, z, r2, grow; // grow: cuanto volvio a crecer (lo calcinado reverdece al desvanecerse)
} Burnt;

// El cuadro: la estacion, el viento y la camara (vegetation_look), para las matas sueltas.
static VegLook g_look;
static Climate g_clim;
static Camera3D g_cam;
static float g_time, g_lean;
static bool g_have_look;

void vegetation_look(Camera3D cam, const Climate *c, float time) {
    Climate cc = *c;
    if (cc.year == 0.0f && cc.greenness == 0.0f && cc.autumn == 0.0f && cc.snow_cover == 0.0f) // sin clima (la galeria): el verano
        cc.year = 0.3f, cc.greenness = 0.8f, cc.wind = 0.3f;
    VegLook L = { .year = cc.year, .plume = flora_plume(cc.year), .snow = clamp01(cc.snow_cover), .stipa_tip = { 214, 210, 188, 255 } };
    L.cattail = cc.year > 0.3f && cc.year < 0.95f;
    float dormant = 1.0f - clamp01(cc.greenness + cc.autumn);
    L.fern = mixc(mixc((Color){ 156, 92, 44, 255 }, (Color){ 70, 116, 56, 255 }, cc.greenness * 1.4f), (Color){ 112, 88, 64, 255 }, dormant);
    L.reed = mixc((Color){ 184, 162, 108, 255 }, (Color){ 88, 124, 62, 255 }, cc.greenness * (1.0f - cc.autumn));
    // Las hierbas aromaticas: el gris verdoso del ajenjo y la salvia; en otoño, pardas; dormidas, grises.
    L.herb = mixc(mixc((Color){ 150, 126, 86, 255 }, (Color){ 120, 142, 104, 255 }, cc.greenness * 1.3f), (Color){ 132, 124, 104, 255 }, dormant);
    g_look = L, g_clim = cc, g_cam = cam, g_time = time, g_lean = flora_lean(cc.wind), g_have_look = true;
}

static uint32_t prop_hash(uint32_t h) {
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    return h ^ (h >> 16);
}

bool vegetation_draw_prop(const char *id, float w, float l, Vector3 pos, float yaw) {
    int kind = !strcmp(id, "mapa.vegetacion.hierba_alta") ? 0 : !strcmp(id, "mapa.vegetacion.mata_hierbas") ? 1
             : !strcmp(id, "mapa.vegetacion.arbusto")                                                    ? 2
                                                                                                          : -1;
    if (kind < 0) return false;
    if (!g_have_look) vegetation_look((Camera3D){ .position = { pos.x + 6.0f, pos.y + 3.0f, pos.z }, .target = pos, .fovy = 55.0f }, &(Climate){ 0 }, 0.0f);
    float k[REGION_COUNT] = { 0 };
    k[REGION_STEPPE] = 1.0f;
    if (g_world) world_region_weights_soft(g_world, pos.x, pos.z, k);
    VegLook L = g_look;
    if (kind == 1) { // las curativas: mas verdes que el ajenjo, y en flor mientras estan verdes
        L.herb = mixc(L.herb, (Color){ 92, 138, 80, 255 }, 0.55f * g_clim.greenness);
        L.plume = fmaxf(L.plume, 0.75f * g_clim.greenness);
    } else if (kind == 2) { // el arbusto: el follaje mas oscuro de las matas de la estepa
        L.herb = mixc(mixc(L.fern, (Color){ 78, 96, 54, 255 }, 0.6f), (Color){ 128, 110, 80, 255 }, 1.0f - clamp01(g_clim.greenness + g_clim.autumn));
        L.plume = 0.0f;
    }
    uint32_t seed = prop_hash((uint32_t)(int)floorf(pos.x * 7.0f) * 73856093u ^ (uint32_t)(int)floorf(pos.z * 7.0f) * 19349663u);
    int n = kind == 0 ? 42 : kind == 1 ? 9 : 11; // la hierba alta, tupida: es un escondite
    float spread = kind == 0 ? 0.5f : 0.45f, rx = fmaxf(l, 0.3f) * spread, rz = fmaxf(w, 0.3f) * spread, cy = cosf(yaw), sy = sinf(yaw);
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling(); // hojas de una sola cara: se ven de los dos lados
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < n; i++) {
        uint32_t h = prop_hash(seed + (uint32_t)i * 0x9E3779B9u);
        float ra = (float)(h & 0x3FF) / 1024.0f, rb = (float)((h >> 10) & 0x3FF) / 1024.0f, rc = (float)((h >> 20) & 0x3FF) / 1024.0f;
        float ang = ra * 6.2832f, rad = powf(rb, 0.6f); // mas tupida al medio
        float lx = cosf(ang) * rad * rx, lz = sinf(ang) * rad * rz;
        FloraTuft t = { 0 };
        t.x = pos.x + lx * cy + lz * sy, t.y = pos.y, t.z = pos.z - lx * sy + lz * cy;
        t.rnd = rc, t.patch = 0.5f;
        t.forest = (unsigned char)(k[REGION_FOREST] * 255.0f), t.high = (unsigned char)(k[REGION_HIGHLAND] * 255.0f);
        t.fjord = (unsigned char)(k[REGION_FJORD] * 255.0f), t.desert = (unsigned char)(k[REGION_DESERT] * 255.0f);
        if (kind == 0) { // la stipa con sus plumas y matas de pasto, de un metro: alcanza para esconderse
            bool stipa = rc < 0.62f;
            t.kind = stipa ? FLORA_STIPA : FLORA_GRASS;
            t.size = stipa ? 1.05f + 0.25f * rb : 1.7f + 0.4f * ra;
        } else {
            t.kind = FLORA_HERB;
            t.size = kind == 1 ? 1.3f + 0.35f * rb : 1.9f + 0.4f * rb;
        }
        float full = flora_height((FloraKind)t.kind, 0.3f, 1.0f, 0.0f); // lo mas alto del año
        float h0 = fmaxf(flora_height((FloraKind)t.kind, g_clim.year, g_clim.greenness, g_clim.autumn), 0.6f * full) * t.size;
        float phase = -(t.x * WIND_DIR.x + t.z * WIND_DIR.y) * 0.45f + t.rnd * 1.5f;
        float sw = g_lean + flora_sway(g_time, g_clim.wind, phase), side = 0.35f * flora_sway(g_time * 1.3f, g_clim.wind, phase + 1.7f);
        float bx = WIND_DIR.x * sw - WIND_DIR.y * side, bz = WIND_DIR.y * sw + WIND_DIR.x * side;
        Vector3 to = { t.x - g_cam.position.x, t.y + h0 * 0.5f - g_cam.position.y, t.z - g_cam.position.z };
        float cd = Vector3Length(to), hd = sqrtf(to.x * to.x + to.z * to.z);
        float fx = hd > 0.01f ? -to.z / hd : 1.0f, fz = hd > 0.01f ? to.x / hd : 0.0f;
        draw_tuft(&t, &g_clim, &L, h0, cd < 12.0f ? 3 : cd < 24.0f ? 2 : 1, bx, bz, fx, fz, 1.0f);
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    return true;
}

void vegetation_draw(const Terrain *t, Camera3D cam, const Climate *c, float time, const FireField *fire, const VegClearing *clear,
                     int nclear, const Vector3 *walkers, int nwalkers) {
    g_drawn = 0;
    if (!g_world || g_world != t->world) return;
    bool touch = platform_touch_ui();
    float radius = touch ? VEG_RADIUS_TOUCH : VEG_RADIUS, thin = touch ? VEG_THIN_TOUCH : VEG_THIN, kmin = touch ? VEG_KEEP_TOUCH : VEG_KEEP;
    float ccx = ((float)g_cx + 0.5f) * FLORA_CELL, ccz = ((float)g_cz + 0.5f) * FLORA_CELL;
    // La estacion.
    float hk[FLORA_KINDS];
    for (int k = 0; k < FLORA_KINDS; k++) hk[k] = flora_height((FloraKind)k, c->year, c->greenness, c->autumn);
    vegetation_look(cam, c, time);
    VegLook L = g_look;
    float lean = g_lean;
    // Los focos y la tierra calcinada cerca.
    Burnt burnt[VEG_BURNT];
    int nb = 0;
    if (fire) {
        float reach = (radius + 12.0f) * (radius + 12.0f);
        for (int i = 0; i < FIRE_MAX && nb < VEG_BURNT; i++) {
            const FireCell *f = &fire->cells[i];
            float dx = f->x - ccx, dz = f->z - ccz;
            if (f->used && dx * dx + dz * dz < reach) burnt[nb++] = (Burnt){ f->x, f->z, 2.2f * 2.2f, 0.0f };
        }
        for (int i = 0; i < SCORCH_MAX && nb < VEG_BURNT; i++) {
            const Scorch *s = &fire->scorch[i];
            float dx = s->x - ccx, dz = s->z - ccz;
            if (s->r > 0.0f && s->age < SCORCH_DAYS_SECONDS && dx * dx + dz * dz < reach)
                burnt[nb++] = (Burnt){ s->x, s->z, s->r * s->r, smooth(0.6f, 1.0f, s->age / SCORCH_DAYS_SECONDS) };
        }
    }
    // Lo que ve la camara: un cono algo mas ancho que la diagonal de la pantalla.
    Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    float hy = tanf(cam.fovy * 0.5f * DEG2RAD), hx = hy * 16.0f / 9.0f;
    float cone = cosf(fminf(atanf(sqrtf(hx * hx + hy * hy)) + 0.2f, 1.5f));
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling(); // hojas de una sola cara: se ven de los dos lados
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < VEG_SLOTS; i++) {
        const VegSlot *sl = &g_slots[i];
        if (!sl->n || sl->gx == INT_MIN || abs(sl->gx - g_cx) > VEG_GRID / 2 || abs(sl->gz - g_cz) > VEG_GRID / 2) continue;
        for (int q = 0; q < sl->n; q++) {
            const FloraTuft *tf = &sl->tuft[q];
            float dx = tf->x - ccx, dz = tf->z - ccz, d = sqrtf(dx * dx + dz * dz);
            if (d > radius) continue;
            // Lejos, menos: cada mata tiene su turno (cut, otro azar que el de su color) y se encoge antes de irse. Hasta
            // thin, keep pasa de 1 en VEG_THIN_FADE: ninguna se encoge, y despues empiezan a irse de a poco.
            const float top = 1.0f + VEG_THIN_FADE;
            float keep = d < thin ? top : top - (top - kmin) * (d - thin) / (radius - thin), cut = fmodf(tf->rnd * 113.0f, 1.0f);
            if (cut > keep) continue;
            float h = hk[tf->kind] * tf->size * smooth(radius, radius - VEG_FADE, d) * smooth(keep, keep - VEG_THIN_FADE, cut);
            bool marine = FLORA_MARINE(tf->kind);
            if (marine) h = fminf(h, SEA_LEVEL - 0.15f - tf->y); // bajo el agua: no asoma
            if (h < 0.04f) continue;
            Vector3 to = { tf->x - cam.position.x, tf->y + h * 0.5f - cam.position.y, tf->z - cam.position.z };
            float cd = Vector3Length(to);
            if (cd > 2.5f && Vector3DotProduct(to, fwd) < cone * cd) continue;
            // La nieve: la del suelo de su celda (src/world/terrain.c); la stipa y los juncos secos asoman.
            float cover = L.snow * (1.0f - 0.6f * tf->desert / 255.0f), above = tf->y - t->look.snowline;
            if (above > 0.0f) continue; // el glaciar
            bool snowy = !marine && (tf->patch < cover * 1.15f - 0.05f || (above > -6.0f && tf->patch < (above + 6.0f) / 6.0f));
            if (snowy) {
                if (tf->kind != FLORA_STIPA && tf->kind != FLORA_REED) continue;
                h -= 0.25f;
                if (h < 0.1f) continue;
            }
            bool gone = false;
            for (int k = 0; k < nclear && !gone; k++) {
                const VegClearing *cl = &clear[k];
                float ex = tf->x - cl->x, ez = tf->z - cl->z;
                gone = ex * ex + ez * ez < cl->r * cl->r;
                if (gone && cl->hl > 0.0f) { // el rectangulo, dentro de su circulo
                    float ca = cosf(cl->yaw), sa = sinf(cl->yaw);
                    gone = fabsf(ex * ca + ez * sa) < cl->hl && fabsf(-ex * sa + ez * ca) < cl->hw;
                }
            }
            for (int k = 0; k < nb && !gone; k++) {
                float ex = tf->x - burnt[k].x, ez = tf->z - burnt[k].z;
                if (ex * ex + ez * ez < burnt[k].r2) {
                    h *= burnt[k].grow;
                    gone = h < 0.04f;
                }
            }
            if (gone) continue;
            // El viento: olas que cruzan el pasto a favor; un poco de costado; y quien pasa la aparta.
            float phase = -(tf->x * WIND_DIR.x + tf->z * WIND_DIR.y) * 0.45f + tf->rnd * 1.5f;
            float s = lean + flora_sway(time, c->wind, phase), side = 0.35f * flora_sway(time * 1.3f, c->wind, phase + 1.7f);
            float bx = WIND_DIR.x * s - WIND_DIR.y * side, bz = WIND_DIR.y * s + WIND_DIR.x * side;
            if (marine) { // el mar: la resaca las lleva hacia la costa y de vuelta (hacia el centro del mundo), despacio
                float r = sqrtf(tf->x * tf->x + tf->z * tf->z) + 1.0f, ph = tf->rnd * 6.2832f + (tf->x + tf->z) * 0.15f;
                float surge = 0.28f * sinf(time * 0.85f + ph) + 0.08f * sinf(time * 2.1f + ph * 1.7f);
                bx = -tf->x / r * surge + 0.05f * sinf(time * 0.6f + ph), bz = -tf->z / r * surge + 0.05f * cosf(time * 0.7f + ph);
            }
            for (int k = 0; k < nwalkers; k++) {
                float ex = tf->x - walkers[k].x, ez = tf->z - walkers[k].z, e = sqrtf(ex * ex + ez * ez);
                float push = flora_trample(e);
                if (push <= 0.0f) continue;
                bx += ex / fmaxf(e, 0.05f) * push * 0.9f, bz += ez / fmaxf(e, 0.05f) * push * 0.9f;
                h *= 1.0f - 0.35f * push;
            }
            float hd = sqrtf(to.x * to.x + to.z * to.z), fx = hd > 0.01f ? -to.z / hd : 1.0f, fz = hd > 0.01f ? to.x / hd : 0.0f;
            int lod = cd < 10.0f ? 3 : cd < 18.0f ? 2 : 1;
            draw_tuft(tf, c, &L, h, lod, bx, bz, fx, fz, 1.0f / sqrtf(fminf(keep, 1.0f)));
            g_drawn++;
        }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}
