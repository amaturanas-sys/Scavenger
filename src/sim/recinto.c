#include "sim/recinto.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define RECINTO_PI 3.14159265358979f

// Los recintos con abertura y su radio de adentro. Se midio con rayos desde el centro, de 0,2 a 0,6 m del suelo: la
// pared de adentro, menos unos centimetros.
static const struct {
    const char *id;
    float r;
} RECINTOS[] = {
    { "estructura.vivienda.yurta_comun", 2.0f },    // la pared, de 2,07 a 2,18 m
    { "estructura.vivienda.yurta_jefe", 3.05f },    // de 3,08 a 3,41 m
    { "estructura.vivienda.tienda_ligera", 1.25f }, // a 1,30 m a 0,2 m del suelo (el cono se abre hacia abajo)
};

float recinto_radio(const char *id) {
    if (!id) return 0.0f;
    for (size_t i = 0; i < sizeof(RECINTOS) / sizeof(RECINTOS[0]); i++)
        if (!strcmp(id, RECINTOS[i].id)) return RECINTOS[i].r;
    return 0.0f;
}

// Lo que queda del poligono p (n esquinas, x y z) a la izquierda de la recta de a a b, en x-z (a y b: x, z). Cada esquina
// nueva cae sobre el lado que corta, a su altura: el poligono es plano y sigue en su plano. Devuelve cuantas quedan en
// out (a lo sumo CLIP_MAX).
#define CLIP_MAX (3 + RECINTO_LADOS + 1)
static int clip_side(const float *p, int n, const float *a, const float *b, float *out) {
    float ex = b[0] - a[0], ez = b[1] - a[1];
    int m = 0;
    for (int i = 0; i < n && m + 2 <= CLIP_MAX; i++) {
        const float *s = &p[i * 3], *e = &p[(i + 1) % n * 3];
        float ds = ex * (s[2] - a[1]) - ez * (s[0] - a[0]), de = ex * (e[2] - a[1]) - ez * (e[0] - a[0]);
        if (ds >= 0.0f) out[m * 3] = s[0], out[m * 3 + 1] = s[1], out[m * 3 + 2] = s[2], m++;
        if ((ds >= 0.0f) != (de >= 0.0f)) {
            float t = ds / (ds - de);
            for (int k = 0; k < 3; k++) out[m * 3 + k] = s[k] + (e[k] - s[k]) * t;
            m++;
        }
    }
    return m;
}

int recinto_piso(float cx, float cz, float r, const RecintoGrilla *g, float lift, float *tris, int max) {
    if (!g || !g->alto || !(g->cell > 0.0f) || !(r > 0.0f) || !tris || max <= 0) return 0;
    // El circulo, con sus lados en sentido antihorario en x-z: lo de adentro, a la izquierda de cada uno.
    float poly[RECINTO_LADOS][2];
    for (int k = 0; k < RECINTO_LADOS; k++) {
        float a = 2.0f * RECINTO_PI * (float)k / (float)RECINTO_LADOS;
        poly[k][0] = cx + r * cosf(a), poly[k][1] = cz + r * sinf(a);
    }
    // Las celdas que toca, y la altura de cada esquina una sola vez.
    int i0 = (int)floorf((cx - r - g->x0) / g->cell), j0 = (int)floorf((cz - r - g->z0) / g->cell);
    int ni = (int)floorf((cx + r - g->x0) / g->cell) - i0 + 1, nj = (int)floorf((cz + r - g->z0) / g->cell) - j0 + 1;
    if (ni > RECINTO_CELDAS) ni = RECINTO_CELDAS;
    if (nj > RECINTO_CELDAS) nj = RECINTO_CELDAS;
    float h[RECINTO_CELDAS + 1][RECINTO_CELDAS + 1];
    bool ok[RECINTO_CELDAS + 1][RECINTO_CELDAS + 1];
    for (int j = 0; j <= nj; j++)
        for (int i = 0; i <= ni; i++)
            ok[j][i] = g->alto(g->ctx, g->x0 + (float)(i0 + i) * g->cell, g->z0 + (float)(j0 + j) * g->cell, &h[j][i]);
    int n = 0;
    for (int j = 0; j < nj; j++)
        for (int i = 0; i < ni; i++) {
            if (!ok[j][i] || !ok[j][i + 1] || !ok[j + 1][i] || !ok[j + 1][i + 1]) continue;
            float x = g->x0 + (float)(i0 + i) * g->cell, z = g->z0 + (float)(j0 + j) * g->cell, x1 = x + g->cell, z1 = z + g->cell;
            // Los dos triangulos de la celda, como los dibuja el terreno: (00, 01, 10) y (10, 01, 11).
            const float cell_tris[2][9] = { { x, h[j][i], z, x, h[j + 1][i], z1, x1, h[j][i + 1], z },
                                            { x1, h[j][i + 1], z, x, h[j + 1][i], z1, x1, h[j + 1][i + 1], z1 } };
            for (int k = 0; k < 2; k++) {
                float a[CLIP_MAX * 3], b[CLIP_MAX * 3];
                memcpy(a, cell_tris[k], sizeof(cell_tris[k]));
                int m = 3;
                for (int e = 0; e < RECINTO_LADOS && m >= 3; e++) {
                    m = clip_side(a, m, poly[e], poly[(e + 1) % RECINTO_LADOS], b);
                    memcpy(a, b, (size_t)m * 3 * sizeof(float));
                }
                // Lo que quedo es convexo: en abanico desde su primera esquina, con la normal hacia arriba.
                for (int v = 1; v + 1 < m && n < max; v++) {
                    const float *p0 = &a[0], *p1 = &a[v * 3], *p2 = &a[(v + 1) * 3];
                    float up = (p1[2] - p0[2]) * (p2[0] - p0[0]) - (p1[0] - p0[0]) * (p2[2] - p0[2]); // (p1 - p0) x (p2 - p0), su y
                    if (fabsf(up) < 1e-9f) continue; // sin area
                    const float *q[3] = { p0, up > 0.0f ? p1 : p2, up > 0.0f ? p2 : p1 };
                    for (int c = 0; c < 3; c++) {
                        tris[n * 9 + c * 3] = q[c][0];
                        tris[n * 9 + c * 3 + 1] = q[c][1] + lift;
                        tris[n * 9 + c * 3 + 2] = q[c][2];
                    }
                    n++;
                }
            }
        }
    return n;
}
