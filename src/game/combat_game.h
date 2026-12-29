// Combate, salud y heridas en el juego. Conecta src/sim/health.h y
// src/sim/combat.h con el jugador, la tribu, los enemigos y la interfaz:
//  - salud del jugador: vida, sangre y heridas; la primera vez que se queda sin vida, el ultimo
//    aliento (src/sim/health.h): de rodillas 10 s y en pie con mas fuerza, mas lento y viendo como
//    por un tunel; si se queda sin vida otra vez antes de sanar, cae muerto y vuelve a su lugar de
//    descanso;
//  - cuerpo a cuerpo (src/sim/melee.h) con cuatro botones, como en las hojas
//    (docs/PLAN_TACTICO_Y_CUEVAS.md): H ataque (combo; mantener: pesado; con lanza, de punta), J
//    parry en la ventana justa del golpe que anuncia el rival (engancha, hace la llave o desvia,
//    segun el arma; solo con el escudo, lo desvia y lo aturde; con la lanza ligera en la mano, J la
//    arroja: mantener prepara el tiro, soltar la lanza), K bloqueo mantenido (escudo, o el arma:
//    los dos cansan, al sostenerlos y con cada golpe; sin aguante la guardia cae), L carga con
//    escudo o patada; K + H golpe de escudo; lo que hacen depende de lo que esta fuera (la espada,
//    el escudo o los dos); los enemigos y la escolta usan las mismas reglas;
//  - objetivo: O pasa al siguiente (Mayus+O, al anterior); clic izquierdo/derecho recorren
//    como Ctrl+Q/Ctrl+E y Ctrl inicia o suelta la seleccion; anillo bajo los pies y su barra resaltada;
//    se pierde a 25 m;
//  - armas a distancia: mantener H (o clic) para tensar y soltar para disparar;
//    con objetivo, la mira calcula la caida sola; sin el, la camara alza o baja
//    la mira y se ve la curva que hara el proyectil; K baja el arma;
//    Mayus+V junto a un fuego enciende la flecha: quema al que alcanza y prende el
//    pasto, los arboles y las estructuras donde cae (la lluvia la apaga);
//  - armadura por piezas en todos los humanos (src/sim/armor.h);
//  - cuerpo humano articulado por zonas (src/sim/body.h): los proyectiles
//    impactan en la zona que tocan;
//  - vendar (B) con hierbas curativas: a uno mismo o a un companero cercano;
//    el curandero del campamento atiende al jugador cuando esta cerca;
//  - enemigos (bandidos, arqueros, fanaticos y captores del culto) con su salud,
//    deteccion, persecucion, huida y heridas; la escolta pelea a tu lado;
//  - salud de todos los integrantes de la tribu: sangran, sanan, mueren;
//  - golpes y flechas tambien contra los animales (src/game/fauna_game.c);
//  - combate montado: a caballo solo golpe y golpe pesado, con mas alcance y la
//    inercia del galope (la lanza derriba); al galope se arrolla a quien este
//    delante; los golpes enemigos a veces dan a la montura y un derribo te tira;
//    a distancia, la velocidad dispersa el tiro (la monta lo corrige);
//  - jinetes bandidos: derribados pierden el caballo (queda suelto);
//  - abatidos: lo que tumba sin herida letal (mazas, patadas, escudos) deja al enemigo en el
//    suelo; despierta a los 30-90 s y huye a avisar a los suyos. F lo toma prisionero; H o K lo
//    rematan (a la tribu le pesa segun sus rasgos);
//  - la espalda (src/sim/stealth.h): por detras y sin que te note (o aturdido), una daga sobre
//    el enemigo: K lo ejecuta en silencio, G lo toma de rehen (escudo humano);
//  - botin: los enemigos muertos dejan una bolsa (F) con lo suyo.
#ifndef ESTEPA_COMBAT_GAME_H
#define ESTEPA_COMBAT_GAME_H

#include <stddef.h>

#include "game/actions_game.h"
#include "game/player.h"
#include "sim/armor.h"
#include "sim/army.h"
#include "sim/ballistics.h"
#include "sim/caves.h"
#include "sim/combat.h"
#include "sim/health.h"
#include "sim/riding.h"
#include "sim/troop.h"
#include "world/props.h"
#include "world/terrain.h"

