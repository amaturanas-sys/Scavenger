#ifndef ESTEPA_NAV_GAME_H
#define ESTEPA_NAV_GAME_H

#include <stdbool.h>

#include "raylib.h"
#include "world/camp.h"
#include "world/props.h"
#include "world/terrain.h"

// Los caminos en el juego (src/sim/nav.h; docs/PLAN_MOTOR_PRESTADO.md, paso 6). Quienes caminan solos (la tropa, los
// guardias, los pobladores que se esconden y los enemigos a pie) rodean lo que el jugador no atraviesa: los troncos, las
// rocas, el decorado, las yurtas, la fogata y lo puesto en el mundo. Y se esquivan entre ellos y con el jugador.
// - El camino de cada uno se pide de nuevo cuando la meta se corre, cada 2 s o al terminarlo; si la recta esta libre
//   (lo comun en la estepa), sin armar la grilla. A lo sumo NG_PLANS por cuadro: los demas esperan al que viene,
//   derecho hacia la meta.
// - Esquivarse: cada uno ve a los que se movieron en el cuadro anterior.
// - En una cueva no se usa: alli van por los pasillos (cave_route).

#define NG_PLANS 3 // caminos con la grilla por cuadro

// Cada cuadro, antes de mover a nadie: el mundo de ahora (el campamento inicial y lo puesto) y el reloj (s).
void ng_frame(const Terrain *t, const Camp *camp, const Props *props, float now);
// Un paso de who (cualquier puntero que no cambie: su Npc, su Enemy) desde *pos hacia goal, a speed m/s, con su radio:
// rodea lo que hay en el medio y esquiva a los demas, salvo a ignore (a quien va a pelear: si lo esquivara, no llegaria;
// NULL, a todos). No se pasa de la meta. Mueve x y z (el agua y la altura las pone quien llama).
void ng_step(const void *who, Vector3 *pos, Vector3 goal, float radius, float speed, float dt, const void *ignore);
// Quien se mueve sin ng_step (el jugador, los montados): para que los demas lo esquiven.
void ng_agent(const void *who, Vector3 pos, float vx, float vz, float radius);
// Cuantos caminos se pidieron con la grilla y cuantos salieron derechos, desde ng_frame (el registro de --perf).
void ng_stats(int *planned, int *straight);

#endif
