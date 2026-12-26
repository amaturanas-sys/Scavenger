#include "game/botes_game.h"

#include <math.h>
#include <string.h>

#include "game/world_game.h"
#include "raymath.h"
#include "sim/body.h"
#include "sim/flotacion.h"
#include "sim/gente.h"
#include "sim/navega.h"
#include "world/body_draw.h"
#include "world/shapes.h"

#define BG_MAX_PUESTOS 96
#define BG_DIST 140.0f      // m: solo se dibuja lo que esta cerca del jugador
#define BG_GENTE 70.0f      // m: los remeros y el pescador, solo a esta distancia; mas lejos, la nave sola
#define BG_ASIENTO 0.45f    // m del banco a la base del remero sentado (REMO_ASIENTO, tools/modelos/humanoide.py)
#define BG_REMO_QUIETO 0.56f // s del clip de remar: la traccion, con la pala en el agua (el timon, el descanso)
#define BG_REMO_LARGO 1.9f   // m del remo (utileria.herramienta.remo, en el inventario)
#define BG_REMO_AGUA 0.55f   // m del banco al agua con los que ese largo hunde la pala unos 0,4 m (REMO_FASES, humanoide.py)
#define BG_REMO_ABRE_MIN 0.21f // tan 12 grados: lo menos que el remo se abre de la vertical hacia el agua
#define BG_REMO_ABRE_MAX 0.53f // tan 28 grados: lo mas (mas abierto, parece un remo de galera)
#define BG_CANA 0.0f        // s del clip: el ataque, con los brazos adelante (la cana del pescador)
#define BG_GENTE_MAX (NAVE_ASIENTOS_MAX + 1) // los remeros y el pescador (el ultimo)

// Lo que se guarda de cada cuadro (bg_frame): la hora del mundo, el jugador y su mundo.
static const GameActions *g_ga;
static float g_world_time, g_px, g_pz;
static bool g_hay_cuadro;

void bg_frame(const GameActions *ga, float world_time) {
    if (!ga || !ga->terrain || !ga->terrain->world) return;
    g_ga = ga, g_world_time = world_time;
    g_px = ga->player_pos.x, g_pz = ga->player_pos.z;
    g_hay_cuadro = true;
}

// Un embarcadero ya resuelto y donde esta su bote. La clave es el punto del amarre (o la punta del
// muelle) redondeado al decimetro: asi el mismo muelle no se repite entre chunks.
typedef struct {
    float x, z;
    NavegaPuesto puesto;
    bool usado;
    bool probado;                     // navega_puesto ya se probo: si no hubo amarre, no se busca en cada cuadro
    AnimTrack gente[BG_GENTE_MAX]; // el clip y la piel guardada (props.h) de cada remero y del pescador
    NavegaMercante mercante;          // la nave mercante (navega_mercante), una sola vez
    MercanteEstado estado;            // como estaba en el ultimo cuadro dibujado
    AnimTrack mgente[BG_GENTE_MAX];   // sus remeros y el mercader
    Flota flota_b, flota_m;           // su flotacion (src/sim/flotacion.h): cabeceo, escora y quilla
    bool flota_b_lista, flota_m_lista;
} BGEntrada;

static BGEntrada g_ent[BG_MAX_PUESTOS];
static unsigned g_seed;
static bool g_listo;

static bool misma(float a, float b) { return fabsf(a - b) < 0.15f; }

static BGEntrada *entrada_para(unsigned seed, const NavegaAmarre *a) {
    if (!g_listo || g_seed != seed) {
        memset(g_ent, 0, sizeof(g_ent));
        g_seed = seed;
        g_listo = true;
    }
    BGEntrada *libre = NULL;
    for (int i = 0; i < BG_MAX_PUESTOS; i++) {
        BGEntrada *e = &g_ent[i];
        if (e->usado && misma(e->puesto.amarre.x, a->x) && misma(e->puesto.amarre.z, a->z)) return e;
        if (!e->usado && !libre) libre = e;
    }
    if (!libre) return NULL;
    libre->usado = true;
    libre->x = a->x, libre->z = a->z;
    return libre;
}

