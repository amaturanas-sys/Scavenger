// Las cuevas (C puro, sin raylib ni memoria dinamica; docs/PLAN_TACTICO_Y_CUEVAS.md, B1 a B3): una por
// guarida del mundo, determinista por la semilla y su indice.
//
// La planta, como en la hoja: la Cisterna Magna abajo, en el centro; de 3 a 9 recamaras en anillo a su
// alrededor, mas altas, unidas una tras otra por pasillos; la bajada desde la boca hasta la Cisterna, la
// mas empinada y sin vuelta; los dos extremos del anillo (a e i) salen a la boca, y la Cisterna sube al
// anillo por el fondo. Bajar a la Cisterna obliga a salir recorriendo el anillo.
//
// Lo de adentro va en objetos, con su sala y su lugar: lo comun (estalactitas, estalagmitas, telarañas,
// insectos, vetas, sangre, huesos, charcos), lo de las fieras (nidos, huevos, presas, armas abandonadas,
// botin en la Cisterna) y lo de los habitados (antorchas, columnas, cofres, anforas, depositos de armas,
// celdas con prisioneros, pinturas, fogatas). Los que se toman dan un objeto del inventario
// (cave_object_loot); los prisioneros, al rescatarlos, se unen o traicionan (cave_prisoner_joins).
//
// Coordenadas de la cueva: la boca en (0, 0), con el suelo de la boca en y = 0 y +z hacia adentro. Tras la boca, el
// vestibulo (una camara chica, llana): de su borde salen los tres pasillos de la boca, cada uno por su lado. El
// interior es un espacio aparte (el terreno no se ahueca): se carga al explorar (src/game/cave_scene.c lo arma y lo
// dibuja; src/game/cave_game.c lo recorre).
//
// Las medidas (v0.14.0, docs/PLAN_CUEVAS_GRANDES.md): las recamaras de 6,5 a 9,5 m de radio y la Cisterna de 13 a 17;
// sobre todo su suelo, el techo a mas de tres personas (la pared recta hasta CAVE_WALL_HEIGHT y despues la boveda); los
// pasillos, de CAVE_CORRIDOR_MIN o mas y con vueltas (salvo la bajada, recta y empinada). La planta usa los mismos
// numeros al azar, en el mismo orden, que la de la v0.13: cada objeto sigue siendo el mismo (GameActions.cave_done).
//
// Los pasillos (salvo la bajada) los cava un caminante al azar con la direccion sesgada al destino (el borracho de
// siempre, con celda o esfera que se lleva por delante): cada paso tuerce un poco, y el sesgo le asegura la salida. El
// azar del caminante va aparte del de la planta. La cueva es mas honda (CAVE_DEPTH_MIN), las salas mas altas y los
// pasillos mas altos y mas enrevesados que en la v0.13.
#ifndef ESTEPA_CAVES_H
#define ESTEPA_CAVES_H

#include <stdbool.h>
#include <stdint.h>

#define CAVE_ROOMS_MAX 10      // la Cisterna y hasta 9 recamaras
#define CAVE_CORRIDORS_MAX 16
#define CAVE_OBJECTS_MAX 64    // los que se toman, primero; los adornos, hasta llenar
#define CAVE_CORRIDOR_HALF 1.2f // m: medio ancho de un pasillo
#define CAVE_PERSON_HEIGHT 1.8f // m: una persona (la medida de los techos: en las salas, al menos tres)
#define CAVE_ROOM_HEIGHT 12.0f  // m: del suelo a la clave de la boveda de una recamara (la Cisterna, el doble)
#define CAVE_WALL_HEIGHT 8.0f   // m: la pared recta de una recamara, hasta donde empieza la boveda (la Cisterna, el doble)
#define CAVE_CORRIDOR_HEIGHT 3.8f // m: del suelo al techo de un pasillo (mas alto que los 2,8 de la v0.14)
#define CAVE_CORRIDOR_MIN 10.0f // m: lo menos que mide un pasillo de borde a borde de sus salas
#define CAVE_PATH_PTS 25        // los puntos del eje de un pasillo (24 tramos), del comienzo (from) al final (to)
#define CAVE_PROFILE_PTS 8      // los puntos del perfil de una sala (cave_room_profile)
#define CAVE_IN_CORRIDOR 100    // cave_floor: where >= esto es un pasillo (where - CAVE_IN_CORRIDOR)
#define CAVE_MOUTH -1           // CaveCorridor: el extremo en la boca (el vestibulo)
#define CAVE_VESTIBULE -2       // cave_floor: where del vestibulo
#define CAVE_VEST_Z 2.6f        // m: el centro del vestibulo, tras la boca
#define CAVE_VEST_R 3.0f        // m: su radio (de su borde salen la bajada y las dos salidas, sin pisarse)
#define CAVE_VEST_HEIGHT 4.4f   // m: su techo
#define CAVE_DEPTH_MIN 26.0f     // m: lo menos que baja la Cisterna desde la boca (26 a 36; antes, 18 a 26)
#define CAVE_DEPTH_SPAN 10.0f    // m: lo que varia la hondura de una cueva a otra
#define CAVE_DECOR_MAX 256      // el decorado de una cueva (cave_decor)

