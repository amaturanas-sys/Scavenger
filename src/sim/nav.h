#ifndef ESTEPA_NAV_H
#define ESTEPA_NAV_H

#include <stdbool.h>

#include "sweep.h"

// Los caminos (docs/PLAN_MOTOR_PRESTADO.md, paso 6: las ideas de Recast/Detour, en C y en la planta).
// - La grilla: NAV_N x NAV_N casillas de NAV_CELL m alrededor de un punto. Una casilla no se pasa si quien camina,
//   parado en su centro, tocaria un obstaculo (los circulos, capsulas y cajas de src/sim/sweep.h).
// - El camino: A* con ocho vecinos (en diagonal, sin cortar esquinas), en arreglos fijos. Despues se tira como una
//   cuerda: quedan solo las esquinas que hacen falta, las que no se ven en linea recta. Si no se llega, va hasta la
//   casilla libre mas cercana a la meta.
// - Esquivarse (la idea de DetourCrowd, con velocidades reciprocas): cada uno prueba velocidades alrededor de la que
//   quiere y se queda con la que menos se aparta de ella sin chocar pronto con los demas, contando que el otro tambien
//   se corre la mitad. A la par, cada uno prefiere su derecha: dos que vienen de frente se cruzan.

#define NAV_N 48       // casillas por lado
#define NAV_CELL 1.0f  // m por casilla: la grilla cubre 48 m
#define NAV_PATH 32    // los puntos de un camino, a lo sumo (el que camina lo pide de nuevo antes de terminarlo)

typedef struct {
    float x0, z0; // la esquina de la grilla (los x y z mas chicos)
    unsigned char blocked[NAV_N * NAV_N];
} NavGrid;

// La grilla vacia, con su centro en (cx, cz).
void nav_clear(NavGrid *g, float cx, float cz);
// Tapa las casillas donde quien camina, de radio radius, tocaria alguna de las n formas.
void nav_block_shapes(NavGrid *g, const SweepShape *s, int n, float radius);
// Tapa la casilla de (x, z): lo que solo se pregunta punto por punto (una obra, el agua honda).
void nav_block_point(NavGrid *g, float x, float z);
// Si (x, z) cae en una casilla tapada (fuera de la grilla, no).
bool nav_blocked(const NavGrid *g, float x, float z);
// Si de a a b se va en linea recta por casillas libres.
bool nav_line(const NavGrid *g, float ax, float az, float bx, float bz);
// El camino de (sx, sz) a (gx, gz): sus puntos, sin el de partida, de a pares (x, z) en out, hasta max. El ultimo es la
// meta o, si no se llega, el centro de la casilla libre mas cercana a ella. Una meta fuera de la grilla se acerca al
// borde, por la recta. Si se parte de una casilla tapada (pegado a un tronco), se sale por la libre mas cercana.
// Devuelve cuantos puntos; 0 si no hay por donde salir.
int nav_find(const NavGrid *g, float sx, float sz, float gx, float gz, float *out, int max);

// Esquivarse: quien camina, en (x, z) con su velocidad (vx, vz) y su radio r.
typedef struct {
    float x, z, vx, vz, r;
} NavAgent;
// La velocidad que toma me: cerca de la que quiere (pvx, pvz), de a lo sumo vmax, sin chocar en horizon s con ninguno de
// los n de others (cada uno con la suya, y la mitad del esquive para cada uno). Sin nadie cerca, la que quiere.
void nav_avoid(const NavAgent *me, float pvx, float pvz, float vmax, const NavAgent *others, int n, float horizon, float *vx,
               float *vz);

#endif
