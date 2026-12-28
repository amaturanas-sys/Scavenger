// La escena corta al entrar a una cueva (cualquiera sea su tipo y la hora): el jugador se para delante de la boca,
// desenfunda la espada con la derecha, enciende la antorcha con la izquierda y se acerca con cautela hasta la entrada;
// el cuadro se funde a negro para el cambio a adentro. Este modulo solo lleva los tiempos, las manos y el avance:
// el dibujo y la camara de costado viven en src/game/cave_game.c.
#ifndef ESTEPA_CAVE_CINE_H
#define ESTEPA_CAVE_CINE_H

#include <stdbool.h>

#define CAVE_CINE_START_Z (-6.8f) // m: delante de la boca, en el plano de la cueva (+z hacia adentro)
#define CAVE_CINE_END_Z (-0.9f)   // m: en el umbral
#define CAVE_CINE_SETTLE_S 0.40f  // s de pie, mirando la boca (la camara ya encuadrada)
#define CAVE_CINE_DRAW_S 0.958f   // s: lo que dura el clip desenfundar
#define CAVE_CINE_LIGHT_S 2.0f    // s: lo que dura el clip encender
#define CAVE_CINE_WALK_S 4.6f     // s: de pie a la entrada, a paso corto y cauto
#define CAVE_CINE_INTRO_S 0.35f   // s: el negro del principio se abre
#define CAVE_CINE_FADE_S 1.0f     // s: el negro del final, mientras da los ultimos pasos
#define CAVE_CINE_IN_S 0.60f      // s: el negro se abre ya adentro
#define CAVE_CINE_SWORD_AT 0.36f  // fraccion de desenfundar en que la espada pasa a la mano
#define CAVE_CINE_TORCH_AT 0.24f  // fraccion de encender en que la antorcha pasa a la mano
#define CAVE_CINE_LIGHT_AT 0.62f  // fraccion de encender en que la antorcha prende
// La camara: de costado, un poco atras y arriba del jugador, mirando hacia la boca (el angulo hacia la entrada). Mira
// CAVE_CINE_CAM_AHEAD delante de el mas CAVE_CINE_CAM_TOWARD de lo que le falta hasta el umbral: el jugador y la boca
// quedan en el cuadro (mirando solo 1,15 m delante, la boca quedaba cortada en el borde de la imagen).
#define CAVE_CINE_CAM_SIDE 6.2f
#define CAVE_CINE_CAM_BACK 0.5f
#define CAVE_CINE_CAM_AHEAD 1.15f
#define CAVE_CINE_CAM_TOWARD 0.45f
#define CAVE_CINE_CAM_H 1.85f
#define CAVE_CINE_LOOK_H 1.15f

typedef enum { CAVE_CINE_OFF, CAVE_CINE_SETTLE, CAVE_CINE_SWORD, CAVE_CINE_TORCH, CAVE_CINE_WALK, CAVE_CINE_DONE } CaveCinePhase;

typedef struct {
    CaveCinePhase phase;
    float t;     // s dentro de la fase
    float total; // s desde el principio
    float settle_s, draw_s, light_s, walk_s;
    bool sword_out; // la espada esta fuera, en la mano derecha
    bool torch_out; // la antorcha esta fuera, en la mano izquierda
    bool torch_lit; // la antorcha esta encendida
    float z;        // m: donde esta el jugador en el plano de la cueva (+z adentro)
    float fade;     // 0..1: negro sobre la escena (el del principio y el del final)
    bool done;      // se fundio a negro en la entrada: listo para cambiar a adentro
} CaveCine;

// Empieza la escena: de pie delante de la boca, con espada y antorcha guardadas. draw_s y light_s <= 0 usan los de
// serie (los de los clips del protagonista).
void cave_cine_start(CaveCine *c, float draw_s, float light_s);
// Avanza dt segundos: fases, manos, antorcha, paso hacia la entrada y negro.
void cave_cine_advance(CaveCine *c, float dt);
// El clip que le toca al cuerpo en esta fase ("idle", "desenfundar", "encender", "acechar"), o NULL.
const char *cave_cine_clip(const CaveCine *c);
// La camara de costado en el espacio de la cueva: lado (+x), atras del jugador, punto al que mira (delante y a
// que altura sobre sus pies) y altura de la camara sobre los pies. El punto al que mira se va acercando a el a medida
// que llega a la boca (CAVE_CINE_CAM_TOWARD).
void cave_cine_camera(const CaveCine *c, float *side, float *back, float *ahead, float *height, float *look_h);
// Salta lo que falta de la escena (Esc, Enter, F o un toque): pasa al negro del final, con la espada y la antorcha
// encendida ya en las manos y los ultimos pasos hasta el umbral (CAVE_CINE_FADE_S). Si el negro ya cae, nada.
void cave_cine_skip(CaveCine *c);

#endif
