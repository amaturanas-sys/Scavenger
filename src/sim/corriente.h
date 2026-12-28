// La corriente del agua (C puro, sin raylib): el campo de velocidad que arrastra a todo lo que vadea, nada
// o flota (docs/AGUA.md). Sale de la misma hidrologia que se ve en el shader del agua:
//  - en los rios, aguas abajo por su cauce (world_river_flow), mas rapida en lo empinado y en los arroyos,
//    y mas lenta con poca agua y en lo bajo; como mucho, CORRIENTE_MAX (1,4 m/s, como los ~1,39 m/s de Minecraft);
//  - en los lagos, el canal y el mar, una deriva leve del viento del oeste (0,11 y 0,2 m/s);
//  - un cauce seco (un charco) o helado (el hielo que aguanta) no corre: ahi no hay corriente;
//  - un punto sin agua no tiene corriente.
#ifndef ESTEPA_CORRIENTE_H
#define ESTEPA_CORRIENTE_H

#include <stdbool.h>

#include "hazards.h"
#include "world.h"

#define CORRIENTE_MAX 1.4f // m/s: la corriente mas fuerte (como mucho)

// La corriente (vx, vz) en m/s en un punto del agua: n es el agua del punto (world_water_resolve) y b el agua que
// llega a ese punto (world_water_bodies; si es NULL, la direccion del rio sale sin su punto de recorrido). s: la
// estacion. Devuelve false (y deja 0, 0) si no hay agua, si es un charco de un cauce seco o si el hielo aguanta.
bool corriente_en(const World *w, const WaterBodies *b, const WaterNow *n, const WaterSeason *s, float *vx, float *vz);

// Lo mismo en un punto del mundo, consultando el agua con la estacion que se le pasa.
bool corriente_en_punto(const World *w, float x, float z, const WaterSeason *s, float *vx, float *vz);

#endif
