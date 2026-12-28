// El terreno por chunks con streaming alrededor del jugador. La forma sale del mundo
// (src/sim/world.h: cinco regiones, rios, lagos, mar, muro y canal): la altura y el agua
// son funciones puras de (x, z) que cualquier sistema consulta sin tocar las mallas.
// Cada chunk lleva su suelo (colores de la region y la estacion), sus arboles y su agua.
#ifndef ESTEPA_TERRAIN_H
#define ESTEPA_TERRAIN_H

#include <stdbool.h>

#include "raylib.h"
#include "sim/hazards.h"
#include "sim/decor.h"
#include "sim/murallas.h"
#include "sim/quemadas.h"
#include "sim/sweep.h"
#include "sim/world.h"

#define CHUNK_SIZE 48.0f   // metros por lado
#define CHUNK_CELLS 24     // celdas por lado (2 m/celda: facetado low-poly)
#define CHUNK_RADIUS 2     // chunks cargados alrededor: (2r+1)^2 = 25
#define CHUNK_SLOTS ((2 * CHUNK_RADIUS + 1) * (2 * CHUNK_RADIUS + 1))
// Los puentes (Terrain.puente): el largo de cada pueblo sobre un rio, los del canal y el de cada pueblo sobre un
// arroyo.
#define TERRAIN_PUENTES_CANAL SETTLEMENTS_MAX
#define TERRAIN_PUENTES_ARROYO (SETTLEMENTS_MAX + PUENTES_CANAL)
#define TERRAIN_PUENTES (TERRAIN_PUENTES_ARROYO + SETTLEMENTS_MAX)
#define TERRAIN_MURALLAS 48 // las capitales, los fuertes y las fortalezas derruidas
#define TERRAIN_QUEMADAS 8  // las tierras quemadas (una por region)

// La crecida maxima de lagos y rios sobre su nivel base (deshielo + lluvias), para la orilla.
#define TERRAIN_LAKE_FLOOD 3.0f
#define TERRAIN_NO_WATER (-1e9f)

// Aspecto estacional del suelo y del agua (sale de Climate; alturas absolutas).
typedef struct {
    float greenness, autumn, snow_cover, wetness;
    float snowline;    // altura absoluta de la nieve permanente (glaciares)
    float glacier;     // cuanto avanzo el frente del glaciar [0, 1] (Climate.glacier)
    // El agua (docs/AGUA.md, fase 2: src/sim/world.h, WaterSeason): cada lago y cada rio, con su hielo.
    float flood;       // crecida de lagos y rios sobre su nivel base (m; el mar no crece)
    float temp, temp_late; // temperatura media de hoy y de dos dias antes (Climate.temp_mean, temp_late)
    float melt;        // el deshielo del glaciar que corre ahora [0, 1]
    float sea_ice;     // el hielo del mar en la costa [0, 1]
    float floes;       // los tempanos en el mar [0, 1]
} TerrainLook;

// Formaciones de cada region, de voxeles (src/world/voxstruct.h), sembradas por chunk.
#define CHUNK_FEATS 28
typedef struct {
    float x, y, z, yaw, scale;
    unsigned char kind, variant;
    unsigned char burnt; // en una tierra quemada (src/sim/quemadas.h): tiznada (TERRAIN_BURNT_TINT)
} ChunkFeature;
#define TERRAIN_BURNT_TINT ((Color){ 86, 74, 66, 255 }) // el tinte de lo tiznado de las tierras quemadas

// Los arboles de cada chunk (los modelos de voxeles del pino, el sauce y el arce: src/world/trees.h), por casillas de 4 m.
#define CHUNK_TREES 144
typedef struct {
    float x, y, z, scale, yaw; // la base, la escala del modelo (1: el alto del inventario) y el giro
    unsigned char kind;        // TreeKind (src/sim/flora.h)
    unsigned char state;       // TREES_SUMMER (de la estacion), TREES_DRY o TREES_DEAD: la transicion al desierto (flora_tree_state)
    unsigned char burnt;       // en una tierra quemada (src/sim/quemadas.h): muerto y carbonizado (TREE_BURNT_TINT)
} ChunkTree;
#define TREE_BURNT_TINT ((Color){ 58, 50, 46, 255 }) // el tinte de los arboles carbonizados

