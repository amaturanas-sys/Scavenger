// Los guerreros legendarios en el juego (docs/PLAN_BIBLIOTECAS_Y_MONTURA.md, fase 3; la logica, en src/sim/gente.h:
// gente_leyendas): cada uno espera junto a su fuego, en su punto del mundo, con su malla de piel de lobo o de oso y los
// colores de su imagen.
// - El hostil y el neutral son enemigos (ENEMY_LEGEND, src/game/combat_game.c) que entran al combate cuando el jugador
//   anda a LG_CERCA m de su punto, como los brutos de las tierras quemadas: el hostil pelea al verte; el neutral (EN_CALM)
//   ronda su fuego, no le hace caso a nadie y pelea si lo atacan (la escolta y los guardias no lo atacan antes).
// - Vencido (abatido), F le ofrece sumarse a la tropa: el que prefiere morir (gente_prefiere_morir) muere; el otro se
//   suma como gran guerrero (gente_leyenda_campeon) y sigue al jugador. H lo remata, como a cualquiera.
// - El amigo no pelea: espera junto a su fuego, mira al jugador que se acerca y, con Enter, se le ofrece sumarse.
// Lo hecho con cada uno (se sumo o murio) queda en la partida (GameActions.leyendas): no vuelve, ni su fuego.
#ifndef ESTEPA_LEYENDAS_GAME_H
#define ESTEPA_LEYENDAS_GAME_H

#include <stdbool.h>
#include <stddef.h>

#include "game/actions_game.h"
#include "game/combat_game.h"
#include "game/player.h"
#include "raylib.h"
#include "sim/gente.h"
#include "sim/troop.h"
#include "world/props.h"
#include "world/terrain.h"

#define LG_CERCA 140.0f  // m: a esto de su punto, el hostil y el neutral entran al combate (se van a DESPAWN_DIST, como todos)
#define LG_VIEW 160.0f   // m: hasta aca se ven su fuego y el amigo
#define LG_HABLAR 3.5f   // m: a esto se le habla al amigo (Enter)
#define LG_FUEGO 1.8f    // m: del fuego a donde espera el amigo

// Los guerreros legendarios del mundo w (gente_leyendas), armados una vez por semilla. n (si no es NULL): cuantos.
const GenteLegendario *lg_list(const World *w, int *n);
// Cada cuadro, afuera: el hostil y el neutral que no estan hechos entran al combate cerca del jugador; los que murieron
// quedan hechos; y el dialogo con el amigo.
void lg_update(GameActions *ga, Combat *cb, Troop *troop, const Player *p, const Terrain *t, char *log, size_t len);
// El fuego de los que no estan hechos y el amigo junto al suyo, cerca del jugador (la pasada de lo opaco).
void lg_draw_world(Props *props, const GameActions *ga, const Terrain *t, const Player *p, float time);
// Enter junto a un amigo: abre el dialogo (true).
bool lg_try_talk(GameActions *ga, const Troop *troop, const Terrain *t, const Player *p);
// La pista de Enter junto a un amigo («Enter: hablar con...»), o NULL.
const char *lg_talk_hint(const GameActions *ga, const Terrain *t, const Player *p);
// F junto al legendario i vencido (abatido) en at, mirando a yaw (src/game/combat_game.c): se suma a la tropa (1) o
// prefiere morir (0); -1 si la tropa no tiene lugar (sigue abatido). Lo que hizo queda en la partida.
int lg_vencido(GameActions *ga, Troop *troop, const Terrain *t, int i, Vector3 at, float yaw, char *log, size_t len);
// La malla del legendario i del mundo w (de 60 a 67), o 0 si no hay.
int lg_numero(const World *w, int i);
// --hablar leyenda[-sumar] (prueba): el jugador, frente al amigo mas cercano, hablandole; con sumar, acepta.
void lg_test_talk(GameActions *ga, Troop *troop, const Terrain *t, Player *p, bool sumarse, char *log, size_t len);
// --ir leyenda[-hostil|-neutral|-amigo]: el legendario de esa actitud (-1: cualquiera) mas cercano al campamento; su punto
// y su indice. false si no hay.
bool lg_punto(const World *w, int actitud, float *x, float *z, int *index);

#endif
