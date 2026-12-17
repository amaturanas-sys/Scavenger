#include "ik.h"

#include <math.h>
#include <string.h>

#define IK_BONES 128 // los esqueletos del juego tienen de 26 a 57 huesos

// ---------------------------------------------------------------- vectores y cuaterniones (x, y, z, w)
static void v_sub(const float a[3], const float b[3], float o[3]) { o[0] = a[0] - b[0], o[1] = a[1] - b[1], o[2] = a[2] - b[2]; }
static float v_dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float v_len(const float a[3]) { return sqrtf(v_dot(a, a)); }

static void v_cross(const float a[3], const float b[3], float o[3]) {
    float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
    o[0] = x, o[1] = y, o[2] = z;
}

static void q_mul(const float a[4], const float b[4], float o[4]) { // a * b: primero b, despues a
    float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
    float y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
    float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
    float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    float l = sqrtf(x * x + y * y + z * z + w * w);
    if (l < 1e-12f) l = 1.0f;
    o[0] = x / l, o[1] = y / l, o[2] = z / l, o[3] = w / l;
}

static void q_rotate(const float q[4], const float v[3], float o[3]) {
    float t[3], c[3];
    v_cross(q, v, t);
    t[0] *= 2.0f, t[1] *= 2.0f, t[2] *= 2.0f;
    v_cross(q, t, c);
    o[0] = v[0] + q[3] * t[0] + c[0], o[1] = v[1] + q[3] * t[1] + c[1], o[2] = v[2] + q[3] * t[2] + c[2];
}

static void q_axis(const float axis[3], float angle, float o[4]) {
    float s = sinf(angle * 0.5f);
    o[0] = axis[0] * s, o[1] = axis[1] * s, o[2] = axis[2] * s, o[3] = cosf(angle * 0.5f);
}

// El giro mas corto que lleva la direccion a a la de b.
static void q_arc(const float a[3], const float b[3], float o[4]) {
    float la = v_len(a), lb = v_len(b);
    if (la < 1e-9f || lb < 1e-9f) {
        o[0] = o[1] = o[2] = 0.0f, o[3] = 1.0f;
        return;
    }
    float d = v_dot(a, b) / (la * lb), c[3];
    if (d < -0.999999f) { // opuestos: media vuelta alrededor de algo perpendicular a a
        float ax[3] = { 1.0f, 0.0f, 0.0f };
        if (fabsf(a[0]) > 0.9f * la) ax[0] = 0.0f, ax[1] = 1.0f;
        v_cross(a, ax, c);
        float l = v_len(c);
        c[0] /= l, c[1] /= l, c[2] /= l;
        q_axis(c, 3.14159265f, o);
        return;
    }
    v_cross(a, b, c);
    float q[4] = { c[0] / (la * lb), c[1] / (la * lb), c[2] / (la * lb), 1.0f + d }, one[4] = { 0, 0, 0, 1 };
    q_mul(one, q, o); // normalizado
}

// ---------------------------------------------------------------- las poses
void pose_turn_branch(const int *parent, int n, PoseXf *pose, int b, const float o[3], const float q[4]) {
    if (b < 0 || b >= n || n > IK_BONES) return;
    bool in[IK_BONES];
    for (int i = 0; i < n; i++) {
        in[i] = i == b || (i > b && parent[i] >= 0 && parent[i] < i && in[parent[i]]);
        if (!in[i]) continue;
        float d[3];
        v_sub(pose[i].t, o, d);
        q_rotate(q, d, d);
        pose[i].t[0] = o[0] + d[0], pose[i].t[1] = o[1] + d[1], pose[i].t[2] = o[2] + d[2];
        q_mul(q, pose[i].q, pose[i].q);
    }
}

void pose_move_branch(const int *parent, int n, PoseXf *pose, int b, const float d[3]) {
    if (b < 0 || b >= n || n > IK_BONES) return;
    bool in[IK_BONES];
    for (int i = 0; i < n; i++) {
        in[i] = i == b || (i > b && parent[i] >= 0 && parent[i] < i && in[parent[i]]);
        if (in[i]) pose[i].t[0] += d[0], pose[i].t[1] += d[1], pose[i].t[2] += d[2];
    }
}

