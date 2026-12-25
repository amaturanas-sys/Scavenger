#include "murallas.h"

#include <math.h>
#include <string.h>

#include "army.h"
#include "city.h"

#include "murallas.inc"

#define PI_F 3.14159265f
#define METIDO 0.3f   // m: cuanto se mete cada tramo en la torre o en el porton de su punta (que no quede rendija)
#define HOLGURA 0.15f // m: lo que se camina del adarve llega hasta esto mas adentro de su borde medido
#define DESCANSO 0.44f // del largo de la escalera, lo de su descanso (en su malla, 0,86 de 1,96)
#define ANTEMURO 0.75f // las torres del antemuro, mas chicas que las de la muralla
#define TERRAZA_ATRAS 4.5f // m: las terrazas de los fuertes de la estepa seca, tanto atras del centro (hacia su -X)
// Los tramos en las laderas (tramo): su adarve sigue el suelo sin cortarse. Los muros van en rampa de junta a junta; donde
// el suelo de un tramo sube (o baja) lo que sube la escalonada de su cultura, la escalonada, con sus quiebres.
#define ACEPTA 0.35f     // la escalonada, solo donde el suelo sube como ella: lo que se inclina de mas, hasta esto de lo que sube
#define RAMPA_MAX 0.2f   // lo mas que sube el adarve de un muro de su largo: si no, se baja su punta alta (se entierra en la cuesta)
#define CABE 0.85f       // lo mas que se encoge un tramo para que le entren su escalonada y sus quiebres
#define LADERA 0.04f     // la empalizada de ladera, en los muros de la empalizada cuyo adarve sube al menos esto de su largo
#define PASO_SUELO 1.0f  // m: cada cuanto se mira el suelo a lo largo de un tramo
#define SUELO_MAX 160    // los puntos del suelo de un tramo
#define TROZOS_MAX 24    // las piezas de un tramo
#define SIN_ALTO -1e9f   // la punta de un tramo que sigue el suelo (si no, el alto de la base del porton de esa punta)

const MurallaForma *muralla_forma(MurallaModulo m) { return &MURALLA_FORMAS[(int)m >= 0 && m < MURALLA_MODULOS ? m : 0]; }

MurallaModulo muralla_muro(Region r) {
    return r == REGION_STEPPE || r == REGION_FOREST ? MURO_EMPALIZADA : r == REGION_DESERT ? MURO_ADOBE : MURO_PIEDRA;
}
static MurallaModulo muro_de(Region r) { return muralla_muro(r); }
MurallaModulo muralla_puerta(Region r) {
    return r == REGION_DESERT ? MURO_PUERTA_ADOBE : r == REGION_FJORD ? MURO_TORRE_PUERTA : MURO_PUERTA_MADERA;
}
static MurallaModulo puerta_de(Region r) { return muralla_puerta(r); }
static bool es_escalonada(int m) { return m == MURO_EMPALIZADA_ESCALONADA || m == MURO_PIEDRA_ESCALONADO || m == MURO_ADOBE_ESCALONADO; }
static bool es_quiebre(int m) { return m == MURO_EMPALIZADA_QUIEBRE || m == MURO_PIEDRA_QUIEBRE || m == MURO_ADOBE_QUIEBRE; }
static bool con_perfil(int m) { return es_escalonada(m) || m == MURO_EMPALIZADA_PENDIENTE; } // su adarve, en su perfil
static bool es_muro(int m) { return m <= MURO_ADOBE_CORTO || (m >= MURO_EMPALIZADA_PENDIENTE && m <= MURO_ADOBE_QUIEBRE); }
static bool con_adarve(int m) { return es_muro(m) || m == MURO_PUERTA_MADERA || m == MURO_PUERTA_ADOBE; } // los muros y los portones
bool muralla_es_muro(int modulo) { return es_muro(modulo); }
// La escalonada y el quiebre de la cultura del muro mod (los de la empalizada, la piedra o el adobe).
static MurallaModulo escalonada_de(MurallaModulo mod) {
    return mod <= MURO_EMPALIZADA_CORTA ? MURO_EMPALIZADA_ESCALONADA : mod <= MURO_PIEDRA_CORTO ? MURO_PIEDRA_ESCALONADO : MURO_ADOBE_ESCALONADO;
}
static MurallaModulo quiebre_de(MurallaModulo mod) { return (MurallaModulo)(escalonada_de(mod) + 1); }
static bool es_redonda(int m) { return m == MURO_TORRE_REDONDA || m == MURO_TORREON || m == MURO_TORRE_PIEDRA; } // la de piedra, desde su malla (hy3d-model_35)
static bool es_torre(int m) { return m == MURO_TORRE_ADOBE || m == MURO_TORRE_MADERA || m == MURO_TORRE_PIEDRA || es_redonda(m); }
bool muralla_es_torre(int modulo) { return es_torre(modulo); }
bool muralla_es_puerta(int modulo) { return modulo == MURO_PUERTA_MADERA || modulo == MURO_PUERTA_ADOBE || modulo == MURO_TORRE_PUERTA; }
// La torre de cada region: la de adobe en el desierto, la de piedra en el altiplano, la redonda en los fiordos (como en su
// vista: docs/PLAN_CIUDADELAS.md), la de madera en la estepa y en el bosque.
static MurallaModulo torre_de(Region r) {
    return r == REGION_DESERT    ? MURO_TORRE_ADOBE
           : r == REGION_HIGHLAND ? MURO_TORRE_PIEDRA
           : r == REGION_FJORD    ? MURO_TORRE_REDONDA
                                  : MURO_TORRE_MADERA;
}
// La torre k de la linea l: el torreon, si es la suya (CityLine.keep); si no, la de la region.
static MurallaModulo torre_en(Region r, const CityLine *l, int k) { return l->keep == k + 1 ? MURO_TORREON : torre_de(r); }

static MurallaPieza *nueva(Muralla *m) { return m->piezas < MURALLA_PIEZAS_MAX ? &m->pieza[m->piezas++] : NULL; }

// El suelo mas bajo bajo una pieza de largo l a lo largo de (dx, dz) desde (x, z): sus puntas y su medio (en una
// ladera se entierra del lado alto, no flota del bajo).
static float suelo(const World *w, float x, float z, float dx, float dz, float l) {
    float a = world_height(w, x, z), b = world_height(w, x + dx * l * 0.45f, z + dz * l * 0.45f);
    float c = world_height(w, x - dx * l * 0.45f, z - dz * l * 0.45f);
    return fminf(a, fminf(b, c));
}

// El modulo mod con su linea sobre el punto (px, pz) de la linea de la muralla, su X hacia (ox, oz) y estirado largo.
static MurallaPieza *poner(Muralla *m, const World *w, MurallaModulo mod, Region r, float px, float pz, float ox, float oz,
                           float largo) {
    MurallaPieza *p = nueva(m);
    if (!p) return NULL;
    const MurallaForma *f = muralla_forma(mod);
    float x = px - ox * f->linea, z = pz - oz * f->linea;
    *p = (MurallaPieza){ (uint8_t)mod, (uint8_t)r, 0, 0, x, suelo(w, x, z, -oz, ox, f->largo * largo), z, atan2f(-oz, ox), largo, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0 };
    return p;
}

