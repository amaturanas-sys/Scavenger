// Fauna en el juego. Conecta src/sim/animals.h con el mundo, el combate y la tribu:
//  - aparicion por bioma (estepa, desierto, frio) alrededor del jugador; de noche,
//    mas cazadores; los lejanos desaparecen; los cadaveres se quedan un rato;
//  - los animales atacan a las personas (jugador, tribu, enemigos) con armadura y
//    zonas del cuerpo; los domados defienden al jugador y pelean con los enemigos;
//  - el cuervo domado explora (revela el mapa) y el halcon caza liebres;
//  - K: dar de comer a un animal atado (domarlo), despiezar un cadaver, ordeñar
//    el ganado (Mayús+K: sacrificarlo);
//  - el ganado (cabras, becerros) sigue al jugador que camina cerca: pastoreo;
//  - enjambres (src/sim/swarms.h): bancos de peces en los lagos (se pescan con un
//    golpe o una flecha), colmenas (miel con humo) y avisperos, mosquitos junto al
//    agua al anochecer y moscas sobre los cadaveres; las picaduras envenenan.
#ifndef ESTEPA_FAUNA_GAME_H
#define ESTEPA_FAUNA_GAME_H

#include <stddef.h>

#include "game/actions_game.h"
#include "game/combat_game.h"
#include "sim/animals.h"
#include "sim/memory_map.h"

// Animales iniciales: el ganado del campamento y algunas manadas cerca.
void fg_init(GameActions *ga, const Terrain *t);
// Un grupo de la especie en (x, z); devuelve cuantos aparecieron.
int fg_spawn_group(GameActions *ga, Species s, float x, float z);
// Un solo animal salvaje (el caballo que deja un jinete derribado). Devuelve su indice o -1.
int fg_spawn_one(GameActions *ga, Species s, float x, float z, float yaw);
// Prueba: aparece un grupo por nombre ("lobos" o el final del id: "tigre", "jabali"...).
bool fg_spawn_named(GameActions *ga, const char *what, const Player *p, float dist, char *log, size_t len);
// Prueba (--liebre paso|galope): una liebre cruza de lado entre la camara (cam_yaw) y el jugador (px, pz), a 1,2 m/s
// (salta y se sienta) o a 8 m/s (huye). Cada cuadro, despues de fg_update: la lleva derecho, pise lo que pise la
// simulacion.
void fg_test_hare(GameActions *ga, float px, float pz, float cam_yaw, const char *how, float dt);
// temp: °C ahora (los insectos y mosquitos dependen del calor); la noche y el atardecer salen de now.
void fg_update(GameActions *ga, Combat *cb, Player *p, Troop *troop, const Terrain *t, MemoryMap *mem, float now,
               float temp, bool input_ok, float dt, char *log, size_t len);
// Un dia nuevo: se vuelve a ordeñar, los de la tribu sanan y se crian (preñeces, partos y potros
// que crecen: src/sim/animals.h); los nacimientos se suman al registro del dia.
void fg_new_day(GameActions *ga, char *log, size_t len);
// La montura (src/sim/riding.h): agotada no galopa (el jugador no corre) hasta recobrar el aliento.
bool fg_mount_winded(void);
// Donde va la pelvis del jinete en este cuadro: el hueso asiento de la montura (tools/modelos/rigs.py), con su clip,
// sobre la silla. false si no va montado o su modelo no tiene asiento.
bool fg_mount_seat(const GameActions *ga, Props *props, const Terrain *t, float time, Vector3 *seat);
// La silla de montar en un asiento (seat: donde va la pelvis del jinete; yaw: el del modelo de la montura, que mira a +X).
// false si la silla no tiene modelo.
bool fg_draw_saddle(const GameActions *ga, Props *props, Vector3 seat, float yaw);
// Lo mismo sin la partida: la silla del inventario inv (la pantalla de inicio, src/game/title_scene.c).
bool fg_draw_saddle_item(Props *props, const Inventory *inv, Vector3 seat, float yaw);
// Una montura de adorno, que no es un animal de la simulacion: los caballos de los corrales de las ciudades, los atados en
// los campamentos de las tribus, los camellos y la escolta de las caravanas, los del carro de guerra y los de los que
// parten. El modelo de su raza (src/sim/animals.h) en pos, avanzando segun yaw (0 = +Z), con su clip: una marcha, al
// ritmo de speed (m/s; 0, parada), sin que los cascos patinen. Cada una (id) con su lugar de clip, para fundir los cambios. Con silla (saddle), en su asiento; en seat (si no es
// NULL), donde va la pelvis del jinete. false si la raza no tiene modelo: el que llama dibuja lo de antes.
bool fg_draw_deco_mount(Props *props, const Inventory *inv, uint32_t id, MountBreed breed, Vector3 pos, float yaw,
                        const char *clip, float speed, float time, bool saddle, Vector3 *seat);
