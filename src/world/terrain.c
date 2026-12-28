#include "terrain.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../sim/city.h"
#include "../sim/corriente.h"
#include "../sim/decor.h"
#include "../sim/hazards.h"
#include "../sim/noise.h"
#include "../sim/quemadas.h"
#include "platform.h"
#include "world/fastnoise.h"
#include "world/trees.h"
#include "world/voxstruct.h"
#include "raymath.h"
#include "rlgl.h"

// Por triangulo: altura, pendiente, luz, mancha, y pesos de desierto, bosque, altiplano y
// costa, distancia sobre el agua (para la orilla), que es (suelo, copa o tronco) y cuanto tiene que
// avanzar el glaciar para cubrirlo (world_glacier_reach).
// A_WALL: cuanto es el muro de roca del otro lado del canal del bosque (world_forest_wall, docs/AGUA.md fase 5).
// A_DITCH: cuanto es el foso de una ciudadela (terrain_foso).
// A_BURN: cuanto es tierra quemada (world_quemada, src/sim/quemadas.h); A_ROCKY, cuanto es pedregal en ella (quemada_pedregal).
enum { A_H, A_SLOPE, A_LIGHT, A_PATCH, A_DESERT, A_FOREST, A_HIGH, A_FJORD, A_SHORE, A_EDGE, A_BANK, A_KIND, A_GLACIER, A_WALL, A_CLAY, A_OPEN, A_TRAIL, A_DITCH, A_BURN, A_ROCKY, TRI_ATTRS };
enum { KIND_GROUND, KIND_CANOPY, KIND_TRUNK, KIND_ROCK, KIND_BUSH };
// Las mallas de agua de cada chunk: el agua (cada vertice con el color de su agua y su hielo), el hielo que
// aguanta (sin el brillo de las ondas) y la espuma (rompientes y rapidos).
enum { W_WATER, W_ICE, W_FOAM };
#define W_MESHES TERRAIN_WATER_MESHES
enum { WC_GLACIAL = 1, WC_RAPIDS = 2 }; // lo de cada celda con agua

// Texturas del suelo (assets/terrain/texturas.png: los grafos de nodos de arte/fuentes/texturas/terreno.json, que dibuja
// tools/assets/nodos.py): un atlas low-res de 4x4 celdas; cada celda cubre 8 m. El orden es fijo.
typedef enum {
    TT_TUSSOCK, TT_TALLGRASS, TT_FOREST, TT_TUNDRA, TT_MOSS, TT_SAND, TT_STRATA, TT_GRAVEL,
    TT_SNOW, TT_ROCK, TT_MUD, TT_ICE, TT_BLACKSAND, TT_COBBLES, TT_SERAC, TT_WHITE,
} TerrainTex;
#define TEX_COLS 4
#define TEX_SPAN 8.0f   // m de suelo por celda del atlas
#define WALL_SLOPE 0.45f // de aca para arriba (1 - la normal en y), una pared: la textura de pie (push_tri)
// Las franjas de TEX_SPAN m de los muros, por la altura: los estratos del muro del cañon (las fotos de los badlands
// pintados: rojo oxido, crema, ocre, salmon, blanco, malva...) y las capas del muro de hielo. La secuencia se repite cada
// BAND_ROWS franjas (256 m: mas que cualquier muro). Las usan el suelo cercano (ground_color, una franja de push_tri
// cada una) y la rampa de la malla lejana (far_ramp), asi de cerca y de lejos son las mismas.
#define BAND_ROWS 32
static const Color STRATA[8] = {
    { 226, 198, 158, 255 }, // crema
    { 186, 100, 66, 255 },  // rojo oxido
    { 206, 156, 104, 255 }, // ocre
    { 236, 222, 198, 255 }, // blanco
    { 206, 130, 88, 255 },  // salmon
    { 160, 118, 100, 255 }, // malva
    { 166, 86, 58, 255 },   // rojo oscuro
    { 214, 176, 128, 255 }, // ante
};
static const unsigned char STRATA_ORDER[BAND_ROWS] = { 0, 1, 4, 2, 3, 6, 7, 1, 5, 0, 4, 6, 3, 2, 1, 7,
                                                       5, 4, 0, 6, 2, 3, 1, 7, 4, 0, 5, 2, 6, 3, 1, 4 };
static const Color ICE_LAYERS[3] = { { 150, 200, 228, 255 }, { 178, 216, 238, 255 }, { 132, 186, 222, 255 } };
static int band_row(float h) {
    int b = (int)floorf(h / TEX_SPAN) % BAND_ROWS;
    return b < 0 ? b + BAND_ROWS : b;
}
static Color strata_band(float h) { return STRATA[STRATA_ORDER[band_row(h)]]; }
static Color ice_band(float h) { return ICE_LAYERS[band_row(h) * 7 % 3]; }
// El detalle oscurece en promedio: el color del suelo se aclara para compensar, segun lo clara
// que sea cada celda (la nieve casi nada: si no, se confunde con el cielo).
static float g_tex_boost[16] = { 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.35f, 1.0f };
static Texture2D g_atlas;
static bool g_atlas_tried;
static float g_perma_snow; // altura de la nieve de verano (las cumbres siempre blancas)

float terrain_height(const Terrain *t, float x, float z) { return world_height(t->world, x, z); }
float terrain_plain_height(const Terrain *t) { return t->world->camp_height; }
Region terrain_region(const Terrain *t, float x, float z) { return world_region(t->world, x, z); }

void terrain_dry_step(const Terrain *t, float x0, float z0, float *x, float *z) {
    const float deep = 0.6f;
    if (!terrain_deep_water(t, *x, *z, deep) || terrain_deep_water(t, x0, z0, deep)) return;
    float dx = *x - x0, dz = *z - z0;
    static const float TURN[8] = { 0.5f, -0.5f, 1.0f, -1.0f, 1.5f, -1.5f, 2.0f, -2.0f };
    for (int k = 0; k < 8; k++) {
        float cs = cosf(TURN[k]), sn = sinf(TURN[k]);
        float nx = x0 + dx * cs - dz * sn, nz = z0 + dx * sn + dz * cs;
        if (!terrain_deep_water(t, nx, nz, deep)) {
            *x = nx, *z = nz;
            return;
        }
    }
    *x = x0, *z = z0;
}

static WaterSeason look_season(const TerrainLook *L) { return (WaterSeason){ L->flood, L->temp, L->temp_late, L->melt, L->sea_ice }; }
WaterSeason terrain_season(const Terrain *t) { return look_season(&t->look); }

WaterStep terrain_water_step(const Terrain *t, float x, float z) {
    WaterSeason s = look_season(&t->look);
    WaterNow n;
    float w = world_water_now(t->world, x, z, &s, &n);
    return hazard_water_step(w - terrain_height(t, x, z), n.ice, WADE_PERSON);
}

WaterStep terrain_water_step_at(const Terrain *t, float x, float z, float y) {
    return terrain_deck(t, x, z, y) > -1e8f ? WSTEP_DRY : terrain_water_step(t, x, z);
}

float terrain_body_y(const Terrain *t, float x, float z, float y) {
    WaterSeason s = look_season(&t->look);
    WaterNow n;
    float ground = terrain_height(t, x, z), water = world_water_now(t->world, x, z, &s, &n), deck = terrain_deck(t, x, z, y);
    if (water <= ground + WADE_ANKLE) return fmaxf(ground, deck);
    return fmaxf(hazard_ice_walkable(n.ice) ? water : fmaxf(ground, water - 1.25f), deck);
}

static const float WADE_TURN[8] = { 0.5f, -0.5f, 1.0f, -1.0f, 1.5f, -1.5f, 2.0f, -2.0f };

// Desde un tablero se pasa a otro, o a un suelo a la altura de los pies (al pie de una rampa, al final de un muelle).
static bool deck_next(const Terrain *t, float x, float z, float y) {
    return terrain_deck(t, x, z, y) > -1e8f || terrain_height(t, x, z) >= y - 0.6f;
}

bool terrain_deck_step(const Terrain *t, float x0, float z0, float y, float *x, float *z) {
    if (terrain_deck(t, x0, z0, y) < -1e8f) return false;
    if (deck_next(t, *x, *z, y)) return true;
    float dx = *x - x0, dz = *z - z0;
    for (int i = 0; i < 8; i++) {
        float cs = cosf(WADE_TURN[i]), sn = sinf(WADE_TURN[i]), nx = x0 + dx * cs - dz * sn, nz = z0 + dx * sn + dz * cs;
        if (deck_next(t, nx, nz, y)) {
            *x = nx, *z = nz;
            return true;
        }
    }
    *x = x0, *z = z0;
    return true;
}

void terrain_wade_step(const Terrain *t, float x0, float z0, float y, float *x, float *z) {
    if (terrain_deck_step(t, x0, z0, y, x, z)) return; // sobre un tablero, en seco
    // El agua donde esta frena el paso.
    float k = hazard_water_speed(terrain_water_step(t, x0, z0));
    float dx = (*x - x0) * k, dz = (*z - z0) * k;
    *x = x0 + dx, *z = z0 + dz;
    if (!terrain_deep_water(t, *x, *z, WADE_PERSON) || terrain_deep_water(t, x0, z0, WADE_PERSON)) return; // vadea, o ya nada
    // A lo hondo: un rio se cruza nadando (hay donde hacer pie mas adelante); un lago o el mar, se rodea.
    float l = sqrtf(dx * dx + dz * dz);
    if (l < 1e-4f) return;
    for (float r = 4.0f; r <= TERRAIN_NARROW_WATER; r += 4.0f)
        if (!terrain_deep_water(t, *x + dx / l * r, *z + dz / l * r, WADE_PERSON)) return;
    for (int i = 0; i < 8; i++) {
        float cs = cosf(WADE_TURN[i]), sn = sinf(WADE_TURN[i]);
        float nx = x0 + dx * cs - dz * sn, nz = z0 + dx * sn + dz * cs;
        if (!terrain_deep_water(t, nx, nz, WADE_PERSON)) {
            *x = nx, *z = nz;
            return;
        }
    }
    *x = x0, *z = z0;
}

float terrain_water(const Terrain *t, float x, float z) {
    WaterSeason s = look_season(&t->look);
    return world_water_now(t->world, x, z, &s, NULL);
}

float terrain_water_full(const Terrain *t, float x, float z) { return world_water(t->world, x, z, t->look.flood, NULL); }

float terrain_ice(const Terrain *t, float x, float z) {
    WaterSeason s = look_season(&t->look);
    WaterNow n;
    world_water_now(t->world, x, z, &s, &n);
    return n.ice;
}

bool terrain_deep_water(const Terrain *t, float x, float z, float depth) {
    WaterSeason s = look_season(&t->look);
    WaterNow n;
    float w = world_water_now(t->world, x, z, &s, &n);
    return w > terrain_height(t, x, z) + depth && !hazard_ice_walkable(n.ice);
}

// La corriente del agua en (x, z) en la estacion de ahora (m/s): la misma que mueve la textura del shader
// (src/sim/corriente.h). false (0, 0) en seco, en un cauce seco, sobre el hielo que aguanta o sin agua.
bool terrain_current(const Terrain *t, float x, float z, float *vx, float *vz) {
    if (vx) *vx = 0.0f;
    if (vz) *vz = 0.0f;
    if (!t || !t->world) return false;
    WaterSeason s = look_season(&t->look);
    return corriente_en_punto(t->world, x, z, &s, vx, vz);
}

// La corriente arrastra a quien esta en el agua (vadeando o nadando) en dt segundos: no en seco, ni sobre el hielo
// que aguanta, ni sobre un tablero (puente o muelle) o el fondo de un cauce seco. Vadeando, las piernas la frenan a
// la mitad de lo que tira en lo hondo.
void terrain_water_push(const Terrain *t, float *x, float *z, float y, float dt) {
    if (!t || !x || !z || !t->world || !(dt > 0.0f)) return;
    if (terrain_deck(t, *x, *z, y) > -1e8f) return; // sobre un tablero, en seco
    WaterStep ws = terrain_water_step(t, *x, *z);
    if (ws != WSTEP_WADE && ws != WSTEP_SWIM) return; // en seco, o sobre el hielo que aguanta
    float vx, vz;
    if (!terrain_current(t, *x, *z, &vx, &vz)) return;
    float k = (ws == WSTEP_SWIM ? 1.0f : 0.55f) * fminf(dt, 0.1f);
    *x += vx * k, *z += vz * k;
}

static Color mixc(Color a, Color b, float k) {
    k = Clamp(k, 0.0f, 1.0f);
    return (Color){ (unsigned char)Lerp(a.r, b.r, k), (unsigned char)Lerp(a.g, b.g, k), (unsigned char)Lerp(a.b, b.b, k),
                    255 };
}

// El mar segun su hondura (v0.17.0, docs/AGUA.md): sobre el arrecife, claro y transparente (se ven las algas y el
// pasto marino); mas alla, cada vez mas oscuro y opaco, como una niebla: el fondo del mar hondo no se ve.
#define SEA_CLEAR 0.5f  // hasta aca, el agua clara del arrecife
#define SEA_OPEN 6.0f   // el azul del mar (el de antes)
#define SEA_ABYSS 14.0f // desde aca, la niebla del mar hondo, opaca
static Color sea_tint(float depth) {
    const Color reef = { 54, 116, 126, 150 }, open = { 36, 72, 104, 228 }, abyss = { 14, 32, 54, 255 };
    float a = Clamp((depth - SEA_CLEAR) / (SEA_OPEN - SEA_CLEAR), 0.0f, 1.0f), b = Clamp((depth - SEA_OPEN) / (SEA_ABYSS - SEA_OPEN), 0.0f, 1.0f);
    Color from = b > 0.0f ? open : reef, to = b > 0.0f ? abyss : open;
    float k = b > 0.0f ? b * b * (3.0f - 2.0f * b) : a * a * (3.0f - 2.0f * a);
    return (Color){ (unsigned char)Lerp(from.r, to.r, k), (unsigned char)Lerp(from.g, to.g, k), (unsigned char)Lerp(from.b, to.b, k),
                    (unsigned char)Lerp(from.a, to.a, k) };
}

// Paleta segun la region y la estacion: pasto de estepa (verde, seco, ocre o dormido),
// sotobosque de coniferas, tundra del altiplano, musgo de la costa y arena del desierto;
// tierra y roca en las pendientes; barro con lluvia; orillas; nieve, hielo y glaciares.
// h: altura relativa al llano; patch en [0, 1]: manchas (nieve a medio cubrir).
static Color ground_color_sano(const TerrainLook *L, const float *a, float h) {
    float h_abs = a[A_H], slope = a[A_SLOPE], patch = a[A_PATCH], desert = a[A_DESERT];
    const Color green = { 112, 150, 70, 255 }, dry = { 188, 168, 106, 255 }, ochre = { 172, 124, 68, 255 };
    const Color dormant = { 140, 128, 98, 255 }, dirt = { 140, 110, 76, 255 }, rock = { 120, 116, 108, 255 };
    const Color snow = { 226, 232, 240, 255 }, glacier = { 196, 218, 236, 255 }, mud = { 112, 96, 72, 255 };
    const Color lakebed = { 158, 140, 108, 255 }, needles = { 72, 96, 54, 255 }, tundra = { 132, 136, 104, 255 };
    const Color moss = { 96, 124, 92, 255 }, shingle = { 128, 128, 124, 255 }, moraine = { 146, 138, 124, 255 };
    Color grass = mixc(dry, green, L->greenness);
    grass = mixc(grass, ochre, L->autumn * 0.85f);
    grass = mixc(dormant, grass, 0.35f + 0.65f * Clamp(L->greenness + L->autumn, 0.0f, 1.0f));
    if (h > 6.0f) grass = mixc(grass, dry, 0.45f); // lomas mas secas
    // El suelo del bosque: bajo los rodales, las agujas a la sombra; en los claros, el prado.
    Color floor = mixc(mixc(needles, ochre, L->autumn * 0.3f), (Color){ 0, 0, 0, 255 }, 0.3f * (1.0f - a[A_OPEN]));
    grass = mixc(grass, floor, a[A_FOREST] * (1.0f - 0.85f * a[A_OPEN]));
    grass = mixc(grass, tundra, a[A_HIGH]);                                    // la tundra del altiplano
    grass = mixc(grass, moss, a[A_FJORD]);                                     // el musgo de la costa
    grass = mixc(grass, dry, flora_dry(desert));                               // la transicion al desierto: seco todo el año
    Color c = grass;
    bool bare = false;
    float steep = 0.45f + 0.15f * a[A_HIGH];
    if (slope > steep) c = dirt, bare = true;
    if (slope > 0.75f || (slope > 0.35f && a[A_HIGH] + a[A_FJORD] > 0.5f && h > 30.0f)) c = rock, bare = true;
    if (!bare && a[A_TRAIL] > 0.0f) c = mixc(c, (Color){ 132, 108, 78, 255 }, Clamp(a[A_TRAIL] * 1.1f, 0.0f, 0.95f)); // los senderos
    if (a[A_DITCH] > 0.0f) c = mixc(c, (Color){ 92, 74, 54, 255 }, a[A_DITCH] * 0.9f);                                // el foso
    // Orillas: el lecho que el agua deja al bajar, y el barro (o los guijarros del mar) junto al agua.
    float above_water = a[A_SHORE];
    if (above_water > 0.0f && above_water < TERRAIN_LAKE_FLOOD)
        c = above_water < 0.4f ? (a[A_FJORD] > 0.5f ? shingle : mud) : mixc(c, lakebed, 0.7f);
    // Lo que el agua deja ver al bajar o al secarse (docs/AGUA.md, fase 2): la grava de los cauces del
    // altiplano y la costa, y el limo de los lechos.
    else if (above_water <= 0.0f && above_water > -2.5f) c = a[A_HIGH] + a[A_FJORD] > 0.5f ? shingle : mixc(lakebed, mud, 0.5f);
    if (!bare) c = mixc(c, mud, L->wetness * 0.35f * (1.0f - desert)); // suelo mojado (la arena no se embarra)
    // La playa de los fiordos: arena volcanica negra; en los rios, cantos rodados claros sin pasto.
    if (a[A_FJORD] > 0.5f && h_abs < SEA_LEVEL + 4.0f && slope < 0.6f) c = mixc(c, (Color){ 62, 60, 62, 255 }, Clamp((SEA_LEVEL + 4.0f - h_abs) * 0.6f, 0.0f, 1.0f));
    if (a[A_BANK] > 0.0f && desert < 0.5f) c = mixc(c, (Color){ 168, 164, 154, 255 }, Clamp(a[A_BANK] * 1.6f - 0.3f, 0.0f, 1.0f));
    // Desierto: arena dorada con vetas. Las paredes (el muro del cañon, las barrancas), los estratos de las fotos de
    // los badlands pintados: franjas de TEX_SPAN m de rojo oxido, crema, ocre, salmon, blanco y malva que se
    // suceden con la altura sin repetirse en todo el muro (push_tri corta cada pared en franjas de esa altura: una
    // franja, un color); la textura les pone las vetas finas y las carcavas. Al pie de cada escalon, el talud: la
    // arena con el color del estrato que se le cae encima.
    if (desert > 0.0f) {
        const Color sand = { 214, 188, 134, 255 }, sand_dark = { 190, 160, 108, 255 };
        Color strat = strata_band(h_abs);
        Color dc = slope > WALL_SLOPE ? strat : mixc(sand, sand_dark, patch * 0.8f);
        if (slope > 0.12f && slope <= WALL_SLOPE && a[A_EDGE] < 120.0f) dc = mixc(dc, strat, 0.55f); // el talud
        c = mixc(c, dc, Clamp(desert * 1.4f, 0.0f, 1.0f));
    }
    // El muro del otro lado del canal del bosque (docs/AGUA.md, fase 5): roca en estratos, grises y ocres que se
    // alternan con la altura; los rellanos, de liquen.
    if (a[A_WALL] > 0.0f) {
        const Color grey = { 120, 116, 110, 255 }, buff = { 150, 128, 98, 255 }, dark = { 88, 84, 80, 255 }, lichen = { 104, 112, 86, 255 };
        float band = sinf(h_abs * 0.42f);
        Color sc = slope > 0.4f ? mixc(mixc(grey, buff, 0.5f + 0.5f * band), dark, Clamp(-band * 1.5f - 0.6f, 0.0f, 1.0f)) : mixc(grey, lichen, 0.6f);
        c = mixc(c, sc, Clamp(a[A_WALL], 0.0f, 1.0f));
    }
    // El muro de hielo del altiplano (las fotos del frente de un glaciar): lo empinado, celeste, en capas de TEX_SPAN m
    // que se alternan (los anillos del hielo, una franja de push_tri cada una); arriba y en lo llano, el blanco de
    // la nieve vieja.
    if (a[A_HIGH] > 0.5f && a[A_EDGE] < 150.0f) {
        c = slope > WALL_SLOPE ? ice_band(h_abs) : mixc(c, (Color){ 222, 234, 244, 255 }, 0.85f);
    }
    // Los barrancos del altiplano son permafrost: paredes de hielo todo el año, tambien en verano.
    else if (a[A_HIGH] > 0.5f && slope > 0.6f) c = mixc(c, (Color){ 184, 210, 230, 255 }, 0.75f);
    // La lengua del glaciar: avanza en invierno sobre la morrena (el limo y la grava) que deja al retroceder en
    // verano.
    if (a[A_GLACIER] <= 1.0f) {
        if (!bare) c = mixc(c, moraine, 0.85f);
        c = mixc(c, (Color){ 214, 230, 246, 255 }, (L->glacier - a[A_GLACIER]) / 0.06f + 0.5f);
    }
    // Nieve: cubre el llano segun la estacion (en manchas a medio cubrir); menos en lo empinado y en la arena. La
    // cara del muro de hielo es hielo en todas las estaciones (la nieve no se le pega).
    bool ice_face = a[A_HIGH] > 0.5f && a[A_EDGE] < 150.0f && slope > WALL_SLOPE;
    float cover = L->snow_cover * (slope > 0.75f ? 0.55f : 1.0f) * (1.0f - 0.6f * desert);
    if (patch < cover * 1.15f - 0.05f && !ice_face) c = a[A_TRAIL] > 0.3f ? mixc(snow, (Color){ 150, 140, 128, 255 }, 0.5f * a[A_TRAIL]) : snow; // los senderos, pisados
    if (ice_face) return c;
    // Glaciares y nieve permanente en las cumbres; una franja de manchas por debajo. No en el desierto: lo alto del
    // muro del cañon son estratos todo el año (la nieve del invierno, arriba, si).
    float above = h_abs - L->snowline - 400.0f * desert;
    if (above > 0.0f) c = slope < 0.7f ? glacier : mixc(rock, snow, 0.5f);
    else if (above > -6.0f && patch < (above + 6.0f) / 6.0f) c = snow;
    return c;
}

// Las tierras quemadas (src/sim/quemadas.h, A_BURN): la tierra negra con manchas de ceniza y algo de la brasa, en todas
// las estaciones; la nieve no se asienta (el fuego no se apaga) y el pasto no crece. En el borde, de a poco.
#define BURNT_CHAR ((Color){ 40, 35, 32, 255 })
#define BURNT_ASH ((Color){ 96, 92, 88, 255 })
#define BURNT_EMBER ((Color){ 78, 42, 28, 255 })
#define BURNT_SCORCH ((Color){ 122, 96, 62, 255 }) // lo chamuscado (de 0 a QUEMADA_SECO): el pasto seco y la tierra tostada
#define BURNT_STONE ((Color){ 86, 82, 78, 255 })   // los pedregales (A_ROCKY): la roca, gris y tiznada
static Color burnt(Color c, const float *a, float k) {
    if (a[A_BURN] <= 0.0f) return c;
    float seco = fminf(a[A_BURN] / QUEMADA_SECO, 1.0f), negro = Clamp((a[A_BURN] - QUEMADA_SECO) / (1.0f - QUEMADA_SECO), 0.0f, 1.0f);
    negro *= 1.0f - 0.6f * Clamp(a[A_TRAIL], 0.0f, 1.0f);          // los senderos: la tierra pisada, con menos ceniza
    Color b = mixc(BURNT_CHAR, BURNT_ASH, a[A_PATCH] * a[A_PATCH]); // las manchas de ceniza
    b = mixc(b, BURNT_EMBER, 0.3f * (1.0f - a[A_PATCH]));            // y lo rojizo de la brasa
    b = mixc(b, BURNT_STONE, 0.75f * a[A_ROCKY]);                    // y los pedregales
    return mixc(mixc(c, BURNT_SCORCH, 0.7f * seco * k), b, negro * k);
}

static Color ground_color(const TerrainLook *L, const float *a, float h) { return burnt(ground_color_sano(L, a, h), a, 1.0f); }

// Rocas: gris (rojiza en el desierto), con liquen; nieve encima en invierno y en lo alto.
static Color rock_color(const TerrainLook *L, const float *a) {
    Color c = mixc((Color){ 118, 114, 106, 255 }, (Color){ 142, 138, 126, 255 }, a[A_PATCH]);
    c = mixc(c, mixc((Color){ 196, 114, 66, 255 }, (Color){ 214, 162, 110, 255 }, a[A_PATCH] * a[A_PATCH]), a[A_DESERT]); // la arenisca
    c = mixc(c, (Color){ 104, 116, 92, 255 }, 0.25f * a[A_FJORD]); // liquen de la costa
    float cover = L->snow_cover * (a[A_SLOPE] < 0.5f ? 1.0f : 0.3f);
    if (a[A_H] > L->snowline - 4.0f) cover = fmaxf(cover, 0.8f);
    return burnt(mixc(c, (Color){ 226, 232, 240, 255 }, a[A_SLOPE] < 0.4f ? cover : cover * 0.4f), a, 0.75f); // tiznadas
}

// Matas y arbustos: verdes en primavera, secos en verano, ocres en otoño; flores de la
// estepa en primavera (las matas de mancha alta); nieve encima. En la transicion al desierto, secas todo el año.
static Color bush_color(const TerrainLook *L, const float *a) {
    Color green = { 86, 120, 58, 255 }, dry = { 150, 134, 84, 255 }, ochre = { 168, 112, 56, 255 };
    Color c = mixc(dry, green, L->greenness);
    c = mixc(c, ochre, L->autumn * 0.8f);
    c = mixc(c, (Color){ 60, 84, 52, 255 }, a[A_FOREST] * 0.6f);  // sotobosque
    c = mixc(c, (Color){ 132, 118, 80, 255 }, fmaxf(a[A_DESERT] * 0.8f, flora_dry(a[A_DESERT]))); // saxaul; en la transicion, secas
    if (a[A_PATCH] > 0.86f && a[A_FOREST] < 0.5f && a[A_DESERT] < 0.03f && a[A_HIGH] < 0.5f && L->greenness > 0.5f) {
        static const Color FLOWERS[3] = { { 214, 92, 120, 255 }, { 226, 200, 84, 255 }, { 156, 120, 200, 255 } };
        c = mixc(c, FLOWERS[(int)(a[A_PATCH] * 997.0f) % 3], (L->greenness - 0.5f) * 1.6f);
    }
    c = mixc(c, (Color){ 222, 228, 236, 255 }, L->snow_cover * 0.85f);
    return mixc(c, BURNT_CHAR, a[A_BURN]); // las de las tierras quemadas, carbonizadas
}

static Color tree_color(const TerrainLook *L, const float *a) {
    if (a[A_KIND] == KIND_ROCK) return rock_color(L, a);
    if (a[A_KIND] == KIND_BUSH) return bush_color(L, a);
    if (a[A_KIND] == KIND_TRUNK) return (Color){ 92, 66, 44, 255 };
    Color c = mixc((Color){ 52, 86, 50, 255 }, (Color){ 74, 92, 58, 255 }, a[A_PATCH]);
    // Los alerces (la mitad del bosque) se doran en otoño, como en las laderas del Altai.
    if (a[A_PATCH] > 0.5f) c = mixc(c, (Color){ 196, 150, 60, 255 }, L->autumn * 0.9f);
    float cover = L->snow_cover * 0.8f;
    if (a[A_H] > L->snowline - 4.0f) cover = fmaxf(cover, 0.7f);
    return mixc(c, (Color){ 222, 228, 236, 255 }, cover * (0.4f + 0.6f * a[A_PATCH])); // nieve en las ramas
}

static Color shade(Color c, float light) {
    return (Color){ (unsigned char)fminf(255.0f, c.r * light), (unsigned char)fminf(255.0f, c.g * light), (unsigned char)fminf(255.0f, c.b * light), 255 };
}

