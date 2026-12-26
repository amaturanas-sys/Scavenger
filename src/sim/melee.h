// Combate cuerpo a cuerpo (C puro): golpes, combos, patadas, escudos, agarres,
// ganchos y parry. Las mismas reglas valen para el jugador, la tribu y los enemigos.
// El jugador pelea con cuatro botones (H ataque, J parry, K bloqueo, L carga o patada; lo que hace
// cada uno depende de lo que tiene fuera: el arma, el escudo o las dos, docs/PLAN_TACTICO_Y_CUEVAS.md):
//  - golpe ligero (H) y combos: tres golpes seguidos en la ventana; con armas
//    cortas (daga, cuchillo, sable) los combos son mas rapidos; con largas (lanza,
//    espada, guja) llegan mas lejos y el remate puede tumbar;
//  - golpe pesado (mantener H): mas daño y rompe la guardia del escudo;
//  - bloqueo (K, mantenida): con escudo cubre el frente; sin escudo para con el arma, que
//    aguanta la mitad del golpe; los dos cansan (gastan aguante) al sostenerlos y con cada
//    golpe, segun su fuerza (melee_guard_cost), y sin aguante la guardia cae;
//  - parry (J; con una lanza ligera en la mano, J la arroja: src/sim/ballistics.h, throw_def):
//    el rival anuncia su golpe (levanta el arma un momento); en la ventana
//    justa, antes de que caiga, el parry le gana: con hacha o guja le engancha el
//    escudo y se lo arranca, con las manos o una daga le hace una llave y lo tumba
//    (desarmado), con las demas armas desvia el golpe y lo deja abierto, y solo con el
//    escudo (el arma enfundada) lo desvia con el escudo y lo aturde; a destiempo, el que
//    para queda expuesto;
//  - carga o patada (L): con escudo, carga que empuja y puede tumbar; sin escudo,
//    patada que aparta y desequilibra; a la carrera, con inercia, tumba incluso a
//    quien se cubre con escudo;
//  - golpe de escudo: cubriendose con el escudo (K) y atacando (H): aturde;
//  - agarre: del escudo (se lo arranca), del brazo armado (lo desarma) o de una
//    extremidad, y lo tumba con una llave; si falla, el que agarra queda expuesto;
//  - gancho: un arma con gancho (hacha, guja, alabarda, sagaris) engancha el escudo enemigo
//    y se lo hace soltar.
// Las armas de la estepa (fase 7, src/sim/combat.h): la maza abate mas (y el casco la para peor),
// el martillo del sagaris aturde, el pico perfora, y la daga de anillo afirma las llaves.
// Quien esta en el suelo no se cubre y recibe mas daño hasta que se levanta.
#ifndef ESTEPA_MELEE_H
#define ESTEPA_MELEE_H

#include <stdbool.h>

#include "actions.h"
#include "combat.h"
#include "rng.h"

typedef enum {
    MOVE_LIGHT,        // golpe (y combo)
    MOVE_HEAVY,        // golpe pesado
    MOVE_KICK,         // patada
    MOVE_RUN_KICK,     // patada con inercia (a la carrera)
    MOVE_SHIELD_BASH,  // golpe de escudo
    MOVE_SHIELD_CHARGE,// carga con escudo
    MOVE_GRAPPLE,      // agarre y llave
    MOVE_HOOK,         // enganchar el escudo
    MOVE_PARRY,        // parry (I): el intento, hasta saber como sale
    MOVE_DEFLECT,      // desvio: el golpe del rival resbala por el arma
    MOVE_BACKSTAB,     // por la espalda (H): ejecucion silenciosa (src/sim/stealth.h)
    MOVE_FINISH,       // rematar a un abatido (H)
    MOVE_COUNT
} MeleeMove;

typedef struct {
    const char *name;   // UTF-8
    const char *clip;   // animacion (assets/animaciones.tsv)
    float reach;        // m (los golpes usan el alcance del arma)
    float damage;       // daño base (los golpes usan el del arma)
    float recovery;     // s hasta poder hacer otra cosa
    WoundKind wound;
} MoveDef;