typedef enum { CAVE_ANIMAL, CAVE_ABANDONED, CAVE_BANDITS, CAVE_TRIBE, CAVE_EMPIRE, CAVE_KINDS } CaveKind;

typedef struct {
    float x, z;    // centro, en la cueva
    float floor_y; // el suelo (la boca en 0; todo lo de adentro, mas abajo)
    float radius;
} CaveRoom;

typedef struct {
    int from, to;  // salas (CAVE_MOUTH: la boca)
    float slope;   // desnivel por metro, a lo largo de su eje
    bool one_way;  // la bajada: solo se recorre hacia la Cisterna
    float length;  // m: el largo del eje, con sus vueltas
    float px[CAVE_PATH_PTS], pz[CAVE_PATH_PTS]; // el eje, del borde de from al de to (el suelo baja parejo a lo largo)
} CaveCorridor;

typedef enum {
    // Lo comun a todas.
    COBJ_STALACTITE, COBJ_STALAGMITE, COBJ_WEB, COBJ_INSECTS, COBJ_VEIN, COBJ_BLOOD, COBJ_BONES, COBJ_PUDDLE,
    // Las de fieras (y las abandonadas).
    COBJ_NEST, COBJ_EGGS, COBJ_PREY, COBJ_WEAPON, COBJ_LOOT,
    // Las habitadas (y, en ruinas, las abandonadas).
    COBJ_TORCH, COBJ_COLUMN, COBJ_CHEST, COBJ_AMPHORA, COBJ_ARMS, COBJ_CELL, COBJ_PAINTING, COBJ_FIRE,
    COBJ_KINDS
} CaveObjectKind;

typedef enum { PRISONER_SHEPHERD, PRISONER_HUNTER, PRISONER_SMITH, PRISONER_OUTLAW, PRISONER_KINDS } PrisonerKind;

