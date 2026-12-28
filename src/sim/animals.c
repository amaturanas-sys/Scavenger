#include "sim/animals.h"
#include "sim/hazards.h"
#include "sim/lang.h"
#include "sim/water.h"
#include "sim/world.h"

#include <math.h>
#include <string.h>

static bool water_near(const FaunaCtx *c, float x, float z);

// clang-format off
static const SpeciesDef SPECIES[SPECIES_COUNT] = {
    //                 nombre               modelo                                clase            vel   paso  talla  vida  daño alc.  cd    herida         sentido lazo  montable ride  social flier defiende caza carne piel leche grupo   habitat                         rareza
    [SPECIES_HORSE]    = { N_("Caballo estepario"), "animal.montura.caballo_estepario", CLASS_MOUNT,     7.0f, 1.3f, 2.3f, 120.0f,  8.0f, 1.6f, 1.4f, WOUND_BRUISE, 30.0f, 0.45f, true,  2.4f, true,  false, false, 0.0f,  6, 2, 0, 3, 6, HAB_STEPPE,                      1.0f, false, 0.0f, 0.0f },
    [SPECIES_MULE]     = { N_("Mula"),              "animal.montura.mula",              CLASS_MOUNT,     5.5f, 1.2f, 2.4f, 100.0f,  7.0f, 1.5f, 1.4f, WOUND_BRUISE, 25.0f, 0.60f, true,  1.8f, true,  false, false, 0.0f,  5, 1, 0, 2, 4, HAB_STEPPE | HAB_DESERT,         0.5f, false, 0.0f, 0.0f },
    [SPECIES_DONKEY]   = { N_("Burro"),             "animal.montura.burro",             CLASS_MOUNT,     5.0f, 1.1f, 2.0f,  80.0f,  6.0f, 1.4f, 1.4f, WOUND_BRUISE, 25.0f, 0.70f, true,  1.5f, true,  false, false, 0.0f,  4, 1, 0, 2, 4, HAB_DESERT | HAB_STEPPE,         0.6f, false, 0.0f, 0.0f },
    [SPECIES_OX]       = { N_("Buey"),              "animal.ganado.buey",               CLASS_MOUNT,     4.0f, 1.0f, 3.0f, 160.0f, 14.0f, 1.8f, 1.6f, WOUND_CUT,    25.0f, 0.50f, true,  1.3f, true,  false, true, 0.0f,  10, 3, 0, 2, 5, HAB_STEPPE | HAB_COLD | HAB_COAST,           0.6f, false, 0.0f, 0.0f },
    [SPECIES_CAMEL]    = { N_("Camello bactriano"), "animal.montura.camello_bactriano", CLASS_MOUNT,     4.5f, 1.0f, 3.3f, 140.0f,  8.0f, 1.6f, 1.5f, WOUND_BITE,   28.0f, 0.55f, true,  1.7f, true,  false, false, 0.0f,  8, 2, 0, 2, 4, HAB_DESERT,                      1.0f, false, 0.0f, 0.0f },
    [SPECIES_ELEPHANT] = { N_("Elefante"),          "animal.montura.elefante_guerra",   CLASS_MOUNT,     4.0f, 1.0f, 6.0f, 400.0f, 30.0f, 2.6f, 2.0f, WOUND_BRUISE, 30.0f, 0.35f, true,  1.6f, true,  false, true, 0.0f,  25, 4, 0, 2, 4, HAB_STEPPE,                      0.15f, false, 0.0f, 0.0f },
    [SPECIES_WOLF]     = { N_("Lobo"),              "animal.salvaje.lobo",              CLASS_TAMEABLE,  7.5f, 1.3f, 1.5f,  45.0f, 10.0f, 1.4f, 1.0f, WOUND_BITE,   35.0f, 0.0f,  false, 1.0f, true,  false, false, 2.5f,  2, 1, 0, 3, 6, HAB_STEPPE | HAB_COLD | HAB_FOREST | HAB_COAST,           0.8f, false, 0.0f, 0.0f },
    [SPECIES_DOG]      = { N_("Perro asilvestrado"),"animal.salvaje.perro_salvaje",     CLASS_TAMEABLE,  7.0f, 1.3f, 1.0f,  38.0f,  8.0f, 1.3f, 1.0f, WOUND_BITE,   30.0f, 0.0f,  false, 1.0f, true,  false, false, 2.05f, 1, 1, 0, 3, 5, HAB_STEPPE | HAB_DESERT,         0.5f, false, 0.0f, 0.0f },
    [SPECIES_TIGER]    = { N_("Tigre"),             "animal.salvaje.tigre",             CLASS_TAMEABLE,  8.0f, 1.2f, 2.05f, 140.0f, 24.0f, 1.8f, 1.3f, WOUND_CUT,    35.0f, 0.0f,  false, 1.0f, false, false, false, 3.4f,  6, 2, 0, 1, 1, HAB_STEPPE,                      0.15f, false, 0.0f, 0.0f },
    [SPECIES_PUMA]     = { N_("Puma"),              "animal.salvaje.puma",              CLASS_TAMEABLE,  8.5f, 1.2f, 1.5f,  70.0f, 15.0f, 1.6f, 1.1f, WOUND_CUT,    32.0f, 0.0f,  false, 1.0f, false, false, false, 2.5f,  3, 1, 0, 1, 1, HAB_STEPPE | HAB_COLD | HAB_FOREST,           0.3f, false, 0.0f, 0.0f },
    [SPECIES_FALCON]   = { N_("Halcón"),            "animal.ave.halcon",                CLASS_TAMEABLE, 16.0f, 3.0f, 0.56f, 15.0f,  4.0f, 1.0f, 1.2f, WOUND_CUT,    60.0f, 0.0f,  false, 1.0f, false, true,  false, 0.8f,  0, 0, 0, 1, 1, HAB_STEPPE | HAB_DESERT | HAB_COAST,         0.4f, false, 0.0f, 0.0f },
    [SPECIES_RAVEN]    = { N_("Cuervo"),            "animal.ave.cuervo",                CLASS_TAMEABLE, 10.0f, 2.5f, 0.7f,  10.0f,  2.0f, 1.0f, 1.2f, WOUND_CUT,    40.0f, 0.0f,  false, 1.0f, true,  true,  false, 0.0f,  0, 0, 0, 2, 4, HAB_COLD | HAB_STEPPE | HAB_FOREST | HAB_COAST,           0.5f, false, 0.0f, 0.0f },
    [SPECIES_BEAR]     = { N_("Oso pardo"),         "animal.salvaje.oso",               CLASS_HOSTILE,   6.5f, 1.0f, 2.65f, 180.0f, 26.0f, 1.8f, 1.5f, WOUND_CUT,    25.0f, 0.0f,  false, 1.0f, false, false, true, 2.5f,   8, 3, 0, 1, 1, HAB_STEPPE | HAB_COLD | HAB_FOREST | HAB_COAST,           0.3f, false, 0.0f, 0.0f },
    [SPECIES_HYENA]    = { N_("Hiena"),             "animal.salvaje.hiena",             CLASS_HOSTILE,   7.0f, 1.3f, 1.55f, 50.0f, 12.0f, 1.4f, 1.1f, WOUND_BITE,   35.0f, 0.0f,  false, 1.0f, true,  false, false, 2.5f,  1, 1, 0, 3, 6, HAB_DESERT,                      0.6f, false, 0.0f, 0.0f },
    [SPECIES_COYOTE]   = { N_("Coyote"),            "animal.salvaje.coyote",            CLASS_HOSTILE,   7.5f, 1.4f, 1.07f, 30.0f,  7.0f, 1.3f, 1.0f, WOUND_BITE,   30.0f, 0.0f,  false, 1.0f, true,  false, false, 1.4f,  1, 1, 0, 2, 4, HAB_STEPPE | HAB_DESERT,         0.6f, false, 0.0f, 0.0f },
    [SPECIES_BOAR]     = { N_("Jabalí"),            "animal.salvaje.jabali",            CLASS_HOSTILE,   6.5f, 1.2f, 1.85f, 70.0f, 14.0f, 1.3f, 1.3f, WOUND_CUT,    18.0f, 0.0f,  false, 1.0f, true,  false, true, 0.0f,   4, 1, 0, 2, 5, HAB_STEPPE | HAB_FOREST,                      0.6f, false, 0.0f, 0.0f },
    [SPECIES_ANTELOPE] = { N_("Antílope saiga"),    "animal.salvaje.antilope",          CLASS_PREY,      9.0f, 1.2f, 1.43f, 50.0f,  0.0f, 1.2f, 1.5f, WOUND_BRUISE, 40.0f, 0.0f,  false, 1.0f, true,  false, false, 0.0f,  3, 1, 0, 4, 8, HAB_STEPPE,                      1.0f, false, 0.0f, 0.0f },
    [SPECIES_REINDEER] = { N_("Reno salvaje"),      "animal.salvaje.reno",              CLASS_PREY,      7.5f, 1.2f, 2.1f,  70.0f,  0.0f, 1.4f, 1.5f, WOUND_BRUISE, 35.0f, 0.0f,  false, 1.0f, true,  false, false, 0.0f,  5, 2, 0, 4, 8, HAB_COLD | HAB_COAST,                        1.0f, false, 0.0f, 0.0f },
    [SPECIES_GAZELLE]  = { N_("Gacela"),            "animal.salvaje.gacela",            CLASS_PREY,      9.5f, 1.3f, 1.12f, 35.0f,  0.0f, 1.2f, 1.5f, WOUND_BRUISE, 45.0f, 0.0f,  false, 1.0f, true,  false, false, 0.0f,  2, 1, 0, 4, 8, HAB_DESERT,                      1.0f, false, 0.0f, 0.0f },
    [SPECIES_DEER]     = { N_("Ciervo"),            "animal.salvaje.ciervo",            CLASS_PREY,      8.0f, 1.2f, 2.4f,  60.0f,  0.0f, 1.4f, 1.5f, WOUND_BRUISE, 40.0f, 0.0f,  false, 1.0f, true,  false, false, 0.0f,  4, 2, 0, 3, 5, HAB_STEPPE | HAB_FOREST,                      0.8f, false, 0.0f, 0.0f },
    [SPECIES_HARE]     = { N_("Liebre"),            "animal.salvaje.liebre",            CLASS_PREY,      9.0f, 1.5f, 0.7f,   8.0f,  0.0f, 0.6f, 1.0f, WOUND_BRUISE, 20.0f, 0.0f,  false, 1.0f, false, false, false, 0.0f,  1, 1, 0, 1, 2, HAB_STEPPE | HAB_DESERT | HAB_COLD | HAB_FOREST, 1.0f, false, 0.0f, 0.0f },
    [SPECIES_IBEX]     = { N_("Íbice"),             "animal.salvaje.ibice",             CLASS_PREY,      6.5f, 1.2f, 1.62f, 45.0f,  0.0f, 1.2f, 1.5f, WOUND_BRUISE, 35.0f, 0.0f,  false, 1.0f, true,  false, false, 0.0f,  3, 1, 0, 2, 4, HAB_COLD | HAB_COAST,                        0.8f, false, 0.0f, 0.0f },
    [SPECIES_GOAT]     = { N_("Cabra"),             "animal.ganado.cabra",              CLASS_LIVESTOCK, 5.0f, 1.0f, 1.3f,  30.0f,  3.0f, 1.0f, 1.4f, WOUND_BRUISE, 25.0f, 0.0f,  false, 1.0f, true,  false, false, 0.0f,  2, 1, 1, 3, 6, HAB_STEPPE,                      0.0f, false, 0.0f, 0.0f },
    [SPECIES_CALF]     = { N_("Becerro"),           "animal.ganado.becerro",            CLASS_LIVESTOCK, 4.5f, 1.0f, 1.8f,  45.0f,  0.0f, 1.0f, 1.4f, WOUND_BRUISE, 25.0f, 0.0f,  false, 1.0f, true,  false, false, 0.0f,  4, 1, 0, 2, 4, HAB_STEPPE,                      0.0f, false, 0.0f, 0.0f },
    [SPECIES_CROCODILE]= { N_("Cocodrilo"),         "animal.acuatico.cocodrilo",        CLASS_HOSTILE,   6.0f, 0.8f, 5.0f, 160.0f, 28.0f, 1.8f, 1.8f, WOUND_BITE,   12.0f, 0.0f,  false, 1.0f, false, false, true, 2.5f,  10, 3, 0, 1, 1, HAB_WATER,                       0.5f, true,  0.0f,  9.0f },
    [SPECIES_TURTLE]   = { N_("Tortuga marina"),    "animal.acuatico.tortuga_marina",        CLASS_PREY,      1.6f, 0.4f, 1.8f,  40.0f,  0.0f, 0.8f, 1.5f, WOUND_BITE,   12.0f, 0.0f,  false, 1.0f, false, false, false, 0.0f,  3, 1, 0, 1, 2, HAB_WATER,                       0.8f, true,  0.0f,  0.0f },
    [SPECIES_SNAKE]    = { N_("Víbora"),            "animal.salvaje.vibora",            CLASS_HOSTILE,   3.0f, 0.5f, 1.5f,   6.0f,  3.0f, 0.9f, 1.5f, WOUND_BITE,    3.5f, 0.0f,  false, 1.0f, false, false, true, 0.0f,   0, 0, 0, 1, 1, HAB_STEPPE | HAB_DESERT,         0.7f, false, 22.0f, 4.0f },
    [SPECIES_SCORPION] = { N_("Escorpión"),         "animal.salvaje.escorpion",         CLASS_HOSTILE,   1.5f, 0.3f, 0.19f,  3.0f,  1.0f, 0.5f, 1.3f, WOUND_CUT,     2.5f, 0.0f,  false, 1.0f, false, false, true, 0.0f,   0, 0, 0, 1, 1, HAB_DESERT,                      0.8f, false, 15.0f, 3.0f },
    [SPECIES_SPIDER]   = { N_("Araña"),             "animal.salvaje.arana",             CLASS_HOSTILE,   1.2f, 0.3f, 0.28f,  2.0f,  0.5f, 0.5f, 1.5f, WOUND_BITE,    2.0f, 0.0f,  false, 1.0f, false, false, true, 0.0f,   0, 0, 0, 1, 1, HAB_STEPPE | HAB_DESERT | HAB_COLD | HAB_FOREST, 0.5f, false, 8.0f,  2.5f },
    [SPECIES_EAGLE]    = { N_("Águila real"),       "animal.ave.aguila",                CLASS_TAMEABLE, 18.0f, 3.0f, 1.0f,  24.0f,  6.0f, 1.2f, 1.2f, WOUND_CUT,    90.0f, 0.0f,  false, 1.0f, false, true,  false, 0.8f,  0, 0, 0, 1, 1, HAB_COLD | HAB_STEPPE | HAB_COAST,          0.3f, false, 0.0f, 0.0f },
    // La oveja de cola gorda de Asia central (gissar): el carnero, 0,85 m a la cruz (docs/TAMANOS.md).
    [SPECIES_SHEEP]    = { N_("Oveja"),             "animal.ganado.oveja",              CLASS_LIVESTOCK, 5.5f, 1.0f, 1.3f,  45.0f,  4.0f, 1.0f, 1.4f, WOUND_BRUISE, 25.0f, 0.0f,  false, 1.0f, true,  false, false, 0.0f,  3, 1, 1, 4, 8, HAB_STEPPE,                      0.0f, false, 0.0f, 0.0f },
};
// clang-format on

