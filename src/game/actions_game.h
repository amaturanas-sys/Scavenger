// Acciones y vida del campamento en el juego. Conecta el nucleo (sim/actions,
// sim/economy, sim/animals) con el jugador, el mundo y la interfaz:
//  - menu de acciones (Tab), atajos (1..9 la barra rapida: cada arma y el escudo se guardan por
//    separado; F tomar, T lanzar, R montar, I inventario) y acciones con duracion;
//  - acopio de la tribu: materiales, comida, recoleccion diaria;
//  - obras en grupo: los NPCs elegidos caminan a la obra y trabajan alli;
//  - NPCs que hacen acciones individuales (instalar una fogata o una tienda);
//  - animales: se doman con el lazo, se ensillan y se montan (la fauna, en
//    src/game/fauna_game.c);
//  - trepar muros con la trepa, esconderse en la hierba alta;
//  - forja en los hornos y efectos diarios de las construcciones.
#ifndef ESTEPA_ACTIONS_GAME_H
#define ESTEPA_ACTIONS_GAME_H

#include <stdbool.h>
#include <stddef.h>

#include "game/player.h"
#include "sim/actions.h"
#include "sim/animals.h"
#include "sim/apparel.h"
#include "sim/armor.h"
#include "sim/army.h"
#include "sim/body.h"
#include "sim/water.h"
#include "sim/economy.h"
#include "sim/memory_map.h"
#include "game/dialog.h"
#include "sim/camps.h"
#include "sim/city.h"
#include "sim/combat.h"
#include "sim/gente.h"
#include "sim/jewelry.h"
#include "sim/loadout.h"
#include "sim/talents.h"
#include "sim/trade.h"
#include "sim/travel.h"
#include "sim/storage.h"
#include "sim/squad.h"
#include "sim/swarms.h"
#include "world/props.h"
#include "world/terrain.h"

#define GA_MAX_PROJECTS 24 // los muros van por tramos: cada uno es una obra
#define GA_MAX_ANIMALS 64
#define GA_MAX_SWARMS 24
#define GA_PACKS 4 // monturas con alforjas
#define GA_LOOT 8  // bolsas de botin en el suelo
#define GA_NEWS 4  // informes que recuerda cada campamento
#define GA_ICE_HOLES 6 // agujeros para pescar en el hielo
#define NAVE_CONTRATOS 8 // visitas de naves mercantes que recuerda la partida (lo contratado de cada una)
#define MONTURAS_VENTAS 8 // mercados (y dias) que recuerda la partida: las monturas que ya te vendieron alli
#define GA_CAVES 56    // las cuevas del mundo (CAVES_MAX de src/sim/world.h; src/game/cave_game.c lo comprueba)
#define ICE_PICK_ID "utileria.herramienta.picahielo"
#define ICE_HOLE_RADIUS 0.9f // m: el agujero para pescar (quien lo pisa cae al agua)

// Los informes de los que vuelven a un campamento (src/game/camp_game.c), el mas nuevo primero.
typedef struct {
    char line[GA_NEWS][240];
} CampNews;

enum { PACKW_WORN, PACKW_GROUND, PACKW_CART, PACKW_ANIMAL };

