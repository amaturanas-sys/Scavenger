#include "gente.h"

#include <string.h>

#include "combat.h"
#include "troop.h"

#define BIT(n) (1u << (unsigned)(n))
#define TODAS (BIT(REGION_COUNT) - 1u)
#define LARGO(a) ((uint32_t)(sizeof(a) / sizeof((a)[0])))

// El mezclador de murmur3 (el de los pelajes, src/sim/coats.c): todos los bits del id cuentan.
static uint32_t mezcla(uint32_t h) {
    h ^= h >> 16, h *= 0x7feb352du, h ^= h >> 15, h *= 0x846ca68bu, h ^= h >> 16;
    return h;
}

// Lo que sale del id para una decision (sal): siempre lo mismo, y distinto para cada decision.
static uint32_t dado(uint32_t id, uint32_t sal) { return mezcla(id * 2654435761u ^ mezcla(sal * 0x9e3779b9u + 0x7f4a7c15u)); }
static float azar(uint32_t id, uint32_t sal) { return (float)(dado(id, sal) >> 8) / 16777216.0f; }
static uint32_t uno_de(uint32_t id, uint32_t sal, uint32_t n) { return n ? dado(id, sal) % n : 0; }

GenteMalla gente_malla(int n) {
    GenteMalla m;
    memset(&m, 0, sizeof m);
    if (n < 1 || n > GENTE_MALLAS) return m;
    if (n >= 18 && n <= 21) {
        m.solo = BIT(GENTE_BANDIDO) | BIT(GENTE_ASESINO);
        m.regiones = TODAS & ~BIT(REGION_DESERT);
    } else if (n >= 22 && n <= 25) {
        m.solo = BIT(GENTE_COMERCIANTE);
    } else if (n >= 26 && n <= 36) {
        m.regiones = BIT(REGION_DESERT);
    } else if (n >= 41 && n <= 44) {
        m.regiones = BIT(REGION_HIGHLAND);
    } else if (n >= 60 && n <= 63) {
        m.leyenda = LEYENDA_LOBO;
    } else if (n >= 64 && n <= 67) {
        m.leyenda = LEYENDA_OSO;
    }
    m.remero = n == GENTE_REMERO;
    // Las mujeres: las de la ficha (#37 a #39) y las que mostraron sus imagenes (trenzas o pelo largo: #02, #03 y #15 a
    // #17; docs/PLAN_BIBLIOTECAS_Y_MONTURA.md, «La ficha»).
    m.mujer = n == 2 || n == 3 || (n >= 15 && n <= 17) || (n >= 37 && n <= 39);
    // Los guerreros: los legendarios y los de casco (#48 a #51 y #55). El usuario puede corregir la lista.
    m.guerrero = m.leyenda != LEYENDA_NO || (n >= 48 && n <= 51) || n == 55;
    return m;
}

// Los tres montones de donde sale un cuerpo: las propias del papel, las de la region y las generales.
enum { DE_PAPEL, DE_REGION, GENERALES, MONTONES };

static int monton(const GenteMalla *m, GenteRol rol, Region region, bool nino) {
    if (m->leyenda != LEYENDA_NO || m->remero) return -1; // los legendarios y el remero, fuera del reparto
    if (m->solo && !(m->solo & BIT(rol))) return -1;
    if (m->regiones && !(m->regiones & BIT(region))) return -1;
    if (nino && (m->guerrero || m->solo)) return -1; // los niños, ni las de guerreros ni las de un papel (las de bandidos)
    if (m->solo) return DE_PAPEL;
    return m->regiones ? DE_REGION : GENERALES;
}