#define CB_MAX_ENEMIES 24 // con el ejercito de los reinos (fase 8b) crecio de 16 a 24
#define CB_FORMATIONS 4
#define CB_MAX_SHOTS 48

// Los estados crecen al final (se guardan como numeros, docs/PARTIDAS.md).
typedef enum {
    EN_WANDER,
    EN_CHASE,
    EN_FLEE,
    EN_DEAD,
    EN_DOWN,    // abatido: en el suelo, vivo; despierta a los 30-90 s y huye (src/sim/stealth.h)
    EN_HOSTAGE, // rehen del jugador: sujeto por el cuello, delante de el
    EN_ICE,     // rompio el hielo (v0.11.2): forcejea en el agua helada sin pelear; sale con frio, o se ahoga
    EN_SLEEP,   // la fiera de la guarida, echada (D8): ni ve ni oye hasta que la despiertan la luz, el ruido o un golpe
    EN_CALM,    // el guerrero legendario neutral (src/game/leyendas_game.h): ronda su fuego sin hacerle caso a nadie (ni la
                // escolta ni los guardias lo atacan); el golpe que le llega lo pone a pelear (EN_CHASE)
} EnemyState;

typedef struct {
    bool used;
    EnemyKind kind;
    Vector3 pos, home, wander_to;
    float yaw, speed;
    Health h;
    EnemyState state;
    float timer, cooldown, attack_anim, hit_anim, corpse, shown, reload; // timer: abatido, lo que falta para despertar
    int target; // 0 jugador, >0 id del integrante, -1 nadie
    Armor armor;
    // Cuerpo a cuerpo (src/sim/melee.h).
    bool shield, armed;       // lleva escudo; tiene su arma (se la pueden arrancar)
    bool blocking;
    float block_timer, stagger, knock; // cubriendose; desequilibrado; en el suelo
    int move, combo;          // movimiento en curso (MeleeMove + 1) y paso del combo
    float move_anim;
    bool mounted;      // a caballo (jinete): derribado, pierde el caballo
    bool loot_dropped; // ya dejo su botin al caer
    bool awed;         // ya tiro el escarmiento al ver a su objetivo (pieles de depredador)
    float windup;      // s que le quedan al golpe que anuncia (levanta el arma); 0: ninguno
    int windup_move;   // el golpe anunciado (MeleeMove + 1)
    float alert;       // s que busca al jugador aunque no lo vea (lo avisaron: un abatido que huyo, un grito)
    float spotting;    // s viendote: tarda en reconocerte (dia 5, noche 7, antorcha 3; de cerca, menos)
    float spot_flash;  // s que le queda al «!» sobre su cabeza (te acaba de reconocer)
    Vector3 last_seen; // donde te vio por ultima vez: cubierto (C), va a buscarte ahi
    // La monta (fase 6, src/sim/riding.h): el rumbo del caballo y la maniobra del arquero a caballo.
    float ride_yaw;    // hacia donde va el caballo (el jinete mira a su blanco)
    float orbit_dir;   // sentido en que rodea al blanco (+1 o -1; 0: sin elegir)
    bool retreating;   // se aleja al galope (y tira hacia atras)
    // Las ciudades (fase 8a, src/sim/city.h): de que asentamiento es + 1 (0: de ninguno). Si cae, ese
    // asentamiento pierde un soldado.
    int city;
    // El ejercito (fase 8b, src/sim/army.h): su formacion + 1 (0: suelto) y su lugar en ella (-1: fuera
    // de filas, como los carros, o despues de que la formacion se rompe); si es de la expedicion de
    // castigo en marcha (src/game/city_game.c cuenta sus bajas).
    int formation, slot;
    bool punitive;
    // La fiera de la guarida de una cueva (ENEMY_BEAST, D8): su especie (src/sim/animals.h), de donde salen su nombre,
    // su modelo y sus numeros.
    int species;
    // La caida del caballo (src/sim/riding.h, rider_fall): el jinete herido de muerte, abatido o derribado cae de la
    // silla. Desde donde, desde que altura, con que carrera, hacia que costado (+1 la derecha del caballo, -1 la
    // izquierda) y con cuanto giro del torso (que se le va al caer). Su caballo, sin jinete, se encabrita un momento
    // (horse_left s) donde quedo, frenando, y despues la fauna lo suelta.
    bool falling;
    float fall_t, fall_h, fall_speed, fall_side, fall_twist;
    Vector3 fall_from;
    float horse_left, horse_yaw, horse_speed;
    Vector3 horse_at;
    // Su cara y su ropa: las del tipo con que aparecio (el jinete derribado sigue a pie como bandido, pero es el mismo).
    EnemyKind look;
} Enemy;