typedef struct {
    int member_id;     // integrante de la tropa (0 = libre)
    Vector3 pos, home;
    float yaw;
    int project;       // obra a la que va, o -1
    int job;           // accion individual (ActionId) que esta haciendo, o -1
    bool moving;
    Vector3 job_pos;
    float job_timer;
    bool escort;       // acompana al jugador (src/game/hazards_game.c lo mueve)
    bool fighting;     // peleando (src/game/combat_game.c lo mueve)
    float fight_anim;  // segundos que quedan del golpe en curso
    float hurt_anim;   // segundos que quedan de la reaccion a un golpe
    float stagger, knock; // desequilibrado; derribado (src/sim/melee.h)
    int move, combo;   // movimiento cuerpo a cuerpo en curso (MeleeMove + 1) y paso del combo
    float move_anim;
    int home_camp;     // campamento de su casa + 1 (0: sin calcular)
    float leave_t;     // despachado: s que lleva alejandose hacia el horizonte (luego desaparece)
    Vector3 leave_dir;
    signed char comfort; // con su ropa: -1 pasa frio, 1 pasa calor, 0 a gusto (src/game/apparel_game.c)
    // Defensa del campamento (src/game/combat_game.c, src/sim/squad.h).
    bool guarding;     // de guardia: hace la ronda (o sale al encuentro)
    float patrol_a;    // angulo donde empezo su ronda
    int patrol_step;   // punto de la ronda al que va
    float alarm;       // s de alarma: corre a esconderse
    bool sheltered;    // escondido en una yurta o tienda (no se ve ni se le ataca)
    Vector3 hide_at;   // donde se esconde
    float sunk;        // s que le quedan en el agua helada (rompio el hielo: no se mueve hasta que lo saquen, v0.11.2)
    // Desarmado (v0.23.0): una parada muy buena le hizo soltar su arma (squad_arms), que quedo en el suelo; va a recogerla o
    // pelea a puño. En cero, armado.
    bool disarmed;
} Npc;

