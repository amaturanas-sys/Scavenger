// Fauna del mundo (C puro; posiciones en el plano XZ, el juego pone la altura
// del terreno y el modelo del inventario). Cinco clases de animales:
//  - monturas (caballo, mula, burro, buey, camello, elefante): presas que se
//    doman con el lazo y se montan con silla;
//  - depredadores domables (lobo, perro, tigre, puma, halcon, cuervo): hostiles;
//    se doman peleando hasta debilitarlos, con el lazo y dandoles de comer;
//  - hostiles (oso, hiena, coyote, jabali): atacan siempre, no se doman;
//  - presas salvajes (antilope, reno, gacela, ciervo, liebre, ibice): se cazan;
//  - ganado (cabra, becerro): se pastorea, da leche, carne y piel;
//  - acuaticos y anfibios: el cocodrilo embosca desde el agua (no se aleja de su
//    orilla); la tortuga marina huye al agua, donde los de tierra no la alcanzan;
//  - pequeños venenosos (vibora, escorpion, araña): muerden si te acercas y
//    dejan veneno (src/sim/health.h); no persiguen lejos de su guarida.
//
// Relaciones entre animales:
//  - sociales: pastan en grupo y se mantienen juntos; los cazadores sociales
//    eligen la misma presa y la rodean; la alarma se contagia al grupo;
//  - solitarios: los cazadores acechan despacio (cuesta mas notarlos) y saltan
//    de cerca; dos adultos de la misma especie en el mismo territorio pelean y
//    el perdedor se marcha (rivalidad);
//  - huida: las presas huyen de los depredadores que notan, y de las personas
//    solo si les hicieron daño (a ellas o a su grupo). Depredadores y hostiles
//    no huyen salvo con la vida critica.
#ifndef ESTEPA_ANIMALS_H
#define ESTEPA_ANIMALS_H

#include <stdbool.h>

#include "body.h"
#include "health.h"
#include "rng.h"

typedef enum {
    // Monturas.
    SPECIES_HORSE,
    SPECIES_MULE,
    SPECIES_DONKEY,
    SPECIES_OX,
    SPECIES_CAMEL,
    SPECIES_ELEPHANT,
    // Depredadores domables.
    SPECIES_WOLF,
    SPECIES_DOG,
    SPECIES_TIGER,
    SPECIES_PUMA,
    SPECIES_FALCON,
    SPECIES_RAVEN,
    // Siempre hostiles.
    SPECIES_BEAR,
    SPECIES_HYENA,
    SPECIES_COYOTE,
    SPECIES_BOAR,
    // Presas salvajes.
    SPECIES_ANTELOPE,
    SPECIES_REINDEER,
    SPECIES_GAZELLE,
    SPECIES_DEER,
    SPECIES_HARE,
    SPECIES_IBEX,
    // Ganado.
    SPECIES_GOAT,
    SPECIES_CALF,
    // Acuaticos y anfibios.
    SPECIES_CROCODILE, // hostil: embosca desde el agua
    SPECIES_TURTLE,    // presa: huye al agua
    // Pequeños y venenosos (hostiles si los pisas).
    SPECIES_SNAKE,
    SPECIES_SCORPION,
    SPECIES_SPIDER,
    // Al final para no mover los numeros de las partidas guardadas.
    SPECIES_EAGLE, // rapaz grande: caza en picado y se lleva la presa
    SPECIES_SHEEP, // ganado: el rebaño del campamento, con su pelaje (src/sim/coats.h)
    SPECIES_COUNT
} Species;

typedef enum { CLASS_MOUNT, CLASS_TAMEABLE, CLASS_HOSTILE, CLASS_PREY, CLASS_LIVESTOCK } AnimalClass;

// Donde vive (para que aparezca), segun la region (src/sim/world.h): estepa, desierto, frio
// (altiplano), bosque, costa de fiordos; agua: orillas de los lagos.
enum { HAB_STEPPE = 1, HAB_DESERT = 2, HAB_COLD = 4, HAB_WATER = 8, HAB_FOREST = 16, HAB_COAST = 32 };

