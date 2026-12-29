// La gente del mundo con las 67 mallas de IMPORTED/CHARACTERS (docs/PLAN_BIBLIOTECAS_Y_MONTURA.md, fase 3) y la del
// remero de las naves (#68, del PR #207): que cuerpo lleva cada persona segun lo que hace y donde vive, de que colores,
// y los guerreros legendarios.
//
// El reparto lo decidio el usuario el 29/11:
// - #18 a #21, solo los bandidos y los asesinos, fuera del desierto. La exclusion va en un sentido: los bandidos tambien
//   llevan las generales;
// - #22 a #25, solo los comerciantes de las caravanas (que tambien llevan las generales);
// - #26 a #36, la gente del desierto, en todos sus oficios. Los bandidos del desierto llevan solo estas, con el turbante
//   negro o rojo;
// - #41 a #44, la gente de los glaciares del altiplano;
// - #60 a #63 (piel de lobo) y #64 a #67 (piel de oso), los guerreros legendarios: no salen en el reparto comun;
// - #68, el remero (GENTE_REMERO): tampoco sale en el reparto; lo sientan las naves en sus bancadas (botes_game.c);
// - las demas, generales, en todo el mundo. Las de mujer, en los papeles de mujer;
// - los niños, las generales (o las de su region) a menor escala, sin las de bandidos ni las de guerreros.
// Donde hay mallas de la region (el desierto y los glaciares), la gente lleva esas. Las propias de un papel (las de los
// bandidos, las de los comerciantes) salen la mitad de las veces. Todo sale del id de la persona: la misma persona lleva
// siempre el mismo cuerpo y los mismos colores. Logica pura, sin raylib.
#ifndef ESTEPA_GENTE_H
#define ESTEPA_GENTE_H

#include <stdbool.h>
#include <stdint.h>

#include "champion.h"
#include "world.h"

#define GENTE_MALLAS 68
#define GENTE_REMERO 68            // la malla del remero de las naves
#define GENTE_PROPIAS 0.5f         // cuantas veces lleva un papel sus mallas propias, si tambien puede llevar otras
#define GENTE_NINO_ESCALA 0.7f     // los niños: 1,2 m sobre 1,7 m (personaje.npc.nino)
#define GENTE_ORIGINAL 0.25f       // cuantos llevan los colores de su imagen, sin cambiarlos
#define GENTE_LEYENDA_CELDA 512.0f // m de lado de la celda de los legendarios
#define GENTE_LEYENDA_CHANCE 0.06f // que una celda tenga uno
#define GENTE_PREFIERE_MORIR 0.35f // vencido, que prefiera morir a sumarse a la tropa

// Lo que hace la persona: decide que mallas puede llevar. Crece al final.
typedef enum {
    GENTE_TRIBU,       // la gente de la tropa y de las tribus que no pelea: cazadores, cocineros, pastores, curanderos
    GENTE_GUERRERO,    // los que pelean de la tropa y de las tribus: guardias, soldados, lugartenientes
    GENTE_BANDIDO,     // los bandidos: a pie, arqueros y jinetes (ENEMY_BANDIT, ARCHER, RIDER, HORSE_ARCHER)
    GENTE_ASESINO,     // todavia no hay asesinos en el juego
    GENTE_CULTO,       // el culto: fanaticos y captores
    GENTE_SOLDADO,     // los soldados de los reinos y los guardias de las ciudades
    GENTE_COMERCIANTE, // los mercaderes de las caravanas
    GENTE_ESCOLTA,     // la escolta de las caravanas
    GENTE_CIUDADANO,   // la gente de las ciudades
    GENTE_CAMPESINO,   // los campesinos de los campos
    GENTE_PRISIONERO,  // los prisioneros de las cuevas
    GENTE_ROL_COUNT
} GenteRol;

typedef enum { LEYENDA_NO, LEYENDA_LOBO, LEYENDA_OSO } GenteLeyenda;

typedef struct {
    unsigned solo;     // los papeles que la llevan (1u << GenteRol); 0: cualquiera
    unsigned regiones; // donde aparece (1u << Region); 0: en todas
    GenteLeyenda leyenda;
    bool mujer;
    bool guerrero; // con casco o coraza, o legendaria: los niños no la llevan
    bool remero;   // la del remero de las naves (GENTE_REMERO): fuera del reparto
} GenteMalla;

// Las marcas de la malla #numero (de 1 a GENTE_MALLAS); fuera de eso, todo en cero.
GenteMalla gente_malla(int numero);

typedef struct {
    int numero;   // la malla (de 1 a GENTE_MALLAS); 0 si ninguna sirve
    float escala; // 1, o GENTE_NINO_ESCALA
} GenteCuerpo;

// El cuerpo de la persona `id` con su papel, de su region (la de su hogar: la de su ciudad o la de su caravana, no la
// de donde esta ahora). mujer: si lo es (en la tropa, troop_name_is_woman). Si no hay malla de mujer (o de hombre) que
// sirva, la que haya; los bandidos del desierto llevan la ropa del desierto aunque no sea de su sexo.
GenteCuerpo gente_cuerpo(uint32_t id, GenteRol rol, Region region, bool mujer, bool nino);

