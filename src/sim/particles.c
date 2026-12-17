#include "particles.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FX_PI 3.14159265f
#define FX_COLS 19 // nombre, cuantas, vida, vida+-, velocidad, velocidad+-, abertura, arriba, gravedad, freno,
                   // tam0, tam1, color0, color1, radio, se_pega, estela, vaiven, apagar

void fx_init(FxSystem *fx, uint32_t seed) {
    memset(fx, 0, sizeof *fx);
    fx->seed = seed ? seed : 1u;
}

void fx_set_wind(FxSystem *fx, float wx, float wz) {
    fx->wind_x = isfinite(wx) ? wx : 0.0f;
    fx->wind_z = isfinite(wz) ? wz : 0.0f;
}

// El azar de las particulas, de su semilla (xorshift): en [0, 1).
static float fx_rand(FxSystem *fx) {
    uint32_t s = fx->seed;
    s ^= s << 13, s ^= s >> 17, s ^= s << 5;
    fx->seed = s;
    return (float)(s >> 8) / 16777216.0f;
}

// Un color RRGGBBAA, en hexadecimal.
static bool parse_color(const char *s, unsigned char out[4]) {
    if (strlen(s) != 8) return false;
    for (int i = 0; i < 4; i++) {
        char h[3] = { s[i * 2], s[i * 2 + 1], 0 }, *end;
        long v = strtol(h, &end, 16);
        if (*end || end == h) return false;
        out[i] = (unsigned char)v;
    }
    return true;
}

static bool parse_float(const char *s, float *out) {
    char *end;
    *out = strtof(s, &end);
    return end != s && !*end && isfinite(*out);
}

int fx_parse(FxSystem *fx, const char *text) {
    fx->kinds = 0;
    int line = 0;
    for (const char *p = text; p && *p;) {
        line++;
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        char row[512];
        if (len >= sizeof row) return -line;
        memcpy(row, p, len);
        row[len] = 0;
        if (len && row[len - 1] == '\r') row[len - 1] = 0;
        p = eol ? eol + 1 : NULL;
        if (!row[0] || row[0] == '#') continue;
        char *col[FX_COLS];
        int n = 0;
        for (char *s = row; n < FX_COLS;) {
            col[n++] = s;
            char *tab = strchr(s, '\t');
            if (!tab) break;
            *tab = 0, s = tab + 1;
        }
        if (n != FX_COLS || strchr(col[FX_COLS - 1], '\t') || !col[0][0] || strlen(col[0]) >= FX_NAME || fx->kinds >= FX_KINDS)
            return -line;
        FxDef d;
        memset(&d, 0, sizeof d);
        snprintf(d.name, sizeof d.name, "%s", col[0]);
        char *end;
        long count = strtol(col[1], &end, 10);
        float v[FX_COLS];
        static const int NUM[] = { 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 14, 16, 17, 18 };
        bool ok = end != col[1] && !*end && count >= 1 && count <= FX_MAX;
        for (size_t k = 0; ok && k < sizeof NUM / sizeof NUM[0]; k++) ok = parse_float(col[NUM[k]], &v[NUM[k]]);
        ok = ok && parse_color(col[12], d.color0) && parse_color(col[13], d.color1) && (!strcmp(col[15], "0") || !strcmp(col[15], "1"));
        if (!ok) return -line;
        d.count = (int)count, d.life = v[2], d.life_var = v[3], d.speed = v[4], d.speed_var = v[5];
        d.spread = v[6] * FX_PI / 180.0f, d.lift = v[7], d.gravity = v[8], d.drag = v[9], d.size0 = v[10], d.size1 = v[11];
        d.radius = v[14], d.sticks = col[15][0] == '1', d.trail = v[16], d.sway = v[17], d.fade = v[18];
        if (d.life <= 0.0f || d.life_var < 0.0f || d.life_var >= d.life || d.speed < 0.0f || d.speed_var < 0.0f || d.drag < 0.0f ||
            d.size0 < 0.0f || d.size1 < 0.0f || d.radius < 0.0f || d.trail < 0.0f || d.sway < 0.0f || d.fade <= 0.0f || d.fade > 1.0f ||
            v[6] < 0.0f || v[6] > 180.0f)
            return -line;
        fx->def[fx->kinds++] = d;
    }
    return fx->kinds;
}

int fx_find(const FxSystem *fx, const char *name) {
    for (int i = 0; i < fx->kinds; i++)
        if (!strcmp(fx->def[i].name, name)) return i;
    return -1;
}

