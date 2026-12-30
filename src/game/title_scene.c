#include "game/title_scene.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "game/fauna_game.h"
#include "platform.h"
#include "raymath.h"
#include "rlgl.h"
#include "world/vegetation.h"

// ---------------------------------------------------------------- la loma
// La camara esta parada en la cima (en x = z = 0, mirando hacia -Z). El borde de la meseta, a BROW_FAR m a los costados
// y detras de la yurta, se acerca detras del caballo (a unos 11 m), que se para en el: detras de sus patas, el rio del
// video. De ahi la loma cae, y lo que cae no se ve: mas alla del borde, abajo, el paisaje. El borde tapa el pasto cercano
// del video (abajo de y = 265 de 360), que se ve desde el llano.
#define BROW_FAR 14.5f  // m: el borde, lejos
#define BROW_DIP 3.6f   // m: cuanto se acerca detras del caballo
#define BROW_AT (-0.08f) // rad: hacia donde (desde el frente; + a la derecha)
#define BROW_W 0.3f      // rad: en que ancho
#define HILL_H 6.0f      // m: lo que cae del borde de la meseta al pie
#define HILL_TOP 0.6f    // la meseta, en fraccion del radio (el pie, a BROW_FAR / HILL_TOP)
#define HILL_FADE 0.2f   // el pie que se funde con el video, en fraccion del radio
#define HILL_SPAN 1.04f  // la rejilla cubre un poco mas que la loma (lo de afuera, transparente)

// La luz: la que los modelos traen horneada (tools/modelos/lowres.py: SUN, AMBIENT y DIFFUSE), para que la loma vaya con
// ellos; y el tinte de la tarde nublada del video, con el resplandor del fuego.
static const Vector3 SUN_DIR = { -0.45f, 1.0f, -0.3f };
#define AMBIENT 0.55f
#define DIFFUSE 0.45f
static const Color SCENE_TINT = { 242, 230, 214, 255 };
static const Color HORSE_TINT = { 92, 84, 78, 255 }; // el estepario, oscurecido: negro, con su forma

// La camara: el ojo a la altura de una persona, y el horizonte en el del video (y = 193 de 360: mira apenas arriba).
#define CAM_EYE 1.55f    // m, sobre el suelo de la cima
#define CAM_LIFT 0.0234f // la tangente de lo que mira hacia arriba
#define CAM_FOVY 36.0f
#define LOGO_DIST 4.3f // m: a esta distancia, el logo (2 m) ocupa unos 250 de los 640 px
#define LOGO_Y 84.0f   // px: su centro, desde arriba
#define LOGO_H 0.9f    // m: su alto (assets/ui/logo.glb)

// ---------------------------------------------------------------- lo que hay en la cima (m y radianes)
// Como en la referencia: la yurta grande a la derecha, con la puerta hacia la camara y un poco a la izquierda; el armero
// delante de su costado derecho; la fogata delante del armero y la leña junto a la puerta. El caballo, a la izquierda del
// centro, en el borde, de perfil: mira hacia la izquierda, al rio y a las montañas. Los giros de la yurta y del armero, desde
// la camara (facing); el del caballo, el de su modelo (+X, la cabeza, hacia -X: la izquierda; y un poco hacia el fondo).
static const Vector2 YURT_AT = { 3.4f, -11.2f };
#define YURT_TURN (-0.3f)
static const Vector2 RACK_AT = { 3.1f, -8.2f };
#define RACK_TURN 0.0f
static const Vector2 HORSE_AT = { -0.9f, -10.5f };
#define HORSE_YAW (PI - 0.15f)
#define HORSE_ID 0x7171e5u // su lugar de clip (fg_draw_deco_mount)

