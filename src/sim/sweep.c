#include "sweep.h"

#include <math.h>

// El circulo de radio R alrededor de (cx, cz) contra el punto que va de (x, z) a (x + dx, z + dz): el primer t en
// [0, 1] en que entra, y la normal ahi. false si no entra, si va quieto o alejandose, o si ya estaba adentro.
static bool cast_circle(float cx, float cz, float R, float x, float z, float dx, float dz, float *t, float *nx, float *nz) {
    float px = x - cx, pz = z - cz;
    float a = dx * dx + dz * dz, b = px * dx + pz * dz, c = px * px + pz * pz - R * R;
    if (a < 1e-12f || c <= 0.0f || b >= 0.0f) return false;
    float disc = b * b - a * c;
    if (disc < 0.0f) return false;
    float tt = (-b - sqrtf(disc)) / a;
    if (tt < 0.0f || tt > 1.0f) return false;
    float hx = px + dx * tt, hz = pz + dz * tt, l = sqrtf(hx * hx + hz * hz);
    *t = tt;
    *nx = l > 1e-9f ? hx / l : 1.0f, *nz = l > 1e-9f ? hz / l : 0.0f;
    return true;
}

// La capsula de radio R alrededor del segmento de centro (cx, cz), a lo largo de (ux, uz) y de medio largo h: sus dos
// costados (rectos) y sus dos puntas (circulos).
static bool cast_capsule(float cx, float cz, float ux, float uz, float h, float R, float x, float z, float dx, float dz,
                         float *t, float *nx, float *nz) {
    float px = x - cx, pz = z - cz;
    float pu = px * ux + pz * uz, pv = -px * uz + pz * ux; // a lo largo y de costado, (-uz, ux)
    float du = dx * ux + dz * uz, dv = -dx * uz + dz * ux;
    float best = 2.0f, bnx = 0.0f, bnz = 0.0f;
    for (int side = -1; side <= 1; side += 2) {
        float edge = (float)side * R;
        if (!((side > 0 && pv > edge && dv < 0.0f) || (side < 0 && pv < edge && dv > 0.0f))) continue; // de afuera, hacia el
        float tt = (edge - pv) / dv, along = pu + du * tt;
        if (tt >= 0.0f && tt <= 1.0f && along >= -h && along <= h && tt < best) best = tt, bnx = -uz * (float)side, bnz = ux * (float)side;
    }
    for (int end = -1; end <= 1; end += 2) {
        float tt, ex, ez;
        if (cast_circle(cx + ux * h * (float)end, cz + uz * h * (float)end, R, x, z, dx, dz, &tt, &ex, &ez) && tt < best)
            best = tt, bnx = ex, bnz = ez;
    }
    if (best > 1.0f) return false;
    *t = best, *nx = bnx, *nz = bnz;
    return true;
}

// Lo mas cerca de (x, z) en el segmento de la capsula: el punto y la distancia al cuadrado.
static float closest_on_segment(float cx, float cz, float ux, float uz, float h, float x, float z, float *qx, float *qz) {
    float a = (x - cx) * ux + (z - cz) * uz;
    a = fminf(fmaxf(a, -h), h);
    *qx = cx + ux * a, *qz = cz + uz * a;
    return (x - *qx) * (x - *qx) + (z - *qz) * (z - *qz);
}

