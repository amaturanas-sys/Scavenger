#ifndef ESTEPA_POSE_H
#define ESTEPA_POSE_H

#include <stdbool.h>

// Las poses de un esqueleto, para mezclarlas (docs/PLAN_MOTOR_PRESTADO.md, paso 2: las ideas de ozz-animation, en C):
// entre dos cuadros vecinos de un clip y, al cambiar de clip, del anterior al nuevo en POSE_FADE segundos. Cada hueso,
// como en raylib (ModelAnimation.framePoses: el espacio del modelo, cada uno con la suma de sus padres).

// Lo que se funden dos clips al cambiar de uno a otro (s).
#define POSE_FADE 0.2f

// Un hueso: como el Transform de raylib (la traslacion, la rotacion x, y, z, w y la escala), con la misma forma.
typedef struct {
    float t[3], q[4], s[3];
} PoseXf;

// La mezcla de dos poses a y b del mismo esqueleto a k [0, 1] (0: a; 1: b), en out (otro arreglo). Cada hueso se
// mezcla desde su padre (parent[i]: su indice, o -1 si es la raiz; los padres antes que los hijos, como en raylib): el
// giro, por slerp; la traslacion y la escala, en linea. Asi los huesos no se acortan en medio de la mezcla. Un hueso
// sin padre (o con el padre despues) se mezcla tal cual, en el espacio del modelo.
void pose_blend(const int *parent, int n, const PoseXf *a, const PoseXf *b, float k, PoseXf *out);

// Los dos cuadros vecinos de un clip de frames cuadros (a fps) a los t segundos, y cuanto va del primero al segundo
// (frac, [0, 1)). loops: el clip se repite (del ultimo vuelve al primero); si no, queda quieto en el ultimo.
void pose_frames(int frames, float fps, float t, bool loops, int *f0, int *f1, float *frac);

// Cuanto va del clip nuevo since segundos despues del cambio, con un fundido de fade s: de 0 a 1, suave al empezar y
// al terminar. 1 si fade <= 0 o ya paso.
float pose_fade(float since, float fade);

#endif