// Que textura lleva un triangulo de suelo (fija: la estacion la tiñe con el color).
static TerrainTex ground_tex(const float *a, float slope) {
    float hi = a[A_HIGH], fo = a[A_FOREST], fj = a[A_FJORD], de = a[A_DESERT];
    if (hi > 0.5f && a[A_EDGE] < 150.0f) return slope > 0.45f ? TT_SERAC : TT_ICE; // el frente del glaciar: seracs
    if (hi > 0.5f && slope > 0.6f) return TT_SERAC;                                // barrancos de permafrost
    if (a[A_GLACIER] <= 1.0f && slope < 0.45f) return TT_SNOW;                     // la lengua del glaciar, o el limo que deja al retroceder
    if (a[A_WALL] > 0.5f) return slope > 0.4f ? TT_STRATA : TT_ROCK;             // el muro tras el canal del bosque
    if (a[A_BURN] > 0.5f && slope < 0.6f) // las tierras quemadas: la ceniza y la tierra negra, sus senderos y sus pedregales
        return a[A_TRAIL] > 0.5f ? TT_MUD : a[A_ROCKY] > 0.5f ? TT_ROCK : TT_BLACKSAND;
    if (fj > 0.5f && a[A_H] < SEA_LEVEL + 4.0f && slope < 0.6f) return TT_BLACKSAND; // la playa de arena volcanica
    if (a[A_BANK] > 0.45f && de < 0.5f && slope < 0.6f) return TT_COBBLES;       // el lecho de cantos que el rio lava
    if (a[A_H] > g_perma_snow && slope < 0.7f) return TT_SNOW;
    if (a[A_SHORE] > 0.0f && a[A_SHORE] < 0.5f) return hi + fj > 0.5f ? TT_GRAVEL : TT_MUD;
    if (de > 0.5f) return slope > 0.45f ? TT_STRATA : a[A_CLAY] > 0.5f ? TT_MUD : TT_SAND; // la arcilla agrietada (takyr), en manchas
    if (slope > 0.6f) return TT_ROCK;
    if (hi > 0.5f) return TT_TUNDRA;
    if (a[A_TRAIL] > 0.5f || a[A_DITCH] > 0.5f) return TT_MUD; // los senderos (la tierra pisada) y el foso
    if (fo > 0.5f && a[A_OPEN] < 0.5f) return TT_FOREST; // bajo los rodales; en los claros, el pasto de abajo
    if (fj > 0.5f) return TT_MOSS;
    return a[A_PATCH] > 0.55f ? TT_TALLGRASS : TT_TUSSOCK;
}

// El shader del suelo (load_ground_shader, mas abajo): con el, el brillo de cada textura lo pone el shader.
static Shader g_ground_shader;
static bool g_ground_shader_ok, g_ground_shader_off;

// La rejilla del suelo de un chunk con una vuelta de celdas alrededor (de -1 a CHUNK_CELLS), dos triangulos por
// celda: Chunk.grid_at. El primero de cada celda va de (x0, z0) a (x0, z1) y (x1, z0); el segundo, de (x1, z0) a
// (x0, z1) y (x1, z1).
#define GRID_RING (CHUNK_CELLS + 2)
#define GRID_VERTS (CHUNK_CELLS + 1)
#define GROUND_MACRO 0.06f // la variacion grande del color del suelo: +-6 %, en manchas de unos 80 m
static float *grid_tri(float *grid_at, int ix, int iz, int k) {
    return &grid_at[(((iz + 1) * GRID_RING + ix + 1) * 2 + k) * TRI_ATTRS];
}

// Las manchas grandes del suelo, con FastNoise Lite (src/world/fastnoise.h): el tono (GROUND_MACRO, de unos 80 m) y cual
// de las dos texturas sin repeticion gana en el shader (de unos 40 m). El dominio torcido las estira en vetas y lenguas,
// como el pasto que sigue una hondonada; antes, el ruido de valor (fbm2d) daba manchas cuadradas, alineadas con su rejilla.
// Solo se ven: no cambian el mundo ni las partidas. La escala, la de antes (el desvio de fbm2d: 0,31; el de estas, 0,36).
static struct {
    uint32_t seed;
    bool ok;
    FnPatches tone, pick;
} g_macro;

static void ground_macro(uint32_t seed, float x, float z, float *tone, float *pick) {
    if (!g_macro.ok || g_macro.seed != seed) {
        // La mitad de la frecuencia de antes: el ruido de gradiente cambia de signo dentro de cada celda de su rejilla,
        // el de valor no; a la misma frecuencia, sus manchas salen de la mitad.
        g_macro.tone = fn_patches((int)(seed + 911u), 0.006f, 3, 30.0f, 0.004f);
        g_macro.pick = fn_patches((int)(seed + 1201u), 0.0125f, 3, 16.0f, 0.008f);
        g_macro.seed = seed, g_macro.ok = true;
    }
    *tone = 0.88f * fn_patches2(&g_macro.tone, x, z);
    *pick = 0.71f * fn_patches2(&g_macro.pick, x, z);
}

// Pinta los colores del chunk segun el aspecto actual (sin tocar la geometria). El suelo llano, por vertice: cada
// vertice de la rejilla lleva el color medio de los triangulos de suelo que lo tocan (tambien los del chunk de al
// lado: Chunk.grid_at), por una variacion grande y suave (GROUND_MACRO); asi el color no cambia de golpe de celda en
// celda, y la luz sigue siendo la de cada cara (el facetado). Las paredes, las rocas y las matas, cada triangulo con
// el suyo, como antes. Sin el shader del suelo, cada triangulo con el brillo de su textura (g_tex_boost); con el, lo
// pone el shader.
static void paint_chunk(const Terrain *t, Chunk *ch, bool upload) {
    Mesh *mesh = &ch->model.meshes[0];
    const int tris = mesh->triangleCount;
    static float acc[GRID_VERTS * GRID_VERTS][4];
    memset(acc, 0, sizeof(acc));
    if (ch->grid_at) {
        for (int iz = -1; iz < CHUNK_CELLS + 1; iz++)
            for (int ix = -1; ix < CHUNK_CELLS + 1; ix++)
                for (int k = 0; k < 2; k++) {
                    const float *a = grid_tri(ch->grid_at, ix, iz, k);
                    if (a[A_SLOPE] > WALL_SLOPE) continue; // las paredes, con su color (sus franjas)
                    Color c = ground_color(&t->look, a, a[A_H] - t->plain);
                    const int cx[3] = { k ? ix + 1 : ix, ix, ix + 1 }, cz[3] = { iz, iz + 1, k ? iz + 1 : iz };
                    for (int q = 0; q < 3; q++) {
                        if (cx[q] < 0 || cz[q] < 0 || cx[q] >= GRID_VERTS || cz[q] >= GRID_VERTS) continue;
                        float *s = acc[cz[q] * GRID_VERTS + cx[q]];
                        s[0] += c.r, s[1] += c.g, s[2] += c.b, s[3] += 1.0f;
                    }
                }
        for (int vz = 0; vz < GRID_VERTS; vz++)
            for (int vx = 0; vx < GRID_VERTS; vx++) {
                float *s = acc[vz * GRID_VERTS + vx];
                if (s[3] <= 0.0f) continue;
                float k = (1.0f + GROUND_MACRO * (ch->tone ? ch->tone[vz * GRID_VERTS + vx] : 0.0f)) / s[3];
                s[0] *= k, s[1] *= k, s[2] *= k;
            }
    }
    for (int i = 0; i < tris; i++) {
        const float *a = &ch->tri[i * TRI_ATTRS];
        bool ground = a[A_KIND] == KIND_GROUND;
        float light = a[A_LIGHT] * (ground && !g_ground_shader_ok ? g_tex_boost[ground_tex(a, a[A_SLOPE])] : 1.0f);
        bool own = !ch->gv;
        for (int k = 0; k < 3 && !own; k++) own = ch->gv[i * 3 + k] < 0 || acc[ch->gv[i * 3 + k]][3] <= 0.0f;
        Color base = own ? (ground ? ground_color(&t->look, a, a[A_H] - t->plain) : tree_color(&t->look, a)) : WHITE;
        for (int k = 0; k < 3; k++) {
            Color c = base;
            if (!own) {
                const float *s = acc[ch->gv[i * 3 + k]];
                c = (Color){ (unsigned char)fminf(s[0], 255.0f), (unsigned char)fminf(s[1], 255.0f), (unsigned char)fminf(s[2], 255.0f), 255 };
            }
            Color col = shade(c, light);
            unsigned char *dst = &mesh->colors[(i * 3 + k) * 4];
            dst[0] = col.r;
            dst[1] = col.g;
            dst[2] = col.b;
            dst[3] = 255;
        }
    }
    if (upload) UpdateMeshBuffer(*mesh, 3, mesh->colors, mesh->vertexCount * 4, 0);
}

// ------------------------------------------------------------------ construccion
typedef struct {
    float *v, *n, *attr, *uv;
    float *tile, *mat; // por vertice, para el shader del suelo: ver emit_tri
    short *gv;         // por vertice: su vertice de la rejilla del suelo (Chunk.gv), o -1
    int count, cap; // triangulos
    float local[6]; // coordenadas (u, v) dentro de la celda del atlas, de los tres vertices
    bool wall_z;    // en una pared, lo ancho de la textura sigue z (la pared mira hacia x); si no, x
    // Lo del triangulo de la rejilla que se esta armando (grid): su lugar en texturas de TEX_SPAN m (GROUND_PERIOD de
    // largo), la textura de los vecinos del otro lado de cada vertice (o la suya), la mancha grande y el vertice de la
    // rejilla de cada esquina.
    bool grid;
    float tile_uv[6], nb[3], macro[3];
    short corner[3];
} TriBuf;

// Un triangulo ya armado: sus vertices, sus datos y la (u, v) de cada vertice dentro de su celda del atlas (de 0 a 1).
// grid: un triangulo llano de la rejilla del suelo, que el shader del suelo mezcla con sus vecinos. Por vertice:
//  - uv: la celda del atlas, como sin shader (las paredes, las rocas y las matas la usan tal cual tambien con el);
//  - tile (texcoord2): el suelo en texturas de TEX_SPAN m, de 0 a GROUND_PERIOD; (-1, -1): la celda tal cual;
//  - mat (tangent): la textura del triangulo y las de sus vecinos del otro lado de cada vertice (la suya si no hay
//    mezcla: una pared, el borde con una pared);
//  - n (normal): x, y las baricentricas de los dos primeros vertices (1 en el suyo), z la mancha grande [-0,6, 0,6].
static void emit_tri(TriBuf *b, const Vector3 *p, const float *at, TerrainTex tt, const float *luv, bool grid) {
    const float cw = 1.0f / TEX_COLS, eps = 0.5f / (32.0f * TEX_COLS); // un margen para no tomar la celda vecina
    float u0 = (float)(tt % TEX_COLS) * cw, v0 = (float)(tt / TEX_COLS) * cw;
    for (int k = 0; k < 3; k++) {
        int v = b->count * 3 + k;
        b->v[v * 3 + 0] = p[k].x, b->v[v * 3 + 1] = p[k].y, b->v[v * 3 + 2] = p[k].z;
        b->uv[v * 2 + 0] = u0 + eps + Clamp(luv[k * 2], 0.0f, 1.0f) * (cw - 2.0f * eps);
        b->uv[v * 2 + 1] = v0 + eps + Clamp(luv[k * 2 + 1], 0.0f, 1.0f) * (cw - 2.0f * eps);
        b->tile[v * 2 + 0] = grid ? b->tile_uv[k * 2] : -1.0f;
        b->tile[v * 2 + 1] = grid ? b->tile_uv[k * 2 + 1] : -1.0f;
        b->mat[v * 4 + 0] = (float)tt;
        for (int e = 0; e < 3; e++) b->mat[v * 4 + 1 + e] = grid ? b->nb[e] : (float)tt;
        b->n[v * 3 + 0] = k == 0 ? 1.0f : 0.0f, b->n[v * 3 + 1] = k == 1 ? 1.0f : 0.0f;
        b->n[v * 3 + 2] = grid ? b->macro[k] : 0.0f;
        b->gv[v] = grid ? b->corner[k] : (short)-1;
    }
    memcpy(&b->attr[b->count * TRI_ATTRS], at, sizeof(float) * TRI_ATTRS);
    b->count++;
}

// Lo que queda de un poligono (convexo) de un lado del plano horizontal y = c (keep_above: arriba).
static int clip_y(const Vector3 *in, int n, float c, bool keep_above, Vector3 *out) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        Vector3 a = in[i], b = in[(i + 1) % n];
        bool ia = keep_above ? a.y >= c : a.y <= c, ib = keep_above ? b.y >= c : b.y <= c;
        if (ia) out[m++] = a;
        if (ia != ib) out[m++] = Vector3Lerp(a, b, (c - a.y) / (b.y - a.y));
    }
    return m;
}

static void push_tri(TriBuf *b, Vector3 p0, Vector3 p1, Vector3 p2, const float *attrs) {
    if (b->count >= b->cap) return;
    Vector3 n = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(p1, p0), Vector3Subtract(p2, p0)));
    float at[TRI_ATTRS];
    memcpy(at, attrs, sizeof(at));
    const Vector3 sun = Vector3Normalize((Vector3){ -0.45f, 1.0f, -0.3f });
    at[A_SLOPE] = 1.0f - n.y;
    at[A_LIGHT] = 0.55f + 0.45f * fmaxf(0.0f, Vector3DotProduct(n, sun)); // iluminacion horneada: cero costo en GPU
    // La celda del atlas: la del suelo; los arboles, las rocas y las matas, la blanca.
    bool ground = at[A_KIND] == KIND_GROUND;
    TerrainTex tt = ground ? ground_tex(at, at[A_SLOPE]) : TT_WHITE;
    Vector3 tri[3] = { p0, p1, p2 };
    float ymin = fminf(fminf(p0.y, p1.y), p2.y), ymax = fmaxf(fmaxf(p0.y, p1.y), p2.y);
    // Las paredes (los muros del borde, los barrancos, las laderas empinadas): la textura va de pie y sin
    // estirarse. La celda cubre TEX_SPAN m de ancho y de alto: el triangulo se corta en franjas horizontales de
    // TEX_SPAN m, cada una con su pedazo de la celda y su altura media en A_H (los estratos y las capas del hielo
    // quedan horizontales, de una franja cada uno); lo ancho sigue el eje de la pared que no mira (x o z, el de la
    // celda: las dos mitades de una celda iguales). Si no caben las franjas, la celda entera estirada.
    int k0 = (int)floorf((ymin + 0.02f) / TEX_SPAN), k1 = (int)floorf((ymax - 0.02f) / TEX_SPAN);
    bool wall = ground && at[A_SLOPE] > WALL_SLOPE;
    float hmin = b->wall_z ? fminf(fminf(p0.z, p1.z), p2.z) : fminf(fminf(p0.x, p1.x), p2.x);
    float ubase = floorf((hmin + 0.01f) / TEX_SPAN) * TEX_SPAN; // las celdas de 2 m no cruzan el borde de una de 8
    if (!wall || b->count + (k1 - k0 + 1) * 3 > b->cap) {
        float luv[6];
        float ybase = floorf(ymin / TEX_SPAN) * TEX_SPAN, yspan = fmaxf(TEX_SPAN, ymax - ybase);
        for (int k = 0; k < 3; k++) {
            luv[k * 2] = !ground ? 0.5f : wall ? ((b->wall_z ? tri[k].z : tri[k].x) - ubase) / TEX_SPAN : b->local[k * 2];
            luv[k * 2 + 1] = !ground ? 0.5f : wall ? 1.0f - (tri[k].y - ybase) / yspan : b->local[k * 2 + 1];
        }
        emit_tri(b, tri, at, tt, luv, b->grid && ground && !wall);
        return;
    }
    for (int k = k0; k <= k1; k++) {
        float lo = (float)k * TEX_SPAN, hi = lo + TEX_SPAN;
        Vector3 mid[5], poly[6];
        int np = clip_y(tri, 3, lo, true, mid);
        np = clip_y(mid, np, hi, false, poly);
        if (np < 3) continue;
        float ysum = 0.0f;
        for (int i = 0; i < np; i++) ysum += poly[i].y;
        at[A_H] = ysum / (float)np; // la franja: su altura (los colores por altura, de una franja cada uno)
        for (int i = 1; i + 1 < np; i++) {
            Vector3 f[3] = { poly[0], poly[i], poly[i + 1] };
            float luv[6];
            for (int q = 0; q < 3; q++) {
                luv[q * 2] = ((b->wall_z ? f[q].z : f[q].x) - ubase) / TEX_SPAN;
                luv[q * 2 + 1] = 1.0f - (f[q].y - lo) / TEX_SPAN; // lo de arriba de la imagen, arriba
            }
            emit_tri(b, f, at, tt, luv, false);
        }
    }
}

static uint32_t hash2(int x, int z, uint32_t seed) {
    uint32_t h = (uint32_t)x * 0x8DA6B343u ^ (uint32_t)z * 0xD8163841u ^ seed * 0xCB1AB31Fu;
    h ^= h >> 13;
    h *= 0x5BD1E995u;
    return h ^ (h >> 15);
}

// Una roca: un canto rodado facetado (anillo de 5 con alturas al azar y un tope), medio
// enterrado. at trae la region (desierto, costa) para el color.
static void push_rock(TriBuf *b, Vector3 base, float r, uint32_t h, const float *region_at) {
    float at[TRI_ATTRS];
    memcpy(at, region_at, sizeof(at));
    at[A_KIND] = KIND_ROCK;
    at[A_PATCH] = (float)(h & 0xFF) / 255.0f;
    at[A_H] = base.y + r * 0.5f;
    const int sides = 5;
    // En el desierto, bloques de arenisca: de costados altos y el tope chato e inclinado (las fotos), no cantos chatos.
    bool desert = region_at[A_DESERT] > 0.5f;
    float lift = desert ? 0.4f : 0.15f, step = desert ? 0.6f : 0.2f, crown = desert ? 0.95f : 0.7f, girth = desert ? 0.75f : 1.0f;
    Vector3 ring[5], top = { base.x + r * 0.15f, base.y + r * (crown + 0.5f * (float)((h >> 8) & 0xFF) / 255.0f), base.z - r * 0.1f };
    for (int i = 0; i < sides; i++) {
        float a = (float)i / sides * 2.0f * PI + (float)((h >> (i * 3)) & 7) * 0.08f;
        float rr = r * girth * (0.75f + 0.25f * (float)((h >> (i * 5 + 2)) & 3) / 3.0f);
        ring[i] = (Vector3){ base.x + cosf(a) * rr, base.y + r * (lift + step * (float)((h >> (i * 4 + 1)) & 3) / 3.0f), base.z + sinf(a) * rr };
    }
    for (int i = 0; i < sides; i++) {
        Vector3 p0 = ring[i], p1 = ring[(i + 1) % sides];
        Vector3 g0 = { p0.x * 1.0f, base.y - 0.4f, p0.z }, g1 = { p1.x, base.y - 0.4f, p1.z };
        push_tri(b, p0, top, p1, at);   // cara de arriba
        push_tri(b, g0, p0, p1, at);    // costado hasta el suelo
        push_tri(b, g0, p1, g1, at);
    }
}

// Una mata o arbusto: un domo bajo de 5 caras.
static void push_bush(TriBuf *b, Vector3 base, float r, float hgt, float patch, const float *region_at) {
    float at[TRI_ATTRS];
    memcpy(at, region_at, sizeof(at));
    at[A_KIND] = KIND_BUSH;
    at[A_PATCH] = patch;
    at[A_H] = base.y + hgt * 0.5f;
    const int sides = 5;
    Vector3 top = { base.x, base.y + hgt, base.z };
    for (int i = 0; i < sides; i++) {
        float a0 = (float)i / sides * 2.0f * PI + patch, a1 = (float)(i + 1) / sides * 2.0f * PI + patch;
        Vector3 p0 = { base.x + cosf(a0) * r, base.y + hgt * 0.35f, base.z + sinf(a0) * r }, p1 = { base.x + cosf(a1) * r, base.y + hgt * 0.35f, base.z + sinf(a1) * r };
        Vector3 g0 = { base.x + cosf(a0) * r * 0.7f, base.y - 0.1f, base.z + sinf(a0) * r * 0.7f }, g1 = { base.x + cosf(a1) * r * 0.7f, base.y - 0.1f, base.z + sinf(a1) * r * 0.7f };
        push_tri(b, p0, top, p1, at);
        push_tri(b, g0, p0, p1, at);
        push_tri(b, g0, p1, g1, at);
    }
}

// Rocas y matas por region (por celda de 3 m): pedreros en el altiplano y la costa,
// cantos rojizos en el desierto; matas en la estepa (mas junto al agua), sotobosque.
static float rock_density(const float *k) {
    return k[REGION_HIGHLAND] * 0.09f + k[REGION_FJORD] * 0.07f + k[REGION_DESERT] * 0.04f + k[REGION_FOREST] * 0.025f + k[REGION_STEPPE] * 0.018f;
}
static float bush_density(const float *k, float near_water) {
    return k[REGION_STEPPE] * (0.13f + 0.2f * near_water) + k[REGION_FOREST] * 0.10f + k[REGION_FJORD] * 0.08f + k[REGION_HIGHLAND] * 0.04f +
           k[REGION_DESERT] * (0.02f + 0.2f * near_water);
}

// Densidad de arboles: el bosque, tupido en sus rodales y suelto en sus claros (open, world_forest_open; clump, sus
// grupitos: flora_forest_trees); algunos en la costa y en las faldas del altiplano; pocos en la estepa (mas junto al
// agua; los bosquecillos, en tree_slot); ninguno en el desierto.
static float tree_density(const float *k, float near_water, float open, float clump) {
    return k[REGION_FOREST] * flora_forest_trees(open, clump) + k[REGION_FJORD] * 0.20f + k[REGION_HIGHLAND] * 0.10f +
           k[REGION_STEPPE] * (0.02f + 0.35f * near_water) + k[REGION_DESERT] * 0.25f * near_water; // sotos junto a rios y oasis
}

// Los grupitos de arboles de los claros del bosque, de 0 a 1 (un ruido de la semilla, cada ~25 m).
static float forest_clump(const Terrain *t, float x, float z) { return 0.5f + 0.5f * fbm2d(x * 0.04f, z * 0.04f, t->seed + 0xC1A5u, 2); }