// ------------------------------------------------------------------ los muros en rampa y las escalonadas
// Lo largo de la pieza p, estirada.
static float largo_de(const MurallaPieza *p) { return muralla_forma((MurallaModulo)p->modulo)->largo * p->largo; }

// De 0 (su -Z) a 1 (su +Z) a lo largo de la malla de la pieza p, en su lz (en el mundo, desde su medio): espejada, al reves.
static float en_malla(const MurallaPieza *p, float lz) {
    float t = (p->espejo ? -lz : lz) / largo_de(p) + 0.5f;
    return t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
}

// El perfil de la forma f en t (de 0, su -Z, a 1, su +Z): medido de 0,02 a 0,98 de su largo, como el de la escalera.
static float perfil_en(const MurallaForma *f, float t) {
    float u = (t - 0.02f) / 0.96f * (float)(MURALLA_MUESTRAS - 1);
    u = u < 0.0f ? 0.0f : u > (float)(MURALLA_MUESTRAS - 1) ? (float)(MURALLA_MUESTRAS - 1) : u;
    int k = (int)u;
    if (k >= MURALLA_MUESTRAS - 1) return f->perfil[MURALLA_MUESTRAS - 1];
    return f->perfil[k] + (f->perfil[k + 1] - f->perfil[k]) * (u - (float)k);
}

float muralla_pieza_base(const MurallaPieza *p, float lz) {
    float l = largo_de(p);
    return p->y + muralla_forma((MurallaModulo)p->modulo)->sube * en_malla(p, lz) + (l > 0.0f ? p->rampa * lz / l : 0.0f);
}

float muralla_pieza_adarve(const MurallaPieza *p, float lz) {
    if (!con_adarve(p->modulo)) return -1e9f;
    const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo);
    float l = largo_de(p), h = con_perfil(p->modulo) ? perfil_en(f, en_malla(p, lz)) : f->adarve;
    return p->y + h + (l > 0.0f ? p->rampa * lz / l : 0.0f);
}

// Lo que se camina en las puntas de la malla del modulo mod, sobre su origen: en su -Z (a) y en su +Z (b).
static void puntas(MurallaModulo mod, float *a, float *b) {
    const MurallaForma *f = muralla_forma(mod);
    *a = con_perfil(mod) ? f->perfil[0] : f->adarve;
    *b = con_perfil(mod) ? f->perfil[MURALLA_MUESTRAS - 1] : f->adarve;
}

// Una pieza de un tramo, antes de ponerla: su modulo y su largo sin estirar.
typedef struct {
    MurallaModulo mod;
    float largo;
} Trozo;

// El suelo de un tramo: el mas bajo a lo ancho de su muro, cada paso a lo largo de la linea, de su punta a la otra.
typedef struct {
    int n;
    float paso;
    float h[SUELO_MAX];
} SueloTramo;

// El suelo mas bajo a lo ancho del muro f (cerca de su x0, su medio y cerca de su x1) sobre el punto (px, pz) de la linea.
static float suelo_ancho(const World *w, const MurallaForma *f, float px, float pz, float ox, float oz) {
    float cx = px - ox * f->linea, cz = pz - oz * f->linea, h = world_height(w, cx, cz);
    h = fminf(h, world_height(w, cx + ox * 0.8f * f->x0, cz + oz * 0.8f * f->x0));
    return fminf(h, world_height(w, cx + ox * 0.8f * f->x1, cz + oz * 0.8f * f->x1));
}

static float suelo_en(const SueloTramo *s, float d) {
    float u = d / s->paso;
    if (u <= 0.0f) return s->h[0];
    int k = (int)u;
    if (k >= s->n) return s->h[s->n];
    return s->h[k] + (s->h[k + 1] - s->h[k]) * (u - (float)k);
}

// Lo mas bajo del suelo del tramo s de d0 a d1 (a lo largo).
static float suelo_min(const SueloTramo *s, float d0, float d1) {
    float h = fminf(suelo_en(s, d0), suelo_en(s, d1));
    for (int i = (int)ceilf(d0 / s->paso); i <= s->n && (float)i * s->paso <= d1; i++) h = fminf(h, s->h[i]);
    return h;
}

// Lo que se camina sobre la base de la pieza t en las puntas de su lugar en el tramo (e0 en la de su comienzo, e1 en la del
// final), con el adarve de wa a wb: la escalonada y la empalizada de ladera van con su -Z hacia abajo de la ladera (su
// adarve sube hacia su +Z: en la de ladera, apenas, hacia lo alto de su muro de piedra).
static void altos(const Trozo *t, float wa, float wb, float *e0, float *e1) {
    const MurallaForma *f = muralla_forma(t->mod);
    if (!con_perfil(t->mod)) {
        *e0 = *e1 = f->adarve;
        return;
    }
    float em = f->perfil[0], ep = f->perfil[MURALLA_MUESTRAS - 1] - f->sube;
    if (wb >= wa) *e0 = em, *e1 = ep;
    else *e0 = ep, *e1 = em;
}