typedef struct {
    const char *name;  // UTF-8
    const char *model; // id del inventario de assets
    AnimalClass cls;
    float speed;       // m/s a la carrera
    float walk;        // m/s al paso
    float size;        // m de largo (cabeza y cuerpo, sin la cola; los mas grandes de la especie, docs/TAMANOS.md):
                       // un depredador caza presas de hasta hunt_max
    float hp, damage, reach, cooldown;
    WoundKind wound;
    float sense;       // m: nota a depredadores (presa) u objetivos (cazador)
    float tame_chance; // monturas: probabilidad del lazo
    bool rideable;
    float ride_speed;  // multiplica la velocidad del jinete
    bool social;       // vive en grupo
    bool flier;        // ave
    bool defends;      // herido, embiste en vez de huir
    float hunt_max;    // talla maxima de presa (0: no caza)
    int meat, hide, milk; // al despiezar (carne, pieles) y leche por dia
    int group_min, group_max;
    int habitat;       // HAB_*
    float rarity;      // peso al elegir que aparece (mayor, mas comun)
    bool aquatic;      // nada: entra al agua (y alli no lo alcanzan los de tierra)
    float venom;       // veneno por mordedura o picadura (vida que quita poco a poco)
    float leash;       // m: no persigue mas alla de esto desde su guarida (0: sin limite)
} SpeciesDef;

typedef enum {
    ANIMAL_WILD,
    ANIMAL_BOUND,   // atado con el lazo, esperando comida (depredadores domables)
    ANIMAL_TAMED,   // domado: sigue a la tribu
    ANIMAL_SADDLED, // domado y ensillado: se monta
    ANIMAL_DEAD,
} AnimalState;

typedef enum {
    MODE_GRAZE,  // deambula o pasta
    MODE_FLEE,   // huye
    MODE_STALK,  // acecha (solitario, despacio)
    MODE_CHASE,  // persigue a la carrera
    MODE_EAT,    // come una presa abatida
    MODE_RIVAL,  // pelea con un rival de su especie
    MODE_FOLLOW, // sigue al jugador (domado, ganado pastoreado)
    MODE_DRINK,  // con sed: va a la orilla (tx, tz) y bebe desde tierra
    // La conducta de los canidos (perro, lobo, coyote, hiena) y de las fieras contra personas (v0.26.0):
    MODE_SLEEP,   // echado de dia junto a su cuenco (canido o fiera domada de tierra): cuesta verlo
    MODE_ESCORT,  // junto a un comandante (persona enemiga) hasta que ve a quien atacar
    MODE_CHARGE,  // carga directa y rapida contra una persona, en zigzag
    MODE_LUNGE,   // salto hacia la persona; si al caer sigue cerca, la agarra
    MODE_GRAPPLE, // agarrado a una persona: la muerde cada ANIMAL_GRAPPLE_TICK s hasta que muera uno
    MODE_SHELTER, // con tiempo duro (ventisca o tormenta): guarecido en una cueva, una roca o un arbol
} AnimalMode;

// Lo menos que vadea un animal de tierra (m); los grandes, mas (species_wade). Mas hondo nadan: al huir, al
// perseguir o siguiendo a la tribu cruzan un agua angosta (un rio); pastando, la rodean (docs/AGUA.md, fase 3).
#define ANIMAL_WADE_MAX 0.3f
#define ANIMAL_NARROW_WATER 40.0f // m: un agua con tierra a menos de esto (en la direccion del paso) se cruza
#define ANIMAL_SUNK_COLD 2.5f     // vida por segundo que quita el agua helada a quien cayo por el hielo
// La caza de los canidos y las fieras contra personas (v0.26.0): dormir, escoltar, carga en zigzag, salto y agarre.
#define ANIMAL_SLEEP_SENSE 0.35f  // multiplica el sentido mientras duerme (y el sigilo, otra vez 0,45): una persona
                                  // enemiga o una fiera salvaje a menos de eso lo despierta (el peligro)
#define ANIMAL_PAIR_RANGE 26.0f   // m: a esto sigue a un comandante enemigo
#define ANIMAL_CHARGE_BOOST 1.12f // la carga directa corre mas que la carrera normal
#define ANIMAL_EVADE_AMP 1.8f     // m: cuanto se aparta de la linea recta, a un lado y a otro
#define ANIMAL_EVADE_RATE 5.2f    // rad/s: rapidez del zigzag
#define ANIMAL_LUNGE_RANGE 4.6f   // m: distancia a la que salta sobre una persona
#define ANIMAL_LUNGE_SECONDS 0.42f
#define ANIMAL_LUNGE_SPEED 1.45f  // multiplica la carrera durante el salto
#define ANIMAL_GRAPPLE_REACH 1.15f // m: al caer, si la persona sigue a esta distancia, se agarra (a pie: a quien va
                                   // montado no se le agarra, lo muerde al paso; si monta, lo suelta)