#define WANDER_RADIUS 18.0f
#define FOLLOW_GAP 4.0f
#define FOLLOW_RANGE 30.0f   // m: los domados siguen al jugador si esta a menos
#define HERD_RANGE 10.0f     // m: el ganado sigue al jugador que camina cerca
#define HERD_LOSE 18.0f      // m: si el pastor se aleja, el rebaño se queda
#define CARAVAN_RANGE 60.0f  // m: en marcha (migrando), los de la tribu siguen al jugador desde mas lejos
#define CARAVAN_LOSE 90.0f
#define GROUP_SPREAD 9.0f    // m: un animal social vuelve con su grupo si se aleja
#define FEAR_SECONDS 60.0f   // s: una presa herida por personas les teme
#define ALARM_RADIUS 25.0f   // m: hasta donde se contagia la alarma en un grupo
#define CRITICAL 0.2f        // vida: depredadores y hostiles huyen por debajo
#define WEAK 0.4f            // vida: un depredador domable se puede atar
#define BOUND_SECONDS 60.0f  // s: atado sin comer, se suelta
#define EAT_SECONDS 25.0f    // s: un cazador come su presa
#define RIVAL_SECONDS 6.0f   // s: dura una pelea de rivales
#define RIVAL_RANGE 20.0f    // m: territorio de un solitario
#define STALK_POUNCE 7.0f    // m: el acecho termina en un salto
#define HUNGER_RATE (1.0f / 420.0f)
#define ANIMAL_HANDLER_SKIP (-1)

const SpeciesDef *species_def(Species s) { return s >= 0 && s < SPECIES_COUNT ? &SPECIES[s] : NULL; }

float species_wade(const SpeciesDef *d) { return fminf(1.2f, fmaxf(ANIMAL_WADE_MAX, 0.4f * d->size)); }
float species_mass(const SpeciesDef *d) { return 30.0f * d->size * d->size * d->size; }

bool species_is_prey(Species s) {
    AnimalClass c = SPECIES[s].cls;
    return c == CLASS_MOUNT || c == CLASS_PREY || c == CLASS_LIVESTOCK;
}

bool species_carrion(Species s) { return s == SPECIES_WOLF || s == SPECIES_DOG || s == SPECIES_HYENA || s == SPECIES_COYOTE; }

bool species_canid(Species s) { return s == SPECIES_WOLF || s == SPECIES_DOG || s == SPECIES_HYENA || s == SPECIES_COYOTE; }

bool species_pack_hunter(Species s) {
    return s >= 0 && s < SPECIES_COUNT && SPECIES[s].social && SPECIES[s].hunt_max > 0.0f && !SPECIES[s].flier && !SPECIES[s].aquatic;
}

float animal_grapple_damage(float base, bool guarding) { return guarding ? base * ANIMAL_GRAPPLE_GUARD : base; }

int species_find(const char *name) {
    if (!name || !name[0]) return -1;
    for (int s = 0; s < SPECIES_COUNT; s++) {
        const char *dot = strrchr(SPECIES[s].model, '.');
        if ((dot && !strcmp(dot + 1, name)) || !strcmp(SPECIES[s].model, name)) return s;
    }
    return -1;
}

static const BreedDef BREEDS[BREED_COUNT] = {
    [BREED_STEPPE]     = { SPECIES_HORSE,  "animal.montura.caballo_estepario",   N_("Caballo estepario"), 110.0f },
    [BREED_STEPPE_2]   = { SPECIES_HORSE,  "animal.montura.caballo_estepario_2", N_("Caballo estepario"), 110.0f },
    [BREED_STEPPE_3]   = { SPECIES_HORSE,  "animal.montura.caballo_estepario_3", N_("Caballo estepario"), 120.0f },
    [BREED_WARHORSE]   = { SPECIES_HORSE,  "animal.montura.caballo_guerra",      N_("Caballo de guerra"), 240.0f },
    [BREED_BACTRIAN]   = { SPECIES_CAMEL,  "animal.montura.camello_bactriano",   N_("Camello bactriano"), 150.0f },
    [BREED_BACTRIAN_2] = { SPECIES_CAMEL,  "animal.montura.camello_bactriano_2", N_("Camello bactriano"), 150.0f },
    [BREED_DROMEDARY]  = { SPECIES_CAMEL,  "animal.montura.dromedario",          N_("Dromedario"),        130.0f },
    [BREED_MULE]       = { SPECIES_MULE,   "animal.montura.mula",                N_("Mula"),              80.0f },
    [BREED_DONKEY]     = { SPECIES_DONKEY, "animal.montura.burro",               N_("Burro"),             50.0f },
    [BREED_DONKEY_2]   = { SPECIES_DONKEY, "animal.montura.burro_2",             N_("Burro"),             50.0f },
};

const BreedDef *breed_def(MountBreed b) { return b >= 0 && b < BREED_COUNT ? &BREEDS[b] : NULL; }

static uint32_t breed_hash(uint32_t h) {
    h ^= h >> 16, h *= 0x7FEB352Du, h ^= h >> 15, h *= 0x846CA68Bu;
    return h ^ (h >> 16);
}

MountBreed mount_breed_for(int region, MountPlace place, uint32_t id) {
    static const MountBreed STEPPE[3] = { BREED_STEPPE, BREED_STEPPE_2, BREED_STEPPE_3 };
    static const MountBreed CAMELS[3] = { BREED_BACTRIAN, BREED_BACTRIAN_2, BREED_DROMEDARY };
    uint32_t h = breed_hash(id * 2654435761u + 0x9E3779B9u);
    unsigned pick = h % 3u, roll = (h >> 8) % 12u; // cual de cada grupo, y de 0 a 11 para repartir
    bool desert = region == REGION_DESERT;
    switch (place) {
    case MPLACE_CARAVAN: return CAMELS[pick];
    case MPLACE_CAPITAL:
        if (desert && roll < 8) return CAMELS[pick];
        return roll % 2u ? BREED_WARHORSE : STEPPE[pick];
    case MPLACE_ARMY: return roll < 6 ? BREED_WARHORSE : STEPPE[pick];
    case MPLACE_VILLAGE:
        if (roll < 3) return BREED_MULE;
        if (roll < 6) return (h >> 20) & 1u ? BREED_DONKEY_2 : BREED_DONKEY;
        return desert ? CAMELS[pick] : STEPPE[pick];
    case MPLACE_TRIBE: return desert && roll < 6 ? CAMELS[pick] : STEPPE[pick];
    case MPLACE_ESCORT: return desert && roll < 4 ? BREED_DROMEDARY : STEPPE[pick];
    }
    return STEPPE[pick];
}

// ------------------------------------------------------------------ corrales
// Lo local de (x, z) en el corral (u a lo largo, v a lo ancho: la inversa del giro del modelo) y de vuelta.
static void pen_local(const AnimalPen *p, float x, float z, float *u, float *v) {
    float dx = x - p->x, dz = z - p->z, c = cosf(p->yaw), s = sinf(p->yaw);
    *u = c * dx - s * dz, *v = s * dx + c * dz;
}

static void pen_world(const AnimalPen *p, float u, float v, float *x, float *z) {
    float c = cosf(p->yaw), s = sinf(p->yaw);
    *x = p->x + c * u + s * v, *z = p->z - s * u + c * v;
}

int animal_pen_at(const AnimalPen *pens, int n, float x, float z, float margin) {
    for (int i = 0; pens && i < n; i++) {
        float u, v;
        pen_local(&pens[i], x, z, &u, &v);
        if (fabsf(u) <= pens[i].hl - margin && fabsf(v) <= pens[i].hw - margin) return i;
    }
    return -1;
}

void animal_pen_gate(const AnimalPen *pen, float *x, float *z) { pen_world(pen, pen->hl, 0.0f, x, z); }

int animal_pen_room(const AnimalPen *pen) { return (int)(4.0f * pen->hl * pen->hw / 8.0f); }

int animal_pen_walls(const AnimalPen *pen, float out[PEN_WALLS][4]) {
    float side = 0.5f * (pen->hw - PEN_GATE); // cada tramo de la tranquera, de su poste a la esquina
    const float w[PEN_WALLS][4] = { // u, v del medio; mitad a lo largo de u y de v
        { -pen->hl, 0.0f, PEN_FENCE, pen->hw + PEN_FENCE },
        { 0.0f, -pen->hw, pen->hl + PEN_FENCE, PEN_FENCE },
        { 0.0f, pen->hw, pen->hl + PEN_FENCE, PEN_FENCE },
        { pen->hl, -(PEN_GATE + side), PEN_FENCE, side + PEN_FENCE },
        { pen->hl, PEN_GATE + side, PEN_FENCE, side + PEN_FENCE },
    };
    for (int i = 0; i < PEN_WALLS; i++) {
        pen_world(pen, w[i][0], w[i][1], &out[i][0], &out[i][1]);
        out[i][2] = w[i][2], out[i][3] = w[i][3];
    }
    return PEN_WALLS;
}

void animal_init(Animal *a, Species s, float x, float z) {
    memset(a, 0, sizeof(*a));
    const SpeciesDef *d = &SPECIES[s];
    a->used = true;
    a->species = s;
    a->state = d->cls == CLASS_LIVESTOCK ? ANIMAL_TAMED : ANIMAL_WILD;
    a->mode = MODE_GRAZE;
    a->x = a->home_x = a->tx = x;
    a->z = a->home_z = a->tz = z;
    a->group = -1;
    a->tkind = TGT_NONE;
    a->target = -1;
    a->alt = d->flier ? 8.0f : 0.0f;
    a->hunger = 0.3f;
    a->stamina = 1.0f;
    health_init_beast(&a->h, d->hp);
    // Sexo y rasgos: de donde nacio (determinista, sin tocar el azar de la partida).
    uint32_t seed = (uint32_t)(int32_t)floorf(x * 7.0f) * 73856093u ^ (uint32_t)(int32_t)floorf(z * 7.0f) * 19349663u ^ (uint32_t)s * 83492791u;
    animal_roll_traits(a, seed);
}

// ------------------------------------------------------------------ utilidades
static float dist_xz(float ax, float az, float bx, float bz) {
    float dx = ax - bx, dz = az - bz;
    return sqrtf(dx * dx + dz * dz);
}

static float adist(const Animal *a, const Animal *b) { return dist_xz(a->x, a->z, b->x, b->z); }

static bool alive(const Animal *a) { return a->used && a->state != ANIMAL_DEAD; }

static void move_towards(Animal *a, float tx, float tz, float speed, float dt) {
    float dx = tx - a->x, dz = tz - a->z, d = sqrtf(dx * dx + dz * dz);
    if (d < 0.05f || speed <= 0.0f) return;
    float step = fminf(speed * dt, d);
    a->x += dx / d * step;
    a->z += dz / d * step;
    a->yaw = atan2f(dx, dz);
}

static void move_away(Animal *a, float fx, float fz, float speed, float dt) {
    float dx = a->x - fx, dz = a->z - fz, d = sqrtf(dx * dx + dz * dz);
    if (d < 0.01f) dx = 1.0f, dz = 0.0f, d = 1.0f;
    move_towards(a, a->x + dx / d * 5.0f, a->z + dz / d * 5.0f, speed, dt);
}

static void push(FaunaEvents *ev, FaunaEventKind k, int animal, int other, float dmg, WoundKind w) {
    if (!ev || ev->n >= FAUNA_EVENTS_MAX) return;
    ev->ev[ev->n++] = (FaunaEvent){ k, animal, other, dmg, w, 0.0f };
}

static void clear_target(Animal *a) {
    a->tkind = TGT_NONE;
    a->target = -1;
}

static void die(Animal *a, bool by_human) {
    a->state = ANIMAL_DEAD;
    a->mode = MODE_GRAZE;
    a->corpse = 0.0f;
    a->speed = 0.0f;
    a->fleeing = false;
    a->killed_by_human = by_human;
    clear_target(a);
}

// A la carrera: cansado, corre menos (hasta la mitad).
static float water_at(const FaunaCtx *c, float x, float z) {
    return c && c->water_depth ? c->water_depth(c->water_ud, x, z) : 0.0f;
}

// En el agua: a salvo de los que no nadan.
static bool safe_in_water(const Animal *prey, const Animal *hunter, const FaunaCtx *c) {
    return SPECIES[prey->species].aquatic && !SPECIES[hunter->species].aquatic && water_at(c, prey->x, prey->z) > 0.5f;
}

static float run_speed(const Animal *a) {
    return SPECIES[a->species].speed * health_speed_scale(&a->h) * (0.5f + 0.5f * a->stamina);
}

// Cuanto cansa correr: las presas se agotan antes que una manada; un solitario solo aguanta un salto corto.
static float tire_rate(const SpeciesDef *d) {
    if (d->hunt_max <= 0.0f && d->cls != CLASS_HOSTILE) return 1.0f / 14.0f;
    return d->social ? 1.0f / 40.0f : 1.0f / 9.0f;
}