// Un tramo de muro de la region de (ax, az) a (bx, bz) sobre la linea de la muralla, hacia afuera (ox, oz), con su
// adarve sin cortes de una punta a la otra. Las piezas: los muros (enteros o cortos) que lo llenan estirandose menos; si
// en algun lugar del tramo el suelo sube (o baja) lo que sube la escalonada de su cultura (ACEPTA) y cabe, la escalonada
// ahi, con un quiebre en cada punta (o en la de arriba, o sin quiebres, si no caben). El adarve, en cada junta, a la
// altura del suelo (o, en la punta de un porton, ha o hb: el alto de la base del porton); cada pieza, en rampa de su junta
// a la otra (hasta RAMPA_MAX: si no, se baja su punta alta), y bajada lo que haga falta para no flotar en ningun punto de
// su largo (se entierra del lado alto). La empalizada que sube LADERA o mas, la de ladera, con lo alto de su piedra hacia
// arriba. La pieza para la escalera, la mas llana cerca del medio (no la escalonada, ni la de ladera, ni un quiebre, si hay
// otra), o NULL.
static MurallaPieza *tramo(Muralla *m, const World *w, Region r, float ax, float az, float bx, float bz, float ox, float oz,
                           float ha, float hb) {
    float dx = bx - ax, dz = bz - az, len = sqrtf(dx * dx + dz * dz);
    if (len < 1.0f) return NULL;
    dx /= len, dz /= len;
    // El muro (entero o corto) y cuantos: los que menos se estiran o se encogen.
    MurallaModulo mod = muro_de(r);
    int n = 1;
    float peor = 1e9f;
    for (int c = 0; c < 2; c++) {
        MurallaModulo cm = (MurallaModulo)(muro_de(r) + c);
        float l = muralla_forma(cm)->largo;
        for (int k = (int)floorf(len / l); k <= (int)floorf(len / l) + 1; k++) {
            float st = len / ((float)(k < 1 ? 1 : k) * l), d = fabsf(logf(st));
            if (k >= 1 && d < peor - 0.01f) peor = d, mod = cm, n = k;
        }
    }
    if (n > TROZOS_MAX) n = TROZOS_MAX;
    const MurallaForma *fm = muralla_forma(mod);
    SueloTramo s;
    s.n = (int)ceilf(len / PASO_SUELO);
    s.n = s.n < 1 ? 1 : s.n > SUELO_MAX - 1 ? SUELO_MAX - 1 : s.n;
    s.paso = len / (float)s.n;
    for (int k = 0; k <= s.n; k++) s.h[k] = suelo_ancho(w, fm, ax + dx * s.paso * (float)k, az + dz * s.paso * (float)k, ox, oz);
    float wa = (ha > SIN_ALTO ? ha : s.h[0]) + fm->adarve, wb = (hb > SIN_ALTO ? hb : s.h[s.n]) + fm->adarve;
    // Las piezas: los muros, o la escalonada con sus quiebres y los muros enteros que llenan lo demas.
    Trozo t[TROZOS_MAX];
    int nt = 0, quiebres = -1;
    MurallaModulo esc = escalonada_de(mod), qb = quiebre_de(mod), llano = muro_de(r);
    const MurallaForma *fe = muralla_forma(esc), *fq = muralla_forma(qb);
    float sube = fe->perfil[MURALLA_MUESTRAS - 1] - fe->perfil[0], ll = muralla_forma(llano)->largo, hmin = s.h[0], hmax = s.h[0];
    for (int k = 1; k <= s.n; k++) hmin = fminf(hmin, s.h[k]), hmax = fmaxf(hmax, s.h[k]);
    if (fe->largo > 1.0f && sube > 0.5f && hmax - hmin >= (1.0f - ACEPTA) * sube)
        for (int q = 2; q >= 0 && quiebres < 0; q--)
            if (len >= CABE * (fe->largo + (float)q * fq->largo)) quiebres = q;
    if (quiebres < 0) {
        for (int k = 0; k < n; k++) t[nt++] = (Trozo){ mod, fm->largo };
    } else {
        float bloque = fe->largo + (float)quiebres * fq->largo;
        int nf = 0;
        peor = 1e9f;
        for (int k = 0; k <= (int)floorf(fmaxf(len - bloque, 0.0f) / ll) + 1 && k <= TROZOS_MAX - 3; k++) {
            float d = fabsf(logf(len / (bloque + (float)k * ll)));
            if (d < peor - 0.01f) peor = d, nf = k;
        }
        // Donde va y hacia donde sube: despues de i muros, donde su adarve (de lo mas bajo bajo un quiebre al otro, o del
        // suelo en su punta) sube (o baja) lo que mas se parece a lo que sube ella; si en ninguna parte se parece (lo que se
        // inclinaria de mas, ACEPTA de lo que sube o mas), los muros en rampa. Con un solo quiebre, en su punta de arriba.
        float st = len / (bloque + (float)nf * ll), mejor = 1e9f, lq = fq->largo * st, le = fe->largo * st;
        bool q0 = false, q1 = false;
        int i0 = -1;
        for (int sentido = 0; sentido < 2; sentido++) {
            bool up = sentido == 0, c0 = quiebres == 2 || (quiebres == 1 && !up), c1 = quiebres == 2 || (quiebres == 1 && up);
            for (int i = 0; i <= nf; i++) {
                float e0 = (float)i * ll * st + (c0 ? lq : 0.0f), e1 = e0 + le;
                float desde = c0 ? suelo_min(&s, e0 - lq, e0) : suelo_en(&s, e0), hasta = c1 ? suelo_min(&s, e1, e1 + lq) : suelo_en(&s, e1);
                float err = fabsf((hasta - desde) * (up ? 1.0f : -1.0f) - sube);
                if (err < mejor - 0.01f) mejor = err, i0 = i, q0 = c0, q1 = c1;
            }
        }
        if (mejor > ACEPTA * sube) {
            for (int k = 0; k < n; k++) t[nt++] = (Trozo){ mod, fm->largo };
        } else {
            for (int k = 0; k < i0; k++) t[nt++] = (Trozo){ llano, ll };
            if (q0) t[nt++] = (Trozo){ qb, fq->largo };
            t[nt++] = (Trozo){ esc, fe->largo };
            if (q1) t[nt++] = (Trozo){ qb, fq->largo };
            for (int k = i0; k < nf; k++) t[nt++] = (Trozo){ llano, ll };
        }
    }
    // Las juntas: donde caen a lo largo (d) y el alto del adarve en cada una (wj).
    float total = 0.0f, d[TROZOS_MAX + 1], wj[TROZOS_MAX + 1];
    for (int k = 0; k < nt; k++) total += t[k].largo;
    float st = len / total;
    d[0] = 0.0f;
    for (int k = 0; k < nt; k++) d[k + 1] = d[k] + t[k].largo * st;
    for (int k = 0; k <= nt; k++) wj[k] = suelo_en(&s, d[k]) + fm->adarve;
    wj[0] = wa, wj[nt] = wb;
    for (int k = 0; k < nt; k++) // los quiebres, a nivel: sobre lo mas bajo de su suelo
        if (es_quiebre(t[k].mod)) wj[k] = wj[k + 1] = suelo_min(&s, d[k], d[k + 1]) + fq->adarve;
    // Que ningun muro suba mas de RAMPA_MAX de su largo (la punta alta, bajada; las de los portones quedan) y que ninguno
    // flote: se bajan sus juntas (y las de los quiebres, parejas) hasta que nada cambia.
    for (int vuelta = 0; vuelta < 8; vuelta++) {
        bool cambia = false;
        for (int pasada = 0; pasada < 2; pasada++)
            for (int i = 0; i < nt; i++) {
                int k = pasada ? nt - 1 - i : i, alta = pasada ? k : k + 1, baja = pasada ? k + 1 : k;
                float tope = wj[baja] + RAMPA_MAX * (d[k + 1] - d[k]);
                bool fija = (alta == 0 && ha > SIN_ALTO) || (alta == nt && hb > SIN_ALTO);
                if (!es_escalonada(t[k].mod) && !fija && wj[alta] > tope + 0.01f) wj[alta] = tope, cambia = true;
            }
        for (int k = 0; k < nt; k++) {
            float e0, e1;
            altos(&t[k], wj[k], wj[k + 1], &e0, &e1);
            float b0 = wj[k] - e0, b1 = wj[k + 1] - e1;
            float sobra = fmaxf(b0 - suelo_en(&s, d[k]), b1 - suelo_en(&s, d[k + 1]));
            for (int i = (int)ceilf(d[k] / s.paso); i <= s.n && (float)i * s.paso <= d[k + 1]; i++)
                sobra = fmaxf(sobra, b0 + (b1 - b0) * ((float)i * s.paso - d[k]) / (d[k + 1] - d[k]) - s.h[i]);
            if (sobra > 0.01f) wj[k] -= sobra, wj[k + 1] -= sobra, cambia = true;
        }
        for (int k = 0; k < nt; k++)
            if (es_quiebre(t[k].mod) && fabsf(wj[k] - wj[k + 1]) > 0.001f) wj[k] = wj[k + 1] = fminf(wj[k], wj[k + 1]), cambia = true;
        if (!cambia) break;
    }
    // Las piezas, con su rampa: su +Z en el mundo es (-oz, ox), con el tramo (sg 1) o al reves (-1).
    float sg = dx * -oz + dz * ox >= 0.0f ? 1.0f : -1.0f, yaw = atan2f(-oz, ox), cerca = 1e9f;
    MurallaPieza *medio = NULL;
    bool ladera = muralla_forma(MURO_EMPALIZADA_PENDIENTE)->largo > 1.0f;
    for (int k = 0; k < nt; k++) {
        MurallaModulo pm = t[k].mod;
        float wm = sg > 0.0f ? wj[k] : wj[k + 1], wp = sg > 0.0f ? wj[k + 1] : wj[k], a, b; // el adarve en su -Z y su +Z
        if (pm == MURO_EMPALIZADA && ladera && fabsf(wp - wm) >= LADERA * t[k].largo * st) pm = MURO_EMPALIZADA_PENDIENTE;
        const MurallaForma *f = muralla_forma(pm);
        bool espejo = con_perfil(pm) && wp < wm;
        puntas(pm, espejo ? &b : &a, espejo ? &a : &b);
        float rampa = (wp - wm) - (b - a), dm = 0.5f * (d[k] + d[k + 1]), px = ax + dx * dm, pz = az + dz * dm;
        MurallaPieza *p = nueva(m);
        if (!p) break;
        *p = (MurallaPieza){ (uint8_t)pm, (uint8_t)r, 0, 0, px - ox * f->linea, wm - a + 0.5f * rampa, pz - oz * f->linea, yaw, st, 1.0f,
                             0.0f, 0.0f, 0.0f, rampa, (uint8_t)espejo };
        float c = fabsf(dm - 0.5f * len) + 30.0f * fabsf(rampa) / (t[k].largo * st) +
                  (es_escalonada(pm) ? 1e6f : con_perfil(pm) || es_quiebre(pm) ? 1e3f : 0.0f);
        if (c < cerca) cerca = c, medio = p;
    }
    return medio;
}

