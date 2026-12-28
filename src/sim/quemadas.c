// Las tierras quemadas (ver quemadas.h): el borde de cada mancha y lo que hay adentro, de la semilla y del sitio.
#include "quemadas.h"

#include <math.h>
#include <string.h>

#include "noise.h"
#include "rng.h"

#define PI_F 3.14159265f
#define BORDE_FREC 0.0065f   // 1/m: las lenguas del borde (unos 150 m de una a la otra)
#define BORDE_MANCHAS 0.026f // 1/m: los manchones de la franja (unos 40 m)
#define BORDE_JIRONES 0.09f  // 1/m: lo deshilachado de cada manchon (unos 11 m)
#define BORDE_TUERCE 0.012f  // 1/m: el ruido que tuerce los manchones (que no salgan redondos)
#define BORDE_TUERCE_M 45.0f // m: y cuanto los tuerce
#define BORDE_RUIDO 1.1f     // cuanto mueve el ruido lo quemado, en el medio de la franja
#define BORDE_SUELTAS 0.045f // 1/m: las manchas sueltas de afuera y las islas de adentro (de unos 10 a 20 m)
#define BORDE_PICO 0.3f      // el ruido de las manchas sueltas, desde aca: una mancha (o una isla, del otro lado)
#define BORDE_SUELTA 1.4f    // y cuanto suma (o resta) al campo cada una
#define BORDE_NEGRO 0.08f    // lo que tarda el campo de la franja en pasar de chamuscado a negro (un borde neto)
#define BORDE_SECO 0.45f     // y de sano a chamuscado (mas de a poco)
#define BORDE_SECO_AFUERA 0.25f // y cuanto mas afuera llega lo chamuscado que lo negro
#define CALOR_BORDE 0.8f     // m: lo que dura el calor afuera de una grieta o de un foco
#define GRIETA_SERPENTEA 0.6f // rad: cuanto se tuerce una grieta de un tramo al otro
#define GRIETA_VUELVE 0.3f    // y cuanto vuelve a su rumbo (que no de la vuelta)
#define FUERA_GRIETA 1.2f    // m: lo tirado, a esto del borde de una grieta (ni adentro ni encima)
#define REFRIEGA_ANCHO 7.0f  // m: lo que se desparrama lo de una refriega alrededor de su medio
#define RESERVA 340          // lugares de cosas guardados para lo suelto (carretas, estandartes, lanzas, troncos, cuerpos y los arboles)
#define DENTRO_GRIETA 0.95f  // las grietas, los focos y los brutos, en lo quemado del todo (world_quemada)
#define DENTRO_COSA 0.6f     // lo tirado, tambien en el borde
#define RUINA_SEPARA 2.0f    // m: lo que queda entre dos ruinas (de lo que ocupa una a lo que ocupa la otra)
#define RUINA_BRUTO 4.0f     // m: y entre una ruina y donde empieza a rondar un bruto
#define RUINA_GRIETA 1.0f    // m: y entre una ruina y una grieta
#define ARCO_PASO 3.5f       // m: el hueco entre dos tramos de la muralla de afuera (lo que se cayo)
#define PUEBLO_ANCHO 26.0f   // m: lo que se desparrama el pueblo quemado alrededor de su medio
#define SENDERO_TRAMO 16.0f  // m: el largo de cada tramo de un sendero (si le alcanzan los puntos)
#define FRENTE_PASOS 8.0f    // m: hacia afuera de un foco del frente, ya no hay ceniza
#define SENDERO_SERPENTEA 2.5f // m: cuanto se aparta de la recta, de un punto al otro
#define SENDERO_RUINA 1.0f   // m: lo que queda entre una ruina y un sendero
#define PEDREGAL_FREC 0.02f  // 1/m: los pedregales (unos 50 m)
#define PEDREGAL_DESDE 0.18f // el ruido, desde aca: pedregal

#include "quemadas.inc"