int fx_emit(FxSystem *fx, int kind, float x, float y, float z, float dx, float dy, float dz, float floor) {
    if (kind < 0 || kind >= fx->kinds) return 0;
    const FxDef *d = &fx->def[kind];
    float l = sqrtf(dx * dx + dy * dy + dz * dz);
    if (l < 1e-6f) dx = 0.0f, dy = 1.0f, dz = 0.0f, l = 1.0f;
    dx /= l, dy /= l, dz /= l;
    // Dos perpendiculares a la direccion, para abrir el cono.
    float ax = fabsf(dy) < 0.9f ? 0.0f : 1.0f, ay = fabsf(dy) < 0.9f ? 1.0f : 0.0f; // (ax, ay, 0): no paralela a ella
    float ux = -dz * ay, uy = dz * ax, uz = dx * ay - dy * ax, ul = sqrtf(ux * ux + uy * uy + uz * uz);
    ux /= ul, uy /= ul, uz /= ul;
    float vx = dy * uz - dz * uy, vy = dz * ux - dx * uz, vz = dx * uy - dy * ux;
    float cmin = cosf(d->spread);
    int born = 0;
    for (int i = 0; i < d->count && fx->count < FX_MAX; i++, born++) {
        FxParticle *p = &fx->p[fx->count++];
        // Parejo sobre el casquete de la esfera: el coseno del angulo, parejo entre cos(abertura) y 1.
        float ct = 1.0f - fx_rand(fx) * (1.0f - cmin), st = sqrtf(fmaxf(0.0f, 1.0f - ct * ct)), ph = fx_rand(fx) * 2.0f * FX_PI;
        float cp = cosf(ph), sp = sinf(ph);
        float ex = dx * ct + (ux * cp + vx * sp) * st, ey = dy * ct + (uy * cp + vy * sp) * st, ez = dz * ct + (uz * cp + vz * sp) * st;
        float speed = fmaxf(0.0f, d->speed + (fx_rand(fx) * 2.0f - 1.0f) * d->speed_var);
        p->x = x + (fx_rand(fx) * 2.0f - 1.0f) * d->radius;
        p->y = fmaxf(y + (fx_rand(fx) * 2.0f - 1.0f) * d->radius, floor);
        p->z = z + (fx_rand(fx) * 2.0f - 1.0f) * d->radius;
        p->vx = ex * speed, p->vy = ey * speed + d->lift, p->vz = ez * speed;
        p->floor = floor, p->age = 0.0f, p->life = d->life + (fx_rand(fx) * 2.0f - 1.0f) * d->life_var;
        p->phase = fx_rand(fx) * 2.0f * FX_PI;
        p->kind = (unsigned char)kind, p->landed = false;
    }
    return born;
}

void fx_update(FxSystem *fx, float dt) {
    if (dt <= 0.0f) return;
    int n = 0;
    for (int i = 0; i < fx->count; i++) {
        FxParticle p = fx->p[i];
        p.age += dt;
        if (p.age >= p.life) continue; // se va (las de despues corren un lugar, en orden)
        const FxDef *d = &fx->def[p.kind];
        if (!p.landed) {
            // El freno del aire: hacia la velocidad del viento en la planta (sin viento, hasta quedarse quietas).
            float k = expf(-d->drag * dt);
            p.vx = fx->wind_x + (p.vx - fx->wind_x) * k, p.vy = p.vy * k - d->gravity * dt, p.vz = fx->wind_z + (p.vz - fx->wind_z) * k;
            p.x += p.vx * dt, p.y += p.vy * dt, p.z += p.vz * dt;
            if (d->sway > 0.0f && p.y > p.floor) { // el vaiven de la hoja: de lado a lado, a su ritmo, sin cambiar adonde va
                p.x += d->sway * sinf(p.age * 3.1f + p.phase) * dt;
                p.z += d->sway * cosf(p.age * 2.3f + p.phase * 1.7f) * dt;
            }
            if (p.y <= p.floor) {
                p.y = p.floor;
                if (d->sticks) p.landed = true, p.vx = p.vy = p.vz = 0.0f; // queda ahi (la gota)
                else p.vy = 0.0f, p.vx *= 0.5f, p.vz *= 0.5f;             // se arrastra por el suelo
            }
        }
        fx->p[n++] = p;
    }
    fx->count = n;
}

void fx_look(const FxSystem *fx, const FxParticle *p, float *size, unsigned char rgba[4]) {
    const FxDef *d = &fx->def[p->kind];
    float t = p->life > 0.0f ? p->age / p->life : 1.0f;
    t = fminf(fmaxf(t, 0.0f), 1.0f);
    *size = d->size0 + (d->size1 - d->size0) * t;
    for (int c = 0; c < 3; c++) rgba[c] = (unsigned char)((float)d->color0[c] + ((float)d->color1[c] - (float)d->color0[c]) * t + 0.5f);
    // Lo transparente cambia solo en la parte final de la vida (fade): la hoja caida y la gota se ven enteras y se apagan al
    // final; con fade 1, de a poco toda la vida.
    float fade = d->fade > 0.0f ? d->fade : 1.0f, ta = fminf(fmaxf((t - (1.0f - fade)) / fade, 0.0f), 1.0f);
    rgba[3] = (unsigned char)((float)d->color0[3] + ((float)d->color1[3] - (float)d->color0[3]) * ta + 0.5f);
}
