// Los botes y la gente que navega (dibujo): un bote en cada embarcadero de la costa (los muelles del
// decorado y los sitios SITE_HARBOR) y pescadores que salen al arrecife, al lago o al canal.
// La logica esta en src/sim/navega.h; esto solo la dibuja dentro del mundo (shape_box/shape_solid y
// el cuerpo de src/world/body_draw.h, como el resto de la gente y las piezas).
#ifndef ESTEPA_BOTES_GAME_H
#define ESTEPA_BOTES_GAME_H

#include "game/actions_game.h"
#include "game/player.h"
#include "world/terrain.h"

// Dibuja los botes y los pescadores de los embarcaderos cercanos al jugador. Dentro de BeginMode3D.
// time: reloj de la animacion; world_time: segundos de juego desde el amanecer (clock.h).
void bg_draw_world(const GameActions *ga, const Terrain *t, const Player *p, float time, float world_time);

#endif
