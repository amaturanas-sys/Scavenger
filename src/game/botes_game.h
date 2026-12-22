// Los botes y la gente que navega (dibujo): una nave en cada embarcadero de la costa (los muelles del
// decorado y los sitios SITE_HARBOR), con sus remeros en dos filas y el pescador al timon, que salen al
// arrecife, al lago o al canal. La logica esta en src/sim/navega.h; esto solo la dibuja dentro del mundo:
// la nave de su lugar (NaveForma), los remeros (la persona GENTE_REMERO, con remar_der o remar_izq segun su
// lado y el remo en las manos) y el pescador, una persona de la gente. Sin modelos, el bote de cajas
// (shape_box/shape_solid) y el cuerpo de src/world/body_draw.h.
#ifndef ESTEPA_BOTES_GAME_H
#define ESTEPA_BOTES_GAME_H

#include "game/actions_game.h"
#include "game/player.h"
#include "world/props.h"
#include "world/terrain.h"

// Guarda el cuadro (el jugador y la hora del mundo) para el dibujo: se llama en ag_update.
// world_time: segundos de juego desde el amanecer (clock.h).
void bg_frame(const GameActions *ga, float world_time);

// Dibuja las naves y su gente en los embarcaderos cercanos al jugador. Dentro de BeginMode3D.
// time: reloj de la animacion.
void bg_draw(Props *props, const Terrain *t, float time);

#endif
