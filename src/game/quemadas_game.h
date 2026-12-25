// Las tierras quemadas en el juego (la logica, en src/sim/quemadas.h): de la mancha que el jugador tiene cerca, las grietas
// de lava (cintas que siguen el suelo y brillan tambien de noche), los focos que arden sin apagarse (con su humo: las
// llamas de src/world/hearth.h) y su resplandor en la noche. El suelo negro, los arboles carbonizados y la falta de pasto y
// de nieve son del terreno (src/world/terrain.c, src/sim/flora.c); la fortaleza que arde en el medio, de las murallas
// (src/game/city_game.c).
#ifndef ESTEPA_QUEMADAS_GAME_H
#define ESTEPA_QUEMADAS_GAME_H

#include <stddef.h>

#include "game/actions_game.h"
#include "game/combat_game.h"
#include "game/player.h"
#include "raylib.h"
#include "sim/quemadas.h"
#include "sim/troop.h"
#include "world/props.h"
#include "world/terrain.h"

#define QG_CACHE 2         // las manchas armadas a la vez (las mas cercanas)
#define QG_NEAR 420.0f     // m: desde esto mas su alcance se arma una mancha
#define QG_FIRE_VIEW 320.0f // m: hasta aca arden sus focos (los mas cercanos)
#define QG_FIRES 22        // los focos de un cuadro (las llamas de hearth.h son de todos: FIRE_MAX)
#define QG_CRACK_VIEW 230.0f // m: hasta aca se dibujan las grietas
#define QG_BRUTO_CERCA 140.0f // m: a esto de su casa, el bruto entra al combate (lo saca, como a todos, DESPAWN_DIST: 160)
#define QG_RUINA_VIEW 420.0f // m: hasta aca se dibujan las ruinas y los campos (mas lo que ocupan)
#define QG_ARBOL_VIEW 260.0f // m: y los arboles muertos, las carretas y los estandartes
#define QG_COSA_VIEW 90.0f   // m: y lo demas tirado (los caidos, las lanzas, los escudos y las espadas)
#define QG_RUINA_HUNDIR 0.3f // m: lo que se hunde una ruina en el suelo (que no flote en lo desparejo)
#define QG_CLAVADA 0.45f     // m: lo que entra en el suelo una lanza clavada
#define QG_BRASA_PASO 1.5f   // m: la cuadricula de las brasas de la ceniza (fija: no se mueven)
#define QG_BRASA_VIEW 32.0f  // m: hasta aca se ven
#define QG_CHISPAS 3.0f      // estallidos de chispas del suelo por segundo, en lo quemado del todo
#define QG_CENIZA 18.0f      // copos de ceniza encendida por segundo
#define QG_NIEBLA 3.0f       // bocanadas de humo bajo por segundo
#define QG_VELO 0.24f        // lo opaco de la niebla del humo, en lo quemado del todo y a ras del suelo
#define QG_VELO_ALTO 80.0f   // m: sobre el suelo, desde aca la camara ya no esta en el humo

// Arma (una sola vez) las manchas cercanas a eye, dibuja lo que tienen (sus ruinas y sus campos, sus arboles muertos, los
// caidos, las lanzas clavadas, los escudos, las espadas, las carretas rotas y los estandartes, tiznados; cada cosa hasta
// donde se ve) y pone a arder sus focos (hearth_add_flame): despues de hearth_frame_begin, en la pasada normal.
void qg_draw_world(Props *props, const Terrain *t, Vector3 eye);
// Las grietas de lava y las brasas que guarda la ceniza (puntos que titilan en lo negro, cerca de eye), despues del tinte
// de la noche (brillan): junto a hearth_draw_flames.
void qg_draw_glow(const Terrain *t, Vector3 eye, float time);
// La niebla del humo: un velo tenue sobre lo que se ve, mas cuanto mas arde bajo la camara (eye) y menos cuanto mas alta
// esta (como clouds_draw_mist, antes del tinte de la noche). w y h: la pantalla.
void qg_draw_niebla(const Terrain *t, Vector3 eye, int w, int h);
// Las luces de la noche (sky_draw_lights): la fortaleza que arde y los focos mas cercanos. Cuantas puso.
int qg_lights(Vector3 eye, Vector3 *pos, float *radius, int max);
// Pisar una grieta o un foco quema (quemada_quema): al jugador, que nunca muere (antes de bajar de QUEMADA_DESMAYO de su
// vida se desmaya y despierta afuera, al borde de la mancha), y a los de la tribu que lo siguen, que pueden morir. Y los
// brutos de las manchas cercanas entran al combate (ENEMY_BRUTE): rondan y persiguen sin salir de su mancha. Y alrededor del
// jugador, mas cuanto mas arde donde esta (assets/efectos.tsv): chispas que saltan del suelo, ceniza encendida que cae y el
// humo bajo, la niebla.
void qg_update(GameActions *ga, Combat *cb, Troop *troop, Player *p, const Terrain *t, float dt, char *log, size_t len);
// La mancha armada que cubre (x, z) (hasta su alcance), o NULL. Las armadas son de un mundo: otro mundo las vuelve a armar.
const Quemada *qg_mancha_en(float x, float z);
// El caido mas cercano a (x, z) de las manchas armadas, hasta range m (en *cx, *cz): de donde comen los carroñeros
// (FaunaCtx.carrion). false si no hay.
bool qg_caido_cerca(float x, float z, float range, float *cx, float *cz);

#endif
