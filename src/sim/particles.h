#ifndef ESTEPA_PARTICLES_H
#define ESTEPA_PARTICLES_H

#include <stdbool.h>
#include <stdint.h>

// Las particulas por datos (docs/PLAN_MOTOR_PRESTADO.md, paso 5: la idea de Effekseer). Cada efecto es una fila de
// assets/efectos.tsv: cuantas nacen, de donde, a que velocidad, y su color y su tamaño al nacer y al morir. Este nucleo
// las mueve sin dibujarlas, en un arreglo fijo (sin memoria por cuadro); el dibujo va aparte (src/game/fx_game.c).

#define FX_MAX 512  // las vivas a la vez: las que no caben, no nacen
#define FX_KINDS 16 // los efectos de la tabla
#define FX_NAME 24

typedef struct {
    char name[FX_NAME];
    int count;                          // cuantas nacen en cada disparo
    float life, life_var;               // s: cuanto vive cada una (mas o menos life_var)
    float speed, speed_var;             // m/s al nacer
    float spread;                       // rad: cuanto se abren alrededor de la direccion (0: un chorro; pi: todas)
    float lift;                         // m/s hacia arriba, sumado al nacer
    float gravity;                      // m/s2: positiva, caen; negativa, suben (el polvo, el humo)
    float drag;                         // 1/s: lo que las frena el aire
    float size0, size1;                 // m: al nacer y al morir
    unsigned char color0[4], color1[4]; // RGBA al nacer y al morir
    float radius;                       // m: nacen en una esfera de este radio alrededor del punto
    bool sticks;                        // al tocar el suelo se quedan ahi (la sangre); si no, se deslizan sobre el
    float trail;                        // s: se estiran hacia atras lo que recorren en ese tiempo (las chispas); 0, redondas
    float sway;                         // m/s: el vaiven de lado a lado al caer (las hojas); 0, derechas
    float fade;                         // (0, 1]: la parte final de la vida en la que se apagan (1: de a poco, toda la vida)
} FxDef;

typedef struct {
    float x, y, z, vx, vy, vz;
    float floor; // la altura del suelo donde caen (cerca de donde nacio, o donde las lleva el viento)
    float age, life;
    float phase; // la del vaiven: cada una a su ritmo
    unsigned char kind;
    bool landed;
} FxParticle;

typedef struct {
    FxDef def[FX_KINDS];
    int kinds;
    FxParticle p[FX_MAX];
    int count;
    uint32_t seed;
    float wind_x, wind_z; // m/s: el aire las frena hacia esta velocidad (fx_set_wind; 0, el aire quieto)
} FxSystem;

void fx_init(FxSystem *fx, uint32_t seed);
// El viento: el freno del aire las lleva hacia su velocidad (m/s, en la planta), mas a las que frena mas (las hojas, el
// polvo) que a las pesadas (la sangre).
void fx_set_wind(FxSystem *fx, float wx, float wz);
// Lee la tabla (el texto de assets/efectos.tsv): una fila por efecto, con sus 19 columnas separadas por tabuladores
// (las del encabezado de la tabla); # empieza un comentario. Devuelve cuantos efectos leyo, o -(la linea) del primer
// error.
int fx_parse(FxSystem *fx, const char *text);
// El efecto que se llama name, o -1.
int fx_find(const FxSystem *fx, const char *name);
// Un disparo del efecto kind en (x, y, z), hacia (dx, dy, dz) (no hace falta que sea unitaria; cero: hacia arriba), con
// el suelo a la altura floor. Devuelve cuantas nacieron.
int fx_emit(FxSystem *fx, int kind, float x, float y, float z, float dx, float dy, float dz, float floor);
// Las mueve dt segundos (la gravedad, el freno del aire con su viento, el vaiven y el suelo); las que cumplen su vida se
// van.
void fx_update(FxSystem *fx, float dt);
// Como se ve ahora una particula: su tamaño y su color, de los de nacer a los de morir (lo transparente, en la parte final
// de su vida que dice fade).
void fx_look(const FxSystem *fx, const FxParticle *p, float *size, unsigned char rgba[4]);

#endif