#define ANIMAL_GRAPPLE_DIST 0.8f  // m: a esta distancia queda del cuerpo agarrado
#define ANIMAL_GRAPPLE_TICK 0.65f // s entre mordiscos del agarre
#define ANIMAL_GRAPPLE_DAMAGE 0.5f // fraccion del daño de la mordedura por cada mordisco del agarre
#define ANIMAL_GRAPPLE_GUARD 0.35f // fraccion del daño del agarre si el jugador mantiene la guardia
#define ANIMAL_HOWL_SECONDS 0.8f  // s de aullido al morir dormido a manos de una persona
// Manadas y tiempo duro (v0.26.0): los cazadores sociales de tierra (canidos y demas jaurias) rondan el mundo y cazan
// en manada; los solitarios (tigre, puma, oso) se quedan en su territorio. Con ventisca o tormenta, los animales de
// tierra se guarecen en una cueva, bajo una roca o bajo un arbol.
#define ANIMAL_PACK_ROAM 110.0f    // m: rumbo maximo de cada tramo de ronda de una manada
#define ANIMAL_PACK_HUNGER 0.35f   // hambre desde la que un cazador de manada sale a cazar (el solitario, 0,5)
#define ANIMAL_SHELTER_RANGE 90.0f // m: a esto busca un refugio para el tiempo duro

// Objetivo: un animal (indice) o una persona (indice en FaunaCtx.humans).
typedef enum { TGT_NONE, TGT_ANIMAL, TGT_HUMAN } TargetKind;

typedef struct {
    bool used;
    Species species;
    AnimalState state;
    AnimalMode mode;
    float x, z, yaw;
    float alt;            // aves: altura de vuelo sobre el suelo
    float home_x, home_z; // centro de su territorio (o donde lo dejo el pastor)
    float tx, tz;         // destino al deambular
    float flee_x, flee_z; // de donde huye
    float timer;          // hasta elegir otro destino
    bool fleeing;
    bool ridden;
    float speed;          // m/s en el ultimo paso (para la animacion)
    Health h;
    int group;            // grupo (manada, rebaño); -1 solitario
    TargetKind tkind;
    int target;
    float cooldown, attack_anim, hit_anim;
    float alert;          // s: asustado (huye de lo que lo asusto)
    float fear_humans;    // s: huye de las personas (le hicieron daño)
    float hunger;         // [0, 1+]: con hambre (> 0.5) un cazador sale a cazar
    float thirst;         // [0, 2]: los de la tribu beben junto al agua (src/sim/water.h)
    float stamina;        // [0, 1]: la carrera cansa (la manada caza por agotamiento)
    float rival_timer;    // s: pelea de rivales en curso
    float clock;          // s de vida (aves domadas: vuelo en circulos)
    float bound_timer;    // s: atado; si no come, se suelta
    float corpse;         // s que lleva muerto
    float eaten;          // [0, 1]: cuanto se comieron del cadaver
    bool butchered;       // despiezado
    bool milked;          // ordeñado hoy
    bool weakened;        // con poca vida: el lazo puede atarlo
    bool killed_by_human; // muerto a manos de una persona (para el registro)
    // La cria (v0.7.1): sexo, lo heredado, la edad y la preñez. En cero en las partidas viejas.
    unsigned char sex;    // SEX_UNSET (se asigna solo en fauna_update), SEX_FEMALE o SEX_MALE
    float pace;           // velocidad heredada: +-TRAIT_MAX sobre la de su especie (montado)
    float grit;           // aguante heredado: +-TRAIT_MAX (montado, se cansa menos)
    float foal;           // dias que le faltan para ser adulto (0: adulto); el potro no se monta
    float pregnant;       // dias que le faltan para parir (0: no esta preñada)
    float sunk;           // s que le quedan forcejeando en el agua helada (cayo por el hielo, v0.11.2); 0: no
    // La raza (v0.22.0): la de la montura comprada (MountBreed + 1, con su modelo); 0, la de su especie (el modelo de su
    // especie o su variante _2, por su hueco). En cero en las partidas viejas.
    unsigned char breed;
    // Encerrado en un corral (v0.22.0, AnimalPen): el que tiene adentro su casa (home_x, home_z: el medio del corral). En
    // cero en las partidas viejas.
    bool penned;
} Animal;

