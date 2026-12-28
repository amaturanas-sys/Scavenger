// El interior de las cuevas (docs/PLAN_TACTICO_Y_CUEVAS.md, B1 a B3, y docs/PLAN_CUEVAS_GRANDES.md; la planta y las
// reglas, en src/sim/caves.h).
//
// Junto a la boca, F explora: la cueva se carga aparte (src/game/cave_scene.c arma su roca, su decorado y sus modelos;
// src/game/cave_props.c dibuja lo de adentro) y se entra; se sale caminando por la boca, y la escena se libera. El
// interior es un espacio aparte, en las coordenadas de la cueva, con su camara, su oscuridad y su luz (las antorchas y
// la fogata encendidas, la boca de dia y la antorcha del jugador). Mientras tanto el mundo de afuera se detiene (el
// combate, la fauna, los peligros, los desastres) y no se dibuja; el reloj, las necesidades, el inventario, la barra
// rapida y la antorcha siguen, y el frio, con el aire de la cueva (cv_air: la roca abriga, D7). Para el mundo, el jugador queda en la boca: alli se guarda la partida y alli aparece al
// cargarla.
//
// Adentro, F: tomar lo que se lleva (cofres, anforas, armas, botin, vetas, huesos, nidos), mirar las pinturas,
// encender las antorchas apagadas con la propia y liberar a los prisioneros (se unen a la tribu o te traicionan).
// Lo hecho queda en GameActions.cave_done, que se guarda. Las cuevas habitadas tienen guardias: salen a la boca una
// vez por dia, al acercarte, y mientras sigan en pie junto a la boca no te dejan entrar.
//
// Adentro se pelea (D8, docs/PLAN_CUEVAS_GRANDES.md): los que viven alli (cave_dwellers: la fiera de la guarida, que
// duerme hasta que la despiertan la antorcha, el ruido o un golpe; o los forajidos, la tribu o la guardia del imperio)
// pelean con el combate de siempre, que corre en las coordenadas de la cueva (cb_cave_enter); a muerte, o hasta que el
// renombre del jugador los hace huir malheridos hacia la boca. Los muertos no vuelven y los idos vuelven al dia siguiente
// (GameActions.cave_dead y cave_fled); lo que sueltan queda en bolsas que F recoge (se pierden al salir).
//
// Las trampas (D9): en los pasillos del imperio y de las abandonadas, las placas de cave_traps. Se ven con la antorcha
// encendida; pisarla dispara los dardos (un corte que sangra un poco) y F, delante, la traba con una piedra. Como quedo
// cada una, en GameActions.cave_traps, que se guarda.
//
// Los escondites (D10): en las abandonadas, las del imperio y las de los forajidos, la pared falsa de cave_hideout. Con la
// antorcha se ve su grieta (y la llama se inclina hacia ella); F la golpea (suena hueca) y, otra vez, la rompe: lo del nicho
// pasa a lo que se lleva y el trozo de mapa marca un lugar en el mapa de memoria (cv_set_memory). Abierto, en
// GameActions.cave_hideouts, que se guarda.
#ifndef ESTEPA_CAVE_GAME_H
#define ESTEPA_CAVE_GAME_H

#include <stdbool.h>
#include <stddef.h>

#include "game/actions_game.h"
#include "game/combat_game.h"
#include "game/player.h"
#include "raylib.h"
#include "sim/memory_map.h"
#include "sim/troop.h"
#include "world/props.h"
#include "world/terrain.h"