// Una formacion del ejercito de un reino (fase 8b): filas que marchan juntas detras de un muro de
// paveses (src/sim/army.h: formation_slot) hacia su meta, o hacia el enemigo que ven; con la mitad
// de sus filas caidas, se rompe y cada uno pelea por su cuenta.
typedef struct {
    bool used;
    Vector3 center, goal; // el centro del frente y adonde marcha
    float yaw;            // hacia donde mira el frente
    int cols, size;       // columnas y cuantos formaron en filas
    int city;             // de que asentamiento + 1
    bool broken;          // rota
    bool foe_seen;        // alguno de sus hombres ve a un enemigo (foe: donde); lo ponen ellos cada cuadro
    Vector3 foe;
} Formation;

typedef struct {
    Projectile p;
    int owner;  // 0 jugador, >0 id del integrante, -(1 + i) enemigo i
    float life; // segundos en vuelo o clavado
    bool stuck; // clavado en el suelo
    V3 dir;     // direccion al clavarse (para dibujarlo)
    bool burning; // flecha encendida: quema y prende lo que toca
    bool parthian; // del jugador, al galope y hacia atras: el disparo parto (src/sim/riding.h)
    char item[INV_ID_LEN]; // la lanza arrojada (su id): al terminar el vuelo queda en el suelo y se recoge con F
} Shot;

typedef struct {
    unsigned seed;
    Rng rng;
    Health player;
    Enemy enemies[CB_MAX_ENEMIES];
    float attack_cd, attack_anim, hit_anim;
    int combo;
    bool blocking;
    float spawn_timer, down_timer, healer_timer;
    float comp_cd[TROOP_MAX];
    float frost_timer;
    bool show_panel;
    Armor armor; // armadura del jugador
    // Armas a distancia del jugador.
    Shot shots[CB_MAX_SHOTS];
    bool aiming;
    float draw, reload, aim_pitch;
    int ammo_shown;       // municion a mano del arma a distancia (para el HUD)
    bool arrow_lit;       // la proxima flecha sale encendida (L junto a un fuego)
    float arrow_lit_timer;
    // Cuerpo a cuerpo del jugador (src/sim/melee.h).
    float v_hold;         // s con V apretada (golpe pesado)
    float combo_timer;    // ventana para encadenar el combo
    int move;             // movimiento en curso (MeleeMove + 1)
    float move_anim;
    float stagger, knock; // desequilibrado; derribado
    float charge_timer;   // carga con escudo en curso
    bool charge_hit;
    // Combate montado.
    Vector3 last_pos;     // para la velocidad real del jugador
    float pl_speed;       // m/s
    float trample_cd;     // arrollar al galope
    Vector3 loose_horse[4]; // caballos de jinetes derribados (los suelta la fauna)
    float loose_yaw[4];
    int loose_n;
    // Los cuatro botones.
    int target_lock;   // enemigo +1, animal -indice-1 (0: ninguno)
    float target_unseen; // s sin ver al objetivo (src/sim/targeting.h, target_hold: a los 6 s se pierde)
    float parry_cd;    // espera hasta el proximo parry
    float exposed;     // s expuesto tras un parry a destiempo (ni se cubre ni ataca)
    // La espalda y los rehenes (fase 2).
    int hostage;       // enemigo tomado de rehen + 1 (0: ninguno)
    // La monta (fase 6, src/sim/riding.h): la lanza en ristre.
    float couch;       // s que le quedan a la lanza en ristre (L a caballo, con una lanza)
    float couch_cd;    // espera hasta la proxima carga
    // El ejercito de los reinos (fase 8b).
    Formation formations[CB_FORMATIONS];
    // El ultimo aliento del jugador (src/sim/health.h) y la guardia que cae sin aguante (s que dura la animacion).
    LastBreath breath;
    float guard_break;
} Combat;