// Sin el modelo de la nave: el bote de cajas, con su base en la linea del agua (bote_y es la quilla de la nave).
static void dibujar_bote(const NavegaEstado *e, float time) {
    const NaveForma *f = navega_forma(e->nave);
    Vector3 c = { e->bote_x, e->bote_y + (f ? f->calado : 0.0f) + 0.05f, e->bote_z };
    float yaw = e->bote_yaw;
    const Color madera = { 122, 84, 48, 255 }, madera_clara = { 158, 116, 70, 255 }, borde = { 86, 58, 34, 255 };
    const Color quilla = { 70, 48, 30, 255 };
    float balanceo = 0.03f * sinf(time * 1.3f + e->bote_x * 0.3f);

    // El casco: quilla, fondo, dos costados y las puntas. Las cajas van en el marco del bote.
    shape_box((Vector3){ c.x, c.y + 0.08f, c.z }, 0.92f, 0.14f, 2.9f, yaw, quilla, SHAPE_VOXEL);
    shape_box((Vector3){ c.x, c.y + 0.28f, c.z }, 1.16f, 0.34f, 3.15f, yaw, madera, SHAPE_VOXEL);
    shape_box((Vector3){ c.x, c.y + 0.46f, c.z }, 1.22f, 0.08f, 3.22f, yaw, borde, SHAPE_VOXEL);
    float fx = sinf(yaw), fz = cosf(yaw), sx = fz, sz = -fx; // rumbo y costado
    // proa y popa un poco mas altas
    shape_box((Vector3){ c.x + fx * 1.52f, c.y + 0.5f + balanceo, c.z + fz * 1.52f }, 0.86f, 0.22f, 0.5f, yaw, madera_clara, SHAPE_VOXEL);
    shape_box((Vector3){ c.x - fx * 1.52f, c.y + 0.46f, c.z - fz * 1.52f }, 0.98f, 0.18f, 0.42f, yaw, madera_clara, SHAPE_VOXEL);
    // interior oscuro para que se vea hueco
    shape_box((Vector3){ c.x, c.y + 0.47f, c.z }, 0.86f, 0.03f, 2.35f, yaw, (Color){ 56, 40, 28, 255 }, SHAPE_VOXEL);
    // bancos
    for (int k = -1; k <= 1; k += 2)
        shape_box((Vector3){ c.x + fx * 0.62f * (float)k, c.y + 0.44f, c.z + fz * 0.62f * (float)k }, 1.02f, 0.07f, 0.24f, yaw, madera_clara, SHAPE_VOXEL);
    // remos si va remando
    if (e->remando) {
        float palada = sinf(time * 3.4f + e->bote_z * 0.2f);
        for (int k = -1; k <= 1; k += 2) {
            Vector3 a = { c.x + sx * 0.78f * (float)k + fx * 0.05f, c.y + 0.62f, c.z + sz * 0.78f * (float)k + fz * 0.05f };
            Vector3 b = { c.x + sx * 1.55f * (float)k - fx * palada * 0.35f, c.y + 0.1f, c.z + sz * 1.55f * (float)k - fz * palada * 0.35f };
            shape_solid(a, b, 0.035f, 0.05f, 6, madera_clara, SHAPE_VOXEL, 0, 0.0f, 0);
            shape_box((Vector3){ b.x, b.y + 0.05f, b.z }, 0.16f, 0.03f, 0.42f, yaw, madera_clara, SHAPE_VOXEL);
        }
    }
}

static void dibujar_pescador(const NavegaEstado *e, float time) {
    BodyPose pose;
    BodyPoseParams pp = { 0 };
    pp.scale = 0.98f;
    if (e->remando) { // remando: brazos al frente y el cuerpo balanceandose
        pp.grab = 0.85f;
        pp.walk = 0.4f;
        pp.walk_phase = time * 3.4f;
    } else if (e->pescando) { // cana en alto
        pp.aiming = true;
        pp.guard = 0.0f;
    } else { // quieto en el muelle o sentado en el bote, mirando al agua
        pp.crouch = e->en_bote ? 0.35f : 0.0f;
        pp.walk = 0.0f;
    }
    body_pose(&pose, &pp);
    BodyColors col = { { 206, 164, 126, 255 }, { 74, 92, 112, 255 }, { 60, 64, 72, 255 } };
    Vector3 pos = { e->hombre_x, e->hombre_y, e->hombre_z };
    // En el bote el cuerpo va sentado dentro del casco; en el muelle, de pie sobre el tablero.
    body_draw(&pose, pos, e->hombre_yaw, col, NULL);
    if (e->pescando) { // la cana y el hilo hasta el agua
        float fx = sinf(e->hombre_yaw), fz = cosf(e->hombre_yaw);
        Vector3 mano = { pos.x + fx * 0.45f + fz * 0.28f, pos.y + 1.25f, pos.z + fz * 0.45f - fx * 0.28f };
        Vector3 punta = { pos.x + fx * 2.6f, pos.y + 2.05f, pos.z + fz * 2.6f };
        Vector3 agua = { punta.x + fx * 0.5f, pos.y - 0.1f, punta.z + fz * 0.5f };
        const Color cana = { 112, 86, 50, 255 };
        shape_solid(mano, punta, 0.025f, 0.012f, 5, cana, SHAPE_VOXEL, 0, 0.0f, 0);
        shape_solid(punta, agua, 0.010f, 0.010f, 4, (Color){ 225, 225, 215, 255 }, SHAPE_VOXEL, 0, 0.0f, 0);
    }
}