// El decorado de cada chunk: los modelos de OpenGameArt, sembrados con sus normas (src/sim/decor.h). Cada cosa
// la guarda el chunk donde cae su centro (o la punta de tierra de un muelle).
#define CHUNK_DECOR 64
typedef struct {
    float x, y, z, yaw, scale; // la base, el giro y la escala
    float stretch;             // lo que se estira a lo largo (su X) sobre la escala: el puente, de orilla a orilla
    unsigned char kind;        // DecorKind (src/sim/decor.h)
    unsigned char biome;       // la region de mas peso: la variante de las rocas (props_draw_item_biome)
    unsigned char burnt;       // en una tierra quemada (src/sim/quemadas.h): tiznado (TERRAIN_BURNT_TINT)
} ChunkDecor;

// Las rocas de cada chunk que se alzan (de 60 cm o mas, de prop_slot): para las colisiones (terrain_obstacles).
#define CHUNK_ROCKS 96
typedef struct {
    float x, y, z, r, top; // el centro (y: su base), el radio que choca y el alto de la punta
} ChunkRock;

#define TERRAIN_WATER_MESHES 3 // el agua, el hielo y la espuma de cada chunk
typedef struct {
    bool loaded;
    int cx, cz;
    ChunkFeature feat[CHUNK_FEATS];
    int feat_count;
    ChunkTree trees[CHUNK_TREES];
    int tree_count;
    ChunkDecor decor[CHUNK_DECOR];
    int decor_count;
    ChunkRock rocks[CHUNK_ROCKS];
    int rock_count;
    Model model;
    float *tri;             // por triangulo: lo que hace falta para recolorear con la estacion
    // El color del suelo va por vertice (paint_chunk): el de cada vertice de la rejilla es el medio de los
    // triangulos que lo tocan, tambien los del trozo de al lado (asi no hay cuadros de color de celda en celda ni
    // costuras entre trozos). gv: el vertice de la rejilla de cada vertice de la malla (-1: una pared, una roca o una
    // mata, con su propio color); grid_at: los datos de cada triangulo de la rejilla, con una vuelta de celdas
    // alrededor del trozo.
    short *gv;
    float *grid_at;
    float *tone; // por vertice de la rejilla: la mancha grande del color (ground_macro), de una vez al armar el trozo
    Model water[TERRAIN_WATER_MESHES];
    bool has_water[TERRAIN_WATER_MESHES];
    // Las aguas que llegan a cada vertice (no cambian con la estacion; NULL si el chunk no tiene agua) y el
    // suelo: con eso, las mallas del agua se rehacen al cambiar la estacion sin volver a preguntarle al mundo.
    WaterBodies *wbody;
    float *wground;
    unsigned char *wcell; // por celda: deshielo turquesa del altiplano, rapidos con espuma
    unsigned char *wfoam; // por vertice: la espuma de las rocas y los rapidos [0, 255] (el shader del agua)
    bool water_dirty;     // la estacion cambio: rehacer sus mallas del agua
} Chunk;

typedef struct {
    unsigned seed;
    Chunk slots[CHUNK_SLOTS];
    int center_cx, center_cz;
    bool has_center;
    TerrainLook look;
    WaterSeason meshed; // la estacion de las mallas del agua (cambia de a saltos: la consulta, en cada cuadro)
    float plain;        // altura del llano del campamento
    const World *world; // la forma del mundo (de la semilla)
    // Los puentes (src/sim/decor.h), que se buscan una vez: el de cada pueblo sobre un rio o un trenzado cercano, si
    // tiene (decor_bridge_long); desde TERRAIN_PUENTES_CANAL, los del canal del bosque (decor_bridge_canal); y desde
    // TERRAIN_PUENTES_ARROYO, el de cada pueblo sobre un arroyo (decor_bridge_creek: el completo, o rampas y tramos en
    // una quebrada). Dos pueblos con el mismo cruce, uno solo.
    PuenteLargo puente[TERRAIN_PUENTES];
    bool has_puente[TERRAIN_PUENTES];
    // Las murallas de piezas (src/sim/murallas.h), que se arman una vez: la de cada capital, la de cada fuerte y la de
    // cada fortaleza derruida. muralla_de: la de cada asentamiento, o -1.
    Muralla muralla[TERRAIN_MURALLAS];
    int murallas;
    int8_t muralla_de[SETTLEMENTS_MAX];
    // Las tierras quemadas (src/sim/quemadas.h), que se arman una vez: lo que choca de sus ruinas y de sus arboles muertos.
    QuemadaChoques quemada[TERRAIN_QUEMADAS];
    int quemadas;
} Terrain;

