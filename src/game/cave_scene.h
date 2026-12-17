// La escena de una cueva: lo que se carga al explorarla y se libera al salir (docs/PLAN_CUEVAS_GRANDES.md). Mientras
// tanto el mundo de afuera no se dibuja: la roca, los tuneles y las salas de la cueva no se cruzan con el terreno.
//
// Al cargar (cs_load) se arman las mallas de la roca (el vestibulo, cada sala y cada pasillo, en trozos para no dibujar
// lo que esta lejos), el decorado (src/sim/caves.h, cave_decor) y los modelos de voxeles que usan (src/world/voxcave.h).
// Cada cuadro, la luz (cs_gather_lights: las llamas, la boca, la antorcha del jugador y lo que alumbra del decorado) se
// calcula por vertice en lo que esta a menos de CS_VIEW del ojo, con la luz de fondo y la bruma de su tipo
// (src/game/cave_look.c, que tambien pinta las texturas de la roca). Lo de cada objeto se ve en src/game/cave_props.c; lo que se juega, en
// src/game/cave_game.c.
#ifndef ESTEPA_CAVE_SCENE_H
#define ESTEPA_CAVE_SCENE_H

#include <stdbool.h>
#include <stdint.h>

#include "raylib.h"
#include "sim/caves.h"

#define CS_VIEW 48.0f // m: lo que se dibuja alrededor del ojo (mas lejos ya esta oscuro)

// Arma la escena de la cueva (su indice en World.caves). false si no hubo memoria: no se entra.
bool cs_load(const Cave *c, int cave);
void cs_unload(void);
bool cs_loaded(void);
int cs_cave(void);        // la cargada, o -1
void cs_forget_gpu(void); // ver terrain_forget_gpu

// La luz de este cuadro: la de la boca (de dia, clara), la que se ve siempre alrededor del jugador, su antorcha y las
// llamas encendidas de la cueva (done: lo hecho en ella, GameActions.cave_done).
void cs_gather_lights(const Cave *c, uint64_t done, Vector3 player, float player_yaw, bool torch_lit, float world_time, float time);
// Un color con la luz de este cuadro en ese punto (WHITE: la luz misma, para teñir un modelo), con la bruma de la cueva.
Color cs_shade(Color base, Vector3 p);
// El color de la bruma de la cueva cargada (el fondo, detras de todo).
Color cs_fog(void);
// Donde cuelga la lampara de bronce de una «estalactita» del imperio (en las salas labradas, en vez de la piedra).
float cs_lamp_height(const Cave *c, int obj);
// Si una antorcha o una fogata de la cueva arde (encendida de siempre o por el jugador).
bool cs_object_lit(const Cave *c, uint64_t done, int obj);

// La roca (salas, vestibulo y pasillos), la boca vista desde adentro y el decorado, con la luz de este cuadro: solo lo que
// esta a menos de CS_VIEW de eye. Entre BeginMode3D y EndMode3D.
void cs_draw(const Cave *c, Vector3 eye, float world_time);
// Las trampas de los pasillos (D9; bits: los de GameActions.cave_traps de esta cueva). Con la antorcha encendida (torch) y
// a menos de 12 m de eye: la losa mas clara con su junta (hundida si ya disparo; con la piedra que la traba), los agujeros
// de los dardos en la pared de su lado y, si ya disparo, la mitad de los dardos clavados en la otra pared. Los dardos en el
// aire (age[i]: s desde que disparo en esta visita; < 0, no), siempre. Sin descartar las caras de atras.
void cs_draw_traps(const Cave *c, const CaveTrap *t, int n, unsigned bits, const float *age, bool torch, Vector3 eye);
// El escondite (D10). Cerrado, con la antorcha encendida (torch) y a menos de 12 m de eye: la grieta de la pared falsa y el
// polvo que la corriente lleva hacia ella. Abierto (open): el nicho oscuro en la roca, con su borde de piedras rotas y el
// escombro en el suelo. Sin descartar las caras de atras.
void cs_draw_hideout(const Cave *c, const CaveHideout *h, bool open, bool torch, Vector3 eye, float time);
// Los sonidos de adentro (D11): las gotas (D1) que llegaron al suelo o al agua entre t0 y t1 (s del reloj de GetTime, el
// de cs_draw) a menos de range de eye, hasta max (out: donde); y si los murcielagos (D2) revolotean, y de donde se los oye.
int cs_drip_landings(float t0, float t1, Vector3 eye, float range, Vector3 *out, int max);
bool cs_bats_flying(Vector3 *at);
// Una mancha chata y despareja en el suelo (charcos, musgo, pieles), con la luz en cada punto si lit.
void cs_blob(Vector3 at, float radius, int seed, Color in, Color edge, bool lit);
// Piezas con sombra por cara (como la roca de las referencias, low poly), con la luz de este cuadro en su medio:
// un cilindro (o un cono truncado) de a a b, de radio ra en a y rb en b, con la textura de la pared si textured y sus
// tapas (caps: 1, la de b; 2, la de a); una caja de w de ancho, h de alto y d de largo (hacia yaw) con su centro en c;
// un elipsoide de radios rl (hacia yaw), rh (arriba) y rw (de costado).
void cs_solid(Vector3 a, Vector3 b, float ra, float rb, int sides, Color col, bool textured, int caps);
void cs_box(Vector3 c, float w, float h, float d, float yaw, Color col);
void cs_ellipsoid(Vector3 c, float rl, float rh, float rw, float yaw, Color col);
// Los huesos, con la luz de la cueva: un craneo en el suelo en p, mirando a yaw, de s veces el de una persona; un hueso
// largo de a a b de radio r, con sus dos cabezas; y un costillar (el espinazo hacia yaw desde p y cuatro costillas a un
// costado), de s veces el de un animal mediano.
void cs_skull(Vector3 p, float yaw, float s, Color bone);
// Una antorcha de pared (C8): el soporte de hierro clavado en wall, el palo hacia la sala (ox, oz) y la cabeza envuelta;
// apagada, carbonizada. s: su tamano. Devuelve donde va la llama.
Vector3 cs_wall_torch(Vector3 wall, float ox, float oz, float s, bool lit);
void cs_long_bone(Vector3 a, Vector3 b, float r, Color bone);
void cs_ribcage(Vector3 p, float yaw, float s, Color bone);
// El decorado de la cueva cargada (lo que tapa el paso: cave_decor_blocked).
const CaveDecor *cs_decor(int *n);

typedef struct {
    int chunks, vertices, triangles; // la roca
    int decor, models, model_tris;   // el decorado y los modelos de voxeles armados
    int model_max;                   // los triangulos del modelo mas grande
    int drawn_chunks;                // los trozos del ultimo cuadro
    float load_ms;                   // lo que tardo la carga
    int drawn_tris, drawn_decor;     // C15: los triangulos de roca y las cosas del decorado del ultimo cuadro
} CsStats;
CsStats cs_stats(void);

#endif
