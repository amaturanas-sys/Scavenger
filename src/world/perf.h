#ifndef ESTEPA_PERF_H
#define ESTEPA_PERF_H

// Lo que tarda cada parte del cuadro en la CPU (docs/PLAN_MOTOR_PRESTADO.md, paso 3): el panel de Ctrl+D muestra el
// promedio de cada medio segundo, y --perf imprime al terminar la captura el de todo lo medido desde perf_restart. No
// espera a la GPU: mide lo que cuesta armar y mandar el dibujo, no lo que tarda la GPU en dibujarlo.
typedef enum {
    PERF_SIM,    // la entrada y la simulacion, antes de dibujar
    PERF_GROUND, // el suelo
    PERF_TREES,  // los arboles
    PERF_DECOR,  // el decorado y el campamento
    PERF_GRASS,  // la hierba
    PERF_PEOPLE, // el jugador, la tropa, los enemigos, los del campamento y las caravanas
    PERF_PLACES, // los lugares del mundo: ciudades y aldeas (con su gente), tribus, estructuras y guaridas
    PERF_FAUNA,  // los animales
    PERF_WATER,  // el agua y las cascadas
    PERF_CAVE,   // lo de adentro de una cueva
    PERF_SKIN,   // la piel de lo animado (va dentro de la gente, los lugares, la fauna y la cueva)
    PERF_DRAW,   // todo el dibujo, con el cielo, los efectos y la interfaz
    PERF_PARTS
} PerfPart;

// Una parte empieza y termina (cada una con su reloj: pueden ir una dentro de otra, no dentro de si misma).
void perf_begin(PerfPart p);
void perf_end(PerfPart p);
// Una piel calculada (dentro de PERF_SKIN): sus vertices y lo que se calculo de ellos (src/world/props.c, skin_mesh).
void perf_skin(int vertices, int moved);
// Una piel que no se rehizo: la guardada de alguien lejos (props_frame, src/world/props.h).
void perf_skin_kept(void);
// Al terminar cada cuadro.
void perf_frame(void);
// El promedio de perf_total, desde aca (despues de cargar).
void perf_restart(void);

typedef struct {
    float ms[PERF_PARTS]; // por cuadro
    float skins;          // pieles por cuadro
    float vertices;       // sus vertices por cuadro
    float moved;          // lo que se calculo de ellos (posiciones y normales unicas)
    float kept;           // las pieles guardadas que se dibujaron sin rehacerlas, por cuadro
    int frames;
} PerfStats;
PerfStats perf_recent(void); // el ultimo medio segundo
PerfStats perf_total(void);  // desde perf_restart
const char *perf_name(PerfPart p); // en español, para el registro (--perf)

#endif
