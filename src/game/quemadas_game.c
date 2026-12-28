// Las tierras quemadas en el juego (ver quemadas_game.h).
#include "game/quemadas_game.h"

#include <math.h>
#include <string.h>

#include <stdio.h>

#include "raymath.h"
#include "rlgl.h"
#include "sim/lang.h"
#include "game/fx_game.h"
#include "game/naufragios_game.h"
#include "world/hearth.h"

#define QG_STEP 2.0f // m: cada cuanto se apoya la cinta de una grieta en el suelo
#define QG_ROWS 16   // las filas de cada tramo (de hasta (QG_ROWS - 1) * QG_STEP m)
#define QG_COLS 5    // de borde a borde: el labio, la lava, el medio, la lava y el labio
#define QG_LIFT 0.07f // m: sobre el suelo
#define QG_TRAMOS (QUEMADA_GRIETAS * QUEMADA_TRAMOS)

static struct {
    bool used;
    uint32_t seed;
    int sitio;
    Quemada q;
    unsigned char rows[QG_TRAMOS];        // las filas de la cinta de cada tramo
    float cx[QG_TRAMOS], cz[QG_TRAMOS];   // el medio de cada tramo (las lejanas no se dibujan)
    Vector3 v[QG_TRAMOS][QG_ROWS][QG_COLS];
    float fuego_y[QUEMADA_FOCOS];         // el suelo de cada foco
} g_patch[QG_CACHE];