// Del marco de la nave (x hacia la proa, y arriba y z hacia estribor, desde el centro de su base) al mundo, con su
// cabeceo (proa arriba, sobre su Z) y su escora (estribor abajo, sobre su X), como su matriz.
static Vector3 en_nave(const NavegaEstado *e, float x, float y, float z) {
    float ce = cosf(e->escora), se = sinf(e->escora);
    float y1 = y * ce - z * se, z1 = y * se + z * ce;
    float cc = cosf(e->cabeceo), sc = sinf(e->cabeceo);
    float x2 = x * cc - y1 * sc, y2 = x * sc + y1 * cc;
    float fx = sinf(e->bote_yaw), fz = cosf(e->bote_yaw); // la proa; estribor, (-fz, fx)
    return (Vector3){ e->bote_x + fx * x2 - fz * z1, e->bote_y + y2, e->bote_z + fz * x2 + fx * z1 };
}

// La base de un objeto en la mano: su +Y a lo largo de y, su +X lo mas cerca de x y su origen en at (como held_frame,
// src/game/actions_game.c).
static Matrix marco(Vector3 at, Vector3 x, Vector3 y) {
    y = Vector3Normalize(y);
    x = Vector3Subtract(x, Vector3Scale(y, Vector3DotProduct(x, y)));
    if (Vector3Length(x) < 1e-3f) x = Vector3Perpendicular(y);
    x = Vector3Normalize(x);
    Vector3 z = Vector3CrossProduct(x, y);
    return (Matrix){ x.x, y.x, z.x, at.x, x.y, y.y, z.y, at.y, x.z, y.z, z.z, at.z, 0, 0, 0, 1 };
}

