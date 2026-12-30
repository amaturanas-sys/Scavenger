// Que clip de animacion corresponde a cada estado (indice: assets/animaciones.tsv).
//
// El juego pide el clip por nombre al modelo importado; si el modelo no trae
// ese clip, se usa "idle". Los nombres deben existir en el indice: un test
// lo comprueba.
#ifndef ESTEPA_ANIM_INDEX_H
#define ESTEPA_ANIM_INDEX_H

#include <stdbool.h>

#include "actions.h"
#include "animals.h"

#define ANIM_IDLE "idle"

typedef struct {
    bool moving, running, sneaking, grounded;
    bool crouching;   // agachado (X)
    bool hidden;      // agachado tras la hierba alta, una roca o una mata
    bool climbing;    // subiendo por la cuerda de la trepa
    bool climb_top;   // pasando por encima del muro
    bool mounted;
    float mount_speed; // m/s de la montura (paso o galope)
    bool carrying;    // lleva un objeto en brazos
    bool sheathed;
    Grip grip;
    int doing;        // ActionId en curso, o -1
    int building;     // BuildId en el que trabaja, o -1
    bool forging;
    // Combate y salud.
    bool dead, down;  // muerto / abatido en el suelo
    bool hit;         // acaba de recibir un golpe
    int attacking;    // golpe en curso: 0 ninguno, 1..3 la serie de golpes
    bool spear;       // arma larga de asta (estocada)
    bool blocking;    // cubriendose con el escudo
    bool limping;     // herido en las piernas: cojea al caminar
    int ranged;       // apuntando: 0 no, 1 arco u honda, 2 ballesta, 3 mosquete
    int move;         // movimiento cuerpo a cuerpo en curso: 0 ninguno, MeleeMove + 1 (src/sim/melee.h)
    bool knocked;     // derribado: en el suelo un momento (patada, llave, carga)
    bool swapping;    // pasando el arma a la otra mano
    bool holding;     // sujeta a un rehen por el cuello (G con la espalda ganada)
    bool held;        // es el rehen: sujetado por el cuello
    bool guard_broken; // la guardia cae (sin aguante): el brazo del escudo, apartado
    int javelin;      // la lanza ligera: 1 en alto, lista para arrojarla (J mantenida); 2 arrojandola
    bool couched;     // a caballo: la lanza en ristre (la carga)
    bool charging;    // a caballo: al galope hacia el enemigo, con el arma en alto
    bool thrown;      // cayendo de la silla, en el aire (src/sim/riding.h, rider_fall): vivo, cae; muerto, muere
} HumanoidState;

// Clip para un humano (jugador o NPC) segun lo que esta haciendo. A caballo, el del jinete (las piernas en los
// estribos), aunque golpee, apunte o reciba un golpe: eso va del torso para arriba (anim_rider_layer).
const char *anim_humanoid(const HumanoidState *s);
// A caballo, lo que hace del torso para arriba sobre el clip del jinete (src/sim/pose.h, pose_layer), segun el arma: el
// tajo (a una mano o a dos, y el pesado), la estocada de la lanza, la lanza en ristre de la carga (quieta: la mano atras
// de la cadera y la punta adelante), la lanza ligera en alto y arrojandola, el arco tendido, el arma en alto al galope
// hacia el enemigo, y el golpe que recibe. NULL: nada (el jinete entero). *hold: la fraccion del clip en que queda quieto,
// o -1 si corre (un golpe, en la ventana que le da el juego).
const char *anim_rider_layer(const HumanoidState *s, float *hold);
#define RIDER_COUCH_HOLD 0.05f  // la estocada antes de empujar (tools/modelos/humanoide.py, _estocada): la lanza en ristre
#define RIDER_RAISE_HOLD 0.65f  // el primer tajo a una mano con el sable arriba: la carga
#define RIDER_RAISE2_HOLD 0.2f  // y el de dos manos, con el arma arriba y atras
// ¿El clip se repite (caminar, idle) o se juega una vez y queda en su ultimo cuadro (un golpe, morir)? La columna
// bucle de assets/animaciones.tsv (una prueba lo compara).
bool anim_loops(const char *clip);
// ¿Es un golpe (ataque o movimiento cuerpo a cuerpo)? Se juega entero en la ventana que le da el juego.
bool anim_is_stroke(const char *clip);
// ¿Con este clip el cuerpo queda en el suelo (abatido, derribado)?
bool anim_on_ground(const char *clip);
// Desde cuando corre el clip to, que reemplaza a from en time: desde time (su primer cuadro) o, si es morir y el cuerpo ya
// estaba en el suelo (anim_on_ground), desde ANIM_ENDED s antes. Ya cayo: queda en el ultimo cuadro de morir (no se
// repite), fundido desde donde estaba, sin levantarse para volver a caer (src/world/props.c, AnimTrack).
#define ANIM_ENDED 3600.0f
float anim_switch_start(const char *from, const char *to, float time);
// Clip de una accion individual en curso.
const char *anim_for_action(ActionId a);
// Clip de un cuadrupedo segun su estado.
const char *anim_quadruped(const Animal *a);
// Clip de un ave (rig "ave"): posada, en vuelo, en picado.
const char *anim_bird(const Animal *a);
// El clip de cualquier animal (cuadrupedo o ave segun la especie).
const char *anim_animal(const Animal *a);
// Clip de una fiera en pelea (lobos y otros depredadores enemigos).
const char *anim_quadruped_fight(float speed, bool attacking, bool hit, bool dead);
// Postura de reposo segun la empunadura.
const char *anim_grip(Grip g, bool sheathed);

// ---- La liebre anda a saltos
// Su clip "caminar" (tools/modelos/rigs.py lo arma con esta ventana: LIEBRE_CLIPS): sentada, empuja, vuela, cae sobre las
// manos y se vuelve a sentar. El salto, de HOP_FROM a HOP_TO del clip, dura siempre lo mismo y mide HOP_STRIDE m:
// despacio, se queda mas tiempo sentada entre uno y otro. La simulacion la mueve pareja; el juego la dibuja corrida
// (HopFrame.ahead) y con el cuadro del salto (HopFrame.clip).
#define HOP_FROM 0.40f  // la fraccion del clip en que empuja
#define HOP_TO 0.88f    // y en la que ya cayo y esta sentada
#define HOP_STRIDE 0.8f // m de cada salto
typedef struct {
    float clip;  // la fraccion del clip [0, 1) que se dibuja
    float ahead; // m: cuanto adelantar el dibujo de donde esta en la simulacion (+, hacia donde mira)
} HopFrame;
// ¿Ese animal anda a saltos con ese clip? (la liebre al paso)
bool anim_hops(Species s, const char *clip);
// El cuadro de un salto. cycle: la vuelta en curso (crece speed * dt / HOP_STRIDE: un salto por vuelta); seconds: lo
// que dura el clip a su ritmo. Sentada, el primer cuadro y el cuerpo quieto; en el aire, el salto entero. El dibujo va
// por delante y por detras de la simulacion por igual (en promedio, en el mismo lugar).
HopFrame anim_hop_frame(float cycle, float speed, float seconds);

#endif
