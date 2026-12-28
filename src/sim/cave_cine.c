#include "sim/cave_cine.h"

#include <stddef.h>

static float phase_duration(const CaveCine *c) {
    switch (c->phase) {
    case CAVE_CINE_SETTLE: return c->settle_s;
    case CAVE_CINE_SWORD: return c->draw_s;
    case CAVE_CINE_TORCH: return c->light_s;
    case CAVE_CINE_WALK: return c->walk_s;
    default: return 0.0f;
    }
}

// Lo que se ve en esta fase segun t: la espada sale a la mano a SWORD_AT, la antorcha a TORCH_AT y prende a LIGHT_AT;
// el paso avanza en linea y el negro del final crece en los ultimos FADE_S segundos.
static void apply_phase(CaveCine *c) {
    float intro = 1.0f - c->total / CAVE_CINE_INTRO_S;
    if (intro < 0.0f) intro = 0.0f;
    if (intro > 1.0f) intro = 1.0f;
    float end = 0.0f;
    switch (c->phase) {
    case CAVE_CINE_SETTLE:
        c->sword_out = c->torch_out = c->torch_lit = false, c->z = CAVE_CINE_START_Z;
        break;
    case CAVE_CINE_SWORD:
        c->sword_out = c->t >= CAVE_CINE_SWORD_AT * c->draw_s, c->torch_out = c->torch_lit = false;
        c->z = CAVE_CINE_START_Z;
        break;
    case CAVE_CINE_TORCH:
        c->sword_out = true;
        c->torch_out = c->t >= CAVE_CINE_TORCH_AT * c->light_s;
        c->torch_lit = c->t >= CAVE_CINE_LIGHT_AT * c->light_s;
        c->z = CAVE_CINE_START_Z;
        break;
    case CAVE_CINE_WALK: {
        float u = c->t / c->walk_s;
        if (u > 1.0f) u = 1.0f;
        c->sword_out = c->torch_out = c->torch_lit = true;
        c->z = CAVE_CINE_START_Z + (CAVE_CINE_END_Z - CAVE_CINE_START_Z) * u;
        float k = (c->t - (c->walk_s - CAVE_CINE_FADE_S)) / CAVE_CINE_FADE_S;
        end = k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
        break;
    }
    case CAVE_CINE_DONE:
        c->sword_out = c->torch_out = c->torch_lit = true, c->z = CAVE_CINE_END_Z, end = 1.0f;
        break;
    default:
        break;
    }
    c->fade = end > intro ? end : intro;
}

void cave_cine_start(CaveCine *c, float draw_s, float light_s) {
    *c = (CaveCine){ 0 };
    c->phase = CAVE_CINE_SETTLE;
    c->settle_s = CAVE_CINE_SETTLE_S, c->draw_s = draw_s > 0.0f ? draw_s : CAVE_CINE_DRAW_S;
    c->light_s = light_s > 0.0f ? light_s : CAVE_CINE_LIGHT_S, c->walk_s = CAVE_CINE_WALK_S;
    apply_phase(c);
}

void cave_cine_advance(CaveCine *c, float dt) {
    if (c->phase == CAVE_CINE_OFF || c->phase == CAVE_CINE_DONE || !(dt > 0.0f)) return;
    float left = dt;
    while (left > 0.0f && c->phase != CAVE_CINE_DONE) {
        float dur = phase_duration(c), step = dur - c->t;
        if (step > left) step = left;
        c->t += step, c->total += step, left -= step;
        apply_phase(c);
        if (c->t >= dur - 1e-6f) {
            c->t = 0.0f;
            switch (c->phase) {
            case CAVE_CINE_SETTLE: c->phase = CAVE_CINE_SWORD; break;
            case CAVE_CINE_SWORD: c->phase = CAVE_CINE_TORCH; break;
            case CAVE_CINE_TORCH: c->phase = CAVE_CINE_WALK; break;
            case CAVE_CINE_WALK: c->phase = CAVE_CINE_DONE, c->done = true; break;
            default: break;
            }
            apply_phase(c);
        }
    }
}

const char *cave_cine_clip(const CaveCine *c) {
    switch (c->phase) {
    case CAVE_CINE_SETTLE: return "idle";
    case CAVE_CINE_SWORD: return "desenfundar";
    case CAVE_CINE_TORCH: return "encender";
    case CAVE_CINE_WALK:
    case CAVE_CINE_DONE: return "acechar";
    default: return NULL;
    }
}

void cave_cine_camera(const CaveCine *c, float *side, float *back, float *ahead, float *height, float *look_h) {
    float falta = c ? CAVE_CINE_END_Z - c->z : 0.0f; // lo que le falta hasta el umbral
    if (side) *side = CAVE_CINE_CAM_SIDE;
    if (back) *back = CAVE_CINE_CAM_BACK;
    if (ahead) *ahead = CAVE_CINE_CAM_AHEAD + CAVE_CINE_CAM_TOWARD * (falta > 0.0f ? falta : 0.0f);
    if (height) *height = CAVE_CINE_CAM_H;
    if (look_h) *look_h = CAVE_CINE_LOOK_H;
}

void cave_cine_skip(CaveCine *c) {
    if (c->phase == CAVE_CINE_OFF || c->phase == CAVE_CINE_DONE) return;
    float from = c->walk_s - CAVE_CINE_FADE_S;
    if (from < 0.0f) from = 0.0f;
    if (c->phase == CAVE_CINE_WALK && c->t >= from) return; // el negro ya cae
    c->phase = CAVE_CINE_WALK, c->t = from;
    apply_phase(c);
}