// La torre mod de la region con su centro en (x, z), su X hacia (ox, oz) (su puerta, en su cara de -X) y a escala esc.
// El torreon, hundido hasta lo mas bajo del suelo bajo su planta (adelante, atras y a los lados): no flota de la ladera.
static void torre(Muralla *m, const World *w, MurallaModulo mod, Region r, float x, float z, float ox, float oz, float esc) {
    MurallaPieza *p = nueva(m);
    if (!p) return;
    const MurallaForma *f = muralla_forma(mod);
    float y = world_height(w, x, z);
    if (mod == MURO_TORREON)
        for (int k = 0; k < 4; k++) {
            float a = (float)k * 0.5f * PI_F, rr = 0.8f * f->cuerpo;
            y = fminf(y, world_height(w, x + cosf(a) * rr, z + sinf(a) * rr));
        }
    *p = (MurallaPieza){ (uint8_t)mod, (uint8_t)r, 0, 0, x, y, z, atan2f(-oz, ox), 1.0f, esc, f->adarve * esc, f->ax1 * esc, 0.0f, 0.0f, 0 };
}

// Cuanto ocupa la torre mod de una esquina (su X hacia (ux, uz)) a lo largo de la direccion (dx, dz), desde su centro:
// su cuerpo (sin el zocalo ni lo que vuela arriba, que el muro no deje rendija) visto en esa direccion; el de las
// redondas, su radio.
static float torre_ocupa(MurallaModulo mod, float ux, float uz, float dx, float dz) {
    float a = fabsf(dx * ux + dz * uz), b = fabsf(-dx * uz + dz * ux), c = muralla_forma(mod)->cuerpo;
    return (es_redonda(mod) ? c : c / fmaxf(fmaxf(a, b), 0.2f)) - METIDO;
}

// La escalera de la region que sube al adarve del muro p (su X hacia (ox, oz)), a su alto (la de la empalizada, mas
// chica): a lo largo del muro, por adentro, con su descanso (su +X) al borde de adentro del adarve; o derecha hacia
// adentro (derecha), con su descanso (su -Z) contra ese borde, en el medio del muro.
static void escalera(Muralla *m, const MurallaPieza *p, float ox, float oz, bool derecha) {
    const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo), *e = muralla_forma(MURO_ESCALERA);
    MurallaPieza *q = nueva(m);
    if (!q) return;
    float esc = f->adarve / e->adarve;
    *q = *p;
    q->modulo = MURO_ESCALERA, q->largo = 1.0f, q->escala = esc, q->variante = derecha ? 1 : 0, q->rampa = 0.0f, q->espejo = 0; // a nivel
    if (derecha) { // su -Z hacia afuera: el descanso entra un poco en el adarve
        float d = f->ax0 + 0.1f - 0.5f * e->largo * esc;
        q->x = p->x + ox * d, q->z = p->z + oz * d, q->yaw = atan2f(-ox, -oz);
        return;
    }
    // En la X del muro, junto a su cara de adentro; a lo largo, con el descanso (su -Z, DESCANSO de su largo) frente al
    // medio del muro: en una ladera, el muro de al lado puede tener su adarve mas alto o mas bajo.
    float d = f->ax0 - HOLGURA - e->x1 * esc, a = (0.5f - 0.5f * DESCANSO) * e->largo * esc;
    q->x = p->x + ox * d - oz * a, q->z = p->z + oz * d + ox * a;
}

// El antemuro de la puerta g (la puerta acodada, src/sim/army.h), en el marco de la puerta: (cx, cz) su centro sobre
// la linea, X hacia afuera (ox, oz) y Z de costado: el muro de adelante, el costado cerrado y sus dos torres.
static void antemuro(Muralla *m, const World *w, Region r, int g, float cx, float cz, float ox, float oz) {
    float zx = -oz, zz = ox, s = (float)city_gate_closed_side(g), o = CITY_BARBICAN_OUT, h = CITY_BARBICAN_HALF;
    const MurallaForma *f = muralla_forma(muro_de(r));
#define PG(X, Z) cx + ox * (X) + zx * (Z), cz + oz * (X) + zz * (Z)
    tramo(m, w, r, PG(o, -h + 1.0f), PG(o, h - 1.0f), ox, oz, SIN_ALTO, SIN_ALTO);
    tramo(m, w, r, PG(f->x1 - f->linea, s * h), PG(o - 1.0f, s * h), zx * s, zz * s, SIN_ALTO, SIN_ALTO);
    // Sus torres, mas chicas: en la esquina cerrada y en la punta de la boca.
    torre(m, w, torre_de(r), r, PG(o + 0.25f, s * (h + 0.25f)), ox, oz, ANTEMURO);
    torre(m, w, torre_de(r), r, PG(o + 0.25f, -s * (h - 1.25f)), ox, oz, ANTEMURO);
#undef PG
}