// Uno de la nave sentado en su banco (b: x, el alto del banco y z), con remar_der (estribor) o remar_izq en t_clip s del
// clip, y entre las manos el remo (la empuñadura en la de arriba y la cara de la pala hacia la proa, contra el agua) o, si
// pesca, la cana. Desde un banco mas alto sobre el agua que BG_REMO_AGUA, el remo se estira a lo largo del asta lo que
// falta para que la pala se hunda igual (la nave de escudos). El track va a mano: sin fundido, todos los de la nave al
// mismo tiempo.
static void dibujar_sentado(Props *props, const InvItem *quien, const InvItem *remo, const NavegaEstado *e, const float b[3],
                            bool estribor, float t_clip, AnimTrack *tr, const unsigned *capas, bool cana) {
    const char *clip = estribor ? "remar_der" : "remar_izq";
    Vector3 pos = en_nave(e, b[0], b[1] - BG_ASIENTO, b[2]);
    float yaw = e->bote_yaw - PI / 2.0f; // los modelos miran a +X
    tr->clip = clip, tr->start = 0.0f, tr->rate = 1.0f, tr->from = NULL, tr->left = 0.0f;
    props_set_colors(capas);
    props_draw_item_track(props, quien, pos, yaw, clip, t_clip, 0.0f, tr);
    props_set_colors(NULL);
    Vector3 l, r;
    if (!props_bone_point(props, quien, pos, yaw, tr, t_clip, "hand_l", &l) ||
        !props_bone_point(props, quien, pos, yaw, tr, t_clip, "hand_r", &r))
        return;
    Vector3 arriba = estribor ? l : r, abajo = estribor ? r : l, proa = { sinf(e->bote_yaw), 0.0f, cosf(e->bote_yaw) };
    Vector3 afuera = estribor ? (Vector3){ -proa.z, 0.0f, proa.x } : (Vector3){ proa.z, 0.0f, -proa.x }; // hacia el agua
    if (cana) { // la cana, de las dos manos hacia afuera y arriba, y el hilo hasta el agua
        Vector3 mano = Vector3Lerp(l, r, 0.5f);
        Vector3 dir = Vector3Normalize(Vector3Add(Vector3Add(Vector3Scale(afuera, 0.8f), Vector3Scale(proa, 0.35f)), (Vector3){ 0, 0.55f, 0 }));
        Vector3 punta = Vector3Add(mano, Vector3Scale(dir, 2.6f));
        Vector3 agua = { punta.x + afuera.x * 0.4f, e->bote_y + navega_forma(e->nave)->calado, punta.z + afuera.z * 0.4f };
        shape_solid(mano, punta, 0.025f, 0.012f, 5, (Color){ 112, 86, 50, 255 }, SHAPE_VOXEL, 0, 0.0f, 0);
        shape_solid(punta, agua, 0.010f, 0.010f, 4, (Color){ 225, 225, 215, 255 }, SHAPE_VOXEL, 0, 0.0f, 0);
        return;
    }
    // El remo pasa por la mano de abajo, con la direccion de las dos manos, pero abierto hacia el agua entre BG_REMO_ABRE_MIN
    // y BG_REMO_ABRE_MAX (y a lo sumo 45 grados hacia la proa o la popa): cada cuerpo y cada persona tiene otros brazos que
    // el maniqui del clip, y unos centimetros de mas en una mano lo cerrarian bajo el casco o lo tenderian como un remo de
    // galera. La empuñadura, 6 cm sobre la otra mano.
    Vector3 d = Vector3Normalize(Vector3Subtract(abajo, arriba));
    float baja = fmaxf(-d.y, 0.2f);
    float tl = Clamp(Vector3DotProduct(d, afuera) / baja, BG_REMO_ABRE_MIN, BG_REMO_ABRE_MAX);
    float tf = Clamp(Vector3DotProduct(d, proa) / baja, -1.0f, 1.0f);
    Vector3 asta = Vector3Normalize(Vector3Add(Vector3Add(Vector3Scale(afuera, tl), Vector3Scale(proa, tf)), (Vector3){ 0.0f, -1.0f, 0.0f }));
    Vector3 tope = Vector3Subtract(abajo, Vector3Scale(asta, Vector3Distance(arriba, abajo) + 0.06f));
    const NaveForma *f = navega_forma(e->nave);
    float largo = BG_REMO_LARGO + fmaxf(0.0f, b[1] - (f ? f->calado : 0.0f) - BG_REMO_AGUA);
    Matrix m = marco(tope, proa, asta);
    float s = largo / BG_REMO_LARGO; // la columna de +Y (el asta: m4, m5 y m6), estirada
    m.m4 *= s, m.m5 *= s, m.m6 *= s;
    if (remo && props_draw_item_matrix(props, remo, m)) return;
    shape_solid(tope, Vector3Add(tope, Vector3Scale(asta, largo)), 0.03f, 0.03f, 6, (Color){ 140, 104, 64, 255 }, SHAPE_VOXEL, 0, 0.0f,
                0);
}