// Los de tierra (ni aves ni nadadores) no entran en agua honda.
static bool walks_on_land(const SpeciesDef *d) { return !d->aquatic && !d->flier; }

// ¿Hay donde hacer pie (agua que vadea) a menos de ANIMAL_NARROW_WATER m, siguiendo el paso de (x0, z0) a
// (x1, z1)? Un rio se cruza; un lago, se rodea.
static bool narrow_water(const FaunaCtx *c, float x0, float z0, float x1, float z1, float wade) {
    float dx = x1 - x0, dz = z1 - z0, l = sqrtf(dx * dx + dz * dz);
    if (l < 1e-4f) return false;
    for (float r = 3.0f; r <= ANIMAL_NARROW_WATER; r += 3.0f)
        if (water_at(c, x1 + dx / l * r, z1 + dz / l * r) <= wade) return true;
    return false;
}

// Tras moverse, el agua (docs/AGUA.md, fase 3): vadea hasta su talla y mas hondo nada. Al huir, al perseguir o
// siguiendo a la tribu cruza nadando un agua angosta (un rio); si no, rodea el agua honda girando a uno y otro
// lado, y si no puede, se queda en la orilla y elige otro destino. El agua frena: vadeando y nadando avanza menos.
static void water_step(Animal *a, const FaunaCtx *c, float x0, float z0) {
    const SpeciesDef *d = &SPECIES[a->species];
    if (!c || !c->water_depth || !walks_on_land(d)) return;
    float wade = species_wade(d), depth = water_at(c, a->x, a->z), from = water_at(c, x0, z0);
    if (depth > wade && depth > from) { // se mete en lo hondo (y no venia de ahi: el que esta en el agua, que salga)
        bool hurry = a->mode == MODE_FLEE || a->mode == MODE_CHASE || a->mode == MODE_CHARGE || a->mode == MODE_LUNGE || a->mode == MODE_FOLLOW;
        if (!hurry || d->size < 0.4f || !narrow_water(c, x0, z0, a->x, a->z, wade)) {
            float dx = a->x - x0, dz = a->z - z0;
            static const float TURN[8] = { 0.5f, -0.5f, 1.0f, -1.0f, 1.5f, -1.5f, 2.0f, -2.0f };
            for (int k = 0; k < 8; k++) {
                float cs = cosf(TURN[k]), sn = sinf(TURN[k]);
                float nx = x0 + dx * cs - dz * sn, nz = z0 + dx * sn + dz * cs;
                if (water_at(c, nx, nz) <= wade) {
                    a->x = nx, a->z = nz;
                    a->yaw = atan2f(nx - x0, nz - z0);
                    return;
                }
            }
            a->x = x0, a->z = z0;
            if (a->mode == MODE_GRAZE) a->timer = 0.0f; // otro destino
            if (water_at(c, a->tx, a->tz) > wade) a->tx = x0, a->tz = z0;
            return;
        }
    }
    float k = hazard_water_speed(hazard_water_step(from, 0.0f, wade)); // lo frena el agua donde estaba
    if (k < 1.0f) a->x = x0 + (a->x - x0) * k, a->z = z0 + (a->z - z0) * k;
}

// Sobre el hielo que aguanta, la capa puede romperse bajo un animal de tierra (mas cuanto pesa y cuanto corre):
// cae al agua helada y forcejea hasta salir (sunk).
static void ice_roll(Animal *a, int i, const FaunaCtx *c, Rng *rng, float dt, FaunaEvents *ev) {
    const SpeciesDef *d = &SPECIES[a->species];
    if (!c || !c->ice || !walks_on_land(d) || a->sunk > 0.0f || a->speed <= 0.0f) return;
    float ice = c->ice(c->water_ud, a->x, a->z);
    if (!hazard_ice_walkable(ice)) return;
    if (rng_float(rng) >= hazard_ice_break_chance(ice, a->speed, hazard_ice_load(species_mass(d))) * dt) return;
    a->sunk = 8.0f + 6.0f * rng_float(rng);
    a->speed = 0.0f;
    a->fleeing = false;
    push(ev, FEV_ICE, i, -1, 0.0f, WOUND_FROSTBITE);
}

// En el agua helada: forcejea en el agujero sin moverse; el frio lo debilita y, si no le queda vida, se ahoga.
// Al terminar, trepa al hielo por donde vino. true mientras sigue en el agua.
static bool sunk_step(Animal *a, int i, float dt, FaunaEvents *ev) {
    if (a->sunk <= 0.0f) return false;
    a->sunk -= dt;
    a->speed = 0.0f;
    a->h.hp -= dt * ANIMAL_SUNK_COLD;
    if (a->h.hp <= 0.0f) {
        a->sunk = 0.0f;
        die(a, false);
        push(ev, FEV_DROWNED, i, -1, 0.0f, WOUND_FROSTBITE);
        return true;
    }
    if (a->sunk <= 0.0f) { // sale: hacia atras, por el hielo por donde vino
        a->sunk = 0.0f;
        a->x -= sinf(a->yaw) * 2.5f, a->z -= cosf(a->yaw) * 2.5f;
        a->yaw += 3.14159265f;
        a->alert = fmaxf(a->alert, 6.0f);
        return false;
    }
    return true;
}

// Con sed, los de tierra buscan la orilla mas cercana, van hasta ella y beben desde
// tierra firme (mirando al agua). Devuelve true mientras se ocupa de eso.
static bool seek_drink(Animal *a, const FaunaCtx *c, float dt) {
    const SpeciesDef *d = &SPECIES[a->species];
    if (!c || !c->water_depth || !walks_on_land(d) || a->thirst < 0.8f) {
        if (a->mode == MODE_DRINK) a->mode = MODE_GRAZE;
        return false;
    }
    if (a->mode != MODE_DRINK) {
        bool found = false;
        for (float r = 6.0f; r <= 120.0f && !found; r += 6.0f)
            for (int k = 0; k < 16 && !found; k++) {
                float ang = (float)k / 16.0f * 6.2831853f + r * 0.13f, ux = cosf(ang), uz = sinf(ang);
                if (water_at(c, a->x + ux * r, a->z + uz * r) <= 0.05f) continue;
                for (float back = 2.0f; back < r; back += 1.5f) { // retrocede hasta tierra firme
                    float tx = a->x + ux * (r - back), tz = a->z + uz * (r - back);
                    if (water_at(c, tx, tz) <= 0.0f && water_near(c, tx, tz)) {
                        a->tx = tx, a->tz = tz, found = true;
                        break;
                    }
                }
            }
        if (!found) { // no hay agua cerca: aguanta (bebera de un charco)
            a->thirst = 0.3f;
            return false;
        }
        a->mode = MODE_DRINK;
    }
    if (dist_xz(a->x, a->z, a->tx, a->tz) > 1.2f) move_towards(a, a->tx, a->tz, d->walk, dt);
    if (water_near(c, a->x, a->z)) { // en la orilla: bebe
        a->thirst = fmaxf(0.0f, a->thirst - dt * 0.25f);
        if (a->thirst <= 0.05f) a->mode = MODE_GRAZE, a->timer = 0.0f;
    }
    return true;
}

// Las tierras quemadas (FaunaCtx.burnt): las rodea todo animal de tierra salvaje que no sea carroñero.
static bool avoids_burnt(const Animal *a, const FaunaCtx *c) {
    return c && c->burnt && a->state == ANIMAL_WILD && !SPECIES[a->species].flier && !species_carrion(a->species);
}

// Adentro de una tierra quemada: el destino, hacia donde menos quema (a 30 m, en ocho rumbos). false si no esta adentro.
static bool leave_burnt(Animal *a, const FaunaCtx *c) {
    if (!avoids_burnt(a, c) || c->burnt(c->water_ud, a->x, a->z) <= FAUNA_BURNT_AVOID) return false;
    float best = 2.0f;
    for (int k = 0; k < 8; k++) {
        float ang = (float)k * 0.785398f, x = a->x + cosf(ang) * 30.0f, z = a->z + sinf(ang) * 30.0f, b = c->burnt(c->water_ud, x, z);
        if (b < best) best = b, a->tx = x, a->tz = z;
    }
    return true;
}

// Elige un destino al azar en su territorio; los que pastan a veces se quedan quietos. Los que rodean las tierras quemadas
// no eligen uno adentro (prueban otro; si no, se quedan), y si estan adentro, salen.
static void wander(Animal *a, const FaunaCtx *c, Rng *rng, float radius, float dt) {
    const SpeciesDef *d = &SPECIES[a->species];
    a->timer -= dt;
    if (a->timer <= 0.0f) {
        if (leave_burnt(a, c)) {
            a->timer = 3.0f;
        } else {
            if (!d->flier && rng_float(rng) < 0.4f) {
                a->tx = a->x; // pastar en el sitio
                a->tz = a->z;
            } else {
                float ang = rng_float(rng) * 6.2831853f, r = rng_float(rng) * radius;
                a->tx = a->home_x + cosf(ang) * r;
                a->tz = a->home_z + sinf(ang) * r;
                for (int k = 0; k < 4 && avoids_burnt(a, c) && c->burnt(c->water_ud, a->tx, a->tz) > FAUNA_BURNT_AVOID; k++) {
                    ang = rng_float(rng) * 6.2831853f, r = rng_float(rng) * radius;
                    a->tx = a->home_x + cosf(ang) * r, a->tz = a->home_z + sinf(ang) * r;
                }
                if (avoids_burnt(a, c) && c->burnt(c->water_ud, a->tx, a->tz) > FAUNA_BURNT_AVOID) a->tx = a->x, a->tz = a->z;
            }
            a->timer = 4.0f + rng_float(rng) * 6.0f;
        }
    }
    move_towards(a, a->tx, a->tz, d->walk, dt);
}

// El canido que escolta a un comandante enemigo (handler >= 0) no se vuelve contra los suyos: ni contra el comandante ni
// contra los demas enemigos de la tribu, que van con el.
static bool spares_human(const FaunaCtx *c, int handler, int h) { return handler >= 0 && (h == handler || c->humans[h].enemy); }

static int nearest_human_except(const FaunaCtx *c, float x, float z, float range, bool sneak_aware, int skip, float *out_d) {
    int best = -1;
    float bd = range;
    for (int h = 0; h < c->human_count; h++) {
        const FaunaHuman *hu = &c->humans[h];
        if (spares_human(c, skip, h) || hu->down) continue;
        float d = dist_xz(x, z, hu->x, hu->z);
        float lim = sneak_aware && hu->sneaking ? range * 0.45f : range;
        if (d < lim && d < bd) bd = d, best = h;
    }
    if (out_d) *out_d = bd;
    return best;
}

static int nearest_human(const FaunaCtx *c, float x, float z, float range, bool sneak_aware, float *out_d) {
    return nearest_human_except(c, x, z, range, sneak_aware, ANIMAL_HANDLER_SKIP, out_d);
}

// El comandante de un canido salvaje: la persona enemiga mas cercana (indice 1 en adelante; el jugador es el 0).
static int canid_handler(const FaunaCtx *c, const Animal *a) {
    if (!c || !species_canid(a->species) || a->state != ANIMAL_WILD) return -1;
    int best = -1;
    float bd = ANIMAL_PAIR_RANGE;
    for (int h = 1; h < c->human_count; h++) {
        const FaunaHuman *hu = &c->humans[h];
        if (hu->down || !hu->enemy) continue;
        float d = dist_xz(a->x, a->z, hu->x, hu->z);
        if (d < bd) bd = d, best = h;
    }
    return best;
}

// ------------------------------------------------------------------ daño
int animal_hurt(Animal *a, int n, int idx, Rng *rng, float damage, WoundKind kind, int part, bool by_human,
                int attacker_human) {
    if (idx < 0 || idx >= n || !alive(&a[idx])) return -1;
    Animal *t = &a[idx];
    const SpeciesDef *d = &SPECIES[t->species];
    int w = health_hit(&t->h, rng, damage, kind, part);
    t->hit_anim = 0.3f;
    bool stealth_howl = t->mode == MODE_SLEEP && species_canid(t->species) && by_human;
    if (t->h.down || t->h.dead) {
        if (t->ridden) t->ridden = false;
        die(t, by_human);
        if (stealth_howl) t->fleeing = true; // marca para el aullido de muerte (y su animacion)
        return w;
    }
    t->weakened = t->h.hp < WEAK * t->h.hp_max;
    if (!by_human || t->state != ANIMAL_WILD) return w;
    if (species_is_prey(t->species) && !d->defends) {
        // Presa herida por una persona: le teme, y todo su grupo con ella.
        t->fear_humans = FEAR_SECONDS;
        t->alert = 8.0f;
        for (int i = 0; i < n; i++)
            if (i != idx && alive(&a[i]) && a[i].state == ANIMAL_WILD && t->group >= 0 && a[i].group == t->group &&
                adist(&a[i], t) < ALARM_RADIUS)
                a[i].fear_humans = FEAR_SECONDS, a[i].alert = 8.0f;
    } else if (d->flier) {
        // Las aves no se vuelven contra las personas: se espantan y se alejan volando.
        t->alert = 8.0f;
        clear_target(t);
        t->mode = MODE_FLEE;
    } else if (attacker_human >= 0) {
        // Cazadores, hostiles y los que se defienden: se vuelven contra quien los hirio.
        t->tkind = TGT_HUMAN;
        t->target = attacker_human;
        t->mode = MODE_CHASE;
    }
    return w;
}

// ------------------------------------------------------------------ presas
// Busca la amenaza que nota una presa (un cazador, o personas si les teme).
static bool prey_threat(const Animal *a, int i, const Animal *all, int n, const FaunaCtx *c, float *fx, float *fz) {
    const SpeciesDef *d = &SPECIES[a->species];
    float best = 1e9f;
    bool found = false;
    float notice_scale = c->night ? 0.75f : 1.0f;
    for (int k = 0; k < n; k++) {
        const Animal *p = &all[k];
        if (k == i || !alive(p) || p->state != ANIMAL_WILD) continue;
        const SpeciesDef *pd = &SPECIES[p->species];
        if (pd->hunt_max < d->size || pd->hunt_max <= 0.0f || safe_in_water(a, p, c)) continue;
        // Un cazador que acecha cuesta mas notarlo; uno que corre hacia ti, menos.
        float notice = d->sense * notice_scale * (p->mode == MODE_STALK ? 0.35f : p->mode == MODE_CHASE ? 1.3f : 0.7f);
        float dd = adist(a, p);
        if (dd < notice && dd < best) best = dd, *fx = p->x, *fz = p->z, found = true;
    }
    if (a->fear_humans > 0.0f && a->state == ANIMAL_WILD) {
        float dh;
        int h = nearest_human(c, a->x, a->z, 40.0f, false, &dh);
        if (h >= 0 && dh < best) *fx = c->humans[h].x, *fz = c->humans[h].z, found = true;
    }
    return found;
}