typedef struct {
    const Inventory *inv;
    Rng rng;
    // Manos y equipo.
    Hands hands;
    int preset;
    bool torch_lit;
    // Accion en curso.
    int doing;          // ActionId, o -1
    float timer;
    int target;         // animal o muro objetivo, o -1
    // Interfaz.
    bool menu_open, stock_open;
    int cursor;
    // Campamentos (src/sim/camps.h): cada uno con su acopio y su guardian. El 0 es el
    // campamento con el que empieza la tribu. ga_stock() da el acopio de donde esta el jugador.
    CampSite camps[CAMPS_MAX];
    int here;           // campamento donde esta el jugador, o -1
    Vector3 player_pos; // donde esta el jugador (lo pone ga_update)
    bool found_pending; // se levanto una estructura basica lejos de todo: fundar campamento
    float found_x, found_z;
    int burn_camp, burn_next; // disolviendo: campamento que arde y la proxima estructura a prender (-1: nada)
    BuildProject projects[GA_MAX_PROJECTS];
    int project_count;
    int crew_present[GA_MAX_PROJECTS], crew_size[GA_MAX_PROJECTS];
    int crafting;       // CraftId en la forja, o -1
    float craft_timer, craft_total;
    Npc npcs[TROOP_MAX];
    // Animales.
    Animal animals[GA_MAX_ANIMALS]; // huecos libres: used = false
    int animal_count;   // hasta donde hay animales en el arreglo
    int mounted;        // animal montado, o -1
    int next_group;     // id del proximo grupo (manada, rebaño)
    float fauna_timer, reveal_timer;
    Swarm swarms[GA_MAX_SWARMS]; // peces, abejas, avispas, mosquitos, moscas
    float swarm_timer, sting_timer;
    // Fuego y lluvia (los pone src/game/disasters_game.c).
    bool fires_out;     // la lluvia apago las fogatas y los hornos
    bool raining;       // llueve: no se enciende nada
    bool grass;         // hay pasto (sin nieve): los herbivoros de la tribu pastan solos (lo pone main)
    bool fire_near;     // hay un fuego al lado del jugador (para encender una flecha)
    Vector3 ignite_at[8]; // donde cayeron flechas encendidas este paso
    int ignite_n;
    // Lo que se lleva (src/game/inventory_game.c): bolsillos, mochila, alforjas, carreta,
    // y la armeria del campamento (el equipo que se deja alli; lo demas va al acopio).
    Bag pockets, backpack, cart, armory;
    Bag packs[GA_PACKS];
    int pack_animal[GA_PACKS]; // animal que lleva cada alforja, o -1
    // Capacidades del jugador (src/game/talents_game.c): nivel, tatuajes (para siempre),
    // joyas puestas y habilidades activas (en curso y en espera).
    Progress prog;
    TattooBody tattoos;
    Jewelry jewels;
    Outfit outfit;   // la ropa (src/sim/apparel.h): abriga, da sombra, escarmienta
    int wear_cursor; // hueco elegido en la pestaña de ropa
    float dress_t;   // reloj de los NPCs que se cambian de ropa (src/game/apparel_game.c)
    Hydration hydro; // sed, borrachera y espiritus malditos del agua (src/game/water_game.c)
    float dry_t;     // segundos con la sed a cero
    // El mundo (src/game/world_game.c): region donde esta el jugador + 1, asentamientos y guaridas vistos.
    int last_region;
    uint32_t seen_settle;
    uint64_t seen_dens;
    uint32_t seen_tribes;  // campamentos de tribus ya visitados
    uint32_t raided_tribes; // tribus rivales que ya salieron al paso (se rearma al alejarse)
    uint64_t seen_sites;   // estructuras (ruinas y en uso) ya vistas: las 64 primeras de la lista del mundo
    uint64_t seen_sites_hi; // y las de despues (64..127: SITES_MAX)
    float ab_timer[ABIL_COUNT], ab_cd[ABIL_COUNT], ab_pot[ABIL_COUNT];
    float warmth_boost; // calor que devuelve una habilidad (lo consume src/game/hazards_game.c)
    // Dialogo con el druida o el orfebre (y luego el guardian del campamento).
    Dialog dlg;
    int talk_mode, talk_member, talk_a, talk_b, talk_c;
    int equip_tab, jewel_cursor, tattoo_cursor; // menu de equipo: armadura, joyas, tatuajes
    // Viajes fuera de la vista (src/game/travel_game.c): despachos, mensajeros y refuerzos.
    Journey journeys[JOURNEYS_MAX];
    int travel_pick[JOURNEY_PEOPLE], travel_npick; // los elegidos para despachar
    // Menus de inventario y de equipo.
    bool inv_open, equip_open;
    int inv_pane, inv_cont[2], inv_cursor[2], equip_cursor;
    // Menu de acciones (L) por pestañas: acciones, obras, fabricar, reparar.
    int menu_tab, tab_cursor[4];
    bool take_all; // F con Mayus: tomar todo lo de alrededor
    // Botin que dejan los enemigos al caer (F para recogerlo).
    Bag loot[GA_LOOT];
    Vector3 loot_pos[GA_LOOT];
    float loot_age[GA_LOOT]; // s en el suelo; < 0: hueco libre
    Armor *player_armor; // la armadura que lleva el jugador (la pone main cada cuadro; no se guarda)
    Health *player_health; // la salud del jugador (la pone main cada cuadro; no se guarda): el druida cura las secuelas
    const Terrain *terrain; // el terreno (lo pone ga_update cada cuadro; no se guarda)
    Troop *troop_ref;       // la tribu (lo pone ga_update cada cuadro; no se guarda)
    // La mochila del jugador: su tamaño y donde esta (puesta, en el suelo, en la carreta o en un animal).
    int pack_size, pack_where, pack_anchor; // PackSize; PACKW_*; animal que la lleva
    Vector3 pack_pos;
    // Trepar.
    bool climbing;
    float climb_t;
    Vector3 climb_from, climb_top, climb_over, climb_to;
    bool hidden;
    // Estado de combate y salud del jugador para la animacion (lo pone src/game/combat_game.c).
    bool pl_down, pl_hit, pl_blocking, pl_limping, pl_spear, pl_knocked;
    bool pl_holding; // sujeta a un rehen (src/game/combat_game.c)
    bool pl_dead;         // cae muerto (el ultimo aliento se acabo: src/sim/health.h)
    bool pl_guard_broken; // la guardia cae sin aguante
    int pl_javelin;       // la lanza ligera: 1 en alto (J mantenida), 2 arrojandola
    bool pl_couched;      // a caballo, la lanza en ristre (L)
    bool pl_charging;     // a caballo, al galope hacia el enemigo con el arma fuera: en alto
    bool pl_thrown;       // cayendo de la montura, en el aire (src/game/combat_game.c)
    int escort_order; // SquadOrder (src/sim/squad.h): la escolta ataca, defiende o sigue sin pelear (Y+1..3)
    int pl_attacking, pl_ranged, pl_move;
    float pl_stroke; // lo que le queda al golpe o movimiento en curso (s): su clip cabe entero (props_draw_item_track)
    float swap_anim;    // pasando el arma de mano
    // La tribu (src/game/camp_game.c): la ventana de pobladores y los informes de quienes vuelven.
    int people_pick[2]; // los elegidos (id; 0: nadie)
    int people_page;    // pagina de la lista
    Vector3 herd_at[CAMPS_MAX]; // donde pasta el ganado de cada campamento (en un turno de pastoreo)
    CampNews news[CAMPS_MAX]; // los ultimos informes de cada campamento
    // El comercio y las caravanas (src/game/trade_game.c).
    int market_kind, market_idx, market_region; // con quien se comercia: MarketKind, su indice y la Region
    float caravan_delay[CARAVANS_MAX]; // s que lleva detenida cada caravana (comerciando o asaltada)
    float caravan_rest[CARAVANS_MAX];  // s de juego: hasta cuando no sale (la asaltaron)
    int caravan_raid;                  // la caravana que se asalta + 1 (0: ninguna)
    Vector3 caravan_raid_at;           // donde se detuvo
    unsigned tribe_looted;             // campamentos rivales ya saqueados (un bit por tribu)
    // Los marineros contratados de las naves mercantes (src/game/trade_game.c): de las ultimas visitas (MercanteEstado.visita,
    // nunca 0), cada una en el lugar visita % NAVE_CONTRATOS, con un bit por marinero.
    uint32_t nave_visita[NAVE_CONTRATOS];
    uint8_t nave_contratados[NAVE_CONTRATOS];
    // Las monturas vendidas (v0.22.0, src/game/trade_game.c): de los ultimos mercados y dias (una visita: el mercado y el
    // dia, nunca 0), cada una en el lugar visita % MONTURAS_VENTAS, con un bit por montura de la oferta.
    uint32_t monturas_visita[MONTURAS_VENTAS];
    uint8_t monturas_vendidas[MONTURAS_VENTAS];
    // La migracion (src/game/camp_game.c): las yurtas del campamento inicial (src/world/camp.h), que
    // no son objetos del mundo; las cuenta main cada cuadro, para cargarlas al levantarlo.
    int start_yurts;
    // Las ciudades y aldeas (src/game/city_game.c, src/sim/city.h): la economia de cada asentamiento
    // del mundo, y el tributo al kanato de la estepa.
    City cities[SETTLEMENTS_MAX];
    int tribute_season;  // la estacion del ultimo tributo pagado (season_index + 1; 0: nunca)
    int tribute_checked; // la ultima estacion revisada al empezar (+1): si la anterior paso sin tributo, la relacion baja
    // El ejercito y el asedio (fase 8b, src/game/city_game.c): la expedicion de castigo en marcha y el
    // tributo de las ciudades tomadas.
    int expedition_city;      // la ciudad que la manda + 1 (0: ninguna en marcha)
    int expedition_camp;      // el campamento contra el que marcha + 1
    ArmyComp expedition_army; // lo que salio
    int expedition_lost;      // los suyos que cayeron o tomaste presos
    bool expedition_out;      // ya salio al mundo (cerca del jugador); si no, todavia no llega
    bool expedition_sacked;   // ya saqueo el campamento: se vuelve a su ciudad
    int vassal_season;        // la ultima estacion en que cobraste el tributo de las ciudades tomadas (+1)
    // La pesca en el hielo (docs/AGUA.md, fase 3): los agujeros abiertos con el picahielo. Se hielan de nuevo
    // durante la noche; quien pisa uno cae al agua (src/game/hazards_game.c).
    Vector3 ice_holes[GA_ICE_HOLES];
    int ice_hole_count, ice_hole_day; // el dia en que se abrieron + 1 (0: ninguno)
    // Las cuevas (docs/PLAN_TACTICO_Y_CUEVAS.md, src/game/cave_game.c), por el indice de su guarida: lo que ya se
    // tomo, se rescato o se encendio adentro (un bit por objeto de Cave.objects) y el dia (clock_day, desde 1) en
    // que salieron sus guardias (0: nunca). Una partida vieja empieza con todo en su lugar.
    uint64_t cave_done[GA_CAVES];
    int cave_guards_day[GA_CAVES];
    // El combate adentro (D8, docs/PLAN_CUEVAS_GRANDES.md), por cueva: los que viven alli (cave_dwellers, src/sim/caves.h)
    // que murieron, un bit por cada uno (no vuelven), y los que huyeron, con el dia (clock_day) en que se fueron: vuelven al
    // dia siguiente. Una partida vieja empieza con todos en su lugar.
    uint16_t cave_dead[GA_CAVES];
    uint16_t cave_fled[GA_CAVES];
    int cave_fled_day[GA_CAVES];
    // El renombre del jugador (src/sim/combat.h): los combates ganados y la racha. Con el, quien lo enfrenta huye antes.
    Renown renown;
    // Las trampas de los pasillos (D9), por cueva: dos bits por placa (la i de cave_traps, src/sim/caves.h): el 2i, que ya
    // se disparo (queda vacia); el 2i + 1, que se la trabo con una piedra. Una partida vieja empieza con todas armadas.
    uint8_t cave_traps[GA_CAVES];
    // Los escondites (D10): un bit por cueva (el i de World.caves): su pared falsa ya se rompio y el nicho se vacio. Una
    // partida vieja empieza con todos cerrados.
    uint64_t cave_hideouts;
    // El arma que se le cayo al jugador (v0.23.0, una parada muy buena de un enemigo: src/game/combat_game.c): hasta que la
    // recoja (o consiga otra), no la empuña aunque sea del equipo de siempre. Vacio: ninguna.
    char pl_dropped[INV_ID_LEN];
    // Los naufragios (v0.27.0, src/game/naufragios_game.c): un bit por cada uno (el i de World.wrecks) ya registrado, con
    // su botin tomado. Una partida vieja empieza con todos sin tocar.
    uint32_t naufragios;
    // Los guerreros legendarios (src/game/leyendas_game.c): un bit por cada uno (el i de gente_leyendas) ya hecho: se sumo a
    // la tropa o murio. No vuelve, ni su fuego. Una partida vieja empieza con todos en su lugar.
    uint32_t leyendas;
} GameActions;