// Las piedras, las hierbas y lo del campamento. Las hierbas no tienen modelo: las dibuja la vegetacion, con sus hojas.
typedef struct {
    const char *id;
    float x, z, yaw, scale, lift; // lift: m sobre el suelo (la leña de arriba)
} Decor;
static const Decor DECOR[] = {
    { "estructura.campamento.fogata", 2.75f, -6.6f, 0.4f, 1.0f, 0.0f }, // delante del armero
    { "utileria.objeto.lena", 1.25f, -9.7f, 0.25f, 1.0f, 0.0f },       // la leña, junto a la puerta
    { "utileria.objeto.lena", 1.25f, -9.2f, 0.15f, 1.0f, 0.0f },
    { "utileria.objeto.lena", 1.25f, -9.45f, 0.2f, 1.0f, 0.2f },
    // Las piedras: una delante de las manos del caballo, otras adelante y a la izquierda.
    { "mapa.roca.swamp_rockbig_02a", -1.95f, -9.9f, 0.5f, 0.11f, -0.05f },
    { "mapa.roca.rock_01c", -2.3f, -7.0f, 1.2f, 0.075f, -0.05f },
    { "mapa.roca.rock_flat_01c", -2.8f, -6.4f, 2.0f, 0.16f, -0.04f },
    { "mapa.roca.mediana", -4.8f, -10.0f, 0.3f, 0.6f, -0.05f },
    { "mapa.roca.pequena", -0.4f, -9.3f, 0.9f, 1.0f, -0.03f },
    { "mapa.roca.pequena", 0.8f, -10.4f, 2.4f, 0.8f, -0.03f },
    // Las hierbas: matas en flor, arbustos de la estepa y la stipa alta, en el borde.
    { "mapa.vegetacion.mata_hierbas", -3.1f, -8.4f, 0.0f, 1.0f, 0.0f },
    { "mapa.vegetacion.mata_hierbas", -0.9f, -10.1f, 1.0f, 1.0f, 0.0f },
    { "mapa.vegetacion.mata_hierbas", 4.9f, -9.5f, 3.0f, 1.0f, 0.0f },
    { "mapa.vegetacion.mata_hierbas", -5.6f, -12.2f, 4.0f, 1.0f, 0.0f },
    { "mapa.vegetacion.arbusto", -3.6f, -11.8f, 0.5f, 1.0f, 0.0f },
    { "mapa.vegetacion.arbusto", -5.9f, -10.6f, 1.5f, 1.0f, 0.0f },
    { "mapa.vegetacion.arbusto", -3.4f, -7.6f, 2.5f, 1.0f, 0.0f },
    { "mapa.vegetacion.hierba_alta", -7.0f, -12.3f, 2.0f, 1.0f, 0.0f },
};
#define DECOR_COUNT ((int)(sizeof(DECOR) / sizeof(DECOR[0])))

static float hash2(int x, int z) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}

static float vnoise(float x, float z) { // ruido de valores, de 0 a 1
    int ix = (int)floorf(x), iz = (int)floorf(z);
    float fx = x - (float)ix, fz = z - (float)iz;
    fx = fx * fx * (3.0f - 2.0f * fx), fz = fz * fz * (3.0f - 2.0f * fz);
    float a = hash2(ix, iz), b = hash2(ix + 1, iz), c = hash2(ix, iz + 1), d = hash2(ix + 1, iz + 1);
    return a + (b - a) * fx + (c - a) * fz + (a - b - c + d) * fx * fz;
}

// El borde de la meseta: a que distancia de la camara (m) esta en la direccion de (x, z).
static float brow(float x, float z) {
    float k = (atan2f(x, -z) - BROW_AT) / BROW_W;
    return BROW_FAR - BROW_DIP * expf(-k * k);
}

// La distancia a la camara en fraccion del radio de la loma en esa direccion: HILL_TOP en el borde, 1 en el pie.
static float hill_r(float x, float z) { return sqrtf(x * x + z * z) * HILL_TOP / brow(x, z); }

float ts_hill_height(float x, float z) {
    float t = Clamp((1.0f - hill_r(x, z)) / (1.0f - HILL_TOP), 0.0f, 1.0f);
    float s = t * t * (3.0f - 2.0f * t); // de 0 en el pie a 1 en la meseta
    float bumps = (vnoise(x * 0.22f, z * 0.22f) - 0.5f) * 0.9f + (vnoise(x * 0.7f + 7.0f, z * 0.7f) - 0.5f) * 0.25f;
    return HILL_H * s + bumps * (1.0f - 0.7f * s); // la meseta, casi pareja
}