// La nave del puesto con su gente: de dia, los remeros en sus bancos (remando de camino, quietos con la pala en el agua
// mientras pesca) y el pescador al timon, en la popa (con la cana al pescar); de noche, la nave amarrada y el pescador
// de pie en el muelle. Lejos (gente false), la nave sola. Sin el modelo de la nave, el bote de cajas. Varada en el
// hielo (navega_varar), la nave sola, ladeada y con la proa arriba. tracks: los de su gente (BG_GENTE_MAX); seed, la de
// sus colores; timonel: el papel de quien va al timon (el pescador, de la gente de la ciudad; en la mercante, el mercader).
static void dibujar_nave(Props *props, AnimTrack *tracks, uint32_t seed, GenteRol timonel, const NavegaEstado *e, const World *w,
                         float time, bool gente) {
    const Inventory *inv = g_ga->inv;
    const NaveForma *f = navega_forma(e->nave);
    const InvItem *nave = f ? inventory_find(inv, f->id) : NULL;
    if (!nave || !props_has_model(props, nave)) {
        dibujar_bote(e, time);
        if (gente && !e->varada) dibujar_pescador(e, time);
        return;
    }
    // Su X (la proa) ladeada sobre si misma (la escora, y el cabeceo), y despues el rumbo: varada en el hielo o
    // flotando (la flotacion le da el cabeceo, la escora y la quilla).
    Matrix m = MatrixMultiply(MatrixMultiply(MatrixRotateX(e->escora), MatrixRotateZ(e->cabeceo)),
                              MatrixRotate((Vector3){ 0.0f, 1.0f, 0.0f }, e->bote_yaw - PI / 2.0f));
    props_draw_item_matrix(props, nave, MatrixMultiply(m, MatrixTranslate(e->bote_x, e->bote_y, e->bote_z)));
    if (e->varada || !gente) return;
    Region region = world_region(w, e->bote_x, e->bote_z);
    unsigned capas[GENTE_CAPAS];
    bool tinte = false;
    AnimTrack *tr_pescador = &tracks[BG_GENTE_MAX - 1];
    const InvItem *pescador = ga_person(props, inv, seed, timonel, region, false, capas, &tinte);
    if (!e->en_bote) { // de noche, en el muelle: de pie, mirando al agua
        if (!pescador) {
            dibujar_pescador(e, time);
            return;
        }
        props_set_colors(tinte ? capas : NULL);
        props_draw_item_track(props, pescador, (Vector3){ e->hombre_x, e->hombre_y, e->hombre_z }, e->hombre_yaw - PI / 2.0f,
                              "idle", time, 0.0f, tr_pescador);
        props_set_colors(NULL);
        return;
    }
    const InvItem *remero = ga_person_numero(props, inv, GENTE_REMERO), *remo = inventory_find(inv, "utileria.herramienta.remo");
    // Los remeros, todos al mismo tiempo (cada nave con su fase); pescando, quietos.
    float fase = (float)(seed & 1023u) * 0.01f;
    if (remero) {
        for (int i = 0; i < f->asientos && i < NAVE_ASIENTOS_MAX; i++) {
            unsigned c[GENTE_CAPAS];
            bool pinta = gente_colores(seed + (uint32_t)(i + 1) * 7919u, GENTE_CIUDADANO, region, c);
            dibujar_sentado(props, remero, remo, e, f->asiento[i], f->asiento[i][2] > 0.0f, e->remando ? time + fase : BG_REMO_QUIETO,
                            &tracks[i], pinta ? c : NULL, false);
        }
    }
    // El pescador al timon, en la popa: de camino, la pala quieta en el agua a estribor (el timon); en el destino, la cana.
    if (pescador) dibujar_sentado(props, pescador, remo, e, f->timon, true, e->pescando ? BG_CANA : BG_REMO_QUIETO, tr_pescador,
                                  tinte ? capas : NULL, e->pescando);
    else dibujar_pescador(e, time);
}

// La superficie que siente una nave en (x, z): la del agua de la estacion, mas las olas chicas del shader (amp: 0,035
// en lagos y rios; 0,10 en el mar). Sin agua ahi, el suelo.
typedef struct {
    const Terrain *t;
    float time, amp;
} BGAgua;

static float bg_agua(const void *ud, float x, float z) {
    const BGAgua *a = ud;
    float wv = terrain_water(a->t, x, z);
    if (wv < -1e8f) return terrain_height(a->t, x, z);
    return wv + flota_ola(x, z, a->time, a->amp);
}