// Quien pelea, visto por las reglas.
typedef struct {
    bool shield;     // lleva escudo (y no lo solto)
    bool blocking;   // se cubre
    bool down;       // en el suelo
    bool staggered;  // desequilibrado: no se puede cubrir
    bool attacking;  // en mitad de un golpe (se le puede agarrar el brazo)
    bool armed;      // tiene arma en la mano
    float facing;    // coseno entre su frente y la direccion al rival (1 de frente)
    float strength;  // fuerza (1 normal; grandes guerreros, mas)
    float weight;    // kg de armadura (pesa: cuesta mas tumbarlo)
    float health;    // [0, 1] vida restante (herido, se resiste peor)
    bool ring;       // lleva una daga de anillo (en cualquier mano): sus llaves son mas firmes
} Fighter;

#define RING_GRAPPLE 1.35f // la daga de anillo: cuanto mas fuerte agarra

typedef enum { GRAB_NONE, GRAB_SHIELD, GRAB_WEAPON_ARM, GRAB_LIMB } GrabTarget;

typedef struct {
    bool landed;         // el movimiento conecto
    bool blocked;        // lo paro el escudo (o el arma)
    float damage;        // daño que pasa (antes de la armadura)
    WoundKind wound;
    bool knocked_down;   // al suelo
    bool staggered;      // desequilibrado un momento (sin guardia)
    bool shield_dropped; // solto el escudo
    bool disarmed;       // solto el arma
    bool attacker_staggered; // fallo el agarre o choco con otro escudo
    GrabTarget grab;
    float guard_cost;    // aguante que gasta el que se cubrio (parar con el arma cansa)
    bool pierce, crush;  // como lo para la armadura (combat_apply_strike): el pico, la maza
} MeleeResult;

const MoveDef *move_def(MeleeMove m);
// ¿El arma puede enganchar un escudo? (hacha, guja, alabarda, gancho, sagaris)
bool weapon_can_hook(const char *inv_id);
// Arma corta (combos rapidos) o larga (alcance, remate que tumba).
bool weapon_is_short(const char *inv_id);
bool weapon_is_long(const char *inv_id);
// Escala de daño del paso del combo (1, 2, 3...) y tiempo hasta el siguiente golpe.
float melee_combo_scale(int step);
float melee_combo_cooldown(const char *inv_id, float base, int step);
#define COMBO_WINDOW 0.9f // s para encadenar el siguiente golpe

// Resuelve un movimiento de att contra def. weapon: el arma usada en los golpes.
MeleeResult melee_resolve(MeleeMove m, const Fighter *att, const Fighter *def, const char *weapon, int combo_step,
                          Rng *rng);

// La guardia se cansa: sostenerla gasta aguante (GUARD_HOLD_COST por segundo: con el escudo en alto y sin golpes,
// aguanta medio minuto) y cada golpe parado, segun su fuerza (el daño que traia: un sable, unas 16; el pesado, casi el
// doble y pesa mas) y si lo para el escudo o el arma (que cansa casi el doble). Sin aguante, la guardia cae.
#define GUARD_HOLD_COST (1.0f / 30.0f)
float melee_guard_cost(float force, bool heavy, bool shield);

// Parry. El rival anuncia el golpe durante MELEE_WINDUP s (levanta el arma); el parry gana si
// llega cuando al golpe le quedan PARRY_WINDOW s o menos. A destiempo, el que para queda
// expuesto PARRY_EXPOSED s (ni se cubre ni ataca).
#define MELEE_WINDUP 0.4f
#define PARRY_WINDOW 0.25f
#define PARRY_EXPOSED 0.6f

typedef enum {
    PARRY_HOOK,    // hacha, guja, alabarda, sagaris: engancha el escudo y se lo arranca
    PARRY_GRAPPLE, // manos o daga: le toma el brazo armado, lo desarma y lo tumba
    PARRY_DEFLECT, // las demas: desvia el golpe y el rival queda abierto
    PARRY_SHIELD,  // solo el escudo en el brazo (el arma enfundada): desvia con el escudo y lo aturde
} ParryKind;

