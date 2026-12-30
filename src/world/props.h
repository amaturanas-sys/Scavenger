// Objetos sueltos en el mundo (fogatas, tiendas, lena, obras terminadas...).
// Cada uno es un id del inventario de assets: se dibuja con su modelo si ya
// fue importado; si no, las obras y las viviendas de la tribu con el kit de
// edificios (bk_for_item, src/sim/buildkit.h) y lo demas con un marcador de
// sus medidas.
#ifndef ESTEPA_PROPS_H
#define ESTEPA_PROPS_H

#include "raylib.h"
#include "sim/inventory.h"
#include "sim/recinto.h"

#define PROPS_MAX 128
#define MODEL_CACHE_MAX 320 // con el decorado de OpenGameArt (41 modelos, y sus variantes de estacion)

typedef struct {
    const InvItem *item;
    Vector3 pos;
    float yaw;
    bool flying;  // lanzado, en el aire
    Vector3 vel;
    float condition; // estructuras: mantenimiento [0, 1] (src/game/disasters_game.c)
} Prop;

typedef struct {
    const Inventory *inv;
    Prop items[PROPS_MAX];
    int count;
    struct {
        const InvItem *item;
        Model model;
        bool loaded;
        ModelAnimation *anims; // clips del GLB (indice: assets/animaciones.tsv)
        int anim_count;
        int variant; // -1: modelo base; si no, la estacion de "<nombre>@<estacion>.glb" (o el cuerpo de una prenda)
        BoundingBox box; // su caja (m, como esta en el archivo), medida al cargarlo
    } cache[MODEL_CACHE_MAX];
    int cached;
    int season; // estacion actual (Season): elige la variante estacional si existe
} Props;

void props_init(Props *p, const Inventory *inv);
// Estacion actual. Un modelo puede traer variantes por estacion junto al base:
// yurta_comun@invierno.glb (nevada), arbusto@otono.glb... Si no hay, se usa el base.
void props_set_season(Props *p, int season);
// Sufijo de archivo de cada estacion (ASCII): primavera, verano, otono, invierno.
const char *props_season_suffix(int season);
void props_unload(Props *p);
// Agrega un objeto por id. Devuelve su indice, o -1 si el id no existe o no hay lugar.
int props_add(Props *p, const char *id, Vector3 pos, float yaw);
void props_remove(Props *p, int index);
// Indice del objeto mas cercano dentro de radius (opcionalmente solo los "tomables"), o -1.
int props_nearest(const Props *p, Vector3 from, float radius, bool takeable_only);
// Un objeto se puede tomar con la mano si es pequeno, o si es un arma o un escudo (item_takeable, src/sim/storage.h).
bool props_takeable(const InvItem *item);

