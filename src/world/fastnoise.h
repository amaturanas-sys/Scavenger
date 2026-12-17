// El ruido de lo que se ve, con FastNoise Lite 1.1.1 (third_party/fastnoise; MIT, Jordan Peck): OpenSimplex2, fbm y la
// deformacion del dominio (docs/PLAN_MOTOR_PRESTADO.md, paso 7). Lo usan las manchas grandes del suelo, la roca, el musgo
// y los charcos de las cuevas, y los frentes de nubes.
//
// No es el ruido de las reglas: lo que se guarda o decide algo (la altura del mundo, la flora, los lugares) sigue con
// src/sim/noise.c, que da el mismo numero en todas las plataformas; FastNoise Lite no lo promete (la coma flotante). Y no
// se repite en mosaico: las texturas de 128 px de las cuevas siguen con su ruido periodico (cave_look.c). Lo que da una
// vuelta, como la pared de una sala, se muestrea en su lugar del espacio (3D): ahi empalma solo.
#ifndef ESTEPA_FASTNOISE_H
#define ESTEPA_FASTNOISE_H

#include "FastNoiseLite.h"

// Manchas que se tuercen: OpenSimplex2 en fbm (octaves octavas; la primera, de freq ciclos por metro), muestreado
// despues de correr el lugar con la deformacion del dominio (hasta warp metros, en ondas de warp_freq ciclos por metro).
// Sin deformar (warp 0), manchas redondas.
typedef struct {
    fnl_state patches, warp;
    bool warped;
} FnPatches;

FnPatches fn_patches(int seed, float freq, int octaves, float warp, float warp_freq);
// De -1 a 1 (en la practica, casi siempre entre -0,7 y 0,7), en el plano (x, z) o en el espacio.
float fn_patches2(const FnPatches *n, float x, float z);
float fn_patches3(const FnPatches *n, float x, float y, float z);

#endif