static void alarm_group(Animal *all, int n, int i, float fx, float fz, FaunaEvents *ev) {
    Animal *a = &all[i];
    bool spread = false;
    for (int k = 0; k < n; k++) {
        Animal *o = &all[k];
        if (k == i || !alive(o) || a->group < 0 || o->group != a->group || o->alert > 0.0f) continue;
        if (adist(a, o) > ALARM_RADIUS) continue;
        o->alert = 6.0f;
        o->flee_x = fx;
        o->flee_z = fz;
        spread = true;
    }
    if (spread) push(ev, FEV_PREY_ALARM, i, -1, 0.0f, WOUND_BRUISE);
}

// Un anfibio huye hacia el agua mas honda (lejos de la amenaza si puede).
static void flee_to_water(Animal *a, const FaunaCtx *c, float dt) {
    float best = -1e9f, bx = a->x, bz = a->z;
    float ax = a->x - a->flee_x, az = a->z - a->flee_z, al = sqrtf(ax * ax + az * az);
    for (int k = 0; k < 8; k++) {
        float ang = (float)k * 0.785398f, dx = cosf(ang), dz = sinf(ang);
        float score = water_at(c, a->x + dx * 6.0f, a->z + dz * 6.0f) * 3.0f;
        if (al > 0.01f) score += (dx * ax + dz * az) / al; // mejor lejos de la amenaza
        if (score > best) best = score, bx = a->x + dx * 6.0f, bz = a->z + dz * 6.0f;
    }
    move_towards(a, bx, bz, run_speed(a), dt);
}

// Lleva un animal social de vuelta a su grupo (el centro de los suyos cercanos).
static bool keep_with_group(Animal *a, int i, const Animal *all, int n, float dt) {
    if (a->group < 0) return false;
    float cx = 0.0f, cz = 0.0f;
    int cnt = 0;
    for (int k = 0; k < n; k++) {
        const Animal *o = &all[k];
        if (k == i || !alive(o) || o->group != a->group || adist(a, o) > 60.0f) continue;
        cx += o->x, cz += o->z, cnt++;
    }
    if (!cnt) return false;
    cx /= (float)cnt, cz /= (float)cnt;
    if (dist_xz(a->x, a->z, cx, cz) < GROUP_SPREAD) return false;
    move_towards(a, cx, cz, SPECIES[a->species].walk * 1.8f, dt);
    return true;
}

// ------------------------------------------------------------------ cazadores
static bool target_valid(const Animal *a, const Animal *all, int n, const FaunaCtx *c, float range) {
    if (a->tkind == TGT_ANIMAL) {
        if (a->target < 0 || a->target >= n || !alive(&all[a->target]) || all[a->target].ridden || all[a->target].penned) return false;
        return adist(a, &all[a->target]) < range * 1.6f;
    }
    if (a->tkind == TGT_HUMAN) {
        if (a->target < 0 || a->target >= c->human_count || c->humans[a->target].down) return false;
        return dist_xz(a->x, a->z, c->humans[a->target].x, c->humans[a->target].z) < range * 1.6f;
    }
    return false;
}

static void target_pos(const Animal *a, const Animal *all, const FaunaCtx *c, float *x, float *z) {
    if (a->tkind == TGT_ANIMAL) *x = all[a->target].x, *z = all[a->target].z;
    else *x = c->humans[a->target].x, *z = c->humans[a->target].z;
}

static float human_aggro(const SpeciesDef *d) { return d->flier ? 10.0f : d->sense; }

// Elige objetivo: personas cerca (si es hostil o salvaje) o una presa si tiene hambre.
static void pick_target(Animal *a, int i, Animal *all, int n, const FaunaCtx *c) {
    const SpeciesDef *d = &SPECIES[a->species];
    float best = 1e9f;
    int handler = canid_handler(c, a);
    if (a->state == ANIMAL_WILD) {
        float dh;
        int h = nearest_human_except(c, a->x, a->z, human_aggro(d), true, handler, &dh);
        if (h >= 0 && (d->leash <= 0.0f || dist_xz(c->humans[h].x, c->humans[h].z, a->home_x, a->home_z) <= d->leash))
            best = dh, a->tkind = TGT_HUMAN, a->target = h;
    }
    float hunt_at = species_pack_hunter(a->species) ? ANIMAL_PACK_HUNGER : 0.5f; // la manada sale a cazar antes
    if (d->hunt_max > 0.0f && (a->hunger > hunt_at || a->state != ANIMAL_WILD)) {
        for (int k = 0; k < n; k++) {
            const Animal *p = &all[k];
            if (k == i || !alive(p) || p->ridden || p->penned || !species_is_prey(p->species)) continue; // el encerrado, a salvo
            if (SPECIES[p->species].size > d->hunt_max || safe_in_water(p, a, c)) continue;
            if (d->leash > 0.0f && dist_xz(p->x, p->z, a->home_x, a->home_z) > d->leash) continue;
            if (a->state != ANIMAL_WILD && (p->state != ANIMAL_WILD || p->species != SPECIES_HARE)) continue;
            float dd = adist(a, p);
            if (dd < d->sense && dd < best) best = dd, a->tkind = TGT_ANIMAL, a->target = k;
        }
    }
    // Manada: si un compañero ya tiene presa, la comparten.
    if (a->tkind == TGT_NONE && d->social && a->group >= 0) {
        for (int k = 0; k < n; k++) {
            const Animal *o = &all[k];
            if (k == i || !alive(o) || o->group != a->group || o->tkind == TGT_NONE || adist(a, o) > 30.0f) continue;
            if (o->tkind == TGT_ANIMAL && (o->target < 0 || !alive(&all[o->target]))) continue;
            if (o->tkind == TGT_HUMAN && spares_human(c, handler, o->target)) continue;
            a->tkind = o->tkind;
            a->target = o->target;
            break;
        }
    }
}

static void strike(Animal *a, int i, Animal *all, int n, Rng *rng, FaunaEvents *ev, float scale, WoundKind w) {
    const SpeciesDef *d = &SPECIES[a->species];
    a->cooldown = d->cooldown;
    a->attack_anim = 0.4f;
    float dmg = fmaxf(1.0f, d->damage * scale) * (0.8f + 0.4f * rng_float(rng)) * health_attack_scale(&a->h);
    float venom = scale >= 1.0f ? d->venom : 0.0f;
    if (a->tkind == TGT_HUMAN) {
        push(ev, FEV_BITE_HUMAN, i, a->target, dmg, w);
        if (ev && ev->n > 0) ev->ev[ev->n - 1].venom = venom;
        return;
    }
    int t = a->target;
    health_poison(&all[t].h, venom);
    animal_hurt(all, n, t, rng, dmg, w, PART_RANDOM, false, -1);
    all[t].alert = fmaxf(all[t].alert, 4.0f);
    all[t].flee_x = a->x, all[t].flee_z = a->z;
    if (all[t].state == ANIMAL_DEAD) {
        push(ev, FEV_KILL, i, t, 0.0f, w);
        a->mode = MODE_EAT;
        a->timer = EAT_SECONDS;
        a->hunger = 0.0f;
        // La manada come con el.
        for (int k = 0; k < n; k++)
            if (k != i && alive(&all[k]) && a->group >= 0 && all[k].group == a->group && all[k].tkind == TGT_ANIMAL &&
                all[k].target == t)
                all[k].mode = MODE_EAT, all[k].timer = EAT_SECONDS, all[k].hunger = 0.0f;
    }
}

// Las fieras de tierra que cazan personas (canidos, felinos, osos): carga directa y rapida, con zigzag para que cueste
// seguirlas con la mira. El cocodrilo y las aves tienen su propia conducta.
static bool land_predator(const SpeciesDef *d) { return d->hunt_max > 0.0f && !d->flier && !d->aquatic; }

static void start_grapple(Animal *a, int i, Rng *rng, FaunaEvents *ev) {
    const SpeciesDef *d = &SPECIES[a->species];
    a->mode = MODE_GRAPPLE;
    a->timer = 0.0f;
    a->cooldown = ANIMAL_GRAPPLE_TICK * 0.5f;
    a->attack_anim = 0.35f;
    // El mordisco del salto: entra una vez; despues, el agarre muerde cada ANIMAL_GRAPPLE_TICK s.
    float dmg = fmaxf(1.0f, d->damage * ANIMAL_GRAPPLE_DAMAGE) * (0.8f + 0.4f * rng_float(rng)) * health_attack_scale(&a->h);
    push(ev, FEV_BITE_HUMAN, i, a->target, dmg, d->wound);
    if (ev && ev->n > 0) ev->ev[ev->n - 1].venom = d->venom;
    push(ev, FEV_GRAPPLE_START, i, a->target, 0.0f, WOUND_BITE);
}

// El agarre: el animal queda pegado a la persona (la sigue si se mueve), sin moverse por su cuenta, y la muerde cada
// ANIMAL_GRAPPLE_TICK s. Solo termina si el animal muere (die lo saca del modo) o si la persona cae (target_valid).
static void grapple_step(Animal *a, int i, const FaunaCtx *c, float dt, FaunaEvents *ev) {
    (void)dt;
    const SpeciesDef *d = &SPECIES[a->species];
    if (a->tkind != TGT_HUMAN) {
        a->mode = MODE_GRAZE;
        clear_target(a);
        return;
    }
    if (c->humans[a->target].mounted) { // la persona monto: el caballo se la lleva y el animal la suelta
        a->mode = MODE_CHARGE;
        a->cooldown = d->cooldown;
        return;
    }
    float tx, tz;
    target_pos(a, NULL, c, &tx, &tz);
    float dx = a->x - tx, dz = a->z - tz, l = sqrtf(dx * dx + dz * dz);
    if (l < 0.01f) dx = sinf(a->yaw + 3.14159265f), dz = cosf(a->yaw + 3.14159265f), l = 1.0f;
    a->x = tx + dx / l * ANIMAL_GRAPPLE_DIST;
    a->z = tz + dz / l * ANIMAL_GRAPPLE_DIST;
    a->yaw = atan2f(tx - a->x, tz - a->z);
    if (a->cooldown <= 0.0f) {
        a->cooldown = ANIMAL_GRAPPLE_TICK;
        a->attack_anim = 0.4f;
        float dmg = fmaxf(1.0f, d->damage * ANIMAL_GRAPPLE_DAMAGE) * health_attack_scale(&a->h);
        push(ev, FEV_GRAPPLE_BITE, i, a->target, dmg, d->wound);
        if (ev && ev->n > 0) ev->ev[ev->n - 1].venom = d->venom;
    }
}

static void hunt(Animal *a, int i, Animal *all, int n, const FaunaCtx *c, Rng *rng, float dt, FaunaEvents *ev) {
    const SpeciesDef *d = &SPECIES[a->species];
    float tx, tz;
    target_pos(a, all, c, &tx, &tz);
    float dist = dist_xz(a->x, a->z, tx, tz);
    if (a->mode == MODE_GRAPPLE) {
        grapple_step(a, i, c, dt, ev);
        return;
    }
    if (a->mode == MODE_LUNGE) {
        // Solo se agarra a quien va a pie: si monto en pleno salto, cae a su lado y sigue la carga.
        bool afoot = a->tkind == TGT_HUMAN && !c->humans[a->target].mounted;
        a->timer -= dt;
        a->yaw = atan2f(tx - a->x, tz - a->z);
        if (afoot && dist <= ANIMAL_GRAPPLE_REACH) {
            start_grapple(a, i, rng, ev);
            return;
        }
        if (a->timer <= 0.0f) {
            a->mode = MODE_CHARGE;
            return;
        }
        move_towards(a, tx, tz, run_speed(a) * ANIMAL_LUNGE_SPEED, dt);
        if (afoot && dist_xz(a->x, a->z, tx, tz) <= ANIMAL_GRAPPLE_REACH) start_grapple(a, i, rng, ev);
        return;
    }
    float reach = d->reach + (a->tkind == TGT_ANIMAL ? SPECIES[all[a->target].species].size * 0.3f : 0.3f);
    bool unaware = a->tkind == TGT_ANIMAL && all[a->target].alert <= 0.0f;
    bool person = a->tkind == TGT_HUMAN;
    bool charging = person && land_predator(d);
    if (!d->social && !person && unaware && dist > STALK_POUNCE) {
        // Acecho: despacio, sin que lo noten, hasta saltar de cerca.
        a->mode = MODE_STALK;
        move_towards(a, tx, tz, run_speed(a) * 0.28f, dt);
        return;
    }
    a->mode = charging ? MODE_CHARGE : MODE_CHASE;
    // Canidos: a distancia de salto, se echan encima y se agarran a la persona que va a pie (al jinete lo muerden al paso).
    if (person && !c->humans[a->target].mounted && species_canid(a->species) && a->cooldown <= 0.0f && dist > reach * 0.9f &&
        dist <= ANIMAL_LUNGE_RANGE) {
        a->mode = MODE_LUNGE;
        a->timer = ANIMAL_LUNGE_SECONDS;
        a->cooldown = d->cooldown;
        return;
    }
    if (dist > reach * 0.9f) {
        float gx = tx, gz = tz;
        if (charging) {
            if (dist > 0.01f) { // el zigzag: se aparta de la recta a un lado y a otro mientras cierra
                float ux = (tx - a->x) / dist, uz = (tz - a->z) / dist;
                float amp = fminf(ANIMAL_EVADE_AMP, 0.4f * dist);
                float lat = sinf(a->clock * ANIMAL_EVADE_RATE + (float)i * 1.7f) * amp;
                gx += -uz * lat;
                gz += ux * lat;
            }
        } else if (d->social && dist > 4.0f) { // la manada rodea: cada uno por su lado
            float ang = (float)(i % 5) * 1.25f;
            gx += cosf(ang) * 2.5f, gz += sinf(ang) * 2.5f;
        }
        move_towards(a, gx, gz, run_speed(a) * (charging ? ANIMAL_CHARGE_BOOST : 1.0f), dt);
        if (dist > 0.01f) a->yaw = atan2f(tx - a->x, tz - a->z);
    }
    if (dist <= reach && a->cooldown <= 0.0f && (!d->flier || a->alt < 2.5f)) strike(a, i, all, n, rng, ev, 1.0f, d->wound);
}

