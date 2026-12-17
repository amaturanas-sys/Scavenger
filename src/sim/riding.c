#include "sim/riding.h"

#include <math.h>
#include <string.h>

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float wrap_angle(float a) { return atan2f(sinf(a), cosf(a)); }

// ---------------------------------------------------------------- arqueria montada
float mounted_bow_spread(float speed, float rel_yaw, float riding, float archery, float saddle) {
    riding = clampf(riding, 0.0f, 1.0f), archery = clampf(archery, 0.0f, 1.0f);
    speed = clampf(speed, 0.0f, 12.0f), saddle = clampf(saddle, 0.0f, 2.0f);
    float s = 1.0f - 0.6f * archery;                                  // la punteria (amuleto del aguila...)
    s *= 1.0f + saddle * speed / RIDE_GALLOP * (1.0f - 0.6f * riding); // la carrera; la monta la corrige
    // Hacia atras, girado en la montura: cuanto mas rapido, mas cuesta (quieto, se gira el caballo).
    if (fabsf(wrap_angle(rel_yaw)) > PARTHIAN_ANGLE)
        s *= 1.0f + saddle * 0.4f * fminf(1.0f, speed / RIDE_GALLOP) * (1.0f - 0.5f * riding);
    return s;
}

float mounted_shot_spread(float speed, float rel_yaw, float riding, float archery) {
    return mounted_bow_spread(speed, rel_yaw, riding, archery, 1.0f);
}

bool shot_is_parthian(float speed, float rel_yaw) { return speed >= RIDE_GALLOP && fabsf(wrap_angle(rel_yaw)) > PARTHIAN_ANGLE; }

// ---------------------------------------------------------------- la montura bajo el jinete
void mount_follow(float *x, float *z, float *yaw, float *speed, float to_x, float to_z, bool moving, float rider_yaw, float dt) {
    float dx = to_x - *x, dz = to_z - *z, step2 = dx * dx + dz * dz;
    bool step = step2 > 1e-4f && step2 < 25.0f;
    // Mira hacia donde avanza; quieta, gira con el jinete (en marcha sin paso, conserva su rumbo).
    float want = step ? atan2f(dx, dz) : moving ? *yaw : rider_yaw;
    *yaw = wrap_angle(*yaw + wrap_angle(want - *yaw) * 0.35f);
    if (dt > 0.0f && step2 < 25.0f) {
        float v = step ? sqrtf(step2) / dt : 0.0f;
        *speed += (v - *speed) * fminf(1.0f, dt / MOUNT_SPEED_SMOOTH);
        if (*speed < 0.05f) *speed = 0.0f;
    }
    *x = to_x, *z = to_z;
}

float mount_gait_rate(const char *clip, float speed, float height) {
    if (!clip || height <= 0.0f) return 1.0f;
    float k = !strcmp(clip, "caminar") ? 0.75f : !strcmp(clip, "trotar") ? 1.0f : !strcmp(clip, "galopar") ? 2.4f : 0.0f;
    if (k <= 0.0f) return 1.0f;
    return clampf(speed / (k * height), MOUNT_RATE_MIN, MOUNT_RATE_MAX);
}

float rider_twist(float look_yaw, float horse_yaw) { return clampf(wrap_angle(look_yaw - horse_yaw), -RIDER_TWIST_MAX, RIDER_TWIST_MAX); }

