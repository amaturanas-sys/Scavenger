#include "skin.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// Un punto movido por sus huesos: la suma de cada matriz por el punto, pesada (Vector3Transform y despues el peso, en el
// mismo orden que UpdateModelAnimation: sale igual, cuenta por cuenta).
static void move_point(const float *bones, const float *p, const unsigned char *ids, const float *w, float *out) {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    for (int k = 0; k < 4; k++) {
        if (w[k] == 0.0f) continue;
        const float *m = &bones[ids[k] * 16];
        x += (m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3]) * w[k];
        y += (m[4] * p[0] + m[5] * p[1] + m[6] * p[2] + m[7]) * w[k];
        z += (m[8] * p[0] + m[9] * p[1] + m[10] * p[2] + m[11]) * w[k];
    }
    out[0] = x, out[1] = y, out[2] = z;
}

// Una normal girada por sus huesos, sin la traslacion, y normalizada.
static void move_normal(const float *bones, const float *n, const unsigned char *ids, const float *w, float *out) {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    for (int k = 0; k < 4; k++) {
        if (w[k] == 0.0f) continue;
        const float *m = &bones[ids[k] * 16];
        x += w[k] * (m[0] * n[0] + m[1] * n[1] + m[2] * n[2]);
        y += w[k] * (m[4] * n[0] + m[5] * n[1] + m[6] * n[2]);
        z += w[k] * (m[8] * n[0] + m[9] * n[1] + m[10] * n[2]);
    }
    float l = sqrtf(x * x + y * y + z * z);
    if (l < 1e-8f) l = 1.0f;
    out[0] = x / l, out[1] = y / l, out[2] = z / l;
}

