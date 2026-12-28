// Lo que hay en un naufragio (v0.27.0, docs/MUNDO.md, «Los naufragios»): sus esqueletos (los restos, tendidos con las
// posturas de los caidos de las tierras quemadas: quemada_postura, src/sim/quemadas.h) y su botin, del azar de cada uno
// (Wreck.seed, src/sim/world.h). Los restos tambien quedan en las ruinas (restos_en_sitio) y entre los caidos de las
// tierras quemadas (quemada_cuerpo_esqueleto).
#ifndef ESTEPA_NAUFRAGIOS_H
#define ESTEPA_NAUFRAGIOS_H

#include <stdbool.h>
#include <stdint.h>

#include "caves.h"    // CaveLoot: una cosa del botin y cuantas
#include "quemadas.h" // QuemadaPostura: las posturas de los caidos
#include "world.h"

#define NAUFRAGIO_RESTOS 3     // hasta cuantos esqueletos junto a un naufragio
#define NAUFRAGIO_BOTIN 8      // hasta cuantas cosas en su botin
#define NAUFRAGIO_ALCANCE 4.5f // m: a esto del naufragio se lo registra con F
#define RESTOS_SITIO 6         // hasta cuantos esqueletos en una ruina
#define ESQUELETO_ID "personaje.restos.esqueleto"
#define RESTOS_POSTURAS 7      // las posturas de los restos (restos_postura): las tendidas del todo

// Las posturas de los restos (v0.27.1): las seis tendidas de las referencias del usuario (arte/fuentes/restos;
// tools/modelos/posturas.py) y la del morir, boca abajo. En este orden: boca arriba abierto, de costado encogido,
// estirandose boca abajo, boca abajo abierto (las cuatro de las cuevas: CaveDecor.variant), boca arriba con una rodilla
// levantada, con un brazo sobre la cabeza, y el morir. Las demas posturas de los caidos (a media caida o de rodillas) no
// son de un esqueleto: cualquier numero pasa a una de estas.
const QuemadaPostura *restos_postura(int postura);
// Las sentadas contra algo, sin azar (donde hay en que apoyarse): recostado, contra un madero o una pared, con las piernas
// estiradas; y encogido, con las rodillas recogidas (el preso de una celda: cave_cell_remains). El origen del clip, en lo
// de mas atras de la espalda; el cuerpo, hacia su frente (+X del modelo).
typedef enum { RESTOS_SENTADO, RESTOS_ENCOGIDO, RESTOS_SENTADAS } RestosSentada;
const QuemadaPostura *restos_sentada(RestosSentada s);

// Un resto: un esqueleto tendido en el suelo, en seco, en una de las posturas de los restos (0..RESTOS_POSTURAS-1).
typedef struct {
    float x, z, yaw;
    int postura;
} Resto;

// La pieza de un naufragio (utileria.naufragio.*) y la pila de anforas que a veces la acompaña: la carga desparramada,
// junto al pecio y al casco, a un extremo y del lado de la tierra, en seco. false si no lleva.
const char *naufragio_pieza_id(WreckKind k);
bool naufragio_anforas(const World *w, const Wreck *wr, float *x, float *z, float *yaw);
// Los esqueletos de un naufragio: de 0 a NAUFRAGIO_RESTOS (uno de cada diez, ninguno; uno de cada cinco, los tres), a unos
// metros de la pieza, del lado de la tierra y en seco con el agua alta. Devuelve cuantos.
int naufragio_restos(const World *w, const Wreck *wr, Resto *out, int max);
// El botin, en este orden: la plata; el cobre de los lingotes (el pecio, siempre) o, en lo demas, a veces cobre, estaño
// o bronce; una gema del agua (perlas y coral en el mar; ambar en lo demas), a veces; una joya (de bronce, plata u oro),
// a veces; y, si hay esqueletos, a veces el casco y la espada de bronce de uno. Hasta max cosas; devuelve cuantas.
int naufragio_botin(const World *w, const Wreck *wr, CaveLoot *out, int max);

// Los restos de una ruina, en seco y sin nada encima, del azar del mundo y del lugar (0 en los demas lugares): en la
// fortaleza derruida, de 3 a 6, en el patio y al pie de los muros, por fuera (los caidos del asedio), donde no hay piezas;
// en la ciudad enterrada, 2 a 4, afuera (la arena tapa sus calles); en el kurgan, 1 o 2, afuera del anillo de piedras; y en
// el asentamiento antiguo, 2 a 4, en sus cuartos, su patio y sus calles, lejos de los muros de su planta.
int restos_en_sitio(const World *w, int sitio, Resto *out, int max);
// ¿El caido i de una tierra quemada (QCOSA_CUERPO) es un esqueleto (uno de cada cuatro), en vez de un soldado de la gente?
// semilla: la del mundo y la de la mancha (el juego: w->seed ^ sitio * 2654435761u, src/game/quemadas_game.c).
bool quemada_cuerpo_esqueleto(uint32_t semilla, int i);

#endif