void cb_init(Combat *cb, unsigned seed);
// El combate adentro de una cueva (D8, src/game/cave_game.c). Al entrar, cb_cave_enter aparta a los enemigos, los tiros
// y las formaciones de afuera (y el objetivo y el rehen) y deja el combate vacio en las coordenadas de la cueva c, con su
// decorado d (lo que tapa el paso); al salir, cb_cave_leave los devuelve. Mientras tanto cb_update y cb_draw_world corren
// adentro, con el jugador de adentro: el suelo, el paso, la vista y los tiros salen de la roca y no del terreno; sin agua,
// sin fauna, sin apariciones, sin la tribu (que se quedo afuera) y sin el lugar de descanso. outside: el jugador de
// afuera (en la boca), con quien se cuenta lo que lleva. Lo que sueltan los de adentro queda en la cueva (cv_drop_loot).
void cb_cave_enter(Combat *cb, const Cave *c, const CaveDecor *d, int n, const Player *outside);
void cb_cave_leave(Combat *cb);
bool cb_in_cave(void);
// Para guardar la partida: adentro, el combate con los enemigos y los tiros de afuera (los de adentro no se guardan); afuera,
// el mismo.
const Combat *cb_saved(const Combat *cb);
// Uno de los de adentro (cave_dwellers): de esa clase (la fiera, de su especie), en (x, z) mirando a yaw; la fiera, dormida
// si asleep. Devuelve su indice, o -1.
int cb_cave_spawn(Combat *cb, int kind, int species, float x, float z, float yaw, bool asleep);
// Cayo muerto adentro (sin vida otra vez con el ultimo aliento): cave_game lo saca a la boca y alli muere (en el proximo
// cb_update de afuera).
bool cb_cave_died(void);
// Un clic o un toque sobre un enemigo o animal lo elige como objetivo (y ese clic no es un golpe).
// pointer: en la pantalla virtual de w x h. true si eligio a alguien.
bool cb_pick_target(Combat *cb, const GameActions *ga, const Terrain *t, const Player *p,
                    Camera3D cam, Vector2 pointer, int w, int h, char *log, size_t len);
// Las yurtas del campamento inicial (src/world/camp.h), que no son objetos del mundo: alli se
// esconden los pobladores en un asalto (con las tiendas, refugios y casas).
void cb_set_shelters(const Vector3 *pos, int n);
// Prueba (--montado): a caballo, con lo que pide what. "lanza": la lanza en ristre y un bandido
// delante; "pesada": la lanza pesada y tres bandidos en fila (rompe la formacion); "parto": el arco
// compuesto reflejo tenso, un bandido detras elegido de objetivo y el tiro al rato (el disparo
// parto, si va al galope); "agotado": la montura sin aguante. Cualquier otro (main.c: "trote", con
// sigilo, o "galope") solo monta. true si monto.
bool cb_test_ride(Combat *cb, GameActions *ga, Player *p, const Terrain *t, const char *what, char *log, size_t len);
// Prueba (--choque): un bandido con su sable a un paso va a por el jugador, que saca el suyo y golpea cuando el golpe del
// bandido esta por caer: los aceros chocan (src/sim/melee.h, melee_clash). cb_test_clash_seen: los cuadros desde que
// saltaron las chispas (0: todavia no), para la foto.
void cb_test_clash(Combat *cb, GameActions *ga, Player *p, const Terrain *t);
int cb_test_clash_seen(void);
// Prueba (--armas, v0.23.0): pelea, un bandido, un soldado y un infante pesado en guardia delante del jugador; bruto, un
// bruto con su alabarda; suelo, un sable, una lanza, un escudo y una alabarda tirados delante; perfecta, un bandido cuyo
// golpe el jugador para a 40 ms de caer (suelta el arma); lanza, una lanza a 1 m (F la levanta); desarmado, el sable se
// le cae al jugador (F lo recoge; hasta entonces, la barra no lo empuña).
void cb_test_arms(Combat *cb, GameActions *ga, Player *p, const Terrain *t, Props *props, const char *how, char *log, size_t len);
// Prueba (--caida): un jinete enemigo viene al galope desde 16 m (kill false) y, despues (kill true), cae herido de
// muerte: de la silla al suelo, y su caballo se encabrita sin el.
void cb_test_fall(Combat *cb, const Player *p, const Terrain *t, bool kill);
// --leyenda-vencida (prueba): el guerrero legendario mas cercano, en pie, cae abatido, y el jugador queda junto a el (para F).
void cb_test_down_legend(Combat *cb, Player *p, const Terrain *t);
// El jugador que cae de su montura (el ultimo aliento o un golpe que lo tumba a caballo, src/sim/riding.h: rider_fall):
// lo que le falta para el suelo (m; 0 si no cae). Lo que sube su dibujo (Player.draw_lift) sin montura.
float cb_player_fall_lift(void);
// Prueba (--asalto): un asalto al campamento mas cercano al jugador.
void cb_test_raid(Combat *cb, const GameActions *ga, const Player *p, const Terrain *t, char *log, size_t len);
// Prueba (--espalda, --rehen): el jugador, en sigilo, a la espalda del primer enemigo, que no lo
// vio; con hostage, ademas lo toma de rehen.
void cb_test_back(Combat *cb, Player *p, bool hostage, char *log, size_t len);
// Prueba (--ultimo-aliento): "rodillas" deja al jugador sin vida (cae de rodillas); "en_pie", ya levantado con el
// ultimo aliento; "muerte", levantado y sin vida otra vez (cae muerto).
void cb_test_breath(Combat *cb, const char *what);
// O: el objetivo siguiente (dir 1) o el anterior (-1, Mayus+O), en orden alrededor del jugador.
void cb_cycle_target(Combat *cb, const GameActions *ga, const Terrain *t, const Player *p,
                     int dir, char *log, size_t len);
