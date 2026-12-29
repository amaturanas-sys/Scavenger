#!/usr/bin/env python3
"""Los modelos del campamento del usuario (arte/fuentes/campamento: sus mallas de Hunyuan3D, pintadas desde sus imagenes
de Gemini con hunyuan_pintar.py --campamento), listos para traer. Hunyuan3D-2 Paint las deja de 1,2 a 1,6 veces mas
oscuras que su imagen, y mas en el azul: el fieltro crema de las yurtas salia pardo. Cada canal de la textura de la
pintada se multiplica por lo que lleva su percentil PERCENTIL (el material que domina: el fieltro, los cueros, la piedra,
la madera) al de la cosa en la imagen, sin el fondo, como un balance de blancos: lo oscuro sigue oscuro y el contraste no
se estira. Llevar la media y el desvio de la imagen, como ciudades.py, dejaba el fieltro en la media de la imagen, con
sus sogas, su puerta y sus sombras, y lo moteaba.

  python3 tools/modelos/campamento.py               # todos, a arte/modelos/fuentes/campamento/<nombre>.glb (fuera de git)
  python3 tools/modelos/campamento.py fogata ...    # solo esos
  python3 tools/modelos/campamento.py --traer       # y cada uno, al juego: modelos.py traer (--reemplazar)

El id de cada uno, cuanto se gira para que su frente quede hacia +X (las mallas de Hunyuan3D miran a +z: --girar 90) y
cuanto se alisa, en MODELOS. Entran con su textura horneada de 256 px y la cascara (lowres: la pared de fieltro tiene
grosor, y su cara de adentro, que ninguna vista de la pintada ve, no mancha la de afuera). Necesita numpy, pillow y
trimesh (tools/modelos/requirements.txt).
"""
import argparse
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
FUENTE = os.path.join(ROOT, "arte", "fuentes", "campamento")
LISTOS = os.path.join(ROOT, "arte", "modelos", "fuentes", "campamento")  # fuera de git, como las otras fuentes
TEXTURA = 256
PERCENTIL = 90  # el del material que domina, iluminado (el juego le pone su luz: la pared en sombra, al 55 %)
GANANCIA = (0.5, 2.0)  # cuanto puede aclarar u oscurecer cada canal
FONDO = 40.0  # lo que se aparta mas que esto del color del borde de la imagen es la cosa (como ciudades.referencia)
# Lo de tela y cuero, sin alisar: el relieve que el alisado pasa a la textura (lowres._relieve) moteaba el fieltro con
# los bultitos de la malla de Hunyuan3D. La piedra y la madera, apenas.
MODELOS = {  # nombre: (id del inventario, --girar, --alisar en m)
    "fogata": ("estructura.campamento.fogata", 90.0, 0.03),
    "yurta_comun": ("estructura.vivienda.yurta_comun", 90.0, 0.0),
    "yurta_jefe": ("estructura.vivienda.yurta_jefe", 90.0, 0.0),
    "tienda_cueros": ("estructura.vivienda.tienda_ligera", 90.0, 0.0),
    "kibitka": ("estructura.vivienda.carro_yurta", 90.0, 0.0),
    "armero": ("estructura.campamento.armero", 90.0, 0.03),
}


def objeto(ruta):
    """Los colores (n, 3) de la cosa en su imagen: lo que se aparta mas de FONDO del color de su borde."""
    from PIL import Image
    img = np.asarray(Image.open(ruta).convert("RGB"), float)
    borde = np.median(np.concatenate([img[:4].reshape(-1, 3), img[-4:].reshape(-1, 3), img[:, :4].reshape(-1, 3),
                                      img[:, -4:].reshape(-1, 3)]), 0)
    a = img.reshape(-1, 3)
    return a[np.linalg.norm(a - borde, axis=1) > FONDO]


def ganancia(pintada, imagen):
    """La de cada canal (3,): lleva el percentil PERCENTIL de los colores de la pintada (n, 3) al de los de la imagen
    (m, 3), entre GANANCIA."""
    pc = np.maximum(np.percentile(pintada, PERCENTIL, axis=0), 1.0)
    return np.clip(np.percentile(imagen, PERCENTIL, axis=0) / pc, *GANANCIA)


def igualar(nombre):
    """La pintada de nombre con su color llevado al de su imagen (ganancia), a LISTOS. Devuelve la ruta."""
    import trimesh
    from PIL import Image
    from puentes import usados
    me = trimesh.load(os.path.join(FUENTE, "pintadas", nombre + ".glb"), force="mesh", process=False)
    v, f, uv = np.asarray(me.vertices, float), np.asarray(me.faces), np.asarray(me.visual.uv, float)
    img = me.visual.material.baseColorTexture.convert("RGB")
    a = np.asarray(img, float).copy()
    m = usados(img.size, uv, f)
    g = ganancia(a[m], objeto(os.path.join(FUENTE, "imagenes", nombre + ".jpg")))
    a[m] = np.clip(a[m] * g, 0.0, 255.0)
    print(f"{nombre}: ganancia {g[0]:.2f} {g[1]:.2f} {g[2]:.2f} ({m.sum()} texeles)")
    os.makedirs(LISTOS, exist_ok=True)
    ruta = os.path.join(LISTOS, nombre + ".glb")
    mat = trimesh.visual.material.PBRMaterial(baseColorTexture=Image.fromarray(a.round().astype(np.uint8)),
                                              metallicFactor=0.0, roughnessFactor=1.0)
    trimesh.Trimesh(v, f, process=False, visual=trimesh.visual.TextureVisuals(uv=uv, material=mat)).export(ruta)
    return ruta


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("nombres", nargs="*", help="los modelos (sin .glb; ninguno: todos los de MODELOS)")
    ap.add_argument("--traer", action="store_true", help="y cada uno, al juego (modelos.py traer --reemplazar)")
    a = ap.parse_args()
    sys.path.insert(0, HERE)
    nombres = a.nombres or list(MODELOS)
    for nombre in nombres:
        if nombre not in MODELOS:
            raise SystemExit(f"{nombre}: no esta en MODELOS ({', '.join(MODELOS)})")
    for nombre in nombres:
        ruta = igualar(nombre)
        if a.traer:
            import modelos
            mid, girar, alisar = MODELOS[nombre]
            modelos.traer(mid, archivo=ruta, girar=girar, fuente="otro", reemplazar=True, textura=TEXTURA, alisar=alisar,
                          cascara=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