// Los corrales (v0.22.0, el que se construye en el campamento: BUILD_CORRAL): el rectangulo de su cerca en el suelo, su
// medio, su giro (como el del modelo: lo local (u, v) queda en (x + u cos yaw + v sin yaw, z - u sin yaw + v cos yaw)) y
// la mitad de su largo (u) y de su ancho (v), en m. La tranquera, en el medio del lado +u. Un animal de la tribu encerrado
// (Animal.penned) no sale: pasta adentro, bebe del bebedero, no sigue al jugador ni huye, y los cazadores no lo cazan.
typedef struct {
    float x, z, yaw;
    float hl, hw;
} AnimalPen;
#define PEN_MAX 8       // corrales a la vez
#define PEN_MARGIN 0.8f // m de la cerca adentro: lo que no pisan los encerrados
#define PEN_GATE 1.0f   // m de la mitad de la tranquera (los postes, a 1 m del medio del lado: buildkit.c, corral)
#define PEN_FENCE 0.12f // m de la mitad del grueso de la cerca, para chocar con ella
#define PEN_WALLS 5     // los tramos de la cerca: atras, los dos costados y los dos de la tranquera

// Personas cerca de la fauna (jugador, tribu, enemigos). El indice 0 suele ser el jugador.
typedef struct {
    float x, z;
    bool down;     // abatida: los animales la ignoran
    bool sneaking; // acechando: cuesta mas verla
    bool enemy;    // enemigo de la tribu: los animales domados la atacan
    bool hurt;     // malherida o sangrando: los cuervos la rondan
    bool mounted;  // a caballo: los canidos no se le agarran (la muerden al paso) y sueltan al que monta
} FaunaHuman;

typedef struct {
    const FaunaHuman *humans;
    int human_count;
    float px, pz;       // jugador (lo siguen los domados y el ganado)
    bool player_moving; // pastorear: el ganado sigue al jugador que camina cerca
    float camp_x, camp_z;
    bool night;
    // Profundidad del agua en (x, z) (<= 0 en seco); NULL: no hay agua.
    float (*water_depth)(void *ud, float x, float z);
    void *water_ud;
    bool grass;         // hay pasto (sin nieve): los herbivoros domados pastan solos
    bool caravan;       // la tribu va en marcha (migra): el ganado y las monturas de la tribu la siguen
    // El hielo en (x, z) [0, 1] (con ICE_WALKABLE se camina, y puede romperse); NULL: no hay hielo. Con el mismo
    // water_ud. water_depth da 0 sobre el hielo que aguanta.
    float (*ice)(void *ud, float x, float z);
    // Las tierras quemadas (src/sim/quemadas.h), con el mismo water_ud: cuanto esta quemado (x, z) [0, 1], y el caido mas
    // cercano a (x, z), hasta range m (true si hay uno: en *cx, *cz). NULL: no hay. Los animales salvajes las rodean y
    // salen de ellas; los carroñeros (species_carrion), con hambre, entran a comer de los caidos.
    float (*burnt)(void *ud, float x, float z);
    bool (*carrion)(void *ud, float x, float z, float range, float *cx, float *cz);
    // Los corrales (v0.22.0): los encerrados quedan adentro del suyo. NULL: ninguno.
    const AnimalPen *pens;
    int pen_count;
    // El tiempo duro (src/sim/climate.h, climate_harsh): los animales de tierra buscan refugio. shelter: el refugio
    // natural mas cercano a (x, z), hasta range m (true con el punto donde meterse: sx, sz; una cueva, una roca o un
    // arbol); NULL: no hay refugios. Sin refugio cerca siguen con lo suyo.
    bool harsh;
    bool (*shelter)(void *ud, float x, float z, float range, float *sx, float *sz);
} FaunaCtx;