// El enemigo elegido (o NULL).
const Enemy *cb_target(const Combat *cb);
// El animal elegido (o NULL).
const Animal *cb_target_animal(const Combat *cb, const GameActions *ga);
// Hay un golpe enemigo en la ventana del parry (la casilla destella).
bool cb_parry_cue(const Combat *cb);
// Los cuatro botones de combate, abajo a la derecha (ataque, bloqueo, parry, carga o patada):
// dibuja y atiende los toques y clics, que valen como H J K L en el proximo cb_update.
void cb_draw_buttons(const Combat *cb, const GameActions *ga, int w, int h);
bool cb_blocks_input(const Combat *cb); // abatido
float cb_speed_scale(const Combat *cb);
// input_ok: el jugador puede atacar/vendar (sin menu ni minijuego). night/winter: cambian lo que aparece.
// cam_yaw / cam_pitch: la camara (la mira de las armas a distancia).
void cb_update(Combat *cb, Player *p, GameActions *ga, Troop *troop, Props *props, const Terrain *t, Vector3 camp_fire,
               bool input_ok, bool night, bool winter, float cam_yaw, float cam_pitch, float dt, char *log, size_t log_len);
// Cada amanecer: el jugador descansa como la tribu (con curandero, mejor) y se reparan las armaduras.
void cb_new_day(Combat *cb, Troop *troop);
// Enemigos, proyectiles, la curva de la mira y el cuerpo del jugador (sin modelo). Dentro de BeginMode3D.
void cb_draw_world(const Combat *cb, Props *props, const GameActions *ga, const Terrain *t, const Player *p,
                   bool player_has_model, float time);
