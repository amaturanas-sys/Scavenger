#include "decor_draw.h"

#include "raymath.h"
#include "sim/decor.h"

#define DECOR_PUENTE_VISTA 220.0f // m del medio de un puente largo (y la mitad de su largo) hasta donde se ve

// Hasta donde se ve cada cosa (m): lo grande, en todo lo cargado; lo chico, de cerca.
static float reach(DecorKind kind) {
    switch (decor_norm(kind)->cls) {
    case DECOR_CLASS_RIDGE:
    case DECOR_CLASS_BIG: return 1e9f;
    case DECOR_CLASS_MEDIUM: return 170.0f;
    case DECOR_CLASS_FOOT: return 60.0f;
    default: return kind == DECOR_PUENTE || kind == DECOR_MUELLE || kind == DECOR_MUELLE_FIN ? 170.0f : 110.0f;
    }
}

void decor_draw(const Terrain *t, Props *p, const Inventory *inv, Camera3D cam) {
    static const InvItem *items[DECOR_KINDS];
    static const Inventory *loaded;
    if (loaded != inv) { // los ids, una vez
        for (int k = 0; k < DECOR_KINDS; k++) items[k] = inventory_find(inv, decor_norm((DecorKind)k)->id);
        loaded = inv;
    }
    for (int i = 0; i < CHUNK_SLOTS; i++) {
        const Chunk *ch = &t->slots[i];
        if (!ch->loaded) continue;
        for (int k = 0; k < ch->decor_count; k++) {
            const ChunkDecor *d = &ch->decor[k];
            const InvItem *item = items[d->kind];
            float dx = d->x - cam.position.x, dz = d->z - cam.position.z, r = reach((DecorKind)d->kind);
            if (!item || dx * dx + dz * dz > r * r) continue;
            Matrix m = MatrixMultiply(MatrixMultiply(MatrixScale(d->scale * d->stretch, d->scale, d->scale), MatrixRotateY(d->yaw)),
                                      MatrixTranslate(d->x, d->y, d->z));
            if (d->burnt) props_set_tint(TERRAIN_BURNT_TINT); // en una tierra quemada, tiznado
            if (decor_climbable((DecorKind)d->kind)) props_draw_item_biome(p, item, m, d->biome);
            else props_draw_item_matrix(p, item, m);
            if (d->burnt) props_set_tint(WHITE);
        }
    }
    // Los puentes largos (src/sim/decor.h): pieza por pieza, cada una estirada a lo largo (los soportes, en alto).
    static const InvItem *modulos[PUENTE_MODULOS];
    static const Inventory *cargados;
    if (cargados != inv) {
        for (int k = 0; k < PUENTE_MODULOS; k++) modulos[k] = inventory_find(inv, puente_forma((PuenteModulo)k)->id);
        cargados = inv;
    }
    for (int i = 0; i < TERRAIN_PUENTES; i++) {
        const PuenteLargo *pl = &t->puente[i];
        float dx = pl->x - cam.position.x, dz = pl->z - cam.position.z, r = DECOR_PUENTE_VISTA + 0.5f * pl->luz;
        if (!t->has_puente[i] || dx * dx + dz * dz > r * r) continue;
        for (int k = 0; k < pl->piezas; k++) {
            const PuentePieza *q = &pl->pieza[k];
            if (!modulos[q->modulo]) continue;
            Matrix sc = puente_soporte(q->modulo) ? MatrixScale(1.0f, q->stretch, 1.0f) : MatrixScale(q->stretch, 1.0f, 1.0f);
            props_draw_item_matrix(p, modulos[q->modulo], MatrixMultiply(MatrixMultiply(sc, MatrixRotateY(q->yaw)), MatrixTranslate(q->x, q->y, q->z)));
        }
    }
}
