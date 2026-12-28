// Los naufragios y los restos en el juego (docs/MUNDO.md, «Los naufragios»; la logica, en src/sim/naufragios.h): cada
// naufragio del mundo (World.wrecks), con su pieza apoyada en la pendiente de la orilla, su pila de anforas y sus esqueletos
// tendidos; los esqueletos de las ruinas (restos_en_sitio); y F junto a un naufragio sin registrar, que toma su botin y lo
// deja registrado en la partida (GameActions.naufragios). Los esqueletos de las tierras quemadas los pone
// src/game/quemadas_game.c con ng_draw_esqueleto.
#ifndef ESTEPA_NAUFRAGIOS_GAME_H
#define ESTEPA_NAUFRAGIOS_GAME_H

#include <stdbool.h>
#include <stddef.h>

#include "game/actions_game.h"
#include "game/player.h"
#include "raylib.h"
#include "sim/memory_map.h"
#include "sim/naufragios.h"
#include "world/props.h"
#include "world/terrain.h"

#define NG_VIEW 320.0f        // m: hasta aca se ve la pieza de un naufragio (y su pila de anforas)
#define NG_RESTOS_VIEW 90.0f  // m: y los esqueletos (los de las ruinas tambien), como los caidos de las tierras quemadas
#define NG_HUNDIR 0.25f       // m: lo que la pieza entra en la arena (que no flote donde la orilla no es pareja)
#define NG_INCLINA_MAX 0.26f  // rad: lo que mas se inclina la pieza con la pendiente de la orilla (15 grados)
#define NG_DESCUBRE 45.0f     // m: a esto se ve un naufragio y se lo marca en el mapa (M)

// Dibuja los naufragios cercanos a eye (la pieza, sus anforas y sus esqueletos) y los esqueletos de las ruinas cercanas.
void ng_draw_world(Props *props, const Terrain *t, Vector3 eye);
// Un esqueleto (ESQUELETO_ID) tendido en (x, y, z) con la postura postura de los caidos tendidos (de RESTOS_POSTURAS: las
// demas pasan a una de ellas): el suelo en y.
// false si su modelo no esta (quien llama dibuja otra cosa).
bool ng_draw_esqueleto(Props *props, float x, float y, float z, float yaw, int postura);
// Como ng_draw_esqueleto, pero con el medio del cuerpo (entre la cabeza y los pies) en (x, z) y la cabeza hacia yaw vista
// desde los pies (como el yaw del mundo: (sin yaw, cos yaw)): para tenderlo donde cabe (en una celda, a lo largo de la pared).
bool ng_draw_esqueleto_tendido(Props *props, float x, float y, float z, float yaw, int postura);
// Un esqueleto sentado contra algo (restos_sentada): lo de mas atras de su espalda en (x, z), apoyado ahi, y mirando hacia
// yaw (como el yaw del mundo: (sin yaw, cos yaw)). false si su modelo no esta.
bool ng_draw_esqueleto_sentado(Props *props, float x, float y, float z, float yaw, RestosSentada s);
// F: junto a un naufragio sin registrar (a NAUFRAGIO_ALCANCE de su pieza), su botin va a lo que se lleva (lo que no cabe
// queda en una bolsa a tus pies) y queda registrado en la partida. false si no hay ninguno al alcance.
bool ng_try_search(GameActions *ga, const Props *props, const Terrain *t, const Player *p, char *log, size_t len);
// Cada cuadro: el naufragio que el jugador ve por primera vez (a NG_DESCUBRE) queda marcado en su mapa (M).
void ng_update(const Terrain *t, const Player *p, MemoryMap *mem, char *log, size_t len);
// Abajo, junto a un naufragio sin registrar, lo que hace F.
void ng_draw_hud(const GameActions *ga, const Terrain *t, const Player *p, int w, int h);

#endif