void ga_init(GameActions *ga, const Inventory *inv, Props *props, const Terrain *t, unsigned seed);
// El acopio del campamento donde esta el jugador (en marcha, el que va cargado en la columna; si
// no, el del mas cercano; uno vacio si no queda ninguno).
Stockpile *ga_stock(GameActions *ga);
const Stockpile *ga_stock_c(const GameActions *ga);
Stockpile *ga_stock_at(GameActions *ga, float x, float z);
// El guardian ordena una obra en su campamento (con su acopio), en un sitio libre.
bool ga_order_build(GameActions *ga, BuildId b, int camp, char *log, size_t len);
// Trepar por encima de algo (la muralla de una ciudad: src/game/city_game.c): sube hasta top, pasa a
// over y baja en to.
void ga_climb(GameActions *ga, const Player *p, Vector3 top, Vector3 over, Vector3 to);
// El jugador no controla el movimiento (menu abierto o trepando).
bool ga_blocks_input(const GameActions *ga);
bool ga_menu_open(const GameActions *ga);
// Fuera del mundo: de viaje (src/game/travel_game.c) o en una salida del campamento (buscar
// reclutas, explorar, cazar: src/game/camp_game.c). No se le ve (salvo mientras se aleja).
bool ga_away(const GameActions *ga, const Member *m);
// El campamento que va en marcha detras del jugador (migrando: src/game/camp_game.c), o -1.
int ga_marching(const GameActions *ga);
// Multiplicador de velocidad del jugador (montado: el de la montura).
float ga_speed_scale(const GameActions *ga);
void ga_update(GameActions *ga, Props *props, const Terrain *t, Player *p, Troop *troop, float dt, char *log,
               size_t log_len);