// ------------------------------------------------------------------ rivales
static void start_rivalry(Animal *a, int i, Animal *all, int n) {
    const SpeciesDef *d = &SPECIES[a->species];
    if (d->social || d->flier || a->state != ANIMAL_WILD || a->rival_timer > -20.0f) return; // descansa entre peleas
    for (int k = 0; k < n; k++) {
        Animal *o = &all[k];
        if (k == i || !alive(o) || o->species != a->species || o->state != ANIMAL_WILD || o->mode != MODE_GRAZE) continue;
        if (o->rival_timer > -20.0f || adist(a, o) > RIVAL_RANGE) continue;
        a->mode = o->mode = MODE_RIVAL;
        a->tkind = o->tkind = TGT_ANIMAL;
        a->target = k;
        o->target = i;
        a->rival_timer = o->rival_timer = RIVAL_SECONDS;
        return;
    }
}

static void rivalry(Animal *a, int i, Animal *all, int n, Rng *rng, float dt, FaunaEvents *ev) {
    Animal *o = a->target >= 0 && a->target < n ? &all[a->target] : NULL;
    if (!o || !alive(o) || o->mode != MODE_RIVAL) {
        a->mode = MODE_GRAZE;
        clear_target(a);
        return;
    }
    if (a->rival_timer <= 0.0f) {
        if (i > a->target) return; // decide el de menor indice
        // Pierde el que quedo peor: se va lejos del ganador.
        Animal *loser = a->h.hp / a->h.hp_max < o->h.hp / o->h.hp_max ? a : o, *winner = loser == a ? o : a;
        float dx = loser->x - winner->x, dz = loser->z - winner->z, l = sqrtf(dx * dx + dz * dz);
        if (l < 0.01f) dx = 1.0f, dz = 0.0f, l = 1.0f;
        loser->home_x = winner->x + dx / l * 50.0f;
        loser->home_z = winner->z + dz / l * 50.0f;
        loser->alert = 10.0f;
        loser->flee_x = winner->x, loser->flee_z = winner->z;
        a->mode = o->mode = MODE_GRAZE;
        clear_target(a), clear_target(o);
        push(ev, FEV_RIVAL_WON, (int)(winner - all), (int)(loser - all), 0.0f, WOUND_BRUISE);
        return;
    }
    const SpeciesDef *d = &SPECIES[a->species];
    float dist = adist(a, o);
    if (dist > d->reach) move_towards(a, o->x, o->z, run_speed(a) * 0.6f, dt);
    else a->yaw = atan2f(o->x - a->x, o->z - a->z);
    // Golpes de advertencia: hieren poco.
    if (dist <= d->reach + 0.2f && a->cooldown <= 0.0f) strike(a, i, all, n, rng, ev, 0.25f, WOUND_BRUISE);
}

// ------------------------------------------------------------------ actualizacion
// ------------------------------------------------------------------ aves salvajes
// Nunca atacan a las personas.
//  - Rapaces (halcon, aguila): con hambre buscan una presa chica, la sobrevuelan alto, caen en
//    picado, la arrebatan del suelo y se la llevan volando (la presa sale del mundo).
//  - Cuervos: rondan en circulo sobre los heridos (personas o animales) y bajan a comer los
//    cadaveres; si alguien se acerca, levantan el vuelo.
#define BIRD_SPOOK 6.0f      // m: una persona tan cerca espanta al ave que come en el suelo
#define CARRY_SECONDS 14.0f  // s: la rapaz se aleja con la presa y desaparecen
#define CARRION_RANGE 90.0f  // m: a esta distancia el cuervo ve un cadaver
#define RAPTOR_HIGH 18.0f    // m: altura de acecho antes del picado

static bool raptor(const SpeciesDef *d) { return d->flier && d->hunt_max > 0.0f; }

static bool raptor_prey(const SpeciesDef *d, const Animal *p, const Animal *a, const FaunaCtx *c) {
    const SpeciesDef *pd = &SPECIES[p->species];
    if (!alive(p) || p->ridden || p->state != ANIMAL_WILD || pd->flier || pd->aquatic || pd->size > d->hunt_max) return false;
    if (!species_is_prey(p->species) && p->species != SPECIES_SNAKE) return false; // el aguila tambien caza viboras
    return !safe_in_water(p, a, c);
}

static void bird_flee(Animal *a, const FaunaCtx *c, float dt) {
    float dh;
    int h = nearest_human(c, a->x, a->z, 40.0f, false, &dh);
    if (h >= 0) a->flee_x = c->humans[h].x, a->flee_z = c->humans[h].z;
    a->mode = MODE_FLEE;
    a->fleeing = true;
    move_away(a, a->flee_x, a->flee_z, SPECIES[a->species].speed, dt);
}

static void update_wild_bird(Animal *a, int i, Animal *all, int n, const FaunaCtx *c, Rng *rng, float dt, FaunaEvents *ev) {
    const SpeciesDef *d = &SPECIES[a->species];
    a->fleeing = false;
    if (a->tkind == TGT_HUMAN) clear_target(a); // nunca tras una persona
    if (a->alert > 0.0f || a->h.hp < CRITICAL * a->h.hp_max) {
        if (a->mode == MODE_EAT && raptor(d)) a->mode = MODE_GRAZE, clear_target(a); // suelta la presa
        bird_flee(a, c, dt);
        return;
    }
    Animal *prey = a->tkind == TGT_ANIMAL && a->target >= 0 && a->target < n && all[a->target].used ? &all[a->target] : NULL;
    if (a->mode == MODE_EAT) {
        a->timer -= dt;
        if (raptor(d)) { // se la lleva: sube y se aleja hacia su territorio con la presa colgando
            if (prey && prey->state == ANIMAL_DEAD) {
                float dx = a->x - a->home_x, dz = a->z - a->home_z, l = sqrtf(dx * dx + dz * dz);
                if (l < 40.0f) move_towards(a, a->x + (l > 0.1f ? dx / l : 1.0f) * 50.0f, a->z + (l > 0.1f ? dz / l : 0.0f) * 50.0f, d->speed * 0.55f, dt);
                else move_towards(a, a->home_x, a->home_z, d->speed * 0.55f, dt);
                prey->x = a->x, prey->z = a->z, prey->alt = fmaxf(0.0f, a->alt - 0.5f);
                if (a->timer <= EAT_SECONDS - CARRY_SECONDS) prey->used = false; // se la llevo lejos
            }
            if (!prey || !prey->used || a->timer <= EAT_SECONDS - CARRY_SECONDS) a->mode = MODE_GRAZE, clear_target(a);
            return;
        }
        // Cuervo en el suelo: picotea el cadaver; si alguien se acerca, levanta el vuelo.
        float dh;
        if (nearest_human(c, a->x, a->z, BIRD_SPOOK, true, &dh) >= 0) {
            a->alert = 3.0f;
            a->mode = MODE_GRAZE, clear_target(a);
            return;
        }
        if (prey) prey->eaten = fminf(1.0f, prey->eaten + dt / 120.0f);
        if (a->timer <= 0.0f || !prey) a->mode = MODE_GRAZE, clear_target(a), a->hunger = 0.0f;
        return;
    }
    if (raptor(d)) {
        if (prey && !raptor_prey(d, prey, a, c)) clear_target(a), prey = NULL;
        if (!prey && a->hunger > 0.5f) { // la presa chica mas cercana que ve
            float best = d->sense;
            for (int k = 0; k < n; k++) {
                if (k == i || !raptor_prey(d, &all[k], a, c)) continue;
                float dd = adist(a, &all[k]);
                if (dd < best) best = dd, a->tkind = TGT_ANIMAL, a->target = k, prey = &all[k];
            }
        }
        if (prey) {
            float dist = adist(a, prey);
            a->yaw = atan2f(prey->x - a->x, prey->z - a->z);
            if (dist > 3.0f && a->mode != MODE_CHASE) { // la sobrevuela alto, sin que la note
                a->mode = MODE_STALK;
                move_towards(a, prey->x, prey->z, d->speed * 0.6f, dt);
                if (dist < 6.0f && a->alt > RAPTOR_HIGH - 4.0f) a->mode = MODE_CHASE; // encima: picado
                return;
            }
            a->mode = MODE_CHASE; // en picado: cae casi vertical y sigue a la presa
            move_towards(a, prey->x, prey->z, d->speed, dt);
            if (dist > 12.0f) a->mode = MODE_STALK; // se le escapo: vuelve a subir
            if (dist <= d->reach + 0.5f && a->alt < 1.5f) { // la arrebata del suelo
                int t = a->target;
                animal_hurt(all, n, t, rng, 1000.0f, d->wound, PART_RANDOM, false, -1);
                push(ev, FEV_KILL, i, t, 0.0f, d->wound);
                a->mode = MODE_EAT;
                a->timer = EAT_SECONDS;
                a->hunger = 0.0f;
            }
            return;
        }
    } else {
        // Cuervo: un cadaver cerca (que no se lleve otra ave), o un herido al que rondar.
        if (!prey || prey->state != ANIMAL_DEAD || prey->eaten >= 1.0f || prey->alt > 0.3f) {
            clear_target(a), prey = NULL;
            if (a->hunger > 0.3f) {
                float best = CARRION_RANGE;
                for (int k = 0; k < n; k++) {
                    const Animal *o = &all[k];
                    if (!o->used || o->state != ANIMAL_DEAD || o->eaten >= 1.0f || o->alt > 0.3f) continue;
                    float dd = adist(a, o);
                    if (dd < best && nearest_human(c, o->x, o->z, BIRD_SPOOK * 1.5f, false, NULL) < 0)
                        best = dd, a->tkind = TGT_ANIMAL, a->target = k, prey = &all[k];
                }
            }
        }
        if (prey) {
            float dist = adist(a, prey);
            a->mode = MODE_STALK;
            move_towards(a, prey->x + 0.6f, prey->z, d->speed * 0.7f, dt);
            if (dist < 1.2f) a->mode = MODE_EAT, a->timer = EAT_SECONDS * 1.5f;
            return;
        }
        // Rondar a un herido: una persona malherida o un animal debil, en circulos y sin bajar.
        float hx = 0.0f, hz = 0.0f, best = 70.0f;
        bool found = false;
        for (int h = 0; h < c->human_count; h++) {
            const FaunaHuman *hu = &c->humans[h];
            float dd = dist_xz(a->x, a->z, hu->x, hu->z);
            if ((hu->hurt || hu->down) && dd < best) best = dd, hx = hu->x, hz = hu->z, found = true;
        }
        for (int k = 0; k < n && !found; k++) {
            const Animal *o = &all[k];
            if (k == i || !alive(o) || SPECIES[o->species].flier || o->h.hp > 0.5f * o->h.hp_max) continue;
            float dd = adist(a, o);
            if (dd < best) best = dd, hx = o->x, hz = o->z, found = true;
        }
        if (found) {
            float ang = a->clock * 0.6f + (float)i * 1.3f, r = 7.0f + (float)(i % 3);
            a->mode = MODE_STALK; // acecha desde arriba
            move_towards(a, hx + cosf(ang) * r, hz + sinf(ang) * r, d->speed * 0.6f, dt);
            return;
        }
    }
    a->mode = MODE_GRAZE;
    clear_target(a);
    if (!keep_with_group(a, i, all, n, dt)) wander(a, c, rng, 30.0f, dt);
}

// El tiempo duro (FaunaCtx.harsh): los animales de tierra buscan un refugio (cueva, roca o arbol) y esperan alli a que
// pase. Mientras dura, dejan la caza, la ronda y la huida. Los de la tribu se guarecen solo si andan lejos del jugador
// (cerca de el lo siguen). true mientras se ocupa de guarecerse.
static bool seek_shelter(Animal *a, const FaunaCtx *c, float dt) {
    const SpeciesDef *d = &SPECIES[a->species];
    bool wild = a->state == ANIMAL_WILD;
    if ((!wild && !animal_domestic(a)) || !walks_on_land(d)) return false;
    if (!c->harsh || (!wild && dist_xz(a->x, a->z, c->px, c->pz) < FOLLOW_RANGE)) {
        if (a->mode == MODE_SHELTER) a->mode = MODE_GRAZE, a->timer = 0.0f;
        return false;
    }
    if (a->mode == MODE_GRAPPLE || a->mode == MODE_LUNGE) return false; // ya tiene a alguien agarrado
    if (a->mode != MODE_SHELTER) {
        a->timer -= dt; // no busca un refugio en cada cuadro si no hay
        if (a->timer > 0.0f) return false;
        float sx, sz;
        if (!c->shelter || !c->shelter(c->water_ud, a->x, a->z, ANIMAL_SHELTER_RANGE, &sx, &sz)) {
            a->timer = 2.5f;
            return false;
        }
        a->tx = sx, a->tz = sz;
        a->mode = MODE_SHELTER;
        a->timer = 0.0f;
        a->alert = 0.0f;
        clear_target(a);
    }
    if (dist_xz(a->x, a->z, a->tx, a->tz) > 0.6f) { // al refugio, al paso vivo
        move_towards(a, a->tx, a->tz, fmaxf(d->walk, run_speed(a) * 0.65f), dt);
    } else {
        a->speed = 0.0f; // guarecido, quieto
    }
    return true;
}

