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
#include "sim/navega.h"
#include "world/props.h"
#include "world/terrain.h"

// Guarda el cuadro (el jugador y la hora del mundo) para el dibujo: se llama en ag_update.
// world_time: segundos de juego desde el amanecer (clock.h).
void bg_frame(const GameActions *ga, float world_time);

// Dibuja las naves y su gente en los embarcaderos cercanos al jugador. Dentro de BeginMode3D.
// time: reloj de la animacion. Tambien la nave mercante de cada uno (src/sim/navega.h, navega_mercante): llega remando,
// queda amarrada junto a la nave del lugar, con su gente y el mercader al timon, y se va; con el amarre helado, no viene.
void bg_draw(Props *props, const Terrain *t, float time);

// Un puerto (SITE_HARBOR) o un muelle de los que bg_draw tiene cerca, para comerciar en el (src/game/trade_game.c): donde
// se comercia (el embarcadero o la punta de tierra del muelle), su mercante y como esta ahora (la del ultimo cuadro, sin
// visible si no vino o el amarre esta helado).
typedef struct {
    int idx;                 // su entrada: la de bg_puerto_info
    bool muelle;             // un muelle (si no, un puerto)
    float x, z;              // donde se comercia
    NavegaMercante mercante; // .valido false si no tiene donde amarrar
    MercanteEstado estado;
} BgPuerto;
// El mas cercano a (x, z), a menos de r de su embarcadero o de su muelle (de la punta de tierra a la del agua).
bool bg_puerto_cerca(float x, float z, float r, BgPuerto *out);
// El de la entrada idx (la que dio bg_puerto_cerca).
bool bg_puerto_info(int idx, BgPuerto *out);

#endif