// De 0 (en a) a 1 (en b), suave.
static float ramp01(float a, float b, float x) {
    float u = Clamp((x - a) / (b - a), 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}

// Las manchas de la estepa, de 0 a 1 (ruido suave de la semilla): los bosquecillos (cada ~90 m, en uno de cada doce
// lugares) y las matas, tupidas en unas manchas y ralas entre ellas (cada ~30 m).
static float steppe_grove(const Terrain *t, float x, float z) {
    return ramp01(0.64f, 0.76f, 0.5f + 0.5f * fbm2d(x * 0.011f, z * 0.011f, t->seed + 0x6A0Fu, 3));
}
static float steppe_scrub(const Terrain *t, float x, float z) {
    return ramp01(0.38f, 0.64f, 0.5f + 0.5f * fbm2d(x * 0.03f, z * 0.03f, t->seed + 0xB05Cu, 2));
}

// Claro alrededor de las estructuras y de los campamentos de tribus (ni arboles ni rocas encima).
static bool near_site(const World *w, float x, float z) {
    for (int i = 0; i < w->site_count; i++) {
        float dx = x - w->sites[i].x, dz = z - w->sites[i].z, r = w->sites[i].kind == SITE_ANCIENT_TOWN ? 38.0f : 32.0f;
        if (dx * dx + dz * dz < r * r) return true;
    }
    for (int i = 0; i < w->tribe_count; i++) {
        float dx = x - w->tribes[i].x, dz = z - w->tribes[i].z;
        if (dx * dx + dz * dz < 26.0f * 26.0f) return true;
    }
    for (int i = 0; i < w->cave_count; i++) { // la boca de una cueva y su peñasco (src/game/world_game.c), despejados
        float dx = x - w->caves[i].x, dz = z - w->caves[i].z;
        if (dx * dx + dz * dz < 12.0f * 12.0f) return true;
    }
    return false;
}

// ¿(x, z) a menos de r de un puente (uno largo, el del canal o el de un arroyo, con sus rampas)? Ni arboles, ni rocas, ni
// decorado encima.
static bool near_bridge(const Terrain *t, float x, float z, float r) {
    for (int i = 0; i < TERRAIN_PUENTES; i++)
        if (t->has_puente[i] && puente_cerca(&t->puente[i], x, z, r)) return true;
    return false;
}

// La malla del chunk: con el shader del suelo, tambien lo que mezcla cada triangulo con sus vecinos (emit_tri: en
// texcoord2, la normal y la tangente, que sin el no se usan).
static Model make_model(TriBuf *b) {
    Mesh mesh = { 0 };
    mesh.triangleCount = b->count;
    mesh.vertexCount = b->count * 3;
    mesh.vertices = MemAlloc(mesh.vertexCount * 3 * sizeof(float));
    mesh.normals = MemAlloc(mesh.vertexCount * 3 * sizeof(float));
    mesh.colors = MemAlloc(mesh.vertexCount * 4 * sizeof(unsigned char));
    mesh.texcoords = MemAlloc(mesh.vertexCount * 2 * sizeof(float));
    memcpy(mesh.vertices, b->v, mesh.vertexCount * 3 * sizeof(float));
    memcpy(mesh.normals, b->n, mesh.vertexCount * 3 * sizeof(float));
    memcpy(mesh.texcoords, b->uv, mesh.vertexCount * 2 * sizeof(float));
    if (g_ground_shader_ok) {
        mesh.texcoords2 = MemAlloc(mesh.vertexCount * 2 * sizeof(float));
        mesh.tangents = MemAlloc(mesh.vertexCount * 4 * sizeof(float));
        memcpy(mesh.texcoords2, b->tile, mesh.vertexCount * 2 * sizeof(float));
        memcpy(mesh.tangents, b->mat, mesh.vertexCount * 4 * sizeof(float));
    }
    Model m = LoadModelFromMesh(mesh);
    if (g_atlas.id) m.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = g_atlas;
    if (g_ground_shader_ok) m.materials[0].shader = g_ground_shader; // compartido: UnloadModel no lo descarga
    return m;
}

// Agua de un chunk: una malla continua sobre la rejilla del suelo (2 m), con el nivel del agua de la estacion
// en cada vertice. Los rios bajan en pendiente (sin escalones) y la orilla queda bajo el suelo (sin huecos): un
// vertice seco toma el nivel de sus vecinos con agua, asi el borde del agua se mete bajo la orilla. Cada
// vertice lleva el color de su agua (lago, rio, mar o deshielo turquesa) mezclado con el de su hielo; el
// hielo que aguanta va en su propia malla (sin el brillo de las ondas), y la espuma en otra.
static Texture2D g_water_tex, g_ice_tex, g_foam_tex;
static bool g_water_tex_tried;

// ---------------------------------------------------------------- el shader del agua (docs/AGUA.md, fase 4)
// Cada vertice de la malla del agua lleva (con el shader):
//  - texcoord: x la hondura (el agua sobre el suelo, m; negativa bajo la orilla), y la espuma de las rocas y los
//    rapidos [0, 1] (-1: un charco, sin espuma);
//  - texcoord2: la corriente (m/s; en los lagos y el mar, una deriva leve);
//  - normal: x el agua (0 lago o canal, 1 rio, 2 mar), y su hielo [0, 1] (calma las olas y la espuma).
// Las ondas y la espuma se piden respecto de un origen cerca del jugador (el chunk donde esta: salta de a 48 m),
// asi los numeros quedan chicos (mediump en Android). Por eso las ondas caben justas en 48 m (K1) y el tiempo
// del vertice vuelve a empezar cada 120 s (W1): al saltar, nada se mueve.
#define WATER_GLSL_VS \
    "ATTR vec3 vertexPosition;\n" \
    "ATTR vec2 vertexTexCoord;\n" \
    "ATTR vec2 vertexTexCoord2;\n" \
    "ATTR vec3 vertexNormal;\n" \
    "ATTR vec4 vertexColor;\n" \
    "uniform mat4 mvp;\n" \
    "uniform vec4 uOrigin;\n" /* xz: el origen; w: el tiempo (s, de 0 a 120) */ \
    "VARY vec2 vRel;\n" \
    "VARY vec2 vFlow;\n" \
    "VARY vec4 vColor;\n" \
    "VARY vec4 vInfo;\n" \
    "VARY float vGust;\n" \
    "VARY float vTime;\n" \
    "const float K1 = 0.1308997;\n" \
    "const float W1 = 0.0523599;\n" \
    "void main() {\n" \
    "    vec3 p = vertexPosition;\n" \
    "    vec2 rel = p.xz - uOrigin.xz;\n" \
    "    float t = uOrigin.w;\n" \
    "    float sea = step(1.5, vertexNormal.x);\n" \
    "    float river = step(0.5, vertexNormal.x) - sea;\n" \
    "    float calm = 1.0 - clamp(vertexNormal.y * 2.0, 0.0, 1.0);\n" \
    "    float depth = vertexTexCoord.x;\n" \
    "    float bob = 0.035 * sin(t * W1 * 22.0 + rel.x * K1 * 2.0 + rel.y * K1) * (1.0 - river);\n" \
    "    float swell = 0.12 * sin(t * W1 * 12.0 + rel.x * K1 - rel.y * K1) * smoothstep(1.0, 6.0, depth);\n" \
    "    float surge = 0.28 * sin(t * W1 * 16.0 + depth * 1.4 + 0.6 * sin(rel.x * K1 + rel.y * K1 * 2.0))\n" \
    "                * (1.0 - smoothstep(0.5, 3.5, depth));\n" \
    "    float lift = (bob + sea * (swell + surge)) * calm;\n" \
    "    p.y += lift;\n" \
    "    vRel = rel;\n" \
    "    vFlow = vertexTexCoord2;\n" \
    "    vColor = vertexColor;\n" \
    "    vInfo = vec4(depth + lift, vertexTexCoord.y, sea, vertexNormal.y);\n" \
    "    vGust = 0.07 * sin(rel.x * K1 * 2.0 + rel.y * K1 - t * W1 * 8.0) * (1.0 - river) * calm;\n" \
    "    vTime = t;\n" \
    "    gl_Position = mvp * vec4(p, 1.0);\n" \
    "}\n"
#define WATER_GLSL_FS \
    "uniform sampler2D texture0;\n" /* las ondas (assets/terrain/agua.png) */ \
    "uniform sampler2D texture1;\n" /* la espuma (assets/terrain/espuma.png) */ \
    "uniform vec4 colDiffuse;\n" \
    "uniform vec4 uPhase;\n" /* xy: las dos fases de la corriente [0, 1); zw: la deriva de la segunda onda */ \
    "uniform vec4 uPulse;\n" /* x: el latido de la espuma [-1, 1] */ \
    "uniform vec4 uBodies[8];\n" /* quien esta en el agua: xy donde, z el radio, w cuanta espuma */ \
    "VARY vec2 vRel;\n" \
    "VARY vec2 vFlow;\n" \
    "VARY vec4 vColor;\n" \
    "VARY vec4 vInfo;\n" \
    "VARY float vGust;\n" \
    "VARY float vTime;\n" \
    "void main() {\n" \
    "    vec2 uv = vRel / 6.0;\n" \
    "    vec2 fuv = vRel / 12.0;\n" \
    "    vec2 f = vFlow * (1.6 / 6.0);\n" /* lo que avanza la corriente en un ciclo de 1,6 s */ \
    "    float blend = abs(1.0 - 2.0 * uPhase.x);\n" \
    "    float ra = TEX(texture0, uv - f * uPhase.x).r;\n" \
    "    float rb = TEX(texture0, uv - f * uPhase.y + vec2(0.37, 0.61)).r;\n" \
    "    float ripple = mix(ra, rb, blend);\n" \
    "    float r2 = TEX(texture0, uv * 0.75 + uPhase.zw).r;\n" \
    "    float shade = 0.5 * (ripple + r2) + vGust;\n" /* como antes: la textura (0,84 de promedio) por el color */ \
    "    float glint = smoothstep(0.9, 0.98, min(ripple, r2 + 0.03));\n" \
    "    float na = TEX(texture1, fuv - f * 0.5 * uPhase.x).r;\n" \
    "    float nb = TEX(texture1, fuv - f * 0.5 * uPhase.y + vec2(0.5, 0.5)).r;\n" \
    "    float noise = mix(na, nb, blend);\n" \
    "    float sea = vInfo.z;\n" \
    "    float ice = vInfo.w;\n" \
    "    float depth = max(vInfo.x, 0.0);\n" \
    "    float maxDepth = mix(3.2, 8.0, sea);\n" /* la hondura: clara y transparente junto a la orilla (se ve el lecho); teal oscuro y opaca en lo hondo */ \
    "    float dk = smoothstep(0.0, maxDepth, depth);\n" \
    "    vec3 shallowC = mix(vColor.rgb, vec3(0.36, 0.70, 0.72), 0.55) + vec3(0.05, 0.07, 0.04);\n" \
    "    vec3 deepC = vColor.rgb * mix(0.70, 0.86, sea);\n" \
    "    vec3 base = mix(shallowC, deepC, dk);\n" \
    "    float alpha = mix(0.42, 0.94, smoothstep(0.0, maxDepth * 0.6, depth));\n" \
    "    float shore = vInfo.x < 0.0 ? 0.0 : 1.0 - smoothstep(0.0, mix(0.3, 1.1, sea), depth);\n" \
    "    float foam = shore * smoothstep(0.62 - 0.32 * shore, 0.8, noise + 0.12 * uPulse.x * (0.4 + sea));\n" \
    "    foam = max(foam, max(vInfo.y, 0.0) * smoothstep(0.42, 0.72, noise));\n" \
    "    for (int i = 0; i < 8; i++) {\n" \
    "        vec4 b = uBodies[i];\n" \
    "        float d = length(vRel - b.xy);\n" \
    "        float ring = 1.0 - smoothstep(0.0, 0.2, abs(d - b.z));\n" \
    "        float inner = 1.0 - smoothstep(0.0, b.z, d);\n" \
    "        foam = max(foam, b.w * max(ring, 0.6 * inner) * smoothstep(0.25, 0.55, noise + 0.2));\n" \
    "    }\n" \
    "    foam *= 1.0 - clamp(ice * 2.0, 0.0, 1.0);\n" \
    /* Los causticos: dos capas de celdas que cruzan despacio en lo bajo (la luz del sol en el lecho); el tiempo */ \
    /* vuelve a empezar cada 120 s (W1) y las vueltas son enteras ahi, asi que no saltan. */ \
    "    float shallow = (1.0 - smoothstep(0.35, 1.8, depth)) * step(0.0, vInfo.x) * (1.0 - ice);\n" \
    "    float tt = vTime / 120.0;\n" \
    "    vec2 cuv = vRel / 5.0;\n" \
    "    float ca = TEX(texture1, cuv + vec2(4.0, 2.0) * tt).r;\n" \
    "    float cb = TEX(texture1, cuv * 1.35 + vec2(0.31, 0.17) + vec2(-3.0, 5.0) * tt).r;\n" \
    "    float caus = smoothstep(0.72, 0.95, min(ca, cb));\n" \
    "    vec3 col = base * shade + glint * 0.16 * (1.0 - ice);\n" \
    "    col += vec3(1.0, 0.95, 0.78) * caus * shallow * 0.20 * (0.65 + 0.35 * ripple);\n" \
    "    col = mix(col, vec3(0.96, 0.98, 1.0), foam * 0.92);\n" \
    "    float outA = mix(mix(alpha, vColor.a, ice), 0.96, foam);\n" \
    "    FRAG = vec4(col, outA) * colDiffuse;\n" \
    "}\n"
static const char WATER_VS_330[] = "#version 330\n#define ATTR in\n#define VARY out\n" WATER_GLSL_VS;
static const char WATER_FS_330[] = "#version 330\n#define VARY in\n#define TEX texture\n#define FRAG finalColor\nout vec4 finalColor;\n" WATER_GLSL_FS;
// En GLSL ES el vertice va en highp, como el shader por defecto de raylib (CMakeLists.txt): las mallas del agua van en
// coordenadas del mundo y en muchos moviles (y en Mesa) mediump es de 16 bits, que lejos del origen las deforma.
static const char WATER_VS_100[] = "#version 100\nprecision highp float;\n#define ATTR attribute\n#define VARY varying\n" WATER_GLSL_VS;
static const char WATER_FS_100[] = "#version 100\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
                                   "#define VARY varying\n#define TEX texture2D\n#define FRAG gl_FragColor\n" WATER_GLSL_FS;

static Shader g_water_shader;
static bool g_water_shader_ok, g_water_shader_off;
static int g_wloc_origin, g_wloc_phase, g_wloc_pulse, g_wloc_bodies;
static Vector4 g_ripples[TERRAIN_RIPPLES]; // x, z del mundo, radio y cuanta espuma
static int g_ripple_count;

// El shader del agua: GLSL ES 100 con OpenGL ES (Android), GLSL 330 con OpenGL 3.3. Sin el (no compila, o
// falta la textura de la espuma), el agua de antes.
static void load_water_shader(void) {
    if (g_water_shader_off) return;
    int v = rlGetVersion();
    bool es = v == RL_OPENGL_ES_20 || v == RL_OPENGL_ES_30;
    if (!es && v != RL_OPENGL_33 && v != RL_OPENGL_43) return; // OpenGL 1.1 o 2.1: sin shader
    Shader sh = LoadShaderFromMemory(es ? WATER_VS_100 : WATER_VS_330, es ? WATER_FS_100 : WATER_FS_330);
    if (!IsShaderValid(sh) || sh.id == rlGetShaderIdDefault()) {
        TraceLog(LOG_WARNING, "ESTEPA: el shader del agua no compilo: el agua de antes");
        return;
    }
    g_water_shader = sh;
    g_wloc_origin = GetShaderLocation(sh, "uOrigin");
    g_wloc_phase = GetShaderLocation(sh, "uPhase");
    g_wloc_pulse = GetShaderLocation(sh, "uPulse");
    g_wloc_bodies = GetShaderLocation(sh, "uBodies[0]");
    if (g_wloc_bodies < 0) g_wloc_bodies = GetShaderLocation(sh, "uBodies");
    g_water_shader_ok = g_water_tex.id && g_foam_tex.id;
    if (!g_water_shader_ok) UnloadShader(sh), g_water_shader = (Shader){ 0 };
    else TraceLog(LOG_INFO, "ESTEPA: el agua con su shader (GLSL %s)", es ? "ES 100" : "330"); // el CI lo busca
}

bool terrain_water_shader(void) { return g_water_shader_ok; }

// ---------------------------------------------------------------- el shader del suelo (docs/PLAN_MOTOR_PRESTADO.md)
// Las ideas del shader de Terrain3D (MIT), al pixel y en GLSL ES 100 (sin arreglos de texturas ni textureGrad: el
// atlas, como siempre, con el filtro al mas cercano y sin mipmaps):
//  - la mezcla por alturas: cerca del borde con un vecino de otra textura (BAND del triangulo, en baricentricas),
//    gana en cada pixel la de mas relieve (el brillo de su texel), no un degradé: la grava asoma entre el pasto y la
//    arena entra por las grietas de la arcilla. En el borde las dos pesan lo mismo, de los dos lados: sin costura.
//  - sin repeticion (detiling): cada textura, dos veces (la de siempre, de TEX_SPAN m, y otra girada un cuarto de
//    vuelta, a 3/4 y corrida); en cada pixel, la de mas relieve mas la mancha grande (un ruido de 40 m: emit_tri). Las
//    dos son continuas, asi que no hay costuras, y el patron de 8 m se pierde. Las texturas con direccion (las ondas
//    de la arena, los estratos, el muro de hielo y los seracs) no se giran.
//  - cada texel, al centro de su pixel del atlas (floor + 0,5): nitido y sin tomar la celda vecina.
// Las paredes (sus franjas), las rocas y las matas, como sin shader: la celda tal cual (texcoord2 negativo). El color
// de la estacion y la luz horneada van en el vertice, como siempre; el brillo de cada textura (g_tex_boost), en el
// shader (cada una el suyo: la mezcla no salta de brillo). El lugar en texturas va de 0 a GROUND_PERIOD (8: 64 m),
// numeros chicos para mediump; la textura girada, a 3/4, cabe justa (6 vueltas) y tampoco salta al volver a 0.
#define GROUND_PERIOD 8
#define GROUND_GLSL_VS \
    "ATTR vec3 vertexPosition;\n" \
    "ATTR vec2 vertexTexCoord;\n" \
    "ATTR vec2 vertexTexCoord2;\n" \
    "ATTR vec3 vertexNormal;\n" \
    "ATTR vec4 vertexTangent;\n" \
    "ATTR vec4 vertexColor;\n" \
    "uniform mat4 mvp;\n" \
    "uniform float uBoost[16];\n" \
    "VARY vec4 vColor;\n" \
    "VARY vec4 vMat;\n" \
    "VARY vec4 vBoost;\n" \
    "VARY vec4 vBary;\n" \
    "VARY vec4 vTile;\n" \
    "void main() {\n" \
    "    vColor = vertexColor;\n" \
    "    vMat = vertexTangent;\n" \
    "    vBoost = vec4(uBoost[int(vertexTangent.x + 0.5)], uBoost[int(vertexTangent.y + 0.5)],\n" \
    "                  uBoost[int(vertexTangent.z + 0.5)], uBoost[int(vertexTangent.w + 0.5)]);\n" \
    "    vBary = vec4(vertexNormal.xy, 1.0 - vertexNormal.x - vertexNormal.y, vertexNormal.z);\n" \
    "    vTile = vec4(vertexTexCoord2, vertexTexCoord);\n" \
    "    gl_Position = mvp * vec4(vertexPosition, 1.0);\n" \
    "}\n"
#define GROUND_GLSL_FS \
    "uniform sampler2D texture0;\n" /* el atlas: 4x4 celdas de 32 px */ \
    "uniform vec4 colDiffuse;\n" \
    "VARY vec4 vColor;\n" \
    "VARY vec4 vMat;\n" /* la textura del triangulo y las de sus vecinos del otro lado de cada vertice */ \
    "VARY vec4 vBoost;\n" \
    "VARY vec4 vBary;\n" /* las baricentricas y la mancha grande */ \
    "VARY vec4 vTile;\n" /* xy: el lugar en texturas (negativo: la celda tal cual); zw: la celda tal cual */ \
    "const float BAND = 0.5;\n" /* hasta donde entra el vecino (en baricentricas: la mitad del triangulo) */ \
    "const float RELIEF = 1.6;\n" /* cuanto pesa el relieve de la textura en la mezcla */ \
    "vec2 cellUV(float m, vec2 t) {\n" \
    "    vec2 c = vec2(mod(m, 4.0), floor(m * 0.25));\n" \
    "    return (c * 32.0 + floor(fract(t) * 32.0) + 0.5) * (1.0 / 128.0);\n" \
    "}\n" \
    "float lum(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }\n" \
    "vec4 layer(float m) {\n" /* la textura m en este pixel, sin repeticion; en a, su relieve */ \
    "    vec4 a = TEX(texture0, cellUV(m, vTile.xy));\n" \
    "    bool turn = m != 5.0 && m != 6.0 && m != 11.0 && m != 14.0;\n" \
    "    vec2 t2 = (turn ? vec2(vTile.y, -vTile.x) : vTile.xy) * 0.75 + vec2(0.37, 0.61);\n" \
    "    vec4 b = TEX(texture0, cellUV(m, t2));\n" \
    "    float la = lum(a.rgb), lb = lum(b.rgb);\n" \
    "    return lb - la + vBary.w > 0.0 ? vec4(b.rgb, lb) : vec4(a.rgb, la);\n" \
    "}\n" \
    "void main() {\n" \
    "    vec4 c;\n" \
    "    float boost = vBoost.x;\n" \
    "    if (vTile.x < 0.0) {\n" \
    "        c = TEX(texture0, vTile.zw);\n" \
    "    } else {\n" \
    "        float m0 = floor(vMat.x + 0.5), m1 = floor(vMat.y + 0.5), m2 = floor(vMat.z + 0.5), m3 = floor(vMat.w + 0.5);\n" \
    "        vec3 w = 0.5 * clamp(1.0 - vBary.xyz / BAND, 0.0, 1.0) * vec3(step(0.5, abs(m1 - m0)), step(0.5, abs(m2 - m0)), step(0.5, abs(m3 - m0)));\n" \
    "        c = layer(m0);\n" \
    "        float best = 1.0 - w.x - w.y - w.z + c.a * RELIEF;\n" \
    "        if (w.x > 0.0 && m1 != m0) {\n" \
    "            vec4 s = layer(m1);\n" \
    "            if (w.x + s.a * RELIEF > best) { best = w.x + s.a * RELIEF; c = s; boost = vBoost.y; }\n" \
    "        }\n" \
    "        if (w.y > 0.0 && m2 != m0) {\n" \
    "            vec4 s = layer(m2);\n" \
    "            if (w.y + s.a * RELIEF > best) { best = w.y + s.a * RELIEF; c = s; boost = vBoost.z; }\n" \
    "        }\n" \
    "        if (w.z > 0.0 && m3 != m0) {\n" \
    "            vec4 s = layer(m3);\n" \
    "            if (w.z + s.a * RELIEF > best) { c = s; boost = vBoost.w; }\n" \
    "        }\n" \
    "    }\n" \
    "    FRAG = vec4(vColor.rgb * c.rgb * boost, vColor.a) * colDiffuse;\n" \
    "}\n"
static const char GROUND_VS_330[] = "#version 330\n#define ATTR in\n#define VARY out\n" GROUND_GLSL_VS;
static const char GROUND_FS_330[] = "#version 330\n#define VARY in\n#define TEX texture\n#define FRAG finalColor\nout vec4 finalColor;\n" GROUND_GLSL_FS;
static const char GROUND_VS_100[] = "#version 100\nprecision highp float;\n#define ATTR attribute\n#define VARY varying\n" GROUND_GLSL_VS;
static const char GROUND_FS_100[] = "#version 100\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
                                    "#define VARY varying\n#define TEX texture2D\n#define FRAG gl_FragColor\n" GROUND_GLSL_FS;

// El shader del suelo, con el atlas (terrain_init): GLSL ES 100 con OpenGL ES, GLSL 330 con OpenGL 3.3. Sin el (no
// compila, OpenGL 1.1 o 2.1, o --sin-shader), el suelo de antes: cada triangulo con su celda del atlas.
static void load_ground_shader(void) {
    if (g_ground_shader_off || !g_atlas.id) return;
    int v = rlGetVersion();
    bool es = v == RL_OPENGL_ES_20 || v == RL_OPENGL_ES_30;
    if (!es && v != RL_OPENGL_33 && v != RL_OPENGL_43) return;
    Shader sh = LoadShaderFromMemory(es ? GROUND_VS_100 : GROUND_VS_330, es ? GROUND_FS_100 : GROUND_FS_330);
    if (!IsShaderValid(sh) || sh.id == rlGetShaderIdDefault()) {
        TraceLog(LOG_WARNING, "ESTEPA: el shader del suelo no compilo: el suelo de antes");
        return;
    }
    int loc = GetShaderLocation(sh, "uBoost[0]");
    if (loc < 0) loc = GetShaderLocation(sh, "uBoost");
    if (loc >= 0) SetShaderValueV(sh, loc, g_tex_boost, SHADER_UNIFORM_FLOAT, 16);
    g_ground_shader = sh;
    g_ground_shader_ok = true;
    TraceLog(LOG_INFO, "ESTEPA: el suelo con su shader (GLSL %s)", es ? "ES 100" : "330"); // el CI lo busca
}

bool terrain_ground_shader(void) { return g_ground_shader_ok; }
void terrain_ground_shader_off(void) { g_ground_shader_off = true; }

// El radio aproximado de cada formacion, en m (antes de su escala).
static float feature_radius(int kind) {
    return kind == VF_BOULDER ? 1.1f : kind == VF_BASALT ? 3.2f : kind == VF_SEA_STACK ? 4.4f : kind == VF_ICEBERG ? 4.0f : kind == VF_FLOE ? 3.0f
         : kind == VF_MESA ? 8.0f : kind == VF_ARCH ? 9.0f : kind == VF_HOODOO ? 3.0f : 3.5f;
}

int terrain_decor_count(const Terrain *t, int per_class[DECOR_CLASSES]) {
    int n = 0;
    for (int c = 0; c < DECOR_CLASSES; c++) per_class[c] = 0;
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded) continue;
        for (int k = 0; k < ch->decor_count; k++, n++) per_class[decor_norm((DecorKind)ch->decor[k].kind)->cls]++;
    }
    return n;
}

static float chunk_decor_radius(const ChunkDecor *d);

bool terrain_near_feature(const Terrain *t, float x, float z, float margin) {
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded) continue;
        for (int k = 0; k < ch->feat_count; k++) {
            const ChunkFeature *f = &ch->feat[k];
            float r = feature_radius(f->kind) * f->scale + margin;
            if ((x - f->x) * (x - f->x) + (z - f->z) * (z - f->z) < r * r) return true;
        }
        for (int k = 0; k < ch->decor_count; k++) { // las rocas, colinas y arboles del decorado (no lo chico)
            const ChunkDecor *d = &ch->decor[k];
            if (decor_norm((DecorKind)d->kind)->cls == DECOR_CLASS_FOOT) continue;
            float r = chunk_decor_radius(d) * 0.8f + margin;
            if ((x - d->x) * (x - d->x) + (z - d->z) * (z - d->z) < r * r) return true;
        }
    }
    return false;
}
#define SHELTER_STANDOFF 0.9f // m: del borde de la roca (o del tronco) hacia afuera, para el tiempo duro
// El punto al resguardo de una roca o formacion de radio rad en (cx, cz), del lado de (x, z), a un paso de su borde.
static bool shelter_beside(float cx, float cz, float rad, float x, float z, float *best, float *sx, float *sz) {
    float dx = x - cx, dz = z - cz, d = sqrtf(dx * dx + dz * dz), off = rad + SHELTER_STANDOFF;
    if (d - *best > rad + 2.0f) return false;
    if (d > 0.05f) dx = dx / d * off, dz = dz / d * off;
    else dx = off, dz = 0.0f;
    float px = cx + dx, pz = cz + dz, dd = sqrtf((x - px) * (x - px) + (z - pz) * (z - pz));
    if (dd >= *best) return false;
    *best = dd, *sx = px, *sz = pz;
    return true;
}

bool terrain_shelter_near(const Terrain *t, float x, float z, float range, float *sx, float *sz) {
    if (!t || range <= 0.0f) return false;
    float best = range;
    bool found = false;
    if (t->world) { // las cuevas: el umbral, delante de la boca
        for (int i = 0; i < t->world->cave_count; i++) {
            const Cave *c = &t->world->caves[i];
            float px = c->x - sinf(c->yaw) * 2.6f, pz = c->z - cosf(c->yaw) * 2.6f;
            float dx = x - px, dz = z - pz, d = sqrtf(dx * dx + dz * dz);
            if (d < best) best = d, *sx = px, *sz = pz, found = true;
        }
    }
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded) continue;
        for (int k = 0; k < ch->tree_count; k++) { // bajo la copa, junto al tronco
            const ChunkTree *tr = &ch->trees[k];
            float dx = x - tr->x, dz = z - tr->z, d = sqrtf(dx * dx + dz * dz);
            if (d - best > 3.0f) continue;
            float off = SHELTER_STANDOFF + 0.35f * tr->scale;
            if (d > 0.05f) dx = dx / d * off, dz = dz / d * off;
            else dx = off, dz = 0.0f;
            float px = tr->x + dx, pz = tr->z + dz, dd = sqrtf((x - px) * (x - px) + (z - pz) * (z - pz));
            if (dd < best) best = dd, *sx = px, *sz = pz, found = true;
        }
        for (int k = 0; k < ch->rock_count; k++) { // las rocas que se alzan (las de prop_slot)
            const ChunkRock *rk = &ch->rocks[k];
            if (shelter_beside(rk->x, rk->z, rk->r, x, z, &best, sx, sz)) found = true;
        }
        for (int k = 0; k < ch->feat_count; k++) { // las formaciones de roca de los voxeles (no el hielo)
            const ChunkFeature *f = &ch->feat[k];
            int kind = f->kind;
            if (kind != VF_BASALT && kind != VF_SEA_STACK && kind != VF_BOULDER && kind != VF_HOODOO && kind != VF_MESA &&
                kind != VF_CHALK && kind != VF_ARCH) continue;
            if (shelter_beside(f->x, f->z, feature_radius(kind) * f->scale, x, z, &best, sx, sz)) found = true;
        }
        for (int k = 0; k < ch->decor_count; k++) { // las rocas del decorado (de la cresta a la roca baja)
            const ChunkDecor *d = &ch->decor[k];
            if (!decor_climbable((DecorKind)d->kind)) continue;
            if (shelter_beside(d->x, d->z, chunk_decor_radius(d) * 0.85f, x, z, &best, sx, sz)) found = true;
        }
    }
    return found;
}

// Las rocas de un trozo como cupulas sobre su planta: las de prop_slot (circulos) y las del decorado que se trepan
// (capsulas a lo largo de su X), de su base a su punta.
typedef struct {
    float cx, cz, ux, uz, half, r, base, top;
} RockShape;
#define ROCK_SHAPES_MAX (CHUNK_ROCKS + CHUNK_DECOR)
static int rock_shapes(const Chunk *ch, RockShape *out) {
    int n = 0;
    for (int k = 0; k < ch->rock_count; k++) {
        const ChunkRock *rk = &ch->rocks[k];
        out[n++] = (RockShape){ rk->x, rk->z, 1.0f, 0.0f, 0.0f, rk->r, rk->y, rk->top };
    }
    for (int k = 0; k < ch->decor_count; k++) {
        const ChunkDecor *d = &ch->decor[k];
        float r, half;
        if (!decor_climbable((DecorKind)d->kind) || decor_collider((DecorKind)d->kind, &r, &half) == DECOR_HIT_NONE) continue;
        out[n++] = (RockShape){ d->x, d->z, cosf(d->yaw), -sinf(d->yaw), half * d->scale * d->stretch, r * d->scale, d->y,
                                d->y + decor_norm((DecorKind)d->kind)->height * d->scale };
    }
    return n;
}
// La superficie de una roca a dist del eje de su planta (o -1e9 fuera).
static float rock_height(const RockShape *s, float dist) {
    float q2 = dist * dist / (s->r * s->r);
    return q2 >= 1.0f ? -1e9f : s->base + (s->top - s->base) * sqrtf(1.0f - q2);
}
// Lo mas cerca del eje de la planta de una roca: el punto del eje y la distancia.
static float rock_axis(const RockShape *s, float x, float z, float *ax, float *az) {
    float dx = x - s->cx, dz = z - s->cz, a = fminf(fmaxf(dx * s->ux + dz * s->uz, -s->half), s->half);
    *ax = s->cx + s->ux * a, *az = s->cz + s->uz * a;
    return sqrtf((x - *ax) * (x - *ax) + (z - *az) * (z - *az));
}


// Una forma mas para terrain_obstacles, si cabe y si su contorno (de extent alrededor de su centro) llega a menos de
// range de (x, z).
static void add_obstacle(SweepShape *out, int *n, int max, SweepShape s, float extent, float x, float z, float range) {
    float dx = s.x - x, dz = s.z - z, near = range + extent;
    if (*n >= max || dx * dx + dz * dz > near * near) return;
    out[(*n)++] = s;
}

int terrain_obstacles(const Terrain *t, float x, float z, float y, float range, float reach, SweepShape *out, int max) {
    int ccx = (int)floorf(x / CHUNK_SIZE), ccz = (int)floorf(z / CHUNK_SIZE), n = 0;
    RockShape rs[ROCK_SHAPES_MAX];
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded || abs(ch->cx - ccx) > 1 || abs(ch->cz - ccz) > 1) continue;
        for (int k = 0; k < ch->tree_count; k++) { // el tronco
            const ChunkTree *tr = &ch->trees[k];
            float r = 0.3f + 0.15f * tr->scale;
            add_obstacle(out, &n, max, (SweepShape){ SWEEP_CIRCLE, tr->x, tr->z, 1.0f, 0.0f, 0.0f, 0.0f, r }, r, x, z, range);
        }
        // Las rocas: lo que de su cupula pasa de reach sobre los pies, una planta mas chica (rock_height a esa altura);
        // lo demas se trepa. Con la cupula entera por debajo, nada.
        int nr = rock_shapes(ch, rs);
        for (int k = 0; k < nr; k++) {
            const RockShape *s = &rs[k];
            float top = y + reach;
            if (top >= s->top) continue;
            float q = (top - s->base) / fmaxf(s->top - s->base, 1e-3f), r = top <= s->base ? s->r : s->r * sqrtf(1.0f - q * q);
            if (r < 0.01f) continue;
            SweepShape sh = { s->half > 0.0f ? SWEEP_CAPSULE : SWEEP_CIRCLE, s->cx, s->cz, s->ux, s->uz, s->half, 0.0f, r };
            add_obstacle(out, &n, max, sh, s->half + r, x, z, range);
        }
        for (int k = 0; k < ch->decor_count; k++) {
            const ChunkDecor *d = &ch->decor[k];
            float r, half;
            if (decor_climbable((DecorKind)d->kind)) continue; // (las rocas, arriba)
            DecorHit hit = decor_collider((DecorKind)d->kind, &r, &half);
            if (hit == DECOR_HIT_NONE || d->y + decor_norm((DecorKind)d->kind)->height * d->scale < y + 0.45f) continue;
            r *= d->scale, half *= d->scale * d->stretch;
            float ux = cosf(d->yaw), uz = -sinf(d->yaw); // su X en el mundo
            if (hit == DECOR_HIT_POSTS) { // dos postes, en las puntas de su X
                for (int e = -1; e <= 1; e += 2) {
                    SweepShape post = { SWEEP_CIRCLE, d->x + ux * half * (float)e, d->z + uz * half * (float)e, 1.0f, 0.0f, 0.0f, 0.0f, r };
                    add_obstacle(out, &n, max, post, r, x, z, range);
                }
            } else if (hit == DECOR_HIT_CIRCLE) {
                add_obstacle(out, &n, max, (SweepShape){ SWEEP_CIRCLE, d->x, d->z, 1.0f, 0.0f, 0.0f, 0.0f, r }, r, x, z, range);
            } else {
                add_obstacle(out, &n, max, (SweepShape){ SWEEP_CAPSULE, d->x, d->z, ux, uz, half, 0.0f, r }, half + r, x, z, range);
            }
        }
    }
    for (int i = 0; i < TERRAIN_PUENTES && n < max; i++) // los puentes largos: sus barandas, a la altura del tablero; sus pilas, debajo
        if (t->has_puente[i]) n += puente_obstaculos(&t->puente[i], x, z, y, range, out + n, max - n);
    for (int i = 0; i < t->murallas && n < max; i++) // las murallas: sus muros abajo; arriba, sus parapetos y almenas
        n += muralla_obstaculos(&t->muralla[i], x, z, y, range, out + n, max - n);
    for (int i = 0; i < t->quemadas && n < max; i++) // las tierras quemadas: sus ruinas y los troncos de sus arboles muertos
        n += quemada_obstaculos(&t->quemada[i], x, z, range, out + n, max - n);
    return n;
}

