#ifndef ESTEPA_RECINTO_H
#define ESTEPA_RECINTO_H

#include <stdbool.h>

// El piso de adentro de los recintos (src/world/props.c lo dibuja). Las yurtas y la tienda tienen la puerta abierta, y su
// pared no llega del todo al suelo. Por ahi se veia el suelo de afuera, claro, en lo que tiene que estar a la sombra.
//
// Adentro va un circulo oscuro a ras del suelo, con el borde un poco adentro de la pared. Copia los triangulos del suelo
// como se dibuja: sea cual sea la pendiente, ni flota ni se entierra.
//
// Las casas, los salones y los cuarteles tienen la puerta pintada: su suelo no se ve. Un recinto nuevo con abertura va en
// la tabla de recinto.c, con su radio de adentro.

// El radio de adentro del modelo de ese id (m, a escala 1, centrado en su origen), o 0 si no es un recinto.
float recinto_radio(const char *id);

// La altura del suelo en la esquina (x, z) de su grilla. false: alli no hay suelo.
typedef bool (*RecintoSuelo)(void *ctx, float x, float z, float *y);

// El suelo como se dibuja: una grilla de celdas de cell m desde (x0, z0), cada una partida en dos triangulos por la
// diagonal de (x + cell, z) a (x, z + cell). Asi son el terreno (src/world/terrain.c) y la loma del titulo. version
// cambia cuando cambia el suelo (otro mundo): lo que se armo con la de antes se rehace.
typedef struct {
    RecintoSuelo alto;
    void *ctx;
    float cell, x0, z0;
    unsigned version;
} RecintoGrilla;

#define RECINTO_LADOS 24  // el circulo, un poligono de tantos lados
#define RECINTO_CELDAS 12 // las celdas de la grilla que cubre un piso, por lado, como mucho (24 m con las de 2 m)

// Los triangulos del piso del circulo (cx, cz, r) sobre el suelo g, levantados lift m. En tris quedan las tres esquinas de
// cada uno (9 floats: x, y, z), a lo sumo max triangulos, con la normal hacia arriba. Es el poligono de RECINTO_LADOS
// lados cortado por cada triangulo de la grilla, a la altura de ese triangulo. Devuelve cuantos.
int recinto_piso(float cx, float cz, float r, const RecintoGrilla *g, float lift, float *tris, int max);

#endif
