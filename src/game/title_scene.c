#include "game/title_scene.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "platform.h"
#include "raymath.h"
#include "rlgl.h"

// ---------------------------------------------------------------- la loma
#define HILL_H 3.6f    // m: lo alto de la loma
#define HILL_RX 14.0f  // m: su radio a lo largo de x
#define HILL_RZ 10.0f  // y a lo largo de z
#define HILL_TOP 0.34f // la meseta de arriba, en fraccion del radio: donde van la yurta, el armero y el caballo
#define HILL_FADE 0.2f // el borde que se funde con el video, en fraccion del radio
#define HILL_SPAN 1.04f // la rejilla cubre un poco mas que la loma (lo de afuera, transparente)

// La luz: la que los modelos traen horneada (tools/modelos/lowres.py: SUN, AMBIENT y DIFFUSE), para que la loma vaya con
// ellos; y el tinte de la tarde nublada del video, con el resplandor del fuego.
static const Vector3 SUN_DIR = { -0.45f, 1.0f, -0.3f };
#define AMBIENT 0.55f
#define DIFFUSE 0.45f
static const Color SCENE_TINT = { 226, 210, 192, 255 };

// ---------------------------------------------------------------- lo que hay en la loma (m y radianes)
// En la meseta, a la derecha de los botones del menu, el armero y la yurta; abajo, en la ladera y en primer plano (donde
// no hay menu), el caballo. Los giros, desde la camara (facing): la puerta de la yurta y el frente del armero, hacia ella
// (y un poco hacia el centro); el caballo, casi de espaldas, mira hacia la loma y el fuego del video.
static const Vector3 YURT_AT = { 0.6f, 0.0f, -0.6f };
#define YURT_TURN (-0.35f)
static const Vector3 RACK_AT = { -2.9f, 0.0f, 1.6f };
#define RACK_TURN (-0.25f)
static const Vector3 HORSE_AT = { -2.0f, 0.0f, 7.5f };
#define HORSE_TURN (PI + 0.15f)

// La camara, quieta, mirando derecho (hacia -Z), con el ojo a la altura de la meseta: su horizonte, el del video. Y el
// logo frente a ella.
static const Vector3 CAM_AT = { -8.1f, 4.1f, 20.0f };
static const Vector3 CAM_LOOK = { -8.1f, 3.7f, 0.0f };
#define CAM_FOVY 36.0f
#define LOGO_DIST 4.3f // m: a esta distancia, el logo (2 m) ocupa unos 250 de los 640 px
#define LOGO_Y 84.0f   // px: su centro, desde arriba
#define LOGO_H 0.9f    // m: su alto (assets/ui/logo.glb)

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

static float hill_r(float x, float z) { return sqrtf((x / HILL_RX) * (x / HILL_RX) + (z / HILL_RZ) * (z / HILL_RZ)); }

float ts_hill_height(float x, float z) {
    float t = Clamp((1.0f - hill_r(x, z)) / (1.0f - HILL_TOP), 0.0f, 1.0f);
    float s = t * t * (3.0f - 2.0f * t); // de 0 en el pie a 1 en la meseta
    float bumps = (vnoise(x * 0.22f, z * 0.22f) - 0.5f) * 0.9f + (vnoise(x * 0.7f + 7.0f, z * 0.7f) - 0.5f) * 0.25f;
    return HILL_H * s + bumps * (1.0f - 0.85f * s); // la meseta, casi pareja
}