// El recinto de adentro del desierto: un cuadrado de medio lado l->inner alrededor del centro, con sus dos puertas en el
// medio del lado que mira a l->inner_yaw y del opuesto (frente a las dos de afuera: de cada puerta de afuera se ve la de
// adentro; siempre abiertas, no son la linea del asedio), sus cuatro torres en las esquinas y una escalera en cada uno de
// los otros dos lados.
static void recinto_adentro(Muralla *m, const World *w, Region r, const CityLine *l) {
    float H = l->inner, ca = cosf(l->inner_yaw), sa = sinf(l->inner_yaw), vx[4], vz[4];
    static const float SX[4] = { 1.0f, 1.0f, -1.0f, -1.0f }, SZ[4] = { -1.0f, 1.0f, 1.0f, -1.0f }; // contrario al reloj
    for (int k = 0; k < 4; k++) {
        vx[k] = m->x + ca * H * SX[k] - sa * H * SZ[k], vz[k] = m->z + sa * H * SX[k] + ca * H * SZ[k];
        float ux = vx[k] - m->x, uz = vz[k] - m->z, d = sqrtf(ux * ux + uz * uz);
        torre(m, w, torre_de(r), r, vx[k], vz[k], ux / d, uz / d, 1.0f);
    }
    for (int k = 0; k < 4; k++) { // el lado k, de la esquina k a la siguiente; el 0 y el 2, los de las puertas
        int j = (k + 1) % 4;
        float dx = vx[j] - vx[k], dz = vz[j] - vz[k], len = sqrtf(dx * dx + dz * dz);
        dx /= len, dz /= len;
        float ox = dz, oz = -dx, ui = (vx[k] - m->x) / (H * 1.41421356f), wi = (vz[k] - m->z) / (H * 1.41421356f);
        float uj = (vx[j] - m->x) / (H * 1.41421356f), wj = (vz[j] - m->z) / (H * 1.41421356f);
        float oi = torre_ocupa(torre_de(r), ui, wi, dx, dz), oj = torre_ocupa(torre_de(r), uj, wj, dx, dz);
        float ax = vx[k] + dx * oi, az = vz[k] + dz * oi, bx = vx[j] - dx * oj, bz = vz[j] - dz * oj;
        if (k == 0 || k == 2) {
            float cx = 0.5f * (vx[k] + vx[j]), cz = 0.5f * (vz[k] + vz[j]), half = 0.5f * muralla_forma(puerta_de(r))->largo - METIDO;
            MurallaPieza *p = poner(m, w, puerta_de(r), r, cx, cz, ox, oz, 1.0f);
            float hp = p ? p->y : SIN_ALTO;
            if (p) p->variante = (uint8_t)(MURALLA_PUERTA_ADENTRO + k / 2);
            tramo(m, w, r, ax, az, cx - dx * half, cz - dz * half, ox, oz, SIN_ALTO, hp);
            tramo(m, w, r, cx + dx * half, cz + dz * half, bx, bz, ox, oz, hp, SIN_ALTO);
            continue;
        }
        MurallaPieza *p = tramo(m, w, r, ax, az, bx, bz, ox, oz, SIN_ALTO, SIN_ALTO);
        if (p) escalera(m, p, ox, oz, false);
    }
}

// Las piezas sobre la linea l, relativa a (cx, cz), con lo de la region r (sus muros, sus torres y sus portones): las
// torres en sus esquinas, con su puerta hacia adentro; los muros entre ellas; los portones en el medio de los tramos de
// sus puertas (con su antemuro, si lleva) y las escaleras de su cultura (city_line_stair). chica: una fortaleza derruida
// chica, una torre con un pedazo de muro.
static void sobre_linea(Muralla *out, const World *w, Region r, const CityLine *l, float cx, float cz, bool chica) {
    float ux[CITY_LINE_MAX], uz[CITY_LINE_MAX];
    for (int i = 0; i < l->n; i++) {
        float d = sqrtf(l->x[i] * l->x[i] + l->z[i] * l->z[i]);
        ux[i] = l->x[i] / d, uz[i] = l->z[i] / d;
        if (!chica || i == 0) torre(out, w, torre_en(r, l, i), r, cx + l->x[i], cz + l->z[i], ux[i], uz[i], 1.0f);
    }
    for (int i = 0; i < l->n; i++) {
        int j = (i + 1) % l->n, g = city_line_gate(l, i);
        float mx, mz, ox, oz, dx = l->x[j] - l->x[i], dz = l->z[j] - l->z[i], len = sqrtf(dx * dx + dz * dz);
        city_line_seg_mid(l, i, &mx, &mz, &ox, &oz);
        dx /= len, dz /= len;
        float oi = torre_ocupa(torre_en(r, l, i), ux[i], uz[i], dx, dz), oj = torre_ocupa(torre_en(r, l, j), ux[j], uz[j], dx, dz);
        float ax = cx + l->x[i] + dx * oi, az = cz + l->z[i] + dz * oi, bx = cx + l->x[j] - dx * oj, bz = cz + l->z[j] - dz * oj;
        if (chica) { // un pedazo de muro junto a su torre
            if (i == 0) tramo(out, w, r, ax, az, ax + dx * 8.0f, az + dz * 8.0f, ox, oz, SIN_ALTO, SIN_ALTO);
            continue;
        }
        if (g < 0) {
            MurallaPieza *p = tramo(out, w, r, ax, az, bx, bz, ox, oz, SIN_ALTO, SIN_ALTO);
            int e = city_line_stair(l, i);
            if (p && e) escalera(out, p, ox, oz, e == 2);
            continue;
        }
        float px = cx + mx, pz = cz + mz, half = 0.5f * muralla_forma(puerta_de(r))->largo - METIDO;
        MurallaPieza *p = poner(out, w, puerta_de(r), r, px, pz, ox, oz, 1.0f);
        float hp = p ? p->y : SIN_ALTO; // los tramos de los lados llegan a su alto: el adarve sigue sobre el porton
        if (p) p->variante = (uint8_t)g;
        tramo(out, w, r, ax, az, px - dx * half, pz - dz * half, ox, oz, SIN_ALTO, hp);
        tramo(out, w, r, px + dx * half, pz + dz * half, bx, bz, ox, oz, hp, SIN_ALTO);
        if (l->barbican) antemuro(out, w, r, g, px, pz, ox, oz);
    }
}

bool muralla_capital(const World *w, int idx, Muralla *out) {
    if (!w || idx < 0 || idx >= w->settlement_count || idx >= SETTLEMENTS_MAX) return false;
    const Settlement *s = &w->settlements[idx];
    if (s->kind != SETTLE_CAPITAL) return false;
    memset(out, 0, sizeof(*out));
    const CityLine *l = &out->linea;
    if (!city_line_plan(w, idx, &out->linea)) return false;
    out->x = s->x, out->z = s->z, out->r = l->reach + 6.0f, out->sitio = -1;
    sobre_linea(out, w, (Region)s->region, l, s->x, s->z, false);
    if (l->inner > 0.0f) recinto_adentro(out, w, (Region)s->region, l);
    return true;
}

// Un numero de 0 a 1 de la pieza k de un sitio (siempre el mismo): cuanto se rompio.
static float azar(uint32_t s, int k) {
    uint32_t h = s * 0x9E3779B1u ^ (uint32_t)k * 0x85EBCA6Bu;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12, h *= 0x297A2D39u, h ^= h >> 15;
    return (float)(h >> 8) / 16777216.0f;
}