bool sweep_overlap(const SweepShape *s, float x, float z, float r, float *depth, float *nx, float *nz) {
    if (s->kind == SWEEP_BOX) {
        float px = x - s->x, pz = z - s->z;
        float lx = px * s->ux + pz * s->uz, lz = -px * s->uz + pz * s->ux; // su X y su Z
        float qx = fminf(fmaxf(lx, -s->half), s->half), qz = fminf(fmaxf(lz, -s->half_z), s->half_z);
        float ex = lx - qx, ez = lz - qz, d2 = ex * ex + ez * ez, mx, mz;
        if (d2 > 0.0f) { // afuera de la caja: lo mas cerca de su borde
            if (d2 >= r * r) return false;
            float d = sqrtf(d2);
            *depth = r - d, mx = ex / d, mz = ez / d;
        } else { // adentro: por el lado mas corto
            float ax = s->half - fabsf(lx), az = s->half_z - fabsf(lz);
            if (ax < az) *depth = ax + r, mx = lx < 0.0f ? -1.0f : 1.0f, mz = 0.0f;
            else *depth = az + r, mx = 0.0f, mz = lz < 0.0f ? -1.0f : 1.0f;
        }
        *nx = mx * s->ux - mz * s->uz, *nz = mx * s->uz + mz * s->ux; // de vuelta al mundo
        return true;
    }
    float h = s->kind == SWEEP_CAPSULE ? s->half : 0.0f, R = s->r + r, qx, qz;
    float d2 = closest_on_segment(s->x, s->z, s->ux, s->uz, h, x, z, &qx, &qz);
    if (d2 >= R * R) return false;
    float d = sqrtf(d2);
    if (d < 1e-6f) *nx = -s->uz, *nz = s->ux; // justo en el eje: de costado
    else *nx = (x - qx) / d, *nz = (z - qz) / d;
    *depth = R - d;
    return true;
}

bool sweep_cast(const SweepShape *s, float x, float z, float dx, float dz, float r, float *t, float *nx, float *nz) {
    float depth, mx, mz;
    if (sweep_overlap(s, x, z, r + SWEEP_TOUCH, &depth, &mx, &mz)) { // ya tocandola: si va hacia adentro, ahi nomas
        if (dx * mx + dz * mz >= -1e-4f * sqrtf(dx * dx + dz * dz)) return false; // se aleja o va a lo largo: convexa
        *t = 0.0f, *nx = mx, *nz = mz;
        return true;
    }
    if (s->kind == SWEEP_CIRCLE) return cast_circle(s->x, s->z, s->r + r, x, z, dx, dz, t, nx, nz);
    if (s->kind == SWEEP_CAPSULE) return cast_capsule(s->x, s->z, s->ux, s->uz, s->half, s->r + r, x, z, dx, dz, t, nx, nz);
    // La caja, con el radio del circulo alrededor: sus cuatro bordes como capsulas de radio r.
    float vx = -s->uz, vz = s->ux, best = 2.0f, bnx = 0.0f, bnz = 0.0f;
    for (int k = 0; k < 4; k++) {
        bool across = k < 2; // los bordes de su Z (a lo largo de su X) o los de su X
        float sign = (k & 1) ? -1.0f : 1.0f;
        float cx = across ? s->x + vx * s->half_z * sign : s->x + s->ux * s->half * sign;
        float cz = across ? s->z + vz * s->half_z * sign : s->z + s->uz * s->half * sign;
        float ax = across ? s->ux : vx, az = across ? s->uz : vz, h = across ? s->half : s->half_z, tt, ex, ez;
        if (cast_capsule(cx, cz, ax, az, h, r, x, z, dx, dz, &tt, &ex, &ez) && tt < best) best = tt, bnx = ex, bnz = ez;
    }
    if (best > 1.0f) return false;
    *t = best, *nx = bnx, *nz = bnz;
    return true;
}