RiderFall rider_fall(float t, float from_h, float speed) {
    const float g = 9.8f, up = RIDER_FALL_UP;
    from_h = fmaxf(from_h, 0.0f);
    float v = clampf(speed, 0.0f, 12.0f) * RIDER_FALL_CARRY;
    float land = (up + sqrtf(up * up + 2.0f * g * from_h)) / g; // cuando toca el suelo
    float ta = clampf(t, 0.0f, land);
    RiderFall f = { fmaxf(0.0f, from_h + up * ta - 0.5f * g * ta * ta), RIDER_FALL_SIDE * ta, v * ta, false, false };
    if (t >= land) { // en el suelo: se arrastra y frena (lo que le quedaba de la carrera, de a poco)
        float k = RIDER_FALL_SLIDE * (1.0f - expf(-(t - land) / RIDER_FALL_SLIDE));
        f.h = 0.0f, f.landed = true, f.rest = t - land > 4.0f * RIDER_FALL_SLIDE;
        f.ahead += v * k, f.side += 0.5f * RIDER_FALL_SIDE * k;
    }
    return f;
}

// ---------------------------------------------------------------- carga con lanza
float lance_charge_damage(float base, float speed) {
    if (speed < LANCE_MIN_SPEED) return 0.0f;
    return base * fminf(2.5f, 1.0f + (speed - LANCE_MIN_SPEED) / 3.0f);
}

float lance_charge_knock(float speed, bool blocked) {
    if (speed < LANCE_MIN_SPEED) return 0.0f;
    float p = clampf(0.55f + 0.08f * (speed - LANCE_MIN_SPEED), 0.0f, 0.95f);
    return blocked ? p * 0.35f : p;
}

float heavy_lance_knock(float speed, bool blocked) {
    if (speed < LANCE_MIN_SPEED) return 0.0f;
    float p = clampf(0.7f + 0.08f * (speed - LANCE_MIN_SPEED), 0.0f, 0.98f);
    return blocked ? p * 0.6f : p; // cuatro metros de asta: el escudo apenas la frena
}

// ---------------------------------------------------------------- el cansancio del caballo
float mount_stamina_step(float stamina, bool galloping, bool moving, float hunger, float thirst, float grit, float dt) {
    float worn = 1.0f + (hunger > 1.0f ? 0.5f : 0.0f) + (thirst > 1.0f ? 0.5f : 0.0f); // con hambre o sed, peor
    grit = clampf(grit, -0.5f, 0.5f);
    if (galloping) stamina -= MOUNT_GALLOP_COST * worn * (1.0f - grit) * dt;
    else stamina += (moving ? MOUNT_REGEN_WALK : MOUNT_REGEN_REST) / worn * (1.0f + grit) * dt;
    return clampf(stamina, 0.0f, 1.0f);
}

bool mount_winded(float stamina, bool was_winded) { return stamina <= 0.0f || (was_winded && stamina < MOUNT_RECOVER); }

float mount_speed_scale(float pace, float hunger, float thirst) {
    return (1.0f + clampf(pace, -0.5f, 0.5f)) * (hunger > 1.0f ? 0.85f : 1.0f) * (thirst > 1.0f ? 0.85f : 1.0f);
}

// ---------------------------------------------------------------- arqueros a caballo
void horse_archer_goal(float ex, float ez, float tx, float tz, float dir, bool *retreat, float *gx, float *gz) {
    float dx = ex - tx, dz = ez - tz, d = sqrtf(dx * dx + dz * dz);
    if (d < 1e-3f) dx = 1.0f, dz = 0.0f, d = 1.0f;
    float ux = dx / d, uz = dz / d; // del blanco hacia el arquero
    if (*retreat && d > HA_FAR) *retreat = false;
    if (!*retreat && d < HA_CLOSE) *retreat = true;
    if (*retreat) { // al galope, lejos del blanco
        *gx = ex + ux * 10.0f, *gz = ez + uz * 10.0f;
        return;
    }
    // Rodear: de costado, corrigiendo hacia la orbita (lejos, se acerca en espiral).
    float s = dir < 0.0f ? -1.0f : 1.0f;
    float k = (HA_ORBIT - d) / HA_ORBIT * 2.0f;
    float mx = -uz * s + ux * k, mz = ux * s + uz * k, ml = sqrtf(mx * mx + mz * mz);
    *gx = ex + mx / ml * 8.0f, *gz = ez + mz / ml * 8.0f;
}