// C junto a un obstaculo (una roca, un tronco, una mata alta, un muro, una peña) te pega a el; otra vez,
// sales. Lejos de todo, C queda como sigilo (A4).
void ga_toggle_cover(GameActions *ga, const Props *props, const Terrain *t, Player *p);
// La cobertura tapa al jugador de quien mira desde el otro lado del obstaculo (stealth_cover_blocks).
bool ga_cover_blocks(const GameActions *ga, const Player *p, Vector3 observer);
// Despues de mover al jugador: trepar, montura, escondite.
void ga_after_player(GameActions *ga, Props *props, const Terrain *t, Player *p, float dt);
// Un dia nuevo: comida y recoleccion, efectos de las construcciones, trabajos de los NPCs.
void ga_new_day(GameActions *ga, Props *props, const Terrain *t, Troop *troop, MemoryMap *mem, float now, int day, float temp_mean,
                char *log, size_t log_len);
void ga_draw_world(GameActions *ga, Props *props, const Terrain *t, const Troop *troop, const Player *p, float time, bool night);
// Lo que el jugador tiene en las manos (las armas, el escudo, la antorcha encendida, lo que carga); ga_draw_world
// lo dibuja, y adentro de una cueva src/game/cave_game.c, tenido con la luz del lugar (light; la llama, no).
void ga_draw_held(const GameActions *ga, Props *props, const Player *p, float time, Color light);
// El aire que tira de la llama de la antorcha (D10: la corriente de la grieta de un escondite): hacia (dx, dz), con su
// fuerza en el largo (0..1); (0, 0), quieta. Vale hasta que se cambie.
void ga_set_flame_draft(float dx, float dz);
// Lo que lleva el jugador con modelo (y el maniqui de --patron), despues de dibujar su cuerpo con track
// (props_draw_item_track, con los mismos pos, yaw y time): las prendas con piel (coraza, botas) con su pose, el casco
// en la cabeza y lo de cada mano en su anclaje (src/world/anclajes.inc): empunado (out) o guardado (lo de la derecha
// enfundado al costado izquierdo, lo de la izquierda al derecho, el escudo y lo largo a la espalda; con el arco, la
// aljaba). Lo que no tiene modelo, con su marcador. El equipo por partes es solo del jugador.
void ga_draw_gear(Props *props, const Inventory *inv, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track,
                  float time, const Armor *armor, const InvItem *right, bool right_out, const InvItem *left, bool left_out,
                  Color light);