// El decorado: la roca misma y lo de quien vive (o vivio) alli, segun el tipo de la cueva (el plan de cada tipo, en
// src/sim/caves.c y docs/PLAN_CUEVAS_GRANDES.md). No se toma ni se guarda: sale de la cueva cada vez que se carga
// (cave_decor). Los tipos crecen al final.
typedef enum {
    CDEC_ROCK,        // un canto caido
    CDEC_STALACTITES, // un racimo de estalactitas colgado de la boveda (x, z: debajo, en el suelo)
    CDEC_STALAGMITES, // un racimo de estalagmitas sobre su colada
    CDEC_PILLAR,      // una columna natural, del suelo a la boveda (size: el ancho)
    CDEC_POOL,        // una poza de agua quieta (size: el ancho; en la Cisterna de las de fieras, el lago)
    CDEC_BONES,       // huesos y craneos sueltos (la guarida)
    CDEC_MOSS,        // musgo (en las de fieras, hongos que brillan)
    CDEC_RUBBLE,      // un derrumbe: bloques y piedras caidos (size: el ancho)
    CDEC_SHAFT,       // la luz de un agujero de la boveda (de dia, clara; de noche, la luna)
    CDEC_CRATES,      // cajas y toneles apilados
    CDEC_SACKS,       // sacos de grano
    CDEC_BEDROLL,     // un jergon de paja o de fieltro (size: el largo)
    CDEC_RUG,         // una alfombra de fieltro o una piel en el suelo (size: el largo)
    CDEC_RACK,        // un bastidor con pieles al aire
    CDEC_LAMP,        // una lampara de barro encendida sobre una piedra
    CDEC_POTS,        // vasijas de barro (size: el ancho del grupo)
    CDEC_BRAZIER,     // un brasero de bronce encendido, en su tripode
    CDEC_STELE,       // una estela del imperio sobre su tortuga
    CDEC_PILASTER,    // una pilastra en una esquina de la pared labrada (x, z: a su pie, del lado de la sala; yaw: el angulo)
    // De las referencias de Perchance (docs/PLAN_CUEVAS_GRANDES.md, sección 1b):
    CDEC_RUIN_COLUMN, // una columna labrada en pie, rota y con musgo, con un tambor caido al lado (size: el alto)
    CDEC_TIMBER,      // un marco de madera contra la pared: dos postes y el dintel (size: el alto; yaw: el angulo)
    CDEC_WALL_TORCH,  // una antorcha encendida en su soporte, en la pared (yaw: el angulo)
    CDEC_TAPESTRY,    // un tapiz de fieltro colgado de la pared (size: el alto; yaw: el angulo)
    CDEC_POST,        // un poste tallado con franjas pintadas, del suelo a la boveda (size: el ancho)
    // Las tareas de docs/PLAN_CUEVAS_GRANDES.md (sección 4):
    CDEC_SPRING,      // C5: una fuente, la pila de roca junto a la pared y el hilo de agua que cae de una grieta (size: el
                      // ancho de la pila; yaw: el angulo de la pared). Tapa el paso solo la pila
    CDEC_DOOR,        // C12: la puerta de tablas del calabozo, en una abertura de su sala: el marco y sus hojas abiertas
                      // contra la pared, a los lados (size: el alto de una hoja; yaw: el medio de la abertura; variant: las
                      // hojas, cave_door_leaf). No tapa el paso
    CDEC_ARCH,        // C13: el arco labrado donde una escalera del imperio (cave_corridor_steps) entra a una sala (size: la
                      // altura de su clave; yaw: el medio de la abertura). No tapa el paso
    CDEC_BATS,        // D2: una colonia de murcielagos colgada de la boveda de la Cisterna (x, z: debajo, en el suelo;
                      // size: el ancho de la colonia), lejos de la luz del agujero
    CDEC_SKELETON,    // un esqueleto tendido (los restos, src/sim/naufragios.h): en las abandonadas, en el suelo de sus salas
                      // (el primero, junto a lo que cayo del agujero de la boveda); en las de fieras, a veces, el de un
                      // cazador (x, z: el medio del cuerpo; variant: la postura, de 0 a 3, las primeras de restos_postura;
                      // yaw: hacia donde queda la cabeza vista desde los pies; size: el largo). No tapa el paso. El preso que
                      // murio en su celda no va aqui: es de la celda (cave_cell_remains)
    CDEC_SKELETON_SEATED, // un esqueleto sentado contra la pared de una sala, recostado y con las piernas estiradas hacia el
                          // centro (restos_sentada: RESTOS_SENTADO), en la mitad de las abandonadas (x, z: el medio del cuerpo,
                          // en el suelo; yaw: hacia donde mira, al centro de la sala; size: de la espalda a los talones, y la
                          // espalda, a size / 2 detras de x, z, a CAVE_REMAINS_DEPTH de la roca). No tapa el paso
    CDEC_KINDS
} CaveDecorKind;

typedef struct {
    uint8_t kind;    // CaveDecorKind
    uint8_t room;    // la sala
    uint8_t variant; // 0..3: el modelo de voxeles (src/world/voxcave.h)
    bool blocks;     // no se camina a traves (radius)
    float x, z, y;   // el pie, en el suelo de la sala
    float size;      // m: el alto (o el ancho) del modelo
    float yaw;
    float radius;    // m: lo que ocupa en el suelo
} CaveDecor;

