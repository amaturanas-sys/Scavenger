#!/usr/bin/env python3
"""Los edificios de las ciudades del usuario (arte/fuentes/ciudades: sus mallas de Hunyuan3D, pintadas desde sus imagenes
de Gemini con hunyuan_pintar.py --ciudades), listos para traer. El color de cada pintada se lleva, en Lab, al de su
imagen (su media y su desvio, sin el fondo gris), como el de las piezas de las murallas (murallas.py): Hunyuan3D-2 Paint
las deja de 5 a 13 puntos de L mas oscuras que su imagen.

  python3 tools/modelos/ciudades.py                     # todas, a arte/modelos/fuentes/ciudades/<nombre>.glb (fuera de git)
  python3 tools/modelos/ciudades.py cabana_troncos ...  # solo esas
  python3 tools/modelos/ciudades.py --traer             # y cada una, al juego: modelos.py traer (--reemplazar)

El id de cada una y cuanto se gira para que su frente quede hacia +X, en EDIFICIOS: el frente de las mallas de Hunyuan3D
mira a +z (--girar 90). La carreta-casa (carro_yurta, con la lanza hacia -x: --girar 180) ya no esta: es la kibitka del
campamento (campamento.py), y aca la pisaria. Entran con su textura horneada de 256 px,
alisados (ALISAR: lo rugoso, aplanado conservando las aristas, con el relieve en la textura). Necesita
numpy, pillow y trimesh (tools/modelos/requirements.txt).
"""
import argparse
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
FUENTE = os.path.join(ROOT, "arte", "fuentes", "ciudades")
LISTOS = os.path.join(ROOT, "arte", "modelos", "fuentes", "ciudades")  # fuera de git, como las otras fuentes
TEXTURA = 256
ALISAR = 0.25  # m: lo rugoso que se aplana al traerlos, conservando las aristas (lowres.alisar_aristas)
EDIFICIOS = {  # nombre: (id del inventario, --girar)
    "cabana_troncos": ("estructura.vivienda.cabana_troncos", 90.0),
    "casa_piedra_lajas": ("estructura.vivienda.casa_piedra_lajas", 90.0),
    "casa_larga_piedra": ("estructura.vivienda.casa_larga_piedra", 90.0),
    "salon_jarl": ("estructura.palacio.salon_jarl", 90.0),
    "palacio_adobe": ("estructura.palacio.palacio_adobe", 90.0),
    "granero_postes": ("estructura.almacen.granero_postes", 90.0),
    "fuego_piedra": ("estructura.templo.fuego_piedra", 90.0),
    "cuartel_adobe": ("estructura.taller.cuartel_adobe", 90.0),
}


def referencia(ruta):
    """La media y el desvio en Lab de lo que no es fondo en la imagen: lo que se aparta del color de su borde (como
    hunyuan_pintar.mascara_fondo y murallas.referencia)."""
    from PIL import Image
    from puentes import lab
    img = np.asarray(Image.open(ruta).convert("RGB"), float)
    borde = np.median(np.concatenate([img[:4].reshape(-1, 3), img[-4:].reshape(-1, 3), img[:, :4].reshape(-1, 3),
                                      img[:, -4:].reshape(-1, 3)]), 0)
    a = img.reshape(-1, 3)
    c = lab(a[np.linalg.norm(a - borde, axis=1) > 40])
    return c.mean(0), c.std(0)


def igualar(nombre):
    """La pintada de nombre con su color llevado al de su imagen, a LISTOS. Devuelve la ruta."""
    import trimesh
    from murallas import igualar as igualar_textura
    me = trimesh.load(os.path.join(FUENTE, "pintadas", nombre + ".glb"), force="mesh", process=False)
    v, f, uv = np.asarray(me.vertices, float), np.asarray(me.faces), np.asarray(me.visual.uv, float)
    print(f"{nombre}:")
    img = igualar_textura(me.visual.material.baseColorTexture.convert("RGB"), uv, [(referencia(os.path.join(FUENTE, "imagenes", nombre + ".jpg")), f)])
    os.makedirs(LISTOS, exist_ok=True)
    ruta = os.path.join(LISTOS, nombre + ".glb")
    mat = trimesh.visual.material.PBRMaterial(baseColorTexture=img, metallicFactor=0.0, roughnessFactor=1.0)
    trimesh.Trimesh(v, f, process=False, visual=trimesh.visual.TextureVisuals(uv=uv, material=mat)).export(ruta)
    return ruta


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("nombres", nargs="*", help="los edificios (sin .glb; ninguno: todos los de EDIFICIOS)")
    ap.add_argument("--traer", action="store_true", help="y cada uno, al juego (modelos.py traer --reemplazar)")
    a = ap.parse_args()
    sys.path.insert(0, HERE)
    nombres = a.nombres or list(EDIFICIOS)
    for nombre in nombres:
        if nombre not in EDIFICIOS:
            raise SystemExit(f"{nombre}: no esta en EDIFICIOS ({', '.join(EDIFICIOS)})")
    for nombre in nombres:
        ruta = igualar(nombre)
        if a.traer:
            import modelos
            mid, girar = EDIFICIOS[nombre]
            modelos.traer(mid, archivo=ruta, girar=girar, fuente="otro", reemplazar=True, textura=TEXTURA, alisar=ALISAR)
    return 0


if __name__ == "__main__":
    sys.exit(main())