// Lo que una NPC (la tropa, los enemigos, la gente) tiene en las manos, solo empunado: el arma en su mano, el escudo
// embrazado, el arco en la izquierda (NULL: la mano vacia). Nada puesto ni guardado encima, ni casco, ni armadura, ni
// aljaba, ni lo enfundado: su ropa es la de su malla.
void ga_draw_wielded(Props *props, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track, float time,
                     const InvItem *right, const InvItem *left, Color light);
// Las armas de la gente (v0.23.0): el arma (weapon) y el escudo (shield) de un enemigo o de uno de la tribu, en la mano al
// pelear (out: el arma en su mano, el escudo embrazado) o guardados en paz (el arma al cinto o, la larga, cruzada a la
// espalda; el escudo a la espalda). Lo que no tiene modelo, con su suplente (ga_gear_shown). scale agranda el arma en la
// mano (el bruto: QUEMADA_BRUTO_ESCALA). NULL: nada.
void ga_draw_npc_gear(Props *props, const Inventory *inv, const InvItem *body, Vector3 pos, float yaw, const AnimTrack *track,
                      float time, const char *weapon, const char *shield, bool out, float scale, Color light);
// La pieza que se ve (y la que cae al suelo) por la de id: la suya si tiene modelo; si no, su suplente con modelo
// (inv_stand_in, src/sim/inventory.h); si tampoco, la suya.
const char *ga_gear_shown(Props *props, const Inventory *inv, const char *id);
// La persona (src/sim/gente.h: personaje.gente.pNN) que le toca a alguien por su id, su papel, su region y su sexo, con
// sus colores en capas (*tinte false: los de su imagen). Si esa todavia no tiene modelo, otra de las que le tocan que lo
// tenga; si ninguna, NULL: se dibuja el cuerpo de su clase, como antes. Lo puesto no va sobre la gente (su ropa es la de
// su malla); lo de las manos, si (ga_draw_wielded).
const InvItem *ga_person(Props *props, const Inventory *inv, uint32_t id, GenteRol rol, Region region, bool mujer,
                         unsigned capas[GENTE_CAPAS], bool *tinte);
