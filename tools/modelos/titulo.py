#!/usr/bin/env python3
"""El logo en 3D de la pantalla de inicio (src/game/title_scene.c), de la malla de Hunyuan3D del usuario
(arte/fuentes/titulo: SCAVENGERS THRIVE en dos renglones, de hierro con bordes de bronce), pintada desde su imagen con
hunyuan_pintar.py --titulo: su color, llevado al de la imagen como los modelos del campamento (campamento.ganancia), y
bajado al estilo del juego con lowres (textura de 256 px y la cascara), sin la luz del sol horneada: en la pantalla mira
a la camara, y con esa luz quedaria en sombra.

  python3 tools/modelos/titulo.py    # a assets/ui/logo.glb (y la igualada, a arte/modelos/fuentes/titulo/logo.glb)

No es un objeto del inventario: el juego lo carga por su ruta, como el fondo del titulo. Necesita numpy, pillow y trimesh
(tools/modelos/requirements.txt).
"""
import json
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
FUENTE = os.path.join(ROOT, "arte", "fuentes", "titulo")
LISTO = os.path.join(ROOT, "arte", "modelos", "fuentes", "titulo", "logo.glb")  # fuera de git
SALIDA = os.path.join(ROOT, "assets", "ui", "logo.glb")
MEDIDAS = (2.0, 0.9, 0.16)  # m: ancho (Z), alto (Y) y grueso (X, hacia el frente), como en el inventario
TRIS = 3000  # las letras, legibles a ~300 px de ancho
GIRAR = 90.0  # el frente de las mallas de Hunyuan3D mira a +z: a +X, como todo


def igualar():
    """La pintada del logo con su color llevado al de su imagen (campamento.ganancia), a LISTO. Devuelve la ganancia."""
    import trimesh
    from PIL import Image
    from campamento import ganancia, objeto
    from puentes import usados
    me = trimesh.load(os.path.join(FUENTE, "pintadas", "logo.glb"), force="mesh", process=False)
    v, f, uv = np.asarray(me.vertices, float), np.asarray(me.faces), np.asarray(me.visual.uv, float)
    img = me.visual.material.baseColorTexture.convert("RGB")
    a = np.asarray(img, float).copy()
    m = usados(img.size, uv, f)
    g = ganancia(a[m], objeto(os.path.join(FUENTE, "imagenes", "logo.jpg")))
    a[m] = np.clip(a[m] * g, 0.0, 255.0)
    os.makedirs(os.path.dirname(LISTO), exist_ok=True)
    mat = trimesh.visual.material.PBRMaterial(baseColorTexture=Image.fromarray(a.round().astype(np.uint8)),
                                              metallicFactor=0.0, roughnessFactor=1.0)
    trimesh.Trimesh(v, f, process=False, visual=trimesh.visual.TextureVisuals(uv=uv, material=mat)).export(LISTO)
    return g


def main():
    sys.path.insert(0, HERE)
    import lowres
    g = igualar()
    data, informe = lowres.convertir(LISTO, MEDIDAS, TRIS, girar=GIRAR, luz=False, textura=256, cascara=True,
                                     nombre="logo")
    with open(SALIDA, "wb") as f:
        f.write(data)
    print(f"logo: ganancia {g[0]:.2f} {g[1]:.2f} {g[2]:.2f}; {json.dumps(informe, ensure_ascii=False)}")
    print(f"escrito {os.path.relpath(SALIDA, ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
