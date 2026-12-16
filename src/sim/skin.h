#ifndef ESTEPA_SKIN_H
#define ESTEPA_SKIN_H

#include <stdbool.h>

// La piel en la CPU (docs/PLAN_MOTOR_PRESTADO.md, paso 3): cada vertice movido por sus huesos (hasta cuatro, con sus
// pesos), con la cuenta de UpdateModelAnimation de raylib 5.5, pero sin repetir lo repetido. Cada matriz de hueso son
// 16 floats, como el Matrix de raylib (m0, m4, m8, m12, m1, m5, m9, m13, m2, m6, m10, m14, m3, m7, m11, m15).
// La normal va solo girada (raylib la mueve tambien con la traslacion del hueso) y normalizada.

// El mapa de una malla: sus posiciones unicas (la posicion, los huesos y los pesos) y sus pares posicion-normal unicos,
// como el remapeo de vertices de meshoptimizer (meshopt_generateVertexRemap). En las mallas cara por cara (sin indices)
// cada posicion se repite unas seis veces, una por cara, con el color de cada cara.
typedef struct {
    int vertices;             // los de la malla
    int npos, nnor;           // las posiciones unicas y los pares posicion-normal unicos (nnor 0: sin normales)
    unsigned short *pos_of;   // la posicion de cada vertice
    unsigned short *nor_of;   // su normal
    unsigned short *nor_pos;  // la posicion de cada normal (de ella salen sus huesos)
    float *pos, *nor;         // en reposo
    unsigned char *ids;       // los cuatro huesos de cada posicion
    float *weights;           // y sus pesos
    float *pos_now, *nor_now; // movidas, en cada piel
} SkinMap;

// Arma el mapa de los n vertices de una malla (hasta 65535; normals puede ser NULL). Pide memoria: una vez, al cargar,
// no en cada cuadro. false si no pudo; el mapa queda vacio.
bool skin_map_build(SkinMap *s, int n, const float *vertices, const float *normals, const unsigned char *ids,
                    const float *weights);
void skin_map_free(SkinMap *s);

// La piel con el mapa y las matrices de los huesos (bones): las posiciones en out_pos (3 por vertice) y, si out_nor no
// es NULL y el mapa tiene normales, las normales en out_nor. Devuelve cuanto se movio (posiciones y normales unicas).
int skin_map_apply(const SkinMap *s, const float *bones, float *out_pos, float *out_nor);

// La misma piel, vertice por vertice (sin mapa). normals y out_nor pueden ser NULL.
int skin_apply(int n, const float *bones, const float *vertices, const float *normals, const unsigned char *ids,
               const float *weights, float *out_pos, float *out_nor);

#endif