static float edge_alpha(float x, float z) { // 1 adentro, 0 en el pie: se funde con el video
    float t = Clamp((1.0f - hill_r(x, z)) / HILL_FADE, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

static unsigned char u8(float v) { return (unsigned char)Clamp(v, 0.0f, 255.0f); }

// El pasto de la cima, como en la referencia: oliva seco, con manchas amarillas.
static Color grass_color(float x, float z, float shade, float alpha) {
    float n = vnoise(x * 0.5f, z * 0.5f), dry = vnoise(x * 0.15f + 31.0f, z * 0.15f);
    float k = shade * (float)SCENE_TINT.r / 255.0f;
    return (Color){ u8((92.0f + 30.0f * n + 45.0f * dry) * k), u8((92.0f + 22.0f * n + 18.0f * dry) * k),
                    u8((44.0f + 10.0f * n + 8.0f * dry) * k), u8(255.0f * alpha) };
}

static Mesh new_mesh(int tris) {
    Mesh m = { 0 };
    m.triangleCount = tris, m.vertexCount = tris * 3;
    m.vertices = (float *)MemAlloc((unsigned)m.vertexCount * 3 * sizeof(float));
    m.texcoords = (float *)MemAlloc((unsigned)m.vertexCount * 2 * sizeof(float));
    m.colors = (unsigned char *)MemAlloc((unsigned)m.vertexCount * 4);
    return m;
}

static void put_vertex(Mesh *m, int v, Vector3 p, Color c) {
    m->vertices[v * 3 + 0] = p.x, m->vertices[v * 3 + 1] = p.y, m->vertices[v * 3 + 2] = p.z;
    m->colors[v * 4 + 0] = c.r, m->colors[v * 4 + 1] = c.g, m->colors[v * 4 + 2] = c.b, m->colors[v * 4 + 3] = c.a;
}

// La loma: facetada, una cara por triangulo, con la luz horneada en su color.
static Mesh hill_mesh(void) {
    const int n = TS_GRID;
    Mesh m = new_mesh(n * n * 2);
    Vector3 sun = Vector3Normalize(SUN_DIR);
    const float half = BROW_FAR / HILL_TOP * HILL_SPAN; // alrededor de la camara
    float x0 = -half, z0 = -half, dx = 2.0f * half / (float)n, dz = dx;
    int v = 0;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            Vector3 p[4];
            for (int k = 0; k < 4; k++) {
                float x = x0 + dx * (float)(i + (k & 1)), z = z0 + dz * (float)(j + (k >> 1));
                p[k] = (Vector3){ x, ts_hill_height(x, z), z };
            }
            static const int TRI[2][3] = { { 0, 2, 1 }, { 1, 2, 3 } }; // de frente desde arriba
            for (int t = 0; t < 2; t++) {
                Vector3 a = p[TRI[t][0]], b = p[TRI[t][1]], c = p[TRI[t][2]];
                Vector3 nrm = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
                float shade = AMBIENT + DIFFUSE * fmaxf(0.0f, Vector3DotProduct(nrm, sun));
                Vector3 mid = Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1.0f / 3.0f);
                Color col = grass_color(mid.x, mid.z, shade, edge_alpha(mid.x, mid.z));
                put_vertex(&m, v++, a, col), put_vertex(&m, v++, b, col), put_vertex(&m, v++, c, col);
            }
        }
    UploadMesh(&m, false);
    return m;
}

static Vector3 ground(Vector2 at) { return (Vector3){ at.x, ts_hill_height(at.x, at.y), at.y }; }

// La loma, como se dibuja (hill_mesh): para el piso de adentro de la yurta (props_set_floor, src/sim/recinto.h).
static bool hill_floor(void *ctx, float x, float z, float *y) {
    (void)ctx;
    *y = ts_hill_height(x, z);
    return true;
}

// El giro (yaw, rad) con que el frente (+X) de lo que esta en at mira a la camara (en el origen), mas turn.
static float facing(Vector2 at, float turn) { return atan2f(at.y, -at.x) + turn; }

static bool near(float x, float z, Vector2 at, float r) { return (x - at.x) * (x - at.x) + (z - at.y) * (z - at.y) < r * r; }

// Lo que queda libre de pasto: la yurta, el armero con lo apoyado, la fogata y la leña.
static bool bare(float x, float z) {
    return near(x, z, YURT_AT, 2.6f) || near(x, z, RACK_AT, 1.3f) || near(x, z, (Vector2){ DECOR[0].x, DECOR[0].z }, 0.8f) ||
           near(x, z, (Vector2){ DECOR[1].x, DECOR[1].z }, 0.6f);
}