GenteCuerpo gente_cuerpo(uint32_t id, GenteRol rol, Region region, bool mujer, bool nino) {
    GenteCuerpo c = { 0, nino ? GENTE_NINO_ESCALA : 1.0f };
    if ((unsigned)rol >= GENTE_ROL_COUNT || (unsigned)region >= REGION_COUNT) return c;
    int lista[MONTONES][GENTE_MALLAS], cuantas[MONTONES];
    // Primero con su sexo; si no hay, la que haya. Los bandidos del desierto, solo con la ropa del desierto (lo decidio
    // el usuario el 29/11): para ellos manda la region.
    bool del_desierto = rol == GENTE_BANDIDO && region == REGION_DESERT;
    for (int pasada = del_desierto ? 1 : 0; pasada < 2; pasada++) {
        memset(cuantas, 0, sizeof cuantas);
        for (int n = 1; n <= GENTE_MALLAS; n++) {
            GenteMalla m = gente_malla(n);
            if (pasada == 0 && m.mujer != mujer) continue;
            int k = monton(&m, rol, region, nino);
            if (k >= 0) lista[k][cuantas[k]++] = n;
        }
        int k = -1;
        if (cuantas[DE_PAPEL] && (!(cuantas[DE_REGION] + cuantas[GENERALES]) || azar(id, 1) < GENTE_PROPIAS)) k = DE_PAPEL;
        else if (cuantas[DE_REGION]) k = DE_REGION; // donde hay ropa de la region, la gente lleva esa
        else if (cuantas[GENERALES]) k = GENERALES;
        if (k >= 0) {
            c.numero = lista[k][uno_de(id, 2, (uint32_t)cuantas[k])];
            return c;
        }
    }
    return c;
}

// La piel: de la estepa, del desierto, del norte (el bosque y los fiordos) y del altiplano (curtida por el sol y el frio).
static const unsigned PIEL_ESTEPA[] = { 0xe0b48f, 0xcf9f78, 0xbb8862, 0xa5734e };
static const unsigned PIEL_DESIERTO[] = { 0xb47d54, 0x9c6642, 0x825233, 0x643d26 };
static const unsigned PIEL_NORTE[] = { 0xedc8a6, 0xe0b48f, 0xcf9f78 };
static const unsigned PIEL_ALTIPLANO[] = { 0xc69067, 0xae774f, 0x93623f };
// El pelo: negro y castaños; en el norte, tambien rojizos y rubios; en todos lados, alguno canoso.
static const unsigned PELO[] = { 0x1b1612, 0x261c15, 0x3a2a1e, 0x553a26, 0x8a8984 };
static const unsigned PELO_NORTE[] = { 0x261c15, 0x3a2a1e, 0x6b4a2e, 0x9a6a3a, 0xc4a16a, 0x8a8984 };
// Los tintes de la epoca: lana cruda, rubia (rojo), indigo, ocre, gualda (amarillo) y negro.
static const unsigned TINTES[] = { 0xd8cbad, 0x9b3426, 0x2f3f6d, 0xb27b2b, 0xc8a83c, 0x2b2723 };
enum { LANA, RUBIA, INDIGO, OCRE, GUALDA, NEGRO };
// Los tintes de cada papel: todos; los bandidos, apagados (lana cruda, ocre y negro), y el culto, negro y rubia.
static const int TINTES_TODOS[] = { LANA, RUBIA, INDIGO, OCRE, GUALDA, NEGRO };
static const int TINTES_BANDIDO[] = { LANA, OCRE, NEGRO };
static const int TINTES_CULTO[] = { NEGRO, RUBIA };
static const unsigned CUEROS[] = { 0x7a5432, 0x5c3d24, 0x8e6a45, 0x463022 };
static const unsigned METALES[] = { 0x8b8f94, 0xa57d3e, 0x6f7276 }; // hierro, bronce, hierro oscuro
static const unsigned PIELES[] = { 0x7d644b, 0xb9a689, 0x4c3c2f, 0xa08a6c };
static const unsigned TURBANTE_NEGRO = 0x1f1c1a, TURBANTE_ROJO = 0x8e1f16;

static const int *tintes_de(GenteRol rol, uint32_t *n) {
    if (rol == GENTE_BANDIDO || rol == GENTE_ASESINO) return *n = LARGO(TINTES_BANDIDO), TINTES_BANDIDO;
    if (rol == GENTE_CULTO) return *n = LARGO(TINTES_CULTO), TINTES_CULTO;
    return *n = LARGO(TINTES_TODOS), TINTES_TODOS;
}