typedef struct {
    uint8_t kind;     // CaveObjectKind
    uint8_t room;     // la sala
    uint8_t prisoner; // COBJ_CELL: 0 vacia, 1 + PrisonerKind
    bool lit;         // COBJ_TORCH y COBJ_FIRE: encendida (en las abandonadas, no)
    float x, z, y;    // en la cueva; y: el suelo (la estalactita, el techo)
    float size;
} CaveObject;

typedef struct {
    float x, z;        // la boca en el mundo
    float yaw;         // hacia adentro (el mundo: (sin yaw, cos yaw))
    int region;
    CaveKind kind;
    int animal_species; // la de la guarida (las de fieras y las abandonadas)
    int room_count;     // la Cisterna (0) y el anillo (1..room_count-1, de a a i)
    CaveRoom rooms[CAVE_ROOMS_MAX];
    int corridor_count; // el 0 es la bajada
    CaveCorridor corridors[CAVE_CORRIDORS_MAX];
    int object_count;
    CaveObject objects[CAVE_OBJECTS_MAX];
} Cave;

void cave_generate(Cave *c, uint32_t world_seed, int index, float x, float z, int region, int species);

// Las reglas de la planta (las pruebas): salas que no se pisan, todo alcanzable desde la boca, siempre
// una salida, la bajada sin vuelta y la mas empinada.
bool cave_layout_valid(const Cave *c);
// De una sala a otra por los pasillos (CAVE_MOUTH: la boca), respetando la bajada.
bool cave_room_reachable(const Cave *c, int from, int to);
// Los extremos del pasillo k, en el borde de sus salas (la boca: su punto), con la altura del suelo.
void cave_corridor_ends(const Cave *c, int k, float *ax, float *az, float *ay, float *bx, float *bz, float *by);
// Un punto del eje del pasillo k a t (0..1) de su largo, con la altura del suelo y la direccion (dx, dz, unitaria).
void cave_corridor_at(const Cave *c, int k, float t, float *x, float *z, float *y, float *dx, float *dz);
// Lo que dista (x, z) del eje del pasillo k (en el plano).
float cave_corridor_distance(const Cave *c, int k, float x, float z);