// Dibuja un id del inventario: modelo si existe, si no el kit o un marcador.
// grow en [0, 1] escala la altura (obras a medio construir: el marcador con su
// andamio, hasta que se terminan).
void props_draw_item(Props *p, const InvItem *item, Vector3 pos, float yaw, float grow);
// La luz con que se tiñen los modelos (WHITE: como siempre). En una cueva (src/game/cave_game.c), la del lugar.
void props_set_tint(Color tint);
// Las mallas (banderas 1 << indice) que se animan y se dibujan de lo que sigue, hasta volver a ~0u (todas): el
// protagonista por piezas (src/sim/mudas.h), cada una de la muda que va con lo puesto.
void props_set_mesh_mask(unsigned mask);
// La escala de lo que se dibuje hasta props_set_scale(1), alrededor de su origen (los pies): los niños, a
// GENTE_NINO_ESCALA (src/sim/gente.h). Lo que va en las manos y en los anclajes no la sigue: los niños no llevan nada.
void props_set_scale(float scale);
Color props_get_tint(void);
// El fantasma de una obra por ubicar (src/game/place_game.c): el modelo (o la caja de sus
// medidas) tenido con tint, translucido.
void props_draw_ghost(Props *p, const InvItem *item, Vector3 pos, float yaw, Color tint);
// Fogata u hoguera (scale: la de hearth.c). Sin modelo, props_draw no las dibuja: lo hace hearth.c.
bool props_is_fire(const InvItem *item, float *scale);
void props_draw(Props *p);
// true si el id ya tiene modelo importado.
bool props_has_model(Props *p, const InvItem *item);
// La caja de su modelo (m, sin girar ni escalar: +X adelante, Y arriba y el origen en la base), o false si no tiene.
bool props_model_box(Props *p, const InvItem *item, BoundingBox *out);
// Dibuja con el clip de animacion pedido (por nombre); si el modelo no lo trae,
// usa "idle"; si no hay modelo, el marcador. time: segundos (el clip se repite).
void props_draw_item_anim(Props *p, const InvItem *item, Vector3 pos, float yaw, const char *clip, float time);
// El clip que esta jugando un personaje y desde cuando: un golpe empieza en su primer cuadro y, si no se repite
// (anim_loops), queda en el ultimo. Uno por personaje (el jugador, cada uno de la tropa, cada enemigo).
// Al cambiar de clip, el nuevo se funde con el de antes en POSE_FADE s (src/sim/pose.h; docs/PLAN_MOTOR_PRESTADO.md,
// paso 2), que sigue andando mientras se va. Quien arma un track a mano ({ clip, arranque, ritmo, 0 }) no lo funde: from
// queda en NULL.
typedef struct {
    const char *clip;
    float start, rate; // desde cuando y a que velocidad (1, o la que hace caber el golpe en su ventana)
    float left;        // la ventana que quedaba en el cuadro anterior: si crece, es otro golpe con el mismo clip
    const char *from;  // el clip de antes, que se funde (NULL: ninguno)
    float from_start, from_rate, fade_at; // su arranque, su ritmo y cuando cambio
    // La capa de arriba (props_track_layer): otro clip del torso para arriba (NULL: ninguna), su arranque, su ritmo, la
    // ventana del golpe en el cuadro anterior, la fraccion en que queda quieto (-1: corre), y cuando entro y se solto.
    const char *layer;
    float layer_start, layer_rate, layer_left, layer_hold, layer_on, layer_off;
    // El giro del torso (rad, sobre la vertical; + como el rumbo), repartido en la columna: el jinete con las caderas
    // en la silla y el pecho hacia su blanco (src/sim/riding.h, rider_twist). Lo pone quien dibuja, cada cuadro.
    float twist;
} AnimTrack;
// La capa de arriba de track (src/sim/pose.h, pose_layer; anim_rider_layer), antes de dibujarlo: del torso para arriba
// (spine_01 y lo que cuelga de el), clip sobre el clip del track, como el tajo del jinete sobre sus piernas en la silla.
// Entra y sale fundida (PROPS_LAYER_IN y PROPS_LAYER_OUT s). fit: los segundos que le quedan al golpe (el clip entero en
// ellos; si crece, es otro golpe y empieza de nuevo); 0, a su ritmo. hold >= 0: quieto en esa fraccion del clip (la lanza
// en ristre). clip NULL: la capa se va. Un clip que el modelo no trae no se pone.
#define PROPS_LAYER_IN 0.08f
#define PROPS_LAYER_OUT 0.2f
void props_track_layer(Props *p, const InvItem *item, AnimTrack *track, const char *clip, float time, float fit, float hold);
// El track como lo deja props_draw_item_track al pedir clip en time (sin golpe): si cambia de clip, el nuevo empieza de
// cero y se funde con el de antes. Para saber donde va un hueso antes de dibujar (la pelvis del jinete en la montura).
AnimTrack anim_track_next(const AnimTrack *track, const char *clip, float time);
// Como props_draw_item_anim, con el arranque del clip en track (si cambia de clip, empieza de cero, fundido con el de
// antes). Entre dos cuadros del clip, la pose de en medio. fit: los
// segundos que le quedan al golpe en curso (anim_is_stroke), para que el clip quepa entero; 0, a su ritmo.
// Una persona (personaje.gente.pNN, src/sim/gente.h) no trae clips: lleva los del cuerpo de su clase (el comun o el de
// la mujer) a su medida, y lo mismo vale para props_bone_point, props_socket_matrix y props_clip_seconds. Lo puesto
// (props_draw_worn) no: la gente lleva su ropa en su malla.
void props_draw_item_track(Props *p, const InvItem *item, Vector3 pos, float yaw, const char *clip, float time, float fit,
                           AnimTrack *track);