// Rompe las piezas desde la desde (una fortaleza derruida): las torres de madera se pudrieron y de las de piedra o
// adobe queda el munon; de los muros, unos cayeron (se van) y los demas se hunden de un cuarto a dos tercios de su
// alto, inclinados. Lo que queda no se camina arriba ni se sube (muralla_adarve, muralla_torre_cerca).
static void romper(Muralla *m, int desde, uint32_t semilla) {
    int n = desde, caido = -1;
    for (int k = desde; k < m->piezas; k++) {
        MurallaPieza p = m->pieza[k];
        float a = azar(semilla, k), b = azar(semilla + 7u, k);
        bool torre = es_torre(p.modulo);
        if (!torre && p.modulo != MURO_ESCALERA && a < 0.3f) caido = k;
        if (p.modulo == MURO_ESCALERA || p.modulo == MURO_TORRE_MADERA || (!torre && a < 0.3f)) continue;
        float alto = torre ? p.arriba + 1.0f : muralla_forma((MurallaModulo)p.modulo)->alto;
        p.roto = (uint8_t)(a < 0.6f ? 1 : a < 0.85f ? 2 : 3);
        p.y -= alto * (torre ? 0.45f + 0.2f * b : 0.2f + 0.15f * (float)p.roto + 0.1f * b);
        p.cae = torre ? 0.0f : (b - 0.5f) * 0.14f * (float)p.roto;
        m->pieza[n++] = p;
    }
    if (n == desde && caido >= 0) { // que quede algo: el ultimo muro caido, hundido a la mitad
        m->pieza[n] = m->pieza[caido], m->pieza[n].roto = 2;
        m->pieza[n].y -= 0.5f * muralla_forma((MurallaModulo)m->pieza[n].modulo)->alto;
        n++;
    }
    m->piezas = n;
}

// La linea de un fuerte (o de una fortaleza derruida) chica, de la cultura de su region (docs/PLAN_CIUDADELAS.md), con su
// puerta en el tramo 0, adelante (su +X: st->yaw), y todo a menos de MURALLA_RECINTO * 0,75 del centro (la huella de un
// sitio, WORLD_FOOT_SITE). La estepa seca: el poligono de adobe de ocho torres, con la puerta entre dos de ellas; el
// bosque, el ovalo de seis; el altiplano y los fiordos, seis torres que se quiebran un poco; el desierto, el cuadrado.
static void linea_fuerte(const WorldSite *st, int site, CityLine *l) {
    memset(l, 0, sizeof(*l));
    for (int g = 0; g < CITY_GATES; g++) l->gate_seg[g] = -1;
    float front = -st->yaw, h = 0.5f * MURALLA_RECINTO; // el angulo de su +X, (cos yaw, -sin yaw)
    int n = st->region == REGION_STEPPE ? 8 : st->region == REGION_DESERT ? 4 : 6;
    float step = 2.0f * PI_F / (float)n;
    for (int k = 0; k < n; k++) {
        float a = front + ((float)k - 0.5f) * step, r = h * 1.41421356f, j = azar((uint32_t)site * 0x2545F491u, k) - 0.5f;
        bool door = k <= 1; // las dos torres de la puerta
        switch (st->region) {
        case REGION_STEPPE: r = 15.0f + (door ? 1.0f : 1.6f * j), a += door ? 0.0f : 0.12f * j; break;
        case REGION_FOREST: { // el ovalo, a lo largo de su frente; las torres de la puerta, justas para el porton
            float th = a - front, c = 12.0f * cosf(th), sn = 16.0f * sinf(th);
            r = door ? 12.6f : 16.0f * 12.0f / sqrtf(c * c + sn * sn);
            break;
        }
        case REGION_HIGHLAND:
        case REGION_FJORD: r = 14.5f + (door ? 0.5f : 1.4f * j), a += door ? 0.0f : 0.1f * j; break;
        default: break; // el desierto: el cuadrado de antes
        }
        l->x[k] = cosf(a) * r, l->z[k] = sinf(a) * r;
    }
    l->n = n, l->gates = 1, l->gate_seg[0] = 0;
    l->style = (uint8_t)(st->region == REGION_STEPPE    ? CITADEL_TERRACES
                         : st->region == REGION_DESERT  ? CITADEL_DOUBLE
                                                        : city_citadel_style(st->region));
    city_line_finish(l);
}

bool muralla_sitio(const World *w, int site, Muralla *out) {
    if (!w || site < 0 || site >= w->site_count) return false;
    const WorldSite *st = &w->sites[site];
    if (st->kind != SITE_FORT && st->kind != SITE_RUINED_FORT && st->kind != SITE_QUEMADA) return false;
    memset(out, 0, sizeof(*out));
    out->x = st->x, out->z = st->z, out->sitio = site, out->r = MURALLA_RECINTO + 14.0f;
    // La de una tierra quemada (src/sim/quemadas.h), siempre de las grandes: el recinto entero, roto.
    bool ruina = st->kind != SITE_FORT, chica = st->kind == SITE_RUINED_FORT && (int)(fabsf(st->x) * 0.37f + fabsf(st->z) * 0.61f) % 4 < 2;
    linea_fuerte(st, site, &out->linea);
    // Lo de su region; los de la estepa seca, de adobe.
    sobre_linea(out, w, st->region == REGION_STEPPE ? REGION_DESERT : st->region, &out->linea, st->x, st->z, chica);
    // Los de la estepa seca, con dos terrazas atras, una al lado de la otra, con su escalera hacia la puerta (como en su
    // vista, estepa_seca_terrazas.jpg): lo de arriba, a un paso del muro.
    if (out->linea.style == CITADEL_TERRACES && !chica) {
        const MurallaForma *f = muralla_forma(MURO_TERRAZA);
        float ox = cosf(-st->yaw), oz = sinf(-st->yaw), back = TERRAZA_ATRAS;
        for (int k = -1; k <= 1; k += 2) {
            float along = (float)k * (0.5f * f->largo + 0.3f), x = st->x - ox * back - oz * along, z = st->z - oz * back + ox * along;
            MurallaPieza *p = nueva(out);
            if (p) *p = (MurallaPieza){ MURO_TERRAZA, REGION_DESERT, 0, 0, x, suelo(w, x, z, -oz, ox, f->largo), z, atan2f(-oz, ox), 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0 };
        }
    }
    if (ruina) romper(out, 0, (uint32_t)site * 2654435761u ^ w->seed);
    return true;
}

// ------------------------------------------------------------------ lo que se pisa y lo que choca
// El medio lado de la planta de la torre p: lo que mas sale (la base de las de adobe y de piedra, cuyas paredes van en
// talud; el zocalo y la plataforma de la de madera).
static float planta(const MurallaPieza *p) { return muralla_forma((MurallaModulo)p->modulo)->x1 * p->escala; }

// (x, z) en el marco de la pieza: lx a lo largo de su X, lz de su Z.
static void local(const MurallaPieza *p, float x, float z, float *lx, float *lz) {
    float ux = cosf(p->yaw), uz = -sinf(p->yaw), dx = x - p->x, dz = z - p->z;
    *lx = dx * ux + dz * uz, *lz = -dx * uz + dz * ux;
}