float terrain_deck(const Terrain *t, float x, float z, float y) {
    float best = -1e9f;
    int ccx = (int)floorf(x / CHUNK_SIZE), ccz = (int)floorf(z / CHUNK_SIZE);
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded || abs(ch->cx - ccx) > 1 || abs(ch->cz - ccz) > 1) continue;
        for (int k = 0; k < ch->decor_count; k++) {
            const ChunkDecor *d = &ch->decor[k];
            if (d->kind != DECOR_PUENTE && d->kind != DECOR_MUELLE && d->kind != DECOR_MUELLE_FIN && d->kind != DECOR_TARIMA) continue;
            float ux = cosf(d->yaw), uz = -sinf(d->yaw), dx = x - d->x, dz = z - d->z;
            float deck = decor_deck((DecorKind)d->kind, d->scale, d->stretch, dx * ux + dz * uz, -dx * uz + dz * ux);
            if (deck >= 0.0f && deck + d->y > best && y >= deck + d->y - 0.6f) best = deck + d->y;
        }
    }
    for (int i = 0; i < TERRAIN_PUENTES; i++) { // los puentes largos: sus rampas, sus tramos y su arco
        float deck = t->has_puente[i] ? puente_tablero(&t->puente[i], x, z, NULL) : -1e9f;
        if (deck > best && y >= deck - 0.6f) best = deck;
    }
    for (int i = 0; i < t->murallas; i++) { // las murallas: el adarve, las escaleras y la terraza de las torres
        float deck = muralla_adarve(&t->muralla[i], x, z, y, NULL);
        if (deck > best) best = deck;
    }
    return best;
}

float terrain_ground(const Terrain *t, float x, float z, float y_hint, float reach) {
    float ground = fmaxf(terrain_height(t, x, z), terrain_deck(t, x, z, y_hint));
    int ccx = (int)floorf(x / CHUNK_SIZE), ccz = (int)floorf(z / CHUNK_SIZE);
    RockShape rs[ROCK_SHAPES_MAX];
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded || abs(ch->cx - ccx) > 1 || abs(ch->cz - ccz) > 1) continue;
        int n = rock_shapes(ch, rs);
        for (int k = 0; k < n; k++) {
            float ax, az, top = rock_height(&rs[k], rock_axis(&rs[k], x, z, &ax, &az));
            if (top > ground && y_hint >= top - reach) ground = top;
        }
    }
    return ground;
}

int terrain_ground_kind(const Terrain *t, float x, float z, float y) {
    float h = terrain_height(t, x, z);
    if (y < h + 0.12f) return 0; // en el suelo
    int ccx = (int)floorf(x / CHUNK_SIZE), ccz = (int)floorf(z / CHUNK_SIZE);
    RockShape rs[ROCK_SHAPES_MAX];
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded || abs(ch->cx - ccx) > 1 || abs(ch->cz - ccz) > 1) continue;
        for (int k = 0; k < ch->decor_count; k++) {
            const ChunkDecor *d = &ch->decor[k];
            if (d->kind != DECOR_PUENTE && d->kind != DECOR_MUELLE && d->kind != DECOR_MUELLE_FIN && d->kind != DECOR_TARIMA) continue;
            float ux = cosf(d->yaw), uz = -sinf(d->yaw), dx = x - d->x, dz = z - d->z;
            float deck = decor_deck((DecorKind)d->kind, d->scale, d->stretch, dx * ux + dz * uz, -dx * uz + dz * ux);
            if (deck >= 0.0f && fabsf(deck + d->y - y) < 0.3f) return 1;
        }
        int n = rock_shapes(ch, rs);
        for (int k = 0; k < n; k++) {
            float ax, az, top = rock_height(&rs[k], rock_axis(&rs[k], x, z, &ax, &az));
            if (top > h + 0.12f && fabsf(top - y) < 0.35f) return 2;
        }
    }
    for (int i = 0; i < TERRAIN_PUENTES; i++) { // un puente: la rampa es de piedra; los tramos y el arco, de tablas
        PuenteModulo m = PUENTE_TRAMO;
        const PuenteLargo *pl = &t->puente[i];
        float deck = t->has_puente[i] ? puente_tablero(pl, x, z, &m) : -1e9f;
        if (fabsf(deck - y) >= 0.3f) continue;
        if (m == PUENTE_COMPLETO) // el completo de un arroyo (su unica pieza): de piedra fuera de sus estribos
            return fabsf((x - pl->x) * pl->ux + (z - pl->z) * pl->uz) > PUENTE_ESTRIBO * pl->pieza[0].stretch ? 2 : 1;
        return m == PUENTE_RAMPA ? 2 : 1;
    }
    for (int i = 0; i < t->murallas; i++) { // una muralla: el adarve, la escalera o la terraza de una torre
        int piso = 0;
        if (fabsf(muralla_adarve(&t->muralla[i], x, z, y, &piso) - y) < 0.3f) return piso;
    }
    return 0;
}

void terrain_water_shader_off(void) { g_water_shader_off = true; }

void terrain_set_ripples(const Vector4 *bodies, int count) {
    g_ripple_count = count < 0 ? 0 : count > TERRAIN_RIPPLES ? TERRAIN_RIPPLES : count;
    for (int i = 0; i < g_ripple_count; i++) g_ripples[i] = bodies[i];
}

// Las aguas de cada vertice (src/sim/world.h, WaterBodies) y lo de cada celda: se piden una vez por chunk.
// gh: el suelo de los vertices (el de la malla del chunk).
static void sample_water(const Terrain *t, Chunk *ch, int cx, int cz, const float (*gh)[CHUNK_CELLS + 1]) {
    enum { N = CHUNK_CELLS, V = CHUNK_CELLS + 1 };
    const float cell = CHUNK_SIZE / N, ox = cx * CHUNK_SIZE, oz = cz * CHUNK_SIZE;
    static WaterBodies wb[V * V];
    bool any = false;
    for (int j = 0; j < V; j++)
        for (int i = 0; i < V; i++) {
            WaterBodies *b = &wb[j * V + i];
            world_water_bodies(t->world, ox + i * cell, oz + j * cell, b);
            any = any || b->sea_floor > -1e8f || b->canal > -1e8f || b->lake >= 0 || b->river[0] >= 0;
        }
    if (!any) return; // tierra adentro: sin agua (la mayoria de los chunks)
    ch->wbody = MemAlloc(V * V * sizeof(WaterBodies));
    ch->wground = MemAlloc(V * V * sizeof(float));
    ch->wcell = MemAlloc(N * N);
    memcpy(ch->wbody, wb, sizeof(wb));
    for (int j = 0; j < V; j++)
        for (int i = 0; i < V; i++) ch->wground[j * V + i] = gh[j][i];
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            bool wet = false;
            for (int c = 0; c < 4; c++) {
                const WaterBodies *b = &wb[(j + (c >> 1)) * V + i + (c & 1)];
                wet = wet || b->sea_floor > -1e8f || b->canal > -1e8f || b->lake >= 0 || b->river[0] >= 0;
            }
            unsigned char f = 0;
            float mx = ox + (i + 0.5f) * cell, mz = oz + (j + 0.5f) * cell;
            if (wet && world_region_weight(t->world, REGION_HIGHLAND, mx, mz) > 0.5f) f |= WC_GLACIAL; // deshielo turquesa
            if (wet && world_river_bank(t->world, mx, mz, NULL) > 0.85f) f |= WC_RAPIDS;
            ch->wcell[j * N + i] = f;
        }
    // La espuma de cada vertice (el shader del agua) que rodea las rocas del agua: los cantos del cauce, los
    // farallones y el basalto del mar, los tempanos de los lagos. La de los rapidos depende de la hondura (y la
    // hondura, de la estacion): mesh_water.
    ch->wfoam = MemAlloc(V * V);
    for (int j = 0; j < V; j++)
        for (int i = 0; i < V; i++) {
            float f = 0.0f, x = ox + i * cell, z = oz + j * cell;
            for (int k = 0; k < ch->feat_count; k++) {
                const ChunkFeature *ft = &ch->feat[k];
                float r = ft->kind == VF_BOULDER ? 1.1f : ft->kind == VF_BASALT ? 3.2f : ft->kind == VF_SEA_STACK ? 4.4f : ft->kind == VF_ICEBERG ? 4.0f : 0.0f;
                if (r <= 0.0f) continue;
                r *= ft->scale;
                float d = sqrtf((x - ft->x) * (x - ft->x) + (z - ft->z) * (z - ft->z));
                f = fmaxf(f, 1.0f - Clamp((d - r) / 1.8f, 0.0f, 1.0f));
            }
            ch->wfoam[j * V + i] = (unsigned char)(255.0f * Clamp(f, 0.0f, 1.0f));
        }
}

static void free_water(Chunk *ch) {
    for (int m = 0; m < W_MESHES; m++)
        if (ch->has_water[m]) UnloadModel(ch->water[m]);
    memset(ch->has_water, 0, sizeof(ch->has_water));
}

// La lamina de los rios sobre el terreno (docs/AGUA.md, la fisica del agua; world_river_film en src/sim/world.h):
// donde el agua pasa por una loma o un banco de grava sin hondura, una cara fina la sigue sobre el suelo y el
// shader la pinta como agua baja (traslucida, con cauticas) para que el rio no se corte.
#define RIVER_FILM_LIFT 0.05f  // m sobre el suelo: la cara no se mete en el terreno ni pelea con el
#define RIVER_FILM_DEPTH 0.25f // m de hondura que se le dice al shader: agua baja, sin espuma de orilla

// Las mallas del agua del chunk en la estacion de las mallas (t->meshed).
static void mesh_water(const Terrain *t, Chunk *ch) {
    enum { N = CHUNK_CELLS, V = CHUNK_CELLS + 1, MAXT = N * N * 2 };
    free_water(ch);
    ch->water_dirty = false;
    if (!ch->wbody) return;
    if (!g_water_tex_tried) { // las texturas del agua (ondas), del hielo (grietas) y de la espuma, y el shader, una vez
        g_water_tex_tried = true;
        static const char *FILES[3] = { "assets/terrain/agua.png", "assets/terrain/hielo.png", "assets/terrain/espuma.png" };
        Texture2D *tex[3] = { &g_water_tex, &g_ice_tex, &g_foam_tex };
        for (int k = 0; k < 3; k++) {
            const char *path = platform_asset_path(FILES[k]);
            if (platform_asset_exists(path)) *tex[k] = LoadTexture(path);
            if (tex[k]->id) SetTextureFilter(*tex[k], TEXTURE_FILTER_POINT), SetTextureWrap(*tex[k], TEXTURE_WRAP_REPEAT);
            platform_note_asset(FILES[k], tex[k]->id != 0);
        }
        load_water_shader();
    }
    const bool shaded = g_water_shader_ok;
    const float cell = CHUNK_SIZE / N, ox = ch->cx * CHUNK_SIZE, oz = ch->cz * CHUNK_SIZE;
    static float lv[V][V], ice[V][V], flow[V][V][2];
    static unsigned char wk[V][V], dry[V][V];
    static short rv[V][V]; // el tramo de rio del agua de cada vertice, o -1
    static float verts[W_MESHES][MAXT * 9];
    static unsigned char cols[W_MESHES][MAXT * 12];
    static float wuv[MAXT * 6], wuv2[MAXT * 6], wnorm[MAXT * 9]; // la malla del agua, con el shader
    int count[W_MESHES] = { 0 };
    const WaterSeason *s = &t->meshed;
    const World *w = t->world;
    for (int j = 0; j < V; j++)
        for (int i = 0; i < V; i++) {
            WaterNow n;
            const WaterBodies *wb = &ch->wbody[j * V + i];
            lv[j][i] = world_water_resolve(w, wb, ox + i * cell, oz + j * cell, s, &n);
            wk[j][i] = (unsigned char)n.kind, ice[j][i] = n.ice;
            rv[j][i] = (short)(n.kind == WATER_RIVER ? n.river : -1);
            dry[j][i] = n.kind == WATER_RIVER && world_river_share(w, n.river, s) < WORLD_DRY_SHARE; // un charco
            // La corriente que se ve es la misma que arrastra a quien vadea o nada (src/sim/corriente.h): aguas abajo
            // por el cauce, mas rapida en lo empinado y en los arroyos, y mas lenta con poca agua y en lo bajo; en
            // los lagos, el canal y el mar, la deriva leve del viento. Un cauce seco (charco) o helado, quieto.
            flow[j][i][0] = flow[j][i][1] = 0.0f;
            if (!shaded || n.kind == WATER_NONE || dry[j][i]) continue;
            corriente_en(w, wb, &n, s, &flow[j][i][0], &flow[j][i][1]);
        }
    // Los colores del agua (con el brillo de las ondas a la mitad: ver terrain_draw_water) y del hielo.
    const Color lake = { 52, 96, 128, 200 }, river = { 62, 112, 140, 200 }, sea = { 36, 72, 104, 228 }, glacial = { 84, 168, 178, 210 };
    const Color icec = { 184, 210, 232, 240 };
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            const int ci[4][2] = { { i, j }, { i, j + 1 }, { i + 1, j }, { i + 1, j + 1 } };
            float sum = 0.0f, ice_sum = 0.0f, lowest = 1e9f, low_lv = 1e9f;
            int wet = 0, kind = WATER_NONE;
            bool use[4] = { false, false, false, false }, film[4] = { false, false, false, false }, puddle = false;
            for (int c = 0; c < 4; c++) {
                int x = ci[c][0], z = ci[c][1];
                lowest = fminf(lowest, ch->wground[z * V + x]);
                if (wk[z][x] != WATER_NONE) low_lv = fminf(low_lv, lv[z][x]);
            }
            // Dos aguas a niveles muy distintos en una celda (un lago al borde de un cañon con su
            // rio): solo la de abajo, que se mete bajo el barranco. Si no, una cortina de agua.
            for (int c = 0; c < 4; c++) {
                int x = ci[c][0], z = ci[c][1];
                if (wk[z][x] == WATER_NONE || lv[z][x] > low_lv + 3.0f) continue;
                use[c] = true;
                sum += lv[z][x], ice_sum += ice[z][x], wet++;
                puddle = puddle || dry[z][x];
                if (kind == WATER_NONE || wk[z][x] == WATER_SEA) kind = wk[z][x];
                if (wk[z][x] == WATER_RIVER) // el rio pasa por encima del suelo, a ras: lamina
                    film[c] = world_river_film(w, &ch->wbody[z * V + x], rv[z][x], ox + x * cell, oz + z * cell, s, NULL);
            }
            if (!wet) continue;
            float avg = sum / (float)wet, avg_ice = ice_sum / (float)wet;
            bool lamina = false; // toda la celda bajo el suelo: solo queda la lamina del rio
            if (avg <= lowest) { // el agua no llega a esta celda
                for (int c = 0; c < 4; c++) lamina = lamina || film[c];
                if (!lamina) continue;
                kind = WATER_RIVER, puddle = false;
            }
            Color base = kind == WATER_SEA ? sea : kind == WATER_LAKE ? lake : river;
            if (kind != WATER_SEA && (ch->wcell[j * N + i] & WC_GLACIAL)) base = glacial;
            int m = hazard_ice_walkable(avg_ice) && !lamina ? W_ICE : W_WATER;
            float q[4][3], qi[4];
            for (int c = 0; c < 4; c++) {
                int x = ci[c][0], z = ci[c][1];
                q[c][0] = ox + x * cell, q[c][2] = oz + z * cell;
                q[c][1] = film[c] ? ch->wground[z * V + x] + RIVER_FILM_LIFT : (use[c] ? lv[z][x] : avg); // seco: bajo la orilla
                qi[c] = use[c] ? ice[z][x] : avg_ice;
            }
            const int tri[6] = { 0, 1, 2, 2, 1, 3 };
            float code = kind == WATER_SEA ? 2.0f : kind == WATER_RIVER && !puddle ? 1.0f : 0.0f;
            for (int v = 0; v < 6; v++) {
                int o = count[m] * 3 + v, c = tri[v];
                memcpy(&verts[m][o * 3], q[c], sizeof(q[0]));
                Color vb = kind == WATER_SEA ? sea_tint(q[c][1] - ch->wground[ci[c][1] * V + ci[c][0]]) : base; // el mar, por su hondura
                Color k = mixc(vb, icec, qi[c]);
                // La nieve sobre el hielo (el lago helado de las vistas del usuario): con el hielo y la nieve del paisaje,
                // blanca en manchas; asoma el hielo gris donde el viento la barrio.
                float nieve = qi[c] * t->look.snow_cover * (0.55f + 0.45f * noise2d(q[c][0] * 0.07f, q[c][2] * 0.07f, t->seed + 0x1CE5u));
                k = mixc(k, (Color){ 232, 238, 244, 255 }, Clamp(nieve * 1.2f, 0.0f, 0.9f));
                float boost = m == W_WATER ? 1.0f / 0.94f : 1.0f;
                cols[m][o * 4 + 0] = (unsigned char)fminf(255.0f, k.r * boost), cols[m][o * 4 + 1] = (unsigned char)fminf(255.0f, k.g * boost);
                cols[m][o * 4 + 2] = (unsigned char)fminf(255.0f, k.b * boost), cols[m][o * 4 + 3] = (unsigned char)Lerp(vb.a, icec.a, Clamp(qi[c], 0.0f, 1.0f));
                if (shaded && m == W_WATER) { // hondura, espuma, corriente, que agua y su hielo (ver el shader)
                    int x = ci[c][0], z = ci[c][1];
                    float depth = q[c][1] - ch->wground[z * V + x], rocks = (float)ch->wfoam[z * V + x] / 255.0f;
                    if (film[c]) depth = fmaxf(depth, RIVER_FILM_DEPTH); // la lamina se ve agua baja, sin espuma de orilla
                    // Los rapidos: en lo bajo de los rios con cantos (como la malla de espuma de antes).
                    float rapids = (ch->wcell[j * N + i] & WC_RAPIDS) && kind == WATER_RIVER ? 0.6f * (1.0f - Clamp((depth - 0.25f) / 0.6f, 0.0f, 1.0f)) : 0.0f;
                    wuv[o * 2 + 0] = depth;
                    wuv[o * 2 + 1] = puddle ? -1.0f : fmaxf(rocks, rapids);
                    wuv2[o * 2 + 0] = flow[z][x][0], wuv2[o * 2 + 1] = flow[z][x][1];
                    wnorm[o * 3 + 0] = code, wnorm[o * 3 + 1] = Clamp(qi[c], 0.0f, 1.0f), wnorm[o * 3 + 2] = 0.0f;
                }
            }
            count[m] += 2;
            // Espuma: la rompiente del mar y los rapidos de los rios con cantos (no los trenzados ni los
            // charcos); la opacidad sale de la profundidad en cada esquina (la franja sigue la orilla). Con
            // hielo, menos; helada, ninguna. Con el shader del agua, la espuma la hace el (esta malla no va).
            bool surf = !shaded && m == W_WATER && !puddle &&
                        (kind == WATER_SEA ? lowest > avg - 2.0f : kind == WATER_RIVER && lowest > avg - 0.8f && (ch->wcell[j * N + i] & WC_RAPIDS));
            if (surf) {
                for (int v = 0; v < 6; v++) {
                    const float *p = q[tri[v]];
                    int o = count[W_FOAM] * 3 + v;
                    verts[W_FOAM][o * 3 + 0] = p[0], verts[W_FOAM][o * 3 + 1] = p[1] + 0.06f, verts[W_FOAM][o * 3 + 2] = p[2];
                    int gx = (int)roundf((p[0] - ox) / cell), gz = (int)roundf((p[2] - oz) / cell);
                    float depth = p[1] - ch->wground[gz * V + gx], reach = kind == WATER_SEA ? 2.0f : 0.8f;
                    float wob = 0.6f + 0.4f * noise2d(p[0] * 0.15f, p[2] * 0.15f, 777u); // jirones
                    cols[W_FOAM][o * 4 + 0] = cols[W_FOAM][o * 4 + 1] = cols[W_FOAM][o * 4 + 2] = 255;
                    cols[W_FOAM][o * 4 + 3] = (unsigned char)(230.0f * Clamp(1.0f - depth / reach, 0.0f, 1.0f) * wob * (1.0f - 2.0f * Clamp(qi[tri[v]], 0.0f, 0.5f)));
                }
                count[W_FOAM] += 2;
            }
        }
    for (int m = 0; m < W_MESHES; m++) {
        ch->has_water[m] = count[m] > 0;
        if (!count[m]) continue;
        Mesh mesh = { 0 };
        mesh.triangleCount = count[m];
        mesh.vertexCount = count[m] * 3;
        mesh.vertices = MemAlloc(mesh.vertexCount * 3 * sizeof(float));
        mesh.normals = MemAlloc(mesh.vertexCount * 3 * sizeof(float));
        mesh.texcoords = MemAlloc(mesh.vertexCount * 2 * sizeof(float));
        mesh.colors = MemAlloc(mesh.vertexCount * 4);
        memcpy(mesh.vertices, verts[m], mesh.vertexCount * 3 * sizeof(float));
        memcpy(mesh.colors, cols[m], mesh.vertexCount * 4);
        bool own = shaded && m == W_WATER; // con el shader: sus datos (las ondas las calcula el)
        if (own) {
            mesh.texcoords2 = MemAlloc(mesh.vertexCount * 2 * sizeof(float));
            memcpy(mesh.texcoords, wuv, mesh.vertexCount * 2 * sizeof(float));
            memcpy(mesh.texcoords2, wuv2, mesh.vertexCount * 2 * sizeof(float));
            memcpy(mesh.normals, wnorm, mesh.vertexCount * 3 * sizeof(float));
        } else {
            float span = m == W_ICE ? 10.0f : 6.0f; // ondas cada 6 m; las placas del hielo, de 10 m (las texturas se repiten)
            for (int i = 0; i < mesh.vertexCount; i++) {
                mesh.normals[i * 3 + 1] = 1.0f;
                mesh.texcoords[i * 2 + 0] = mesh.vertices[i * 3 + 0] / span;
                mesh.texcoords[i * 2 + 1] = mesh.vertices[i * 3 + 2] / span;
            }
        }
        UploadMesh(&mesh, false);
        ch->water[m] = LoadModelFromMesh(mesh);
        Texture2D tex = m == W_ICE && g_ice_tex.id ? g_ice_tex : g_water_tex;
        if (m != W_FOAM && tex.id) ch->water[m].materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = tex;
        if (own) {
            ch->water[m].materials[0].shader = g_water_shader;
            ch->water[m].materials[0].maps[MATERIAL_MAP_SPECULAR].texture = g_foam_tex;
        }
    }
}

// Las casillas de arboles y de rocas y matas, deterministas por posicion: las usan el trozo que las dibuja
// (build_chunk) y la cobertura (terrain_cover_near, A4), asi el arbol o la roca donde te cubres es el que se ve.
#define TREE_GRID 12 // casillas de arboles por lado de trozo
#define PROP_GRID 16 // casillas de rocas y matas por lado de trozo

static int grid_chunk(int g, int n) { return g >= 0 ? g / n : -((-g + n - 1) / n); }

// Un arbol en la casilla (gx, gz): su base, su clase (el pino; junto al agua dulce, sauces; en el bosque, arces:
// flora_tree_kind), su escala y su giro. Los frondosos (de copa ancha) solo en una casilla de cada dos, en damero.
static bool tree_slot(const Terrain *t, int gx, int gz, ChunkTree *out) {
    const float slot = CHUNK_SIZE / TREE_GRID;
    int cx = grid_chunk(gx, TREE_GRID), cz = grid_chunk(gz, TREE_GRID), ix = gx - cx * TREE_GRID, iz = gz - cz * TREE_GRID;
    const float ox = cx * CHUNK_SIZE, oz = cz * CHUNK_SIZE;
    uint32_t h = hash2(gx, gz, t->seed), h2 = hash2(gx, gz, t->seed ^ 0x7EE5u);
    float r0 = (float)(h & 0xFFFF) / 65535.0f, r1 = (float)((h >> 16) & 0xFF) / 255.0f, r2 = (float)(h >> 24) / 255.0f;
    float x = ox + (ix + 0.15f + 0.7f * r1) * slot, z = oz + (iz + 0.15f + 0.7f * r2) * slot;
    if (x * x + z * z < 120.0f * 120.0f || world_edge_distance(t->world, x, z) < 110.0f) return false;
    if (world_forest_wall(t->world, x, z) > 0.2f) return false; // el muro tras el canal: roca desnuda
    if (world_canal_near(t->world, x, z, 14.0f)) return false;   // la orilla del canal, despejada: se ve el muro
    float k[REGION_COUNT];
    world_region_weights_soft(t->world, x, z, k);
    WaterKind wk = WATER_NONE;
    float y = terrain_height(t, x, z), wl = world_water(t->world, x, z, 0.0f, &wk);
    bool wet = wl > -1e8f && y - wl < 6.0f;
    // La estepa es de hierbas, pastos y matas: los arboles crecen exponencialmente hacia afuera en las direcciones que
    // llevan al bosque y a las colinas de los fiordos (v0.15.1), en bosquecillos; en el desierto, solo junto al agua.
    float rr = sqrtf(x * x + z * z) + 1.0f, kd[REGION_COUNT];
    world_region_weights(t->world, x / rr * 2600.0f, z / rr * 2600.0f, kd);
    float woods = fminf((kd[REGION_FOREST] + kd[REGION_FJORD]) * expf(4.0f * (rr / 1800.0f - 1.0f)), 1.0f);
    // v0.15.2: en la estepa prevalecen las hierbas y los pastos: un tercio de los arboles de antes.
    float open = k[REGION_FOREST] > 0.02f ? world_forest_open(t->world, x, z) : 0.0f;
    if (k[REGION_FOREST] > 0.02f && k[REGION_FOREST] * world_trail(t->world, x, z) > 0.15f) return false; // en el sendero, no
    float dens = tree_density(k, wet ? 1.0f : 0.0f, open, forest_clump(t, x, z)) * (1.0f - 0.65f * k[REGION_STEPPE]);
    if (r0 > dens + k[REGION_STEPPE] * woods * (0.06f + 0.3f * steppe_grove(t, x, z))) return false;
    if (world_submerged(y, wl, 0.8f) || y > t->look.snowline + 8.0f) return false; // en el agua, bajo el nivel del mar o en el glaciar, no
    if (world_river_bank(t->world, x, z, NULL) > 0.45f) return false; // el lecho que el rio lava
    if (world_glacier_reach(t->world, x, z) <= 1.0f) return false;    // ni en la morrena (el glaciar avanza en invierno)
    float sx = terrain_height(t, x + 2.0f, z) - y, sz = terrain_height(t, x, z + 2.0f) - y;
    if (sx * sx + sz * sz > 2.2f) return false;
    float dist;
    int si = world_nearest_settlement(t->world, x, z, &dist);
    if (si >= 0 && dist < (t->world->settlements[si].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 + 8.0f : VILLAGE_FIELDS_R1 + 6.0f)) return false; // claros de los pueblos (y sus campos)
    if (near_site(t->world, x, z) || near_bridge(t, x, z, 1.0f)) return false;
    float nw = wet && wk != WATER_SEA ? 1.0f : 0.0f;
    TreeKind kind = flora_tree_kind_open(k, nw, open, (float)(h2 & 0xFFFF) / 65536.0f);
    if (kind != TREE_PINE && ((gx + gz) & 1)) return false;
    TreeSeason state = flora_tree_state(flora_arid(k, nw), (float)(hash2(gx, gz, t->seed ^ 0xD5EADu) & 0xFFFF) / 65536.0f);
    float rodal = k[REGION_FOREST] * (1.0f - open); // en un rodal cerrado, las copas se tocan
    // En las tierras quemadas (src/sim/quemadas.h): en lo quemado del todo no crecen (ahi estan los retorcidos de la mancha);
    // en lo chamuscado, casi todos secos, sin hojas; mas adentro, carbonizados.
    QuemadaArbolTerreno quema = quemada_arbol_terreno(world_quemada(t->world, x, z, NULL), (float)(h2 & 0xFF) / 255.0f);
    if (quema == QARBOL_NINGUNO) return false;
    bool quemado = quema == QARBOL_CARBON;
    if (quema != QARBOL_VIVO) state = TREES_DEAD;
    *out = (ChunkTree){ x, y, z, 0.6f + 0.4f * r1 * (0.6f + 0.4f * k[REGION_FOREST]) + 0.3f * rodal, (float)(h2 >> 16) / 65536.0f * 2.0f * PI,
                        (unsigned char)kind, (unsigned char)state, (unsigned char)quemado };
    return true;
}

