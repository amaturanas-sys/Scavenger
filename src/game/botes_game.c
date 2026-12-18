#include "game/botes_game.h"

#include <math.h>
#include <string.h>

#include "game/world_game.h"
#include "sim/body.h"
#include "sim/navega.h"
#include "world/body_draw.h"
#include "world/shapes.h"

#define BG_MAX_PUESTOS 96
#define BG_DIST 140.0f // m: solo se dibuja lo que esta cerca del jugador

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

static void dibujar_bote(const NavegaEstado *e, float time) {
    Vector3 c = { e->bote_x, e->bote_y, e->bote_z };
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

void bg_draw(const Terrain *t, float time) {
    if (!g_hay_cuadro || !t || !t->world || !g_ga) return;
    const World *w = t->world;
    float px = g_px, pz = g_pz, world_time = g_world_time;

    // Los embarcaderos de la costa: un sitio SITE_HARBOR, un bote.
    NavegaAmarre sitios[NAVEGA_PUESTOS_MAX];
    int ns = navega_amarres_sitio(w, sitios, NAVEGA_PUESTOS_MAX);
    for (int i = 0; i < ns; i++) {
        const NavegaAmarre *a = &sitios[i];
        if (fabsf(a->x - px) > BG_DIST || fabsf(a->z - pz) > BG_DIST) continue;
        BGEntrada *e = entrada_para(w->seed, a);
        if (!e) continue;
        if (!e->puesto.valido && !navega_puesto(w, a, w->seed ^ (uint32_t)(i + 1) * 0x9E3779B1u, &e->puesto)) continue;
        if (!e->puesto.valido) continue;
        NavegaEstado es;
        navega_estado(w, &e->puesto, world_time, time, &es);
        if (!es.valido) continue;
        dibujar_bote(&es, time);
        dibujar_pescador(&es, time);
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
            if (!e) continue;
            if (!e->puesto.valido && !navega_puesto(w, &a, w->seed ^ (uint32_t)(s * 31 + i + 1) * 0x85EBCA77u, &e->puesto)) continue;
            if (!e->puesto.valido) continue;
            NavegaEstado es;
            navega_estado(w, &e->puesto, world_time, time, &es);
            if (!es.valido) continue;
            dibujar_bote(&es, time);
            dibujar_pescador(&es, time);
        }
    }
}
