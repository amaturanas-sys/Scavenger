// La flotacion de los cuerpos rigidos en el agua (C puro, sin raylib): hace flotar las naves y lo que se apoye en
// el agua (docs/AGUA.md, la fisica del agua). Un cuerpo flotante (Flota) es una caja de largo, manga y alto
// conocidos y con su masa. Su empuje sale de FLOTA_MARCAS marcas, las cuatro esquinas de su planta:
//  - cada marca sumergida empuja hacia arriba (Arquimedes: densidad del agua x g x el area de la marca x lo que
//    se hunde, como mucho su alto);
//  - las marcas de proa y popa dan el cabeceo; las de estribor y babor, la escora;
//  - el agua la frena (amortiguacion lineal, una fraccion de la critica) y la corriente la arrastra (vx, vz);
//  - cuando queda quieta (sin velocidad y sin cambiar de postura, FLOTA_REPOSO s seguidos) se duerme (dormido):
//    no gasta nada hasta que la superficie cambia (FLOTA_DESPIERTO m), y despierta sola.
// Integracion por pasos de a lo sumo FLOTA_PASO s, en arreglos fijos y sin memoria dinamica. Se prueba en
// tests/test_main.c (test_buoyancy_equilibrium).
#ifndef ESTEPA_FLOTACION_H
#define ESTEPA_FLOTACION_H

#include <stdbool.h>

#define FLOTA_MARCAS 4           // marcas de la planta: las cuatro esquinas
#define FLOTA_PASO 0.01f         // s: paso maximo de integracion
#define FLOTA_RHO 1000.0f        // kg/m3: la del agua
#define FLOTA_G 9.81f            // m/s2
#define FLOTA_AMORTIGUACION 0.7f // fraccion del amortiguamiento critico vertical (y relativo en el giro)
#define FLOTA_VEL_QUIETO 0.01f   // m/s: por debajo, quieta
#define FLOTA_ANG_QUIETO 0.01f   // rad/s: por debajo, sin girar
#define FLOTA_DESPIERTO 0.02f    // m: cambio de la superficie en el centro que la despierta
#define FLOTA_REPOSO 0.5f        // s quieta seguida para dormirse

// Superficie del agua en (x, z), en m: la de la estacion, mas las olas que se quieran (como las del shader).
typedef float (*FlotaAguaFn)(const void *ud, float x, float z);

typedef struct {
    float x, z;               // centro de la planta (m)
    float y;                  // la base de la quilla en el centro (m)
    float vy;                 // m/s
    float cabeceo;            // rad: la proa arriba (positivo)
    float escora;             // rad: estribor abajo (positivo)
    float vcab, vesc;         // rad/s
    float yaw;                // rumbo: la proa hacia (sin yaw, cos yaw)
    float largo, manga, alto; // m: eslora, manga y puntal (de la quilla a la cubierta)
    float masa;               // kg
    float calado;             // m: lo que se hunde en reposo (masa / (rho * largo * manga))
    float y_agua;             // m: la superficie en el centro la ultima vez (para despertar)
    float reposo;             // s quieta seguida
    bool dormido;
} Flota;

// Una caja que flota: largo, manga y alto (m) y masa (kg); yaw, su rumbo; x, z, su centro; y, su quilla (la base).
void flota_init(Flota *f, float x, float z, float y, float yaw, float largo, float manga, float alto, float masa);

// Donde queda la quilla a lo largo del cuerpo: x local (hacia la proa) y z local (hacia estribor) -> y del mundo.
float flota_altura(const Flota *f, float lx, float lz);

// Despierta el cuerpo (lo movio algo, o lo pidio quien lo dibuja).
void flota_despertar(Flota *f);

// Un paso de dt (s) con la superficie agua(ud, x, z) y la corriente (vx, vz) en m/s. Devuelve true si se movio.
bool flota_paso(Flota *f, FlotaAguaFn agua, const void *ud, float vx, float vz, float dt);

// Las olas chicas de la superficie (m): las mismas que mueven el agua en el shader (0,035 en lagos y rios; 0,10 en
// el mar), para que una nave se meza con ellas. time: el reloj de la animacion (s).
float flota_ola(float x, float z, float time, float amp);

#endif