typedef enum {
    FEV_BITE_HUMAN,  // un animal ataca a una persona (el juego aplica el daño)
    FEV_KILL,        // un depredador abatio una presa
    FEV_RIVAL_WON,   // un rival echa a otro de su territorio
    FEV_BREAK_FREE,  // un animal atado se solto del lazo
    FEV_PREY_ALARM,  // una presa noto a un cazador y su grupo huye
    FEV_HUNGRY,      // un animal de la tribu tiene hambre (pasto, forraje o carne)
    FEV_STARVED,     // un animal de la tribu se fue por hambre (vuelve a ser salvaje)
    FEV_THIRSTY,     // un animal de la tribu tiene sed (llevalo al agua o dale de beber)
    FEV_PARCHED,     // un animal de la tribu se fue por sed
    FEV_ICE,         // rompio el hielo y cayo al agua helada (forcejea: sunk)
    FEV_DROWNED,     // se ahogo bajo el hielo
    FEV_DEATH_HOWL,    // murio durmiendo a manos de una persona: aulla; no avisa a la gente
    FEV_GRAPPLE_START, // se echo encima de una persona y la agarro
    FEV_GRAPPLE_BITE,  // mordisco del agarre (cada ANIMAL_GRAPPLE_TICK s)
} FaunaEventKind;

typedef struct {
    FaunaEventKind kind;
    int animal; // quien
    int other;  // a quien (animal o persona)
    float damage;
    WoundKind wound;
    float venom;
} FaunaEvent;

#define FAUNA_EVENTS_MAX 32
typedef struct {
    FaunaEvent ev[FAUNA_EVENTS_MAX];
    int n;
} FaunaEvents;

const SpeciesDef *species_def(Species s);
bool species_is_prey(Species s); // presa de los cazadores (monturas, presas y ganado)
// Canidos: el lobo, el perro asilvestrado, el coyote y la hiena. Los salvajes (ferales) cazan y rondan en manada,
// siguen a un comandante enemigo y atacan con carga en zigzag, salto y agarre (MODE_ESCORT, MODE_LUNGE, MODE_GRAPPLE).
bool species_canid(Species s);
// Cazador social de tierra (manada): lobo, perro, coyote, hiena. Ronda el mundo en manada y caza desde
// ANIMAL_PACK_HUNGER; los solitarios (tigre, puma, oso) son territoriales y se quedan cerca de su guarida.
bool species_pack_hunter(Species s);
// Duerme de dia junto a su cuenco: el canido domesticado y la fiera domada de tierra (animal_domestic y de caza, no
// aves). Solo ellos duermen junto al cuenco; los animales salvajes no duermen.
bool animal_sleeps_at_bowl(const Animal *a);
// Daño de un mordisco del agarre: la guardia del jugador lo deja en ANIMAL_GRAPPLE_GUARD (0,35).
float animal_grapple_damage(float base, bool guarding);
// Come de los muertos: el lobo, el perro salvaje, la hiena y el coyote entran a las tierras quemadas por los caidos.
bool species_carrion(Species s);
#define FAUNA_BURNT_AVOID 0.2f    // lo quemado (FaunaCtx.burnt) desde donde los demas no van
#define FAUNA_CARRION_RANGE 120.0f // m: a esto huele el carroñero a los caidos
#define FAUNA_CARRION_HUNGER 0.4f  // y con esta hambre va por ellos
// Hasta donde vadea (m, de ANIMAL_WADE_MAX a 1,2) y cuanto pesa (kg) un animal de esa talla.
float species_wade(const SpeciesDef *d);
float species_mass(const SpeciesDef *d);
// Busca una especie por el final de su id ("lobo", "caballo_estepario"); -1 si no.
int species_find(const char *name);