// La flotacion de una nave (src/sim/flotacion.h): una caja de su eslora, manga, puntal y masa; sus cuatro marcas (las
// esquinas de la planta) empujan segun lo que se hunden (Arquimedes) y el agua la frena. Pone en la nave su quilla,
// su cabeceo (proa arriba) y su escora (estribor abajo). Amarrada o remando por su rumbo: sin arrastre de corriente.
static void flotar_nave(Flota *fl, bool *lista, const Terrain *t, const World *w, float time, NavegaEstado *e) {
    if (e->varada) return;
    const NaveForma *f = navega_forma(e->nave);
    if (!f) return;
    WaterSeason s = terrain_season(t);
    WaterNow n;
    float wl = world_water_now(w, e->bote_x, e->bote_z, &s, &n);
    if (wl < -1e8f || n.kind == WATER_NONE) return;
    if (!*lista) {
        float masa = FLOTA_RHO * f->largo * f->manga * f->calado;
        flota_init(fl, e->bote_x, e->bote_z, wl - f->calado, e->bote_yaw, f->largo, f->manga, f->calado + 0.9f, masa);
        *lista = true;
    }
    fl->x = e->bote_x, fl->z = e->bote_z, fl->yaw = e->bote_yaw;
    BGAgua ag = { t, time, n.kind == WATER_SEA ? 0.10f : 0.035f };
    float dt = GetFrameTime();
    if (!(dt > 0.0f)) dt = 0.016f;
    if (dt > 0.1f) dt = 0.1f;
    flota_paso(fl, bg_agua, &ag, 0.0f, 0.0f, dt);
    float dy = fl->y - e->bote_y;
    e->bote_y = fl->y, e->cabeceo = fl->cabeceo, e->escora = fl->escora;
    if (e->en_bote) e->hombre_y += dy; // el pescador, sentado en el bote; en el muelle no se mueve
}

// El puesto de la entrada (una sola vez: si no hay donde amarrar, no se vuelve a buscar) y su nave, si esta cerca. La nave
// flota en el agua de la estacion (la crecida de los lagos y los rios, o el hielo: terrain_water); navega la pone en la del
// cauce lleno, sin crecida. Con el amarre helado, varada (navega_varar).
static void dibujar_puesto(Props *props, const Terrain *t, BGEntrada *e, const NavegaAmarre *a, uint32_t seed, float time) {
    const World *w = t->world;
    if (!e->probado) {
        e->probado = true;
        navega_puesto(w, a, seed, &e->puesto);
    }
    if (!e->puesto.valido) return;
    NavegaEstado es;
    navega_estado(w, &e->puesto, g_world_time, time, &es);
    if (!es.valido) return;
    navega_varar(&e->puesto, terrain_ice(t, e->puesto.bote_x, e->puesto.bote_z), &es);
    float ahora = terrain_water(t, es.bote_x, es.bote_z), lleno = world_water(w, es.bote_x, es.bote_z, 0.0f, NULL);
    if (ahora > -1e8f && lleno > -1e8f) {
        es.bote_y += ahora - lleno;
        if (es.en_bote) es.hombre_y += ahora - lleno;
    }
    flotar_nave(&e->flota_b, &e->flota_b_lista, t, w, time, &es);
    float dx = es.bote_x - g_px, dz = es.bote_z - g_pz;
    dibujar_nave(props, e->gente, e->puesto.seed, GENTE_CIUDADANO, &es, w, time, dx * dx + dz * dz < BG_GENTE * BG_GENTE);
    // La mercante: si viene hoy y el amarre no esta helado, como la nave del lugar, con el mercader al timon.
    if (!e->mercante.valido && !e->mercante.clave) {
        if (!navega_mercante(w, &e->puesto, &e->mercante)) e->mercante.clave = 1u; // sin lugar: no se vuelve a buscar
    }
    navega_mercante_estado(&e->mercante, g_world_time, time, &e->estado);
    if (e->estado.visible && terrain_ice(t, e->mercante.x, e->mercante.z) >= NAVEGA_HIELO) e->estado = (MercanteEstado){ 0 };
    if (!e->estado.visible) return;
    MercanteEstado *ms = &e->estado;
    NavegaEstado me = { .valido = true, .bote_x = ms->x, .bote_z = ms->z, .bote_y = ms->y, .bote_yaw = ms->yaw, .en_bote = true,
                        .remando = ms->remando, .nave = e->mercante.nave };
    ahora = terrain_water(t, ms->x, ms->z), lleno = world_water(w, ms->x, ms->z, 0.0f, NULL);
    if (ahora > -1e8f && lleno > -1e8f) me.bote_y += ahora - lleno;
    flotar_nave(&e->flota_m, &e->flota_m_lista, t, w, time, &me);
    dx = ms->x - g_px, dz = ms->z - g_pz;
    dibujar_nave(props, e->mgente, e->mercante.semilla, GENTE_COMERCIANTE, &me, w, time, dx * dx + dz * dz < BG_GENTE * BG_GENTE);
}

