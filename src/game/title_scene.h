// La pantalla de inicio: de fondo, el video del usuario (assets/ui/fondo_titulo.gif: 320 x 180 a TS_FPS cuadros por
// segundo, con su ultimo segundo fundido en el primero para que la vuelta no salte, y la trama ordenada del estilo del
// juego); adelante, quieta, la cima de una loma como en la imagen de referencia del usuario
// (arte/fuentes/titulo/imagenes/escena_referencia.webp): la camara parada en ella y, mas alla del borde, abajo, el paisaje
// del video. En la cima, la yurta grande a la derecha con el armero delante (lanzas, arcos, la aljaba y el escudo), la
// leña y la fogata apagada; en el borde, de perfil, un caballo negro ensillado que mira el paisaje; piedras y hierbas.
// Arriba, el logo en 3D (assets/ui/logo.glb, de tools/modelos/titulo.py), que se mece despacio. No se toca: solo se mira.
// Todo se arma una vez (ts_init, con la ventana); al dibujar no se reserva nada. Sin el video, el titulo de siempre (la
// foto de fondo y el emblema).
#ifndef ESTEPA_TITLE_SCENE_H
#define ESTEPA_TITLE_SCENE_H

#include <stdbool.h>

#include "raylib.h"
#include "sim/inventory.h"
#include "world/props.h"

#define TS_FPS 12.0f   // los cuadros por segundo del video
#define TS_GRID 72     // la loma: TS_GRID x TS_GRID celdas
#define TS_TUFTS 1500  // las matas de pasto de la cima (tres hojas cada una)
#define TS_WEAPONS 6   // lo que se apoya en el armero
#define TS_DECOR 24    // a lo sumo, las piedras, las hierbas y lo del campamento

typedef struct {
    // El video: cada cuadro, los indices de su paleta (los del GIF: 256 colores a lo sumo), y el que se muestra, en
    // colores, para la textura. Asi ocupa 6 MB en lugar de 25.
    unsigned char *index;
    Color palette[256];
    Color *rgba;
    Texture2D frame;
    int w, h, frames, shown;
    // La escena.
    Model hill, grass, logo;
    Camera3D cam; // quieta, en la cima
    Props *props;
    const Inventory *inv;
    const InvItem *yurt, *rack, *horse, *weapon[TS_WEAPONS], *decor[TS_DECOR];
    bool video, scene, has_logo;
} TitleScene;

// Carga el video y el logo, y arma la loma y sus matas. false sin el video (el titulo de siempre).
bool ts_init(TitleScene *s, Props *props, const Inventory *inv);
void ts_unload(TitleScene *s);
bool ts_ready(const TitleScene *s);
bool ts_has_logo(const TitleScene *s);
// El fondo y la escena, a w x h (adentro del cuadro de baja resolucion, antes del menu); logo: tambien el logo (la
// pantalla del titulo; no la de cargar ni el instructivo).
void ts_draw(TitleScene *s, float time, int w, int h, bool logo);
// La altura de la loma (m) en (x, z): donde se apoya todo.
float ts_hill_height(float x, float z);

#endif