ParryKind melee_parry_kind(const char *weapon);
// El parry segun lo que esta fuera: con el arma, el del arma; solo con el escudo, el del escudo; con
// las manos libres, la llave (docs/PLAN_TACTICO_Y_CUEVAS.md, A1).
ParryKind hands_parry_kind(const Hands *h);
// El parry llega a tiempo: al golpe del rival le quedan windup_left s (0: no hay golpe en camino).
bool melee_parry_in_window(float windup_left);
// Un parry a tiempo de me contra foe (el que golpeaba): el resultado es para foe. Un agarre que
// no entra deja expuesto al que para (attacker_staggered).
MeleeResult melee_parry(ParryKind k, const Fighter *me, const Fighter *foe, Rng *rng);
// La calidad de la parada (v0.23.0): de 0, al abrirse la ventana (PARRY_WINDOW s antes del golpe), a 1, en el instante
// del golpe; fuera de la ventana, 0. Una parada perfecta (PARRY_PERFECT o mas: los ultimos 75 ms) desarma al que golpeo,
// sea cual sea la parada (melee_parry_perfect), y el rombo dorado se aviva en ella.
#define PARRY_PERFECT 0.7f
float melee_parry_quality(float windup_left);
// Lo que suma una parada perfecta (quality de PARRY_PERFECT o mas) a lo que dio melee_parry: el rival armado suelta el
// arma, salvo que la llave no haya entrado (r->landed en false).
void melee_parry_perfect(MeleeResult *r, const Fighter *foe, float quality);
// Las paradas de la gente (v0.23.0): un enemigo o uno de la tribu para el golpe de arma (ligero o pesado) que ve venir
// de frente, con la probabilidad skill (su destreza: enemy_parry_skill, squad_arms), si tiene un arma en la mano y esta
// de pie, sin desequilibrio y sin estar en mitad de un golpe. Devuelve la calidad de la parada (de 0,01 a 1), o 0 si no
// paro. Con NPC_PARRY_DISARM o mas, el que golpeo suelta el arma; si no, queda desequilibrado. Los golpes de un bruto no
// se paran (no le hace nada la parada): el juego ni lo intenta.
#define NPC_PARRY_DISARM 0.8f
float melee_npc_parry(const Fighter *def, MeleeMove incoming, float skill, Rng *rng);

// El choque de aceros: los dos golpean a la vez. Un golpe (ligero o pesado) con arma contra el golpe con arma de un
// rival al que le quedan CLASH_WINDOW s o menos para caer (la misma ventana que el parry) no entra: las hojas chocan,
// saltan chispas y ninguno se hiere; el del rival tampoco cae. Los dos rebotan (CLASH_RECOIL s sin poder golpear) y el
// combo se corta. Antes de la ventana, el golpe llega primero (y puede aturdirlo o tumbarlo); en ella, el parry (J)
// gana y el golpe empata. Sin arma (el puño, la patada, el agarre, el escudo) no hay choque.
#define CLASH_WINDOW PARRY_WINDOW
#define CLASH_RECOIL 0.5f
#define CLASH_STAGGER 0.5f // el que golpeaba ligero contra un pesado queda desequilibrado (sin herida)
bool melee_clash(MeleeMove mine, bool my_armed, MeleeMove theirs, bool their_armed, float their_windup_left);
// Quien se impone en el choque: el pesado al ligero (1: el mio; -1: el del rival; 0: parejos). El otro queda
// desequilibrado CLASH_STAGGER s.
int melee_clash_winner(MeleeMove mine, MeleeMove theirs);

// Manos: pasar el arma a la otra mano (no con escudo ni a dos manos).
bool hands_swap(Hands *h);
// El arma con la que se golpea en este paso del combo (con dos armas, alterna).
const char *hands_attack_weapon(const Hands *h, int combo_step, bool *off_hand);

#define KNOCKDOWN_SECONDS 2.5f
#define STAGGER_SECONDS 1.1f

#endif