// Las razas de las monturas: los modelos de cada especie que se monta (animal.montura.* en assets/inventario.tsv). Tres
// caballos de la estepa y el de guerra, mas alto y mas caro; los dos camellos bactrianos y el dromedario del desierto; la
// mula y los dos burros. Las monturas de adorno (los corrales de las ciudades, los campamentos de las tribus, las
// caravanas y los carros: fg_draw_deco_mount en src/game/fauna_game.c) eligen la suya por el lugar y la region
// (mount_breed_for). Crecen al final.
typedef enum {
    BREED_STEPPE,
    BREED_STEPPE_2,
    BREED_STEPPE_3,
    BREED_WARHORSE,
    BREED_BACTRIAN,
    BREED_BACTRIAN_2,
    BREED_DROMEDARY,
    BREED_MULE,
    BREED_DONKEY,
    BREED_DONKEY_2,
    BREED_COUNT
} MountBreed;
typedef struct {
    Species species;
    const char *model; // el id del inventario
    const char *name;  // UTF-8, para traducir (N_)
    float value;       // plata que vale, mansa y con su silla (el precio en el mercado sale de aqui: src/sim/trade.h)
} BreedDef;
const BreedDef *breed_def(MountBreed b); // NULL si no es una raza
// Donde esta una montura de adorno: en una capital, en una aldea, en un campamento de tribu, en la escolta de una
// caravana, cargando en ella o tirando del carro de un ejercito.
typedef enum { MPLACE_CAPITAL, MPLACE_VILLAGE, MPLACE_TRIBE, MPLACE_ESCORT, MPLACE_CARAVAN, MPLACE_ARMY } MountPlace;
// La raza de una montura de adorno en la region (Region de src/sim/world.h) y el lugar, siempre la misma para el mismo
// id. La carga de las caravanas va en camellos; en el desierto hay camellos y dromedarios. En las capitales y los
// ejercitos, la mitad son caballos de guerra; en las aldeas, la mitad, mulas y burros.
MountBreed mount_breed_for(int region, MountPlace place, uint32_t id);

void animal_init(Animal *a, Species s, float x, float z);

// El corral de pens (n) que tiene adentro a (x, z), a margin m o mas de su cerca (negativo: hasta -margin m afuera); -1 si
// ninguno.
int animal_pen_at(const AnimalPen *pens, int n, float x, float z, float margin);
// Donde esta la tranquera de un corral: el medio del lado +u, sobre la cerca.
void animal_pen_gate(const AnimalPen *pen, float *x, float *z);
// Encerrar un animal de la tribu (domado o ensillado, sin jinete) en el corral: su casa pasa a ser el medio del corral, y
// entra (por la tranquera, si viene de afuera). false si no es de la tribu o lo montan.
bool animal_pen_in(Animal *a, const AnimalPen *pen);
// Sacarlo del corral: vuelve a seguir al jugador; su casa, (home_x, home_z) (el campamento).
void animal_pen_out(Animal *a, float home_x, float home_z);
// Cuantos animales caben en un corral: uno cada 8 m2 (12 en el de 10 x 10 m).
int animal_pen_room(const AnimalPen *pen);
// Los tramos de la cerca, para chocar con ella: el medio de cada uno (x, z, en el mundo) y la mitad de su largo a lo
// largo de u y de v (con el grueso de la cerca, PEN_FENCE). La tranquera (PEN_GATE) queda abierta. Devuelve cuantos.
int animal_pen_walls(const AnimalPen *pen, float out[PEN_WALLS][4]);

// Toda la fauna a la vez (las relaciones entre animales necesitan verlos a todos).
// events puede ser NULL.
void fauna_update(Animal *a, int n, const FaunaCtx *ctx, Rng *rng, float dt, FaunaEvents *events);
// Lo mismo, avisando antes de mover a cada animal cual es (current(ctx->water_ud, i); -1 al terminar). El juego mira asi
// a que altura va: sobre el tablero de un puente, water_depth da 0 para el que va arriba y no para el que nada debajo.
void fauna_update_each(Animal *a, int n, const FaunaCtx *ctx, void (*current)(void *ud, int i), Rng *rng, float dt,
                       FaunaEvents *events);
// Un solo animal con el jugador en (px, pz) (sin otros animales).
void animal_update(Animal *a, float dt, float px, float pz, Rng *rng);

// Daño a un animal. by_human: lo hirio una persona (las presas le temen, la alarma
// se contagia al grupo: pasa a todos los del mismo grupo en a[0..n)).
// Devuelve el indice de la herida o -1.
int animal_hurt(Animal *a, int n, int idx, Rng *rng, float damage, WoundKind kind, int part, bool by_human,
                int attacker_human);