// El suelo en (x, z): true dentro de una sala, el vestibulo o un pasillo, con su altura. where: la sala (0..),
// CAVE_VESTIBULE o CAVE_IN_CORRIDOR + el pasillo (donde se cruzan, el que no es la bajada).
bool cave_floor(const Cave *c, float x, float z, float *y, int *where);
// Un paso de (x, z) a (nx, nz): false si da contra la roca o si sube por la bajada.
bool cave_step_ok(const Cave *c, float x, float z, float nx, float nz);
// Donde se aparece al entrar (al pie de la boca, mirando adentro) y si (x, z) ya salio por la boca.
void cave_entry(const Cave *c, float *x, float *z, float *yaw);
bool cave_at_exit(const Cave *c, float x, float z);
// De la cueva al mundo y del mundo a la cueva (solo para la boca: el interior no esta en el mapa).
void cave_to_world(const Cave *c, float lx, float lz, float *wx, float *wz);
void cave_from_world(const Cave *c, float wx, float wz, float *lx, float *lz);
// El techo sobre un punto del suelo (where y floor_y, de cave_floor): la clave de la boveda (en un pasillo, su techo).
float cave_ceiling(const Cave *c, int where, float floor_y);
// La pared de una sala (room; CAVE_VESTIBULE: el vestibulo) en el angulo a (atan2 de x y z desde su centro): siempre mas
// alla de donde se camina. Segun el tipo: en las de fieras, la roca del karst, con entrantes; en la de una tribu, lisa y
// redondeada; en las del imperio, labrada (un poligono de lados rectos, cave_room_sides).
float cave_wall_radius(const Cave *c, int room, float a);
// Los lados de una sala labrada (las del imperio: el vestibulo 6, la Cisterna 12, las recamaras 8); 0 si es natural. Las
// esquinas caen en los angulos (k + 1/2) * 2 pi / lados, y el medio de cada lado en k * 2 pi / lados.
int cave_room_sides(const Cave *c, int room);
// Si el decorado de esa clase cuelga de la boveda (el racimo de estalactitas, la luz del agujero).
bool cave_decor_on_ceiling(int kind);
// Si va contra la pared (pilastras, marcos, antorchas, tapices, la puerta del calabozo, los arcos de las escaleras): x, z
// a su pie, del lado de la sala; yaw, el angulo de la pared desde el centro de la sala. No tapa el paso.
bool cave_decor_on_wall(int kind);
// Si en el angulo a de la pared de una sala (o del vestibulo) hay una puerta: un pasillo del otro lado.
bool cave_door_at(const Cave *c, int room, float a);
// Los escalones tallados de un pasillo (C13): en las cuevas del imperio, los de subida (no la bajada) con mas de 0,3 de
// pendiente. Devuelve cuantos (0: es una rampa) y, en riser, lo que sube cada uno de from hacia to (negativo si baja).
int cave_corridor_steps(const Cave *c, int k, float *riser);
// La altura del escalon sobre el que cae un punto del eje (along: los m desde from). Solo se ve: se camina por la rampa
// (cave_floor) y el escalon queda a menos de medio escalon de ella. Sin escalones, la rampa misma.
float cave_step_height(const Cave *c, int k, float along);
// La abertura de la puerta que hay en el angulo a de una sala: de lo a hi (lo <= a <= hi), donde se camina hacia el
// pasillo. Si en a no hay puerta, lo = hi = a.
void cave_door_edges(const Cave *c, int room, float a, float *lo, float *hi);
// Una hoja de la puerta del calabozo (CDEC_DOOR; side 0, la del lado de los angulos menores; 1, la de los mayores): el
// angulo de su bisagra, junto al marco, y el de su punta, contra la pared. false si de ese lado no hay hoja.
bool cave_door_leaf(const Cave *c, const CaveDecor *d, int side, float *hinge, float *tip);
// El perfil de una sala, de abajo arriba (j de 0 a CAVE_PROFILE_PTS - 1): la fraccion del radio de su pared y la altura
// sobre su suelo. La pared recta hasta el techo de los pasillos (las puertas) y hasta CAVE_WALL_HEIGHT; despues, la
// boveda hasta la clave (cave_ceiling). En las labradas, la boveda nace tras una cornisa (la imposta) y es una cupula.
// Lo que se dibuja y lo que se choca salen de aqui.
void cave_room_profile(const Cave *c, int room, int j, float *frac, float *height);
// La roca de verdad sobre (x, z) (where y floor_y, de cave_floor): en una sala, la boveda tal como es (mas baja junto
// a la pared que en el centro); en un pasillo, su techo. La camara no pasa de aqui.
float cave_rock_above(const Cave *c, float x, float z, int where, float floor_y);
// Donde va un objeto: lo de la pared (antorchas, vetas, telarañas, pinturas, depositos, celdas), sobre la roca; las
// estalactitas, colgadas de la boveda (y: de donde cuelgan); yaw: mirando al centro de su sala.
void cave_object_at(const Cave *c, int obj, float *x, float *y, float *z, float *yaw);
bool cave_object_on_wall(int kind);