static uint32_t mezcla(uint32_t h) {
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

static float suave(float t) {
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    return t * t * (3.0f - 2.0f * t);
}

float quemada_radio(const World *w, int sitio) {
    uint32_t h = mezcla(w->seed ^ ((uint32_t)sitio * 0x9E3779B1u) ^ 0x51A6E0F3u);
    float hasta = w->sites[sitio].region == REGION_STEPPE ? QUEMADA_R_ESTEPA : QUEMADA_R_MAX; // la estepa, mas llena
    return QUEMADA_R_MIN + (hasta - QUEMADA_R_MIN) * (float)(h >> 8) * (1.0f / 16777216.0f);
}

// Quemado del todo hasta la franja del borde; en ella, a manchones (como en las vistas del usuario, arte/fuentes/mundo/
// quemadas): lenguas negras que entran en lo sano y entrantes sanos, manchas sueltas afuera e islas sin quemar adentro,
// cada una con su orla de lo chamuscado; pasado su alcance, nada. El campo de la franja va de 1 (adentro) a 0 (afuera) y el
// ruido lo mueve mas en el medio de ella que en sus puntas.
float world_quemada(const World *w, float x, float z, int *sitio) {
    float best = 0.0f;
    int bi = -1;
    for (int i = 0; i < w->site_count; i++) {
        const WorldSite *st = &w->sites[i];
        if (st->kind != SITE_QUEMADA) continue;
        float dx = x - st->x, dz = z - st->z, d2 = dx * dx + dz * dz, r = quemada_radio(w, i), lejos = QUEMADA_ALCANCE(r);
        if (d2 >= lejos * lejos) continue;
        float adentro = r * (1.0f - QUEMADA_TORCIDO) - QUEMADA_BORDE, d = sqrtf(d2), v = 1.0f;
        if (d > adentro) {
            uint32_t s = w->seed ^ 0xB0E5A7EDu ^ (uint32_t)i;
            float t = (d - adentro) / (lejos - adentro), medio = 2.0f * sqrtf(t * (1.0f - t)); // 0 en las puntas, 1 en el medio
            float tx = x + BORDE_TUERCE_M * fbm2d(x * BORDE_TUERCE, z * BORDE_TUERCE, s ^ 0x51u, 2);
            float tz = z + BORDE_TUERCE_M * fbm2d(x * BORDE_TUERCE, z * BORDE_TUERCE, s ^ 0x52u, 2);
            float n = 0.5f * fbm2d(x * BORDE_FREC, z * BORDE_FREC, s, 3) + 0.38f * fbm2d(tx * BORDE_MANCHAS, tz * BORDE_MANCHAS, s ^ 0x53u, 3) +
                      0.12f * noise2d(tx * BORDE_JIRONES, tz * BORDE_JIRONES, s ^ 0x54u);
            float g = fbm2d(tx * BORDE_SUELTAS, tz * BORDE_SUELTAS, s ^ 0x55u, 2); // las sueltas: afuera, manchas; adentro, islas
            float suelta = fmaxf(g - BORDE_PICO, 0.0f) * suave((t - 0.25f) / 0.2f) - fmaxf(-g - BORDE_PICO, 0.0f) * suave((0.7f - t) / 0.2f);
            float f = 1.0f - t + BORDE_RUIDO * medio * n + BORDE_SUELTA * medio * suelta;
            float negro = suave((f - 0.5f) / BORDE_NEGRO + 0.5f), seco = suave((f - 0.5f + BORDE_SECO_AFUERA) / BORDE_SECO + 0.5f);
            v = QUEMADA_SECO * seco + (1.0f - QUEMADA_SECO) * negro;
        }
        if (v > best) best = v, bi = i;
    }
    if (sitio) *sitio = bi;
    return best;
}

// Seco (ni en el agua ni en su orilla) y adentro de lo quemado, al menos min (world_quemada).
static bool dentro(const World *w, float x, float z, float min) {
    return world_quemada(w, x, z, NULL) >= min && world_water(w, x, z, 0.0f, NULL) < world_height(w, x, z) - 0.5f;
}

// Un punto de la mancha entre los radios r0 y r1 (fracciones de su radio), en seco y lejos de las grietas. false si no
// hay (tras unas vueltas).
static bool punto(const World *w, Rng *rng, const Quemada *q, float r0, float r1, float *x, float *z) {
    for (int k = 0; k < 24; k++) {
        float a = rng_float(rng) * 2.0f * PI_F, rr = fmaxf(QUEMADA_FUERTE + 6.0f, q->r * (r0 + (r1 - r0) * sqrtf(rng_float(rng))));
        float px = q->x + cosf(a) * rr, pz = q->z + sinf(a) * rr;
        if (quemada_grieta(q, px, pz) < FUERA_GRIETA || !dentro(w, px, pz, DENTRO_COSA)) continue;
        *x = px, *z = pz;
        return true;
    }
    return false;
}

// Una cosa en (x, z), si cabe y no cae en una grieta, en el agua ni en la fortaleza.
static QuemadaCosa *cosa(const World *w, Rng *rng, Quemada *q, QuemadaCosaKind kind, float x, float z) {
    if (q->cosas >= QUEMADA_COSAS) return NULL;
    float dx = x - q->x, dz = z - q->z;
    if (dx * dx + dz * dz < QUEMADA_FUERTE * QUEMADA_FUERTE || quemada_grieta(q, x, z) < FUERA_GRIETA || !dentro(w, x, z, DENTRO_COSA)) return NULL;
    QuemadaCosa *c = &q->cosa[q->cosas++];
    c->x = x, c->z = z, c->kind = (uint8_t)kind, c->pose = 0;
    c->yaw = rng_float(rng) * 2.0f * PI_F, c->rumbo = rng_float(rng) * 2.0f * PI_F;
    c->variante = (uint8_t)(rng_next(rng) >> 24);
    c->quemado = (uint8_t)(rng_next(rng) >> 24);
    switch (kind) {
    case QCOSA_CUERPO: { // un soldado caido: su malla y su postura, de un solo azar
        uint32_t az = rng_next(rng);
        c->variante = (uint8_t)(az % QUEMADA_SOLDADOS);
        // Las tendidas de las referencias, tres veces mas que las de antes (v0.27.1): la mayoria, como en ellas.
        static const uint8_t REPARTO[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10, 11, 11, 11, 12, 12, 12, 13, 13, 13 };
        c->pose = REPARTO[(az / QUEMADA_SOLDADOS) % (sizeof(REPARTO) / sizeof(REPARTO[0]))];
        c->inclina = 0.0f;
        break;
    }
    case QCOSA_LANZA: c->inclina = 0.08f + 0.95f * rng_float(rng); break; // de casi derecha a unos 60 grados
    case QCOSA_ESTANDARTE: c->inclina = 0.05f + 0.4f * rng_float(rng); break;
    case QCOSA_ESPADA: c->inclina = rng_float(rng) < 0.4f ? 0.1f + 0.35f * rng_float(rng) : 0.5f * PI_F; break; // clavada o tirada
    case QCOSA_ESCUDO: c->inclina = rng_float(rng) < 0.25f ? 0.35f + 0.3f * rng_float(rng) : 0.5f * PI_F - 0.05f * rng_float(rng); break;
    case QCOSA_CARRETA: c->inclina = rng_float(rng) < 0.5f ? 0.15f + 0.25f * rng_float(rng) : 0.5f * PI_F; break; // rota o volcada
    case QCOSA_ARBOL: c->inclina = 0.12f * rng_float(rng), c->quemado = (uint8_t)(200 + (c->quemado % 56)); break;
    case QCOSA_TRONCO: c->inclina = 0.5f * PI_F, c->quemado = (uint8_t)(190 + (c->quemado % 66)); break; // echado
    default: c->inclina = 0.0f; break; // los caidos, tendidos
    }
    return c;
}

const QuemadaForma *quemada_ruina_forma(int kind) {
    _Static_assert(sizeof(QUEMADA_RUINA_FORMAS) / sizeof(QUEMADA_RUINA_FORMAS[0]) == QRUINA_KINDS, "una forma por ruina");
    return &QUEMADA_RUINA_FORMAS[kind >= 0 && kind < QRUINA_KINDS ? kind : 0];
}

const QuemadaForma *quemada_arbol_forma(int modelo) {
    _Static_assert(sizeof(QUEMADA_ARBOL_FORMAS) / sizeof(QUEMADA_ARBOL_FORMAS[0]) == QUEMADA_ARBOLES, "una forma por arbol");
    return &QUEMADA_ARBOL_FORMAS[modelo >= 0 ? modelo % QUEMADA_ARBOLES : 0];
}

const char *quemada_soldado_id(int modelo) {
    static const char *const ID[QUEMADA_SOLDADOS] = { "personaje.gente.p48", "personaje.gente.p49", "personaje.gente.p50", "personaje.gente.p51",
                                                       "personaje.gente.p55" };
    return ID[modelo >= 0 && modelo < QUEMADA_SOLDADOS ? modelo : 0];
}

const QuemadaPostura *quemada_postura(int postura) {
    // El morir termina tendido (3,9 s); sus cuadros cercanos son el cuerpo cayendo y asentandose. Abatido y derribado
    // quedan de rodillas o derrumbados. Desde la v0.27.1, las tendidas de las referencias del usuario (arte/fuentes/restos;
    // tools/modelos/posturas.py): clips quietos, ya apoyados en el suelo y con el medio del cuerpo en su origen. El giro y
    // el tinte los pone cada cosa.
    static const QuemadaPostura P[QUEMADA_POSTURAS] = {
        { "morir", 4.50f, 0.03f }, { "morir", 3.92f, 0.03f }, { "morir", 3.78f, 0.04f }, { "morir", 3.66f, 0.05f },
        { "morir", 3.52f, 0.05f }, { "morir", 3.32f, 0.04f }, { "abatido", 0.45f, 0.02f }, { "derribado", 0.45f, 0.02f },
        { "yacer_boca_arriba", 0.25f, 0.0f }, { "yacer_rodilla", 0.25f, 0.0f }, { "yacer_brazo", 0.25f, 0.0f },
        { "yacer_boca_abajo", 0.25f, 0.0f }, { "yacer_estirado", 0.25f, 0.0f }, { "yacer_costado", 0.25f, 0.0f },
    };
    return &P[postura >= 0 && postura < QUEMADA_POSTURAS ? postura : 0];
}

// ¿Cabe la ruina kind en (x, z)? Afuera del recinto del medio; lejos de las grietas, de donde empiezan a rondar los brutos
// y de las otras ruinas; en lo quemado del todo y en seco (su medio y alrededor, en lo que ocupa); y en llano.
static bool ruina_cabe(const World *w, const Quemada *q, int kind, float x, float z) {
    float r = quemada_ruina_forma(kind)->radio, dx = x - q->x, dz = z - q->z;
    if (dx * dx + dz * dz < (QUEMADA_LIBRE + r) * (QUEMADA_LIBRE + r) || quemada_grieta(q, x, z) < r + RUINA_GRIETA) return false;
    for (int b = 0; b < q->brutos; b++)
        if (hypotf(q->bruto_x[b] - x, q->bruto_z[b] - z) < r + RUINA_BRUTO) return false;
    for (int i = 0; i < q->ruinas; i++)
        if (hypotf(q->ruina[i].x - x, q->ruina[i].z - z) < r + quemada_ruina_forma(q->ruina[i].kind)->radio + RUINA_SEPARA) return false;
    if (quemada_sendero(q->sendero, q->senderos, x, z) < r + SENDERO_RUINA) return false; // ni sobre un sendero
    float lo = 1e9f, hi = -1e9f;
    for (int k = 0; k <= 8; k++) {
        float a = (float)k * 0.25f * PI_F, d = k ? 0.8f * r : 0.0f, px = x + cosf(a) * d, pz = z + sinf(a) * d, h = world_height(w, px, pz);
        if (!dentro(w, px, pz, k ? DENTRO_COSA : DENTRO_GRIETA)) return false;
        lo = fminf(lo, h), hi = fmaxf(hi, h);
    }
    return hi - lo <= (kind >= QRUINA_CAMPO_LANZAS ? 0.5f : 1.0f) * QUEMADA_LADERA;
}

static bool poner(const World *w, Quemada *q, int kind, float x, float z, float yaw) {
    if (q->ruinas >= QUEMADA_RUINAS || !ruina_cabe(w, q, kind, x, z)) return false;
    q->ruina[q->ruinas++] = (QuemadaRuina){ x, z, yaw, (uint8_t)kind };
    return true;
}

// La ruina kind en algun lugar cerca de (x, z) (hasta abre m), girada a yaw (o al azar, si yaw < -9); tras unas vueltas,
// nada.
static bool poner_cerca(const World *w, Rng *rng, Quemada *q, int kind, float x, float z, float abre, float yaw) {
    for (int k = 0; k < 24; k++) {
        float a = rng_float(rng) * 2.0f * PI_F, d = k ? abre * sqrtf(rng_float(rng)) : 0.0f, y = yaw < -9.0f ? rng_float(rng) * 2.0f * PI_F : yaw;
        if (poner(w, q, kind, x + cosf(a) * d, z + sinf(a) * d, y)) return true;
    }
    return false;
}

// Un trecho de sendero de (x0, z0) a (x1, z1), que se aparta de la recta hasta serpentea m (sus puntas, en su lugar); si el
// sendero ya tiene puntos, sigue desde el ultimo (el camino: hasta la puerta, derecho por ella y hasta pasado el borde).
static void sendero(Rng *rng, QuemadaSendero *s, float x0, float z0, float x1, float z1, float ancho, float serpentea) {
    float dx = x1 - x0, dz = z1 - z0, largo = hypotf(dx, dz);
    int n = (int)ceilf(largo / SENDERO_TRAMO);
    if (n < 1) n = 1;
    if (s->puntos + n + 1 > QUEMADA_SENDERO_PUNTOS) n = QUEMADA_SENDERO_PUNTOS - 1 - s->puntos;
    if (n < 1 || largo < 1.0f) return;
    float nx = -dz / largo, nz = dx / largo, aparte = 0.0f;
    if (s->puntos == 0) s->x[0] = x0, s->z[0] = z0, s->puntos = 1, s->ancho = ancho;
    for (int k = 1; k <= n; k++) {
        float f = (float)k / (float)n;
        aparte = 0.6f * aparte + serpentea * (rng_float(rng) * 2.0f - 1.0f);
        float o = k == n ? 0.0f : aparte * sinf(f * PI_F); // en las puntas, en su lugar
        s->x[s->puntos] = x0 + dx * f + nx * o, s->z[s->puntos] = z0 + dz * f + nz * o, s->puntos++;
    }
}

// El frente que arde (como en las vistas del usuario): focos en el filo de lo negro, en lo quemado del todo pero con lo sano
// a unos pasos, hacia afuera; con su propio azar.
static void frente(const World *w, Quemada *q) {
    Rng rng;
    rng_seed(&rng, mezcla(w->seed ^ ((uint32_t)q->sitio * 0x5BD1E995u) ^ 0xF0C0F0C0u));
    for (int k = 0, puestos = 0; k < 400 && puestos < QUEMADA_FRENTE && q->focos < QUEMADA_FOCOS; k++) {
        float a = rng_float(&rng) * 2.0f * PI_F, rr = q->r * (0.55f + 0.75f * rng_float(&rng)), x = q->x + cosf(a) * rr, z = q->z + sinf(a) * rr;
        if (!dentro(w, x, z, DENTRO_GRIETA)) continue;
        bool filo = false; // hacia afuera (de frente o de costado), lo sano
        for (int l = -1; l <= 1 && !filo; l++)
            filo = world_quemada(w, x + cosf(a + 0.8f * (float)l) * FRENTE_PASOS, z + sinf(a + 0.8f * (float)l) * FRENTE_PASOS, NULL) <= QUEMADA_SECO;
        if (!filo) continue;
        bool cerca = false; // que no se amontonen
        for (int i = 0; i < q->focos && !cerca; i++) cerca = (q->foco[i].x - x) * (q->foco[i].x - x) + (q->foco[i].z - z) * (q->foco[i].z - z) < 16.0f * 16.0f;
        if (!cerca) q->foco[q->focos++] = (QuemadaFoco){ x, z, 1.0f + 1.6f * rng_float(&rng) }, puestos++;
    }
}

// ¿El sendero s no pisa ninguna ruina de la mancha (salvo la puerta, por la que pasa el camino)?
static bool sendero_libre(const Quemada *q, const QuemadaSendero *s) {
    for (int i = 0; i < q->ruinas; i++)
        if (q->ruina[i].kind != QRUINA_PORTAL && quemada_sendero(s, 1, q->ruina[i].x, q->ruina[i].z) < quemada_ruina_forma(q->ruina[i].kind)->radio + SENDERO_RUINA)
            return false;
    return true;
}

float quemada_sendero(const QuemadaSendero *s, int n, float x, float z) {
    float best = 1e9f;
    for (int i = 0; i < n; i++)
        for (int k = 0; k + 1 < s[i].puntos; k++) {
            float ax = s[i].x[k], az = s[i].z[k], bx = s[i].x[k + 1] - ax, bz = s[i].z[k + 1] - az, l2 = bx * bx + bz * bz;
            float t = l2 > 0.0f ? ((x - ax) * bx + (z - az) * bz) / l2 : 0.0f;
            t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
            best = fminf(best, hypotf(x - ax - bx * t, z - az - bz * t) - 0.5f * s[i].ancho);
        }
    return best;
}

float quemada_pedregal(const World *w, float quema, float x, float z) {
    if (quema <= QUEMADA_SECO) return 0.0f;
    float n = fbm2d(x * PEDREGAL_FREC, z * PEDREGAL_FREC, w->seed ^ 0x9EDA6A1u, 3);
    return suave((n - PEDREGAL_DESDE) / 0.12f) * suave((quema - QUEMADA_SECO) / 0.3f);
}

// Las ruinas de la mancha (QuemadaRuina), con su propio azar (lo demas de la mancha sale igual que sin ellas): lo que
// queda de la muralla de afuera en un arco, el torreon del otro lado, el pueblo quemado, una torre de vigia y los campos.
// Lo tirado que quedo debajo de una ruina se saca.
static void ruinas(const World *w, Quemada *q) {
    Rng rng;
    rng_seed(&rng, mezcla(w->seed ^ ((uint32_t)q->sitio * 0x68E31DA5u) ^ 0x2B1A5E77u));
    float a0 = rng_float(&rng) * 2.0f * PI_F;
    // La muralla de afuera: la puerta en el medio del arco, de cara afuera (se pasa a lo largo de su Z, hacia el medio de la
    // mancha), los tramos a los lados (su X, a lo largo del arco), con lo que se cayo entre ellos, y una torre en cada punta.
    float ra = fmaxf(QUEMADA_LIBRE + 30.0f, 0.42f * q->r), at = a0;
    for (int k = 0; k < 12 && !poner(w, q, QRUINA_PORTAL, q->x + cosf(at) * ra, q->z + sinf(at) * ra, -(at + 0.5f * PI_F)); k++)
        at = a0 + (float)((k + 2) / 2) * (k % 2 ? 0.2f : -0.2f);
    // El camino que la cruza: de la fortaleza, por el medio de la puerta (derecho en ella), hasta pasado su borde.
    {
        float cx = cosf(at), cz = sinf(at), lejos = QUEMADA_ALCANCE(q->r) + 8.0f, ry = quemada_ruina_forma(QRUINA_PORTAL)->radio;
        QuemadaSendero *s = &q->sendero[q->senderos++];
        sendero(&rng, s, q->x + cx * QUEMADA_FUERTE, q->z + cz * QUEMADA_FUERTE, q->x + cx * (ra - ry), q->z + cz * (ra - ry), QUEMADA_CAMINO_ANCHO, SENDERO_SERPENTEA);
        sendero(&rng, s, q->x + cx * (ra - ry), q->z + cz * (ra - ry), q->x + cx * (ra + ry), q->z + cz * (ra + ry), QUEMADA_CAMINO_ANCHO, 0.0f);
        sendero(&rng, s, q->x + cx * (ra + ry), q->z + cz * (ra + ry), q->x + cx * lejos, q->z + cz * lejos, QUEMADA_CAMINO_ANCHO, SENDERO_SERPENTEA);
    }
    static const QuemadaRuinaKind MUROS[3] = { QRUINA_MURO_BRECHA, QRUINA_MURO_ADARVE, QRUINA_MURO_ESCALERA };
    // El torreon, del otro lado del medio; el pueblo quemado (el cuartel y las casas, sobre una calle), a un costado; la torre
    // de vigia, lejos, en otro. Antes que los demas tramos de la muralla de afuera, para que sus senderos no los pisen.
    float rt = fmaxf(QUEMADA_LIBRE + 16.0f, (0.3f + 0.15f * rng_float(&rng)) * q->r), atr = a0 + PI_F + 0.5f * (rng_float(&rng) - 0.5f);
    if (poner_cerca(w, &rng, q, QRUINA_TORREON, q->x + cosf(atr) * rt, q->z + sinf(atr) * rt, 20.0f, -9.5f)) { // su sendero, hasta su pie
        const QuemadaRuina *t = &q->ruina[q->ruinas - 1];
        float dx = t->x - q->x, dz = t->z - q->z, d = hypotf(dx, dz), hasta = d - quemada_ruina_forma(QRUINA_TORREON)->radio - SENDERO_RUINA - 2.0f;
        if (hasta > QUEMADA_FUERTE + 4.0f) {
            QuemadaSendero *s = &q->sendero[q->senderos++];
            sendero(&rng, s, q->x + dx / d * QUEMADA_FUERTE, q->z + dz / d * QUEMADA_FUERTE, q->x + dx / d * hasta, q->z + dz / d * hasta, QUEMADA_SENDERO_ANCHO,
                    SENDERO_SERPENTEA);
            if (!sendero_libre(q, s)) memset(s, 0, sizeof(*s)), q->senderos--; // si pisa una ruina, no hay
        }
    }
    float rp = fmaxf(QUEMADA_LIBRE + 22.0f, (0.45f + 0.2f * rng_float(&rng)) * q->r), ap = a0 + 0.5f * PI_F * (rng_float(&rng) < 0.5f ? 1.0f : -1.0f);
    float px = q->x + cosf(ap) * rp, pz = q->z + sinf(ap) * rp, calle = rng_float(&rng) * PI_F;
    if (q->senderos < QUEMADA_SENDEROS) { // el sendero del pueblo, hasta su medio (sus casas, a los lados)
        QuemadaSendero *s = &q->sendero[q->senderos++];
        sendero(&rng, s, q->x + cosf(ap) * QUEMADA_FUERTE, q->z + sinf(ap) * QUEMADA_FUERTE, px, pz, QUEMADA_SENDERO_ANCHO, SENDERO_SERPENTEA);
        if (!sendero_libre(q, s)) memset(s, 0, sizeof(*s)), q->senderos--;
    }
    static const QuemadaRuinaKind PUEBLO[] = { QRUINA_CUARTEL, QRUINA_CASA, QRUINA_CASA_2, QRUINA_CASA, QRUINA_CASA_2 };
    for (int k = 0, n = 6 + rng_range(&rng, 4); k < n; k++)
        poner_cerca(w, &rng, q, PUEBLO[k % 5], px, pz, PUEBLO_ANCHO, calle + 0.5f * PI_F * (float)rng_range(&rng, 4));
    // Lo que queda de la muralla de afuera, en un arco: los tramos a los lados (su X, a lo largo del arco), con lo que se
    // cayo entre ellos, y una torre en cada punta. Despues de los senderos, que no los pisen.
    for (int lado = -1; lado <= 1; lado += 2) {
        float a = at + (float)lado * (quemada_ruina_forma(QRUINA_PORTAL)->radio + ARCO_PASO) / ra;
        int tramos = 3 + rng_range(&rng, 3);
        for (int k = 0; k < tramos; k++) {
            int kind = MUROS[rng_range(&rng, 3)];
            float r = quemada_ruina_forma(kind)->radio;
            a += (float)lado * r / ra;
            if (rng_float(&rng) < 0.8f) poner(w, q, kind, q->x + cosf(a) * ra, q->z + sinf(a) * ra, -(a + 0.5f * PI_F)); // o se cayo
            a += (float)lado * (r + ARCO_PASO * (1.0f + rng_float(&rng))) / ra;
        }
        int torre = lado < 0 ? QRUINA_TORRE_REDONDA : QRUINA_TORRE_ALTA;
        a += (float)lado * quemada_ruina_forma(torre)->radio / ra;
        poner_cerca(w, &rng, q, torre, q->x + cosf(a) * ra, q->z + sinf(a) * ra, 6.0f, -9.5f);
    }
    // Aldeas y campamentos derruidos: grupos de casas alrededor de otro medio, por toda la mancha.
    for (int a = 0, n = 4 + rng_range(&rng, 3); a < n; a++) {
        float aa = rng_float(&rng) * 2.0f * PI_F, rr = (0.3f + 0.55f * rng_float(&rng)) * q->r;
        float cx = q->x + cosf(aa) * rr, cz = q->z + sinf(aa) * rr, ccalle = rng_float(&rng) * PI_F;
        for (int k = 0, m = 3 + rng_range(&rng, 2); k < m; k++)
            poner_cerca(w, &rng, q, PUEBLO[k % 5], cx, cz, 19.0f, ccalle + 0.5f * PI_F * (float)rng_range(&rng, 4));
    }
    float av = ap + PI_F + 0.6f * (rng_float(&rng) - 0.5f), rv = (0.7f + 0.2f * rng_float(&rng)) * q->r;
    poner_cerca(w, &rng, q, QRUINA_TORRE_VIGIA, q->x + cosf(av) * rv, q->z + sinf(av) * rv, 25.0f, -9.5f);
    // Torres y tramos de muralla sueltos, por los costados de la mancha.
    static const QuemadaRuinaKind TORRES[3] = { QRUINA_TORRE_VIGIA, QRUINA_TORRE_ALTA, QRUINA_TORRE_REDONDA };
    for (int k = 0; k < 5; k++) {
        float a = rng_float(&rng) * 2.0f * PI_F, rr = (0.42f + 0.48f * rng_float(&rng)) * q->r;
        poner_cerca(w, &rng, q, TORRES[k % 3], q->x + cosf(a) * rr, q->z + sinf(a) * rr, 28.0f, -9.5f);
    }
    for (int k = 0; k < 10; k++) {
        float a = rng_float(&rng) * 2.0f * PI_F, rr = (0.35f + 0.55f * rng_float(&rng)) * q->r;
        poner_cerca(w, &rng, q, MUROS[k % 3], q->x + cosf(a) * rr, q->z + sinf(a) * rr, 24.0f, rng_float(&rng) * 2.0f * PI_F);
    }
    // Los campos: de cada clase, dos o tres, sueltos por la mancha.
    for (int c = QRUINA_CAMPO_LANZAS; c <= QRUINA_CAMPO_HUESOS; c++)
        for (int k = 0, n = 2 + rng_range(&rng, 2); k < n; k++) {
            float a = rng_float(&rng) * 2.0f * PI_F, rr = (0.2f + 0.7f * sqrtf(rng_float(&rng))) * q->r;
            poner_cerca(w, &rng, q, c, q->x + cosf(a) * rr, q->z + sinf(a) * rr, 30.0f, -9.5f);
        }
    // Si aun quedan pocas, mas casas y tramos sueltos por toda la mancha, hasta llenarla.
    for (int k = 0; k < 32 && q->ruinas < QUEMADA_RUINAS - 12; k++) {
        static const QuemadaRuinaKind SUELTAS[6] = { QRUINA_CASA, QRUINA_CASA_2, QRUINA_MURO_BRECHA, QRUINA_CASA, QRUINA_MURO_ADARVE, QRUINA_TORRE_VIGIA };
        float a = rng_float(&rng) * 2.0f * PI_F, rr = (0.28f + 0.62f * sqrtf(rng_float(&rng))) * q->r;
        poner_cerca(w, &rng, q, SUELTAS[k % 6], q->x + cosf(a) * rr, q->z + sinf(a) * rr, 28.0f, -9.5f);
    }
    // Lo tirado (y los arboles) que quedo debajo de una ruina, afuera.
    int n = 0;
    for (int i = 0; i < q->cosas; i++) {
        bool debajo = false;
        for (int k = 0; k < q->ruinas && !debajo; k++)
            debajo = hypotf(q->cosa[i].x - q->ruina[k].x, q->cosa[i].z - q->ruina[k].z) < quemada_ruina_forma(q->ruina[k].kind)->radio + 0.5f;
        if (!debajo) q->cosa[n++] = q->cosa[i];
    }
    q->cosas = n;
}

bool quemada_armar(const World *w, int sitio, Quemada *out) {
    if (!w || !out || sitio < 0 || sitio >= w->site_count || w->sites[sitio].kind != SITE_QUEMADA) return false;
    const WorldSite *st = &w->sites[sitio];
    memset(out, 0, sizeof(*out));
    out->sitio = sitio, out->x = st->x, out->z = st->z, out->r = quemada_radio(w, sitio), out->region = st->region;
    Rng rng;
    rng_seed(&rng, mezcla(w->seed ^ ((uint32_t)sitio * 0x2C1B3C6Du) ^ 0x0F1A9E5u));
    // Las grietas: en abanico desde la fortaleza, serpenteando y cerrandose hacia la punta; se cortan en el agua.
    float a0 = rng_float(&rng) * 2.0f * PI_F;
    for (int g = 0; g < QUEMADA_GRIETAS; g++) {
        float rumbo = a0 + ((float)g + 0.7f * (rng_float(&rng) - 0.5f)) * (2.0f * PI_F / (float)QUEMADA_GRIETAS), a = rumbo;
        float largo = out->r * (0.55f + 0.35f * rng_float(&rng)), paso = (largo - QUEMADA_FUERTE) / (float)QUEMADA_TRAMOS;
        float px = out->x + cosf(a) * (QUEMADA_FUERTE - 4.0f), pz = out->z + sinf(a) * (QUEMADA_FUERTE - 4.0f), ancho = 1.7f + 1.2f * rng_float(&rng);
        for (int k = 0; k < QUEMADA_TRAMOS; k++) {
            a += GRIETA_SERPENTEA * (rng_float(&rng) - 0.5f) + GRIETA_VUELVE * (rumbo - a);
            float nx = px + cosf(a) * paso, nz = pz + sinf(a) * paso;
            if (!dentro(w, nx, nz, DENTRO_GRIETA) || !dentro(w, 0.5f * (px + nx), 0.5f * (pz + nz), DENTRO_GRIETA)) break; // ni por una isla sana
            QuemadaTramo *t = &out->tramo[out->tramos++];
            t->x0 = px, t->z0 = pz, t->x1 = nx, t->z1 = nz;
            t->ancho = ancho * (1.0f - 0.7f * (float)k / (float)QUEMADA_TRAMOS);
            px = nx, pz = nz;
        }
    }
    // Las refriegas: donde cayeron juntos los caidos, con sus lanzas, sus escudos y sus espadas.
    int refriegas = 20 + rng_range(&rng, 7);
    for (int c = 0; c < refriegas && out->cosas < QUEMADA_COSAS - RESERVA; c++) {
        float cx, cz;
        if (!punto(w, &rng, out, 0.15f, 0.9f, &cx, &cz)) continue;
        for (int k = 0, n = 9 + rng_range(&rng, 7); k < n && out->cosas < QUEMADA_COSAS - RESERVA; k++) {
            float u = rng_float(&rng), a = rng_float(&rng) * 2.0f * PI_F, rr = REFRIEGA_ANCHO * sqrtf(rng_float(&rng));
            QuemadaCosaKind kind = u < 0.12f ? QCOSA_CAIDO_ESPALDAS
                                 : u < 0.24f ? QCOSA_CAIDO_BOCA_ABAJO
                                 : u < 0.58f ? QCOSA_CUERPO
                                 : u < 0.76f ? QCOSA_LANZA
                                 : u < 0.90f ? QCOSA_ESCUDO
                                             : QCOSA_ESPADA;
            cosa(w, &rng, out, kind, cx + cosf(a) * rr, cz + sinf(a) * rr);
        }
    }
    // Lo suelto: carretas rotas, estandartes, lanzas clavadas por todos lados, troncos secos y mas caidos.
    static const struct { QuemadaCosaKind kind; int min, extra; float r0, r1; } SUELTO[] = {
        { QCOSA_CARRETA, 5, 3, 0.2f, 0.8f }, { QCOSA_ESTANDARTE, 8, 4, 0.15f, 0.85f },
        { QCOSA_LANZA, 40, 16, 0.1f, 0.95f }, { QCOSA_TRONCO, 24, 16, 0.15f, 1.2f },
        { QCOSA_CUERPO, 22, 14, 0.1f, 1.0f }, { QCOSA_ESCUDO, 16, 10, 0.1f, 1.0f },
        { QCOSA_ESPADA, 12, 8, 0.1f, 0.95f },
    };
    for (size_t s = 0; s < sizeof(SUELTO) / sizeof(SUELTO[0]); s++)
        for (int k = 0, n = SUELTO[s].min + rng_range(&rng, SUELTO[s].extra + 1); k < n; k++) {
            float x, z;
            if (punto(w, &rng, out, SUELTO[s].r0, SUELTO[s].r1, &x, &z)) cosa(w, &rng, out, SUELTO[s].kind, x, z);
        }
    // Los arboles retorcidos del usuario: en lo quemado no crece otra cosa (los del terreno, ahi no: quemada_arbol_terreno).
    // Tantos como lo boscosa que es su region (los de una mancha de 200 m de radio), en toda ella, tambien en sus manchones.
    static const float ARBOLES_REGION[REGION_COUNT] = { 38.0f, 100.0f, 58.0f, 76.0f, 26.0f };
    int arboles = (int)(ARBOLES_REGION[out->region] * (out->r / 200.0f) * (out->r / 200.0f)) + rng_range(&rng, 7);
    for (int k = 0, puestos = 0; k < 5 * arboles && puestos < arboles && puestos < QUEMADA_TRONCOS; k++) {
        float x, z;
        if (!punto(w, &rng, out, 0.15f, 1.0f + QUEMADA_TORCIDO, &x, &z)) continue;
        bool junto = false;
        for (int i = 0; i < out->cosas && !junto; i++)
            junto = out->cosa[i].kind == QCOSA_ARBOL && (out->cosa[i].x - x) * (out->cosa[i].x - x) + (out->cosa[i].z - z) * (out->cosa[i].z - z) < QUEMADA_ARBOL_SEPARA * QUEMADA_ARBOL_SEPARA;
        if (!junto && cosa(w, &rng, out, QCOSA_ARBOL, x, z)) puestos++;
    }
    // Los focos: la fortaleza arde (en su recinto), las carretas y, lo demas, a lo largo de las grietas.
    for (int k = 0; k < 6; k++) {
        float a = rng_float(&rng) * 2.0f * PI_F, rr = 5.0f + 10.0f * rng_float(&rng), x = out->x + cosf(a) * rr, z = out->z + sinf(a) * rr;
        if (!dentro(w, x, z, DENTRO_GRIETA)) continue;
        out->foco[out->focos++] = (QuemadaFoco){ x, z, 2.5f + 2.0f * rng_float(&rng) };
    }
    for (int i = 0; i < out->cosas && out->focos < QUEMADA_FOCOS - QUEMADA_FRENTE - 8; i++) // las carretas en lo quemado del todo (no en el filo de un manchon)
        if (out->cosa[i].kind == QCOSA_CARRETA && dentro(w, out->cosa[i].x, out->cosa[i].z, DENTRO_GRIETA))
            out->foco[out->focos++] = (QuemadaFoco){ out->cosa[i].x, out->cosa[i].z, 1.6f + 0.8f * rng_float(&rng) };
    for (int k = 0; k < 40 && out->tramos > 0 && out->focos < QUEMADA_FOCOS - QUEMADA_FRENTE; k++) {
        const QuemadaTramo *t = &out->tramo[rng_range(&rng, out->tramos)];
        float f = rng_float(&rng), x = t->x0 + (t->x1 - t->x0) * f, z = t->z0 + (t->z1 - t->z0) * f;
        bool cerca = !dentro(w, x, z, DENTRO_GRIETA); // en lo quemado del todo (no en una isla), y que no se amontonen
        for (int i = 0; i < out->focos && !cerca; i++) cerca = (out->foco[i].x - x) * (out->foco[i].x - x) + (out->foco[i].z - z) * (out->foco[i].z - z) < 18.0f * 18.0f;
        if (!cerca) out->foco[out->focos++] = (QuemadaFoco){ x, z, 0.8f + 1.4f * rng_float(&rng) };
    }
    frente(w, out);
    // Los brutos: repartidos alrededor de la fortaleza, cada uno con su modelo (sin repetir en la mancha).
    out->brutos = 2 + rng_range(&rng, QUEMADA_BRUTOS - 1);
    unsigned usados = 0;
    for (int b = 0; b < out->brutos; b++) {
        float x = out->x, z = out->z;
        for (int k = 0; k < 24; k++) {
            float a = a0 + ((float)b + 0.5f + 0.6f * (rng_float(&rng) - 0.5f)) * (2.0f * PI_F / (float)out->brutos), rr = out->r * (0.3f + 0.4f * rng_float(&rng));
            float px = out->x + cosf(a) * rr, pz = out->z + sinf(a) * rr;
            if (quemada_grieta(out, px, pz) < 3.0f || !dentro(w, px, pz, DENTRO_GRIETA)) continue;
            x = px, z = pz;
            break;
        }
        int m = rng_range(&rng, QUEMADA_BRUTO_MODELOS);
        while (usados >> m & 1u) m = (m + 1) % QUEMADA_BRUTO_MODELOS;
        usados |= 1u << m;
        out->bruto_x[b] = x, out->bruto_z[b] = z, out->bruto_modelo[b] = (uint8_t)m;
    }
    ruinas(w, out);
    return true;
}

float quemada_grieta(const Quemada *q, float x, float z) {
    float best = 1e9f;
    for (int i = 0; i < q->tramos; i++) {
        const QuemadaTramo *t = &q->tramo[i];
        float ux = t->x1 - t->x0, uz = t->z1 - t->z0, l2 = ux * ux + uz * uz, f = l2 > 1e-6f ? ((x - t->x0) * ux + (z - t->z0) * uz) / l2 : 0.0f;
        f = f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
        float dx = x - (t->x0 + ux * f), dz = z - (t->z0 + uz * f);
        best = fminf(best, sqrtf(dx * dx + dz * dz) - 0.5f * t->ancho);
    }
    return best;
}

float quemada_calor(const Quemada *q, float x, float z) {
    float c = 1.0f - suave(quemada_grieta(q, x, z) / CALOR_BORDE);
    for (int i = 0; i < q->focos && c < 1.0f; i++) {
        const QuemadaFoco *f = &q->foco[i];
        float dx = x - f->x, dz = z - f->z, d = sqrtf(dx * dx + dz * dz) - (0.5f + 0.25f * f->alto);
        c = fmaxf(c, 1.0f - suave(d / CALOR_BORDE));
    }
    return c;
}

void quemada_choques(const Quemada *q, QuemadaChoques *out) {
    memset(out, 0, sizeof(*out));
    out->x = q->x, out->z = q->z, out->alcance = QUEMADA_ALCANCE(q->r);
    out->ruinas = q->ruinas;
    memcpy(out->ruina, q->ruina, sizeof(QuemadaRuina) * (size_t)q->ruinas);
    for (int i = 0; i < q->cosas && out->troncos < QUEMADA_TRONCOS; i++)
        if (q->cosa[i].kind == QCOSA_ARBOL)
            out->tronco[out->troncos++] = (QuemadaTronco){ q->cosa[i].x, q->cosa[i].z, q->cosa[i].yaw, (uint8_t)(q->cosa[i].variante % QUEMADA_ARBOLES) };
    out->senderos = q->senderos;
    memcpy(out->sendero, q->sendero, sizeof(QuemadaSendero) * (size_t)q->senderos);
}

QuemadaArbolTerreno quemada_arbol_terreno(float quema, float azar) {
    if (quema >= QUEMADA_SIN_ARBOLES) return QARBOL_NINGUNO;
    if (quema > QUEMADA_SECO) return QARBOL_CARBON;
    return quema > 0.05f + 0.25f * azar ? QARBOL_SECO : QARBOL_VIVO;
}

int quemada_obstaculos(const QuemadaChoques *c, float x, float z, float range, SweepShape *out, int max) {
    int n = 0;
    float lejos = c->alcance + range;
    if ((c->x - x) * (c->x - x) + (c->z - z) * (c->z - z) > lejos * lejos) return 0;
    for (int i = 0; i < c->ruinas && n < max; i++) {
        const QuemadaRuina *r = &c->ruina[i];
        const QuemadaForma *f = quemada_ruina_forma(r->kind);
        if (!f->cajas || hypotf(r->x - x, r->z - z) > range + f->radio) continue;
        float ux = cosf(r->yaw), uz = -sinf(r->yaw); // su X en el mundo
        for (int k = 0; k < f->cajas && n < max; k++) {
            const QuemadaCaja *b = &f->caja[k];
            out[n++] = (SweepShape){ SWEEP_BOX, r->x + ux * b->cx - uz * b->cz, r->z + uz * b->cx + ux * b->cz, ux, uz, b->hx, b->hz, 0.0f };
        }
    }
    for (int i = 0; i < c->troncos && n < max; i++) {
        const QuemadaTronco *t = &c->tronco[i];
        const QuemadaForma *f = quemada_arbol_forma(t->modelo);
        if (hypotf(t->x - x, t->z - z) > range + f->radio) continue;
        float ux = cosf(t->yaw), uz = -sinf(t->yaw), bx = f->caja[0].cx, bz = f->caja[0].cz;
        out[n++] = (SweepShape){ SWEEP_CIRCLE, t->x + ux * bx - uz * bz, t->z + uz * bx + ux * bz, 1.0f, 0.0f, 0.0f, 0.0f, f->caja[0].hx };
    }
    return n;
}

const char *quemada_bruto_id(int modelo) {
    static const char *const ID[QUEMADA_BRUTO_MODELOS] = { "personaje.bruto.hoja",   "personaje.bruto.hiena", "personaje.bruto.hiena_2",
                                                           "personaje.bruto.bronce", "personaje.bruto.puas",  "personaje.bruto.jabali" };
    return ID[modelo >= 0 && modelo < QUEMADA_BRUTO_MODELOS ? modelo : 0];
}

const char *quemada_bruto_arma(int modelo) {
    static const char *const ARMA[QUEMADA_BRUTO_MODELOS] = { "arma.larga.espada_larga", "arma.corta.hacha_mano", "arma.larga.espada_larga",
                                                             "arma.larga.alabarda",     "arma.corta.maza",       "arma.corta.hacha_mano" };
    return ARMA[modelo >= 0 && modelo < QUEMADA_BRUTO_MODELOS ? modelo : 0];
}

void quemada_atar(const World *w, float cx, float cz, float *x, float *z) {
    if (world_quemada(w, *x, *z, NULL) >= QUEMADA_BRUTO_DENTRO) return;
    float adentro = 0.0f, afuera = 1.0f; // lo que va del medio a (x, z): hasta donde sigue adentro, desde donde ya no
    for (int k = 0; k < 12; k++) {
        float f = 0.5f * (adentro + afuera);
        if (world_quemada(w, cx + (*x - cx) * f, cz + (*z - cz) * f, NULL) >= QUEMADA_BRUTO_DENTRO) adentro = f;
        else afuera = f;
    }
    *x = cx + (*x - cx) * adentro, *z = cz + (*z - cz) * adentro;
}

QuemaEfecto quemada_quema(float calor, float hp, float hp_max, float blood, float *dmg) {
    *dmg = 0.0f;
    if (calor <= QUEMADA_CALOR_MIN) return QUEMA_NADA;
    *dmg = QUEMADA_DMG * fminf(calor, 1.0f);
    return hp - *dmg < QUEMADA_DESMAYO * hp_max || blood < QUEMADA_SANGRE_MIN ? QUEMA_DESMAYO : QUEMA_DANO;
}
