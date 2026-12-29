#include "mudas.h"

#include <string.h>

#define P(x) (1u << (x))

// Cada prenda que pone piezas de una muda: rango 1 la ropa, 2 la armadura, 3 las grebas (van sobre las botas). aparte: se
// dibuja aparte, sobre la base (la coraza del culto): la pieza que cubre es la de la base, aunque la ropa diga otra.
typedef struct {
    const char *id;
    unsigned piezas;
    unsigned char muda, rango;
    bool aparte;
} PrendaMuda;

static const PrendaMuda PRENDAS[] = {
    { "armadura.casco.escamas_hierro", P(PIEZA_CABEZA), MUDA_HIERRO, 2, false },
    { "armadura.torso.laminar_cuero", P(PIEZA_TORSO), MUDA_CUERO, 2, false },
    { "armadura.torso.fieltro", P(PIEZA_TORSO), MUDA_ACOLCHADO, 2, false },
    { "armadura.torso.escamas_hierro", P(PIEZA_TORSO), MUDA_HIERRO, 2, false },
    { "armadura.torso.culto", P(PIEZA_TORSO), MUDA_BASE, 2, true },
    { "armadura.faldar.laminar_cuero", P(PIEZA_PIERNAS), MUDA_CUERO, 2, false },
    { "armadura.faldar.fieltro", P(PIEZA_PIERNAS), MUDA_ACOLCHADO, 2, false },
    { "armadura.faldar.escamas_hierro", P(PIEZA_PIERNAS), MUDA_HIERRO, 2, false },
    { "armadura.botas.laminar_cuero", P(PIEZA_PIES), MUDA_CUERO, 2, false },
    { "armadura.botas.fieltro", P(PIEZA_PIES), MUDA_ACOLCHADO, 2, false },
    { "armadura.botas.escamas_hierro", P(PIEZA_PIES), MUDA_HIERRO, 2, false },
    { "armadura.grebas.laminar_cuero", P(PIEZA_PIES), MUDA_CUERO, 3, false },
    { "armadura.grebas.escamas_hierro", P(PIEZA_PIES), MUDA_HIERRO, 3, false },
    { "vestimenta.cabeza.gorro_piel", P(PIEZA_CABEZA), MUDA_CUERO, 1, false },
    { "vestimenta.cabeza.gorro_punta", P(PIEZA_CABEZA), MUDA_ACOLCHADO, 1, false },
    { "vestimenta.torso.deel", P(PIEZA_TORSO) | P(PIEZA_PIERNAS), MUDA_ACOLCHADO, 1, false },
    { "vestimenta.torso.deel_invierno", P(PIEZA_TORSO) | P(PIEZA_PIERNAS), MUDA_ACOLCHADO, 1, false },
    { "vestimenta.torso.tunica_campesina", P(PIEZA_TORSO) | P(PIEZA_PIERNAS), MUDA_CUERO, 1, false },
    { "vestimenta.torso.tunica_lana", P(PIEZA_TORSO) | P(PIEZA_PIERNAS), MUDA_CUERO, 1, false },
    { "vestimenta.pies.botas_piel", P(PIEZA_PIES), MUDA_CUERO, 1, false },
    { "vestimenta.pies.botas_fieltro", P(PIEZA_PIES), MUDA_ACOLCHADO, 1, false },
};
#define N_PRENDAS (int)(sizeof(PRENDAS) / sizeof(PRENDAS[0]))

static const char *const MUDA_IDS[MUDA_COUNT] = {
    "personaje.narrativo.protagonista", "personaje.narrativo.protagonista_cuero",
    "personaje.narrativo.protagonista_acolchado", "personaje.narrativo.protagonista_hierro",
};

const char *muda_id(Muda m) { return m >= 0 && m < MUDA_COUNT ? MUDA_IDS[m] : NULL; }

static const PrendaMuda *buscar(const char *id) {
    for (int i = 0; id && id[0] && i < N_PRENDAS; i++)
        if (!strcmp(PRENDAS[i].id, id)) return &PRENDAS[i];
    return NULL;
}

unsigned muda_de_prenda(const char *inv_id, Muda *muda) {
    const PrendaMuda *pm = buscar(inv_id);
    if (!pm || pm->aparte) return 0;
    if (muda) *muda = (Muda)pm->muda;
    return pm->piezas;
}

// Pone la muda en las piezas, si su rango es mayor que el de lo que ya habia.
static void poner(MudasPuestas *mp, unsigned char rango[PIEZA_COUNT], unsigned piezas, Muda muda, unsigned char r) {
    for (int k = 0; k < PIEZA_COUNT; k++)
        if ((piezas & P(k)) && r > rango[k]) mp->muda[k] = (unsigned char)muda, rango[k] = r;
}

MudasPuestas mudas_puestas(const Armor *armor, const Outfit *ropa) {
    MudasPuestas mp;
    unsigned char rango[PIEZA_COUNT] = { 0 };
    memset(&mp, 0, sizeof mp);
    mp.mono = true;
    for (int s = 0; armor && s < SLOT_COUNT; s++) {
        const char *id = armor->slot[s].id;
        if (!id[0]) continue;
        const PrendaMuda *pm = buscar(id);
        if (pm) {
            poner(&mp, rango, pm->piezas, (Muda)pm->muda, pm->rango);
        } else if (s == SLOT_HELMET) { // un casco rigido: sobre la cabeza de la base, sin el moño
            poner(&mp, rango, P(PIEZA_CABEZA), MUDA_BASE, 2);
            mp.mono = false;
        }
    }
    for (int s = 0; ropa && s < WEAR_COUNT; s++) {
        const GarmentDef *g = ropa->g[s] >= 0 ? garment(ropa->g[s]) : NULL;
        const PrendaMuda *pm = g ? buscar(g->id) : NULL;
        if (pm) poner(&mp, rango, pm->piezas, (Muda)pm->muda, pm->rango);
    }
    return mp;
}

unsigned mudas_mallas(const MudasPuestas *mp, Muda m) {
    unsigned mallas = 0;
    for (int k = 0; k < PIEZA_COUNT; k++)
        if (mp->muda[k] == m) mallas |= P(k);
    if (m == MUDA_BASE && mp->muda[PIEZA_CABEZA] == MUDA_BASE && mp->mono) mallas |= P(PIEZA_MONO);
    return mallas;
}
