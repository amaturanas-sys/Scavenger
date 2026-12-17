#ifndef ESTEPA_IK_H
#define ESTEPA_IK_H

#include <stdbool.h>

#include "sim/pose.h"

// Lo que se le hace a la pose despues del clip (docs/PLAN_MOTOR_PRESTADO.md, paso 9), en C y sin raylib:
// - los pies que pisan el suelo desparejo: la IK de dos huesos de ozz-animation (IKTwoBoneJob);
// - las colas con resorte: los huesos con resorte de WickedEngine (spring bones), que siguen al clip con retraso.
// Las poses, como en pose.h: cada hueso en el espacio del modelo (su lugar y su giro, x, y, z, w).

// Gira el hueso b y los suyos (hijos, nietos...: parent[i], con los padres antes que los hijos) q alrededor del punto o:
// sus lugares y sus giros.
void pose_turn_branch(const int *parent, int n, PoseXf *pose, int b, const float o[3], const float q[4]);
// Corre el hueso b y los suyos d (bajar la pelvis: el cuerpo entero, sin la raiz).
void pose_move_branch(const int *parent, int n, PoseXf *pose, int b, const float d[3]);

// La IK de dos huesos: la cadera h, la rodilla k, el pie f y la meta t del pie. Devuelve los dos giros que lo llevan:
// knee (de la rodilla y lo de abajo, alrededor de k; primero) y hip (de toda la pierna, alrededor de h; despues). La
// rodilla se dobla en el plano en que ya estaba (si estaba derecha, hacia pole). Si la meta queda lejos, la pierna se
// estira hacia ella; si queda mas cerca de lo que la pierna se dobla, lo mas doblada posible. false si un hueso mide 0.
bool ik_two_bone(const float h[3], const float k[3], const float f[3], const float t[3], const float pole[3], float knee[4],
                 float hip[4]);

// Una pierna en la pose: los huesos del muslo, la pantorrilla y el pie (los de abajo, los dedos, siguen al pie). Lleva
// el pie a f + lift (lift: en el espacio del modelo) con ik_two_bone, y le devuelve al pie el giro que traia del clip:
// la planta no se tuerce. false si no pudo (la pose queda como estaba).
bool ik_leg(const int *parent, int n, PoseXf *pose, int thigh, int calf, int foot, const float lift[3], const float pole[3]);

// Una cadena con resorte (una cola): sus SPRING_JOINTS lugares a lo sumo, en el mundo. j[0] es la raiz (va pegada al
// cuerpo); de ahi para abajo, cada punta busca donde la pone el clip (con el largo de su hueso, desde la punta de
// arriba ya movida), con su resorte, su freno y la gravedad. Nada se pide: el estado va en el struct.
#define SPRING_JOINTS 8
typedef struct {
    float p[SPRING_JOINTS][3], v[SPRING_JOINTS][3];
    int n;
    bool ok;
} SpringChain;

// Un paso de dt segundos con los lugares del clip anim (n, de la raiz a la punta): en s->p quedan los del resorte.
// stiffness: lo que tira hacia el clip (1/s^2); damping: el freno (1/s); gravity: lo que cuelga (m/s^2, hacia -y). La
// primera vez, un salto de mas de 2 m de la raiz o un dt de mas de 0,25 s: arranca donde dice el clip.
void spring_chain_step(SpringChain *s, const float (*anim)[3], int n, float dt, float stiffness, float damping, float gravity);

#endif
