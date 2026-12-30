#include "camp.h"

#include <math.h>
#include <string.h>

#include "../sim/rng.h"
#include "hearth.h"
#include "trees.h"
#include "platform.h"
#include "props.h"
#include "raymath.h"

void camp_init(Camp *c, const Terrain *t, const char *yurt_path) {
    memset(c, 0, sizeof(*c));
    // En Android los assets viven dentro del APK: platform_asset_exists pregunta al AssetManager.
    if (yurt_path && platform_asset_exists(yurt_path)) {
        c->yurt = LoadModel(yurt_path);
        c->yurt_loaded = c->yurt.meshCount > 0;
    }
    if (yurt_path) platform_note_asset(yurt_path, c->yurt_loaded);

    // Yurtas en semicirculo, con la puerta (+X del modelo) hacia la fogata.
    c->fire = (Vector3){ 0.0f, terrain_height(t, 0.0f, 0.0f), 0.0f };
    const int n = 5;
    for (int i = 0; i < n; i++) {
        float a = PI * 0.15f + i * (PI * 1.7f / (n - 1)); // deja libre la entrada sur
        Vector3 p = { cosf(a) * 11.0f, 0.0f, sinf(a) * 11.0f };
        p.y = terrain_height(t, p.x, p.z);
        c->yurts[c->yurt_count] = p;
        // El modelo mira a +X; lo giramos para que mire al centro.
        c->yurt_rot[c->yurt_count] = atan2f(-p.x, -p.z) * RAD2DEG - 90.0f;
        c->yurt_count++;
    }

    // Arboles dispersos (deterministas) fuera del campamento.
    Rng rng;
    rng_seed(&rng, t->seed * 31u + 7u);
    while (c->tree_count < WORLD_MAX_TREES) {
        float x = (rng_float(&rng) * 2.0f - 1.0f) * 110.0f;
        float z = (rng_float(&rng) * 2.0f - 1.0f) * 110.0f;
        if (x * x + z * z < 30.0f * 30.0f) continue;
        float h = terrain_height(t, x, z);
        if (terrain_water_full(t, x, z) + TERRAIN_LAKE_FLOOD + 0.2f > h) continue; // ni en los lagos ni en su orilla de crecida
        c->trees[c->tree_count] = (Vector3){ x, h, z };
        c->tree_h[c->tree_count] = 3.0f + rng_float(&rng) * 3.0f;
        c->tree_count++;
    }
}

static void draw_fallback_yurt(Vector3 p) {
    // Respaldo si falta el GLB: misma silueta con primitivas.
    DrawCylinder((Vector3){ p.x, p.y, p.z }, 2.2f, 2.2f, 1.7f, 10, (Color){ 233, 228, 214, 255 });
    DrawCylinder((Vector3){ p.x, p.y + 1.7f, p.z }, 0.45f, 2.35f, 0.9f, 10, (Color){ 216, 208, 189, 255 });
}

void camp_draw(const Camp *c, float time, float snow, bool fire_lit, const float *tree_burn) {
    for (int i = 0; i < c->yurt_count; i++) {
        if (c->yurt_loaded) {
            DrawModelEx(c->yurt, c->yurts[i], (Vector3){ 0, 1, 0 }, c->yurt_rot[i], (Vector3){ 1, 1, 1 }, WHITE);
            props_draw_floor("estructura.vivienda.yurta_comun", c->yurts[i], 1.0f); // su piso de adentro, a la sombra
        } else
            draw_fallback_yurt(c->yurts[i]);
        if (snow > 0.3f) { // nieve sobre el techo: el de la yurta del usuario (arte/fuentes/campamento), de 1,95 a 3,15 m
            Vector3 p = c->yurts[i];
            if (c->yurt_loaded)
                DrawCylinder((Vector3){ p.x, p.y + 1.95f, p.z }, 0.45f, 2.32f, 1.17f, 12, (Color){ 238, 241, 246, 255 });
            else
                DrawCylinder((Vector3){ p.x, p.y + 1.72f, p.z }, 0.5f, 2.4f, 0.92f, 10, (Color){ 238, 241, 246, 255 });
        }
    }

    // Fogata: corro de piedras y leños; las llamas y el humo, en hearth.c.
    hearth_draw_base(c->fire, 1.3f, 7u, fire_lit);
    (void)time;

    // Los pinos de voxeles (src/world/trees.h), de 5 a 10 m: quemandose, oscuros; calcinados, el tronco negro.
    TreeSeason season = snow > 0.35f ? TREES_SNOW : TREES_SUMMER;
    for (int i = 0; i < c->tree_count; i++) {
        Vector3 b = c->trees[i];
        float h = c->tree_h[i];
        float burn = tree_burn ? tree_burn[i] : 0.0f;
        if (burn >= 1.0f) {
            DrawCylinder(b, 0.1f, 0.2f, h * 0.6f, 5, (Color){ 34, 30, 28, 255 });
            continue;
        }
        float yaw = (float)((unsigned)(fabsf(b.x) * 131.0f + fabsf(b.z) * 71.0f) % 628u) * 0.01f;
        trees_draw(TREE_PINE, season, b, 0.5f + (h - 3.0f) / 6.0f, yaw, burn > 0.0f ? (Color){ 64, 54, 48, 255 } : WHITE);
    }
}

void camp_unload(Camp *c) {
    if (c->yurt_loaded) UnloadModel(c->yurt);
    c->yurt_loaded = false;
}