// Las matas: tres hojas finas cada una, oscuras al pie y claras en la punta. Solo en lo que se ve de la meseta: de 4,5 a
// 16 m de la camara, y hasta un poco mas alla del borde, para que asomen contra el paisaje.
static Mesh grass_mesh(void) {
    Mesh m = new_mesh(TS_TUFTS * 3);
    uint32_t seed = 2024u;
    int v = 0, placed = 0;
    for (int tries = 0; placed < TS_TUFTS && tries < TS_TUFTS * 20; tries++) {
        seed = seed * 1664525u + 1013904223u;
        float u = (float)(seed >> 8) / 16777216.0f;
        seed = seed * 1664525u + 1013904223u;
        float ang = ((float)(seed >> 8) / 16777216.0f * 2.0f - 1.0f) * 0.62f;
        float d = sqrtf(4.5f * 4.5f + (16.0f * 16.0f - 4.5f * 4.5f) * u); // parejas por m2
        float x = sinf(ang) * d, z = -cosf(ang) * d;
        if (hill_r(x, z) > HILL_TOP + 0.03f || bare(x, z)) continue;
        float y = ts_hill_height(x, z), h = 0.18f + 0.34f * hash2(placed, 7) * hash2(placed, 9) + 0.1f * hash2(placed, 5);
        float dry = vnoise(x * 0.15f + 31.0f, z * 0.15f), k = (float)SCENE_TINT.r / 255.0f * (0.8f + 0.2f * hash2(placed, 11));
        Color foot = { u8(62.0f * k), u8(64.0f * k), u8(32.0f * k), 255 };
        Color tip = { u8((130.0f + 50.0f * dry) * k), u8((126.0f + 26.0f * dry) * k), u8((64.0f + 16.0f * dry) * k), 255 };
        for (int b = 0; b < 3; b++) {
            float a = 2.1f * (float)b + 6.28f * hash2(placed, b), lean = 0.12f + 0.18f * hash2(b, placed);
            Vector3 side = { cosf(a) * 0.035f, 0.0f, sinf(a) * 0.035f };
            Vector3 base = { x + side.z * 1.5f, y - 0.02f, z - side.x * 1.5f };
            put_vertex(&m, v++, Vector3Subtract(base, side), foot);
            put_vertex(&m, v++, Vector3Add(base, side), foot);
            put_vertex(&m, v++, (Vector3){ base.x - sinf(a) * lean, y + h, base.z + cosf(a) * lean }, tip);
        }
        placed++;
    }
    m.triangleCount = placed * 3, m.vertexCount = v;
    UploadMesh(&m, false);
    return m;
}

// ---------------------------------------------------------------- el video
// Los colores del GIF, como indices de su paleta: cada color, buscado en una tabla de hash. Si hubiera mas de 256 (no
// con la paleta de ffmpeg), o la tabla se llenara, el mas parecido de los que ya estan.
static int nearest(const TitleScene *s, int colors, Color c) {
    int best = 0, dmin = 1 << 30;
    for (int p = 0; p < colors; p++) {
        int dr = s->palette[p].r - c.r, dg = s->palette[p].g - c.g, db = s->palette[p].b - c.b;
        if (dr * dr + dg * dg + db * db < dmin) dmin = dr * dr + dg * dg + db * db, best = p;
    }
    return best;
}

static bool index_frames(TitleScene *s, const Color *px, int count) {
    enum { SLOTS = 1024, FULL = 768 };
    uint32_t key[SLOTS];
    unsigned char val[SLOTS];
    memset(key, 0, sizeof(key));
    int colors = 0, used = 0;
    for (int i = 0; i < count; i++) {
        uint32_t c = ((uint32_t)px[i].r << 16) | ((uint32_t)px[i].g << 8) | px[i].b, k = c + 1u;
        uint32_t h = (c * 2654435761u) >> 22; // 10 bits
        while (key[h] && key[h] != k) h = (h + 1u) & (SLOTS - 1u);
        if (key[h]) {
            s->index[i] = val[h];
            continue;
        }
        int idx = colors < 256 ? colors : nearest(s, colors, px[i]);
        if (colors < 256) s->palette[colors++] = (Color){ px[i].r, px[i].g, px[i].b, 255 };
        if (used < FULL) key[h] = k, val[h] = (unsigned char)idx, used++;
        s->index[i] = (unsigned char)idx;
    }
    return colors > 0;
}