float terrain_height(const Terrain *t, float x, float z);
// Altura del llano del campamento (referencia del clima y de los lagos).
float terrain_plain_height(const Terrain *t);
// Cambia el aspecto estacional; recolorea los chunks si cambio lo suficiente.
void terrain_set_look(Terrain *t, const TerrainLook *look);
// El agua de la estacion (src/sim/world.h): la de los lagos, los rios, el canal y el mar, segun el aspecto.
WaterSeason terrain_season(const Terrain *t);
// Superficie del agua (o del hielo) en (x, z) en esta estacion (un cauce seco no tiene), o TERRAIN_NO_WATER.
float terrain_water(const Terrain *t, float x, float z);
// El agua con los cauces llenos (aunque hoy esten secos o helados): para no construir ni sembrar en un cauce.
float terrain_water_full(const Terrain *t, float x, float z);
// Hielo del agua en (x, z) [0, 1]: el de su lago, su rio, el canal o el mar (en la costa).
float terrain_ice(const Terrain *t, float x, float z);
// ¿Agua (sin hielo que aguante) a mas de depth de profundidad en (x, z)?
bool terrain_deep_water(const Terrain *t, float x, float z, float depth);
// La corriente del agua en (x, z) en la estacion de ahora (m/s): la misma que mueve la textura del shader y que
// arrastra a quien vadea o nada (src/sim/corriente.h). false (0, 0) en seco, en un cauce seco, sobre el hielo que
// aguanta o sin agua.
bool terrain_current(const Terrain *t, float x, float z, float *vx, float *vz);
// Arrastra por la corriente a quien esta en el agua (vadeando o nadando) en dt segundos: no en seco, ni sobre el
// hielo que aguanta, ni sobre un tablero (y: sus pies, para saber si va por el). Vadeando, las piernas la frenan a
// la mitad.
void terrain_water_push(const Terrain *t, float *x, float *z, float y, float dt);
Region terrain_region(const Terrain *t, float x, float z);
// Un paso de (x0, z0) a (*x, *z) que no entre en agua honda (mas de 0,6 m, o hielo que no
// aguanta): si entra, prueba a rodearla girando a uno y otro lado; si no puede, se queda.
// Quien ya esta en el agua puede salir. Para lo que no nada: los carros de guerra.
void terrain_dry_step(const Terrain *t, float x0, float z0, float *x, float *z);
// El paso de la gente (la tribu, los enemigos) y sus monturas (docs/AGUA.md, fase 3): vadea hasta WADE_PERSON
// (src/sim/hazards.h); mas hondo, cruza nadando un agua angosta (un rio: hay donde hacer pie a menos de
// TERRAIN_NARROW_WATER m en esa direccion) y rodea una ancha (un lago, el mar) como terrain_dry_step. El agua frena
// el paso: vadeando y nadando avanza menos. El hielo que aguanta se camina.
// Quien va sobre un tablero (y: sus pies en (x0, z0); terrain_deck) camina en seco, a todo paso (terrain_deck_step).
#define TERRAIN_NARROW_WATER 40.0f
void terrain_wade_step(const Terrain *t, float x0, float z0, float y, float *x, float *z);
// Sobre un tablero (un puente, un muelle) no se baja por un costado: el paso de (x0, z0) a (x, z) gira a uno y otro lado
// para seguir sobre el (o sobre un suelo a la altura de los pies: al pie de la rampa), o se queda. false si en (x0, z0)
// no iba sobre un tablero.
bool terrain_deck_step(const Terrain *t, float x0, float z0, float y, float *x, float *z);
// Donde van los pies de alguien en (x, z): el suelo; sobre el hielo que aguanta, encima; nadando, con la cabeza
// afuera (1,25 m bajo la superficie); o, si venia a su altura (y: sus pies hasta ahora; -1e9 si aparece ahi), el
// tablero de un puente o un muelle (terrain_deck).
float terrain_body_y(const Terrain *t, float x, float z, float y);
// Como esta alguien en (x, z): en seco, vadeando, nadando o sobre el hielo (src/sim/hazards.h).
WaterStep terrain_water_step(const Terrain *t, float x, float z);
// Lo mismo para quien tiene los pies a la altura y: sobre un tablero (terrain_deck), en seco.
WaterStep terrain_water_step_at(const Terrain *t, float x, float z, float y);
// El tablero que pisa en (x, z) quien tiene los pies en y (a lo sumo 60 cm por debajo, como terrain_ground): el de un
// puente, un muelle, la tarima o un puente largo; el mas alto. -1e9 si no hay (o queda alto: pasa por debajo).
float terrain_deck(const Terrain *t, float x, float z, float y);
// Agua (o hielo) en el area cargada. Despues de lo opaco. Con el shader del agua (docs/AGUA.md, fase 4; GLSL 330,
// o ES 100 en Android): el vaiven de los lagos, la corriente de los rios por su cauce, el oleaje del mar con las
// olas que entran y se retiran en la playa, y la espuma de las orillas, las rocas, los rapidos y de quien esta en
// el agua. Si el shader no compila, el agua de antes (las ondas que respiran y la malla de espuma).
void terrain_draw_water(const Terrain *t, float time);
// Quien esta en el agua este cuadro (x, z del mundo; z: radio de su espuma en m; w: cuanta [0, 1]): hasta
// TERRAIN_RIPPLES, los mas cercanos primero (src/game/water_game.c).
#define TERRAIN_RIPPLES 8
void terrain_set_ripples(const Vector4 *bodies, int count);
// ¿Hay una formacion de roca o hielo (cantos, basalto, farallones, tempanos, mesas...) a menos de margin m de (x, z)?
// Solo en los chunks cargados (no tienen colision: para no dejar a nadie adentro de una).
// Cuantas cosas del decorado hay en los trozos cargados, y cuantas de cada clase (DecorClass, src/sim/decor.h).
int terrain_decor_count(const Terrain *t, int per_class[DECOR_CLASSES]);
// El censo del decorado natural en todo el mundo: cuantos de cada DecorKind y, por clase, cuantas intenciones caen
// por zona, ceden, no tienen suelo, pisan un arbol, o van (--censo-decorado).
void terrain_decor_census(const Terrain *t, int per_kind[DECOR_KINDS], int why[DECOR_CLASSES][5]);
// El primer puente (pier: muelle) del decorado, de pueblo en pueblo: su lugar y su direccion (--ir puente, muelle).
bool terrain_find_water_decor(const Terrain *t, bool pier, float *x, float *z, float *dx, float *dz);
// La frontera invisible (world_clamp, src/sim/world.h), con el paso de los puentes del canal del bosque: sobre su
// tablero y en la placita del otro lado no frena; afuera, lleva al punto permitido mas cercano (el de la frontera o el
// del paso). true si movio (x, z).
bool terrain_clamp(const Terrain *t, float *x, float *z);
// Por donde pasa por un puente (largo, del canal o de un arroyo) quien va de from a to (la gente: src/game/nav_game.c):
// si va a cruzar su agua de una orilla a la otra (a menos de 60 m de costado), o si to esta sobre el tablero y from
// no, antes un punto 3 m afuera del pie de la rampa de su lado, por el eje, y desde ahi derecho arriba; si va por el
// tablero a una meta de afuera, al pie de la rampa del lado de la meta. true y ese punto en *out; false: derecho a to.
bool terrain_bridge_waypoint(const Terrain *t, Vector3 from, Vector3 to, Vector3 *out);
// El primer puente largo sobre un rio o un trenzado (canal: el primero del canal del bosque): el medio de su cruce, su
// direccion (de orilla a orilla) y su tablero (--ir puente-largo, --ir puente-canal). NULL si no hay.
const PuenteLargo *terrain_find_long_bridge(const Terrain *t, bool canal);
bool terrain_near_feature(const Terrain *t, float x, float z, float margin);
// Un refugio natural cerca de (x, z) para el tiempo duro (FaunaCtx.shelter): la boca de una cueva, una roca o formacion
// de roca, o la copa de un arbol. En *sx, *sz, el punto al resguardo (junto a la boca, a la roca o al tronco) del lado
// de (x, z). El mas cercano a (x, z) a menos de range m; false si no hay.
bool terrain_shelter_near(const Terrain *t, float x, float z, float range, float *sx, float *sz);
// Las colisiones, sin fisica: los obstaculos del suelo a menos de range de (x, z), como formas en la planta para
// barrer y deslizar (src/sim/sweep.h; docs/PLAN_MOTOR_PRESTADO.md, paso 4). Para un cuerpo con los pies a y:
// - el tronco de los arboles (circulos);
// - las rocas que se alzan: de cada una, lo que pasa de reach sobre los pies (lo que sube de un paso caminando o,
//   saltando, el borde que alcanza a agarrar). Lo mas bajo se trepa (terrain_ground lo sube encima);
// - el decorado que choca (decor_collider, src/sim/decor.h): circulos, dos postes o una capsula a lo largo. Lo que no
//   pasa de las rodillas (45 cm sobre los pies) se pisa.
// Las obras de voxeles (edificios, ruinas, formaciones) frenan aparte: voxs_solid_at (src/main.c). Devuelve cuantas
// formas puso en out (a lo sumo max).
int terrain_obstacles(const Terrain *t, float x, float z, float y, float range, float reach, SweepShape *out, int max);
// El suelo que se pisa en (x, z): el terreno o, si alli hay un tablero (el puente, un muelle, la tarima) y quien
// camina venia a su altura (y_hint, sus pies: a lo sumo 60 cm por debajo), el tablero.
// Tambien las rocas (las de prop_slot y las del decorado que se trepan): una cupula sobre su planta, para quien llega a
// menos de reach de su superficie.
float terrain_ground(const Terrain *t, float x, float z, float y_hint, float reach);
// Que pisa quien tiene los pies a la altura y en (x, z): 1 un tablero (el puente, los muelles, la tarima), 2 una roca
// (de las que se trepan), 0 el suelo. Para el sonido de los pasos (src/game/audio_game.c).
int terrain_ground_kind(const Terrain *t, float x, float z, float y);
// Lo que cubre en el mundo a menos de reach m del borde: el tronco de un arbol, una roca de un metro o mas,
// una mata alta o una formacion de voxeles (los mismos que se dibujan). true con el mas cercano: su centro
// (en el suelo) y su radio. La cobertura del jugador (C, A4) lo usa.
bool terrain_cover_near(const Terrain *t, float x, float z, float reach, Vector3 *center, float *radius);
// ¿Se dibuja el agua con su shader? (falso antes del primer chunk con agua, o si no compilo)
bool terrain_water_shader(void);
// Sin el shader del agua (--sin-shader: prueba del respaldo). Antes del primer chunk.
void terrain_water_shader_off(void);
// ¿Se dibuja el suelo con su shader (docs/PLAN_MOTOR_PRESTADO.md, paso 1)? Falso si no compilo o con --sin-shader.
bool terrain_ground_shader(void);
// Sin el shader del suelo (--sin-shader): el atlas tal cual, como antes. Antes de terrain_init.
void terrain_ground_shader_off(void);
// Las cascadas del area cargada (docs/AGUA.md, pagina 4 y fase 4): la cortina de agua, que baja, y la espuma y
// la bruma al pie (helada si su rio esta helado: sin espuma ni bruma; ninguna si esta seco). Despues del agua.
void terrain_draw_falls(const Terrain *t, float time);