// Del marco de la pieza al mundo.
static void mundo(const MurallaPieza *p, float lx, float lz, float *x, float *z) {
    float ux = cosf(p->yaw), uz = -sinf(p->yaw);
    *x = p->x + ux * lx - uz * lz, *z = p->z + uz * lx + ux * lz;
}

// El alto de los escalones de la escalera p en su lz (sube hacia -Z), sobre su base.
static float escalon(const MurallaPieza *p, float lz) {
    const MurallaForma *e = muralla_forma(MURO_ESCALERA);
    float l = e->largo * p->escala, u = ((lz + 0.5f * l) / l - 0.02f) / 0.96f * (float)(MURALLA_MUESTRAS - 1);
    u = u < 0.0f ? 0.0f : u > (float)(MURALLA_MUESTRAS - 1) ? (float)(MURALLA_MUESTRAS - 1) : u;
    int k = (int)u;
    if (k >= MURALLA_MUESTRAS - 1) return e->perfil[MURALLA_MUESTRAS - 1] * p->escala;
    return (e->perfil[k] + (e->perfil[k + 1] - e->perfil[k]) * (u - (float)k)) * p->escala;
}

// El descanso de la escalera: lo que esta a la altura de su tope (de ahi se pasa al adarve, por su +X).
static bool descanso(const MurallaPieza *p, float lz) {
    float top = muralla_forma(MURO_ESCALERA)->adarve * p->escala;
    return escalon(p, lz) > top - 0.1f;
}

// El alto de lo que se pisa por el medio de las escaleras de la terraza p en su lx (de x0 a x1), sobre su base.
static float terraza_alto(const MurallaPieza *p, float lx) {
    const MurallaForma *f = muralla_forma(MURO_TERRAZA);
    float x0 = f->x0 + 0.02f * (f->x1 - f->x0), x1 = f->x1 - 0.02f * (f->x1 - f->x0);
    float u = (lx / p->escala - x0) / (x1 - x0) * (float)(MURALLA_MUESTRAS - 1);
    u = u < 0.0f ? 0.0f : u > (float)(MURALLA_MUESTRAS - 1) ? (float)(MURALLA_MUESTRAS - 1) : u;
    int k = (int)u;
    if (k >= MURALLA_MUESTRAS - 1) return f->perfil[MURALLA_MUESTRAS - 1] * p->escala;
    return (f->perfil[k] + (f->perfil[k + 1] - f->perfil[k]) * (u - (float)k)) * p->escala;
}

// De que es lo que se pisa arriba de la pieza p: 1, de tablas; 2, de piedra o de adobe.
static int piso_de(const MurallaPieza *p) {
    int m = p->modulo;
    return m == MURO_EMPALIZADA || m == MURO_EMPALIZADA_CORTA || m == MURO_ESCALERA || m == MURO_TORRE_MADERA || m == MURO_EMPALIZADA_PENDIENTE ||
                   m == MURO_EMPALIZADA_ESCALONADA || m == MURO_EMPALIZADA_QUIEBRE
               ? 1
               : 2;
}

float muralla_adarve(const Muralla *m, float x, float z, float y, int *piso) {
    float best = -1e9f;
    if (!m || (x - m->x) * (x - m->x) + (z - m->z) * (z - m->z) > m->r * m->r) return best;
    for (int k = 0; k < m->piezas; k++) {
        const MurallaPieza *p = &m->pieza[k];
        float dx = x - p->x, dz = z - p->z, lx, lz, deck = -1e9f;
        if (dx * dx + dz * dz > 100.0f || p->roto) continue; // ninguna pieza pasa de 10 m de su centro; las rotas no se caminan
        local(p, x, z, &lx, &lz);
        if (con_adarve(p->modulo)) {
            const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo);
            if (fabsf(lz) <= 0.5f * f->largo * p->largo && lx >= f->ax0 - HOLGURA && lx <= f->ax1) deck = muralla_pieza_adarve(p, lz);
        } else if (p->modulo == MURO_ESCALERA) { // a lo largo: del descanso se pasa al adarve por su +X; derecha, por su -Z
            const MurallaForma *e = muralla_forma(MURO_ESCALERA);
            float hz = 0.5f * e->largo * p->escala, x1 = !p->variante && descanso(p, lz) ? e->x1 + HOLGURA : e->ax1;
            if (lz <= hz && lz >= -hz - (p->variante ? HOLGURA : 0.0f) && lx >= e->ax0 * p->escala && lx <= x1 * p->escala)
                deck = p->y + escalon(p, lz);
        } else if (es_torre(p->modulo)) {
            if (fabsf(lx) <= p->medio && fabsf(lz) <= p->medio) deck = p->y + p->arriba;
        } else if (p->modulo == MURO_TERRAZA) { // por el medio de sus escaleras, el perfil; a los lados, lo de arriba
            const MurallaForma *f = muralla_forma(MURO_TERRAZA);
            float hz = 0.5f * f->largo * p->escala - 0.3f;
            if (fabsf(lz) <= f->hueco * p->escala && lx >= f->x0 * p->escala && lx <= f->x1 * p->escala) deck = p->y + terraza_alto(p, lx);
            else if (fabsf(lz) <= hz && lx >= f->ax0 * p->escala && lx <= f->ax1 * p->escala) deck = p->y + f->adarve * p->escala;
        }
        if (deck > best && y >= deck - MURALLA_ESCALON) {
            best = deck;
            if (piso) *piso = piso_de(p);
        }
    }
    return best;
}

// Una caja en el marco de la pieza (de x0 a x1 en su X, de z0 a z1 en su Z), si cabe y esta cerca.
static void caja(const MurallaPieza *p, float x0, float x1, float z0, float z1, float x, float z, float range, SweepShape *out, int *n,
                 int max) {
    float cx, cz, hx = 0.5f * (x1 - x0), hz = 0.5f * (z1 - z0);
    mundo(p, 0.5f * (x0 + x1), 0.5f * (z0 + z1), &cx, &cz);
    float near = range + sqrtf(hx * hx + hz * hz);
    if (*n >= max || (cx - x) * (cx - x) + (cz - z) * (cz - z) > near * near) return;
    out[(*n)++] = (SweepShape){ SWEEP_BOX, cx, cz, cosf(p->yaw), -sinf(p->yaw), hx, hz, 0.0f };
}