// El jugador sin modelo importado: el cuerpo articulado, con su armadura, su ropa y el escudo, teñido con light (WHITE
// afuera; en una cueva, la luz del lugar).
void cb_draw_player_body(const Combat *cb, const GameActions *ga, Props *props, const Player *p, float time, Color light);
// Barras de vida sobre enemigos y companeros heridos. Fuera de BeginMode3D.
void cb_draw_overlay(const Combat *cb, const GameActions *ga, const Troop *troop, Camera3D cam, int w, int h);
// Vida del jugador (bajo el calor), panel de heridas (P) y aviso de abatido.
// Capturar con F a un abatido (src/game/actions_game.c decide si F va a el o a otra cosa):
// la distancia al abatido mas cercano en el ultimo cuadro, y el pedido.
#define CB_DOWNED_REACH 1.8f // m: F lo toma prisionero; H o K lo rematan
float cb_capture_dist(void);
void cb_request_capture(void);
void cb_request_bandage(void);     // como pulsar B (desde el HUD)
// El halo oscuro del ultimo aliento (vision en tunel, src/sim/health.h: last_breath_vignette), sobre la escena y
// debajo de todo el HUD: main lo dibuja antes que el resto.
void cb_draw_tunnel(const Combat *cb, int w, int h);
void cb_draw_hud(const Combat *cb, const GameActions *ga, const Troop *troop, int right_x, int y, int w, int h);
// Prueba: hace aparecer enemigos cerca del jugador ("bandidos", "culto", "arqueros"),
// o fieras por nombre ("lobos", "tigre", "jabali"...).
// Una banda en at (bandidos, culto, arqueros, jinetes o «caravana»: la escolta de una caravana).
// La guardia de la ciudad idx (src/sim/city.h): n soldados que salen de from hacia to, sabiendo donde
// esta el jugador. Si caen, la ciudad los pierde (src/game/city_game.c). Devuelve cuantos salieron.
int cb_spawn_city_guard(Combat *cb, const Terrain *t, int city, int n, Vector3 from, Vector3 to);
// Un bruto de las tierras quemadas (ENEMY_BRUTE, src/sim/quemadas.h) en (x, z), con el modelo modelo (bruto_modelo), mirando a
// yaw: ronda desde ahi (su casa) sin salir de su mancha. Devuelve su indice, o -1 si no hay lugar.
int cb_spawn_brute(Combat *cb, const Terrain *t, int modelo, float x, float z, float yaw);
// Un guerrero legendario (ENEMY_LEGEND, src/game/leyendas_game.h): el index de gente_leyendas (en species: su malla y lo que
// se hace con el), en (x, z) mirando a yaw; calm, el neutral (EN_CALM). Su indice en enemies, o -1 si no hay lugar.
int cb_spawn_legend(Combat *cb, const Terrain *t, int index, float x, float z, float yaw, bool calm);
// El ejercito de la ciudad idx (src/sim/army.h): sale de from en formacion cerrada (los paveses
// delante, los tiradores detras) hacia goal, y los carros por los flancos. punitive: es la expedicion
// de castigo. Devuelve cuantas figuras salieron.
int cb_spawn_army(Combat *cb, const Terrain *t, int city, const ArmyComp *a, Vector3 from, Vector3 goal, bool punitive);
// Los de la expedicion de castigo que siguen en pie (o abatidos) en el mundo, y si alguno llego a
// menos de r de at.
int cb_punitive_alive(const Combat *cb);
bool cb_punitive_near(const Combat *cb, Vector3 at, float r);
// La expedicion se vuelve a su ciudad (to): su formacion marcha hacia alla.
void cb_punitive_withdraw(Combat *cb, Vector3 to);
// Los de la ciudad idx en pie (la guardia y el ejercito que salio).
int cb_city_standing(const Combat *cb, int city);
// «guardia_cueva», «guerreros_cueva» y «guardia_imperial»: los que defienden una cueva habitada (src/game/cave_game.c).
void cb_spawn_party_at(Combat *cb, const char *what, Vector3 at, const Terrain *t, char *log, size_t len);
// Los enemigos en pie (ni caidos, ni abatidos, ni rehenes, ni en el hielo) a menos de r de at.
int cb_hostiles_near(const Combat *cb, Vector3 at, float r);
void cb_spawn_group(Combat *cb, GameActions *ga, const char *what, const Player *p, const Terrain *t, float dist, char *log,
                    size_t len);
// Un animal ataca a una persona: kind 0 el jugador, 1 el integrante id, 2 el enemigo id (indice).
// Un caballo bajo un jinete (enemigos a caballo, la escolta que parte montada).
void cb_draw_horse(Vector3 pos, float yaw, float speed, float time, bool hit);
void cb_beast_strike(Combat *cb, Player *p, GameActions *ga, Troop *troop, int kind, int id, Vector3 from, float dmg,
                     WoundKind wound, float venom, const char *who, char *log, size_t len, bool grapple);

#endif
