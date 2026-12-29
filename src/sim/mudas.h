// Las mudas del protagonista (C puro, sin raylib). Su cuerpo va en cuatro piezas (cabeza, torso, piernas y pies) y
// cada pieza sale de una de sus cuatro mudas (tools/modelos/protagonista.py: el mismo esqueleto, las piezas en este
// orden en cada GLB y sus bordes a la misma altura): la base (el taparrabos, descalzo), la de cuero, la acolchada y la
// de hierro. Cual, segun lo que lleva puesto: la armadura antes que la ropa (las grebas, antes que las botas).
//  - La cabeza: el casco de escamas de hierro es la de la muda de hierro (el casco con su penacho); el gorro de piel, la
//    de cuero; el gorro puntiagudo, la acolchada. Los demas cascos van rigidos sobre la cabeza de la base, sin el moño
//    (la quinta pieza del GLB de la base).
//  - El torso: las corazas de cuero, de fieltro y de escamas de hierro; de la ropa, el deel (la acolchada) y las tunicas
//    de campesino y de lana (la de cuero), que llegan a las piernas. La coraza del culto va aparte, sobre la base.
//  - Las piernas: los faldares de cuero, de fieltro y de escamas de hierro (el faldon de cada muda).
//  - Los pies: las botas y las grebas de cuero, de fieltro y de hierro; de la ropa, las botas de piel y las de fieltro.
#ifndef ESTEPA_MUDAS_H
#define ESTEPA_MUDAS_H

#include <stdbool.h>

#include "apparel.h"
#include "armor.h"

typedef enum { PIEZA_CABEZA, PIEZA_TORSO, PIEZA_PIERNAS, PIEZA_PIES, PIEZA_COUNT } PiezaCuerpo;
#define PIEZA_MONO PIEZA_COUNT // el moño, la quinta pieza: solo en el GLB de la base

typedef enum { MUDA_BASE, MUDA_CUERO, MUDA_ACOLCHADO, MUDA_HIERRO, MUDA_COUNT } Muda;

typedef struct {
    unsigned char muda[PIEZA_COUNT]; // Muda de cada pieza
    bool mono;                       // el moño de la base se ve (no hay un casco rigido encima)
} MudasPuestas;

// El id del inventario del modelo de la muda (personaje.narrativo.protagonista y sus mudas).
const char *muda_id(Muda m);
// La muda de cada pieza con la armadura y la ropa puestas (cualquiera puede ser NULL).
MudasPuestas mudas_puestas(const Armor *armor, const Outfit *ropa);
// Las piezas que la prenda (id del inventario) pone de una muda: banderas 1 << PiezaCuerpo, y la muda en *muda. 0 si
// no es de ninguna (un casco rigido, la coraza del culto, una prenda sin muda): esas se dibujan aparte.
unsigned muda_de_prenda(const char *inv_id, Muda *muda);
// Las mallas de la muda m que se dibujan con lo puesto: banderas 1 << PiezaCuerpo (y 1 << PIEZA_MONO, en la base).
unsigned mudas_mallas(const MudasPuestas *mp, Muda m);

#endif