// La manada ronda: el de menor indice del grupo elige el rumbo (a 25-110 m de donde esta, fuera de lo quemado) y los
// demas lo siguen a un lado; cada 14-24 s cambian de rumbo, asi la manada recorre el mundo junta en vez de quedarse
// alrededor de su casa.
static void roam_pack(Animal *a, int i, const Animal *all, const FaunaCtx *c, Rng *rng, float dt) {
    const SpeciesDef *d = &SPECIES[a->species];
    bool leader = true;
    const Animal *L = NULL;
    for (int k = 0; k < i; k++) {
        const Animal *o = &all[k];
        if (!alive(o) || o->state != ANIMAL_WILD || o->group != a->group) continue;
        leader = false, L = o;
        break;
    }
    if (leader) {
        a->timer -= dt;
        if (a->timer <= 0.0f || dist_xz(a->x, a->z, a->tx, a->tz) < 1.5f) {
            for (int k = 0; k < 4; k++) {
                float ang = rng_float(rng) * 6.2831853f, r = 25.0f + rng_float(rng) * (ANIMAL_PACK_ROAM - 25.0f);
                a->tx = a->x + cosf(ang) * r, a->tz = a->z + sinf(ang) * r;
                if (!avoids_burnt(a, c) || c->burnt(c->water_ud, a->tx, a->tz) <= FAUNA_BURNT_AVOID) break;
            }
            if (avoids_burnt(a, c) && c->burnt(c->water_ud, a->tx, a->tz) > FAUNA_BURNT_AVOID) a->tx = a->x, a->tz = a->z;
            a->timer = 14.0f + rng_float(rng) * 10.0f;
        }
        move_towards(a, a->tx, a->tz, d->walk, dt);
        return;
    }
    if (!L) { // sin lider a la vista: como cualquiera
        wander(a, c, rng, ANIMAL_PACK_ROAM, dt);
        return;
    }
    float ang = 1.0f + (float)(i % 6) * 1.047f;
    float gx = L->tx + cosf(ang) * 2.2f, gz = L->tz + sinf(ang) * 2.2f;
    if (dist_xz(a->x, a->z, gx, gz) > 1.0f) move_towards(a, gx, gz, d->walk * 1.15f, dt);
    else a->yaw = atan2f(L->x - a->x, L->z - a->z);
}

static void update_wild(Animal *a, int i, Animal *all, int n, const FaunaCtx *c, Rng *rng, float dt, FaunaEvents *ev) {
    const SpeciesDef *d = &SPECIES[a->species];
    bool critical = a->h.hp < CRITICAL * a->h.hp_max;
    a->fleeing = false;
    int handler = canid_handler(c, a);
    // El tiempo duro: a buscar refugio (cueva, roca o arbol) y esperar alli.
    if (seek_shelter(a, c, dt)) return;

    // Presas (y monturas salvajes): huyen de lo que notan, salvo las que se defienden.
    bool defending = d->defends && a->tkind == TGT_HUMAN && target_valid(a, all, n, c, d->sense);
    if (species_is_prey(a->species) && !defending) {
        float fx, fz;
        if (prey_threat(a, i, all, n, c, &fx, &fz)) {
            if (a->alert <= 0.0f) alarm_group(all, n, i, fx, fz, ev);
            a->alert = fmaxf(a->alert, 5.0f);
            a->flee_x = fx, a->flee_z = fz;
        }
        if (a->alert > 0.0f) {
            a->mode = MODE_FLEE;
            a->fleeing = true;
            if (d->aquatic && c->water_depth) flee_to_water(a, c, dt);
            else move_away(a, a->flee_x, a->flee_z, run_speed(a), dt);
            return;
        }
        if (seek_drink(a, c, dt)) return;
        a->mode = MODE_GRAZE;
        clear_target(a);
        if (!keep_with_group(a, i, all, n, dt)) wander(a, c, rng, WANDER_RADIUS, dt);
        start_rivalry(a, i, all, n);
        return;
    }

    if (d->flier) { // aves: su propia conducta (nunca contra las personas)
        update_wild_bird(a, i, all, n, c, rng, dt, ev);
        return;
    }
    // Cazadores, hostiles y defensores.
    if (critical && d->cls != CLASS_MOUNT && d->cls != CLASS_LIVESTOCK) {
        // Vida critica: ahora si, huye.
        if (a->tkind != TGT_NONE && target_valid(a, all, n, c, 1e6f)) target_pos(a, all, c, &a->flee_x, &a->flee_z);
        a->mode = MODE_FLEE;
        a->fleeing = true;
        move_away(a, a->flee_x, a->flee_z, run_speed(a), dt);
        return;
    }
    if (a->alert > 0.0f && a->mode != MODE_CHASE) { // perdio una pelea de rivales
        a->fleeing = true;
        move_away(a, a->flee_x, a->flee_z, run_speed(a), dt);
        return;
    }
    if (a->mode == MODE_RIVAL) {
        rivalry(a, i, all, n, rng, dt, ev);
        return;
    }
    if (a->mode == MODE_EAT) {
        a->timer -= dt;
        // Si alguien se acerca mientras come, lo defiende.
        float dh;
        int h = nearest_human(c, a->x, a->z, human_aggro(d) * 0.5f, true, &dh);
        if (h >= 0) {
            a->tkind = TGT_HUMAN, a->target = h, a->mode = MODE_CHASE;
        } else {
            if (a->tkind == TGT_ANIMAL && a->target >= 0 && a->target < n && all[a->target].used)
                all[a->target].eaten = fminf(1.0f, all[a->target].eaten + dt / 60.0f);
            if (a->timer <= 0.0f) a->mode = MODE_GRAZE, clear_target(a);
            return;
        }
    }
    if (!target_valid(a, all, n, c, d->sense) || (a->tkind == TGT_HUMAN && spares_human(c, handler, a->target))) {
        if (a->mode == MODE_GRAPPLE || a->mode == MODE_LUNGE || a->mode == MODE_CHARGE) a->mode = MODE_GRAZE;
        clear_target(a);
    }
    // El carroñero con hambre y sin presa: a los caidos de las tierras quemadas, a comer (como de una presa).
    float cx, cz;
    if (a->tkind == TGT_NONE && species_carrion(a->species) && a->hunger > FAUNA_CARRION_HUNGER && c->carrion &&
        c->carrion(c->water_ud, a->x, a->z, FAUNA_CARRION_RANGE, &cx, &cz)) {
        a->mode = MODE_STALK;
        move_towards(a, cx, cz, d->walk * 1.5f, dt);
        if (dist_xz(a->x, a->z, cx, cz) < 1.5f) a->mode = MODE_EAT, a->timer = EAT_SECONDS, a->hunger = 0.0f;
        return;
    }
    if (a->tkind != TGT_NONE && d->leash > 0.0f) { // no se aleja de su guarida
        float tx, tz;
        target_pos(a, all, c, &tx, &tz);
        if (dist_xz(tx, tz, a->home_x, a->home_z) > d->leash * 1.3f) clear_target(a), a->timer = 0.0f;
    }
    if (a->tkind == TGT_NONE) pick_target(a, i, all, n, c);
    if (a->tkind != TGT_NONE) {
        hunt(a, i, all, n, c, rng, dt, ev);
        return;
    }
    if (seek_drink(a, c, dt)) return;
    // Canidos: con un comandante enemigo cerca lo escoltan (su ronda) hasta que ven a quien atacar. Los salvajes
    // (ferales) no duermen: rondan y cazan en manada (wander, mas abajo); los solitarios se quedan en su territorio.
    if (species_canid(a->species) && a->state == ANIMAL_WILD && handler >= 0) {
        const FaunaHuman *h = &c->humans[handler];
        float ang = 0.6f + (float)(i % 6) * 1.047f;
        float px = h->x + cosf(ang) * 2.2f, pz = h->z + sinf(ang) * 2.2f;
        float dd = dist_xz(a->x, a->z, h->x, h->z);
        a->mode = MODE_ESCORT;
        if (dd > 2.6f) {
            float sp = dd > 10.0f ? run_speed(a) : d->walk * 2.4f;
            move_towards(a, px, pz, sp, dt);
        } else {
            a->yaw = atan2f(h->x - a->x, h->z - a->z);
        }
        return;
    }
    a->mode = MODE_GRAZE;
    float radius = d->leash > 0.0f ? d->leash * 0.5f : d->flier ? 30.0f : species_pack_hunter(a->species) ? ANIMAL_PACK_ROAM : WANDER_RADIUS;
    if (species_pack_hunter(a->species) && a->group >= 0) roam_pack(a, i, all, c, rng, dt);
    else if (!keep_with_group(a, i, all, n, dt)) wander(a, c, rng, radius, dt);
    start_rivalry(a, i, all, n);
}

// El encerrado (v0.22.0): afuera de su corral todavia, va a la tranquera y entra; adentro, pasta y da vueltas sin llegar a
// la cerca (pen_keep lo deja adentro). Ni sigue al jugador, ni huye, ni caza.
static void pen_step(Animal *a, const AnimalPen *p, const FaunaCtx *c, Rng *rng, float dt) {
    const SpeciesDef *d = &SPECIES[a->species];
    float u, v;
    pen_local(p, a->x, a->z, &u, &v);
    a->alert = 0.0f;
    clear_target(a);
    if (fabsf(u) > p->hl - PEN_MARGIN || fabsf(v) > p->hw - PEN_MARGIN) {
        // Adentro (pegado a la cerca) o en la boca de la tranquera, derecho a ella: al medio. Afuera, a la tranquera,
        // rodeando la cerca: de atras, primero a un costado; del costado, a la esquina de adelante; de adelante, a 2 m de
        // la boca, derecho a ella.
        bool inside = fabsf(u) < p->hl && fabsf(v) < p->hw, mouth = fabsf(v) < 0.4f && u > 0.0f && u < p->hl + 2.5f;
        float side = v < 0.0f ? -1.0f : 1.0f, tu = 0.0f, tv = 0.0f, tx, tz;
        if (!inside && !mouth) {
            if (u >= p->hl) tu = p->hl + 2.0f;
            else if (fabsf(v) >= p->hw) tu = p->hl + 2.0f, tv = side * (p->hw + 2.0f);
            else tu = u, tv = side * (p->hw + 2.0f);
        }
        pen_world(p, tu, tv, &tx, &tz);
        a->mode = MODE_FOLLOW;
        move_towards(a, tx, tz, d->walk * 2.0f, dt);
        return;
    }
    a->mode = MODE_GRAZE;
    wander(a, c, rng, fmaxf(0.5f, fminf(p->hl, p->hw) - PEN_MARGIN - 0.8f), dt);
}

// Despues de moverse: el que estaba adentro de su corral no sale (se queda junto a la cerca). Sin su corral (lo
// desarmaron), deja de estar encerrado.
static void pen_keep(Animal *a, const FaunaCtx *c, float x0, float z0) {
    int k = c->pens ? animal_pen_at(c->pens, c->pen_count, a->home_x, a->home_z, 0.0f) : -1;
    if (k < 0) {
        a->penned = false;
        return;
    }
    const AnimalPen *p = &c->pens[k];
    float u0, v0, u, v;
    pen_local(p, x0, z0, &u0, &v0);
    if (fabsf(u0) > p->hl - PEN_MARGIN + 0.05f || fabsf(v0) > p->hw - PEN_MARGIN + 0.05f) return; // todavia entrando
    pen_local(p, a->x, a->z, &u, &v);
    u = fmaxf(-(p->hl - PEN_MARGIN), fminf(p->hl - PEN_MARGIN, u)), v = fmaxf(-(p->hw - PEN_MARGIN), fminf(p->hw - PEN_MARGIN, v));
    pen_world(p, u, v, &a->x, &a->z);
}

// El peligro para el que duerme junto a su cuenco: una persona enemiga o una fiera salvaje a menos de su sentido
// (sense) por ANIMAL_SLEEP_SENSE; a la persona que acecha, a menos de la mitad (0,45) de eso.
static bool sleeper_danger(const Animal *a, int i, const Animal *all, int n, const FaunaCtx *c, float sense) {
    float r = sense * ANIMAL_SLEEP_SENSE;
    for (int h = 0; h < c->human_count; h++) {
        const FaunaHuman *hu = &c->humans[h];
        if (hu->enemy && !hu->down && dist_xz(a->x, a->z, hu->x, hu->z) < (hu->sneaking ? r * 0.45f : r)) return true;
    }
    for (int k = 0; k < n; k++) {
        const Animal *o = &all[k];
        if (k != i && alive(o) && o->state == ANIMAL_WILD && SPECIES[o->species].hunt_max > 0.0f && adist(a, o) < r) return true;
    }
    return false;
}

