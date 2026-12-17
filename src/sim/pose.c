#include "pose.h"

#include <math.h>

// Las mismas cuentas que raymath (QuaternionMultiply, QuaternionInvert, Vector3RotateByQuaternion, QuaternionSlerp):
// la pose que se arma aca es la que raylib pone en la piel.
static void q_mul(const float *a, const float *b, float *o) {
    float x = a[0] * b[3] + a[3] * b[0] + a[1] * b[2] - a[2] * b[1];
    float y = a[1] * b[3] + a[3] * b[1] + a[2] * b[0] - a[0] * b[2];
    float z = a[2] * b[3] + a[3] * b[2] + a[0] * b[1] - a[1] * b[0];
    float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
    o[0] = x, o[1] = y, o[2] = z, o[3] = w;
}

static void q_inv(const float *q, float *o) {
    float l2 = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    float k = l2 > 0.0f ? 1.0f / l2 : 1.0f;
    o[0] = -q[0] * k, o[1] = -q[1] * k, o[2] = -q[2] * k, o[3] = q[3] * k;
}

static void q_rot(const float *v, const float *q, float *o) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float rx = v[0] * (x * x + w * w - y * y - z * z) + v[1] * (2 * x * y - 2 * w * z) + v[2] * (2 * x * z + 2 * w * y);
    float ry = v[0] * (2 * w * z + 2 * x * y) + v[1] * (w * w - x * x + y * y - z * z) + v[2] * (-2 * w * x + 2 * y * z);
    float rz = v[0] * (-2 * w * y + 2 * x * z) + v[1] * (2 * w * x + 2 * y * z) + v[2] * (w * w - x * x - y * y + z * z);
    o[0] = rx, o[1] = ry, o[2] = rz;
}

static void q_norm(float *q) {
    float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (l < 1e-12f) l = 1.0f;
    for (int i = 0; i < 4; i++) q[i] /= l;
}

static void q_slerp(const float *a, const float *b0, float k, float *o) {
    float b[4] = { b0[0], b0[1], b0[2], b0[3] };
    float c = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (c < 0.0f) { // el camino corto
        for (int i = 0; i < 4; i++) b[i] = -b[i];
        c = -c;
    }
    float ka = 1.0f - k, kb = k;
    if (c < 0.95f) { // lejos: slerp; cerca, en linea (y normalizado)
        float th = acosf(c > 1.0f ? 1.0f : c), s = sinf(th);
        if (s > 1e-6f) ka = sinf((1.0f - k) * th) / s, kb = sinf(k * th) / s;
    }
    for (int i = 0; i < 4; i++) o[i] = a[i] * ka + b[i] * kb;
    q_norm(o);
}

// Un hueso visto desde su padre p (la inversa de como raylib los suma: BuildPoseFromParentJoints).
static void to_local(const PoseXf *p, const PoseXf *x, PoseXf *o) {
    float ip[4], d[3] = { x->t[0] - p->t[0], x->t[1] - p->t[1], x->t[2] - p->t[2] };
    q_inv(p->q, ip);
    q_mul(ip, x->q, o->q);
    q_rot(d, ip, o->t);
    for (int i = 0; i < 3; i++) o->s[i] = p->s[i] != 0.0f ? x->s[i] / p->s[i] : x->s[i];
}

// El hueso l (visto desde su padre) puesto sobre el padre mp ya armado, en el espacio del modelo (como raylib).
static void from_local(const PoseXf *mp, const PoseXf *l, PoseXf *r) {
    q_mul(mp->q, l->q, r->q);
    q_norm(r->q);
    q_rot(l->t, mp->q, r->t);
    for (int c = 0; c < 3; c++) r->t[c] += mp->t[c], r->s[c] = l->s[c] * mp->s[c];
}

void pose_blend(const int *parent, int n, const PoseXf *a, const PoseXf *b, float k, PoseXf *out) {
    for (int i = 0; i < n; i++) {
        int p = parent[i];
        PoseXf r;
        if (p < 0 || p >= i) { // la raiz: tal cual, en el espacio del modelo
            for (int c = 0; c < 3; c++) r.t[c] = a[i].t[c] + (b[i].t[c] - a[i].t[c]) * k, r.s[c] = a[i].s[c] + (b[i].s[c] - a[i].s[c]) * k;
            q_slerp(a[i].q, b[i].q, k, r.q);
            out[i] = r;
            continue;
        }
        PoseXf la, lb, l;
        to_local(&a[p], &a[i], &la);
        to_local(&b[p], &b[i], &lb);
        for (int c = 0; c < 3; c++) l.t[c] = la.t[c] + (lb.t[c] - la.t[c]) * k, l.s[c] = la.s[c] + (lb.s[c] - la.s[c]) * k;
        q_slerp(la.q, lb.q, k, l.q);
        from_local(&out[p], &l, &out[i]); // de vuelta al modelo desde el padre ya mezclado (este cuadro), como raylib
    }
}

static float weight(const float *w, int i) {
    float k = w ? w[i] : 0.0f;
    return k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
}

void pose_layer(const int *parent, int n, const PoseXf *base, const PoseXf *over, const float *w, PoseXf *out) {
    for (int i = 0; i < n; i++) {
        int p = parent[i];
        float k = weight(w, i);
        if (p < 0 || p >= i) { // la raiz: en el espacio del modelo
            PoseXf r;
            for (int c = 0; c < 3; c++)
                r.t[c] = base[i].t[c] + (over[i].t[c] - base[i].t[c]) * k, r.s[c] = base[i].s[c] + (over[i].s[c] - base[i].s[c]) * k;
            q_slerp(base[i].q, over[i].q, k, r.q);
            out[i] = r;
            continue;
        }
        PoseXf l;
        to_local(&base[p], &base[i], &l);
        if (k > 0.0f && weight(w, p) <= 0.0f) { // la raiz de la capa: el giro de over en el modelo, sobre el padre de hoy
            float q[4], ip[4];
            q_slerp(base[i].q, over[i].q, k, q);
            q_inv(out[p].q, ip);
            q_mul(ip, q, l.q);
            q_norm(l.q);
        } else if (k > 0.0f) {
            PoseXf lo;
            to_local(&over[p], &over[i], &lo);
            for (int c = 0; c < 3; c++) l.t[c] += (lo.t[c] - l.t[c]) * k, l.s[c] += (lo.s[c] - l.s[c]) * k;
            float q[4];
            q_slerp(l.q, lo.q, k, q);
            for (int c = 0; c < 4; c++) l.q[c] = q[c];
        }
        from_local(&out[p], &l, &out[i]);
    }
}

void pose_frames(int frames, float fps, float t, bool loops, int *f0, int *f1, float *frac) {
    *f0 = *f1 = 0, *frac = 0.0f;
    if (frames <= 0) return;
    double x = (t > 0.0f ? (double)t : 0.0) * (double)fps;
    double whole = floor(x);
    float part = (float)(x - whole);
    if (loops) {
        long long f = (long long)whole % frames;
        *f0 = (int)f, *f1 = (int)((f + 1) % frames), *frac = part;
    } else if (whole >= (double)(frames - 1)) {
        *f0 = *f1 = frames - 1;
    } else {
        *f0 = (int)whole, *f1 = (int)whole + 1, *frac = part;
    }
}

float pose_fade(float since, float fade) {
    if (fade <= 0.0f || since >= fade) return 1.0f;
    if (since <= 0.0f) return 0.0f;
    float x = since / fade;
    return x * x * (3.0f - 2.0f * x);
}