// El decorado de la cueva (determinista, desde su lugar en el mundo), segun el plan de su tipo: out tiene lugar para
// max. Cada cosa en el suelo de su sala (lo que cuelga, sobre su lugar del suelo), lejos de las puertas y de los
// objetos; lo que tapa el paso, solo junto a la pared (del centro de cada sala se llega a todas sus puertas). Devuelve
// cuantas.
int cave_decor(const Cave *c, CaveDecor *out, int max);
// Si (x, z) da contra algo del decorado que tapa el paso.
bool cave_decor_blocked(const CaveDecor *d, int n, float x, float z);
// El preso que murio en su celda: en una celda vacia (COBJ_CELL sin prisoner), a veces sus restos (en las abandonadas, mas
// seguido), sentados contra la pared con las rodillas recogidas, dentro de los barrotes (la postura encogida de los restos:
// restos_sentada, src/sim/naufragios.h; llega a 0,8 m de la celda, y los barrotes estan a 0,85). true si los hay; x, z:
// donde la espalda toca el muro de la celda (a CAVE_REMAINS_DEPTH de ella, hacia la sala); yaw: hacia donde mira, de la
// pared hacia la sala. Siempre lo mismo.
#define CAVE_REMAINS_DEPTH 0.06f // m: la espalda de los sentados, contra las piedras del muro de la celda o de la sala
bool cave_cell_remains(const Cave *c, int obj, float *x, float *z, float *yaw);
// El agua de adentro (D6): la que tiene delante quien esta en (x, z) de una sala mirando hacia (fx, fz): la de una fuente,
// que sale de la roca (limpia); la quieta de una poza o del lago (cruda, como la de un rio; en su orilla, aunque no la
// mire); o ninguna.
typedef enum { CAVE_WATER_NONE, CAVE_WATER_SPRING, CAVE_WATER_STILL } CaveWater;
CaveWater cave_water_at(const CaveDecor *d, int n, int room, float x, float z, float fx, float fz);
// El aire de adentro (D7, en °C): sin viento, ni lluvia, ni nieve. Lejos de la boca, el de la roca, todo el año
// (cave_rock_temperature: CAVE_ROCK_TEMP en la estepa, mas fresca en el altiplano, mas tibia en el desierto); hacia la boca
// se mezcla con el de afuera (outside: en la boca misma, el de afuera), y junto a una llama encendida (la fogata y las
// antorchas, los braseros, las lamparas y las antorchas de la pared) se entibia. fire (si no es NULL): el calor de la
// llama mas cercana, como el de una fogata afuera (30 a su lado, nada a su alcance).
#define CAVE_ROCK_TEMP 10.0f // °C
#define CAVE_MOUTH_AIR 14.0f // m: de la boca hasta donde el aire ya es el de la roca
float cave_rock_temperature(const Cave *c);
float cave_temperature(const Cave *c, const CaveDecor *d, int n, float outside, float x, float z, float *fire);
// Quien vive adentro (D8): en las de fieras, la fiera de la guarida (ENEMY_BEAST, de la especie de la cueva), echada junto
// al nido (sin nido, en la Cisterna); en las abandonadas, a veces una (en una de cada tres, en la Cisterna); en las
// habitadas, los que viven alli: de tres a cuatro alrededor del fuego de la Cisterna (o de su centro), uno de ellos el que
// tira (el arquero de los forajidos y de la tribu, el ballestero del imperio), y uno de guardia en la sala de las celdas.
// Cada uno en el suelo de su sala, libre de lo que tapa el paso, lejos de las puertas, de los objetos y de los demas;
// yaw, hacia el fuego (o el centro). Devuelve cuantos (hasta max): el i de aqui es el bit i de los muertos y los idos.
#define CAVE_DWELLERS_MAX 8
typedef struct {
    int kind;   // EnemyKind (src/sim/combat.h)
    int room;
    bool guard; // el de la sala de las celdas
    float x, z, yaw;
} CaveDweller;
int cave_dwellers(const Cave *c, const CaveDecor *d, int n, CaveDweller *out, int max);
// El camino adentro (D8): el proximo punto hacia (tx, tz) desde (x, z), de sala en sala por los pasillos (siguiendo sus
// vueltas, por el medio; la bajada, solo hacia abajo). En el mismo lugar, el destino mismo. false si (x, z) o (tx, tz)
// no estan en el suelo, o si no hay camino.
bool cave_route(const Cave *c, float x, float z, float tx, float tz, float *wx, float *wz);
// Las trampas (D9): en los pasillos de las del imperio y de las abandonadas, una o dos placas que se hunden. Nunca en la
// bajada, ni en una escalera, ni junto a una sala, ni cerca de la boca (donde llega la luz de afuera), ni donde el pasillo
// se acerca a otro lugar: a los dos lados, la roca maciza (en la pared del lado de la placa, los agujeros de los dardos).
// Cada placa ocupa la mitad del ancho: desde un poco antes del eje (quien va por el medio la pisa) hasta el borde del suelo
// de su lado; por el otro lado se pasa. Con su propio azar (lo demas de la cueva sale igual); una por pasillo. El i de aqui
// es el de sus bits en la partida (GameActions.cave_traps: disparada y trabada).
#define CAVE_TRAPS_MAX 2
#define CAVE_TRAP_LEN 1.2f    // m: el largo de la placa, a lo largo del pasillo
#define CAVE_TRAP_OVER 0.15f  // m: lo que pasa del eje hacia el lado libre
#define CAVE_TRAP_MOUTH 16.0f // m: lo menos que dista de la boca
typedef struct {
    int corridor;
    float along;   // m: su medio, desde el comienzo del pasillo (from)
    float x, z, y; // el punto del eje en su medio, con el suelo (la placa queda hacia side)
    float dx, dz;  // el pasillo alli, a lo largo (unitaria)
    float side;    // 1: la placa del lado de (-dz, dx); -1: del otro
} CaveTrap;
int cave_traps(const Cave *c, CaveTrap *out, int max);
// Un punto junto a la placa: a m a lo largo desde su medio y s m de costado desde el eje, hacia su lado (negativo: hacia el
// lado libre).
void cave_trap_point(const CaveTrap *t, float a, float s, float *x, float *z);
// Si (x, z) pisa la placa.
bool cave_trap_under(const CaveTrap *t, float x, float z);
// Los escondites (D10): en las abandonadas, las del imperio y las de los forajidos, una pared falsa en una recamara (no en
// la Cisterna), en un tramo libre de la pared: sin puertas a menos de 1,5 m, sin nada colgado a menos de 1,4 m y con el
// suelo de delante libre. Tiene una grieta por la que corre el aire; detras, un nicho con lo que alguien escondio
// (cave_hideout_loot). Con su propio azar (lo demas de la cueva sale igual).
typedef struct {
    int room;
    float a;       // el angulo de la pared, desde el centro de la sala
    float x, z, y; // delante, en el suelo: donde se para quien la golpea (a un paso de la roca)
} CaveHideout;
bool cave_hideout(const Cave *c, const CaveDecor *d, int n, CaveHideout *out);
// Lo que hay en el nicho (lo decidido: un trozo de mapa, plata, especias, provisiones, municiones, un arma y una armadura),
// segun el tipo de la cueva y su azar: hasta max cosas, cada una con su id del inventario y cuantas; el trozo de mapa,
// primero. Devuelve cuantas.
#define CAVE_HIDEOUT_ITEMS 8
#define CAVE_MAP_PIECE_ID "utileria.objeto.trozo_mapa"
typedef struct {
    const char *id;
    int count;
} CaveLoot;
int cave_hideout_loot(const Cave *c, CaveLoot *out, int max);
// Lo que marca el trozo de mapa de un escondite, por su azar (el lugar, world_map_piece_place en src/sim/world.h).
typedef enum { MAP_PIECE_RUIN, MAP_PIECE_BURIED_CITY, MAP_PIECE_CAVE, MAP_PIECE_OASIS, MAP_PIECE_KINDS } MapPieceKind;
MapPieceKind cave_map_piece_kind(const Cave *c);
const char *cave_map_piece_name(MapPieceKind k); // UTF-8, para T(): «una ruina», «una ciudad enterrada»...

// Lo que da un objeto al tomarlo (F): el id del inventario y cuantos; NULL si no se toma (un adorno,
// una celda, una antorcha).
const char *cave_object_loot(const Cave *c, int obj, int *count);
// Un prisionero (COBJ_CELL con prisoner): la probabilidad (0..100) de que traicione al rescatarlo. Un
// forajido traiciona mas que un pastor; en una cueva de forajidos, mas.
int cave_betray_percent(const Cave *c, int obj);
// Rescatarlo (roll en [0, 1)): true se une a la tropa; false te traiciona e intenta saquearte.
bool cave_prisoner_joins(const Cave *c, int obj, float roll);

const char *cave_kind_name(CaveKind k);         // UTF-8, para T()
const char *cave_prisoner_name(PrisonerKind k); // UTF-8, para T()

#endif