static void update_tamed(Animal *a, int i, Animal *all, int n, const FaunaCtx *c, Rng *rng, float dt, FaunaEvents *ev) {
    const SpeciesDef *d = &SPECIES[a->species];
    a->fleeing = false;
    int pen = a->penned && c->pens ? animal_pen_at(c->pens, c->pen_count, a->home_x, a->home_z, 0.0f) : -1;
    if (pen >= 0) {
        pen_step(a, &c->pens[pen], c, rng, dt);
        return;
    }
    // El tiempo duro: si andan lejos del jugador, tambien se guarecen (cueva, roca o arbol).
    if (seek_shelter(a, c, dt)) return;
    // Las presas domadas (monturas, ganado) tambien huyen de los cazadores.
    if (species_is_prey(a->species) && !d->defends) {
        float fx, fz;
        if (prey_threat(a, i, all, n, c, &fx, &fz)) a->alert = fmaxf(a->alert, 4.0f), a->flee_x = fx, a->flee_z = fz;
        if (a->alert > 0.0f) {
            a->mode = MODE_FLEE;
            a->fleeing = true;
            move_away(a, a->flee_x, a->flee_z, run_speed(a), dt);
            return;
        }
    }
    float dp = dist_xz(a->x, a->z, c->px, c->pz);
    // Cazadores domados: defienden al jugador de las fieras y cazan liebres a su lado.
    if (d->hunt_max > 0.0f) {
        // Los cazadores y guardianes de la tribu (canidos domesticados y fieras domadas de tierra) duermen de dia junto
        // a su cuenco, lejos del jugador. Los despiertan la noche, el tiempo duro, el hambre, una herida o el peligro (una
        // persona enemiga o una fiera a menos de su sentido dormido: sleeper_danger).
        if (animal_sleeps_at_bowl(a) && dp >= FOLLOW_RANGE) {
            bool rest = !c->night && !c->harsh && a->hunger <= 0.5f && a->alert <= 0.0f && a->hit_anim <= 0.0f &&
                        !sleeper_danger(a, i, all, n, c, 14.0f);
            if (a->mode == MODE_SLEEP) {
                if (rest) {
                    a->speed = 0.0f;
                    return;
                }
                a->mode = MODE_GRAZE;
                a->timer = 0.0f;
            } else if (rest && a->tkind == TGT_NONE) {
                a->mode = MODE_SLEEP;
                a->tx = a->x, a->tz = a->z;
                a->speed = 0.0f;
                return;
            }
        }
        if (!target_valid(a, all, n, c, 14.0f) || (a->tkind == TGT_HUMAN && !c->humans[a->target].enemy)) clear_target(a);
        if (a->tkind == TGT_NONE && dp < 25.0f) {
            float best = 14.0f;
            for (int h = 0; h < c->human_count; h++) { // enemigos de la tribu cerca del jugador
                const FaunaHuman *hu = &c->humans[h];
                float dd = dist_xz(hu->x, hu->z, c->px, c->pz);
                if (hu->enemy && !hu->down && dd < best) best = dd, a->tkind = TGT_HUMAN, a->target = h;
            }
            for (int k = 0; k < n; k++) {
                const Animal *o = &all[k];
                if (k == i || !alive(o) || o->state != ANIMAL_WILD) continue;
                const SpeciesDef *od = &SPECIES[o->species];
                bool threat = od->cls == CLASS_HOSTILE || od->cls == CLASS_TAMEABLE;
                // Con hambre cazan cualquier presa de su talla; si no, solo liebres para la tribu.
                bool game = od->size <= d->hunt_max && species_is_prey(o->species) && (o->species == SPECIES_HARE || a->hunger > 0.6f);
                if (!threat && !game) continue;
                float dd = dist_xz(o->x, o->z, game && a->hunger > 0.6f ? a->x : c->px, game && a->hunger > 0.6f ? a->z : c->pz);
                if (dd < best) best = dd, a->tkind = TGT_ANIMAL, a->target = k;
            }
        }
        if (a->tkind != TGT_NONE && d->damage > 0.0f) {
            float hunger0 = a->hunger; // el golpe que mata la deja en 0: miramos antes
            hunt(a, i, all, n, c, rng, dt, ev);
            if (a->mode == MODE_EAT && hunger0 <= 0.6f) a->mode = MODE_FOLLOW, clear_target(a); // sin hambre: la presa es para la tribu
            return;
        }
    }
    // Cuervo domado: vuela en circulos por delante del jugador (explora).
    if (a->species == SPECIES_RAVEN) {
        float ang = a->clock * 0.35f;
        move_towards(a, c->px + cosf(ang) * 22.0f, c->pz + sinf(ang) * 22.0f, d->speed, dt);
        a->mode = MODE_FOLLOW;
        return;
    }
    // Ganado: pastoreo. Sigue al jugador que camina cerca; si se aleja, se queda donde lo dejo.
    if (d->cls == CLASS_LIVESTOCK) {
        bool lead = c->player_moving || c->caravan; // en marcha, el rebaño va con la tribu aunque el jugador pare
        if (a->mode == MODE_FOLLOW && (dp > (c->caravan ? CARAVAN_LOSE : HERD_LOSE) || !lead)) {
            a->mode = MODE_GRAZE;
            a->home_x = a->tx = a->x;
            a->home_z = a->tz = a->z;
        }
        if (dp < (c->caravan ? CARAVAN_RANGE : HERD_RANGE) && lead) a->mode = MODE_FOLLOW;
        if (a->mode == MODE_FOLLOW) {
            float gap = 3.0f + (float)(i % 4);
            if (dp > gap) {
                float ang = (float)i * 2.4f; // cada uno a un lado: rebaño suelto
                move_towards(a, c->px + cosf(ang) * gap * 0.6f, c->pz + sinf(ang) * gap * 0.6f, d->walk * 2.8f, dt);
            }
            return;
        }
        if (!keep_with_group(a, i, all, n, dt)) wander(a, c, rng, 10.0f, dt);
        return;
    }
    // Domados: siguen al jugador si esta cerca (en marcha, desde mas lejos); si no, pastan en el campamento.
    if (dp > FOLLOW_GAP && dp < (c->caravan ? CARAVAN_RANGE : FOLLOW_RANGE)) {
        a->mode = MODE_FOLLOW;
        float dx = a->x - c->px, dz = a->z - c->pz;
        move_towards(a, c->px + dx / dp * FOLLOW_GAP, c->pz + dz / dp * FOLLOW_GAP, d->speed * 0.6f, dt);
        return;
    }
    a->mode = MODE_GRAZE;
    if (dp >= FOLLOW_RANGE) wander(a, c, rng, WANDER_RADIUS, dt);
}

static void update_bird_alt(Animal *a, float dt) {
    const SpeciesDef *d = &SPECIES[a->species];
    if (!d->flier) return;
    float want;
    if (a->state == ANIMAL_DEAD) want = 0.0f;
    else if (a->state == ANIMAL_BOUND) want = 0.3f;
    else if (a->state == ANIMAL_WILD && d->hunt_max > 0.0f && a->mode == MODE_EAT) want = 10.0f; // se lleva la presa
    else if (a->state == ANIMAL_WILD && d->hunt_max > 0.0f && a->mode == MODE_STALK) want = RAPTOR_HIGH;
    else if (a->state == ANIMAL_WILD && a->mode == MODE_STALK) want = 6.0f; // el cuervo ronda bajo
    else if (a->mode == MODE_CHASE || a->mode == MODE_EAT) want = a->mode == MODE_EAT ? 0.2f : 0.6f; // en picado
    else if (a->state != ANIMAL_WILD) want = a->species == SPECIES_RAVEN ? 12.0f : 4.0f;
    else want = 9.0f + 3.0f * sinf(a->clock * 0.5f);
    // El picado de las rapaces: casi en caida libre.
    float rate = a->mode == MODE_CHASE ? (d->hunt_max > 0.0f && a->state == ANIMAL_WILD ? 24.0f : 9.0f) : a->mode == MODE_EAT ? 3.0f : 4.0f;
    a->alt += fmaxf(-rate * dt, fminf(rate * dt, want - a->alt));
}

void fauna_update(Animal *all, int n, const FaunaCtx *c, Rng *rng, float dt, FaunaEvents *ev) {
    fauna_update_each(all, n, c, NULL, rng, dt, ev);
}

void fauna_update_each(Animal *all, int n, const FaunaCtx *c, void (*current)(void *ud, int i), Rng *rng, float dt,
                       FaunaEvents *ev) {
    for (int i = 0; i < n; i++) {
        Animal *a = &all[i];
        if (!a->used) continue;
        if (current) current(c ? c->water_ud : NULL, i);
        if (a->sex == SEX_UNSET) animal_roll_traits(a, (uint32_t)i * 2654435761u ^ (uint32_t)(a->x * 13.0f) ^ ((uint32_t)a->species << 20)); // partidas viejas
        a->clock += dt;
        a->cooldown = fmaxf(0.0f, a->cooldown - dt);
        a->attack_anim = fmaxf(0.0f, a->attack_anim - dt);
        a->hit_anim = fmaxf(0.0f, a->hit_anim - dt);
        a->alert = fmaxf(0.0f, a->alert - dt);
        a->fear_humans = fmaxf(0.0f, a->fear_humans - dt);
        a->rival_timer -= dt;
        if (a->rival_timer < -1000.0f) a->rival_timer = -1000.0f;
        if (a->state == ANIMAL_DEAD) {
            if (a->fleeing && a->corpse <= 0.0f) push(ev, FEV_DEATH_HOWL, i, -1, 0.0f, WOUND_BITE); // murio dormido: aulla
            a->corpse += dt;
            update_bird_alt(a, dt);
            bool carried = false; // en las garras de una rapaz: la mueve ella
            for (int k = 0; k < n && !carried && a->alt > 0.0f; k++)
                carried = all[k].used && all[k].mode == MODE_EAT && all[k].tkind == TGT_ANIMAL && all[k].target == i && SPECIES[all[k].species].flier;
            if (!carried && !SPECIES[a->species].flier) a->alt = fmaxf(0.0f, a->alt - 9.0f * dt); // la solto: cae
            continue;
        }
        health_update(&a->h, rng, dt, a->mode == MODE_GRAZE || a->mode == MODE_SLEEP, 0.0f);
        if (a->h.down || a->h.dead) {
            a->ridden = false;
            die(a, false);
            continue;
        }
        a->weakened = a->h.hp < WEAK * a->h.hp_max;
        float hunger0 = a->hunger;
        a->hunger += dt * HUNGER_RATE;
        const SpeciesDef *d = &SPECIES[a->species];
        if (animal_domestic(a)) {
            // Los herbivoros de la tribu pastan solos si hay pasto (quietos o al paso).
            if (d->hunt_max <= 0.0f && c->grass && !a->ridden && a->mode != MODE_FLEE && a->speed < d->walk * 1.5f)
                a->hunger = fmaxf(0.0f, a->hunger - dt * HUNGER_RATE * 4.0f);
            if (hunger0 < 1.0f && a->hunger >= 1.0f) push(ev, FEV_HUNGRY, i, -1, 0.0f, WOUND_BRUISE);
            if (a->hunger > 1.0f) a->h.hp = fmaxf(a->h.hp_max * 0.15f, a->h.hp - dt * 0.12f); // pasa hambre: adelgaza
            // Sed: junto al agua beben solos; con mucha sed adelgazan y al final se van.
            float thirst0 = a->thirst;
            a->thirst += dt * THIRST_ANIMAL_RATE;
            if (a->penned || water_near(c, a->x, a->z)) a->thirst = fmaxf(0.0f, a->thirst - dt * THIRST_ANIMAL_RATE * 30.0f); // o el bebedero
            if (thirst0 < 1.0f && a->thirst >= 1.0f) push(ev, FEV_THIRSTY, i, -1, 0.0f, WOUND_BRUISE);
            if (a->thirst > 1.0f) a->h.hp = fmaxf(a->h.hp_max * 0.15f, a->h.hp - dt * 0.12f);
            bool parched = a->thirst > 2.0f;
            if ((a->hunger > 2.0f || parched) && !a->ridden) { // abandona a la tribu (y salta la cerca)
                a->state = ANIMAL_WILD;
                a->penned = false;
                a->mode = MODE_GRAZE;
                a->group = -1;
                a->home_x = a->tx = a->x;
                a->home_z = a->tz = a->z;
                a->hunger = 0.6f;
                a->thirst = 0.0f;
                clear_target(a);
                push(ev, parched ? FEV_PARCHED : FEV_STARVED, i, -1, 0.0f, WOUND_BRUISE);
            }
        }
        else if (walks_on_land(d) && c->water_depth) { // los salvajes de tierra tambien tienen sed
            a->thirst = fminf(1.5f, a->thirst + dt * THIRST_ANIMAL_RATE);
            if (a->mode != MODE_DRINK && water_near(c, a->x, a->z)) a->thirst = fmaxf(0.0f, a->thirst - dt * THIRST_ANIMAL_RATE * 30.0f);
        }
        if (a->ridden) continue; // lo mueve el jinete (y fija su velocidad)
        if (sunk_step(a, i, dt, ev)) continue; // en el agua helada
        float x0 = a->x, z0 = a->z;
        switch (a->state) {
        case ANIMAL_BOUND:
            a->mode = MODE_GRAZE;
            a->bound_timer -= dt;
            a->yaw += sinf(a->clock * 7.0f) * dt * 2.0f; // forcejea
            if (a->bound_timer <= 0.0f) {
                a->state = ANIMAL_WILD;
                push(ev, FEV_BREAK_FREE, i, -1, 0.0f, WOUND_BRUISE);
            }
            break;
        case ANIMAL_TAMED:
        case ANIMAL_SADDLED: update_tamed(a, i, all, n, c, rng, dt, ev); break;
        default: update_wild(a, i, all, n, c, rng, dt, ev); break;
        }
        if (a->mode == MODE_GRAPPLE) {
            a->speed = 0.0f; // lo lleva la persona agarrada; el animal no camina
        } else {
            if (a->state != ANIMAL_BOUND) water_step(a, c, x0, z0);
            if (a->penned) pen_keep(a, c, x0, z0);
            a->speed = dt > 0.0f ? dist_xz(a->x, a->z, x0, z0) / dt : 0.0f;
            ice_roll(a, i, c, rng, dt, ev);
        }
        if (a->speed > d->walk * 2.5f) a->stamina = fmaxf(0.0f, a->stamina - tire_rate(d) * dt);
        else a->stamina = fminf(1.0f, a->stamina + dt / 20.0f);
        update_bird_alt(a, dt);
    }
    if (current) current(c ? c->water_ud : NULL, -1);
}

void animal_update(Animal *a, float dt, float px, float pz, Rng *rng) {
    FaunaHuman h = { px, pz, false, false, false, false, false };
    FaunaCtx c = { &h, 1, px, pz, false, 0.0f, 0.0f, false, NULL, NULL, false, false, NULL, NULL, NULL, NULL, 0, false, NULL };
    fauna_update(a, 1, &c, rng, dt, NULL);
}

// ------------------------------------------------------------------ tribu
TameResult animal_lasso(Animal *a, Rng *rng, float bonus, float camp_x, float camp_z) {
    const SpeciesDef *d = &SPECIES[a->species];
    if (!alive(a)) return TAME_NEVER;
    if (a->state != ANIMAL_WILD) return TAME_ALREADY;
    if (d->cls == CLASS_HOSTILE || d->cls == CLASS_PREY) return TAME_NEVER;
    if (d->cls == CLASS_TAMEABLE) {
        // Depredador: solo se deja atar si esta debilitado.
        if (a->h.hp >= WEAK * a->h.hp_max) return TAME_TOO_STRONG;
        if (rng_float(rng) >= 0.75f + bonus) return TAME_FAILED;
        a->state = ANIMAL_BOUND;
        a->bound_timer = BOUND_SECONDS;
        health_treat(&a->h); // atado y quieto deja de sangrar
        a->fleeing = false;
        clear_target(a);
        return TAME_OK;
    }
    if (rng_float(rng) >= d->tame_chance + bonus) {
        a->alert = 6.0f; // se asusta y huye un rato
        return TAME_FAILED;
    }
    a->state = ANIMAL_TAMED;
    a->fleeing = false;
    a->alert = a->fear_humans = 0.0f;
    a->home_x = a->tx = camp_x; // su territorio pasa a ser el campamento
    a->home_z = a->tz = camp_z;
    a->group = -1;
    return TAME_OK;
}