// Una roca (1) o una mata (2) en la casilla (gx, gz), o nada (0): su base, tamaño y lo que pide su dibujo.
typedef struct {
    Vector3 base;
    float size, size2, patch, slope, open; // open: lo abierto del bosque (world_forest_open)
    uint32_t hash;
    float k[REGION_COUNT];
} PropSlot;

static int prop_slot(const Terrain *t, int gx, int gz, PropSlot *o) {
    const float pslot = CHUNK_SIZE / PROP_GRID;
    int cx = grid_chunk(gx, PROP_GRID), cz = grid_chunk(gz, PROP_GRID), ix = gx - cx * PROP_GRID, iz = gz - cz * PROP_GRID;
    const float ox = cx * CHUNK_SIZE, oz = cz * CHUNK_SIZE;
    uint32_t h = hash2(gx, gz, t->seed ^ 0x5EEDu);
    float r0 = (float)(h & 0xFFFF) / 65535.0f, r1 = (float)((h >> 16) & 0xFF) / 255.0f, r2 = (float)(h >> 24) / 255.0f;
    float x = ox + (ix + 0.1f + 0.8f * r1) * pslot, z = oz + (iz + 0.1f + 0.8f * r2) * pslot;
    if (x * x + z * z < 60.0f * 60.0f || world_edge_distance(t->world, x, z) < 90.0f) return 0;
    float *k = o->k;
    world_region_weights_soft(t->world, x, z, k);
    float rd = rock_density(k), wl = world_water(t->world, x, z, 0.0f, NULL), y = terrain_height(t, x, z);
    float near_water = wl > -1e8f && y - wl < 5.0f ? 1.0f : 0.0f;
    rd *= 1.0f - 0.75f * k[REGION_STEPPE] * (1.0f - near_water); // en la estepa, pocas rocas salvo junto a rios y lagos
    rd += 0.06f * near_water * k[REGION_FOREST]; // los cantos de las orillas del bosque (sus lagos y sus rios)
    float bloques = 0.0f; // los bloques alrededor de la poza de una cascada
    for (int i = 0; i < t->world->fall_count; i++) {
        const Waterfall *f = &t->world->falls[i];
        float dx = x - f->bx, dz = z - f->bz, r = f->width + 10.0f, d2 = dx * dx + dz * dz;
        if (d2 < r * r) bloques = fmaxf(bloques, 1.0f - sqrtf(d2) / r);
    }
    rd += 0.4f * bloques;
    rd += 0.35f * quemada_pedregal(t->world, world_quemada(t->world, x, z, NULL), x, z); // los pedregales de las tierras quemadas
    float bd = bush_density(k, near_water) * (1.0f + k[REGION_STEPPE] * (1.7f * steppe_scrub(t, x, z) - 0.7f));
    o->open = k[REGION_FOREST] > 0.02f ? world_forest_open(t->world, x, z) : 0.0f;
    if (k[REGION_FOREST] > 0.02f && k[REGION_FOREST] * world_trail(t->world, x, z) > 0.2f) return 0; // en el sendero, nada
    bd *= 1.0f + 0.5f * o->open * k[REGION_FOREST]; // los claros del bosque: algunas matas mas
    rd += 0.03f * o->open * k[REGION_FOREST];         // y algun canto suelto en el pasto
    if (k[REGION_DESERT] > 0.5f && near_water == 0.0f) bd *= world_desert_clay(t->world, x, z) > 0.5f ? 2.5f : 0.15f; // secos, en la arcilla
    if (r0 > rd + bd) return 0;
    if (world_submerged(y, wl, 0.4f)) return 0; // en el agua o bajo el nivel del mar, no
    if (world_river_bank(t->world, x, z, NULL) > 0.45f || (k[REGION_FJORD] > 0.5f && y < SEA_LEVEL + 4.0f)) return 0; // ni en el lecho ni en la playa
    float dist;
    int si = world_nearest_settlement(t->world, x, z, &dist);
    if (si >= 0 && dist < (t->world->settlements[si].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 + 4.0f : VILLAGE_FIELDS_R1 + 4.0f)) return 0;
    if (near_site(t->world, x, z) || near_bridge(t, x, z, 0.8f)) return 0;
    float sx = terrain_height(t, x + 1.5f, z) - y, sz = terrain_height(t, x, z + 1.5f) - y;
    o->slope = sqrtf(sx * sx + sz * sz) / 1.5f;
    o->base = (Vector3){ x, y, z };
    o->hash = h;
    o->patch = r2;
    if (r0 < rd) {
        o->size = 0.4f + 1.4f * r1 * r1 + (k[REGION_HIGHLAND] + k[REGION_FJORD]) * 0.8f * r2 + 1.2f * bloques * r2;
        return 1;
    }
    if (o->slope < 0.9f && y < t->look.snowline - 6.0f && world_glacier_reach(t->world, x, z) > 1.0f) { // ni en el glaciar ni en su morrena
        o->size = 0.5f + 0.7f * r1;
        o->size2 = 0.4f + 0.8f * r2 * (0.5f + k[REGION_FOREST]);
        return 2;
    }
    return 0;
}

bool terrain_cover_near(const Terrain *t, float x, float z, float reach, Vector3 *center, float *radius) {
    float best = 1e9f;
    Vector3 bc = { 0 };
    float br = 0.0f;
    // Los troncos de los arboles (el tronco cubre; la copa no frena una flecha baja).
    const float tslot = CHUNK_SIZE / TREE_GRID, pslot = CHUNK_SIZE / PROP_GRID;
    int tgx = (int)floorf(x / tslot), tgz = (int)floorf(z / tslot);
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            ChunkTree tr;
            if (!tree_slot(t, tgx + dx, tgz + dz, &tr)) continue;
            float d = sqrtf((tr.x - x) * (tr.x - x) + (tr.z - z) * (tr.z - z)) - 0.35f;
            if (d < reach && d < best) best = d, bc = (Vector3){ tr.x, tr.y, tr.z }, br = 0.35f;
        }
    // Las rocas de un metro o mas y las matas altas.
    int pgx = (int)floorf(x / pslot), pgz = (int)floorf(z / pslot);
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++) {
            PropSlot ps;
            int kind = prop_slot(t, pgx + dx, pgz + dz, &ps);
            float rad = kind == 1 ? ps.size * 0.6f : kind == 2 ? ps.size * 0.8f : 0.0f;
            if (!kind || (kind == 1 && ps.size < 0.9f) || (kind == 2 && ps.size2 < 0.75f)) continue;
            float d = sqrtf((ps.base.x - x) * (ps.base.x - x) + (ps.base.z - z) * (ps.base.z - z)) - rad;
            if (d < reach && d < best) best = d, bc = ps.base, br = rad;
        }
    // Las formaciones de voxeles (peñas, basaltos, cantos).
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded) continue;
        for (int k = 0; k < ch->feat_count; k++) {
            const ChunkFeature *f = &ch->feat[k];
            float rad = feature_radius(f->kind) * f->scale;
            float d = sqrtf((x - f->x) * (x - f->x) + (z - f->z) * (z - f->z)) - rad;
            if (d < reach && d < best) best = d, bc = (Vector3){ f->x, terrain_height(t, f->x, f->z), f->z }, br = rad;
        }
    }
    if (best > 1e8f) return false;
    if (center) *center = bc;
    if (radius) *radius = br;
    return true;
}

// ---------------------------------------------------------------- el decorado (src/sim/decor.h)
// Lo natural va por casillas de su clase (crestas de 96 m, grandes de 24 m, medianos de 12 m), cada una con su
// azar: la intencion (que quiere ir y donde) sale solo de la semilla, la casilla, la region y el agua. Una casilla
// cede ante otra que la pisaria: ante las de una clase mayor, y entre iguales, ante la de hash mayor. Despues se
// mira el suelo bajo toda la huella. Asi cada chunk siembra lo suyo sin mirar si los vecinos estan cargados.
typedef struct {
    float x, z, r, scale;
    int kind;
    uint32_t h;
} DecorIntent;

static float decor_slot(DecorClass c) {
    return c == DECOR_CLASS_RIDGE ? DECOR_RIDGE_SLOT : c == DECOR_CLASS_BIG ? DECOR_BIG_SLOT : DECOR_MEDIUM_SLOT;
}

static bool decor_intent(const Terrain *t, DecorClass c, int gx, int gz, DecorIntent *o) {
    const float s = decor_slot(c);
    uint32_t h = hash2(gx, gz, t->seed ^ (0xDEC0u + (uint32_t)c * 0x9E37u));
    float r0 = (float)(h & 0xFFFF) / 65536.0f, r1 = (float)((h >> 16) & 0xFF) / 255.0f, r2 = (float)(h >> 24) / 255.0f;
    float x = ((float)gx + 0.15f + 0.7f * r1) * s, z = ((float)gz + 0.15f + 0.7f * r2) * s;
    float k[REGION_COUNT];
    world_region_weights_soft(t->world, x, z, k);
    WaterKind wk = WATER_NONE;
    float y = terrain_height(t, x, z), wl = world_water(t->world, x, z, 0.0f, &wk);
    bool wet = wl > -1e8f && wk != WATER_SEA && y - wl < 4.0f;
    int kind = decor_pick(c, k, wet, r0);
    if (kind == DECOR_NONE) return false;
    const DecorNorm *n = decor_norm((DecorKind)kind);
    uint32_t h2 = hash2(gx, gz, t->seed ^ 0x5CA1Eu);
    float scale = n->scale_min + (n->scale_max - n->scale_min) * (float)(h2 & 0xFFFF) / 65535.0f;
    *o = (DecorIntent){ x, z, decor_radius((DecorKind)kind, scale), scale, kind, h2 };
    return true;
}

// Lejos de los lugares: los pueblos con sus campos y sus afueras (ahi va lo hecho por el hombre), las estructuras,
// los campamentos de las tribus y las bocas de las cuevas.
static bool decor_clear_of_places(const World *w, float x, float z, float r) {
    for (int i = 0; i < w->settlement_count; i++) {
        float dx = x - w->settlements[i].x, dz = z - w->settlements[i].z;
        float keep = (w->settlements[i].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 : VILLAGE_FIELDS_R1) + 24.0f + r;
        if (dx * dx + dz * dz < keep * keep) return false;
    }
    for (int i = 0; i < w->site_count; i++) {
        float dx = x - w->sites[i].x, dz = z - w->sites[i].z, keep = (w->sites[i].kind == SITE_ANCIENT_TOWN ? 38.0f : 32.0f) + 12.0f + r;
        if (dx * dx + dz * dz < keep * keep) return false;
    }
    for (int i = 0; i < w->tribe_count; i++) {
        float dx = x - w->tribes[i].x, dz = z - w->tribes[i].z, keep = 38.0f + r;
        if (dx * dx + dz * dz < keep * keep) return false;
    }
    for (int i = 0; i < w->cave_count; i++) {
        float dx = x - w->caves[i].x, dz = z - w->caves[i].z, keep = 14.0f + r;
        if (dx * dx + dz * dz < keep * keep) return false;
    }
    return true;
}

// Donde no va nada natural: el campamento inicial, el borde del mundo, el cañon de los farallones del desierto y el
// frente del glaciar (sus formaciones de voxeles), el muro tras el canal y su orilla, y los lugares.
static bool decor_zone_ok(const Terrain *t, const float *k, float x, float z, float r) {
    const World *w = t->world;
    if (x * x + z * z < (150.0f + r) * (150.0f + r)) return false;
    float e = world_edge_distance(w, x, z);
    if (e < 110.0f + r) return false;
    if (k[REGION_DESERT] > 0.5f && e < 270.0f + r) return false;
    if (k[REGION_HIGHLAND] > 0.5f && e < 160.0f + r) return false;
    if (world_forest_wall(w, x, z) > 0.1f || world_canal_near(w, x, z, 14.0f + r) || near_bridge(t, x, z, r)) return false;
    return decor_clear_of_places(w, x, z, r);
}

// El suelo bajo la huella (el centro y dos anillos de 8 puntos): nada en el agua; lo seco, a mas de 2 m sobre el
// agua; lo del pantano, junto al agua dulce; ni en el lecho de un rio ni en el glaciar; la pendiente de su norma, y
// que no flote de un lado. Devuelve la base: lo mas bajo, enterrada un poco.
static bool decor_ground(const Terrain *t, int kind, float x, float z, float r, float scale, float slope_max, float *base) {
    const DecorNorm *n = decor_norm((DecorKind)kind);
    const World *w = t->world;
    if ((kind == DECOR_ACACIA || kind == DECOR_ARBUSTO_SECO || kind == DECOR_ARBOL_CAIDO) && world_region(w, x, z) == REGION_DESERT &&
        world_desert_clay(w, x, z) < 0.5f && (hash2((int)floorf(x), (int)floorf(z), t->seed ^ 0xA7E9u) & 7u) != 0u)
        return false; // en el desierto, los secos en la arcilla; en la arena, muy pocos
    if ((decor_climbable((DecorKind)kind) || kind == DECOR_ACACIA || kind == DECOR_ARBOL_CAIDO) && world_region(w, x, z) == REGION_STEPPE) {
        float wl = world_water(w, x, z, 0.0f, NULL); // en la estepa (v0.15.2), las rocas junto a rios y lagos; los arboles, pocos
        bool rock_by_water = decor_climbable((DecorKind)kind) && wl > -1e8f && terrain_height(t, x, z) - wl < 5.0f;
        if (!rock_by_water && (hash2((int)floorf(x), (int)floorf(z), t->seed ^ 0x5E7Bu) & 3u) != 0u) return false;
    }
    float hmin = 1e9f, hmax = -1e9f;
    bool fresh = false;
    for (int i = 0; i < 17; i++) {
        float a = (float)(i % 8) * (PI / 4.0f), rr = i == 16 ? 0.0f : i < 8 ? 0.55f * r : r;
        float sx = x + cosf(a) * rr, sz = z + sinf(a) * rr;
        WaterKind wk = WATER_NONE;
        float h = terrain_height(t, sx, sz), wl = world_water(w, sx, sz, 0.0f, &wk);
        if (world_submerged(h, wl, 0.3f) && (!n->wet || i == 16 || wl - h > 1.5f || wk == WATER_SEA)) return false; // lo del pantano: un borde en el agua baja
        if (wl > -1e8f && h - wl < 2.0f && (!n->wet || wk == WATER_SEA)) return false;
        if (wl > -1e8f && wk != WATER_SEA && h - wl < 4.0f) fresh = true;
        if (world_glacier_reach(w, sx, sz) <= 1.05f) return false; // ni donde llega el glaciar (su morrena)
        hmin = fminf(hmin, h), hmax = fmaxf(hmax, h);
    }
    if (n->wet && !fresh) return false;
    if (world_river_bank(w, x, z, NULL) > (n->wet ? 0.6f : 0.3f)) return false; // lo del pantano, hasta la orilla (no en el lecho)
    float slope = (hmax - hmin) / fmaxf(2.0f * r, 1.0f);
    if (slope < n->slope_min || slope > fminf(n->slope_max, slope_max)) return false;
    if (hmax - hmin > (n->cls == DECOR_CLASS_RIDGE ? 0.6f : 0.45f) * n->height * scale + 0.5f) return false; // flotaria de un lado
    if (!n->snow && hmax > t->look.snowline - 4.0f) return false;
    *base = hmin - n->sink * n->height * scale;
    return true;
}

// Otra intencion la pisa: una de clase mayor, o una igual con hash mayor (a 2 m de holgura), que pueda ir ahi.
static bool decor_yields(const Terrain *t, const DecorIntent *me, DecorClass c) {
    for (int cc = DECOR_CLASS_RIDGE; cc <= (int)c; cc++) {
        float s = decor_slot((DecorClass)cc);
        int bx = (int)floorf(me->x / s), bz = (int)floorf(me->z / s);
        for (int dz = -1; dz <= 1; dz++)
            for (int dx = -1; dx <= 1; dx++) {
                DecorIntent o;
                if (!decor_intent(t, (DecorClass)cc, bx + dx, bz + dz, &o)) continue;
                if (cc == (int)c && (o.h <= me->h || (o.x == me->x && o.z == me->z))) continue;
                float ex = o.x - me->x, ez = o.z - me->z, rr = o.r + me->r + 2.0f;
                if (ex * ex + ez * ez >= rr * rr) continue;
                float k[REGION_COUNT], base; // solo ante una que puede ir ahi (si no, las dos quedarian vacias)
                world_region_weights_soft(t->world, o.x, o.z, k);
                if (decor_zone_ok(t, k, o.x, o.z, o.r) && (cc != DECOR_CLASS_RIDGE || decor_ground(t, o.kind, o.x, o.z, o.r, o.scale, 9.0f, &base)))
                    return true; // (de las crestas, que tambien tenga suelo: son pocas y grandes)
            }
    }
    return false;
}

// Un arbol del mundo (tree_slot) a menos de r: el decorado le cede el lugar.
static bool decor_hits_tree(const Terrain *t, float x, float z, float r) {
    const float slot = CHUNK_SIZE / TREE_GRID;
    int gx0 = (int)floorf((x - r - 1.0f) / slot), gx1 = (int)floorf((x + r + 1.0f) / slot);
    int gz0 = (int)floorf((z - r - 1.0f) / slot), gz1 = (int)floorf((z + r + 1.0f) / slot);
    for (int gz = gz0; gz <= gz1; gz++)
        for (int gx = gx0; gx <= gx1; gx++) {
            ChunkTree tr;
            if (!tree_slot(t, gx, gz, &tr)) continue;
            float dx = tr.x - x, dz = tr.z - z, rr = r + 1.0f;
            if (dx * dx + dz * dz < rr * rr) return true;
        }
    return false;
}

// El radio de algo del decorado ya sembrado (lo que se estira, a su largo).
static float chunk_decor_radius(const ChunkDecor *d) {
    const DecorNorm *n = decor_norm((DecorKind)d->kind);
    return 0.5f * fmaxf(n->length * d->stretch, n->width) * d->scale;
}

// Una formacion de voxeles del chunk, o algo del decorado ya sembrado, a menos de r.
static bool decor_hits_chunk(const Chunk *ch, float x, float z, float r) {
    for (int i = 0; i < ch->feat_count; i++) {
        const ChunkFeature *f = &ch->feat[i];
        float rr = feature_radius(f->kind) * f->scale + r;
        if ((x - f->x) * (x - f->x) + (z - f->z) * (z - f->z) < rr * rr) return true;
    }
    for (int i = 0; i < ch->decor_count; i++) {
        const ChunkDecor *d = &ch->decor[i];
        float rr = chunk_decor_radius(d) * 0.8f + r;
        if ((x - d->x) * (x - d->x) + (z - d->z) * (z - d->z) < rr * rr) return true;
    }
    return false;
}

static bool in_chunk(const Chunk *ch, float x, float z) {
    float x0 = (float)ch->cx * CHUNK_SIZE, z0 = (float)ch->cz * CHUNK_SIZE;
    return x >= x0 && x < x0 + CHUNK_SIZE && z >= z0 && z < z0 + CHUNK_SIZE;
}

static void add_decor_long(Chunk *ch, int kind, float x, float y, float z, float yaw, float scale, float stretch) {
    if (ch->decor_count < CHUNK_DECOR)
        ch->decor[ch->decor_count++] = (ChunkDecor){ .x = x, .y = y, .z = z, .yaw = yaw, .scale = scale, .stretch = stretch, .kind = (unsigned char)kind };
}
static void add_decor(Chunk *ch, int kind, float x, float y, float z, float yaw, float scale) { add_decor_long(ch, kind, x, y, z, yaw, scale, 1.0f); }

// El giro que pone el largo del modelo (su X) a lo largo de (dx, dz).
static float yaw_along(float dx, float dz) { return atan2f(-dz, dx); }

// El censo (--censo-decorado): por que se descarta cada intencion de lo natural, por clase.
typedef enum { CENSO_ZONA, CENSO_CEDE, CENSO_SUELO, CENSO_ARBOL, CENSO_VA, CENSO_MOTIVOS } CensoMotivo;
static int (*g_censo)[CENSO_MOTIVOS];
static int *g_censo_kind;

// Lo natural de una clase en las casillas del chunk.
static void seed_natural(const Terrain *t, Chunk *ch, DecorClass c) {
    const float s = decor_slot(c);
    float x0 = (float)ch->cx * CHUNK_SIZE, z0 = (float)ch->cz * CHUNK_SIZE;
    int gx0 = (int)floorf(x0 / s), gz0 = (int)floorf(z0 / s);
    int n = c == DECOR_CLASS_RIDGE ? 1 : (int)(CHUNK_SIZE / s);
    for (int iz = 0; iz < n; iz++)
        for (int ix = 0; ix < n; ix++) {
            DecorIntent d;
            if (!decor_intent(t, c, gx0 + ix, gz0 + iz, &d) || !in_chunk(ch, d.x, d.z)) continue;
            float k[REGION_COUNT];
            world_region_weights_soft(t->world, d.x, d.z, k);
            CensoMotivo why = CENSO_VA;
            float base = 0.0f, core = c == DECOR_CLASS_RIDGE ? 0.5f : 0.6f; // los arboles, solo fuera del nucleo de la huella
            if (!decor_zone_ok(t, k, d.x, d.z, d.r)) why = CENSO_ZONA;
            else if (decor_yields(t, &d, c)) why = CENSO_CEDE;
            else if (!decor_ground(t, d.kind, d.x, d.z, d.r, d.scale, 9.0f, &base)) why = CENSO_SUELO;
            else if (decor_hits_tree(t, d.x, d.z, d.r * core) || decor_hits_chunk(ch, d.x, d.z, d.r * core)) why = CENSO_ARBOL;
            if (g_censo) g_censo[c][why]++;
            if (why != CENSO_VA) continue;
            if (g_censo_kind) g_censo_kind[d.kind]++;
            add_decor(ch, d.kind, d.x, base, d.z, (float)(d.h >> 16) / 65536.0f * 2.0f * PI, d.scale);
        }
}

// Hongos, una rama caida o una raiz al pie de los arboles del bosque (como mucho 16 por chunk; eran 5 hasta la v0.15.2).
// Los hongos, en corros de dos o tres.
static void seed_foot(const Terrain *t, Chunk *ch) {
    int placed = 0;
    for (int i = 0; i < ch->tree_count && placed < 16; i++) {
        const ChunkTree *tr = &ch->trees[i];
        float k[REGION_COUNT];
        world_region_weights_soft(t->world, tr->x, tr->z, k);
        uint32_t h = hash2((int)floorf(tr->x * 4.0f), (int)floorf(tr->z * 4.0f), t->seed ^ 0xF007u);
        int kind = decor_pick_foot(k[REGION_FOREST], (float)(h & 0xFFFF) / 65536.0f);
        if (kind == DECOR_NONE) continue;
        const DecorNorm *n = decor_norm((DecorKind)kind);
        float a = (float)((h >> 16) & 0xFF) / 255.0f * 2.0f * PI, d = 1.4f + 1.2f * (float)(h >> 24) / 255.0f;
        float x = tr->x + cosf(a) * d, z = tr->z + sinf(a) * d, scale = n->scale_min + (n->scale_max - n->scale_min) * (float)(h >> 24) / 255.0f;
        float y = terrain_height(t, x, z), wl = world_water(t->world, x, z, 0.0f, NULL);
        if (world_submerged(y, wl, 0.5f) || decor_hits_chunk(ch, x, z, decor_radius((DecorKind)kind, scale))) continue;
        add_decor(ch, kind, x, y - n->sink * n->height * scale, z, a * 1.7f, scale);
        placed++;
        for (int j = 0; kind == DECOR_HONGOS && j < (int)(h >> 30) && placed < 16; j++) { // el corro
            float b = a + 2.1f * (float)(j + 1), xj = x + cosf(b) * 0.6f, zj = z + sinf(b) * 0.6f;
            if (decor_hits_chunk(ch, xj, zj, decor_radius((DecorKind)kind, scale * 0.8f))) continue;
            add_decor(ch, kind, xj, terrain_height(t, xj, zj), zj, b, scale * (0.7f + 0.1f * (float)j));
            placed++;
        }
    }
}

// Lo hecho por el hombre alrededor de un lugar (decor_layout): lo que cae en este chunk, en suelo seco y sin pisar
// arboles, formaciones ni lo ya sembrado.
static void seed_place(const Terrain *t, Chunk *ch, DecorPlace place, float px, float pz, float r_place, uint32_t seed, int site) {
    float r0, r1;
    decor_ring(place, r_place, &r0, &r1);
    float x0 = (float)ch->cx * CHUNK_SIZE, z0 = (float)ch->cz * CHUNK_SIZE;
    float nx = Clamp(px, x0, x0 + CHUNK_SIZE) - px, nz = Clamp(pz, z0, z0 + CHUNK_SIZE) - pz;
    if (nx * nx + nz * nz > (r1 + 6.0f) * (r1 + 6.0f)) return; // el anillo no llega a este chunk
    DecorSpot spots[DECOR_SPOTS_MAX];
    int n = decor_layout(place, seed, r_place, spots, DECOR_SPOTS_MAX);
    const World *w = t->world;
    for (int i = 0; i < n; i++) {
        float x = px + cosf(spots[i].angle) * spots[i].radius, z = pz + sinf(spots[i].angle) * spots[i].radius;
        if (!in_chunk(ch, x, z)) continue;
        int kind = spots[i].kind;
        const DecorNorm *nm = decor_norm((DecorKind)kind);
        float r = decor_radius((DecorKind)kind, 1.0f);
        bool other_site = false; // ni dentro de otra estructura (un pozo, un altar)
        for (int s = 0; s < w->site_count && !other_site; s++) {
            float dx = x - w->sites[s].x, dz = z - w->sites[s].z;
            other_site = s != site && dx * dx + dz * dz < 30.0f * 30.0f;
        }
        if (other_site) continue;
        float hmin = 1e9f, hmax = -1e9f;
        bool wet = false;
        for (int j = 0; j < 5; j++) {
            float a = (float)j * (PI / 2.0f), rr = j == 4 ? 0.0f : r;
            float sx = x + cosf(a) * rr, sz = z + sinf(a) * rr, h = terrain_height(t, sx, sz), wl = world_water(w, sx, sz, 0.0f, NULL);
            wet = wet || world_submerged(h, wl, 0.6f);
            hmin = fminf(hmin, h), hmax = fmaxf(hmax, h);
        }
        if (wet || (hmax - hmin) / fmaxf(2.0f * r, 1.0f) > nm->slope_max || world_river_bank(w, x, z, NULL) > 0.3f) continue;
        if (decor_hits_tree(t, x, z, r * 0.8f) || decor_hits_chunk(ch, x, z, r * 0.8f) || near_bridge(t, x, z, r * 0.8f)) continue;
        float yaw = spots[i].along ? yaw_along(-sinf(spots[i].angle), cosf(spots[i].angle))
                                   : (float)(hash2((int)floorf(x * 8.0f), (int)floorf(z * 8.0f), seed) & 0xFFFF) / 65536.0f * 2.0f * PI;
        add_decor(ch, kind, x, hmin - nm->sink * nm->height, z, yaw, 1.0f);
    }
}

// Un muelle en la orilla baja de un lago, del mar o del canal del bosque a menos de 400 m del lugar: la tarima en
// tierra y dos tramos sobre el agua, hacia donde el agua sigue honda 10 m. Devuelve la punta de tierra y la direccion
// al agua.
static bool find_pier(const Terrain *t, float px, float pz, uint32_t seed, float *ox, float *oz, float *ux, float *uz, float *ground, float *water) {
    const World *w = t->world;
    float a0 = (float)((seed >> 8) & 0xFFFF) / 65536.0f * 2.0f * PI;
    for (int ri = 0; ri < 14; ri++)
        for (int ai = 0; ai < 32; ai++) {
            float rr = 70.0f + 25.0f * (float)ri, a = a0 + (float)ai * (2.0f * PI / 32.0f);
            float x = px + cosf(a) * rr, z = pz + sinf(a) * rr;
            WaterKind wk = WATER_NONE;
            float h = terrain_height(t, x, z), wl = world_water(w, x, z, 0.0f, &wk);
            if ((wk != WATER_LAKE && wk != WATER_SEA && wk != WATER_CANAL) || h < wl + 0.05f || h > wl + 1.2f ||
                near_site(w, x, z))
                continue;
            for (int di = 0; di < 16; di++) {
                float b = (float)di * (PI / 8.0f), dx = cosf(b), dz = sinf(b);
                bool deep = true;
                for (int q = 0; q < 3 && deep; q++) {
                    float d = 3.5f + 3.0f * (float)q, qx = x + dx * d, qz = z + dz * d;
                    deep = world_water(w, qx, qz, 0.0f, NULL) > terrain_height(t, qx, qz) + 0.5f;
                }
                float bh = terrain_height(t, x - 2.5f * dx, z - 2.5f * dz);
                if (!deep || bh < wl + 0.1f) continue;
                *ox = x, *oz = z, *ux = dx, *uz = dz, *ground = h, *water = wl;
                return true;
            }
        }
    return false;
}

