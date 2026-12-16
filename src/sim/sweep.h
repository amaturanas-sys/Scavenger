#ifndef ESTEPA_SWEEP_H
#define ESTEPA_SWEEP_H

#include <stdbool.h>

// Moverse barriendo y deslizando (docs/PLAN_MOTOR_PRESTADO.md, paso 4: la idea del CharacterVirtual de JoltPhysics),
// en la planta (x, z): un circulo de radio r va de donde esta a donde quiere ir, entre los obstaculos de alrededor.
// - Se barre: aunque vaya rapido (al galope, un metro por cuadro), no atraviesa nada.
// - Al tocar algo, sigue lo que le queda por la tangente de lo que toco (a lo largo de la pared, rodeando lo redondo),
//   hasta SWEEP_BOUNCES veces por cuadro. Lo que lo haria volver para atras (una esquina) lo para. De frente contra un
//   circulo (un tronco, un poste), donde la tangente no deja nada, lo rodea por un costado (siempre el mismo); de
//   frente contra una pared, se queda.
// - Si empieza metido en algo (aparecio ahi, o algo crecio), primero sale por el lado mas corto.

#define SWEEP_BOUNCES 3
// m: lo que queda entre el circulo y lo que toco, y hasta donde cuenta como tocando. A 5 km del centro, un float va de
// a medio milimetro: un toque justo puede quedar apenas adentro.
#define SWEEP_SKIN 0.002f
#define SWEEP_TOUCH 0.004f

// Un obstaculo en la planta:
// - un circulo (el tronco de un arbol, una yurta) de radio r;
// - una capsula: un segmento de 2 * half a lo largo de (ux, uz), con radio r (una roca larga, una cerca, un carro);
// - una caja girada: 2 * half a lo largo de (ux, uz) y 2 * half_z a lo ancho, (-uz, ux) (las cosas del campamento).
// (x, z): el centro. (ux, uz): unitario, su X en el mundo, como el de los modelos girados (cos yaw, -sin yaw).
typedef enum { SWEEP_CIRCLE, SWEEP_CAPSULE, SWEEP_BOX } SweepKind;
typedef struct {
    SweepKind kind;
    float x, z;
    float ux, uz;
    float half, half_z;
    float r;
} SweepShape;

// Si el circulo (x, z, r) esta metido en la forma: cuanto (depth) y hacia donde salir (la normal, unitaria).
bool sweep_overlap(const SweepShape *s, float x, float z, float r, float *depth, float *nx, float *nz);
// El primer toque del circulo de radio r que va de (x, z) a (x + dx, z + dz) contra la forma: *t en [0, 1] del camino
// y la normal de lo tocado. Si ya la estaba tocando (hasta SWEEP_TOUCH) y va hacia adentro, *t = 0. false si no la
// toca, o si se aleja o va a lo largo de ella.
bool sweep_cast(const SweepShape *s, float x, float z, float dx, float dz, float r, float *t, float *nx, float *nz);
// Mueve el circulo (*x, *z, r) con el paso (dx, dz) entre las n formas (ver arriba). Devuelve cuantas veces toco.
int sweep_move(const SweepShape *shapes, int n, float r, float *x, float *z, float dx, float dz);

// Lo mismo contra lo que solo se puede preguntar punto por punto (las obras de voxeles, solid(ctx, x, z), a la altura
// que el juego elija): avanza de a medio radio, mirando su frente a un radio (derecho y a 50 grados de cada lado). Al
// chocar, la normal sale de lo que hay alrededor del punto tocado (ocho direcciones) y sigue por la tangente; si por
// ahi tampoco pasa, se queda. Devuelve cuantas veces toco.
typedef bool (*SweepSolid)(void *ctx, float x, float z);
int sweep_move_field(SweepSolid solid, void *ctx, float r, float *x, float *z, float dx, float dz);

#endif
