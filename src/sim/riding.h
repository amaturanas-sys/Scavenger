// La monta (C puro): la fase 6 del plan grande (docs/PLAN_GRAN_ACTUALIZACION.md).
//  - Arqueria montada: a caballo el tiro se abre con la velocidad, y mas hacia atras (el
//    disparo parto, al galope y de espaldas al blanco); la monta y la punteria lo corrigen.
//  - Carga con lanza en ristre: al galope tendido, el golpe pesa por la velocidad y derriba.
//  - El cansancio del caballo: el galope gasta su aguante, el paso y el descanso lo devuelven;
//    con hambre o sed se cansa antes. Agotado no galopa hasta recobrarse. Lo heredado (pace,
//    grit: src/sim/animals.h) lo hace mas rapido o mas resistente.
//  - Los arqueros a caballo hostigan: rodean al blanco a distancia de tiro y, si se les acercan,
//    se alejan al galope (tirando hacia atras) y vuelven.
#ifndef ESTEPA_RIDING_H
#define ESTEPA_RIDING_H

#include <stdbool.h>

#define RIDE_GALLOP 6.0f   // m/s: por encima, al galope tendido
#define PARTHIAN_ANGLE 1.75f // rad (~100°): mas lejos del rumbo, el tiro es hacia atras

// ---------------------------------------------------------------- arqueria montada
// Cuanto se abre un tiro a caballo (multiplica la dispersion del arma). speed en m/s; rel_yaw,
// lo que se aparta el tiro del rumbo del caballo (rad); riding y archery en [0, 1] (amuletos,
// tatuajes y joyas). Quieto y hacia delante da lo mismo que a pie.
float mounted_shot_spread(float speed, float rel_yaw, float riding, float archery);
// Lo mismo con el arco en la mano: saddle (RangedDef, src/sim/ballistics.h) escala lo que abre la
// montura. Con 0 (el arco compuesto reflejo) a caballo se tira como a pie; con 1, mounted_shot_spread.
float mounted_bow_spread(float speed, float rel_yaw, float riding, float archery, float saddle);
// ¿Es un disparo parto? (al galope y hacia atras)
bool shot_is_parthian(float speed, float rel_yaw);

// ---------------------------------------------------------------- carga con lanza
#define LANCE_MIN_SPEED 5.0f // m/s: mas despacio no hay carga
#define LANCE_COUCH_SECONDS 3.0f
// El daño de la lanza en ristre (0 si no va lo bastante rapido): crece con la velocidad, hasta x2,5.
float lance_charge_damage(float base, float speed);
// La probabilidad de derribar: alta al galope; un escudo que la para la baja mucho.
float lance_charge_knock(float speed, bool blocked);
// La lanza pesada (4 m, solo a caballo) derriba aun mas y rompe la formacion: tras el primero,
// alcanza a HEAVY_LANCE_BREAK mas que esten en la linea de la carga (a menos de HEAVY_LANCE_DEPTH m
// detras de el), cada uno con la mitad de la fuerza que el anterior.
#define HEAVY_LANCE_BREAK 2
#define HEAVY_LANCE_DEPTH 4.0f
float heavy_lance_knock(float speed, bool blocked);

// ---------------------------------------------------------------- el cansancio del caballo
#define MOUNT_GALLOP_COST (1.0f / 45.0f) // ~45 s de galope tendido
#define MOUNT_REGEN_WALK (1.0f / 60.0f)
#define MOUNT_REGEN_REST (1.0f / 25.0f)
#define MOUNT_RECOVER 0.35f // agotado, vuelve a galopar al recobrar esto
// Un paso del aguante [0, 1]. hunger y thirst como en Animal (> 1: con hambre o con sed); grit,
// lo heredado.
float mount_stamina_step(float stamina, bool galloping, bool moving, float hunger, float thirst, float grit, float dt);
// Agotado: sin aguante no galopa hasta recobrar MOUNT_RECOVER.
bool mount_winded(float stamina, bool was_winded);
// Cuanto corre la montura (multiplica su velocidad): lo heredado, y menos con hambre o sed.
float mount_speed_scale(float pace, float hunger, float thirst);