// Cuanto (al cuadrado) del punto al chunk: 0 si cae adentro.
static float chunk_dist2(const Chunk *ch, float px, float pz) {
    float x0 = (float)ch->cx * CHUNK_SIZE, z0 = (float)ch->cz * CHUNK_SIZE;
    float nx = Clamp(px, x0, x0 + CHUNK_SIZE) - px, nz = Clamp(pz, z0, z0 + CHUNK_SIZE) - pz;
    return nx * nx + nz * nz;
}

// El muelle del lugar, si su punta de tierra cae en este chunk: la tarima en la orilla y dos tramos sobre el agua,
// con la plataforma a unos 40 cm del agua.
static void seed_pier(const Terrain *t, Chunk *ch, float px, float pz, uint32_t seed) {
    float x, z, ux, uz, ground, water;
    if (!find_pier(t, px, pz, seed, &x, &z, &ux, &uz, &ground, &water) || !in_chunk(ch, x, z)) return;
    float yw = yaw_along(ux, uz), deck = water - 0.35f;
    add_decor(ch, DECOR_TARIMA, x - 1.1f * ux, ground, z - 1.1f * uz, yw, 1.0f);
    add_decor(ch, DECOR_MUELLE, x + 1.79f * ux, deck, z + 1.79f * uz, yw, 1.0f);
    add_decor(ch, DECOR_MUELLE_FIN, x + 5.35f * ux, deck, z + 5.35f * uz, yw, 1.0f);
}

// El censo del decorado natural en todo el mundo (chunk por chunk, sin cargarlos): cuantos de cada modelo y por que se
// descarta cada intencion, por clase. Para ajustar las chances (src/sim/decor.c) mirando el mundo entero.
void terrain_decor_census(const Terrain *t, int per_kind[DECOR_KINDS], int why[DECOR_CLASSES][5]) {
    static Chunk ch;
    for (int k = 0; k < DECOR_KINDS; k++) per_kind[k] = 0;
    for (int c = 0; c < DECOR_CLASSES; c++)
        for (int m = 0; m < CENSO_MOTIVOS; m++) why[c][m] = 0;
    g_censo = why, g_censo_kind = per_kind;
    int n = (int)(WORLD_RADIUS / CHUNK_SIZE) + 1;
    for (int cz = -n; cz <= n; cz++)
        for (int cx = -n; cx <= n; cx++) {
            float x = ((float)cx + 0.5f) * CHUNK_SIZE, z = ((float)cz + 0.5f) * CHUNK_SIZE;
            if (world_edge_distance(t->world, x, z) < 0.0f) continue;
            memset(&ch, 0, sizeof ch);
            ch.cx = cx, ch.cz = cz;
            seed_natural(t, &ch, DECOR_CLASS_RIDGE);
            seed_natural(t, &ch, DECOR_CLASS_BIG);
            seed_natural(t, &ch, DECOR_CLASS_MEDIUM);
        }
    g_censo = NULL, g_censo_kind = NULL;
}

// El primer puente (o muelle) del decorado, de pueblo en pueblo: su lugar y su direccion (--ir puente, --ir muelle).
bool terrain_find_water_decor(const Terrain *t, bool pier, float *x, float *z, float *dx, float *dz) {
    const World *w = t->world;
    for (int i = 0; i < w->settlement_count; i++) {
        uint32_t seed = t->seed ^ ((uint32_t)i * 0x9E3779B1u);
        float ground, water;
        if (pier && find_pier(t, w->settlements[i].x, w->settlements[i].z, seed, x, z, dx, dz, &ground, &water)) return true;
        if (!pier && t->has_puente[TERRAIN_PUENTES_ARROYO + i]) {
            const PuenteLargo *pl = &t->puente[TERRAIN_PUENTES_ARROYO + i];
            *x = pl->x, *z = pl->z, *dx = pl->ux, *dz = pl->uz;
            return true;
        }
    }
    for (int i = 0; i < w->tribe_count && pier; i++) {
        float ground, water;
        if (find_pier(t, w->tribes[i].x, w->tribes[i].z, t->seed ^ ((uint32_t)i * 0x85EBCA6Bu), x, z, dx, dz, &ground, &water)) return true;
    }
    return false;
}

bool terrain_clamp(const Terrain *t, float *x, float *z) {
    float cx = *x, cz = *z;
    if (!world_clamp(t->world, &cx, &cz)) return false;
    float best = (cx - *x) * (cx - *x) + (cz - *z) * (cz - *z);
    for (int k = TERRAIN_PUENTES_CANAL; k < TERRAIN_PUENTES_ARROYO; k++) { // los puentes del canal: se cruzan
        float px, pz;
        if (!t->has_puente[k]) continue;
        float d = puente_paso(&t->puente[k], *x, *z, &px, &pz);
        if (d <= 0.0f) return false;
        if (d < best) best = d, cx = px, cz = pz;
    }
    *x = cx, *z = cz;
    return true;
}

#define BRIDGE_DETOUR 60.0f // m de costado (y mas alla de las rampas) desde los que se va a buscar un puente largo

bool terrain_bridge_waypoint(const Terrain *t, Vector3 from, Vector3 to, Vector3 *out) {
    const PuenteForma *rampa = puente_forma(PUENTE_RAMPA);
    for (int i = 0; i < TERRAIN_PUENTES; i++) {
        if (!t->has_puente[i]) continue;
        const PuenteLargo *b = &t->puente[i];
        float punta = 0.5f * b->luz + rampa->largo, orilla = 0.5f * b->luz;
        float fx = from.x - b->x, fz = from.z - b->z, tx = to.x - b->x, tz = to.z - b->z;
        float fa = fx * b->ux + fz * b->uz, fc = -fx * b->uz + fz * b->ux, ta = tx * b->ux + tz * b->uz, tc = -tx * b->uz + tz * b->ux;
        if (fabsf(fa) > punta + BRIDGE_DETOUR || fabsf(fc) > BRIDGE_DETOUR) continue;
        float fdeck = puente_tablero(b, from.x, from.z, NULL), tdeck = puente_tablero(b, to.x, to.z, NULL);
        bool fon = fdeck > -1e8f && fabsf(from.y - fdeck) < 0.7f;
        bool ton = tdeck > -1e8f && fabsf(to.y - tdeck) < 0.7f;
        bool cruza = fabsf(tc) < BRIDGE_DETOUR && ((fa < -orilla && ta > orilla) || (fa > orilla && ta < -orilla));
        float a;
        if (fon && ton) return false;  // los dos arriba: derecho
        if (fon) {                     // arriba, a una meta de afuera: baja por la rampa de su lado
            a = (ta >= 0.0f ? 1.0f : -1.0f) * (punta + 1.0f);
        } else if (ton || cruza) {     // a subir: al pie de la rampa de su lado, por el eje, y de ahi arriba
            float e = fa >= 0.0f ? 1.0f : -1.0f;
            a = fabsf(fc) < 1.2f && e * fa > punta - 0.5f ? e * (orilla - 1.0f) : e * (punta + 3.0f);
        } else {
            continue;
        }
        float y = puente_tablero(b, b->x + b->ux * a, b->z + b->uz * a, NULL);
        *out = (Vector3){ b->x + b->ux * a, y > -1e8f ? y : from.y, b->z + b->uz * a };
        return true;
    }
    return false;
}

const PuenteLargo *terrain_find_long_bridge(const Terrain *t, bool canal) {
    for (int i = canal ? TERRAIN_PUENTES_CANAL : 0; i < (canal ? TERRAIN_PUENTES_ARROYO : TERRAIN_PUENTES_CANAL); i++)
        if (t->has_puente[i]) return &t->puente[i];
    return NULL;
}

static void seed_decor(const Terrain *t, Chunk *ch) {
    // Lo natural, de lo mayor a lo menor (cada casilla cede ante las mayores). Esquiva los puentes (near_bridge), que no
    // son del decorado: los arma Terrain.puente.
    seed_natural(t, ch, DECOR_CLASS_RIDGE);
    seed_natural(t, ch, DECOR_CLASS_BIG);
    seed_natural(t, ch, DECOR_CLASS_MEDIUM);
    seed_foot(t, ch);
    // Lo hecho por el hombre, alrededor de cada lugar.
    const World *w = t->world;
    for (int i = 0; i < w->settlement_count; i++) {
        const Settlement *s = &w->settlements[i];
        uint32_t seed = t->seed ^ ((uint32_t)i * 0x9E3779B1u);
        seed_place(t, ch, s->kind == SETTLE_CAPITAL ? DECOR_PLACE_CAPITAL : DECOR_PLACE_VILLAGE, s->x, s->z, 0.0f, seed, -1);
        if (chunk_dist2(ch, s->x, s->z) < 420.0f * 420.0f) seed_pier(t, ch, s->x, s->z, seed);
    }
    for (int i = 0; i < w->tribe_count; i++) {
        uint32_t seed = t->seed ^ ((uint32_t)i * 0x85EBCA6Bu);
        seed_place(t, ch, DECOR_PLACE_CAMP, w->tribes[i].x, w->tribes[i].z, 26.0f, seed, -1);
        if (chunk_dist2(ch, w->tribes[i].x, w->tribes[i].z) < 420.0f * 420.0f) seed_pier(t, ch, w->tribes[i].x, w->tribes[i].z, seed);
    }
    // Los muelles del canal del bosque (World.canal_pier_*): repartidos a lo largo de la orilla interior, para que
    // el canal tenga botes aunque no haya pueblos ni tribus cerca.
    {
        float x[WORLD_CANAL_PIERS], z[WORLD_CANAL_PIERS], ux[WORLD_CANAL_PIERS], uz[WORLD_CANAL_PIERS];
        int n = world_canal_piers(w, x, z, ux, uz, WORLD_CANAL_PIERS);
        for (int i = 0; i < n; i++) {
            if (!in_chunk(ch, x[i], z[i]) || near_bridge(t, x[i], z[i], 2.0f)) continue;
            WaterKind wk;
            float ground = terrain_height(t, x[i], z[i]), water = world_water(w, x[i], z[i], 0.0f, &wk);
            if (wk != WATER_CANAL) continue;
            float yw = yaw_along(ux[i], uz[i]), deck = water - 0.35f;
            add_decor(ch, DECOR_TARIMA, x[i] - 1.1f * ux[i], ground, z[i] - 1.1f * uz[i], yw, 1.0f);
            add_decor(ch, DECOR_MUELLE, x[i] + 1.79f * ux[i], deck, z[i] + 1.79f * uz[i], yw, 1.0f);
            add_decor(ch, DECOR_MUELLE_FIN, x[i] + 5.35f * ux[i], deck, z[i] + 5.35f * uz[i], yw, 1.0f);
        }
    }
    for (int i = 0; i < w->site_count; i++) {
        SiteKind k = w->sites[i].kind;
        if (k != SITE_RUINED_FORT && k != SITE_BURIED_CITY && k != SITE_ANCIENT_TOWN) continue;
        seed_place(t, ch, DECOR_PLACE_RUIN, w->sites[i].x, w->sites[i].z, k == SITE_ANCIENT_TOWN ? 38.0f : 32.0f,
                   t->seed ^ ((uint32_t)i * 0xC2B2AE35u), i);
    }
    // Cada roca, con la variante de su region (la de mas peso): props_draw_item_biome.
    for (int i = 0; i < ch->decor_count; i++) {
        ChunkDecor *d = &ch->decor[i];
        float k[REGION_COUNT];
        world_region_weights_soft(t->world, d->x, d->z, k);
        d->biome = 0;
        for (int r = 1; r < REGION_COUNT; r++)
            if (k[r] > k[d->biome]) d->biome = (unsigned char)r;
        d->burnt = world_quemada(t->world, d->x, d->z, NULL) > 0.5f; // en una tierra quemada, tiznado
    }
}

// Los datos de una celda del suelo, los de su centro (mx, mz; hm, su altura media): las manchas, los pesos de region,
// la orilla, el borde, el lecho, el glaciar y el muro. A_H, A_SLOPE y A_LIGHT van por triangulo.
// Cuanto es sendero de las tierras quemadas (0..1) en (x, z): 1 en su ancho y, hasta 1,5 m afuera, de a poco.
static float burnt_trail(const Terrain *t, float x, float z) {
    float best = 0.0f;
    for (int i = 0; i < t->quemadas; i++) {
        const QuemadaChoques *c = &t->quemada[i];
        float dx = x - c->x, dz = z - c->z, lejos = c->alcance + 20.0f;
        if (dx * dx + dz * dz > lejos * lejos) continue;
        best = fmaxf(best, Clamp(1.0f - quemada_sendero(c->sendero, c->senderos, x, z) / 1.5f, 0.0f, 1.0f));
    }
    return best;
}

static void cell_attrs(const Terrain *t, float mx, float mz, float hm, float *at) {
    float k[REGION_COUNT];
    world_region_weights_soft(t->world, mx, mz, k);
    memset(at, 0, sizeof(float) * TRI_ATTRS);
    at[A_PATCH] = 0.5f + 0.5f * fbm2d(mx * 0.08f, mz * 0.08f, t->seed + 303u, 2); // manchas
    at[A_DESERT] = k[REGION_DESERT], at[A_FOREST] = k[REGION_FOREST], at[A_HIGH] = k[REGION_HIGHLAND], at[A_FJORD] = k[REGION_FJORD];
    at[A_CLAY] = k[REGION_DESERT] > 0.3f ? world_desert_clay(t->world, mx, mz) : 0.0f;
    float wl = world_water(t->world, mx, mz, 0.0f, NULL);
    at[A_SHORE] = wl > -1e8f ? hm - wl : 99.0f;
    at[A_EDGE] = world_edge_distance(t->world, mx, mz);
    at[A_BANK] = fmaxf(world_river_bank(t->world, mx, mz, NULL), world_lake_bed(t->world, mx, mz)); // el lecho de rios y lagos
    at[A_KIND] = KIND_GROUND;
    at[A_GLACIER] = world_glacier_reach(t->world, mx, mz);
    at[A_WALL] = world_forest_wall(t->world, mx, mz);
    at[A_OPEN] = k[REGION_FOREST] > 0.02f ? world_forest_open(t->world, mx, mz) : 0.0f; // los claros del bosque
    at[A_BURN] = world_quemada(t->world, mx, mz, NULL);                                 // las tierras quemadas
    at[A_ROCKY] = quemada_pedregal(t->world, at[A_BURN], mx, mz);                       // y sus pedregales
}

// El foso de las ciudadelas de la estepa y del bosque (docs/PLAN_CIUDADELAS.md): una franja de tierra oscura afuera de
// su muralla, de FOSO_DE a FOSO_A m de su linea, con su hueco frente a cada puerta (y a su antemuro). Solo el color del
// suelo: el relieve no se cava (cada capa lee las de abajo sin cambiarlas). De 0 a 1.
#define FOSO_DE 3.5f
#define FOSO_A 7.5f
static float ramp(float a, float b, float v) { return Clamp((v - a) / (b - a), 0.0f, 1.0f); }

static float terrain_foso(const Terrain *t, float x, float z) {
    float best = 0.0f;
    for (int i = 0; i < t->murallas; i++) {
        const Muralla *m = &t->muralla[i];
        const CityLine *l = &m->linea;
        if (m->sitio >= 0 || (l->style != CITADEL_RING && l->style != CITADEL_OVAL)) continue;
        float rx = x - m->x, rz = z - m->z, far = l->reach + FOSO_A;
        if (rx * rx + rz * rz > far * far) continue;
        float d = sqrtf(rx * rx + rz * rz) - city_line_dist(l, atan2f(rz, rx));
        float f = ramp(FOSO_DE - 0.8f, FOSO_DE + 0.4f, d) * (1.0f - ramp(FOSO_A - 0.4f, FOSO_A + 0.8f, d));
        for (int g = 0; g < l->gates && f > 0.0f; g++) { // el hueco delante de la puerta
            float mx, mz, ox, oz, half = l->barbican ? CITY_BARBICAN_HALF + 3.5f : 3.5f;
            city_line_gate_mid(l, g, &mx, &mz, &ox, &oz);
            f *= ramp(half, half + 1.5f, fabsf(-(rx - mx) * oz + (rz - mz) * ox));
        }
        best = fmaxf(best, f);
    }
    return best;
}

static Chunk build_chunk(const Terrain *t, int cx, int cz) {
    // El suelo, cortado en franjas en las paredes (push_tri: los muros del borde, de 2 a 5 veces mas triangulos que
    // en el llano), y las rocas y matas.
    enum { GROUND = CHUNK_CELLS * CHUNK_CELLS * 2, TREE_SLOTS = TREE_GRID, PROP_SLOTS = PROP_GRID, PROP_TRIS = 15,
           CAP = GROUND * 5 + PROP_SLOTS * PROP_SLOTS * PROP_TRIS };
    _Static_assert(TREE_SLOTS * TREE_SLOTS == CHUNK_TREES, "un arbol por casilla");
    static float vbuf[CAP * 9], nbuf[CAP * 9];
    static float abuf[CAP * TRI_ATTRS], uvbuf[CAP * 6], tilebuf[CAP * 6], matbuf[CAP * 12];
    static short gvbuf[CAP * 3];
    TriBuf b = { .v = vbuf, .n = nbuf, .attr = abuf, .uv = uvbuf, .tile = tilebuf, .mat = matbuf, .gv = gvbuf, .cap = CAP };
    g_perma_snow = t->plain + 40.0f;
    const float cell = CHUNK_SIZE / CHUNK_CELLS;
    const float ox = cx * CHUNK_SIZE, oz = cz * CHUNK_SIZE;
    // El suelo: dos triangulos por celda, con los pesos de region de su centro. Primero la rejilla con una vuelta de
    // celdas alrededor (Chunk.grid_at): la textura de cada triangulo, si es pared, y sus datos (el color de cada
    // vertice es el medio de los triangulos que lo tocan, y el shader del suelo mezcla cada uno con sus vecinos,
    // tambien los del chunk de al lado: asi no hay costuras entre chunks).
    static float hx[CHUNK_CELLS + 3][CHUNK_CELLS + 3], hgrid[CHUNK_CELLS + 1][CHUNK_CELLS + 1];
    for (int iz = -1; iz <= CHUNK_CELLS + 1; iz++)
        for (int ix = -1; ix <= CHUNK_CELLS + 1; ix++) hx[iz + 1][ix + 1] = terrain_height(t, ox + ix * cell, oz + iz * cell);
    for (int iz = 0; iz <= CHUNK_CELLS; iz++)
        for (int ix = 0; ix <= CHUNK_CELLS; ix++) hgrid[iz][ix] = hx[iz + 1][ix + 1];
    float *grid_at = MemAlloc(GRID_RING * GRID_RING * 2 * TRI_ATTRS * sizeof(float));
    static unsigned char gmat[GRID_RING][GRID_RING][2];
    static bool gwall[GRID_RING][GRID_RING][2];
    for (int iz = -1; iz <= CHUNK_CELLS; iz++)
        for (int ix = -1; ix <= CHUNK_CELLS; ix++) {
            float x0 = ox + ix * cell, z0 = oz + iz * cell;
            Vector3 p00 = { x0, hx[iz + 1][ix + 1], z0 }, p10 = { x0 + cell, hx[iz + 1][ix + 2], z0 };
            Vector3 p01 = { x0, hx[iz + 2][ix + 1], z0 + cell }, p11 = { x0 + cell, hx[iz + 2][ix + 2], z0 + cell };
            float at[TRI_ATTRS];
            cell_attrs(t, x0 + cell * 0.5f, z0 + cell * 0.5f, (p00.y + p10.y + p01.y + p11.y) * 0.25f, at);
            const Vector3 tri[2][3] = { { p00, p01, p10 }, { p10, p01, p11 } };
            for (int k = 0; k < 2; k++) {
                float *g = grid_tri(grid_at, ix, iz, k);
                memcpy(g, at, sizeof(at));
                Vector3 n = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(tri[k][1], tri[k][0]), Vector3Subtract(tri[k][2], tri[k][0])));
                g[A_SLOPE] = 1.0f - n.y; // como push_tri
                g[A_H] = (tri[k][0].y + tri[k][1].y + tri[k][2].y) / 3.0f;
                // Los senderos del bosque, en el medio de cada triangulo: ni en las cuestas, ni en el agua, ni en el lecho.
                if (g[A_FOREST] > 0.02f && g[A_SLOPE] < 0.4f && g[A_SHORE] > 0.3f && g[A_BANK] < 0.45f)
                    g[A_TRAIL] = g[A_FOREST] * world_trail(t->world, (tri[k][0].x + tri[k][1].x + tri[k][2].x) / 3.0f, (tri[k][0].z + tri[k][1].z + tri[k][2].z) / 3.0f);
                if (g[A_BURN] > 0.0f && g[A_SHORE] > 0.3f) // los senderos de las tierras quemadas
                    g[A_TRAIL] = fmaxf(g[A_TRAIL], burnt_trail(t, (tri[k][0].x + tri[k][1].x + tri[k][2].x) / 3.0f, (tri[k][0].z + tri[k][1].z + tri[k][2].z) / 3.0f));
                if (g[A_SHORE] > 0.3f) // el foso de las ciudadelas, en seco
                    g[A_DITCH] = terrain_foso(t, (tri[k][0].x + tri[k][1].x + tri[k][2].x) / 3.0f, (tri[k][0].z + tri[k][1].z + tri[k][2].z) / 3.0f);
                gmat[iz + 1][ix + 1][k] = (unsigned char)ground_tex(g, g[A_SLOPE]);
                gwall[iz + 1][ix + 1][k] = g[A_SLOPE] > WALL_SLOPE;
            }
        }
    // Las manchas grandes de cada vertice (ground_macro): el tono, que se guarda en el chunk (paint_chunk lo usa en cada
    // estacion), y cual de las dos texturas sin repeticion gana en el shader del suelo.
    static float macro[GRID_VERTS][GRID_VERTS];
    float *tone = MemAlloc(GRID_VERTS * GRID_VERTS * sizeof(float));
    for (int vz = 0; vz < GRID_VERTS; vz++)
        for (int vx = 0; vx < GRID_VERTS; vx++) ground_macro(t->seed, ox + vx * cell, oz + vz * cell, &tone[vz * GRID_VERTS + vx], &macro[vz][vx]);
    b.grid = true;
    const int per = (int)(TEX_SPAN / cell), span = per * GROUND_PERIOD; // cuatro celdas del suelo por textura
    for (int iz = 0; iz < CHUNK_CELLS; iz++) {
        for (int ix = 0; ix < CHUNK_CELLS; ix++) {
            float x0 = ox + ix * cell, x1 = x0 + cell, z0 = oz + iz * cell, z1 = z0 + cell;
            Vector3 p00 = { x0, hgrid[iz][ix], z0 }, p10 = { x1, hgrid[iz][ix + 1], z0 };
            Vector3 p01 = { x0, hgrid[iz + 1][ix], z1 }, p11 = { x1, hgrid[iz + 1][ix + 1], z1 };
            // La celda del atlas se repite cada TEX_SPAN m; el lugar en texturas, cada GROUND_PERIOD texturas.
            int gx = cx * CHUNK_CELLS + ix, gz = cz * CHUNK_CELLS + iz;
            float u0 = (float)((gx % per + per) % per) / per, v0 = (float)((gz % per + per) % per) / per;
            float tu = (float)((gx % span + span) % span) / per, tv = (float)((gz % span + span) % span) / per;
            float du = 1.0f / per;
            // Si es una pared, hacia donde sube: si sube a lo largo de x, mira hacia x y lo ancho sigue z.
            b.wall_z = fabsf(p10.y + p11.y - p00.y - p01.y) > fabsf(p01.y + p11.y - p00.y - p10.y);
            // Los vecinos del otro lado de cada vertice (ver emit_tri); nada se mezcla con una pared.
            int m0 = gmat[iz + 1][ix + 1][0], m1 = gmat[iz + 1][ix + 1][1];
            bool w0 = gwall[iz + 1][ix + 1][0], w1 = gwall[iz + 1][ix + 1][1];
#define NB(own, own_wall, r, c, k) ((own_wall) || gwall[r][c][k] ? (float)(own) : (float)gmat[r][c][k])
            const short v00 = (short)(iz * GRID_VERTS + ix), v10 = (short)(v00 + 1), v01 = (short)(v00 + GRID_VERTS), v11 = (short)(v01 + 1);
            float at[TRI_ATTRS];
            memcpy(at, grid_tri(grid_at, ix, iz, 0), sizeof(at));
            float l1[6] = { u0, v0, u0, v0 + du, u0 + du, v0 }, t1[6] = { tu, tv, tu, tv + du, tu + du, tv };
            memcpy(b.local, l1, sizeof(l1));
            memcpy(b.tile_uv, t1, sizeof(t1));
            b.nb[0] = NB(m0, w0, iz + 1, ix + 1, 1), b.nb[1] = NB(m0, w0, iz, ix + 1, 1), b.nb[2] = NB(m0, w0, iz + 1, ix, 1);
            b.corner[0] = v00, b.corner[1] = v01, b.corner[2] = v10;
            b.macro[0] = macro[iz][ix], b.macro[1] = macro[iz + 1][ix], b.macro[2] = macro[iz][ix + 1];
            push_tri(&b, p00, p01, p10, at);
            memcpy(at, grid_tri(grid_at, ix, iz, 1), sizeof(at));
            float l2[6] = { u0 + du, v0, u0, v0 + du, u0 + du, v0 + du }, t2[6] = { tu + du, tv, tu, tv + du, tu + du, tv + du };
            memcpy(b.local, l2, sizeof(l2));
            memcpy(b.tile_uv, t2, sizeof(t2));
            b.nb[0] = NB(m1, w1, iz + 2, ix + 1, 0), b.nb[1] = NB(m1, w1, iz + 1, ix + 2, 0), b.nb[2] = NB(m1, w1, iz + 1, ix + 1, 0);
#undef NB
            b.corner[0] = v10, b.corner[1] = v01, b.corner[2] = v11;
            b.macro[0] = macro[iz][ix + 1], b.macro[1] = macro[iz + 1][ix], b.macro[2] = macro[iz + 1][ix + 1];
            push_tri(&b, p10, p01, p11, at);
        }
    }
    b.grid = false;
    // Rocas y matas (deterministas por posicion, prop_slot): ni en el agua, ni en el campamento, ni en los pueblos.
    // Las rocas que se alzan quedan anotadas para las colisiones.
    ChunkRock rocks[CHUNK_ROCKS];
    int rock_count = 0;
    for (int iz = 0; iz < PROP_SLOTS; iz++)
        for (int ix = 0; ix < PROP_SLOTS; ix++) {
            PropSlot ps;
            int kind = prop_slot(t, cx * PROP_SLOTS + ix, cz * PROP_SLOTS + iz, &ps);
            if (!kind) continue;
            float at[TRI_ATTRS] = { 0 };
            at[A_DESERT] = ps.k[REGION_DESERT], at[A_FOREST] = ps.k[REGION_FOREST] * (1.0f - 0.6f * ps.open), at[A_HIGH] = ps.k[REGION_HIGHLAND],
            at[A_FJORD] = ps.k[REGION_FJORD]; // en un claro, las matas del prado (no las del sotobosque)
            at[A_SLOPE] = ps.slope;
            at[A_BURN] = world_quemada(t->world, ps.base.x, ps.base.z, NULL);
            if (kind == 1) push_rock(&b, ps.base, ps.size, ps.hash, at);
            else push_bush(&b, ps.base, ps.size, ps.size2, ps.patch, at);
            if (kind == 1 && ps.size >= 0.6f && rock_count < CHUNK_ROCKS)
                rocks[rock_count++] = (ChunkRock){ .x = ps.base.x, .y = ps.base.y, .z = ps.base.z, .r = ps.size * 0.65f, .top = ps.base.y + ps.size * 0.9f };
        }
    Chunk ch = { .loaded = true, .cx = cx, .cz = cz };
    memcpy(ch.rocks, rocks, sizeof(ChunkRock) * (size_t)rock_count);
    ch.rock_count = rock_count;
    // Arboles (deterministas por posicion, tree_slot): segun la region, nunca en el agua, el campamento ni lo empinado.
    for (int iz = 0; iz < TREE_SLOTS; iz++)
        for (int ix = 0; ix < TREE_SLOTS; ix++)
            if (tree_slot(t, cx * TREE_SLOTS + ix, cz * TREE_SLOTS + iz, &ch.trees[ch.tree_count])) ch.tree_count++;
    // Formaciones de voxeles (de las fotos de cada region), por casillas de 6 m:
    //  - fiordos: roquerios de basalto en la playa negra y las rompientes, farallones en el mar;
    //  - rios: cantos rodados claros en el cauce y la orilla;
    //  - desierto: farallones en estratos junto al cañon, torres de arenisca y creta blanca;
    //  - altiplano: seracs en el frente del glaciar y tempanos en los lagos de deshielo;
    //  - el mar: tempanos que flotan en invierno (draw_features los muestra segun la estacion).
    const int FS = 8;
    const float fslot = CHUNK_SIZE / FS;
    for (int iz = 0; iz < FS && ch.feat_count < CHUNK_FEATS; iz++)
        for (int ix = 0; ix < FS && ch.feat_count < CHUNK_FEATS; ix++) {
            uint32_t h = hash2(cx * FS + ix, cz * FS + iz, t->seed ^ 0xFEA7u);
            float r0 = (float)(h & 0xFFFF) / 65535.0f, r1 = (float)((h >> 16) & 0xFF) / 255.0f, r2 = (float)(h >> 24) / 255.0f;
            float x = ox + (ix + 0.15f + 0.7f * r1) * fslot, z = oz + (iz + 0.15f + 0.7f * r2) * fslot;
            if (x * x + z * z < 90.0f * 90.0f || near_site(t->world, x, z)) continue;
            float sd; // ni en los pueblos, sus murallas y sus campos (como los arboles)
            int si = world_nearest_settlement(t->world, x, z, &sd);
            if (si >= 0 && sd < (t->world->settlements[si].kind == SETTLE_CAPITAL ? CITY_FIELDS_R1 + 8.0f : VILLAGE_FIELDS_R1 + 6.0f)) continue;
            float k[REGION_COUNT];
            world_region_weights_soft(t->world, x, z, k);
            float y = terrain_height(t, x, z), e = world_edge_distance(t->world, x, z);
            WaterKind wk;
            float wl = world_water(t->world, x, z, 0.0f, &wk);
            int kind = -1;
            float scale = 0.8f + 0.5f * r1;
            if (k[REGION_FJORD] > 0.5f && y > SEA_LEVEL - 4.0f && y < SEA_LEVEL + 3.0f) { // la orilla del mar
                if (y < SEA_LEVEL - 1.5f && r0 < 0.06f) kind = VF_SEA_STACK;
                else if (r0 < 0.22f) kind = VF_BASALT;
            } else if (wk == WATER_SEA && y < SEA_LEVEL - 4.0f) { // mar adentro
                if (r0 < 0.09f) kind = VF_FLOE, y = SEA_LEVEL, scale = 0.7f + 0.8f * r1;
            } else if (k[REGION_DESERT] < 0.5f && wk == WATER_RIVER && r0 < 0.3f && world_river_bank(t->world, x, z, NULL) > 0.5f) {
                kind = VF_BOULDER; // en el cauce
            } else if (k[REGION_DESERT] < 0.5f && wl < -1e8f && r0 < 0.22f && world_river_bank(t->world, x, z, NULL) > 0.6f) {
                kind = VF_BOULDER; // en la orilla
            } else if (k[REGION_DESERT] > 0.6f && wl < -1e8f) {
                bool canyon = e > 115.0f && e < 260.0f; // el cañon al pie del muro de estratos (fuera del muro)
                if (canyon && r0 < 0.035f) kind = VF_MESA, scale = 0.8f + 0.5f * r1;
                else if (r0 < 0.008f) kind = VF_HOODOO;
                else if (r0 < 0.012f) kind = VF_CHALK;
                else if (r0 < 0.015f) kind = VF_MESA;
                else if (r0 < 0.018f) kind = VF_ARCH, scale = 0.85f + 0.3f * r1;
            } else if (k[REGION_HIGHLAND] > 0.5f) {
                // Los bloques caidos del frente del glaciar, a su pie (el frente sale hasta ICE_E + 1 m: src/sim/world.c).
                if (e > 124.0f && e < 150.0f && wl < -1e8f && r0 < 0.16f) kind = VF_SERAC, scale = 0.7f + 0.6f * r1;
                else if (wk == WATER_LAKE && wl > y + 2.0f && r0 < 0.05f) kind = VF_ICEBERG, y = wl;
            }
            if (kind < 0 || near_bridge(t, x, z, feature_radius(kind) * scale + 0.5f)) continue; // ni sobre un puente
            ch.feat[ch.feat_count++] = (ChunkFeature){ x, y, z, r2 * 2.0f * PI, scale, (unsigned char)kind, (unsigned char)(h >> 8),
                                                       (unsigned char)(world_quemada(t->world, x, z, NULL) > 0.5f) };
        }
    seed_decor(t, &ch); // el decorado de OpenGameArt, con sus normas (src/sim/decor.h)
    ch.model = make_model(&b);
    ch.tri = MemAlloc(b.count * TRI_ATTRS * sizeof(float));
    memcpy(ch.tri, abuf, b.count * TRI_ATTRS * sizeof(float));
    ch.gv = MemAlloc(b.count * 3 * sizeof(short));
    memcpy(ch.gv, gvbuf, b.count * 3 * sizeof(short));
    ch.grid_at = grid_at;
    ch.tone = tone;
    paint_chunk(t, &ch, false);
    // Los colores cambian con las estaciones: buffer dinamico.
    UploadMesh(&ch.model.meshes[0], true);
    sample_water(t, &ch, cx, cz, (const float (*)[CHUNK_CELLS + 1])hgrid);
    mesh_water(t, &ch);
    return ch;
}

