#ifndef ESTEPA_FX_GAME_H
#define ESTEPA_FX_GAME_H

#include <stdbool.h>

#include "raylib.h"
#include "world/terrain.h"

// Las particulas en el juego (src/sim/particles.h; docs/PLAN_MOTOR_PRESTADO.md, paso 5): los efectos de
// assets/efectos.tsv, disparados por lo que pasa (la sangre al herir, las chispas al parar un golpe, el polvo de los
// pasos y de los cascos) y dibujados todos juntos, como carteles que miran a la camara.

// El suelo que levantan los pasos: polvo, nieve o arena (fxg_steps).
typedef enum { FXG_DUST, FXG_SNOW, FXG_SAND } FxgGround;

void fxg_init(void);
void fxg_unload(void);
// La sangre de una herida en at (a la altura del cuerpo), salpicando hacia away, con el suelo a la altura floor.
void fxg_blood(Vector3 at, Vector3 away, float floor);
// El golpe de quien esta en from sobre quien esta en to (sus pies): chispas si lo paro, sangre si lo hirio. lift: cuanto
// mas arriba va su cuerpo (el jinete en la silla; 0 a pie).
void fxg_strike(Vector3 from, Vector3 to, float lift, bool blocked, bool wounded);
// El choque de dos aceros en at (donde se tocan las hojas), con el suelo a la altura floor: un destello y una lluvia de
// chispas para todos lados.
void fxg_clash(Vector3 at, float floor);
// El polvo de los pasos al correr, y de los cascos al trote y al galope: uno cada tanto, segun lo andado.
void fxg_steps(Vector3 feet, float yaw, bool kicking, bool mounted, FxgGround ground);
// Un efecto de la tabla por su nombre, en at y hacia dir (la prueba --efecto, para afinar assets/efectos.tsv); false si
// la tabla no lo tiene.
bool fxg_fire(const char *name, Vector3 at, Vector3 dir, float floor);
// El golpe del martillo en at (donde da), con el suelo a la altura floor: las chispas del yunque al forjar o, al picar
// una veta (ore), las esquirlas de la piedra y unas chispas del hierro.
void fxg_anvil(Vector3 at, float floor, bool ore);
// El viento del clima (wind [0, 1]; 0 en una cueva): el que lleva las hojas, el polvo y lo que frena el aire.
void fxg_wind(float wind);
// Las hojas que caen de los arces de otoño a menos de 24 m de around (terrain_shedding_trees): mas con viento, mas de
// los cercanos, y a lo sumo unas 140 a la vez (el resto del arreglo queda para la pelea).
void fxg_leaves(const Terrain *t, Vector3 around, float dt);
// Las mueve dt segundos.
void fxg_update(float dt);
// Se van todas (al entrar o salir de una cueva: adentro es un espacio aparte).
void fxg_clear(void);
// Todas, de una vez, despues de lo opaco (no escriben la profundidad). Con shade (en una cueva, cs_shade), cada una con la
// luz del lugar donde esta; sin el (NULL), como lo demas de afuera: el tinte de la noche cae despues, sobre toda la escena.
void fxg_draw(Camera3D cam, Color (*shade)(Color base, Vector3 at));
// Cuantas hay vivas.
int fxg_alive(void);

#endif