int muralla_obstaculos(const Muralla *m, float x, float z, float y, float range, SweepShape *out, int max) {
    int n = 0;
    if (!m || (x - m->x) * (x - m->x) + (z - m->z) * (z - m->z) > (m->r + range) * (m->r + range)) return 0;
    for (int k = 0; k < m->piezas && n < max; k++) {
        const MurallaPieza *p = &m->pieza[k];
        float dx = x - p->x, dz = z - p->z, near = range + 10.0f;
        if (dx * dx + dz * dz > near * near) continue;
        if (p->roto) { // lo que queda de una pieza rota: su planta, si asoma
            const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo);
            float alto = es_torre(p->modulo) ? p->arriba : f->alto, a = es_torre(p->modulo) ? planta(p) : 0.0f;
            if (p->y + alto < y + 0.5f) continue;
            if (es_torre(p->modulo)) caja(p, -a, a, -a, a, x, z, range, out, &n, max);
            else caja(p, f->x0, f->x1, -0.5f * f->largo * p->largo, 0.5f * f->largo * p->largo, x, z, range, out, &n, max);
        } else if (p->modulo == MURO_TORRE_PUERTA) { // la torre de la puerta: a los lados del paso, de abajo arriba
            const MurallaForma *f = muralla_forma(MURO_TORRE_PUERTA);
            float hz = 0.5f * f->largo * p->largo;
            caja(p, f->x0, f->x1, -hz, -f->hueco, x, z, range, out, &n, max);
            caja(p, f->x0, f->x1, f->hueco, hz, x, z, range, out, &n, max);
        } else if (p->modulo == MURO_TERRAZA) {
            const MurallaForma *f = muralla_forma(MURO_TERRAZA);
            float e = p->escala, hz = 0.5f * f->largo * e, hw = f->hueco * e, a0 = f->ax0 * e, a1 = f->ax1 * e;
            if (y >= p->y + f->adarve * e - MURALLA_ESCALON) { // arriba: su borde, salvo donde llegan las escaleras
                caja(p, a0, a1, -hz, -hz + 0.3f, x, z, range, out, &n, max);
                caja(p, a0, a1, hz - 0.3f, hz, x, z, range, out, &n, max);
                for (int s = -1; s <= 1; s += 2) {
                    float bx = s > 0 ? a1 : a0 - 0.3f;
                    caja(p, bx, bx + 0.3f, -hz, -hw, x, z, range, out, &n, max);
                    caja(p, bx, bx + 0.3f, hw, hz, x, z, range, out, &n, max);
                }
            } else { // abajo: lo de arriba, macizo, y las paredes de sus escaleras (se sube por su pie)
                caja(p, a0, a1, -hz, hz, x, z, range, out, &n, max);
                for (int s = -1; s <= 1; s += 2) {
                    caja(p, a1, f->x1 * e, (float)s * hw - 0.15f, (float)s * hw + 0.15f, x, z, range, out, &n, max);
                    caja(p, f->x0 * e, a0, (float)s * hw - 0.15f, (float)s * hw + 0.15f, x, z, range, out, &n, max);
                }
            }
        } else if (con_adarve(p->modulo)) {
            const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo);
            float hz = 0.5f * f->largo * p->largo, lx, lz;
            local(p, x, z, &lx, &lz);
            if (y >= muralla_pieza_adarve(p, lz < -hz ? -hz : lz > hz ? hz : lz) - MURALLA_ESCALON) { // arriba: el parapeto de afuera
                caja(p, f->ax1, f->x1, -hz, hz, x, z, range, out, &n, max);
            } else if (f->hueco > 0.0f) { // un porton: sus dos cuerpos, a los lados del hueco
                caja(p, f->x0, f->x1, -hz, -f->hueco, x, z, range, out, &n, max);
                caja(p, f->x0, f->x1, f->hueco, hz, x, z, range, out, &n, max);
            } else {
                caja(p, f->x0, f->x1, -hz, hz, x, z, range, out, &n, max);
            }
        } else if (p->modulo == MURO_ESCALERA) { // sus barandas: la de afuera, entera; la del muro, hasta el descanso
            const MurallaForma *e = muralla_forma(MURO_ESCALERA);
            float hz = 0.5f * e->largo * p->escala, x0 = e->ax0 * p->escala, x1 = e->ax1 * p->escala, zd = hz;
            while (!p->variante && zd > -hz && descanso(p, zd - 0.1f) == false) zd -= 0.1f; // donde empieza el descanso
            if (p->variante) zd = -hz; // la derecha hacia adentro: las dos, enteras
            caja(p, x0 - 0.16f, x0, -hz, hz, x, z, range, out, &n, max);
            caja(p, x1, x1 + 0.16f, zd, hz, x, z, range, out, &n, max);
        } else if (es_torre(p->modulo)) {
            float a = planta(p);
            if (y >= p->y + p->arriba - MURALLA_ESCALON) { // arriba: las almenas
                caja(p, -a, -p->medio, -a, a, x, z, range, out, &n, max);
                caja(p, p->medio, a, -a, a, x, z, range, out, &n, max);
                caja(p, -p->medio, p->medio, -a, -p->medio, x, z, range, out, &n, max);
                caja(p, -p->medio, p->medio, p->medio, a, x, z, range, out, &n, max);
            } else {
                caja(p, -a, a, -a, a, x, z, range, out, &n, max);
            }
        }
    }
    return n;
}

// ------------------------------------------------------------------ las torres
// Donde van las hojas de la puerta de la torre p, en su X (en su cara de adentro).
static float cara(const MurallaPieza *p) {
    return muralla_forma((MurallaModulo)p->modulo)->hoja_x * p->escala;
}

void muralla_torre_puerta(const Muralla *m, int k, float out[3]) {
    const MurallaPieza *p = &m->pieza[k];
    mundo(p, cara(p) - 0.9f, 0.0f, &out[0], &out[2]);
    out[1] = p->y;
}

void muralla_torre_tope(const Muralla *m, int k, float out[3]) {
    const MurallaPieza *p = &m->pieza[k];
    mundo(p, -0.5f * p->medio, 0.0f, &out[0], &out[2]); // junto a la trampilla, del lado de adentro
    out[1] = p->y + p->arriba;
}

int muralla_torre_cerca(const Muralla *m, float x, float z, float y, float r, bool *bajo) {
    int best = -1;
    float bd = r * r;
    if (!m) return -1;
    for (int k = 0; k < m->piezas; k++) {
        if (!es_torre(m->pieza[k].modulo) || m->pieza[k].roto) continue;
        float pt[3], tp[3];
        muralla_torre_puerta(m, k, pt);
        muralla_torre_tope(m, k, tp);
        float d0 = (pt[0] - x) * (pt[0] - x) + (pt[2] - z) * (pt[2] - z), d1 = (tp[0] - x) * (tp[0] - x) + (tp[2] - z) * (tp[2] - z);
        if (d0 < bd && fabsf(y - pt[1]) < 1.5f) best = k, bd = d0, *bajo = true;
        if (d1 < bd && fabsf(y - tp[1]) < 1.0f) best = k, bd = d1, *bajo = false;
    }
    return best;
}

bool muralla_punto_adarve(const Muralla *m, int k, float t, float out[3]) {
    if (!m || k < 0 || k >= m->piezas || !con_adarve(m->pieza[k].modulo) || m->pieza[k].roto) return false;
    const MurallaPieza *p = &m->pieza[k];
    const MurallaForma *f = muralla_forma((MurallaModulo)p->modulo);
    float hz = 0.5f * f->largo * p->largo - 0.6f;
    mundo(p, 0.5f * (f->ax0 + f->ax1), t * (hz > 0.0f ? hz : 0.0f), &out[0], &out[2]);
    out[1] = muralla_pieza_adarve(p, t * (hz > 0.0f ? hz : 0.0f));
    return true;
}