bool cv_inside(void);
// El agua que tiene delante el jugador adentro (D6; CaveWater de src/sim/caves.h: la de una fuente, la quieta o ninguna).
int cv_water(void);
// El aire donde esta el jugador adentro (D7, cave_temperature de src/sim/caves.h, desde outside, el de afuera en la boca)
// y en fire el calor de la llama mas cercana; afuera, outside y 0.
float cv_air(float outside, float *fire);
int cv_cave(void); // la cueva en la que esta (indice de World.caves), o -1
// La altura del piso de la cueva en (x, z) (cave_floor): false si alli no hay piso o si no esta adentro. Los pies de los
// que caminan adentro pisan con el (props_set_ground).
bool cv_floor(float x, float z, float *y);
// El jugador de adentro, para el combate (src/game/combat_game.c: adentro, cb_update corre con el, D8), o NULL afuera.
Player *cv_player_mut(void);
// Lo que sueltan los de adentro (D8: el botin de un muerto, el arma o el escudo que se le arranca, la lanza arrojada): una
// bolsa en el suelo de la cueva, en at (la de al lado, si hay); F la recoge (lo que no cabe se queda en ella). No se
// guarda: lo que no se recogio se pierde al salir. false afuera o sin lugar.
bool cv_drop_loot(Vector3 at, const LootItem *items, int n);
// El jugador adentro (su pos, en coordenadas de la cueva: las de su camara y sus fuegos), o NULL afuera.
const Player *cv_player(void);
// Explorar: entre que se pulso F en la boca y que la escena quedo armada (un cuadro con «Explorando...»).
bool cv_loading(void);
// La pantalla de la carga (en lugar del mundo, mientras cv_loading).
void cv_draw_loading(const Terrain *t, int w, int h);
// La escena de la entrada (src/sim/cave_cine.h): delante de la boca, de costado y algo inclinada hacia ella, el
// jugador desenfunda la espada, enciende la antorcha, se acerca con cautela y el cuadro se funde a negro para entrar.
bool cv_cutscene_active(void);
// Salta lo que falta de la escena: el negro del final cae y se entra (Esc, Enter, F, un clic o un toque).
void cv_cutscene_skip(void);
// Hay que tapar el mundo con el negro de la escena (la entrada, o el fade-in ya adentro): el HUD no se dibuja.
bool cv_cutscene_transition(void);
// La camara de la escena (de costado, mirando a la entrada), mientras cv_cutscene_active.
void cv_cutscene_camera(Camera3D *cam);
// El negro de la escena y el fade-in de adentro, encima de todo; mientras se ve la escena, como saltarla (touch: con un
// toque, en Android; si no, con Esc, Enter o F).
void cv_draw_transition(int w, int h, bool touch);
// Si en este cuadro F fue para explorar (src/game/actions_game.c no la usa para otra cosa).
bool cv_claimed_interact(void);

// Al cargar una partida o empezar otra: afuera, con la luz de siempre.
void cv_reset(void);
// El mapa de memoria del jugador (src/sim/memory_map.h), donde el trozo de mapa de un escondite marca su lugar (D10). Una
// vez, al empezar.
void cv_set_memory(MemoryMap *m);
// Cada cuadro, despues de player_update (afuera) o en su lugar (adentro). Afuera: los guardias de las cuevas
// habitadas cercanas y, en la boca, F para explorar. Adentro: moverse, F, el dialogo con un prisionero y salir.
// cam_yaw: el de la camara (al entrar mira adentro; al salir, afuera).
void cv_update(GameActions *ga, Combat *cb, Troop *troop, const Props *props, Player *p, const Terrain *t, PlayerInput in,
               float *cam_yaw, float world_time, bool input_ok, float dt, char *log, size_t len);
// La camara adentro (yaw, pitch, dist y lift: los de la camara de afuera, src/sim/camview.h), sin salirse
// de la roca.
void cv_camera(const Terrain *t, Camera3D *cam, float yaw, float pitch, float dist, float lift);
// Lo de adentro, entre BeginMode3D y EndMode3D: la roca, lo que hay, los prisioneros y el jugador, con su luz.
void cv_draw(GameActions *ga, const Combat *cb, Props *props, const Terrain *t, float world_time, float time);
// El plano de la cueva (en lugar del minimapa: centro cx, cy y radio r) y lo que hace F.
void cv_draw_plan(const Terrain *t, int cx, int cy, int r);
void cv_draw_hud(const GameActions *ga, int w, int h);
// Pruebas (--cueva tipo[:lugar]): entra en la cueva de ese tipo mas cercana al campamento (animal, abandonada, forajidos,
// tribu o imperio) y se para en el lugar: una sala (su numero), un pasillo (pasilloN: a su mitad, mirando a lo largo) o
// ante un objeto (celda, dialogo: y le habla, nido, huevos, presa, botin, arma, cofre, anfora, deposito, pintura, fogata,
// antorcha, veta, columna, estalactita, estalagmita, huesos) o del decorado (roca), o a 5 m de la fiera de la guarida
// (fiera) o del primero que vive alli (habitante), de frente y con la camara de costado; o a un paso de la primera trampa,
// mirandola (trampa), o encima, que se dispara (trampa_encima); o delante de la pared falsa del escondite (escondite).
// false si no hay de ese tipo.
bool cv_test_enter(GameActions *ga, Combat *cb, Player *p, const Terrain *t, const char *spec, float *cam_yaw, float world_time);
// Pruebas (--explorar): se para en la boca de la cueva mas cercana (a menos de 30 m) y pulsa F; false si no hay.
bool cv_test_explore(GameActions *ga, Player *p, const Terrain *t, float *cam_yaw);
// Prueba (--entrada-fase s): como --explorar, pero la escena ya va por at segundos (para las capturas de cada fase).
bool cv_test_explore_at(GameActions *ga, Combat *cb, Player *p, const Terrain *t, float *cam_yaw, float world_time, float at,
                        char *log, size_t len);
// Pruebas (--cueva-f): como pulsar F (o, con el dialogo de un prisionero abierto, elegir romper las cadenas).
void cv_test_press(GameActions *ga, Combat *cb, Troop *troop, const Props *props, Player *p, const Terrain *t, char *log, size_t len);

#endif