// ¿A cuanto de (x, z) esta donde se comercia en la entrada e? Un puerto: su embarcadero; un muelle: de su punta de tierra
// a la del agua.
static float puerto_dist(const BGEntrada *e, float x, float z) {
    const NavegaAmarre *a = &e->puesto.amarre;
    float ul = sqrtf(a->ux * a->ux + a->uz * a->uz) + 1e-6f, ux = a->ux / ul, uz = a->uz / ul;
    float dx = x - a->x, dz = z - a->z, along = a->site >= 0 ? 0.0f : fminf(fmaxf(dx * ux + dz * uz, 0.0f), NAVEGA_MUELLE_PUNTA);
    float qx = dx - ux * along, qz = dz - uz * along;
    return sqrtf(qx * qx + qz * qz);
}

static void puerto_de(int i, BgPuerto *out) {
    const BGEntrada *e = &g_ent[i];
    *out = (BgPuerto){ .idx = i, .muelle = e->puesto.amarre.site < 0, .x = e->puesto.amarre.x, .z = e->puesto.amarre.z,
                       .mercante = e->mercante, .estado = e->estado };
}

bool bg_puerto_cerca(float x, float z, float r, BgPuerto *out) {
    int best = -1;
    float bd = r;
    for (int i = 0; i < BG_MAX_PUESTOS; i++) {
        const BGEntrada *e = &g_ent[i];
        if (!g_listo || !e->usado || !e->probado || !e->puesto.valido) continue;
        float d = puerto_dist(e, x, z);
        if (d < bd) bd = d, best = i;
    }
    if (best < 0) return false;
    puerto_de(best, out);
    return true;
}

bool bg_puerto_info(int idx, BgPuerto *out) {
    if (!g_listo || idx < 0 || idx >= BG_MAX_PUESTOS || !g_ent[idx].usado || !g_ent[idx].puesto.valido) return false;
    puerto_de(idx, out);
    return true;
}

void bg_draw(Props *props, const Terrain *t, float time) {
    if (!g_hay_cuadro || !props || !t || !t->world || !g_ga) return;
    const World *w = t->world;
    float px = g_px, pz = g_pz;

    // Los embarcaderos de la costa: un sitio SITE_HARBOR, una nave.
    NavegaAmarre sitios[NAVEGA_PUESTOS_MAX];
    int ns = navega_amarres_sitio(w, sitios, NAVEGA_PUESTOS_MAX);
    for (int i = 0; i < ns; i++) {
        const NavegaAmarre *a = &sitios[i];
        if (fabsf(a->x - px) > BG_DIST || fabsf(a->z - pz) > BG_DIST) continue;
        BGEntrada *e = entrada_para(w->seed, a);
        if (e) dibujar_puesto(props, t, e, a, w->seed ^ (uint32_t)(i + 1) * 0x9E3779B1u, time);
    }

    // Los muelles del decorado (lagos, mar y canal): la punta es DECOR_MUELLE_FIN; el eje X del
    // decorado (cos yaw, -sin yaw) va de tierra al agua, como en seed_pier. Un bote por muelle.
    for (int s = 0; s < CHUNK_SLOTS; s++) {
        const Chunk *ch = &t->slots[s];
        if (!ch->loaded) continue;
        for (int i = 0; i < ch->decor_count; i++) {
            const ChunkDecor *d = &ch->decor[i];
            if (d->kind != DECOR_MUELLE_FIN) continue;
            if (fabsf(d->x - px) > BG_DIST || fabsf(d->z - pz) > BG_DIST) continue;
            float dx = cosf(d->yaw), dz = -sinf(d->yaw);
            WaterKind wk = WATER_NONE;
            float wl = world_water(w, d->x + dx * 2.0f, d->z + dz * 2.0f, 0.0f, &wk);
            if (wl < -1e8f || wk == WATER_NONE) continue; // el muelle no da al agua
            // La punta queda a 5,35 m de la orilla (seed_pier): el amarre es la punta de tierra del
            // muelle, y desde ahi se colocan el tablero, el bote y el pescador.
            NavegaAmarre a = { d->x - dx * 5.35f, d->z - dz * 5.35f, dx, dz, wk, -1 };
            BGEntrada *e = entrada_para(w->seed, &a);
            if (e) dibujar_puesto(props, t, e, &a, w->seed ^ (uint32_t)(s * 31 + i + 1) * 0x85EBCA77u, time);
        }
    }
}