static uint32_t mezcla(uint32_t h) {
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

static float azar(uint32_t a, uint32_t b) { return (float)(mezcla(a * 0x9E3779B1u ^ b * 0x85EBCA77u) >> 8) * (1.0f / 16777216.0f); }

// La cinta de cada tramo: de punta a punta cada QG_STEP m, torcida a los lados y de ancho desparejo (mas en el medio), con
// su labio negro a cada lado; cada punto, sobre el suelo.
static void armar_cintas(const Terrain *t, int s) {
    const Quemada *q = &g_patch[s].q;
    for (int k = 0; k < q->tramos; k++) {
        const QuemadaTramo *tr = &q->tramo[k];
        float dx = tr->x1 - tr->x0, dz = tr->z1 - tr->z0, l = sqrtf(dx * dx + dz * dz);
        int n = (int)ceilf(l / QG_STEP);
        n = n < 1 ? 1 : n > QG_ROWS - 1 ? QG_ROWS - 1 : n;
        float ux = l > 1e-3f ? dx / l : 1.0f, uz = l > 1e-3f ? dz / l : 0.0f, nx = -uz, nz = ux;
        g_patch[s].rows[k] = (unsigned char)(n + 1);
        g_patch[s].cx[k] = 0.5f * (tr->x0 + tr->x1), g_patch[s].cz[k] = 0.5f * (tr->z0 + tr->z1);
        uint32_t semilla = (uint32_t)q->sitio * 977u + (uint32_t)k;
        for (int r = 0; r <= n; r++) {
            float f = (float)r / (float)n, punta = (r == 0 || r == n) ? 0.0f : 1.0f;
            float w = tr->ancho * (0.75f + 0.5f * azar(semilla, (uint32_t)r)) * (0.55f + 0.45f * punta);
            float lado = (azar(semilla, (uint32_t)r + 100u) - 0.5f) * 0.6f * tr->ancho * punta, labio = 0.3f + 0.35f * w;
            float px = tr->x0 + dx * f + nx * lado, pz = tr->z0 + dz * f + nz * lado;
            const float off[QG_COLS] = { -(0.5f * w + labio), -0.42f * w, 0.0f, 0.42f * w, 0.5f * w + labio };
            for (int c = 0; c < QG_COLS; c++) {
                float x = px + nx * off[c], z = pz + nz * off[c];
                g_patch[s].v[k][r][c] = (Vector3){ x, terrain_height(t, x, z) + QG_LIFT, z };
            }
        }
    }
    for (int i = 0; i < q->focos; i++) g_patch[s].fuego_y[i] = terrain_height(t, q->foco[i].x, q->foco[i].z);
}

// Arma las manchas cercanas que no estan: en un lugar libre o en el de la mas lejana.
static void cercanas(const Terrain *t, Vector3 eye) {
    const World *w = t->world;
    for (int i = 0; i < w->site_count; i++) {
        const WorldSite *st = &w->sites[i];
        if (st->kind != SITE_QUEMADA) continue;
        float lejos = QUEMADA_ALCANCE(quemada_radio(w, i)) + QG_NEAR, dx = st->x - eye.x, dz = st->z - eye.z;
        if (dx * dx + dz * dz > lejos * lejos) continue;
        int libre = -1;
        bool esta = false;
        float peor = -1.0f;
        for (int s = 0; s < QG_CACHE && !esta; s++) {
            if (g_patch[s].used && g_patch[s].seed == w->seed && g_patch[s].sitio == i) esta = true;
            float d = g_patch[s].used ? Vector2Distance((Vector2){ g_patch[s].q.x, g_patch[s].q.z }, (Vector2){ eye.x, eye.z }) : 1e9f;
            if (d > peor) peor = d, libre = s;
        }
        if (esta || libre < 0 || !quemada_armar(w, i, &g_patch[libre].q)) continue;
        g_patch[libre].used = true, g_patch[libre].seed = w->seed, g_patch[libre].sitio = i;
        armar_cintas(t, libre);
    }
}

// ------------------------------------------------------------------ las ruinas y lo tirado
// Los modelos de cada cosa, buscados una vez por inventario.
static struct {
    const Inventory *de;
    const InvItem *ruina[QRUINA_KINDS], *arbol[QUEMADA_ARBOLES], *caido[2], *soldado[QUEMADA_SOLDADOS], *lanza, *espada, *escudo[4], *carreta;
} g_m;

static void modelos(Props *props) {
    if (g_m.de == props->inv) return;
    g_m.de = props->inv;
    for (int k = 0; k < QRUINA_KINDS; k++) g_m.ruina[k] = inventory_find(props->inv, quemada_ruina_forma(k)->id);
    for (int k = 0; k < QUEMADA_ARBOLES; k++) g_m.arbol[k] = inventory_find(props->inv, quemada_arbol_forma(k)->id);
    for (int k = 0; k < QUEMADA_SOLDADOS; k++) g_m.soldado[k] = inventory_find(props->inv, quemada_soldado_id(k));
    g_m.caido[0] = inventory_find(props->inv, "utileria.restos.caido_espaldas");
    g_m.caido[1] = inventory_find(props->inv, "utileria.restos.caido_boca_abajo");
    g_m.lanza = inventory_find(props->inv, "arma.larga.lanza");
    g_m.espada = inventory_find(props->inv, "arma.larga.espada_larga");
    static const char *ESCUDOS[4] = { "escudo.mano.cuero", "escudo.mano.umbo", "escudo.mano.lamina", "escudo.mano.culto" };
    for (int k = 0; k < 4; k++) g_m.escudo[k] = inventory_find(props->inv, ESCUDOS[k]);
    g_m.carreta = inventory_find(props->inv, "utileria.generico.prop_wehicule_cart_01");
}

// El modelo it en (x, y, z): primero bajado hundido a lo largo de su Y y girado en su marco (antes: la tumbada de un escudo
// o de una carreta), despues girado a yaw (su X en el mundo, (cos yaw, -sin yaw)) e inclinado inclina rad hacia el rumbo
// (en la planta, (cos rumbo, sin rumbo)). Sin modelo, nada (no la caja del inventario).
static void poner_en(Props *props, const InvItem *it, float x, float y, float z, Matrix antes, float yaw, float inclina, float rumbo,
                     float hundido) {
    if (!it || !props_has_model(props, it)) return;
    Matrix m = MatrixMultiply(MatrixMultiply(MatrixTranslate(0.0f, -hundido, 0.0f), antes), MatrixRotateY(yaw));
    if (inclina > 1e-3f) m = MatrixMultiply(m, MatrixRotate((Vector3){ sinf(rumbo), 0.0f, -cosf(rumbo) }, inclina));
    props_draw_item_matrix(props, it, MatrixMultiply(m, MatrixTranslate(x, y, z)));
}

static void poner(Props *props, const InvItem *it, float x, float y, float z, float yaw, float inclina, float rumbo, float hundido) {
    poner_en(props, it, x, y, z, MatrixIdentity(), yaw, inclina, rumbo, hundido);
}

// Los soldados caidos (QCOSA_CUERPO) son las mallas de la gente: cada una lleva los clips del cuerpo comun y cada
// postura guarda su track (el clip congelado en su tiempo), uno por soldado y postura. El cuerpo no se mueve: su
// tiempo es siempre 0 y el arranque del clip, negativo.
static AnimTrack g_cuerpo_track[QUEMADA_SOLDADOS][QUEMADA_POSTURAS];

static void soldado_caido(Props *props, const QuemadaCosa *c, Vector3 pos) {
    int s = c->variante % QUEMADA_SOLDADOS, po = c->pose % QUEMADA_POSTURAS;
    const QuemadaPostura *post = quemada_postura(po);
    if (!g_m.soldado[s] || !props_has_model(props, g_m.soldado[s])) return;
    AnimTrack *tr = &g_cuerpo_track[s][po];
    if (!tr->clip) tr->clip = post->clip, tr->start = -post->tiempo, tr->rate = 1.0f;
    props_draw_item_track(props, g_m.soldado[s], (Vector3){ pos.x, pos.y + post->sube, pos.z }, c->yaw, post->clip, 0.0f, 0.0f, tr);
}

// Lo que baja el origen de it hasta su punta de abajo (el regaton de la lanza: su origen es el agarre).
static float hasta_el_pie(Props *props, const InvItem *it) {
    BoundingBox b;
    return it && props_model_box(props, it, &b) ? -b.min.y : 0.0f;
}

// El tinte de lo tiznado: de 255 (como es) a lo carbonizado.
static Color tiznado(Color luz, float k) {
    float f = 1.0f - 0.55f * k;
    return ColorTint(luz, (Color){ (unsigned char)(255.0f * f), (unsigned char)(240.0f * f), (unsigned char)(228.0f * f), 255 });
}

// El tronco caido c: sus puntas, a lo largo de su X (de su largo, por su variante), sobre el suelo; devuelve su radio.
static float tronco_de(const Terrain *t, const QuemadaCosa *c, Vector3 *a, Vector3 *b) {
    float largo = 2.5f + 3.5f * (float)(c->variante & 15) / 15.0f, r = 0.16f + 0.14f * (float)(c->variante >> 5) / 7.0f;
    float ux = cosf(c->yaw), uz = -sinf(c->yaw);
    *a = (Vector3){ c->x - ux * 0.5f * largo, 0.0f, c->z - uz * 0.5f * largo }, *b = (Vector3){ c->x + ux * 0.5f * largo, 0.0f, c->z + uz * 0.5f * largo };
    a->y = terrain_height(t, a->x, a->z) + 0.8f * r, b->y = terrain_height(t, b->x, b->z) + 0.7f * r;
    return r;
}

// Una brasa en p (un rombo chico de lado s, de cara arriba) que titila a su ritmo h: del rojo oscuro al naranja.
static void brasa(Vector3 p, float s, uint32_t h, float time) {
    float f = sinf(time * (0.8f + 2.5f * (float)((h >> 24) & 15u) / 15.0f) + (float)(h % 628u) * 0.01f), b = (0.5f + 0.5f * f) * (0.5f + 0.5f * f);
    rlColor4ub((unsigned char)(130.0f + 125.0f * b), (unsigned char)(28.0f + 150.0f * b), (unsigned char)(10.0f + 60.0f * b), 255);
    rlVertex3f(p.x - s, p.y, p.z), rlVertex3f(p.x, p.y, p.z + s), rlVertex3f(p.x + s, p.y, p.z);
    rlVertex3f(p.x - s, p.y, p.z), rlVertex3f(p.x + s, p.y, p.z), rlVertex3f(p.x, p.y, p.z - s);
}

// El estandarte: el asta inclinada, el travesaño y el paño roto que cuelga (quemado de abajo).
static void estandarte(float x, float y, float z, float inclina, float rumbo, uint8_t variante, Color luz) {
    Vector3 d = { sinf(inclina) * cosf(rumbo), cosf(inclina), sinf(inclina) * sinf(rumbo) };
    Vector3 pie = { x, y - 0.3f, z }, tope = Vector3Add(pie, Vector3Scale(d, 3.6f)), cruz = Vector3Add(pie, Vector3Scale(d, 3.3f));
    Vector3 lado = Vector3Normalize(Vector3CrossProduct(d, (Vector3){ cosf(rumbo + 1.3f), 0.0f, sinf(rumbo + 1.3f) }));
    Color palo = ColorTint((Color){ 70, 54, 40, 255 }, luz);
    static const Color PANO[3] = { { 120, 30, 26, 255 }, { 62, 52, 40, 255 }, { 150, 120, 60, 255 } };
    Color pano = ColorTint(PANO[variante % 3], luz);
    DrawCylinderEx(pie, tope, 0.05f, 0.04f, 5, palo);
    Vector3 a = Vector3Subtract(cruz, Vector3Scale(lado, 0.6f)), b = Vector3Add(cruz, Vector3Scale(lado, 0.6f));
    DrawCylinderEx(a, b, 0.03f, 0.03f, 4, palo);
    // El paño: tres tiras que cuelgan del travesaño, de largo desparejo (lo de abajo se quemo).
    for (int k = 0; k < 3; k++) {
        float f0 = (float)k / 3.0f, f1 = (float)(k + 1) / 3.0f, largo = 1.0f + 0.5f * (float)((variante >> (k * 2)) & 3) / 3.0f;
        Vector3 p0 = Vector3Lerp(a, b, f0), p1 = Vector3Lerp(a, b, f1);
        Vector3 q0 = { p0.x, p0.y - largo, p0.z }, q1 = { p1.x, p1.y - largo * 0.8f, p1.z };
        DrawTriangle3D(p0, q0, p1, pano), DrawTriangle3D(p1, q0, p0, pano);
        DrawTriangle3D(p1, q0, q1, pano), DrawTriangle3D(q1, q0, p1, pano);
    }
}

// Lo de la mancha s: sus ruinas (y sus campos), sus arboles muertos y lo tirado, cada cosa hasta donde se ve.
static void dibujar_mancha(Props *props, const Terrain *t, int s, Vector3 eye) {
    const Quemada *q = &g_patch[s].q;
    Color luz = props_get_tint();
    props_set_tint(tiznado(luz, 0.35f)); // las ruinas, tiznadas (lo que ardio y arde)
    for (int k = 0; k < q->ruinas; k++) {
        const QuemadaRuina *r = &q->ruina[k];
        const QuemadaForma *f = quemada_ruina_forma(r->kind);
        if (Vector2Distance((Vector2){ r->x, r->z }, (Vector2){ eye.x, eye.z }) > QG_RUINA_VIEW + f->radio) continue;
        float hundido = f->cajas ? QG_RUINA_HUNDIR : f->hundir; // los campos, hasta su suelo
        poner(props, g_m.ruina[r->kind], r->x, terrain_height(t, r->x, r->z), r->z, r->yaw, 0.0f, 0.0f, hundido);
    }
    for (int i = 0; i < q->cosas; i++) {
        const QuemadaCosa *c = &q->cosa[i];
        float d = Vector2Distance((Vector2){ c->x, c->z }, (Vector2){ eye.x, eye.z });
        bool grande = c->kind == QCOSA_ARBOL || c->kind == QCOSA_CARRETA || c->kind == QCOSA_ESTANDARTE;
        if (d > (grande ? QG_ARBOL_VIEW : QG_COSA_VIEW)) continue;
        float y = terrain_height(t, c->x, c->z), k = (float)c->quemado / 255.0f;
        switch ((QuemadaCosaKind)c->kind) {
        case QCOSA_ARBOL:
            props_set_tint(tiznado(luz, 0.2f));
            poner(props, g_m.arbol[c->variante % QUEMADA_ARBOLES], c->x, y, c->z, c->yaw, c->inclina, c->rumbo, 0.15f);
            break;
        case QCOSA_CAIDO_ESPALDAS:
        case QCOSA_CAIDO_BOCA_ABAJO: { // los dos caidos del usuario, de la sangre fresca a lo carbonizado
            props_set_tint(tiznado(luz, k));
            poner(props, g_m.caido[c->kind == QCOSA_CAIDO_BOCA_ABAJO], c->x, y, c->z, c->yaw, 0.0f, 0.0f, 0.02f);
            break;
        }
        case QCOSA_CUERPO: // un soldado de la gente, quieto en su postura; uno de cada cuatro, ya un esqueleto (v0.27.0)
            props_set_tint(tiznado(luz, k));
            if (!quemada_cuerpo_esqueleto(t->world->seed ^ ((uint32_t)g_patch[s].sitio * 2654435761u), i) ||
                !ng_draw_esqueleto(props, c->x, y, c->z, c->yaw, c->pose))
                soldado_caido(props, c, (Vector3){ c->x, y, c->z });
            break;
        case QCOSA_LANZA: // clavada: el regaton en el suelo (su origen es el agarre), la punta arriba
            props_set_tint(tiznado(luz, 0.5f * k));
            poner(props, g_m.lanza, c->x, y, c->z, c->yaw, c->inclina, c->rumbo, hasta_el_pie(props, g_m.lanza) + QG_CLAVADA);
            break;
        case QCOSA_ESPADA: // clavada de punta (cabeza abajo) o tirada
            props_set_tint(tiznado(luz, 0.5f * k));
            if (c->inclina < 1.0f) poner(props, g_m.espada, c->x, y + 0.9f, c->z, c->yaw, PI - c->inclina, c->rumbo, 0.0f);
            else poner(props, g_m.espada, c->x, y + 0.03f, c->z, c->yaw, c->inclina, c->rumbo, 0.0f);
            break;
        case QCOSA_ESCUDO: { // tirado de cara (o de espaldas), apenas ladeado sobre lo que haya debajo
            bool arriba = c->variante & 0x10; // su cara (su +X) mira al cielo
            props_set_tint(tiznado(luz, 0.6f * k));
            poner_en(props, g_m.escudo[c->variante % 4], c->x, y + 0.04f, c->z, MatrixRotateZ(arriba ? 0.5f * PI : -0.5f * PI), c->yaw,
                     0.15f * (float)(c->quemado & 7) / 7.0f, c->rumbo, 0.0f);
            break;
        }
        case QCOSA_CARRETA: // rota (ladeada, con una rueda menos) o volcada de costado (sobre su largo: su X)
            props_set_tint(tiznado(luz, 0.4f + 0.4f * k));
            if (c->inclina > 1.0f) poner_en(props, g_m.carreta, c->x, y + 0.8f, c->z, MatrixRotateX(0.5f * PI), c->yaw, 0.0f, 0.0f, 0.0f);
            else poner(props, g_m.carreta, c->x, y, c->z, c->yaw, c->inclina, c->rumbo, 0.1f);
            break;
        case QCOSA_ESTANDARTE:
            estandarte(c->x, y, c->z, c->inclina, c->rumbo, c->variante, tiznado(luz, 0.3f * k));
            break;
        case QCOSA_TRONCO: { // echado, carbonizado, apenas hundido en la ceniza (sus brasas, en qg_draw_glow)
            Vector3 a, b;
            float r = tronco_de(t, c, &a, &b);
            DrawCylinderEx(a, b, r, 0.8f * r, 7, ColorTint((Color){ 104, 88, 74, 255 }, luz)); // mas claro que la ceniza (sin luz propia)
            DrawCylinderEx(Vector3Lerp(a, b, 0.35f), Vector3Lerp(a, b, 0.65f), 1.03f * r, 0.95f * r, 7, ColorTint((Color){ 64, 50, 42, 255 }, luz)); // lo carbonizado
            break;
        }
        default: break;
        }
    }
    props_set_tint(luz);
}

void qg_draw_world(Props *props, const Terrain *t, Vector3 eye) {
    if (!t || !t->world) return;
    cercanas(t, eye);
    if (props) {
        modelos(props);
        for (int s = 0; s < QG_CACHE; s++)
            if (g_patch[s].used && g_patch[s].seed == t->world->seed) dibujar_mancha(props, t, s, eye);
    }
    // Los focos mas cercanos arden (los de todas las manchas armadas).
    int cual[QG_CACHE * QUEMADA_FOCOS][2], n = 0;
    float dist[QG_CACHE * QUEMADA_FOCOS];
    for (int s = 0; s < QG_CACHE; s++)
        for (int i = 0; g_patch[s].used && i < g_patch[s].q.focos; i++) {
            const QuemadaFoco *f = &g_patch[s].q.foco[i];
            float d = Vector2Distance((Vector2){ f->x, f->z }, (Vector2){ eye.x, eye.z });
            if (d > QG_FIRE_VIEW) continue;
            int k = n++;
            for (; k > 0 && dist[k - 1] > d; k--) dist[k] = dist[k - 1], cual[k][0] = cual[k - 1][0], cual[k][1] = cual[k - 1][1];
            dist[k] = d, cual[k][0] = s, cual[k][1] = i;
        }
    for (int k = 0; k < n && k < QG_FIRES; k++) {
        int s = cual[k][0], i = cual[k][1];
        const QuemadaFoco *f = &g_patch[s].q.foco[i];
        hearth_add_flame((Vector3){ f->x, g_patch[s].fuego_y[i], f->z }, 0.8f * f->alto, (uint32_t)g_patch[s].sitio * 131u + (uint32_t)i * 7u + 0x0F17Eu);
    }
}

void qg_draw_glow(const Terrain *t, Vector3 eye, float time) {
    static const Color COL[QG_COLS] = { { 30, 20, 17, 255 }, { 214, 62, 16, 255 }, { 255, 192, 70, 255 }, { 214, 62, 16, 255 }, { 30, 20, 17, 255 } };
    bool any = false;
    for (int s = 0; s < QG_CACHE; s++) any |= g_patch[s].used;
    if (!any) return;
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    rlBegin(RL_TRIANGLES);
    for (int s = 0; s < QG_CACHE; s++) {
        if (!g_patch[s].used) continue;
        const Quemada *q = &g_patch[s].q;
        for (int k = 0; k < q->tramos; k++) {
            float dx = g_patch[s].cx[k] - eye.x, dz = g_patch[s].cz[k] - eye.z;
            if (dx * dx + dz * dz > QG_CRACK_VIEW * QG_CRACK_VIEW) continue;
            for (int r = 0; r + 1 < g_patch[s].rows[k]; r++) {
                // La lava late, en olas que corren a lo largo de la grieta.
                float b0 = 0.78f + 0.22f * sinf(time * 1.3f - (float)r * 0.55f + (float)k * 1.7f);
                float b1 = 0.78f + 0.22f * sinf(time * 1.3f - (float)(r + 1) * 0.55f + (float)k * 1.7f);
                for (int c = 0; c + 1 < QG_COLS; c++) {
                    const Vector3 *a = &g_patch[s].v[k][r][c], *b = &g_patch[s].v[k][r][c + 1];
                    const Vector3 *cc = &g_patch[s].v[k][r + 1][c + 1], *d = &g_patch[s].v[k][r + 1][c];
                    Color ca = COL[c], cb = COL[c + 1], ccol = COL[c + 1], cd = COL[c];
                    if (c > 0) ca = ColorBrightness(ca, b0 - 1.0f), cd = ColorBrightness(cd, b1 - 1.0f);
                    if (c + 1 < QG_COLS - 1) cb = ColorBrightness(cb, b0 - 1.0f), ccol = ColorBrightness(ccol, b1 - 1.0f);
                    rlColor4ub(ca.r, ca.g, ca.b, 255), rlVertex3f(a->x, a->y, a->z);
                    rlColor4ub(cb.r, cb.g, cb.b, 255), rlVertex3f(b->x, b->y, b->z);
                    rlColor4ub(cd.r, cd.g, cd.b, 255), rlVertex3f(d->x, d->y, d->z);
                    rlColor4ub(cb.r, cb.g, cb.b, 255), rlVertex3f(b->x, b->y, b->z);
                    rlColor4ub(ccol.r, ccol.g, ccol.b, 255), rlVertex3f(cc->x, cc->y, cc->z);
                    rlColor4ub(cd.r, cd.g, cd.b, 255), rlVertex3f(d->x, d->y, d->z);
                }
            }
        }
    }
    // Las brasas que guarda la ceniza: en una cuadricula fija, una de cada cinco celdas de lo negro, cerca; cada una titila a
    // su ritmo, del rojo oscuro de la brasa al naranja.
    bool cerca = false; // la camara, en el alcance de alguna mancha armada
    for (int s = 0; s < QG_CACHE && !cerca; s++) {
        float dx = g_patch[s].q.x - eye.x, dz = g_patch[s].q.z - eye.z, lejos = QUEMADA_ALCANCE(g_patch[s].q.r) + QG_BRASA_VIEW;
        cerca = g_patch[s].used && dx * dx + dz * dz < lejos * lejos;
    }
    if (cerca && t && t->world && eye.y - terrain_height(t, eye.x, eye.z) < 3.0f * QG_BRASA_VIEW) {
        int gx0 = (int)floorf((eye.x - QG_BRASA_VIEW) / QG_BRASA_PASO), gx1 = (int)floorf((eye.x + QG_BRASA_VIEW) / QG_BRASA_PASO);
        int gz0 = (int)floorf((eye.z - QG_BRASA_VIEW) / QG_BRASA_PASO), gz1 = (int)floorf((eye.z + QG_BRASA_VIEW) / QG_BRASA_PASO);
        for (int gz = gz0; gz <= gz1; gz++)
            for (int gx = gx0; gx <= gx1; gx++) {
                uint32_t h = mezcla((uint32_t)gx * 0x9E3779B1u ^ (uint32_t)gz * 0x85EBCA77u ^ 0xB4A5A5u);
                if ((h & 0xFFu) > 51u) continue;
                float x = ((float)gx + 0.15f + 0.7f * (float)((h >> 8) & 0xFFu) / 255.0f) * QG_BRASA_PASO;
                float z = ((float)gz + 0.15f + 0.7f * (float)((h >> 16) & 0xFFu) / 255.0f) * QG_BRASA_PASO;
                if ((x - eye.x) * (x - eye.x) + (z - eye.z) * (z - eye.z) > QG_BRASA_VIEW * QG_BRASA_VIEW || world_quemada(t->world, x, z, NULL) < 0.85f) continue;
                brasa((Vector3){ x, terrain_height(t, x, z) + 0.04f, z }, 0.08f + 0.14f * (float)(h >> 28) / 15.0f, h, time);
            }
        // Y las de los troncos caidos: tres a lo largo de cada uno, por arriba.
        for (int s = 0; s < QG_CACHE; s++)
            for (int i = 0; g_patch[s].used && i < g_patch[s].q.cosas; i++) {
                const QuemadaCosa *c = &g_patch[s].q.cosa[i];
                if (c->kind != QCOSA_TRONCO || (c->x - eye.x) * (c->x - eye.x) + (c->z - eye.z) * (c->z - eye.z) > 4.0f * QG_BRASA_VIEW * QG_BRASA_VIEW) continue;
                Vector3 a, b;
                float r = tronco_de(t, c, &a, &b);
                for (int k = 0; k < 3; k++) {
                    Vector3 p = Vector3Lerp(a, b, 0.2f + 0.3f * (float)k);
                    p.y += 0.9f * r;
                    brasa(p, 0.06f + 0.4f * r * 0.3f, mezcla((uint32_t)i * 7u + (uint32_t)k + (uint32_t)s * 1000u), time);
                }
            }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}

void qg_draw_niebla(const Terrain *t, Vector3 eye, int w, int h) {
    if (!t || !t->world) return;
    float v = world_quemada(t->world, eye.x, eye.z, NULL);
    if (v <= 0.0f) return;
    float alto = Clamp(1.0f - (eye.y - terrain_height(t, eye.x, eye.z)) / QG_VELO_ALTO, 0.0f, 1.0f), a = QG_VELO * fminf(1.0f, v / 0.7f) * alto;
    if (a > 0.01f) DrawRectangle(0, 0, w, h, (Color){ 84, 74, 68, (unsigned char)(255.0f * a) });
}

int qg_lights(Vector3 eye, Vector3 *pos, float *radius, int max) {
    int n = 0;
    for (int s = 0; s < QG_CACHE && n < max; s++) {
        if (!g_patch[s].used) continue;
        const Quemada *q = &g_patch[s].q;
        float d = Vector2Distance((Vector2){ q->x, q->z }, (Vector2){ eye.x, eye.z });
        if (d > 1800.0f) continue;
        float y = q->focos ? g_patch[s].fuego_y[0] : 0.0f;
        pos[n] = (Vector3){ q->x, y + 6.0f, q->z }, radius[n++] = 26.0f; // la fortaleza que arde
        for (int i = 6; i < q->focos && n < max && d < QG_FIRE_VIEW + q->r; i += 3) { // algunos de los otros focos
            const QuemadaFoco *f = &q->foco[i];
            pos[n] = (Vector3){ f->x, g_patch[s].fuego_y[i] + 0.6f * f->alto, f->z }, radius[n++] = 4.0f + 2.5f * f->alto;
        }
    }
    return n;
}

const Quemada *qg_mancha_en(float x, float z) {
    for (int s = 0; s < QG_CACHE; s++) {
        if (!g_patch[s].used) continue;
        const Quemada *q = &g_patch[s].q;
        float dx = x - q->x, dz = z - q->z, lejos = QUEMADA_ALCANCE(q->r);
        if (dx * dx + dz * dz < lejos * lejos) return q;
    }
    return NULL;
}

bool qg_caido_cerca(float x, float z, float range, float *cx, float *cz) {
    float best = range;
    bool hay = false;
    for (int s = 0; s < QG_CACHE; s++) {
        if (!g_patch[s].used) continue;
        const Quemada *q = &g_patch[s].q;
        float dx = x - q->x, dz = z - q->z, lejos = QUEMADA_ALCANCE(q->r) + range;
        if (dx * dx + dz * dz > lejos * lejos) continue;
        for (int i = 0; i < q->cosas; i++) {
            const QuemadaCosa *c = &q->cosa[i];
            if (c->kind != QCOSA_CAIDO_ESPALDAS && c->kind != QCOSA_CAIDO_BOCA_ABAJO && c->kind != QCOSA_CUERPO) continue;
            float d = Vector2Distance((Vector2){ c->x, c->z }, (Vector2){ x, z });
            if (d < best) best = d, *cx = c->x, *cz = c->z, hay = true;
        }
    }
    return hay;
}

// Afuera de la mancha q, hacia donde esta (x, z) desde su medio (o al lado, si ahi hay agua): donde despierta el jugador.
static Vector3 al_borde(const Quemada *q, const Terrain *t, float x, float z) {
    float a0 = atan2f(z - q->z, x - q->x), r = QUEMADA_ALCANCE(q->r) + 8.0f;
    for (int k = 0; k < 24; k++) {
        float a = a0 + (float)((k + 1) / 2) * (k % 2 ? 0.26f : -0.26f), px = q->x + cosf(a) * r, pz = q->z + sinf(a) * r;
        float y = terrain_height(t, px, pz);
        if (terrain_water(t, px, pz) < y - 0.3f) return (Vector3){ px, y, pz };
    }
    return (Vector3){ q->x + cosf(a0) * r, terrain_height(t, q->x + cosf(a0) * r, q->z + sinf(a0) * r), q->z + sinf(a0) * r };
}

// Los brutos de las manchas armadas: cada uno entra al combate (cb_spawn_brute) cuando el jugador anda a QG_BRUTO_CERCA m de
// su casa (donde empieza a rondar: asi se lo reconoce, tambien en una partida cargada), y se va como los demas enemigos,
// lejos de el. Al vencido lo levanta su rabia a los QUEMADA_BRUTO_VUELVE s, si el jugador no esta encima
// (QUEMADA_BRUTO_LEJOS). Lo que les falta a los vencidos no se guarda: en una partida cargada, ya se levantaron.
static float g_vuelve[QG_CACHE][QUEMADA_BRUTOS]; // s que le faltan al vencido para levantarse
static bool g_vencido[QG_CACHE][QUEMADA_BRUTOS];  // cayo (y todavia no se levanto)
static int g_vuelve_de[QG_CACHE];                 // de que sitio son, + 1 (el lugar del cache puede pasar a otra mancha)

static void brutos(Combat *cb, const Player *p, const Terrain *t, float dt) {
    for (int s = 0; s < QG_CACHE; s++) {
        if (!g_patch[s].used || g_patch[s].seed != t->world->seed) continue;
        const Quemada *q = &g_patch[s].q;
        if (g_vuelve_de[s] != q->sitio + 1) {
            memset(g_vuelve[s], 0, sizeof(g_vuelve[s])), memset(g_vencido[s], 0, sizeof(g_vencido[s]));
            g_vuelve_de[s] = q->sitio + 1;
        }
        for (int b = 0; b < q->brutos; b++) {
            float bx = q->bruto_x[b], bz = q->bruto_z[b];
            g_vuelve[s][b] = fmaxf(0.0f, g_vuelve[s][b] - dt);
            int esta = -1;
            for (int i = 0; i < CB_MAX_ENEMIES && esta < 0; i++) {
                const Enemy *e = &cb->enemies[i];
                if (e->used && e->kind == ENEMY_BRUTE && fabsf(e->home.x - bx) < 0.5f && fabsf(e->home.z - bz) < 0.5f) esta = i;
            }
            if (esta >= 0) {
                if (cb->enemies[esta].state == EN_DEAD && !g_vencido[s][b]) g_vencido[s][b] = true, g_vuelve[s][b] = QUEMADA_BRUTO_VUELVE;
                continue;
            }
            // Afuera del combate: entra si el jugador anda cerca; el vencido, a su tiempo y no delante de el.
            float d = Vector2Distance((Vector2){ bx, bz }, (Vector2){ p->pos.x, p->pos.z });
            if (g_vuelve[s][b] > 0.0f || d > QG_BRUTO_CERCA || (g_vencido[s][b] && d < QUEMADA_BRUTO_LEJOS)) continue;
            if (cb_spawn_brute(cb, t, q->bruto_modelo[b], bx, bz, azar((uint32_t)q->sitio, (uint32_t)b + 7u) * 2.0f * PI) >= 0)
                g_vencido[s][b] = false;
        }
    }
}

// Alrededor de at, mas cuanto mas arde ahi (en lo chamuscado, poco): chispas que saltan del suelo de lo negro, ceniza
// encendida que cae y el humo bajo (assets/efectos.tsv). Al azar, cerca: no se gasta en lo que no se ve.
static void ambiente(const Terrain *t, Vector3 at, float dt) {
    static float chispa, copo, bocanada;
    static uint32_t semilla = 0x5EED1u;
    float v = world_quemada(t->world, at.x, at.z, NULL);
    if (v <= 0.0f) {
        chispa = copo = bocanada = 0.0f;
        return;
    }
    float k = fminf(1.0f, v / 0.7f);
    chispa += dt * QG_CHISPAS * k * k, copo += dt * QG_CENIZA * k, bocanada += dt * QG_NIEBLA * k;
    for (int kind = 0; kind < 3; kind++) {
        float *cuantos = kind == 0 ? &chispa : kind == 1 ? &copo : &bocanada, lejos = kind == 0 ? 22.0f : kind == 1 ? 30.0f : 35.0f;
        for (; *cuantos >= 1.0f; *cuantos -= 1.0f) {
            semilla = mezcla(semilla + 0x9E3779B9u);
            float a = (float)(semilla & 0xFFFFu) / 65536.0f * 2.0f * PI, d = lejos * sqrtf((float)(semilla >> 16) / 65536.0f);
            float x = at.x + cosf(a) * d, z = at.z + sinf(a) * d, y = terrain_height(t, x, z), alto = (float)(mezcla(semilla) & 0xFFu) / 255.0f;
            if (kind == 0) {
                if (world_quemada(t->world, x, z, NULL) >= 0.9f) fxg_fire("chispas_suelo", (Vector3){ x, y + 0.05f, z }, (Vector3){ 0.0f, 1.0f, 0.0f }, y);
            } else if (kind == 1) fxg_fire("ceniza", (Vector3){ x, y + 3.0f + 8.0f * alto, z }, (Vector3){ 0.0f, -1.0f, 0.0f }, y);
            else fxg_fire("humo_bajo", (Vector3){ x, y + 0.8f + 1.5f * alto, z }, (Vector3){ 0.0f, 1.0f, 0.0f }, y);
        }
    }
}

void qg_update(GameActions *ga, Combat *cb, Troop *troop, Player *p, const Terrain *t, float dt, char *log, size_t len) {
    static float tick, aviso;
    tick -= dt, aviso -= dt;
    if (t && t->world) brutos(cb, p, t, dt), ambiente(t, p->pos, dt);
    const Quemada *q = qg_mancha_en(p->pos.x, p->pos.z);
    float calor = q ? quemada_calor(q, p->pos.x, p->pos.z) : 0.0f, dmg;
    QuemaEfecto ef = quemada_quema(calor, cb->player.hp, cb->player.hp_max, cb->player.blood, &dmg);
    if (ef != QUEMA_NADA && tick <= 0.0f && !cb->player.down) {
        tick = QUEMADA_TICK;
        if (ef == QUEMA_DESMAYO) { // nunca muere: se desmaya
            if (ga->mounted >= 0) ga->animals[ga->mounted].ridden = false, ga->mounted = -1;
            p->pos = al_borde(q, t, p->pos.x, p->pos.z), p->vy = 0.0f;
            troop_adjust_morale(troop, -3.0f);
            snprintf(log, len, "%s", T("Las brasas te vencieron: despiertas al borde de la tierra quemada (moral -3)."));
        } else {
            health_hit(&cb->player, &cb->rng, dmg, WOUND_BURN, health_random_limb(&cb->rng));
            cb->hit_anim = 0.3f;
            if (aviso <= 0.0f) snprintf(log, len, "%s", T("¡Te quemas! Sal de las brasas.")), aviso = 4.0f;
        }
    }
    // Los de la tribu que lo siguen: tambien se queman, y pueden morir.
    for (int k = 0; k < troop->count && k < TROOP_MAX; k++) {
        const Npc *n = &ga->npcs[k];
        Member *m = &troop->members[k];
        if (m->status != STATUS_ACTIVE || n->member_id != m->id || ga_away(ga, m) || m->health.dead) continue;
        const Quemada *qm = qg_mancha_en(n->pos.x, n->pos.z);
        float h = qm ? quemada_calor(qm, n->pos.x, n->pos.z) : 0.0f;
        if (h > QUEMADA_CALOR_MIN && rng_float(&cb->rng) < dt / QUEMADA_TICK) health_hit(&m->health, &cb->rng, QUEMADA_DMG * fminf(h, 1.0f), WOUND_BURN, PART_RANDOM);
    }
}
