// El valor de las cosas, el comercio y las caravanas (C puro): la fase 5 del plan grande
// (docs/PLAN_GRAN_ACTUALIZACION.md).
//  - Cada bien tiene un valor de referencia en plata, la moneda de la estepa (SILVER_ID).
//  - El precio cambia con la region: lo que alli abunda vale menos (PRICE_CHEAP) y lo que
//    escasea, mas (PRICE_DEAR). Quien vende cobra TRADE_SELL_CUT del precio y quien compra paga
//    TRADE_BUY_MARKUP: lo que se queda el mercader.
//  - Cada mercado vende lo suyo (una tribu, una aldea, una capital, una caravana, un puerto o un muelle, y la nave
//    mercante amarrada en el: src/sim/navega.h) y lo de su region.
//  - Las caravanas van y vuelven, al paso, entre un caravasar y la capital mas cercana.
#ifndef ESTEPA_TRADE_H
#define ESTEPA_TRADE_H

#include <stdbool.h>

#include "animals.h"
#include "economy.h"
#include "world.h"

#define SILVER_ID "utileria.material.plata"
#define TRADE_SELL_CUT 0.8f
#define TRADE_BUY_MARKUP 1.25f
#define PRICE_CHEAP 0.7f
#define PRICE_DEAR 1.5f

// Plata por unidad (0: no se comercia: estructuras, animales, tatuajes...).
float item_value(const char *id);
// Lo que vale todo el acopio, en plata.
float stock_value(const Stockpile *s);
// Cuanto cambia el precio en la region: PRICE_CHEAP, 1 o PRICE_DEAR.
float price_factor(const char *id, Region r);
// Lo que pagan por una unidad (0: no la compran) y lo que cuesta comprarla, en plata.
int trade_sell_price(const char *id, Region r);
int trade_buy_price(const char *id, Region r);

// Crece al final. Los del agua (v0.18.11): el puerto o el muelle solo (lo del mar), con la nave mercante amarrada en un
// puerto (lo del mar y lo de tierras lejanas) y la mas chica de un muelle (menos de lo de lejos).
typedef enum {
    MARKET_TRIBE, MARKET_VILLAGE, MARKET_CAPITAL, MARKET_CARAVAN, MARKET_PUERTO, MARKET_NAVE, MARKET_NAVE_CHICA, MARKET_KINDS
} MarketKind;
// Lo que vende un mercado: lo suyo y lo de su region, sin repetir. Devuelve cuantos (hasta max).
int market_goods(MarketKind k, Region r, const char **out, int max);

// Las monturas que vende un mercado (v0.22.0): las de lo que se ve alli (mount_breed_for en src/sim/animals.h). Las
// tribus, las aldeas y las capitales, caballos de la estepa (las capitales, tambien de guerra; las aldeas, mulas y
// burros); las caravanas y los caravasares, camellos y dromedarios; en el desierto, camellos en todos. De 1 a
// MOUNT_OFFER_MAX por dia, siempre las mismas para el mismo mercado (key) y dia. Los puertos y las naves no venden
// animales: 0.
#define MOUNT_OFFER_MAX 4
int market_mounts(MarketKind k, Region r, uint32_t key, int day, MountBreed out[MOUNT_OFFER_MAX]);
// Lo que cuesta comprar una montura en la region: el valor de su raza (BreedDef.value), mas barato donde abunda (el
// caballo en la estepa, el camello y el burro en el desierto) y mas caro donde escasea, con lo del mercader
// (TRADE_BUY_MARKUP). 0 si no es una raza.
int mount_price(MountBreed b, Region r);

// ---------------------------------------------------------------- caravanas
#define CARAVANS_MAX 4
#define CARAVAN_SPEED 1.1f // m/s: al paso de los camellos

typedef struct {
    float ax, az; // el caravasar
    float bx, bz; // la capital
    float offset; // m: cada una sale a otra hora
} CaravanRoute;

// Una ruta por caravasar, hasta la capital mas cercana.
int caravan_routes(const World *w, CaravanRoute *out, int max);
// Donde va la caravana en el instante t (s de juego), y hacia donde mira: va y vuelve.
void caravan_at(const CaravanRoute *r, float t, float *x, float *z, float *yaw);

#endif