static void show_frame(TitleScene *s, int f) {
    const unsigned char *src = s->index + (size_t)f * (size_t)(s->w * s->h);
    for (int i = 0; i < s->w * s->h; i++) s->rgba[i] = s->palette[src[i]];
    UpdateTexture(s->frame, s->rgba);
    s->shown = f;
}

static bool load_video(TitleScene *s) {
    const char *rel = "assets/ui/fondo_titulo.gif";
    const char *path = platform_asset_path(rel);
    int frames = 0;
    Image anim = platform_asset_exists(path) ? LoadImageAnim(path, &frames) : (Image){ 0 };
    bool ok = anim.data && frames > 0 && anim.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    platform_note_asset(rel, ok);
    if (!ok) {
        if (anim.data) UnloadImage(anim);
        return false;
    }
    s->w = anim.width, s->h = anim.height, s->frames = frames;
    s->index = (unsigned char *)MemAlloc((unsigned)(s->w * s->h * frames));
    s->rgba = (Color *)MemAlloc((unsigned)(s->w * s->h) * sizeof(Color));
    if (!s->index || !s->rgba || !index_frames(s, (const Color *)anim.data, s->w * s->h * frames)) {
        UnloadImage(anim);
        return false;
    }
    UnloadImage(anim);
    Image one = { .data = s->rgba, .width = s->w, .height = s->h, .mipmaps = 1, .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    for (int i = 0; i < s->w * s->h; i++) s->rgba[i] = s->palette[s->index[i]];
    s->frame = LoadTextureFromImage(one); // la imagen es nuestra: no se descarga
    SetTextureFilter(s->frame, TEXTURE_FILTER_POINT);
    s->shown = 0;
    return s->frame.id != 0;
}

// ---------------------------------------------------------------- la escena
bool ts_init(TitleScene *s, Props *props, const Inventory *inv) {
    memset(s, 0, sizeof(*s));
    s->video = load_video(s);
    if (!s->video) return false;
    s->props = props, s->inv = inv;
    s->yurt = inventory_find(inv, "estructura.vivienda.yurta_comun");
    s->rack = inventory_find(inv, "estructura.campamento.armero");
    s->horse = inventory_find(inv, "animal.montura.caballo_estepario");
    static const char *const WEAPONS[TS_WEAPONS] = { "utileria.objeto.aljaba",     "arma.larga.lanza", "arma.larga.lanza",
                                                     "arma.distancia.arco_simple", "arma.distancia.arco_simple", "escudo.mano.umbo" };
    for (int i = 0; i < TS_WEAPONS; i++) s->weapon[i] = inventory_find(inv, WEAPONS[i]);
    for (int i = 0; i < DECOR_COUNT && i < TS_DECOR; i++) s->decor[i] = inventory_find(inv, DECOR[i].id);
    float eye = ts_hill_height(0.0f, 0.0f) + CAM_EYE;
    s->cam = (Camera3D){ .position = { 0.0f, eye, 0.0f }, .target = { 0.0f, eye + 20.0f * CAM_LIFT, -20.0f }, .up = { 0, 1, 0 },
                         .fovy = CAM_FOVY, .projection = CAMERA_PERSPECTIVE };
    s->hill = LoadModelFromMesh(hill_mesh());
    s->grass = LoadModelFromMesh(grass_mesh());
    s->scene = true;
    const char *rel = "assets/ui/logo.glb", *path = platform_asset_path(rel);
    if (platform_asset_exists(path)) {
        s->logo = LoadModel(path);
        s->has_logo = s->logo.meshCount > 0;
        for (int i = 0; s->has_logo && i < s->logo.materialCount; i++)
            SetTextureFilter(s->logo.materials[i].maps[MATERIAL_MAP_ALBEDO].texture, TEXTURE_FILTER_POINT);
    }
    platform_note_asset(rel, s->has_logo);
    return true;
}

void ts_unload(TitleScene *s) {
    if (s->frame.id) UnloadTexture(s->frame);
    if (s->index) MemFree(s->index);
    if (s->rgba) MemFree(s->rgba);
    if (s->scene) UnloadModel(s->hill), UnloadModel(s->grass);
    if (s->has_logo) UnloadModel(s->logo);
    memset(s, 0, sizeof(*s));
}

bool ts_ready(const TitleScene *s) { return s->video; }
bool ts_has_logo(const TitleScene *s) { return s->has_logo; }

// Una pieza apoyada (un asta, un arco, un escudo), en el marco del armero: su +Y (la hoja o el asta) a lo largo de dir,
// con lo mas bajo de su caja (min_y) en foot; su +X (el frente), hacia el frente del armero.
static Matrix leaning(Vector3 foot, Vector3 dir, float min_y) {
    Vector3 y = Vector3Normalize(dir);
    Vector3 z = Vector3Normalize(Vector3CrossProduct((Vector3){ 1.0f, 0.0f, 0.0f }, y));
    Vector3 x = Vector3CrossProduct(y, z);
    Vector3 t = Vector3Subtract(foot, Vector3Scale(y, min_y));
    return (Matrix){ x.x, y.x, z.x, t.x, x.y, y.y, z.y, t.y, x.z, y.z, z.z, t.z, 0.0f, 0.0f, 0.0f, 1.0f };
}

// El armero y lo apoyado, como en la referencia, de izquierda a derecha vistos desde la camara: la aljaba al pie, dos
// lanzas contra el travesaño, los dos arcos colgados de el y el escudo del umbo al pie. En el marco del armero: x, hacia su
// frente; z, a lo largo del travesaño (+z, a la izquierda de la camara).
static void draw_rack(TitleScene *s) {
    Vector3 at = ground(RACK_AT);
    float yaw = facing(RACK_AT, RACK_TURN);
    props_draw_item(s->props, s->rack, at, yaw, 1.0f);
    BoundingBox rb;
    float beam = props_model_box(s->props, s->rack, &rb) ? 0.9f * rb.max.y : 1.55f; // el travesaño
    Matrix place = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(at.x, at.y, at.z));
    static const struct {
        Vector3 foot, rest;
        bool beam; // rest.y: el travesaño
    } LEAN[TS_WEAPONS] = {
        { { 0.55f, 0.0f, 0.85f }, { 0.38f, 1.0f, 0.82f }, false },  // la aljaba
        { { 0.8f, 0.0f, 0.5f }, { 0.09f, 0.0f, 0.42f }, true },     // una lanza
        { { 0.85f, 0.0f, 0.15f }, { 0.09f, 0.0f, 0.12f }, true },   // la otra
        { { 0.2f, 0.12f, -0.2f }, { 0.1f, 0.0f, -0.22f }, true },   // un arco, colgado
        { { 0.24f, 0.1f, -0.45f }, { 0.1f, 0.0f, -0.42f }, true },  // el otro
        { { 0.62f, 0.0f, -0.78f }, { 0.48f, 1.0f, -0.82f }, false }, // el escudo
    };
    for (int i = 0; i < TS_WEAPONS; i++) {
        BoundingBox b;
        if (!s->weapon[i] || !props_model_box(s->props, s->weapon[i], &b)) continue;
        Vector3 rest = LEAN[i].rest;
        if (LEAN[i].beam) rest.y = beam;
        Matrix m = leaning(LEAN[i].foot, Vector3Subtract(rest, LEAN[i].foot), b.min.y);
        props_draw_item_matrix(s->props, s->weapon[i], MatrixMultiply(m, place));
    }
}

