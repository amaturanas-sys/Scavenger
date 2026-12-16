#include "perf.h"

#include <string.h>

#include "raylib.h"

// Las sumas de un tramo de cuadros: el medio segundo en curso, o todo desde perf_restart.
typedef struct {
    double ms[PERF_PARTS];
    double skins, vertices, moved, kept;
    int frames;
} PerfSum;

static double g_start[PERF_PARTS]; // el reloj de cada parte
static PerfSum g_now, g_all;
static PerfStats g_recent;
static double g_window; // cuando empezo el medio segundo en curso

void perf_begin(PerfPart p) { g_start[p] = GetTime(); }

void perf_end(PerfPart p) {
    double ms = (GetTime() - g_start[p]) * 1000.0;
    g_now.ms[p] += ms, g_all.ms[p] += ms;
}

void perf_skin(int vertices, int moved) {
    g_now.skins += 1.0, g_now.vertices += vertices, g_now.moved += moved;
    g_all.skins += 1.0, g_all.vertices += vertices, g_all.moved += moved;
}

void perf_skin_kept(void) { g_now.kept += 1.0, g_all.kept += 1.0; }

static PerfStats average(const PerfSum *s) {
    PerfStats r;
    memset(&r, 0, sizeof r);
    r.frames = s->frames;
    if (s->frames <= 0) return r;
    for (int i = 0; i < PERF_PARTS; i++) r.ms[i] = (float)(s->ms[i] / s->frames);
    r.skins = (float)(s->skins / s->frames), r.vertices = (float)(s->vertices / s->frames), r.moved = (float)(s->moved / s->frames);
    r.kept = (float)(s->kept / s->frames);
    return r;
}

void perf_frame(void) {
    g_now.frames++, g_all.frames++;
    double t = GetTime();
    if (t - g_window < 0.5) return;
    g_recent = average(&g_now);
    memset(&g_now, 0, sizeof g_now);
    g_window = t;
}

void perf_restart(void) { memset(&g_all, 0, sizeof g_all); }

PerfStats perf_recent(void) { return g_recent; }

PerfStats perf_total(void) { return average(&g_all); }

const char *perf_name(PerfPart p) {
    static const char *NAMES[PERF_PARTS] = { "simulacion", "suelo", "arboles", "decorado", "hierba", "gente",
                                             "lugares",    "fauna", "agua",    "cueva",    "piel",   "dibujo" };
    return p >= 0 && p < PERF_PARTS ? NAMES[p] : "?";
}