// Como ga_person, la de un niño de la familia de ese papel (gente_cuerpo con nino: las mallas generales o las de su
// region, sin las de bandidos ni las de guerreros). Se dibuja a GENTE_NINO_ESCALA (props_set_scale).
const InvItem *ga_child(Props *props, const Inventory *inv, uint32_t id, GenteRol rol, Region region, bool mujer,
                        unsigned capas[GENTE_CAPAS], bool *tinte);
// La persona #numero (personaje.gente.pNN), si tiene modelo; si no, NULL. Para las que no salen en el reparto: el remero
// de las naves (GENTE_REMERO, src/game/botes_game.c).
const InvItem *ga_person_numero(Props *props, const Inventory *inv, int numero);
// Una persona a caballo, sin ser de la simulacion (la escolta de una caravana, los de la tribu que parten): la que le
// toca por su id, su papel, su region y su sexo (ga_person; si no hay, el cuerpo estandar), con la pelvis en seat (el
// asiento de su montura: fg_draw_deco_mount) y el clip del jinete (jinete_idle, jinete_paso o jinete_galope). yaw: hacia
// donde mira (0 = +Z); track: el arranque de su clip. false si no hay modelo.
bool ga_draw_rider(Props *props, const Inventory *inv, uint32_t id, GenteRol rol, Region region, bool mujer, Vector3 seat,
                   float yaw, const char *clip, float time, AnimTrack *track);
// Como ga_draw_rider, con la persona it (NULL: el cuerpo estandar) y sus colores en capas (NULL: los de su imagen).
bool ga_draw_rider_as(Props *props, const Inventory *inv, const InvItem *it, const unsigned *capas, Vector3 seat, float yaw,
                      const char *clip, float time, AnimTrack *track);
// La persona de un integrante de la tropa: la que le toca por su id, su oficio y su sexo (ga_person; la tribu es de la
// estepa), o la que trae el gran guerrero que fue legendario (Champion.persona), con los colores de su imagen (*tinte
// false). NULL si no hay modelo.
const InvItem *ga_member_person(Props *props, const Inventory *inv, const Troop *troop, const Member *m, unsigned capas[GENTE_CAPAS],
                                bool *tinte);