// Cada cuadro, antes de dibujar: donde esta el ojo. Con el, la piel de quien esta lejos (props_draw_item_track) se rehace
// menos seguido: a mas de PROPS_FAR_SKIN m, cada 2 cuadros; a mas del doble, cada 4. Entre medio se dibuja la ultima,
// guardada en su propio buffer (docs/PLAN_MOTOR_PRESTADO.md, paso 3). Sin llamarla, como siempre: en cada cuadro.
#define PROPS_FAR_SKIN 30.0f
void props_frame(Vector3 eye);
// El suelo bajo los pies (docs/PLAN_MOTOR_PRESTADO.md, paso 9): su altura en (x, z), o false si alli no hay. Con el,
// quien camina parado en el suelo (props_draw_item_track) pisa la ladera o el escalon con cada pie: la pelvis baja lo que
// hace falta y cada pierna se dobla (la IK de dos huesos, src/sim/ik.h). Cada cuadro, antes de dibujar: el terreno, o el
// piso de la cueva. NULL: los pies, como en el clip.
typedef bool (*PropsGround)(void *ctx, float x, float z, float *y);
void props_set_ground(PropsGround ground, void *ctx);
// El piso oscuro de adentro de los recintos (src/sim/recinto.h: las yurtas y la tienda). props_draw_item y
// props_draw_item_matrix lo ponen solos bajo su modelo, sobre el suelo como se dibuja: el de grid, que se fija cada
// cuadro antes de dibujar (el terreno, o la loma del titulo), hasta PROPS_FLOOR_FAR m de eye (la camara de esa escena).
// NULL: sin piso.
#define PROPS_FLOOR_FAR 70.0f
void props_set_floor(const RecintoGrilla *grid, Vector3 eye);
// El piso de adentro del modelo de ese id con la base en center, a escala scale: para quien dibuja el modelo por su
// cuenta (el campamento del comienzo, src/world/camp.c, y la galeria). Nada si no es un recinto o no hay suelo.
void props_draw_floor(const char *id, Vector3 center, float scale);
// Los colores de las capas (src/sim/gente.h: GENTE_CAPAS, de gente_colores) de las personas que se dibujen hasta
// props_set_colors(NULL): sin ellos, los de su imagen.
void props_set_colors(const unsigned *colors);
// El ritmo de un clip que se repite (una marcha: mount_gait_rate), antes de props_draw_item_track: si el clip sigue, el
// cuadro de ahora no salta (el arranque se corre); si cambia, empieza de cero a ese ritmo.
void anim_track_rate(AnimTrack *track, const char *clip, float time, float rate);
// Lo que dura (s) el clip de ese nombre en el modelo del id; 0 si el modelo no lo trae.
float props_clip_seconds(Props *p, const InvItem *item, const char *clip);
// El modelo del id con una transformacion cualquiera (un arma en la mano: src/game/actions_game.c). false si no
// tiene modelo (el que llama dibuja su marcador).
// El modelo con la piedra de la region biome (RegionKind: estepa, bosque, altiplano, fiordos, desierto) y lo que la
// cubre arriba: las rocas del decorado (v0.15.2), una variante por region, cargada la primera vez que se dibuja.
bool props_draw_item_biome(Props *p, const InvItem *item, Matrix transform, int biome);
// Donde esta un hueso (bone, por su nombre) del modelo animado, con el mismo clip, arranque y giro que
// props_draw_item_track: para poner en la mano lo que se lleva. false si no esta animado o no tiene ese hueso.
bool props_bone_point(Props *p, const InvItem *item, Vector3 pos, float yaw, const AnimTrack *track, float time, const char *bone,
                      Vector3 *out);
bool props_draw_item_matrix(Props *p, const InvItem *item, Matrix transform);

// ---- El equipo puesto (tools/modelos/patron.py, desde el patron armado a mano: arte/fuentes/patron)
// Los cuerpos que tienen su variante de cada prenda y su fila de anclajes: el comun (el modelo base de la prenda), la
// mujer, el gigante y el protagonista (nombre@mujer.glb, @gigante, @protagonista). Otro cuerpo usa los del comun.
#define GEAR_BODY_COUNT 4
// Donde va lo rigido en un cuerpo: el hueso y la matriz del patron (src/world/anclajes.inc, generado). Lo guardado:
// el casco en la cabeza, el escudo, la aljaba y lo largo (el arco, la lanza) a la espalda, el arma de la derecha al
// costado izquierdo (enfundada) y la daga de la izquierda al derecho; lo empunado: en cada mano y el escudo embrazado.
typedef enum {
    GEAR_HEAD,
    GEAR_BACK_SHIELD,
    GEAR_BACK_QUIVER,
    GEAR_BACK_LONG,
    GEAR_HIP_LEFT,
    GEAR_HIP_RIGHT,
    GEAR_HAND_RIGHT,
    GEAR_HAND_LEFT,
    GEAR_FOREARM_LEFT,
    GEAR_SOCKET_COUNT
} GearSocket;
// Una prenda con piel (coraza, botas: los huesos del cuerpo y sin clips propios) puesta en body, con la pose de su
// animacion en este cuadro: el mismo clip, arranque y ritmo que props_draw_item_track con ese track (llamarla despues,
// con los mismos pos, yaw, track y time). Usa la variante del cuerpo. false si no tiene modelo o no es de ese esqueleto.
bool props_draw_worn(Props *p, const InvItem *wear, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track,
                     float time);
// Un objeto rigido (casco, arma, escudo, aljaba, antorcha) en un anclaje de body, que sigue a su hueso en este cuadro
// (como props_draw_worn); un casco, ademas, a su escala en esa cabeza (GEAR_HELMET_FIT de anclajes.inc). false si no
// tiene modelo: el que llama dibuja su marcador.
bool props_draw_socket(Props *p, const InvItem *item, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track,
                       float time, GearSocket socket);
// La matriz de un anclaje de body en este cuadro (del marco del objeto al mundo), para lo que se dibuja sin modelo.
Matrix props_socket_matrix(Props *p, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track, float time,
                           GearSocket socket);

#endif