// Las piedras (a su escala), la leña, la fogata y el caldero; y las hierbas, con las hojas de la vegetacion, de fin del
// verano, mecidas por el viento.
static void draw_decor(TitleScene *s, float time) {
    Climate clim = { 0 };
    clim.year = 0.45f, clim.greenness = 0.6f, clim.wind = 0.45f;
    vegetation_look(s->cam, &clim, time);
    for (int i = 0; i < DECOR_COUNT && i < TS_DECOR; i++) {
        const Decor *d = &DECOR[i];
        if (!s->decor[i]) continue;
        Vector3 at = ground((Vector2){ d->x, d->z });
        at.y += d->lift;
        if (d->scale != 1.0f) {
            Matrix m = MatrixMultiply(MatrixMultiply(MatrixScale(d->scale, d->scale, d->scale), MatrixRotateY(d->yaw)),
                                      MatrixTranslate(at.x, at.y, at.z));
            props_draw_item_matrix(s->props, s->decor[i], m);
        } else {
            props_draw_item(s->props, s->decor[i], at, d->yaw, 1.0f);
        }
    }
}

// El caballo negro, en reposo y respirando, con su silla (la silla, sin oscurecer).
static void draw_horse(TitleScene *s, float time) {
    Vector3 seat;
    props_set_tint(HORSE_TINT);
    bool ok = fg_draw_deco_mount(s->props, s->inv, HORSE_ID, BREED_STEPPE, ground(HORSE_AT), HORSE_YAW + PI / 2.0f, "idle", 0.0f,
                                 time, false, &seat);
    props_set_tint(SCENE_TINT);
    if (ok) fg_draw_saddle_item(s->props, s->inv, seat, HORSE_YAW);
}