static void free_chunk(Chunk *c) {
    UnloadModel(c->model);
    free_water(c);
    MemFree(c->tri);
    c->tri = NULL;
    MemFree(c->gv);
    MemFree(c->grid_at);
    MemFree(c->tone);
    c->gv = NULL, c->grid_at = NULL, c->tone = NULL;
    if (c->wbody) MemFree(c->wbody), MemFree(c->wground), MemFree(c->wcell), MemFree(c->wfoam);
    c->wbody = NULL, c->wground = NULL, c->wcell = NULL, c->wfoam = NULL;
    c->loaded = false;
}

// ------------------------------------------------------------------ el horizonte lejano
// Una malla gruesa (una celda por chunk) que cubre FAR_CELLS chunks por lado alrededor del
// jugador, con un hueco donde estan los chunks cargados: asi las montañas, el muro, el hielo
// y el mar se ven a lo lejos. Sin arboles ni textura; el bosque se tiñe de copas oscuras y lo
// lejano se pierde en la bruma del cielo. Los datos del mundo de cada vertice se guardan y,
// al moverse el jugador, solo se piden los de las filas nuevas.
#define FAR_CELLS 100
#define FAR_VERTS (FAR_CELLS + 1)
#define FAR_HAZE_NEAR 350.0f
typedef struct {
    float h, k[REGION_COUNT], edge, glacier, wall, open, burn;
    WaterBodies wb; // sus aguas: far_fill las resuelve en la estacion de las mallas
} FarVert;
static struct {
    bool ready, valid;
    int gx0, gz0; // chunk de la esquina
    FarVert v[FAR_VERTS * FAR_VERTS], tmp[FAR_VERTS * FAR_VERTS];
    Model model;
    Color haze;
    TerrainLook look;
    Texture2D ramp; // las franjas de los muros, por la altura (far_ramp)
    Color ramp_haze;
} g_far;

// La rampa de los muros de lejos: con celdas de 48 m, un triangulo del muro del cañon cruza muchos estratos y, de un solo
// color, el muro se ve como un biombo de triangulos. Con esta textura cada pixel toma la franja de su altura (v sigue la
// altura, como en push_tri): RAMP_COLS columnas de BAND_ROWS filas; la 0, blanca (lo demas); de la 1 a la 7, los estratos
// con la bruma de 0 a 0,8 (la de far_fill, que no puede ir en el color del vertice: se multiplicaria por la franja); de
// la 8 a la 14, las capas del hielo igual (mas suaves). Se rehace cuando cambia el color de la bruma.
#define RAMP_COLS 16
#define RAMP_HAZES 7
static void far_ramp(void) {
    if (g_far.ramp.id && !memcmp(&g_far.ramp_haze, &g_far.haze, sizeof(Color))) return;
    static Color px[RAMP_COLS * BAND_ROWS];
    for (int r = 0; r < BAND_ROWS; r++)
        for (int c = 0; c < RAMP_COLS; c++) {
            Color col = WHITE;
            float y = ((float)r + 0.5f) * TEX_SPAN;
            if (c >= 1 && c <= 2 * RAMP_HAZES) {
                int k = (c - 1) % RAMP_HAZES;
                // El hielo, de lejos, con las capas apenas marcadas (de cerca las cortan las columnas de la textura).
                Color band = c <= RAMP_HAZES ? strata_band(y) : mixc((Color){ 156, 202, 230, 255 }, ice_band(y), 0.3f);
                col = mixc(band, g_far.haze, 0.8f * (float)k / (RAMP_HAZES - 1));
            }
            px[r * RAMP_COLS + c] = col;
        }
    if (!g_far.ramp.id) {
        Image img = { px, RAMP_COLS, BAND_ROWS, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        g_far.ramp = LoadTextureFromImage(img); // 16 x 32: potencia de 2, se repite tambien en OpenGL ES 2.0
        SetTextureFilter(g_far.ramp, TEXTURE_FILTER_POINT);
        SetTextureWrap(g_far.ramp, TEXTURE_WRAP_REPEAT);
    } else UpdateTexture(g_far.ramp, px);
    g_far.ramp_haze = g_far.haze;
}

static void far_sample(const Terrain *t, FarVert *f, int gx, int gz) {
    float x = gx * CHUNK_SIZE, z = gz * CHUNK_SIZE;
    world_water_bodies(t->world, x, z, &f->wb);
    f->h = f->wb.ground > -1e8f ? f->wb.ground : world_height(t->world, x, z);
    world_region_weights_soft(t->world, x, z, f->k);
    f->edge = world_edge_distance(t->world, x, z);
    f->glacier = world_glacier_reach(t->world, x, z);
    f->wall = world_forest_wall(t->world, x, z);
    f->open = f->k[REGION_FOREST] > 0.02f ? world_forest_open(t->world, x, z) : 0.0f;
    f->burn = world_quemada(t->world, x, z, NULL);
}

// Mueve la ventana de datos a la nueva esquina: copia lo que ya estaba y pide lo nuevo.
static void far_shift(const Terrain *t, int gx0, int gz0) {
    for (int j = 0; j < FAR_VERTS; j++)
        for (int i = 0; i < FAR_VERTS; i++) {
            int oi = gx0 + i - g_far.gx0, oj = gz0 + j - g_far.gz0;
            FarVert *dst = &g_far.tmp[j * FAR_VERTS + i];
            if (g_far.valid && oi >= 0 && oj >= 0 && oi < FAR_VERTS && oj < FAR_VERTS) *dst = g_far.v[oj * FAR_VERTS + oi];
            else far_sample(t, dst, gx0 + i, gz0 + j);
        }
    memcpy(g_far.v, g_far.tmp, sizeof(g_far.v));
    g_far.gx0 = gx0, g_far.gz0 = gz0, g_far.valid = true;
}

static void far_fill(const Terrain *t) {
    Mesh *m = &g_far.model.meshes[0];
    const Vector3 sun = Vector3Normalize((Vector3){ -0.45f, 1.0f, -0.3f });
    const Color lake = { 52, 96, 128, 255 }, glacial = { 84, 168, 178, 255 };
    const Color ice = { 198, 220, 236, 255 };
    float ccx = (t->center_cx + 0.5f) * CHUNK_SIZE, ccz = (t->center_cz + 0.5f) * CHUNK_SIZE;
    g_perma_snow = t->plain + 40.0f;
    // El agua de cada vertice en la estacion de las mallas: su nivel (un cauce seco, ninguno) y su hielo.
    static float wlv[FAR_VERTS * FAR_VERTS], wice[FAR_VERTS * FAR_VERTS];
    static unsigned char wkind[FAR_VERTS * FAR_VERTS];
    for (int j = 0; j < FAR_VERTS; j++)
        for (int i = 0; i < FAR_VERTS; i++) {
            int v = j * FAR_VERTS + i;
            WaterNow n;
            wlv[v] = world_water_resolve(t->world, &g_far.v[v].wb, (g_far.gx0 + i) * CHUNK_SIZE, (g_far.gz0 + j) * CHUNK_SIZE, &t->meshed, &n);
            wice[v] = n.ice, wkind[v] = (unsigned char)n.kind;
        }
    int tri = 0;
    for (int j = 0; j < FAR_CELLS; j++)
        for (int i = 0; i < FAR_CELLS; i++) {
            int gx = g_far.gx0 + i, gz = g_far.gz0 + j;
            bool hole = abs(gx - t->center_cx) <= CHUNK_RADIUS && abs(gz - t->center_cz) <= CHUNK_RADIUS;
            const int vi[4] = { j * FAR_VERTS + i, j * FAR_VERTS + i + 1, (j + 1) * FAR_VERTS + i, (j + 1) * FAR_VERTS + i + 1 };
            const FarVert *q[4] = { &g_far.v[vi[0]], &g_far.v[vi[1]], &g_far.v[vi[2]], &g_far.v[vi[3]] };
            Vector3 p[4];
            for (int c = 0; c < 4; c++)
                p[c] = (Vector3){ (gx + (c & 1)) * CHUNK_SIZE, fmaxf(q[c]->h, wlv[vi[c]]), (gz + (c >> 1)) * CHUNK_SIZE };
            const int idx[2][3] = { { 0, 2, 1 }, { 1, 2, 3 } };
            for (int s = 0; s < 2; s++, tri++) {
                float *v = &m->vertices[tri * 9];
                unsigned char *col = &m->colors[tri * 12];
                if (hole) { // triangulo degenerado: el hueco de los chunks cargados
                    memset(v, 0, 9 * sizeof(float));
                    continue;
                }
                const FarVert *a = q[idx[s][0]], *b = q[idx[s][1]], *c = q[idx[s][2]];
                const int va = vi[idx[s][0]], vb = vi[idx[s][1]], vc = vi[idx[s][2]];
                Vector3 p0 = p[idx[s][0]], p1 = p[idx[s][1]], p2 = p[idx[s][2]];
                Vector3 n = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(p1, p0), Vector3Subtract(p2, p0)));
                float at[TRI_ATTRS] = { 0 };
                at[A_H] = (a->h + b->h + c->h) / 3.0f;
                at[A_SLOPE] = 1.0f - n.y;
                at[A_PATCH] = 0.5f;
                at[A_DESERT] = (a->k[REGION_DESERT] + b->k[REGION_DESERT] + c->k[REGION_DESERT]) / 3.0f;
                at[A_FOREST] = (a->k[REGION_FOREST] + b->k[REGION_FOREST] + c->k[REGION_FOREST]) / 3.0f;
                at[A_HIGH] = (a->k[REGION_HIGHLAND] + b->k[REGION_HIGHLAND] + c->k[REGION_HIGHLAND]) / 3.0f;
                at[A_FJORD] = (a->k[REGION_FJORD] + b->k[REGION_FJORD] + c->k[REGION_FJORD]) / 3.0f;
                at[A_SHORE] = 99.0f;
                at[A_EDGE] = (a->edge + b->edge + c->edge) / 3.0f;
                at[A_GLACIER] = (a->glacier + b->glacier + c->glacier) / 3.0f;
                at[A_WALL] = (a->wall + b->wall + c->wall) / 3.0f;
                at[A_OPEN] = (a->open + b->open + c->open) / 3.0f;
                at[A_BURN] = (a->burn + b->burn + c->burn) / 3.0f;
                float water = (wlv[va] + wlv[vb] + wlv[vc]) / 3.0f;
                Color base;
                int ramp = 0; // la columna de la rampa: 0, nada; 1, los estratos; 8, el hielo (mas la bruma)
                if (water <= at[A_H] && at[A_SLOPE] > WALL_SLOPE && at[A_DESERT] > 0.5f) ramp = 1;
                if (water <= at[A_H] && at[A_SLOPE] > WALL_SLOPE && at[A_HIGH] > 0.5f && at[A_EDGE] < 150.0f) ramp = 1 + RAMP_HAZES;
                if (water > at[A_H]) { // agua: el mar, los lagos y, en el altiplano, el deshielo turquesa; con su hielo
                    int w = wlv[va] > -1e8f ? va : wlv[vb] > -1e8f ? vb : vc;
                    base = wkind[w] == WATER_SEA ? sea_tint(water - at[A_H]) : at[A_HIGH] > 0.5f ? glacial : lake; // el mar, por su hondura
                    base.a = 255;
                    base = mixc(base, ice, wice[w]);
                } else {
                    base = ground_color(&t->look, at, at[A_H] - t->plain);
                    float trees = Clamp(tree_density(a->k, 0.0f, at[A_OPEN], 0.5f) / 0.62f, 0.0f, 1.0f) * (at[A_H] < t->look.snowline ? 0.85f : 0.0f) *
                                  (1.0f - Clamp(at[A_WALL] * 2.0f, 0.0f, 1.0f)) * // el muro tras el canal: roca, sin bosque
                                  (1.0f - 0.8f * flora_dry(at[A_DESERT])) *         // la transicion al desierto: secos, sin copa verde
                                  (1.0f - fminf(at[A_BURN] / QUEMADA_SECO, 1.0f));  // las tierras quemadas: secos o ninguno, sin copa
                    base = mixc(base, tree_color(&t->look, (float[TRI_ATTRS]){ [A_PATCH] = 0.6f, [A_KIND] = KIND_CANOPY, [A_H] = at[A_H] }), trees);
                    base = shade(base, 0.55f + 0.45f * fmaxf(0.0f, Vector3DotProduct(n, sun)));
                }
                // La bruma: lo lejano toma el color del cielo (en los muros, de la rampa: su columna).
                float mx = (p0.x + p1.x + p2.x) / 3.0f - ccx, mz = (p0.z + p1.z + p2.z) / 3.0f - ccz;
                float d = sqrtf(mx * mx + mz * mz), hz = Clamp((d - FAR_HAZE_NEAR) / (FAR_CELLS * 0.5f * CHUNK_SIZE - FAR_HAZE_NEAR), 0.0f, 1.0f);
                float haze = hz * (2.0f - hz);
                Color fin = mixc(base, g_far.haze, 0.8f * haze);
                if (ramp) { // el color, de la franja; el vertice, solo la luz
                    unsigned char l = (unsigned char)fminf(255.0f, 255.0f * (0.55f + 0.45f * fmaxf(0.0f, Vector3DotProduct(n, sun))) * g_tex_boost[TT_STRATA] * 0.75f);
                    fin = (Color){ l, l, l, 255 };
                    ramp += (int)lroundf(haze * (RAMP_HAZES - 1));
                }
                float *uv = &m->texcoords[tri * 6];
                Vector3 pts[3] = { p0, p1, p2 };
                for (int k = 0; k < 3; k++) {
                    v[k * 3 + 0] = pts[k].x, v[k * 3 + 1] = pts[k].y, v[k * 3 + 2] = pts[k].z;
                    col[k * 4 + 0] = fin.r, col[k * 4 + 1] = fin.g, col[k * 4 + 2] = fin.b, col[k * 4 + 3] = 255;
                    uv[k * 2 + 0] = ((float)ramp + 0.5f) / RAMP_COLS;
                    uv[k * 2 + 1] = ramp ? (pts[k].y - 0.4f) / (TEX_SPAN * BAND_ROWS) : 0.5f / BAND_ROWS; // se dibuja 0,4 m mas abajo
                }
            }
        }
    UpdateMeshBuffer(*m, 0, m->vertices, m->vertexCount * 3 * sizeof(float), 0);
    UpdateMeshBuffer(*m, 1, m->texcoords, m->vertexCount * 2 * sizeof(float), 0);
    UpdateMeshBuffer(*m, 3, m->colors, m->vertexCount * 4, 0);
    far_ramp();
    g_far.look = t->look;
}

static void far_update(const Terrain *t) {
    if (!g_far.ready) {
        Mesh mesh = { 0 };
        mesh.triangleCount = FAR_CELLS * FAR_CELLS * 2;
        mesh.vertexCount = mesh.triangleCount * 3;
        mesh.vertices = MemAlloc(mesh.vertexCount * 3 * sizeof(float));
        mesh.texcoords = MemAlloc(mesh.vertexCount * 2 * sizeof(float));
        mesh.colors = MemAlloc(mesh.vertexCount * 4);
        UploadMesh(&mesh, true);
        g_far.model = LoadModelFromMesh(mesh);
        g_far.ready = true;
        if (!g_far.haze.a) g_far.haze = (Color){ 168, 196, 214, 255 };
        far_ramp();
        g_far.model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = g_far.ramp;
    }
    far_shift(t, t->center_cx - FAR_CELLS / 2, t->center_cz - FAR_CELLS / 2);
    far_fill(t);
}

void terrain_set_haze(Terrain *t, Color haze) {
    Color o = g_far.haze;
    if (abs(o.r - haze.r) + abs(o.g - haze.g) + abs(o.b - haze.b) < 9) return;
    g_far.haze = haze;
    if (g_far.ready && t->has_center) far_fill(t);
}

void terrain_init(Terrain *t, unsigned seed) {
    if (!g_atlas_tried) { // una vez: el atlas sirve para cualquier mundo
        g_atlas_tried = true;
        Image img = LoadImage(platform_asset_path("assets/terrain/texturas.png"));
        platform_note_asset("assets/terrain/texturas.png", img.data != NULL);
        if (img.data) {
            // Cuanto aclarar cada celda: lo que la lleve a un gris medio de 205.
            Color *px = LoadImageColors(img);
            int cell = img.width / TEX_COLS;
            for (int i = 0; i < 16 && cell > 0; i++) {
                float sum = 0.0f;
                for (int y = 0; y < cell; y++)
                    for (int x = 0; x < cell; x++) {
                        Color c = px[((i / TEX_COLS) * cell + y) * img.width + (i % TEX_COLS) * cell + x];
                        sum += (c.r + c.g + c.b) / 3.0f;
                    }
                g_tex_boost[i] = Clamp(205.0f / fmaxf(sum / (cell * cell), 1.0f), 1.0f, 1.6f);
            }
            UnloadImageColors(px);
            g_atlas = LoadTextureFromImage(img);
            SetTextureFilter(g_atlas, TEXTURE_FILTER_POINT); // pixeles nitidos (low-res)
            UnloadImage(img);
        }
        load_ground_shader(); // con el brillo de cada celda (g_tex_boost)
    }
    memset(t, 0, sizeof(*t));
    g_far.valid = false; // otro mundo: el horizonte se vuelve a pedir
    t->seed = seed;
    t->world = world_for_seed(seed);
    t->plain = terrain_plain_height(t);
    // Los puentes: el largo de cada pueblo (dos con el mismo cruce, uno solo), los del canal y el de cada pueblo sobre un
    // arroyo. Uno de arroyo que quede encima de otro (cerca de una junta de rios, o el mismo de otro pueblo), no va.
    for (int i = 0; i < t->world->settlement_count; i++) {
        t->has_puente[i] = decor_bridge_long(t->world, t->world->settlements[i].x, t->world->settlements[i].z, &t->puente[i]);
        for (int j = 0; j < i && t->has_puente[i]; j++)
            if (t->has_puente[j] && puente_cerca(&t->puente[j], t->puente[i].x, t->puente[i].z, 6.0f)) t->has_puente[i] = false;
    }
    for (int k = 0; k < PUENTES_CANAL; k++)
        t->has_puente[TERRAIN_PUENTES_CANAL + k] = decor_bridge_canal(t->world, k, &t->puente[TERRAIN_PUENTES_CANAL + k]);
    for (int i = 0; i < t->world->settlement_count; i++) {
        int a = TERRAIN_PUENTES_ARROYO + i;
        t->has_puente[a] = decor_bridge_creek(t->world, t->world->settlements[i].x, t->world->settlements[i].z, &t->puente[a]);
        for (int j = 0; j < a && t->has_puente[a]; j++)
            if (t->has_puente[j] && puente_cerca(&t->puente[j], t->puente[a].x, t->puente[a].z, 8.0f)) t->has_puente[a] = false;
    }
    // Las murallas de piezas: la de cada capital.
    for (int i = 0; i < t->world->settlement_count && i < SETTLEMENTS_MAX; i++) {
        t->muralla_de[i] = -1;
        if (t->murallas < TERRAIN_MURALLAS && muralla_capital(t->world, i, &t->muralla[t->murallas])) t->muralla_de[i] = (int8_t)t->murallas++;
    }
    for (int i = 0; i < t->world->site_count && t->murallas < TERRAIN_MURALLAS; i++) // los fuertes y las fortalezas derruidas
        if (muralla_sitio(t->world, i, &t->muralla[t->murallas])) t->murallas++;
    t->quemadas = 0; // las tierras quemadas: lo que choca de cada una (armada aca, fuera de la pila)
    static Quemada q;
    for (int i = 0; i < t->world->site_count && t->quemadas < TERRAIN_QUEMADAS; i++)
        if (quemada_armar(t->world, i, &q)) quemada_choques(&q, &t->quemada[t->quemadas++]);
    // Aspecto inicial: verano seco, sin nieve, el glaciar atras y los cauces llenos.
    t->look = (TerrainLook){ .greenness = 0.4f, .snowline = t->plain + 40.0f, .temp = 20.0f, .temp_late = 20.0f, .melt = 1.0f };
    t->meshed = look_season(&t->look);
}

static bool look_changed(const TerrainLook *a, const TerrainLook *b) {
    return fabsf(a->greenness - b->greenness) > 0.02f || fabsf(a->autumn - b->autumn) > 0.02f ||
           fabsf(a->snow_cover - b->snow_cover) > 0.02f || fabsf(a->wetness - b->wetness) > 0.03f ||
           fabsf(a->snowline - b->snowline) > 0.25f || fabsf(a->glacier - b->glacier) > 0.01f;
}

// ¿Cambio el agua lo bastante para rehacer sus mallas? (la crecida, unos cm; el hielo, un cuarto de grado)
static bool season_changed(const WaterSeason *a, const WaterSeason *b) {
    return fabsf(a->flood - b->flood) > 0.03f || fabsf(a->temp - b->temp) > 0.25f || fabsf(a->temp_late - b->temp_late) > 0.25f ||
           fabsf(a->melt - b->melt) > 0.02f || fabsf(a->sea_ice - b->sea_ice) > 0.02f;
}

void terrain_set_look(Terrain *t, const TerrainLook *look) {
    bool repaint = look_changed(&t->look, look);
    // El agua que se consulta (terrain_water, terrain_ice) sigue al clima en cada cuadro; sus mallas, de a saltos.
    t->look.flood = look->flood, t->look.temp = look->temp, t->look.temp_late = look->temp_late;
    t->look.melt = look->melt, t->look.sea_ice = look->sea_ice, t->look.floes = look->floes;
    WaterSeason now = look_season(&t->look);
    bool water = season_changed(&t->meshed, &now);
    if (water) {
        t->meshed = now;
        for (int i = 0; i < CHUNK_SLOTS; i++) t->slots[i].water_dirty = t->slots[i].loaded;
    }
    if (repaint) {
        t->look = *look;
        for (int i = 0; i < CHUNK_SLOTS; i++)
            if (t->slots[i].loaded) paint_chunk(t, &t->slots[i], true);
    }
    if ((repaint || water) && g_far.ready && t->has_center) far_fill(t);
    // Las mallas del agua, de a unos chunks por cuadro: la estacion cambia despacio.
    for (int i = 0, budget = 8; i < CHUNK_SLOTS && budget > 0; i++)
        if (t->slots[i].loaded && t->slots[i].water_dirty) mesh_water(t, &t->slots[i]), budget--;
}

static float fract1(float x) { return x - floorf(x); }

void terrain_draw_water(const Terrain *t, float time) {
    if (!t->has_center) return;
    // Oleaje leve: el brillo del agua respira (los colores de sus vertices van con 1/0,94: mesh_water); el
    // hielo no. La espuma late con las olas. Con el shader, todo eso lo hace el (los uniformes de este cuadro).
    unsigned char glow = (unsigned char)(255.0f * (0.94f + 0.06f * sinf(time * 1.3f)));
    unsigned char foam = (unsigned char)(255.0f * (0.45f + 0.25f * sinf(time * 1.7f)));
    if (g_water_shader_ok) {
        float ox = (float)t->center_cx * CHUNK_SIZE, oz = (float)t->center_cz * CHUNK_SIZE;
        Vector4 origin = { ox, 0.0f, oz, fmodf(time, 120.0f) };
        float a = fract1(time / 1.6f);
        Vector4 phase = { a, fract1(a + 0.5f), fract1(time * 0.021f), fract1(time * 0.013f) };
        Vector4 pulse = { sinf(time * 1.7f), cosf(time * 1.7f), 0.0f, 0.0f };
        Vector4 bodies[TERRAIN_RIPPLES];
        for (int i = 0; i < TERRAIN_RIPPLES; i++) { // sin nadie: lejos, sin espuma (y radio 1: el shader divide)
            bodies[i] = (Vector4){ 500.0f, 500.0f, 1.0f, 0.0f };
            if (i >= g_ripple_count) continue;
            const Vector4 *r = &g_ripples[i];
            float pulse_r = 1.0f + 0.12f * sinf(time * 3.1f + (float)i * 1.7f); // la onda que va y viene
            bodies[i] = (Vector4){ r->x - ox, r->y - oz, fmaxf(0.3f, r->z * pulse_r), Clamp(r->w, 0.0f, 1.0f) };
        }
        SetShaderValue(g_water_shader, g_wloc_origin, &origin, SHADER_UNIFORM_VEC4);
        SetShaderValue(g_water_shader, g_wloc_phase, &phase, SHADER_UNIFORM_VEC4);
        SetShaderValue(g_water_shader, g_wloc_pulse, &pulse, SHADER_UNIFORM_VEC4);
        if (g_wloc_bodies >= 0) SetShaderValueV(g_water_shader, g_wloc_bodies, bodies, SHADER_UNIFORM_VEC4, TERRAIN_RIPPLES);
        glow = 255;
    }
    const Color tint[W_MESHES] = { { glow, glow, glow, 255 }, WHITE, { 255, 255, 255, foam } };
    for (int m = 0; m < W_MESHES; m++)
        for (int i = 0; i < CHUNK_SLOTS; i++) {
            const Chunk *ch = &t->slots[i];
            if (ch->loaded && ch->has_water[m]) DrawModel(ch->water[m], (Vector3){ 0 }, 1.0f, tint[m]);
        }
}