bool animal_try_tame(Animal *a, Rng *rng, float bonus, float camp_x, float camp_z) {
    return animal_lasso(a, rng, bonus, camp_x, camp_z) == TAME_OK;
}

bool animal_domestic(const Animal *a) { return a->used && (a->state == ANIMAL_TAMED || a->state == ANIMAL_SADDLED); }

bool animal_sleeps_at_bowl(const Animal *a) {
    if (!a || !animal_domestic(a)) return false;
    const SpeciesDef *d = &SPECIES[a->species];
    return !d->flier && d->hunt_max > 0.0f; // canidos domesticados y fieras domadas de tierra (no aves ni ganado)
}

bool species_eats_meat(Species s) { return s >= 0 && s < SPECIES_COUNT && SPECIES[s].hunt_max > 0.0f; }

bool animal_feed_tamed(Animal *a, bool meat) {
    if (!animal_domestic(a) || a->hunger < 0.2f || meat != species_eats_meat(a->species)) return false;
    a->hunger = 0.0f;
    return true;
}

bool animal_give_water(Animal *a) {
    if (!animal_domestic(a) || a->thirst < 0.2f) return false;
    a->thirst = 0.0f;
    return true;
}

// Agua a unos pasos (beben solos).
static bool water_near(const FaunaCtx *c, float x, float z) {
    if (!c->water_depth) return false;
    static const float off[5][2] = { { 0, 0 }, { 3, 0 }, { -3, 0 }, { 0, 3 }, { 0, -3 } };
    for (int k = 0; k < 5; k++)
        if (c->water_depth(c->water_ud, x + off[k][0], z + off[k][1]) > 0.0f) return true;
    return false;
}

bool animal_feed(Animal *a, float camp_x, float camp_z) {
    if (a->state != ANIMAL_BOUND) return false;
    a->state = ANIMAL_TAMED;
    a->mode = MODE_FOLLOW;
    a->hunger = 0.0f;
    a->group = -1;
    a->alert = a->fear_humans = 0.0f;
    a->home_x = a->tx = camp_x;
    a->home_z = a->tz = camp_z;
    clear_target(a);
    return true;
}

// Al corral (v0.22.0): el manso o ensillado que no lleva jinete queda encerrado, con el centro del corral por casa (asi se
// lo vuelve a encontrar aunque cambie el orden de los props). Entra solo por la tranquera (pen_step).
bool animal_pen_in(Animal *a, const AnimalPen *pen) {
    if ((a->state != ANIMAL_TAMED && a->state != ANIMAL_SADDLED) || a->ridden || !alive(a)) return false;
    a->penned = true;
    a->home_x = a->tx = pen->x;
    a->home_z = a->tz = pen->z;
    a->mode = MODE_GRAZE;
    a->alert = 0.0f;
    clear_target(a);
    return true;
}

// Fuera del corral: vuelve a seguir al jugador, con la casa en el campamento.
void animal_pen_out(Animal *a, float home_x, float home_z) {
    a->penned = false;
    a->home_x = a->tx = home_x;
    a->home_z = a->tz = home_z;
    a->mode = MODE_FOLLOW;
    clear_target(a);
}

bool animal_saddle(Animal *a) {
    if (a->state != ANIMAL_TAMED || !SPECIES[a->species].rideable || !animal_adult(a)) return false; // el potro, todavia no
    a->state = ANIMAL_SADDLED;
    return true;
}

bool animal_can_ride(const Animal *a) { return a->used && a->state == ANIMAL_SADDLED && animal_adult(a); }

int animal_milk(Animal *a) {
    const SpeciesDef *d = &SPECIES[a->species];
    if (!alive(a) || a->state == ANIMAL_WILD || a->state == ANIMAL_BOUND || d->milk <= 0 || a->milked || !animal_adult(a)) return 0;
    a->milked = true;
    return d->milk;
}

bool animal_slaughter(Animal *a) {
    if (!alive(a) || a->ridden || SPECIES[a->species].cls != CLASS_LIVESTOCK || a->state != ANIMAL_TAMED) return false;
    die(a, true);
    return true;
}

bool animal_butcher(Animal *a, int *meat, int *hide) {
    const SpeciesDef *d = &SPECIES[a->species];
    if (!a->used || a->state != ANIMAL_DEAD || a->butchered) return false;
    a->butchered = true;
    if (meat) *meat = (int)floorf((float)d->meat * (1.0f - a->eaten) + 0.5f);
    if (hide) *hide = a->eaten < 0.5f ? d->hide : 0;
    return true;
}

void animal_new_day(Animal *a) { a->milked = false; }

// ------------------------------------------------------------------ cria
bool species_breeds(Species s) {
    if (s < 0 || s >= SPECIES_COUNT || s == SPECIES_MULE || s == SPECIES_ELEPHANT) return false; // la mula no se cria
    return SPECIES[s].cls == CLASS_MOUNT || SPECIES[s].cls == CLASS_LIVESTOCK;
}

bool animal_adult(const Animal *a) { return a->foal <= 0.0f; }

static float trait_clamp(float v) { return fminf(TRAIT_MAX, fmaxf(-TRAIT_MAX, v)); }

void animal_roll_traits(Animal *a, uint32_t seed) {
    Rng r;
    rng_seed(&r, seed ^ 0x5bd1e995u);
    rng_next(&r);
    a->sex = rng_next(&r) & 1u ? SEX_MALE : SEX_FEMALE;
    a->pace = trait_clamp((rng_float(&r) - 0.5f) * 0.2f); // los salvajes: +-10 %
    a->grit = trait_clamp((rng_float(&r) - 0.5f) * 0.2f);
}

bool animal_can_conceive(const Animal *mother, const Animal *father) {
    if (!alive(mother) || !alive(father) || mother->species != father->species || !species_breeds(mother->species)) return false;
    if (mother->sex != SEX_FEMALE || father->sex != SEX_MALE || !animal_adult(mother) || !animal_adult(father)) return false;
    if (!animal_domestic(mother) || !animal_domestic(father) || mother->pregnant > 0.0f) return false;
    return mother->hunger < 0.8f && mother->thirst < 1.0f; // bien comida y sin sed
}

void animal_foal_traits(const Animal *mother, const Animal *father, Rng *rng, float *pace, float *grit) {
    *pace = trait_clamp(0.5f * (mother->pace + father->pace) + (rng_float(rng) - 0.5f) * 2.0f * TRAIT_NOISE);
    *grit = trait_clamp(0.5f * (mother->grit + father->grit) + (rng_float(rng) - 0.5f) * 2.0f * TRAIT_NOISE);
}

void animal_birth(Animal *foal, const Animal *mother, const Animal *father, Rng *rng) {
    float a = rng_float(rng) * 6.2831853f;
    animal_init(foal, mother->species, mother->x + cosf(a) * 1.2f, mother->z + sinf(a) * 1.2f);
    foal->state = ANIMAL_TAMED;
    foal->mode = mother->mode == MODE_FOLLOW ? MODE_FOLLOW : MODE_GRAZE;
    foal->home_x = mother->home_x, foal->home_z = mother->home_z;
    foal->group = mother->group;
    foal->hunger = 0.2f;
    foal->foal = FOAL_DAYS;
    foal->sex = rng_next(rng) & 1u ? SEX_MALE : SEX_FEMALE;
    animal_foal_traits(mother, father, rng, &foal->pace, &foal->grit);
}

int herd_breed_day(Animal *a, const int *idx, int nidx, Rng *rng, float chance, Animal *births, int max_births) {
    int born = 0;
    for (int k = 0; k < nidx; k++) { // los potros crecen
        Animal *x = &a[idx[k]];
        if (alive(x) && x->foal > 0.0f) x->foal = fmaxf(0.0f, x->foal - 1.0f);
    }
    for (int k = 0; k < nidx; k++) {
        Animal *m = &a[idx[k]];
        if (!alive(m) || m->sex != SEX_FEMALE || !animal_domestic(m)) continue;
        // El mejor macho adulto de su especie en el rebaño (el que mas corre y aguanta).
        const Animal *sire = NULL;
        for (int j = 0; j < nidx; j++) {
            const Animal *f = &a[idx[j]];
            if (f == m || !alive(f) || f->species != m->species || f->sex != SEX_MALE || !animal_adult(f) || !animal_domestic(f)) continue;
            if (!sire || f->pace + f->grit > sire->pace + sire->grit) sire = f;
        }
        if (m->pregnant > 0.0f) {
            m->pregnant = fmaxf(0.0f, m->pregnant - 1.0f);
            if (m->pregnant > 0.0f) continue;
            if (born >= max_births) { // no hay lugar: espera un dia mas
                m->pregnant = 1.0f;
                continue;
            }
            animal_birth(&births[born++], m, sire ? sire : m, rng); // sin el padre a mano, hereda de la madre
            continue;
        }
        if (sire && animal_can_conceive(m, sire) && rng_float(rng) < chance) m->pregnant = GESTATION_DAYS;
    }
    return born;
}

// ------------------------------------------------------------------ cuerpo
void animal_body(const Animal *a, BodyPose *b) {
    const SpeciesDef *d = &SPECIES[a->species];
    memset(b, 0, sizeof(*b));
    float s = d->size / 1.3f * (animal_adult(a) ? 1.0f : 0.6f); // las medidas de abajo, para una fiera de 1.3 m (el potro, mas chico)
    float y0 = a->alt; // aves en vuelo, y la presa que lleva una rapaz
    if (d->flier) { // un ave: cuerpo y cabeza
        b->seg[PART_THORAX] = (BodySeg){ { 0, y0 + 0.1f, -0.15f }, { 0, y0 + 0.1f, 0.1f }, 0.09f };
        b->seg[PART_HEAD] = (BodySeg){ { 0, y0 + 0.15f, 0.15f }, { 0, y0 + 0.15f, 0.2f }, 0.05f };
        b->seg[PART_UPPER_ARM_L] = (BodySeg){ { 0.05f, y0 + 0.12f, 0 }, { 0.45f, y0 + 0.12f, 0 }, 0.04f };
        b->seg[PART_UPPER_ARM_R] = (BodySeg){ { -0.05f, y0 + 0.12f, 0 }, { -0.45f, y0 + 0.12f, 0 }, 0.04f };
        return;
    }
    if (a->species == SPECIES_SNAKE) { // larga, a ras de suelo, en zigzag
        for (int k = 0; k < 4; k++) {
            float z0 = 0.5f - 0.25f * (float)k, z1 = z0 - 0.25f, x0 = (k % 2 ? 0.05f : -0.05f);
            b->seg[PART_THORAX + k] = (BodySeg){ { x0, 0.04f, z0 }, { -x0, 0.04f, z1 }, 0.035f };
        }
        b->seg[PART_HEAD] = (BodySeg){ { 0, 0.05f, 0.5f }, { 0, 0.05f, 0.56f }, 0.045f };
        return;
    }
    if (a->state == ANIMAL_DEAD) { // tendido de lado
        b->seg[PART_THORAX] = (BodySeg){ { 0, y0 + 0.2f * s, -0.4f * s }, { 0, y0 + 0.2f * s, 0.4f * s }, 0.2f * s };
        b->seg[PART_HEAD] = (BodySeg){ { 0, y0 + 0.12f * s, 0.6f * s }, { 0, y0 + 0.12f * s, 0.75f * s }, 0.12f * s };
        return;
    }
    b->seg[PART_HEAD] = (BodySeg){ { 0, 0.65f * s, 0.55f * s }, { 0, 0.65f * s, 0.7f * s }, 0.13f * s };
    b->seg[PART_NECK] = (BodySeg){ { 0, 0.58f * s, 0.42f * s }, { 0, 0.63f * s, 0.52f * s }, 0.09f * s };
    b->seg[PART_THORAX] = (BodySeg){ { 0, 0.55f * s, 0.1f * s }, { 0, 0.55f * s, 0.4f * s }, 0.2f * s };
    b->seg[PART_ABDOMEN] = (BodySeg){ { 0, 0.55f * s, -0.3f * s }, { 0, 0.55f * s, 0.1f * s }, 0.18f * s };
    b->seg[PART_PELVIS] = (BodySeg){ { 0, 0.55f * s, -0.5f * s }, { 0, 0.55f * s, -0.32f * s }, 0.17f * s };
    b->seg[PART_FOREARM_L] = (BodySeg){ { 0.12f * s, 0.4f * s, 0.35f * s }, { 0.12f * s, 0.02f, 0.35f * s }, 0.05f * s };
    b->seg[PART_FOREARM_R] = (BodySeg){ { -0.12f * s, 0.4f * s, 0.35f * s }, { -0.12f * s, 0.02f, 0.35f * s }, 0.05f * s };
    b->seg[PART_SHIN_L] = (BodySeg){ { 0.12f * s, 0.4f * s, -0.35f * s }, { 0.12f * s, 0.02f, -0.35f * s }, 0.05f * s };
    b->seg[PART_SHIN_R] = (BodySeg){ { -0.12f * s, 0.4f * s, -0.35f * s }, { -0.12f * s, 0.02f, -0.35f * s }, 0.05f * s };
    // Reptiles y bichos: cuerpo bajo, pegado al suelo (y ancho).
    bool low = a->species == SPECIES_CROCODILE || a->species == SPECIES_TURTLE || a->species == SPECIES_SCORPION ||
               a->species == SPECIES_SPIDER;
    if (!low) return;
    float k = a->species == SPECIES_TURTLE ? 0.45f : 0.3f;
    for (int i = 0; i < PART_COUNT; i++) {
        BodySeg *g = &b->seg[i];
        if (g->radius <= 0.0f) continue;
        g->a.y *= k, g->b.y *= k;
        g->a.x *= 1.8f, g->b.x *= 1.8f; // patas abiertas
        g->radius *= i == PART_THORAX || i == PART_ABDOMEN ? (a->species == SPECIES_TURTLE ? 1.6f : 0.8f) : 0.7f;
    }
}