// La armadura del jugador (la de Combat), para dibujarla sobre el modelo del protagonista.
void ga_set_player_armor(const Armor *armor);
// --patron (prueba, con --ver <cuerpo>): el equipo del patron (arte/fuentes/patron) sobre ese cuerpo, a cada lado del
// de la galeria: guardado (idle) y empunado (con arma y escudo).
void ga_draw_patron_demo(Props *props, const Inventory *inv, const char *body_id, Vector3 pos, float time);
// --ver <casco> (prueba): el cuerpo body con la pose idle en time y el casco en su anclaje GEAR_HEAD, como lo dibuja
// ga_draw_gear (props_draw_socket: el hueso head y la matriz de src/world/anclajes.inc, sin corrimientos sueltos).
void ga_draw_helmet_demo(Props *props, const InvItem *body, const InvItem *helmet, Vector3 pos, float time);
// El anclaje GEAR_HEAD de ese maniqui con la pose del ultimo ga_draw_helmet_demo (la de reposo, antes del primero):
// la camara de --ver centra la cabeza como se dibuja, no como esta en reposo.
Matrix ga_helmet_demo_matrix(Props *props, const InvItem *body, Vector3 pos, float time);
// Lo empuñado y lo guardado sobre el cuerpo articulado del jugador (sin modelo del protagonista:
// cb_draw_player_body): el arma en la mano, siguiendo el antebrazo al andar y al golpear; guardada, al
// cinto; el escudo guardado, a la espalda (en el brazo lo pone combat_game.c). Con modelo, el modelo; si
// no, una vara de su largo.
void ga_draw_held_body(const GameActions *ga, Props *props, const BodyPose *b, Vector3 pos, float yaw, float time, Color light);
// Dibuja al jugador con el modelo del protagonista y su animacion, si ya fue
// importado. Devuelve false si no (el juego dibuja el marcador de siempre). seat: montado, donde va su pelvis
// (fg_mount_seat: el asiento de la montura, que sube y baja con su lomo); NULL, a draw_lift sobre el suelo.
bool ga_draw_player(GameActions *ga, Props *props, const Player *p, const Vector3 *seat, float time);
// La escena de la entrada a la cueva le pide al cuerpo del jugador un clip fijo ("desenfundar", "encender", "acechar",
// "idle") en lugar del que sale de sus manos y su paso; NULL: el de siempre.
void ga_set_forced_clip(const char *clip);
// Cuanto subio el asiento al jugador en el ultimo cuadro (para player.draw_lift: la camara, apuntar), o -1 si iba a pie
// o la montura no tiene asiento.
float ga_seat_lift(void);
const char *ga_hands_text(const GameActions *ga);
void ga_draw_hud(const GameActions *ga, const Props *props, const Troop *troop, const Player *p, int width, int height);

// Fuentes de luz para la noche (fogatas, hogueras, hornos y la antorcha encendida).
// Llena pos y radius (metros de alcance); devuelve cuantas hay.
// Empuñaduras (las que recorre X): para la barra rapida del HUD (src/game/hud_game.c).
typedef struct {
    const char *right, *left; // ids del inventario (NULL: mano vacia)
    bool available;           // lo tiene (equipo o acopio)
    bool active;              // es lo que empuña ahora
} GaGrip;
// La empuñadura de la lanza (la 7 de X): hasta la v0.17.3 juntaba la lanza y el escudo; ahora es la lanza sola, y la
// casilla guardada con ella vuelve como la lanza suelta (hud_load): cada arma, un objeto en su mano.
#define GA_GRIP_SPEAR 6
int ga_grip_count(void);
GaGrip ga_grip(const GameActions *ga, int k);
bool ga_has_item(const GameActions *ga, const char *id); // en el equipo o en el acopio
// El arma que de verdad se empuña por ese id: el mejor sable o el mejor arco que tengas.
const char *ga_best_weapon(const GameActions *ga, const char *id);
// Pedidos del HUD (teclas 1..9, toques o clics), atendidos en el proximo ga_update.
void ga_quick_request_grip(int k);
void ga_quick_request_wield(const char *id); // un arma o un escudo, a su mano (si ya esta en ella, lo guarda o lo saca)
void ga_quick_request_action(ActionId a);
void ga_quick_request_swap(void); // pasar el arma empuñada a la otra mano
void ga_quick_request_craft(CraftId c); // empezar una receta (la prueba --forja)
// La orden a la escolta (SquadOrder: Y+1..3 o las casillas del HUD), con su aviso.
void ga_escort_order(GameActions *ga, int order, char *log, size_t len);
void ga_request_escort_order(int order); // desde el HUD, atendida en el proximo ga_update
// El objetivo (src/game/combat_game.c): hay enemigos a tiro de objetivo; el pedido de O (1 el
// siguiente, -1 el anterior con Mayus+O, 0 nada).
void ga_set_combat_near(bool near);
// El animal elegido como objetivo (indice en ga->animals, o -1): el lazo lo busca primero (A2 y A3).
void ga_set_target_animal(int index);
int ga_take_target_request(void);

// En una cueva (src/game/cave_game.c): solo empuñar, enfundar y la antorcha; F, lanzar y montar, no.
void ga_set_in_cave(bool on);
bool ga_in_cave(void);
int ga_lights(const GameActions *ga, const Props *props, const Troop *troop, const Player *p, bool night, Vector3 *pos, float *radius,
              int max);

#endif
