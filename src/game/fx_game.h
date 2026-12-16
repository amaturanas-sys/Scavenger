#ifndef ESTEPA_FX_GAME_H
#define ESTEPA_FX_GAME_H

#include <stdbool.h>

#include "raylib.h"

// Las particulas en el juego (src/sim/particles.h; docs/PLAN_MOTOR_PRESTADO.md, paso 5): los efectos de
// assets/efectos.tsv, disparados por lo que pasa (la sangre al herir, las chispas al parar un golpe, el polvo de los
// pasos y de los cascos) y dibujados todos juntos, como carteles que miran a la camara.

// El suelo que levantan los pasos: polvo, nieve o arena (fxg_steps).
typedef enum { FXG_DUST, FXG_SNOW, FXG_SAND } FxgGround;

void fxg_init(void);
void fxg_unload(void);
// La sangre de una herida en at (a la altura del cuerpo), salpicando hacia away, con el suelo a la altura floor.
void fxg_blood(Vector3 at, Vector3 away, float floor);
// El golpe de quien esta en from sobre quien esta en to (sus pies): chispas si lo paro, sangre si lo hirio.
void fxg_strike(Vector3 from, Vector3 to, bool blocked, bool wounded);
// El polvo de los pasos al correr, y de los cascos al trote y al galope: uno cada tanto, segun lo andado.
void fxg_steps(Vector3 feet, float yaw, bool kicking, bool mounted, FxgGround ground);
// Un efecto de la tabla por su nombre, en at y hacia dir (la prueba --efecto, para afinar assets/efectos.tsv); false si
// la tabla no lo tiene.
bool fxg_fire(const char *name, Vector3 at, Vector3 dir, float floor);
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