// ---------------------------------------------------------------- la montura bajo el jinete
// Montada, la simulacion no la mueve (src/sim/animals.c): la lleva el jinete. mount_follow la pone en (to_x, to_z), la
// gira hacia donde avanza (quieta, con el jinete: rider_yaw) y mide su velocidad (m/s, suavizada en MOUNT_SPEED_SMOOTH s)
// para el clip de su marcha (anim_quadruped). *x, *z, *yaw y *speed son los del animal (Animal: src/sim/animals.h). Un
// salto de mas de 5 m (cargar una partida, montar) no es un paso: no cambia la velocidad.
// La marcha sale de esa velocidad: por encima de MOUNT_TROT, al trote, y por encima de RIDE_GALLOP, al galope. El jinete
// va a su paso por el ride_speed de la montura (el caballo, x2,4): con sigilo, a unos 4 m/s (trote); con W, a 8-10
// (galope), y corriendo, a 17-20 (galope tendido).
#define MOUNT_SPEED_SMOOTH 0.12f
#define MOUNT_TROT 2.8f // m/s
void mount_follow(float *x, float *z, float *yaw, float *speed, float to_x, float to_z, bool moving, float rider_yaw, float dt);
// El ritmo de un clip de marcha (caminar, trotar, galopar) para que los cascos no patinen: la velocidad del animal sobre
// la natural del clip, que crece con su alto (height, m). Los clips del caballo de referencia, medidos por el avance de
// sus cascos al pisar, van a 0,75, 1 y 2,4 altos por segundo. Acotado a [MOUNT_RATE_MIN, MOUNT_RATE_MAX]; otro clip, 1.
#define MOUNT_RATE_MIN 0.6f
#define MOUNT_RATE_MAX 2.0f
float mount_gait_rate(const char *clip, float speed, float height);
// El giro del torso del jinete (rad, + como el rumbo): las caderas van con el caballo (horse_yaw) y el pecho hacia donde
// mira o golpea (look_yaw), por el camino corto y hasta RIDER_TWIST_MAX a cada lado (el disparo parto; mas atras, lo
// pone el brazo).
#define RIDER_TWIST_MAX 1.9f
float rider_twist(float look_yaw, float horse_yaw);

// La caida del caballo: el jinete herido de muerte (o derribado) sale de la silla de costado, con un empujon hacia
// arriba, y cae con la gravedad; lo que iba a galope lo lleva hacia adelante (algo mas de la mitad de la velocidad del
// caballo) y, al tocar el suelo, se arrastra un poco y frena. A los t s de caer desde from_h m (sobre el suelo), con el
// caballo a speed m/s: cuanto le falta para el suelo (h), cuanto se corrio hacia el costado (side) y hacia adelante
// (ahead), si ya toco el suelo (landed) y si ya quedo quieto (rest).
typedef struct {
    float h, side, ahead;
    bool landed, rest;
} RiderFall;
#define RIDER_FALL_UP 0.8f     // m/s hacia arriba al salir de la silla
#define RIDER_FALL_SIDE 1.6f   // m/s hacia el costado
#define RIDER_FALL_CARRY 0.6f  // la parte de la velocidad del caballo que lo lleva
#define RIDER_FALL_SLIDE 0.35f // s en que frena en el suelo (lo que se arrastra)
RiderFall rider_fall(float t, float from_h, float speed);

// ---------------------------------------------------------------- arqueros a caballo
#define HA_ORBIT 24.0f // m: rodean al blanco a esta distancia
#define HA_CLOSE 11.0f // si se les acercan a menos, se alejan
#define HA_FAR 38.0f   // y vuelven cuando estan a esta distancia
// A donde va un arquero a caballo en (ex, ez) contra un blanco en (tx, tz): rodea (dir +1 o -1,
// el sentido del giro) o se aleja. *retreat entra con lo que hacia y sale con lo que hace.
void horse_archer_goal(float ex, float ez, float tx, float tz, float dir, bool *retreat, float *gx, float *gz);

#endif