// El clip de una montura de adorno parada: quieta o pastando, a ratos de 8 a 20 s (siempre igual para su id).
const char *fg_deco_rest_clip(uint32_t id, float time);
// La casa de un animal de la tribu (Animal.home_x, home_z: alli vuelve cuando no sigue al jugador): el campamento plantado
// mas cercano a (x, z) (src/sim/camps.h, camp_nearest); si no hay ninguno, (x, z).
void fg_home_camp(const GameActions *ga, float x, float z, float *hx, float *hz);
// Sexo y lo heredado de un animal, para leer: «hembra · velocidad +12 % · aguante −3 %».
const char *fg_traits_text(const Animal *a);

// Para el combate: el animal al alcance de un golpe delante de pos (o -1). El que este agarrado al jugador tiene prioridad.
int fg_melee_target(const GameActions *ga, const Terrain *t, Vector3 pos, float yaw, float reach, float *dist);
// El animal que tiene agarrado al jugador (MODE_GRAPPLE, TGT_HUMAN 0), o -1. Su mordisco se cubre con K y se responde con H.
int fg_grapple_on_player(const GameActions *ga);
// Un proyectil (de a a a + d) contra los animales: indice o -1, con la fraccion y la zona.
int fg_raycast(const GameActions *ga, const Terrain *t, V3 a, V3 d, float *tt, int *part);
// Herir un animal. attacker: 0 jugador, >0 id del integrante, -1 otro. Escribe el registro si lo hirio el jugador.
void fg_hurt(GameActions *ga, int idx, float dmg, WoundKind w, int part, int attacker, char *log, size_t len);
// Pescar con un golpe delante (lanza: mas facil). true si habia peces (pescara o no).
bool fg_fish(GameActions *ga, const Terrain *t, Vector3 pos, float yaw, float reach, bool spear, char *log, size_t len);
// Un proyectil que cae al agua en at puede atravesar un pez (spear: la lanza arrojada; si no, la flecha). true si lo
// atraveso (y lo dice en log).
bool fg_shot_water(GameActions *ga, const Terrain *t, Vector3 at, bool spear, char *log, size_t len);
// La pesca en el hielo (docs/AGUA.md, fase 3). El sitio delante del jugador donde abrir un agujero: sobre el
// hielo que aguanta, con agua honda debajo y lejos de otro agujero. false si no hay.
bool fg_ice_hole_spot(const GameActions *ga, const Terrain *t, const Player *p, Vector3 *at);
// El agujero junto al jugador (para pescar), o -1.
int fg_ice_hole_near(const GameActions *ga, const Player *p);
// Abre el agujero (con el picahielo). Se hiela de nuevo al amanecer (src/game/hazards_game.c los cierra).
void fg_ice_hole_open(GameActions *ga, Vector3 at);
// Pesca en el agujero: los peces de cerca (bajo el hielo) acuden. true si saco uno.
bool fg_ice_fish(GameActions *ga, const Player *p, int hole, char *log, size_t len);
// Un golpe a un nido (colmena, avispero) a menos de reach: se enfadan. true si habia uno.
bool fg_poke_nest(GameActions *ga, Vector3 pos, float reach);
// Animal hostil (salvaje que ataca o puede atacar) mas cercano a pos, o -1.
int fg_threat_near(const GameActions *ga, Vector3 pos, float range, float *dist);

void fg_draw_world(const GameActions *ga, Props *props, const Terrain *t, float time);
void fg_draw_overlay(const GameActions *ga, const Terrain *t, Camera3D cam, int w, int h);
void fg_draw_hud(const GameActions *ga, int w, int h);
// F junto a la hierba alta: cortar forraje. true si habia hierba que cortar.
bool fg_cut_grass(GameActions *ga, Props *props, const Player *p, char *log, size_t len);
// F junto a un animal (o una colmena): dar de comer o de beber, despiezar, ordeñar, la miel;
// shift junto al ganado: sacrificarlo. fg_interact_dist: a que distancia esta (1e9 si no hay).
float fg_interact_dist(GameActions *ga, const Player *p);
// Los corrales de la tribu (v0.22.0), leidos de los props: en cada cuadro, antes de fg_update. En la tranquera de uno, F
// encierra a los animales de la tribu que andan con el jugador y Mayus+F los saca (fg_interact). fg_pens: los de ahora.
void fg_set_pens(const Props *props);
const AnimalPen *fg_pens(int *n);
// Prueba (--corral): un corral delante del jugador, con la tranquera hacia el, y seis animales de la tribu que lo siguen.
void fg_test_corral(GameActions *ga, Props *props, const Terrain *t, const Player *p);
// El piso del animal i (sus pies, sin alt): el suelo o el tablero de un puente o un muelle por el que va.
float fg_animal_ground(const GameActions *ga, const Terrain *t, int i);
void fg_interact(GameActions *ga, const Player *p, bool shift, char *log, size_t len);

#endif