int sweep_move(const SweepShape *shapes, int n, float r, float *x, float *z, float dx, float dz) {
    int hits = 0;
    for (int pass = 0; pass < 4; pass++) { // afuera de lo que lo tiene metido (salir de una puede meter en otra)
        bool out = false;
        for (int i = 0; i < n; i++) {
            float depth, nx, nz;
            if (!sweep_overlap(&shapes[i], *x, *z, r, &depth, &nx, &nz)) continue;
            *x += nx * (depth + SWEEP_SKIN), *z += nz * (depth + SWEEP_SKIN);
            out = true;
        }
        if (!out) break;
    }
    float wx = dx, wz = dz; // lo que queria
    for (int b = 0; b < SWEEP_BOUNCES; b++) {
        if (dx * dx + dz * dz < 1e-12f) break;
        float best = 2.0f, bnx = 0.0f, bnz = 0.0f;
        bool round = false;
        for (int i = 0; i < n; i++) {
            float t, nx, nz;
            if (sweep_cast(&shapes[i], *x, *z, dx, dz, r, &t, &nx, &nz) && t < best)
                best = t, bnx = nx, bnz = nz, round = shapes[i].kind == SWEEP_CIRCLE;
        }
        if (best > 1.0f) {
            *x += dx, *z += dz;
            break;
        }
        hits++;
        *x += dx * best + bnx * SWEEP_SKIN, *z += dz * best + bnz * SWEEP_SKIN; // hasta el toque, apenas afuera
        float rx = dx * (1.0f - best), rz = dz * (1.0f - best), into = rx * bnx + rz * bnz, left = sqrtf(rx * rx + rz * rz);
        rx -= into * bnx, rz -= into * bnz; // lo que queda, por la tangente
        if (round && rx * rx + rz * rz < 0.0025f * left * left) {
            // De frente contra algo redondo (un tronco, un poste): la tangente casi no queda y se trabaria. Lo rodea por
            // un costado (siempre el mismo: el de x creciente, o z), con la mitad de lo que le quedaba.
            float tx = -bnz, tz = bnx;
            if (tx < 0.0f || (tx == 0.0f && tz < 0.0f)) tx = -tx, tz = -tz;
            rx = tx * 0.5f * left, rz = tz * 0.5f * left;
        } else if (rx * wx + rz * wz <= 0.0f) {
            break; // volveria para atras: una esquina
        }
        dx = rx, dz = rz;
    }
    return hits;
}

// ¿Choca el frente del circulo de centro (x, z) que va hacia (dx, dz)? Tres puntos a un radio: derecho y a 50 grados
// de cada lado (con uno solo, llegando en angulo, el costado se metia en la pared). El que choca, en (*hx, *hz).
static bool field_ahead(SweepSolid solid, void *ctx, float x, float z, float dx, float dz, float r, float *hx, float *hz) {
    static const float C[3] = { 1.0f, 0.64278761f, 0.64278761f }, S[3] = { 0.0f, 0.76604444f, -0.76604444f };
    float l = sqrtf(dx * dx + dz * dz);
    if (l < 1e-9f) return false;
    float ux = dx / l, uz = dz / l;
    for (int k = 0; k < 3; k++) {
        float px = x + (ux * C[k] - uz * S[k]) * r, pz = z + (ux * S[k] + uz * C[k]) * r;
        if (solid(ctx, px, pz)) {
            *hx = px, *hz = pz;
            return true;
        }
    }
    return false;
}

int sweep_move_field(SweepSolid solid, void *ctx, float r, float *x, float *z, float dx, float dz) {
    float len = sqrtf(dx * dx + dz * dz);
    if (!solid || len < 1e-6f || r <= 0.0f) return 0;
    int steps = (int)ceilf(len / (0.5f * r));
    if (steps < 1) steps = 1;
    if (steps > 64) steps = 64;
    float sx = dx / (float)steps, sz = dz / (float)steps;
    int hits = 0;
    for (int i = 0; i < steps; i++) {
        float hx, hz, nx = 0.0f, nz = 0.0f;
        if (!field_ahead(solid, ctx, *x + sx, *z + sz, sx, sz, r, &hx, &hz)) {
            *x += sx, *z += sz;
            continue;
        }
        hits++;
        // La normal: hacia donde queda libre alrededor del punto tocado (ocho direcciones, a medio radio).
        for (int k = 0; k < 8; k++) {
            float a = (float)k * 0.78539816f, cx = cosf(a), cz = sinf(a);
            if (!solid(ctx, hx + cx * 0.5f * r, hz + cz * 0.5f * r)) nx += cx, nz += cz;
        }
        float nl = sqrtf(nx * nx + nz * nz);
        if (nl < 0.5f) break; // todo lleno (o una pared mas fina que el muestreo): se queda
        nx /= nl, nz /= nl;
        float into = sx * nx + sz * nz;
        if (into >= 0.0f) break; // la normal no da: se queda
        sx -= into * nx, sz -= into * nz; // por la tangente, de aca en adelante
        if (sx * dx + sz * dz <= 0.0f || field_ahead(solid, ctx, *x + sx, *z + sz, sx, sz, r, &hx, &hz)) break;
        *x += sx, *z += sz;
    }
    return hits;
}