// Las capas de color de la gente: el shader de modelos pinta cada una con la paleta de la persona. Cada texel de la
// textura de una persona lleva la suya en el alfa (254 la piel, 253 el pelo... 247 las pieles; 255, ninguna:
// tools/modelos/personajes.py).
enum { CAPA_PIEL, CAPA_PELO, CAPA_TOCADO, CAPA_ROPA1, CAPA_ROPA2, CAPA_CUERO, CAPA_METAL, CAPA_PIELES, GENTE_CAPAS };
#define GENTE_SIN_CAPA 0xffffffffu // la persona no lleva esa capa (gente_base)

// El color medio de cada capa (0xRRGGBB, o GENTE_SIN_CAPA) en la textura de la malla #numero, sobre el que el juego
// la tiñe (src/sim/gente_capas.inc, de tools/modelos/personajes.py armar). NULL fuera de 1..GENTE_MALLAS.
const unsigned *gente_base(int numero);

// El papel de un integrante de la tropa por su oficio (Role, src/sim/troop.h): los guardias, los lugartenientes y los
// soldados pelean (GENTE_GUERRERO); los demas, GENTE_TRIBU.
GenteRol gente_rol_oficio(int role);
// El de un enemigo (EnemyKind, src/sim/combat.h): bandidos, culto o soldados de los reinos.
GenteRol gente_rol_enemigo(int kind);

// Los colores de la persona `id`, 0xRRGGBB por capa: la piel y el pelo segun su region; la ropa y el tocado (turbante,
// capucha o gorro) con los tintes de la epoca (lana cruda, rubia, indigo, ocre, gualda y negro). El turbante de los
// bandidos del desierto, negro o rojo. Devuelve false si la persona lleva los colores de su imagen (GENTE_ORIGINAL de
// ellos), salvo el turbante de los bandidos del desierto, que siempre se pinta.
bool gente_colores(uint32_t id, GenteRol rol, Region region, unsigned out[GENTE_CAPAS]);

typedef enum { ACTITUD_HOSTIL, ACTITUD_NEUTRAL, ACTITUD_AMIGO } GenteActitud;

typedef struct {
    bool hay;
    int numero; // la malla: #60 a #63 (lobo) o #64 a #67 (oso)
    float x, z; // donde esta, en metros del mundo
    GenteActitud actitud;
    uint32_t id; // el de la persona: sus colores y si prefiere morir
} GenteLegendario;

// El guerrero legendario de la celda (cx, cz) del mundo de esa semilla, si hay uno: raro, y decidido por la semilla y
// la celda, sin azar compartido. region: la del centro de la celda. Los de piel de lobo andan por la estepa, el bosque,
// el altiplano y los fiordos; los de piel de oso, por el bosque, el altiplano y los fiordos. En el desierto, ninguno.
// La actitud: hostil (pelea), neutral (sigue su camino y pelea si lo atacan) o amigo (se puede hablar con el).
GenteLegendario gente_legendario(uint32_t semilla, int cx, int cz, Region region);

// Vencido (abatido, no muerto), si prefiere morir a sumarse a la tropa. Siempre lo mismo para el mismo id.
bool gente_prefiere_morir(uint32_t id);

#define GENTE_LEYENDAS_MAX 32        // las partidas guardan lo hecho con cada uno en una mascara de 32 (GameActions.leyendas)
#define GENTE_LEYENDA_LEJOS 300.0f   // m entre dos legendarios
#define GENTE_LEYENDA_CAMPAMENTO 600.0f // m del campamento inicial (el origen), como minimo

// Los guerreros legendarios del mundo w: los de gente_legendario en las celdas de la tierra, en un orden fijo (las celdas
// de norte a sur y, en cada fila, de oeste a este). Cada uno queda en seco (world_footprint_dry), donde se llega, por
// debajo de la nieve de todo el año, fuera del desierto, lejos del campamento inicial, de los pueblos, de las tribus, de
// los lugares (y de las tierras quemadas), de las cuevas, de las guaridas y de los otros legendarios. Si su punto no
// sirve, el que sirva mas cerca en anillos alrededor; si ninguno, esa celda queda sin legendario. Devuelve cuantos (hasta
// GENTE_LEYENDAS_MAX). Se arma una vez por mundo: el juego lo guarda (src/game/leyendas_game.c).
int gente_leyendas(const World *w, GenteLegendario out[GENTE_LEYENDAS_MAX]);

// El gran guerrero (src/sim/champion.h) que es el legendario l al sumarse a la tropa: su historia y sus dones salen de su
// id (siempre los mismos), sin la gran talla (su malla es de talla comun), con nombre de hombre (su malla lo es) y con
// fuerza o aguante; su sobrenombre, el de su piel (Piel de Lobo, Piel de Oso), y su malla (Champion.persona), la suya.
void gente_leyenda_campeon(const GenteLegendario *l, Champion *c);

#endif
