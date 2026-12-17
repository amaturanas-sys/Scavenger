// La implementacion de FastNoise Lite (third_party/fastnoise), en este solo archivo (FNL_IMPL), y las manchas que la usan.
#define FNL_IMPL
#include "world/fastnoise.h"

FnPatches fn_patches(int seed, float freq, int octaves, float warp, float warp_freq) {
    FnPatches n = { .patches = fnlCreateState(), .warp = fnlCreateState(), .warped = warp > 0.0f };
    n.patches.seed = seed;
    n.patches.noise_type = FNL_NOISE_OPENSIMPLEX2;
    n.patches.frequency = freq;
    n.patches.fractal_type = octaves > 1 ? FNL_FRACTAL_FBM : FNL_FRACTAL_NONE;
    n.patches.octaves = octaves;
    // En 3D, los planos de x y z sin las rayas de la rejilla (la pared de una sala, el suelo de un pasillo).
    n.patches.rotation_type_3d = FNL_ROTATION_IMPROVE_XZ_PLANES;
    n.warp.seed = seed + 7919;
    n.warp.domain_warp_type = FNL_DOMAIN_WARP_OPENSIMPLEX2;
    n.warp.domain_warp_amp = warp;
    n.warp.frequency = warp_freq;
    n.warp.rotation_type_3d = FNL_ROTATION_IMPROVE_XZ_PLANES;
    return n;
}

float fn_patches2(const FnPatches *n, float x, float z) {
    if (n->warped) fnlDomainWarp2D(&n->warp, &x, &z);
    return fnlGetNoise2D(&n->patches, x, z);
}

float fn_patches3(const FnPatches *n, float x, float y, float z) {
    if (n->warped) fnlDomainWarp3D(&n->warp, &x, &y, &z);
    return fnlGetNoise3D(&n->patches, x, y, z);
}