void terrain_init(Terrain *t, unsigned seed);
// Carga los chunks cercanos a `pos` y descarga los que quedaron lejos.
void terrain_update(Terrain *t, Vector3 pos);
// Dibuja los chunks y, debajo, el horizonte lejano (malla gruesa hasta ~2,4 km).
void terrain_draw(const Terrain *t);
// Los arboles de los chunks cargados, en su estacion (despues de terrain_draw, dentro de BeginMode3D): los de cerca con
// todo su detalle y solo los que caen delante de la camara (src/world/trees.h).
void terrain_draw_trees(const Terrain *t, Camera3D cam);
// La copa de un arbol que suelta hojas: su centro, su radio y su clase (TreeKind).
typedef struct {
    Vector3 at;
    float radius;
    int kind;
} TreeCrown;
// Los arboles a menos de radius de (x, z) que sueltan hojas ahora: los arces de otoño (el pino y el sauce son perennes),
// como se dibujan (ni los nevados al pie del glaciar ni los secos o muertos del borde del desierto). Hasta max, en out;
// devuelve cuantos.
int terrain_shedding_trees(const Terrain *t, float x, float z, float radius, TreeCrown *out, int max);
// Color de la bruma del horizonte (el del cielo); recolorea si cambio.
void terrain_set_haze(Terrain *t, Color haze);
void terrain_unload(Terrain *t);
// Las texturas compartidas (atlas del suelo y agua): al cerrar, se liberan y se vuelven a pedir
// en el proximo terrain_init. terrain_forget_gpu solo las olvida, sin llamar a OpenGL: en
// Android, android_main puede volver a correr en el mismo proceso con un contexto nuevo, y las
// variables estaticas guardarian ids que ya no existen (el suelo se veia negro).
void terrain_unload_gpu(void);
void terrain_forget_gpu(void);

#endif