static float edge_alpha(float x, float z) { // 1 adentro, 0 en el borde: se funde con el video
    float t = Clamp((1.0f - hill_r(x, z)) / HILL_FADE, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

static unsigned char u8(float v) { return (unsigned char)Clamp(v, 0.0f, 255.0f); }

// El pasto de la estepa, como el del video: verde oliva con manchas secas.
static Color grass_color(float x, float z, float shade, float alpha) {
    float n = vnoise(x * 0.5f, z * 0.5f), dry = vnoise(x * 0.15f + 31.0f, z * 0.15f);
    float k = shade * (float)SCENE_TINT.r / 255.0f;
    return (Color){ u8((84.0f + 30.0f * n + 50.0f * dry) * k), u8((98.0f + 26.0f * n + 22.0f * dry) * k),
                    u8((46.0f + 12.0f * n + 10.0f * dry) * k * 0.95f), u8(255.0f * alpha) };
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
    float x0 = -HILL_RX * HILL_SPAN, z0 = -HILL_RZ * HILL_SPAN;
    float dx = 2.0f * HILL_RX * HILL_SPAN / (float)n, dz = 2.0f * HILL_RZ * HILL_SPAN / (float)n;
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

// El giro (yaw, rad) con que el frente (+X) de lo que esta en at mira a la camara, mas turn.
static float facing(Vector3 at, float turn) { return atan2f(-(CAM_AT.z - at.z), CAM_AT.x - at.x) + turn; }

// Lo que queda libre de pasto: la yurta y el armero.
static bool bare(float x, float z) {
    float yx = x - YURT_AT.x, yz = z - YURT_AT.z, rx = x - RACK_AT.x, rz = z - RACK_AT.z;
    return yx * yx + yz * yz < 2.7f * 2.7f || rx * rx + rz * rz < 1.4f * 1.4f;
}

// Las matas: tres hojas finas cada una, oscuras al pie y claras en la punta, con la misma luz y el mismo borde.
static Mesh grass_mesh(void) {
    Mesh m = new_mesh(TS_TUFTS * 3);
    uint32_t seed = 2024u;
    int v = 0, placed = 0;
    for (int tries = 0; placed < TS_TUFTS && tries < TS_TUFTS * 20; tries++) {
        seed = seed * 1664525u + 1013904223u;
        float x = ((float)(seed >> 8) / 16777216.0f * 2.0f - 1.0f) * HILL_RX;
        seed = seed * 1664525u + 1013904223u;
        float z = ((float)(seed >> 8) / 16777216.0f * 2.0f - 1.0f) * HILL_RZ;
        float a = edge_alpha(x, z);
        if (a <= 0.05f || bare(x, z)) continue;
        float y = ts_hill_height(x, z), h = 0.25f + 0.45f * hash2(placed, 7), dry = vnoise(x * 0.15f + 31.0f, z * 0.15f);
        float k = (float)SCENE_TINT.r / 255.0f * (0.8f + 0.2f * hash2(placed, 11));
        Color foot = { u8(44.0f * k), u8(52.0f * k), u8(26.0f * k), u8(255.0f * a) };
        Color tip = { u8((120.0f + 60.0f * dry) * k), u8((124.0f + 30.0f * dry) * k), u8((62.0f + 18.0f * dry) * k), u8(255.0f * a) };
        for (int b = 0; b < 3; b++) {
            float ang = 2.1f * (float)b + 6.28f * hash2(placed, b), lean = 0.12f + 0.18f * hash2(b, placed);
            Vector3 side = { cosf(ang) * 0.035f, 0.0f, sinf(ang) * 0.035f };
            Vector3 base = { x + side.z * 1.5f, y - 0.02f, z - side.x * 1.5f };
            put_vertex(&m, v++, Vector3Subtract(base, side), foot);
            put_vertex(&m, v++, Vector3Add(base, side), foot);
            put_vertex(&m, v++, (Vector3){ base.x - sinf(ang) * lean, y + h, base.z + cosf(ang) * lean }, tip);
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
    s->props = props;
    s->yurt = inventory_find(inv, "estructura.vivienda.yurta_comun");
    s->rack = inventory_find(inv, "estructura.campamento.armero");
    s->horse = inventory_find(inv, "animal.montura.caballo_estepario");
    static const char *const WEAPONS[TS_WEAPONS] = { "arma.larga.lanza", "arma.larga.guja", "arma.larga.lanza",
                                                     "escudo.mano.cuero", "escudo.mano.umbo" };
    for (int i = 0; i < TS_WEAPONS; i++) s->weapon[i] = inventory_find(inv, WEAPONS[i]);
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

// Una pieza apoyada (un asta, un escudo), en el marco del armero: su +Y (la hoja o el asta) a lo largo de dir, con lo
// mas bajo de su caja (min_y) en foot; su +X (el frente), hacia el frente del armero.
static Matrix leaning(Vector3 foot, Vector3 dir, float min_y) {
    Vector3 y = Vector3Normalize(dir);
    Vector3 z = Vector3Normalize(Vector3CrossProduct((Vector3){ 1.0f, 0.0f, 0.0f }, y));
    Vector3 x = Vector3CrossProduct(y, z);
    Vector3 t = Vector3Subtract(foot, Vector3Scale(y, min_y));
    return (Matrix){ x.x, y.x, z.x, t.x, x.y, y.y, z.y, t.y, x.z, y.z, z.z, t.z, 0.0f, 0.0f, 0.0f, 1.0f };
}

// El armero y lo apoyado: dos lanzas y la guja contra el travesaño, por delante; los escudos al pie.
static void draw_rack(TitleScene *s) {
    Vector3 at = { RACK_AT.x, ts_hill_height(RACK_AT.x, RACK_AT.z), RACK_AT.z };
    float yaw = facing(RACK_AT, RACK_TURN);
    props_draw_item(s->props, s->rack, at, yaw, 1.0f);
    BoundingBox rb;
    float beam = props_model_box(s->props, s->rack, &rb) ? 0.9f * rb.max.y : 1.55f; // el travesaño
    Matrix place = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(at.x, at.y, at.z));
    static const struct { Vector3 foot, rest; } LEAN[TS_WEAPONS] = {
        { { 0.95f, 0.0f, -0.62f }, { 0.09f, 0.0f, -0.48f } }, // la lanza
        { { 0.88f, 0.0f, 0.05f }, { 0.09f, 0.0f, -0.02f } },  // la guja
        { { 1.05f, 0.0f, 0.55f }, { 0.09f, 0.0f, 0.42f } },   // otra lanza
        { { 0.62f, 0.0f, -0.25f }, { 0.48f, 1.0f, -0.25f } }, // el escudo de cuero, al pie
        { { 0.7f, 0.0f, 0.75f }, { 0.55f, 1.0f, 0.8f } },     // el del umbo
    };
    for (int i = 0; i < TS_WEAPONS; i++) {
        BoundingBox b;
        if (!s->weapon[i] || !props_model_box(s->props, s->weapon[i], &b)) continue;
        Vector3 rest = LEAN[i].rest;
        if (i < 3) rest.y = beam; // las astas, contra el travesaño
        Matrix m = leaning(LEAN[i].foot, Vector3Subtract(rest, LEAN[i].foot), b.min.y);
        props_draw_item_matrix(s->props, s->weapon[i], MatrixMultiply(m, place));
    }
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
    Camera3D cam = { .position = CAM_AT, .target = CAM_LOOK, .up = { 0, 1, 0 }, .fovy = CAM_FOVY,
                     .projection = CAMERA_PERSPECTIVE };
    BeginMode3D(cam);
    DrawModel(s->hill, (Vector3){ 0, 0, 0 }, 1.0f, WHITE);
    rlDisableBackfaceCulling(); // las hojas se ven de los dos lados
    DrawModel(s->grass, (Vector3){ 0, 0, 0 }, 1.0f, WHITE);
    rlEnableBackfaceCulling();
    Color tint = props_get_tint();
    props_set_tint(SCENE_TINT);
    if (s->yurt) props_draw_item(s->props, s->yurt, (Vector3){ YURT_AT.x, ts_hill_height(YURT_AT.x, YURT_AT.z), YURT_AT.z },
                                 facing(YURT_AT, YURT_TURN), 1.0f);
    if (s->rack) draw_rack(s);
    if (s->horse) { // negro: el estepario, oscurecido; en reposo, respirando
        props_set_tint((Color){ 70, 62, 58, 255 });
        props_draw_item_anim(s->props, s->horse,
                             (Vector3){ HORSE_AT.x, ts_hill_height(HORSE_AT.x, HORSE_AT.z), HORSE_AT.z },
                             facing(HORSE_AT, HORSE_TURN), "idle", time);
    }
    props_set_tint(tint);
    if (logo && s->has_logo) draw_logo(s, cam, time, h);
    EndMode3D();
}
