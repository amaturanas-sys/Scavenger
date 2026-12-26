// Inventario de assets (assets/inventario.tsv): la lista de todos los modelos
// que necesita el juego, con su id, medidas y estado de produccion.
//
// Cada id "categoria.subcategoria.nombre" tiene una ruta fija:
//   assets/models/categoria/subcategoria/nombre.glb   (modelos)
//   assets/textures/categoria/subcategoria/nombre.png (formato:textura)
// Mientras el archivo no exista, el juego dibuja un marcador provisional con
// las medidas del inventario; al importar el modelo, lo reemplaza solo.
//
// Parser en C puro (sin raylib) para poder testearlo.
#ifndef ESTEPA_INVENTORY_H
#define ESTEPA_INVENTORY_H

#include <stdbool.h>
#include <stddef.h>

#define INV_ID_LEN 72
#define INV_CATEGORY_LEN 24

typedef enum { INV_PENDIENTE, INV_KILN, INV_IMPORTADO, INV_REFINADO, INV_ESTADO_COUNT } InvState;

// Como se empuna (etiqueta manos:una|dos|escudo). INV_HANDS_NONE: no se empuna.
typedef enum { INV_HANDS_NONE, INV_HANDS_ONE, INV_HANDS_TWO, INV_HANDS_SHIELD } InvHands;

typedef struct {
    char id[INV_ID_LEN];
    char name[96]; // UTF-8
    char category[INV_CATEGORY_LEN];
    float w, h, l; // medidas en metros: ancho (Z), alto (Y), largo (X, hacia el frente)
    int tris_max;
    InvState state;
    bool texture; // formato:textura (calcomania o textura, no modelo)
    bool voxel;   // formato:voxel (un .vox de MagicaVoxel en lugar del GLB: src/world/voxmodel.h)
    bool collect; // uso:recolectable (el odre, la leña, las velas...): al tomarlo, a la mochila, no a los brazos
    InvHands hands;
} InvItem;

typedef struct {
    InvItem *items;
    int count;
} Inventory;

// Lee el TSV (texto completo). Ignora comentarios (#), la cabecera y lineas
// mal formadas. Devuelve la cantidad de objetos leidos.
int inventory_parse(Inventory *inv, const char *text);
void inventory_free(Inventory *inv);

const InvItem *inventory_find(const Inventory *inv, const char *id);
// La pieza que se ve en lugar de un arma o un escudo que todavia no tiene su modelo (v0.23.0): el escudo de mimbre, como
// el de cuero; el paves, como el de laminas; la guja, como la alabarda; los sables de bronce, de acero y de wootz, como el
// sable; las lanzas de bronce y de acero, como la lanza; la daga de anillo, el akinakes y el cuchillo, como la daga; el
// sagaris, como el hacha de mano; los arcos compuesto y largo, como el simple. NULL si no tiene suplente. Cuando llega su
// modelo, el juego dibuja el suyo.
const char *inv_stand_in(const char *id);

// Ruta relativa del archivo del objeto. Devuelve la longitud (como snprintf).
int inventory_path(const InvItem *item, char *buf, size_t len);

const char *inventory_state_name(InvState s);

#endif
