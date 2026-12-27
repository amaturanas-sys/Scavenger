#include "corriente.h"

#include <math.h>

static float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

bool corriente_en(const World *w, const WaterBodies *b, const WaterNow *n, const WaterSeason *s, float *vx, float *vz) {
    if (vx) *vx = 0.0f;
    if (vz) *vz = 0.0f;
    if (!w || !n || !s || n->kind == WATER_NONE) return false;
    if (hazard_ice_walkable(n->ice)) return false; // helado: quieto
    float speed = 0.0f, dx = 0.0f, dz = 0.0f;
    if (n->kind != WATER_RIVER || n->river < 0) {
        // La deriva del viento, la misma que movia la textura antes: el mar un poco mas que los lagos y el canal.
        speed = n->kind == WATER_SEA ? 0.2f : 0.11f;
        dx = 0.86f, dz = 0.5f;
    } else {
        if (world_river_share(w, n->river, s) < WORLD_DRY_SHARE) return false; // charco: el agua no corre
        float along = 0.0f, slope = 0.0f;
        for (int k = 0; b && k < WATER_RIVERS_HERE; k++)
            if (b->river[k] == n->river) along = b->river_along[k];
        if (!world_river_flow(w, n->river, along, &dx, &dz, &slope)) return false;
        const River *r = &w->rivers[n->river];
        float base = r->kind == RIVER_CREEK ? 0.9f : r->kind == RIVER_BRAIDED ? 0.75f : r->kind == RIVER_TRIBUTARY ? 0.6f : 0.45f;
        float full = clamp01(world_river_share(w, n->river, s) / WORLD_FULL_SHARE);
        float v = fminf(CORRIENTE_MAX, fmaxf(0.3f, base + 30.0f * slope) * (0.45f + 0.55f * full));
        // En lo bajo, junto a la orilla, el agua corre menos: la menor hondura, menos corriente.
        if (b && b->ground > -1e8f) v *= 0.25f + 0.75f * clamp01((n->level - b->ground) / 1.0f);
        speed = v;
    }
    if (vx) *vx = dx * speed;
    if (vz) *vz = dz * speed;
    return speed > 0.0f;
}

bool corriente_en_punto(const World *w, float x, float z, const WaterSeason *s, float *vx, float *vz) {
    if (vx) *vx = 0.0f;
    if (vz) *vz = 0.0f;
    if (!w || !s) return false;
    WaterBodies b;
    WaterNow n;
    world_water_bodies(w, x, z, &b);
    world_water_resolve(w, &b, x, z, s, &n);
    return corriente_en(w, &b, &n, s, vx, vz);
}