// La bruma de las cascadas: una mota blanda (un degradado redondo de 16x16), una vez.
static Texture2D g_mist_tex;
static bool g_mist_tried;

void terrain_draw_falls(const Terrain *t, float time) {
    if (!t->has_center || !t->world || t->world->fall_count == 0) return;
    const World *w = t->world;
    const Color sheet = { 96, 158, 198, 190 }, shine = { 214, 236, 246, 225 }, ice = { 198, 220, 236, 240 };
    float cx = ((float)t->center_cx + 0.5f) * CHUNK_SIZE, cz = ((float)t->center_cz + 0.5f) * CHUNK_SIZE;
    float reach = ((float)CHUNK_RADIUS + 0.5f) * CHUNK_SIZE;
    const WaterSeason *season = &t->meshed; // como el agua de las mallas
    if (!g_mist_tried) {
        g_mist_tried = true;
        Image img = GenImageGradientRadial(16, 16, 0.0f, WHITE, (Color){ 255, 255, 255, 0 }); // blanca hasta el borde transparente
        g_mist_tex = LoadTextureFromImage(img);
        UnloadImage(img);
    }
    // Lo que se ve de cada cascada cercana: la cortina baja por la textura de las ondas (ahora, aguas abajo).
    int near[64], nn = 0;
    for (int i = 0; i < w->fall_count && nn < 64; i++) {
        const Waterfall *f = &w->falls[i];
        if (fabsf(f->x - cx) > reach || fabsf(f->z - cz) > reach) continue;
        if (f->river >= 0 && world_channel_state(w, f->river, season) == CHANNEL_DRY) continue; // seco: no cae nada
        near[nn++] = i;
    }
    if (!nn) return;
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling(); // la cortina se ve de los dos lados
    // 1) El cuerpo de la cortina: agua celeste translucida (textura de ondas) en cuatro tiras con brillo propio.
    if (g_water_tex.id) {
        rlSetTexture(g_water_tex.id);
        rlBegin(RL_QUADS);
        for (int n = 0; n < nn; n++) {
            int i = near[n];
            const Waterfall *f = &w->falls[i];
            // Su rio: con poca agua, una cortina angosta; helado, de hielo y quieto, sin espuma ni bruma.
            float full = f->river >= 0 ? Clamp(world_river_share(w, f->river, season) / WORLD_FULL_SHARE, 0.0f, 1.0f) : 1.0f;
            float frozen = f->river >= 0 ? world_river_ice(w, f->river, season) : 0.0f;
            float ax = cosf(f->yaw), az = -sinf(f->yaw), hw = (f->width * 0.5f + 0.5f) * (0.35f + 0.65f * full); // a lo ancho de la caida
            float top, bot;
            world_fall_curtain(w, f, season, &top, &bot); // de la cresta al agua que la recibe, sin rendijas
            float drop = f->top - f->bottom;
            float slide = fract1(time * (0.9f + 0.15f * Clamp(drop / 10.0f, 0.0f, 1.0f)));
            float v0 = frozen > 0.5f ? 0.0f : -slide, v1 = v0 + (top - bot) / 5.0f;
            for (int s = 0; s < 4; s++) { // cuatro tiras, cada una con su brillo que baja
                float u0 = -1.0f + 0.5f * (float)s, u1 = u0 + 0.5f;
                Color c = mixc(sheet, shine, 0.35f * (0.5f + 0.5f * sinf(time * 6.0f + (float)s * 1.7f + (float)i)));
                c = mixc(c, ice, frozen);
                float tu0 = u0 * hw / 3.0f, tu1 = u1 * hw / 3.0f;
                Vector3 a = { f->x + ax * u0 * hw, top, f->z + az * u0 * hw }, b = { f->x + ax * u1 * hw, top, f->z + az * u1 * hw };
                Vector3 d = { f->bx + ax * u0 * hw, bot, f->bz + az * u0 * hw }, e = { f->bx + ax * u1 * hw, bot, f->bz + az * u1 * hw };
                rlColor4ub(c.r, c.g, c.b, c.a);
                rlTexCoord2f(tu0, v0), rlVertex3f(a.x, a.y, a.z);
                rlTexCoord2f(tu0, v1), rlVertex3f(d.x, d.y, d.z);
                rlTexCoord2f(tu1, v1), rlVertex3f(e.x, e.y, e.z);
                rlTexCoord2f(tu1, v0), rlVertex3f(b.x, b.y, b.z);
            }
        }
        rlEnd();
        rlDrawRenderBatchActive();
        rlSetTexture(0);
    }
    // 2) Los jirones que caen: la espuma estirada a lo largo de la caida y en dos capas, mas densa y blanca al
    // pie que en la cresta. Se repite sin saltos y se apaga con el hielo.
    if (g_foam_tex.id) {
        rlSetTexture(g_foam_tex.id);
        rlBegin(RL_QUADS);
        for (int n = 0; n < nn; n++) {
            int i = near[n];
            const Waterfall *f = &w->falls[i];
            float full = f->river >= 0 ? Clamp(world_river_share(w, f->river, season) / WORLD_FULL_SHARE, 0.0f, 1.0f) : 1.0f;
            float frozen = f->river >= 0 ? world_river_ice(w, f->river, season) : 0.0f;
            float drop = f->top - f->bottom;
            if (frozen > 0.5f || drop < 0.2f) continue;
            float lift = f->river >= 0 ? world_river_offset(w, f->river, season) : 0.5f * season->flood;
            float ax = cosf(f->yaw), az = -sinf(f->yaw), hw = (f->width * 0.5f + 0.5f) * (0.35f + 0.65f * full);
            float top = f->top + lift + 0.05f, bot = f->bottom + lift + 0.05f;
            float speed = 0.85f + 0.036f * fminf(drop, 45.0f); // vueltas de textura por segundo (cada vuelta, 6 m)
            float vspan = fmaxf(0.8f, drop / 6.0f), uspan = fmaxf(0.5f, hw / 1.3f); // celdas estiradas a lo alto: jirones
            unsigned char a0 = (unsigned char)(115.0f * (0.45f + 0.55f * full));
            unsigned char a1 = (unsigned char)(210.0f * (0.45f + 0.55f * full));
            for (int layer = 0; layer < 2; layer++) {
                float slide = fract1(time * speed * (layer ? 0.83f : 1.0f) + (float)layer * 0.39f + (float)i * 0.17f);
                float v0 = -slide, v1 = v0 + vspan;
                float u0 = -uspan + (float)layer * 0.43f + (float)i * 0.29f, u1 = uspan + (float)layer * 0.43f + (float)i * 0.29f;
                unsigned char t = layer ? (unsigned char)(a0 * 0.52f) : a0;
                unsigned char b = layer ? (unsigned char)(a1 * 0.58f) : a1;
                rlColor4ub(225, 242, 252, t);
                rlTexCoord2f(u0, v0), rlVertex3f(f->x - ax * hw, top, f->z - az * hw);
                rlColor4ub(255, 255, 255, b);
                rlTexCoord2f(u0, v1), rlVertex3f(f->bx - ax * hw, bot, f->bz - az * hw);
                rlTexCoord2f(u1, v1), rlVertex3f(f->bx + ax * hw, bot, f->bz + az * hw);
                rlColor4ub(225, 242, 252, t);
                rlTexCoord2f(u1, v0), rlVertex3f(f->x + ax * hw, top, f->z + az * hw);
            }
        }
        rlEnd();
        rlDrawRenderBatchActive();
        rlSetTexture(0);
    }
    // 3) La espuma que tapa las juntas: una banda en la cresta (donde el rio se vuelve cortina) y otra al pie
    // (donde la cortina choca con el agua), mas altas cuanto mayor es la caida. Siguen la cortina, un poco hacia
    // afuera para no pelear con ella.
    if (g_foam_tex.id) {
        rlSetTexture(g_foam_tex.id);
        rlBegin(RL_QUADS);
        float fslide = fract1(time * 0.55f);
        for (int n = 0; n < nn; n++) {
            int i = near[n];
            const Waterfall *f = &w->falls[i];
            float full = f->river >= 0 ? Clamp(world_river_share(w, f->river, season) / WORLD_FULL_SHARE, 0.0f, 1.0f) : 1.0f;
            float frozen = f->river >= 0 ? world_river_ice(w, f->river, season) : 0.0f;
            if (frozen > 0.5f) continue;
            float lift = f->river >= 0 ? world_river_offset(w, f->river, season) : 0.5f * season->flood;
            float ax = cosf(f->yaw), az = -sinf(f->yaw), hw = (f->width * 0.5f + 0.5f) * (0.35f + 0.65f * full);
            float dx = sinf(f->yaw), dz = cosf(f->yaw); // aguas abajo
            float top = f->top + lift + 0.08f, bot = f->bottom + lift + 0.05f, drop = f->top - f->bottom;
            if (drop < 0.2f) continue;
            unsigned char ca = (unsigned char)(235.0f * (0.82f + 0.18f * sinf(time * 4.0f + (float)i)) * (0.45f + 0.55f * full));
            float lx = f->bx - f->x, lz = f->bz - f->z;
            for (int band = 0; band < 2; band++) { // 0: la cresta, 1: el pie
                float h = band == 0 ? fmaxf(0.6f, fminf(0.14f * drop, 3.0f)) : fmaxf(0.9f, fminf(0.15f * drop, 2.8f));
                float k0 = band == 0 ? 0.0f : fmaxf(0.0f, 1.0f - h / drop);
                float k1 = band == 0 ? fminf(1.0f, h / drop) : 1.0f;
                float wf = hw + 0.35f + (band ? 0.45f : 0.0f) + 0.04f * fminf(drop, 20.0f); // un poco mas ancha que la cortina
                float off = band == 0 ? 0.08f : 0.16f;
                float x0 = f->x + lx * k0 + dx * off, z0 = f->z + lz * k0 + dz * off, y0 = top + (bot - top) * k0;
                float x1 = f->x + lx * k1 + dx * off, z1 = f->z + lz * k1 + dz * off, y1 = top + (bot - top) * k1;
                float u0 = 0.0f, u1 = 2.0f * wf / 2.0f;
                float vv0 = fract1(-fslide * (band == 0 ? 0.7f : 1.5f) + (float)i * 0.31f + (float)band * 0.47f), vv1 = vv0 + h / 2.0f;
                rlColor4ub(250, 252, 255, ca);
                rlTexCoord2f(u0, vv0), rlVertex3f(x0 - ax * wf, y0, z0 - az * wf);
                rlTexCoord2f(u0, vv1), rlVertex3f(x1 - ax * wf, y1, z1 - az * wf);
                rlTexCoord2f(u1, vv1), rlVertex3f(x1 + ax * wf, y1, z1 + az * wf);
                rlTexCoord2f(u1, vv0), rlVertex3f(x0 + ax * wf, y0, z0 + az * wf);
            }
        }
        rlEnd();
        // 4) La espuma al pie: un ovalo de espuma texturada que late y se desvanece en el borde (ya no un abanico
        // blanco liso). Se dibuja sobre el agua, delante del pie.
        rlBegin(RL_TRIANGLES);
        for (int n = 0; n < nn; n++) {
            int i = near[n];
            const Waterfall *f = &w->falls[i];
            float full = f->river >= 0 ? Clamp(world_river_share(w, f->river, season) / WORLD_FULL_SHARE, 0.0f, 1.0f) : 1.0f;
            float frozen = f->river >= 0 ? world_river_ice(w, f->river, season) : 0.0f;
            float drop = f->top - f->bottom;
            if (frozen > 0.5f || drop < 0.2f) continue;
            float lift = f->river >= 0 ? world_river_offset(w, f->river, season) : 0.5f * season->flood;
            float ax = cosf(f->yaw), az = -sinf(f->yaw), hw = (f->width * 0.5f + 0.5f) * (0.35f + 0.65f * full);
            float dx = sinf(f->yaw), dz = cosf(f->yaw); // aguas abajo
            float bot = f->bottom + lift + 0.05f;
            // La espuma de la cresta sobre el agua, justo antes del borde: un ovalo blanco que marca el labio.
            float wl = hw + 0.35f + 0.04f * fminf(drop, 20.0f), ll = 0.55f + 0.03f * fminf(drop, 20.0f);
            float ral = wl, rdl = fminf(3.0f, 1.1f + 0.05f * drop);
            float lx0 = f->x - dx * ll, lz0 = f->z - dz * ll, yl = f->top + lift + 0.07f;
            float lip = time * 0.45f + (float)i * 0.21f;
            unsigned char acl = (unsigned char)(225.0f * (0.55f + 0.45f * full) * (0.85f + 0.15f * sinf(time * 4.0f + (float)i * 1.7f)));
            for (int k = 0; k < 18; k++) {
                float a0 = (float)k / 18.0f * 2.0f * PI, a1 = (float)(k + 1) / 18.0f * 2.0f * PI;
                float ac0 = cosf(a0) * ral, al0 = sinf(a0) * rdl, ac1 = cosf(a1) * ral, al1 = sinf(a1) * rdl;
                rlColor4ub(255, 255, 255, acl);
                rlTexCoord2f(lip, lip * 0.7f), rlVertex3f(lx0, yl, lz0);
                rlColor4ub(255, 255, 255, 0);
                rlTexCoord2f(ac0 / 1.8f + lip, al0 / 1.8f + lip * 0.7f), rlVertex3f(lx0 + ax * ac0 + dx * al0, yl, lz0 + az * ac0 + dz * al0);
                rlTexCoord2f(ac1 / 1.8f + lip, al1 / 1.8f + lip * 0.7f), rlVertex3f(lx0 + ax * ac1 + dx * al1, yl, lz0 + az * ac1 + dz * al1);
            }
            float pulse = 0.85f + 0.15f * sinf(time * 4.2f + (float)i * 1.3f);
            float ra = (hw * 1.02f + 0.8f + 0.05f * drop) * pulse; // a lo ancho
            float rd = (hw * 0.95f + 1.0f + 0.10f * drop) * pulse; // aguas abajo
            float mx = f->bx + dx * hw * 0.30f, mz = f->bz + dz * hw * 0.30f, yy = bot + 0.10f;
            float churn = time * 0.30f, uc = churn + (float)i * 0.19f, vc = churn * 0.6f + (float)i * 0.13f;
            unsigned char ac = (unsigned char)(225.0f * (0.55f + 0.45f * full));
            for (int k = 0; k < 18; k++) {
                float a0 = (float)k / 18.0f * 2.0f * PI, a1 = (float)(k + 1) / 18.0f * 2.0f * PI;
                float across = cosf(a0) * ra, along = sinf(a0) * rd;
                float bx0 = mx + ax * across + dx * along, bz0 = mz + az * across + dz * along;
                float across1 = cosf(a1) * ra, along1 = sinf(a1) * rd;
                float bx1 = mx + ax * across1 + dx * along1, bz1 = mz + az * across1 + dz * along1;
                rlColor4ub(255, 255, 255, ac);
                rlTexCoord2f(uc, vc), rlVertex3f(mx, yy, mz);
                rlColor4ub(255, 255, 255, 0);
                rlTexCoord2f(across / 2.2f + churn + (float)i * 0.19f, along / 2.2f + churn * 0.6f + (float)i * 0.13f), rlVertex3f(bx0, yy, bz0);
                rlTexCoord2f(across1 / 2.2f + churn + (float)i * 0.19f, along1 / 2.2f + churn * 0.6f + (float)i * 0.13f), rlVertex3f(bx1, yy, bz1);
            }
        }
        rlEnd();
        rlDrawRenderBatchActive();
        rlSetTexture(0);
    }
    // 5) Los anillos al pie: arcos blancos mas anchos que se abren y se van aguas abajo (las ondas de la caida al
    // chocar). Van por encima de la espuma del pie.
    rlBegin(RL_TRIANGLES);
    for (int n = 0; n < nn; n++) {
        int i = near[n];
        const Waterfall *f = &w->falls[i];
        float full = f->river >= 0 ? Clamp(world_river_share(w, f->river, season) / WORLD_FULL_SHARE, 0.0f, 1.0f) : 1.0f;
        float frozen = f->river >= 0 ? world_river_ice(w, f->river, season) : 0.0f;
        if (frozen > 0.5f) continue;
        float lift = f->river >= 0 ? world_river_offset(w, f->river, season) : 0.5f * season->flood;
        float hw = (f->width * 0.5f + 0.5f) * (0.35f + 0.65f * full), bot = f->bottom + lift + 0.05f;
        float dx = sinf(f->yaw), dz = cosf(f->yaw); // aguas abajo
        float drop = f->top - f->bottom, swell = 0.8f + 0.2f * Clamp(drop / 12.0f, 0.0f, 1.0f);
        float ring_w = fminf(hw, 10.0f);
        float cxr = f->bx + dx * hw * 0.35f, czr = f->bz + dz * hw * 0.35f;
        for (int k = 0; k < 4; k++) {
            float age = fract1(time * 0.38f + (float)k / 4.0f + (float)i * 0.21f);
            float r0 = (0.8f + ring_w * (0.25f + 1.65f * age)) * swell, r1 = r0 + (0.45f + 0.95f * age) * swell;
            float fade = 1.0f - age;
            unsigned char ra = (unsigned char)(235.0f * fade * sqrtf(fade) * (0.55f + 0.45f * full));
            if (ra < 5) continue;
            float yy = bot + 0.10f + 0.012f * (float)k;
            for (int s = 0; s < 20; s++) {
                float a0 = (float)s / 20.0f * 2.0f * PI, a1 = (float)(s + 1) / 20.0f * 2.0f * PI;
                rlColor4ub(238, 248, 255, ra);
                rlVertex3f(cxr + cosf(a0) * r0, yy, czr + sinf(a0) * r0);
                rlVertex3f(cxr + cosf(a1) * r0, yy, czr + sinf(a1) * r0);
                rlVertex3f(cxr + cosf(a1) * r1, yy, czr + sinf(a1) * r1);
                rlVertex3f(cxr + cosf(a0) * r0, yy, czr + sinf(a0) * r0);
                rlVertex3f(cxr + cosf(a1) * r1, yy, czr + sinf(a1) * r1);
                rlVertex3f(cxr + cosf(a0) * r1, yy, czr + sinf(a0) * r1);
            }
        }
    }
    rlEnd();
    // La bruma al pie: motas blandas que suben, se abren y se desvanecen (de cara a la camara, sin tapar lo de
    // atras: no escriben la profundidad). Mas en las caidas altas y anchas.
    if (g_mist_tex.id) {
        Matrix view = rlGetMatrixModelview();
        Vector3 right = { view.m0, view.m4, view.m8 }, up = { view.m1, view.m5, view.m9 };
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        rlSetTexture(g_mist_tex.id);
        rlBegin(RL_QUADS);
        for (int n = 0; n < nn; n++) {
            int i = near[n];
            const Waterfall *f = &w->falls[i];
            float full = f->river >= 0 ? Clamp(world_river_share(w, f->river, season) / WORLD_FULL_SHARE, 0.0f, 1.0f) : 1.0f;
            float frozen = f->river >= 0 ? world_river_ice(w, f->river, season) : 0.0f;
            if (frozen > 0.5f) continue;
            float lift = f->river >= 0 ? world_river_offset(w, f->river, season) : 0.5f * season->flood;
            float hw = (f->width * 0.5f + 0.5f) * (0.35f + 0.65f * full), bot = f->bottom + lift;
            float drop = f->top - f->bottom, power = Clamp(drop / 8.0f, 0.3f, 1.0f) * (0.4f + 0.6f * full);
            int puffs = 4 + (int)(8.0f * power);
            for (int k = 0; k < puffs; k++) {
                float seed = (float)(hash2(i, k, 0xB2u) & 1023u) / 1023.0f;
                float age = fract1(time * 0.22f + seed); // cada mota vive unos 4,5 s
                float ang = seed * 2.0f * PI + (float)k * 2.4f, spread = hw * (0.5f + 1.3f * age);
                Vector3 at = { f->bx + cosf(ang) * spread, bot + 0.4f + (1.0f + 0.4f * drop) * power * age, f->bz + sinf(ang) * spread };
                float size = (1.2f + 2.4f * age) * (0.6f + 0.4f * power) * (0.6f + 0.25f * hw);
                unsigned char alpha = (unsigned char)(150.0f * power * (1.0f - age) * fminf(1.0f, age * 5.0f) * (1.0f - frozen));
                Vector3 rx = Vector3Scale(right, size), uy = Vector3Scale(up, size);
                rlColor4ub(240, 246, 250, alpha);
                rlTexCoord2f(0.0f, 0.0f), rlVertex3f(at.x - rx.x + uy.x, at.y - rx.y + uy.y, at.z - rx.z + uy.z);
                rlTexCoord2f(0.0f, 1.0f), rlVertex3f(at.x - rx.x - uy.x, at.y - rx.y - uy.y, at.z - rx.z - uy.z);
                rlTexCoord2f(1.0f, 1.0f), rlVertex3f(at.x + rx.x - uy.x, at.y + rx.y - uy.y, at.z + rx.z - uy.z);
                rlTexCoord2f(1.0f, 0.0f), rlVertex3f(at.x + rx.x + uy.x, at.y + rx.y + uy.y, at.z + rx.z + uy.z);
            }
        }
        rlEnd();
        rlSetTexture(0);
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
    }
    rlEnableBackfaceCulling();
}

static bool in_range(int cx, int cz, int ccx, int ccz) {
    return abs(cx - ccx) <= CHUNK_RADIUS && abs(cz - ccz) <= CHUNK_RADIUS;
}

void terrain_update(Terrain *t, Vector3 pos) {
    int ccx = (int)floorf(pos.x / CHUNK_SIZE);
    int ccz = (int)floorf(pos.z / CHUNK_SIZE);
    if (t->has_center && ccx == t->center_cx && ccz == t->center_cz) return;
    t->center_cx = ccx;
    t->center_cz = ccz;
    t->has_center = true;

    // 1) Libera los chunks que quedaron fuera del radio.
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        Chunk *c = &t->slots[i];
        if (c->loaded && !in_range(c->cx, c->cz, ccx, ccz)) free_chunk(c);
    }
    // 2) Genera los que faltan en los huecos libres.
    for (int dz = -CHUNK_RADIUS; dz <= CHUNK_RADIUS; dz++) {
        for (int dx = -CHUNK_RADIUS; dx <= CHUNK_RADIUS; dx++) {
            int cx = ccx + dx, cz = ccz + dz;
            bool present = false;
            for (int i = 0; i < CHUNK_SLOTS && !present; i++)
                present = t->slots[i].loaded && t->slots[i].cx == cx && t->slots[i].cz == cz;
            if (present) continue;
            for (int i = 0; i < CHUNK_SLOTS; i++) {
                if (!t->slots[i].loaded) {
                    t->slots[i] = build_chunk(t, cx, cz);
                    break;
                }
            }
        }
    }
    far_update(t);
}

// Las formaciones de voxeles de los chunks cargados (los tempanos de los lagos suben con la crecida). Los del
// mar salen con el frio (TerrainLook.floes: cada uno desde su umbral) y van a la deriva, meciendose.
static void draw_features(const Terrain *t) {
    float time = (float)GetTime();
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded) continue;
        for (int k = 0; k < ch->feat_count; k++) {
            const ChunkFeature *f = &ch->feat[k];
            Vector3 at = { f->x, f->y + (f->kind == VF_ICEBERG ? t->look.flood : 0.0f), f->z };
            float yaw = f->yaw;
            if (f->kind == VF_FLOE) {
                float ph = (float)(hash2((int)f->x, (int)f->z, 0xF10Eu) & 1023u) / 1023.0f;
                if (ph >= t->look.floes * 0.8f) continue;
                ph *= 2.0f * PI;
                at.x += 7.0f * sinf(time * 0.021f + ph), at.z += 5.0f * cosf(time * 0.017f + ph * 1.3f);
                at.y += 0.06f * sinf(time * 0.9f + ph);
                yaw += 0.2f * sinf(time * 0.013f + ph);
            }
            voxs_draw_feature((VoxFeature)f->kind, f->variant, at, yaw, f->scale, f->burnt ? TERRAIN_BURNT_TINT : WHITE);
        }
    }
}

void terrain_draw(const Terrain *t) {
    if (g_far.ready && t->has_center) DrawModel(g_far.model, (Vector3){ 0, -0.4f, 0 }, 1.0f, WHITE); // bajo los chunks: sin costuras a la vista
    for (int i = 0; i < CHUNK_SLOTS; i++)
        if (t->slots[i].loaded) DrawModel(t->slots[i].model, (Vector3){ 0 }, 1.0f, WHITE);
    draw_features(t);
}

void terrain_draw_trees(const Terrain *t, Camera3D cam) {
    trees_begin(cam);
    TreeSeason season = flora_tree_season(t->look.greenness, t->look.autumn, t->look.snow_cover);
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded) continue;
        for (int k = 0; k < ch->tree_count; k++) {
            const ChunkTree *tr = &ch->trees[k];
            TreeSeason se = tr->y > t->look.snowline - 4.0f ? TREES_SNOW : season; // al pie del glaciar, nevados todo el año
            if (tr->state != TREES_SUMMER) se = (TreeSeason)tr->state; // la transicion al desierto: secos o muertos todo el año
            trees_draw((TreeKind)tr->kind, se, (Vector3){ tr->x, tr->y, tr->z }, tr->scale, tr->yaw, tr->burnt ? TREE_BURNT_TINT : WHITE);
        }
    }
}

int terrain_shedding_trees(const Terrain *t, float x, float z, float radius, TreeCrown *out, int max) {
    if (flora_tree_season(t->look.greenness, t->look.autumn, t->look.snow_cover) != TREES_AUTUMN) return 0;
    int n = 0;
    float r2 = radius * radius;
    for (int i = 0; i < CHUNK_SLOTS && n < max; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded) continue;
        for (int k = 0; k < ch->tree_count && n < max; k++) {
            const ChunkTree *tr = &ch->trees[k];
            // Solo el arce: el pino y el sauce son perennes (trees.c). Y como se dibuja: ni nevado ni seco.
            if (tr->kind != TREE_MAPLE || tr->state != TREES_SUMMER || tr->y > t->look.snowline - 4.0f) continue;
            float dx = tr->x - x, dz = tr->z - z;
            if (dx * dx + dz * dz > r2) continue;
            float h = trees_height((TreeKind)tr->kind) * tr->scale; // la copa: de la mitad para arriba
            out[n++] = (TreeCrown){ { tr->x, tr->y + h * 0.65f, tr->z }, h * 0.22f, tr->kind };
        }
    }
    return n;
}

void terrain_unload(Terrain *t) {
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        if (t->slots[i].loaded) free_chunk(&t->slots[i]);
    }
    if (g_far.ready) UnloadModel(g_far.model); // (no descarga la rampa: la textura es nuestra, como el atlas)
    g_far.ready = g_far.valid = false;
    t->has_center = false;
}

void terrain_unload_gpu(void) {
    if (g_atlas.id) UnloadTexture(g_atlas);
    if (g_far.ramp.id) UnloadTexture(g_far.ramp);
    if (g_water_tex.id) UnloadTexture(g_water_tex);
    if (g_ice_tex.id) UnloadTexture(g_ice_tex);
    if (g_foam_tex.id) UnloadTexture(g_foam_tex);
    if (g_water_shader_ok) UnloadShader(g_water_shader);
    if (g_ground_shader_ok) UnloadShader(g_ground_shader);
    if (g_mist_tex.id) UnloadTexture(g_mist_tex);
    terrain_forget_gpu();
}

void terrain_forget_gpu(void) {
    g_atlas = (Texture2D){ 0 }, g_water_tex = (Texture2D){ 0 }, g_ice_tex = (Texture2D){ 0 }, g_foam_tex = (Texture2D){ 0 };
    g_water_shader = (Shader){ 0 }, g_water_shader_ok = false;
    g_ground_shader = (Shader){ 0 }, g_ground_shader_ok = false;
    g_mist_tex = (Texture2D){ 0 }, g_mist_tried = false;
    g_atlas_tried = g_water_tex_tried = false;
    g_far.ready = g_far.valid = false;
    g_far.ramp = (Texture2D){ 0 };
}
