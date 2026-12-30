// Fuegos: la fogata y la hoguera (la misma, mas grande) al modo de las fotos de referencia:
// corro de piedras, leños en tipi con las puntas carbonizadas, lecho de brasas, lenguas de
// llama en capas (rojo afuera, amarillo y blanco en el corazon), chispas que suben y humo:
// bocanadas oscuras que suben en hilera, se inclinan con el viento, crecen, se aclaran y se
// desvanecen en la altura.
//
// Por cuadro: hearth_frame_begin, luego hearth_draw_base (opaco, en la pasada normal; si arde,
// queda en la cola), hearth_draw_smoke (pasada normal, tras lo opaco: el humo se oscurece de
// noche como todo) y hearth_draw_flames (tras el tinte nocturno: las llamas no se apagan).
#ifndef ESTEPA_HEARTH_H
#define ESTEPA_HEARTH_H

#include <stdbool.h>
#include <stdint.h>

#include "raylib.h"

#define HEARTH_SCALE_CAMPFIRE 1.0f // fogata: corro de ~1.2 m
#define HEARTH_SCALE_BONFIRE 2.0f  // hoguera: el doble

void hearth_init(void); // la textura de las bocanadas (necesita la ventana)
void hearth_unload(void);
void hearth_forget_gpu(void); // ver terrain_forget_gpu

void hearth_frame_begin(void);
// Piedras, leños y ceniza en pos (el suelo). seed: variacion de cada fuego. lit: arde.
void hearth_draw_base(Vector3 pos, float scale, uint32_t seed, bool lit);
// Quien dibuja la base de hearth_draw_base en lugar de las primitivas (el modelo de la fogata del inventario: src/main.c):
// en pos, a la escala del fuego (1: el corro de ~1,2 m) y girada segun seed; false si no pudo (sin modelo), y entonces van
// las primitivas. NULL: siempre las primitivas. La llama y el humo, igual en los dos casos.
typedef bool (*HearthBaseFn)(Vector3 pos, float scale, uint32_t seed);
void hearth_set_base(HearthBaseFn fn);
// Solo la llama, sin piedras ni lenos (la de una antorcha), con su base en pos. Por cuadro, como hearth_draw_base.
void hearth_add_flame(Vector3 pos, float scale, uint32_t seed);
// Humo de los fuegos encendidos de este cuadro. wind: fuerza del viento (0..1); light: luz del
// dia (0 noche, 1 mediodia), que oscurece el humo contra el cielo nocturno.
void hearth_draw_smoke(Camera3D cam, float time, float wind, float light);
// Llamas, brasas y chispas de los fuegos encendidos de este cuadro.
void hearth_draw_flames(float time, float wind);
// Una llama sola, en el acto (lo que no esta en la cola: la antorcha en la mano, la de un guardia, una lampara, la punta
// de una flecha encendida, una puerta que arde): las mismas lenguas en gota y por capas que las fogatas, sin piedras
// ni lenos. pos: la base; s: su tamano (1, el de una fogata); bend_x/bend_z: hacia donde y cuanto la inclina el aire por
// cada metro de altura. No cambia el estado de dibujo al volver (la profundidad queda escrita como estaba).
void hearth_draw_flame(Vector3 pos, float s, float time, float bend_x, float bend_z, uint32_t seed);
int hearth_lit_count(void);
// La distancia (m) al fuego encendido mas cercano de los que se dibujaron en el ultimo cuadro (las fogatas, las
// hogueras y las antorchas), o 1e9 si no hubo ninguno: el crepitar (src/game/audio_game.c).
float hearth_nearest(Vector3 from);

#endif