bool ik_two_bone(const float h[3], const float k[3], const float f[3], const float t[3], const float pole[3], float knee[4],
                 float hip[4]) {
    float u[3], v[3], ht[3];
    v_sub(h, k, u); // de la rodilla a la cadera
    v_sub(f, k, v); // de la rodilla al pie
    v_sub(t, h, ht);
    float a = v_len(u), b = v_len(v), c = v_len(ht);
    if (a < 1e-5f || b < 1e-5f) return false;
    // Lo que puede medir la pierna, de lo mas doblada a lo mas estirada (sin llegar a derecha: el plano se pierde).
    float lo = fabsf(a - b) + 1e-4f, hi = (a + b) * 0.9995f;
    c = c < lo ? lo : c > hi ? hi : c;
    // El angulo de adentro de la rodilla, ahora y el que hace falta (el teorema del coseno).
    float now = acosf(fmaxf(-1.0f, fminf(1.0f, v_dot(u, v) / (a * b))));
    float want = acosf(fmaxf(-1.0f, fminf(1.0f, (a * a + b * b - c * c) / (2.0f * a * b))));
    // La bisagra: el plano en que ya esta doblada; derecha, el que lleva la rodilla hacia pole.
    float axis[3];
    v_cross(u, v, axis);
    float l = v_len(axis);
    if (l < 1e-4f * a * b) {
        v_cross(pole, u, axis);
        l = v_len(axis);
        if (l < 1e-9f) {
            float side[3] = { 1.0f, 0.0f, 0.0f };
            v_cross(side, u, axis);
            l = v_len(axis);
            if (l < 1e-9f) return false;
        }
    }
    axis[0] /= l, axis[1] /= l, axis[2] /= l;
    q_axis(axis, want - now, knee);
    // Con la rodilla girada, el pie queda a c de la cadera: el giro de la cadera lo lleva hacia la meta.
    float v2[3], f2[3], hf[3];
    q_rotate(knee, v, v2);
    f2[0] = k[0] + v2[0], f2[1] = k[1] + v2[1], f2[2] = k[2] + v2[2];
    v_sub(f2, h, hf);
    q_arc(hf, ht, hip);
    return true;
}

bool ik_leg(const int *parent, int n, PoseXf *pose, int thigh, int calf, int foot, const float lift[3], const float pole[3]) {
    if (thigh < 0 || calf < 0 || foot < 0 || thigh >= n || calf >= n || foot >= n || n > IK_BONES) return false;
    float t[3] = { pose[foot].t[0] + lift[0], pose[foot].t[1] + lift[1], pose[foot].t[2] + lift[2] };
    float knee[4], hip[4], clip[4], o[3], back[4], inv[4];
    memcpy(clip, pose[foot].q, sizeof clip); // el giro del pie en el clip
    if (!ik_two_bone(pose[thigh].t, pose[calf].t, pose[foot].t, t, pole, knee, hip)) return false;
    memcpy(o, pose[calf].t, sizeof o);
    pose_turn_branch(parent, n, pose, calf, o, knee);
    memcpy(o, pose[thigh].t, sizeof o);
    pose_turn_branch(parent, n, pose, thigh, o, hip);
    // El pie vuelve a su giro del clip, alrededor de su tobillo: los dedos con el.
    inv[0] = -pose[foot].q[0], inv[1] = -pose[foot].q[1], inv[2] = -pose[foot].q[2], inv[3] = pose[foot].q[3];
    q_mul(clip, inv, back);
    memcpy(o, pose[foot].t, sizeof o);
    pose_turn_branch(parent, n, pose, foot, o, back);
    return true;
}

// ---------------------------------------------------------------- las colas
void spring_chain_step(SpringChain *s, const float (*anim)[3], int n, float dt, float stiffness, float damping, float gravity) {
    if (n > SPRING_JOINTS) n = SPRING_JOINTS;
    if (n < 2) {
        s->ok = false;
        return;
    }
    float jump[3];
    v_sub(anim[0], s->p[0], jump);
    if (!s->ok || s->n != n || dt > 0.25f || v_len(jump) > 2.0f) {
        memcpy(s->p, anim, sizeof(float[3]) * (size_t)n);
        memset(s->v, 0, sizeof s->v);
        s->n = n, s->ok = true;
        return;
    }
    // De a pasos de 1/60 s a lo sumo: el resorte no se dispara con un cuadro largo.
    int steps = (int)ceilf(dt * 60.0f);
    steps = steps < 1 ? 1 : steps > 8 ? 8 : steps;
    float h = dt / (float)steps;
    // El freno va contra lo que se mueve la cola respecto del cuerpo (la raiz), no del mundo: al trote parejo cuelga como
    // en el clip; se mece al arrancar, frenar, girar o saltar.
    float root_v[3] = { 0.0f, 0.0f, 0.0f };
    if (dt > 0.0f)
        for (int a = 0; a < 3; a++) root_v[a] = jump[a] / dt;
    for (int st = 0; st < steps && h > 0.0f; st++) {
        // La raiz, en camino a donde la pone el clip: en el ultimo paso, alli.
        for (int a = 0; a < 3; a++) s->p[0][a] += (anim[0][a] - s->p[0][a]) / (float)(steps - st);
        for (int i = 1; i < n; i++) {
            float seg[3], was[3], d[3];
            v_sub(anim[i], anim[i - 1], seg);
            float len = v_len(seg);
            memcpy(was, s->p[i], sizeof was);
            for (int a = 0; a < 3; a++) {
                float goal = s->p[i - 1][a] + seg[a];
                float acc = stiffness * (goal - s->p[i][a]) - damping * (s->v[i][a] - root_v[a]) - (a == 1 ? gravity : 0.0f);
                s->v[i][a] += acc * h;
                s->p[i][a] += s->v[i][a] * h;
            }
            // El largo del hueso no cambia: la punta, a len de la de arriba.
            v_sub(s->p[i], s->p[i - 1], d);
            float l = v_len(d);
            for (int a = 0; a < 3; a++) {
                s->p[i][a] = l > 1e-6f ? s->p[i - 1][a] + d[a] * (len / l) : s->p[i - 1][a] + seg[a];
                s->v[i][a] = (s->p[i][a] - was[a]) / h;
            }
        }
    }
    memcpy(s->p[0], anim[0], sizeof(float[3]));
}