bool gente_colores(uint32_t id, GenteRol rol, Region region, unsigned out[GENTE_CAPAS]) {
    const unsigned *piel = PIEL_ESTEPA;
    uint32_t npiel = LARGO(PIEL_ESTEPA);
    if (region == REGION_DESERT) piel = PIEL_DESIERTO, npiel = LARGO(PIEL_DESIERTO);
    else if (region == REGION_FOREST || region == REGION_FJORD) piel = PIEL_NORTE, npiel = LARGO(PIEL_NORTE);
    else if (region == REGION_HIGHLAND) piel = PIEL_ALTIPLANO, npiel = LARGO(PIEL_ALTIPLANO);
    bool norte = region == REGION_FOREST || region == REGION_FJORD;
    out[CAPA_PIEL] = piel[uno_de(id, 3, npiel)];
    out[CAPA_PELO] = norte ? PELO_NORTE[uno_de(id, 4, LARGO(PELO_NORTE))] : PELO[uno_de(id, 4, LARGO(PELO))];
    uint32_t nt;
    const int *tintes = tintes_de(rol, &nt);
    uint32_t r1 = uno_de(id, 5, nt), r2 = (r1 + 1u + uno_de(id, 6, nt - 1u)) % nt; // dos ropas, siempre distintas
    out[CAPA_ROPA1] = TINTES[tintes[r1]];
    out[CAPA_ROPA2] = TINTES[tintes[r2]];
    out[CAPA_TOCADO] = TINTES[tintes[uno_de(id, 12, nt)]];
    out[CAPA_CUERO] = CUEROS[uno_de(id, 13, LARGO(CUEROS))];
    out[CAPA_METAL] = METALES[uno_de(id, 14, LARGO(METALES))];
    out[CAPA_PIELES] = PIELES[uno_de(id, 15, LARGO(PIELES))];
    bool turbante = rol == GENTE_BANDIDO && region == REGION_DESERT;
    if (turbante) out[CAPA_TOCADO] = azar(id, 16) < 0.5f ? TURBANTE_NEGRO : TURBANTE_ROJO;
    return turbante || azar(id, 17) >= GENTE_ORIGINAL;
}

GenteLegendario gente_legendario(uint32_t semilla, int cx, int cz, Region region) {
    GenteLegendario g;
    memset(&g, 0, sizeof g);
    uint32_t celda = mezcla(semilla ^ mezcla((uint32_t)cx * 73856093u ^ (uint32_t)cz * 19349663u ^ 0x2545f491u));
    bool lobo = region != REGION_DESERT && (unsigned)region < REGION_COUNT;
    bool oso = region == REGION_FOREST || region == REGION_HIGHLAND || region == REGION_FJORD;
    if (!lobo || azar(celda, 20) >= GENTE_LEYENDA_CHANCE) return g;
    bool de_oso = oso && azar(celda, 21) < 0.5f;
    g.hay = true;
    g.numero = (de_oso ? 64 : 60) + (int)uno_de(celda, 22, 4);
    g.x = ((float)cx + 0.25f + 0.5f * azar(celda, 23)) * GENTE_LEYENDA_CELDA; // en la mitad del medio de la celda
    g.z = ((float)cz + 0.25f + 0.5f * azar(celda, 24)) * GENTE_LEYENDA_CELDA;
    float a = azar(celda, 25);
    g.actitud = a < 0.4f ? ACTITUD_HOSTIL : a < 0.75f ? ACTITUD_NEUTRAL : ACTITUD_AMIGO;
    g.id = dado(celda, 26);
    return g;
}

bool gente_prefiere_morir(uint32_t id) { return azar(id, 30) < GENTE_PREFIERE_MORIR; }

#include "gente_capas.inc"

const unsigned *gente_base(int numero) { return numero >= 1 && numero <= GENTE_MALLAS ? GENTE_BASE[numero - 1] : NULL; }

GenteRol gente_rol_oficio(int role) {
    return role == ROLE_GUARD || role == ROLE_LIEUTENANT || role == ROLE_SOLDIER ? GENTE_GUERRERO : GENTE_TRIBU;
}

GenteRol gente_rol_enemigo(int kind) {
    switch (kind) {
    case ENEMY_BANDIT:
    case ENEMY_ARCHER:
    case ENEMY_RIDER:
    case ENEMY_HORSE_ARCHER: return GENTE_BANDIDO;
    case ENEMY_FANATIC:
    case ENEMY_CAPTOR: return GENTE_CULTO;
    default: return GENTE_SOLDADO; // los de los reinos: soldados, infantes, arqueros, ballesteros y el carro
    }
}