typedef enum {
    TAME_OK,         // domado (montura) o atado (depredador)
    TAME_FAILED,     // se zafo del lazo
    TAME_TOO_STRONG, // un depredador entero: hay que debilitarlo antes
    TAME_NEVER,      // no se puede domar (hostil, presa salvaje)
    TAME_ALREADY,    // ya es de la tribu
} TameResult;

// Lazo. bonus suma a la probabilidad (p. ej., un jinete habil). Una montura queda
// domada; un depredador debilitado queda atado (ANIMAL_BOUND) hasta que coma.
TameResult animal_lasso(Animal *a, Rng *rng, float bonus, float camp_x, float camp_z);
// Compatibilidad: true si el lazo lo deja domado o atado.
bool animal_try_tame(Animal *a, Rng *rng, float bonus, float camp_x, float camp_z);
// Dar de comer a un animal atado: queda domado y sigue a la tribu.
bool animal_feed(Animal *a, float camp_x, float camp_z);
// Come el que tenga la tribu: carne (cazadores) o forraje (los demas). false si no le toca o no tiene hambre.
bool animal_feed_tamed(Animal *a, bool meat);
// Darle de beber (agua de un odre o del acopio). false si no es de la tribu o no tiene sed.
bool animal_give_water(Animal *a);
// ¿Come carne? (los cazadores); los demas pastan o comen forraje.
bool species_eats_meat(Species s);
bool animal_domestic(const Animal *a); // domado o ensillado
// Ensillar: solo animales domados y montables.
bool animal_saddle(Animal *a);
bool animal_can_ride(const Animal *a);
// Ordeñar (ganado, una vez al dia): devuelve la leche obtenida.
int animal_milk(Animal *a);
// Sacrificar un animal de la tribu (ganado).
bool animal_slaughter(Animal *a);
// Despiezar un cadaver: carne y pieles (menos si se lo comieron). false si no se puede.
bool animal_butcher(Animal *a, int *meat, int *hide);
// Nuevo dia: se puede volver a ordeñar.
void animal_new_day(Animal *a);

// ---------------------------------------------------------------- cria (v0.7.1)
// Las monturas (menos la mula, que no se cria, y el elefante) y el ganado se crian en el
// campamento: una hembra adulta, bien comida y sin preñar, con un macho adulto de su especie,
// queda preñada; a los GESTATION_DAYS pare un potro que tarda FOAL_DAYS en ser adulto. El potro
// hereda la velocidad y el aguante de sus padres (el promedio, con algo de azar).
enum { SEX_UNSET, SEX_FEMALE, SEX_MALE };
#define TRAIT_MAX 0.25f       // lo mas que se aparta de su especie (+-25 %)
#define TRAIT_NOISE 0.05f     // el azar de cada cria
#define GESTATION_DAYS 3.0f
#define FOAL_DAYS 4.0f
#define BREED_CHANCE 0.35f    // por dia, si se dan las condiciones

bool species_breeds(Species s);
bool animal_adult(const Animal *a);
// Sexo y rasgos de un animal nuevo (salvaje o de partidas viejas), a partir de una semilla.
void animal_roll_traits(Animal *a, uint32_t seed);
// ¿Puede quedar preñada esta hembra de ese macho? (misma especie, adultos, de la tribu, bien comidos)
bool animal_can_conceive(const Animal *mother, const Animal *father);
// Lo que hereda un potro: el promedio de los padres mas un poco de azar (sin pasar de TRAIT_MAX).
void animal_foal_traits(const Animal *mother, const Animal *father, Rng *rng, float *pace, float *grit);
// El potro recien nacido junto a su madre: de la tribu, con lo heredado y sexo al azar.
void animal_birth(Animal *foal, const Animal *mother, const Animal *father, Rng *rng);
// Un dia de cria en un rebaño (idx: los animales de a que estan en el campamento): los potros
// crecen, las preñadas cuentan (las que llegan a cero paren: sus potros van a births, hasta
// max_births, y no paren si no hay lugar) y las hembras listas pueden quedar preñadas del mejor
// macho. Devuelve cuantos nacieron.
int herd_breed_day(Animal *a, const int *idx, int nidx, Rng *rng, float chance, Animal *births, int max_births);

// Cuerpo aproximado para los impactos (zonas de fiera), segun su talla.
// Local: +Y arriba, +Z hacia delante (src/sim/body.h).
void animal_body(const Animal *a, BodyPose *out);

#endif