// El logo frente a la camara, centrado y a LOGO_Y px de arriba: se mece despacio, y su brillo va y viene.
static void draw_logo(TitleScene *s, Camera3D cam, float time, int h) {
    Vector3 f = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 r = Vector3Normalize(Vector3CrossProduct(f, cam.up)), u = Vector3CrossProduct(r, f);
    float half = LOGO_DIST * tanf(cam.fovy * 0.5f * DEG2RAD);
    float up = ((float)h * 0.5f - LOGO_Y) / ((float)h * 0.5f) * half + 0.02f * sinf(time * 0.8f);
    Vector3 c = Vector3Add(Vector3Add(cam.position, Vector3Scale(f, LOGO_DIST)), Vector3Scale(u, up));
    Vector3 x = Vector3Negate(f), z = Vector3Negate(r); // su frente (+X), a la camara; su -Z, a la derecha
    Matrix basis = { x.x, u.x, z.x, c.x, x.y, u.y, z.y, c.y, x.z, u.z, z.z, c.z, 0.0f, 0.0f, 0.0f, 1.0f };
    Matrix sway = MatrixMultiply(MatrixTranslate(0.0f, -0.5f * LOGO_H, 0.0f), MatrixRotateY(0.16f * sinf(time * 0.45f)));
    Matrix saved = s->logo.transform;
    s->logo.transform = MatrixMultiply(MatrixMultiply(saved, sway), basis);
    float k = 0.9f + 0.1f * sinf(time * 1.3f);
    DrawModel(s->logo, (Vector3){ 0, 0, 0 }, 1.0f, (Color){ u8(255.0f * k), u8(255.0f * k), u8(245.0f * k), 255 });
    s->logo.transform = saved;
}

void ts_draw(TitleScene *s, float time, int w, int h, bool logo) {
    if (!s->video) return;
    int f = (int)(time * TS_FPS) % s->frames;
    if (f != s->shown) show_frame(s, f);
    DrawTexturePro(s->frame, (Rectangle){ 0, 0, (float)s->w, (float)s->h }, (Rectangle){ 0, 0, (float)w, (float)h },
                   (Vector2){ 0, 0 }, 0.0f, WHITE);
    BeginMode3D(s->cam);
    DrawModel(s->hill, (Vector3){ 0, 0, 0 }, 1.0f, WHITE);
    rlDisableBackfaceCulling(); // las hojas se ven de los dos lados
    DrawModel(s->grass, (Vector3){ 0, 0, 0 }, 1.0f, WHITE);
    rlEnableBackfaceCulling();
    Color tint = props_get_tint();
    props_set_tint(SCENE_TINT);
    const float half = BROW_FAR / HILL_TOP * HILL_SPAN; // la rejilla de hill_mesh
    const RecintoGrilla floor_grid = { hill_floor, NULL, 2.0f * half / (float)TS_GRID, -half, -half, 1u };
    props_set_floor(&floor_grid, s->cam.position);
    if (s->yurt) props_draw_item(s->props, s->yurt, ground(YURT_AT), facing(YURT_AT, YURT_TURN), 1.0f);
    props_set_floor(NULL, s->cam.position);
    if (s->rack) draw_rack(s);
    draw_decor(s, time);
    if (s->horse) draw_horse(s, time);
    props_set_tint(tint);
    if (logo && s->has_logo) draw_logo(s, s->cam, time, h);
    EndMode3D();
}