static unsigned hash_bytes(const unsigned char *b, int n) { // FNV-1a
    unsigned h = 2166136261u;
    for (int i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}

// Los n registros (hasta 65535) de size bytes de rows, sin repetir: of[i], el distinto de cada uno (numerados en el
// orden en que aparecen); first[u], el primer registro de cada distinto. Devuelve cuantos distintos hay; -1 sin memoria.
static int remap(const unsigned char *rows, int n, int size, unsigned short *of, int *first) {
    int cap = 1;
    while (cap < 2 * n) cap <<= 1;
    int *slot = malloc((size_t)cap * sizeof(int));
    if (!slot) return -1;
    for (int i = 0; i < cap; i++) slot[i] = -1;
    int count = 0;
    for (int v = 0; v < n; v++) {
        const unsigned char *row = rows + (size_t)v * (size_t)size;
        unsigned h = hash_bytes(row, size) & (unsigned)(cap - 1);
        while (slot[h] >= 0 && memcmp(rows + (size_t)first[slot[h]] * (size_t)size, row, (size_t)size) != 0)
            h = (h + 1) & (unsigned)(cap - 1);
        if (slot[h] < 0) slot[h] = count, first[count++] = v;
        of[v] = (unsigned short)slot[h];
    }
    free(slot);
    return count;
}

void skin_map_free(SkinMap *s) {
    void *arrays[] = { s->pos_of, s->nor_of, s->nor_pos, s->pos, s->nor, s->ids, s->weights, s->pos_now, s->nor_now };
    for (size_t i = 0; i < sizeof arrays / sizeof arrays[0]; i++) free(arrays[i]);
    memset(s, 0, sizeof *s);
}

bool skin_map_build(SkinMap *s, int n, const float *vertices, const float *normals, const unsigned char *ids,
                    const float *weights) {
    memset(s, 0, sizeof *s);
    if (n <= 0 || n > 65535 || !vertices || !ids || !weights) return false;
    // Cada vertice como un registro: la posicion, sus cuatro huesos y sus pesos; para las normales, la posicion unica
    // y la normal (en el mismo arreglo, que alcanza).
    enum { PROW = 3 * 4 + 4 + 4 * 4, NROW = 4 + 3 * 4 };
    unsigned char *rows = malloc((size_t)n * PROW);
    int *first = malloc((size_t)n * sizeof(int));
    s->vertices = n;
    s->pos_of = malloc((size_t)n * sizeof(unsigned short));
    bool ok = rows && first && s->pos_of;
    for (int v = 0; ok && v < n; v++) {
        unsigned char *r = rows + (size_t)v * PROW;
        memcpy(r, &vertices[v * 3], 12), memcpy(r + 12, &ids[v * 4], 4), memcpy(r + 16, &weights[v * 4], 16);
    }
    if (ok) s->npos = remap(rows, n, PROW, s->pos_of, first), ok = s->npos > 0;
    if (ok) {
        s->pos = malloc((size_t)s->npos * 3 * sizeof(float));
        s->ids = malloc((size_t)s->npos * 4);
        s->weights = malloc((size_t)s->npos * 4 * sizeof(float));
        s->pos_now = malloc((size_t)s->npos * 3 * sizeof(float));
        ok = s->pos && s->ids && s->weights && s->pos_now;
        for (int u = 0; ok && u < s->npos; u++) {
            int v = first[u];
            memcpy(&s->pos[u * 3], &vertices[v * 3], 12), memcpy(&s->ids[u * 4], &ids[v * 4], 4);
            memcpy(&s->weights[u * 4], &weights[v * 4], 16);
        }
    }
    if (ok && normals) {
        for (int v = 0; v < n; v++) {
            unsigned char *r = rows + (size_t)v * NROW;
            int p = s->pos_of[v];
            memcpy(r, &p, 4), memcpy(r + 4, &normals[v * 3], 12);
        }
        s->nor_of = malloc((size_t)n * sizeof(unsigned short));
        if (s->nor_of) s->nnor = remap(rows, n, NROW, s->nor_of, first);
        ok = s->nor_of && s->nnor > 0;
        if (ok) {
            s->nor = malloc((size_t)s->nnor * 3 * sizeof(float));
            s->nor_pos = malloc((size_t)s->nnor * sizeof(unsigned short));
            s->nor_now = malloc((size_t)s->nnor * 3 * sizeof(float));
            ok = s->nor && s->nor_pos && s->nor_now;
            for (int u = 0; ok && u < s->nnor; u++) {
                int v = first[u];
                memcpy(&s->nor[u * 3], &normals[v * 3], 12);
                s->nor_pos[u] = s->pos_of[v];
            }
        }
    }
    free(rows);
    free(first);
    if (!ok) skin_map_free(s);
    return ok;
}

int skin_map_apply(const SkinMap *s, const float *bones, float *out_pos, float *out_nor) {
    for (int u = 0; u < s->npos; u++) move_point(bones, &s->pos[u * 3], &s->ids[u * 4], &s->weights[u * 4], &s->pos_now[u * 3]);
    for (int v = 0; v < s->vertices; v++) memcpy(&out_pos[v * 3], &s->pos_now[s->pos_of[v] * 3], 12);
    int moved = s->npos;
    if (out_nor && s->nnor > 0) {
        for (int u = 0; u < s->nnor; u++) {
            int p = s->nor_pos[u];
            move_normal(bones, &s->nor[u * 3], &s->ids[p * 4], &s->weights[p * 4], &s->nor_now[u * 3]);
        }
        for (int v = 0; v < s->vertices; v++) memcpy(&out_nor[v * 3], &s->nor_now[s->nor_of[v] * 3], 12);
        moved += s->nnor;
    }
    return moved;
}

int skin_apply(int n, const float *bones, const float *vertices, const float *normals, const unsigned char *ids,
               const float *weights, float *out_pos, float *out_nor) {
    bool nor = normals && out_nor;
    for (int v = 0; v < n; v++) {
        move_point(bones, &vertices[v * 3], &ids[v * 4], &weights[v * 4], &out_pos[v * 3]);
        if (nor) move_normal(bones, &normals[v * 3], &ids[v * 4], &weights[v * 4], &out_nor[v * 3]);
    }
    return nor ? 2 * n : n;
}
