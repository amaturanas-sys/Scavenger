#!/usr/bin/env python3
"""El turntable de las personas de la estepa: Hunyuan3D-2 Paint (https://github.com/Tencent-Hunyuan/Hunyuan3D-2, con la
Tencent Hunyuan 3D 2.0 Community License, como sus mallas), en la CPU de este entorno, sin servicios de afuera.

Desde la imagen de frente de cada persona (arte/fuentes/personajes/imagenes/pNN.jpg con su mascara), Hunyuan3D-2 Paint
genera las vistas de alrededor (frente, derecha, espalda, izquierda, arriba y abajo) sobre la geometria de su misma
malla (modelos/pNN.glb, tal cual: sus triangulos no cambian) y las hornea en una textura. De cada persona queda
pintadas/pNN.glb: la malla con su UV y la textura en JPEG de TAM x TAM. personajes.py toma de ahi lo que no se ve de
frente (textura, 2c).

Una vez, el entorno (PyTorch de PyPI; los pesos, de Hugging Face, unos 7 GB en su cache):

  python3 -m venv .venv-pintar
  .venv-pintar/bin/pip install -r tools/modelos/requirements-pintar.txt

Y despues:

  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py [numeros]           # las personas (todas: 1 a 68)
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --animales [--repintar | --solo hiena vaca]  # a animales/pintadas
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --naves [--repintar | --solo larga remo]   # a naves/pintadas
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --puentes [--repintar | --solo pila]       # a puentes/pintadas
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --murallas [--repintar | --solo torre_adobe]  # a murallas/pintadas
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --ciudades [--repintar | --solo salon_jarl]   # a ciudades/pintadas
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --quemadas [--repintar | --solo bruto_hiena]  # a quemadas/pintadas
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --naufragios [--repintar | --solo pecio]  # a naufragios/pintadas
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --campamento [--repintar | --solo fogata]  # a campamento/pintadas
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --titulo [--repintar]  # el logo, a titulo/pintadas
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --protagonista [--repintar | --solo hierro]  # a protagonista_3/pintadas
  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py --malla M.glb --imagen I.png [--mascara K.png] --salida S.glb

Los animales que salieron de una imagen de costado (los de la ficha de animales.py y los de MEJORES de rigs.py, sin
los de pelaje) se pintan desde esa imagen, con su silueta sobre el fondo liso (si es un croma verde, sin el verde que
derrama en el pelo: sin_verde); animales.py y rigs.py toman de su pintada el color de cada vertice. --animales pinta
los que aun no la tienen.

El codigo de Hunyuan3D-2 se baja de GitHub en su commit HY3D (a build/hunyuan3d-2) y se adapta a la CPU (CPU): sin
CUDA, en bfloat16 (las AMX del procesador), con la imagen sin luz en PASOS_LUZ pasos, a RENDER pixeles en vez de 2048
y con su rasterizador CUDA hecho en PyTorch (rasterizar, con sus mismas cuentas).
"""
import argparse
import io
import os
import subprocess
import sys
import time
import types

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
FUENTES = os.path.join(ROOT, "arte", "fuentes", "personajes")
PINTADAS = os.path.join(FUENTES, "pintadas")
HY3D_URL = "https://github.com/Tencent-Hunyuan/Hunyuan3D-2"
HY3D = "f8db63096c8282cb27354314d896feba5ba6ff8a"
CODIGO = os.path.join(ROOT, "build", "hunyuan3d-2")
TAM = 1024  # el lado de la textura que se guarda
RENDER = 1024  # el de las vistas y la textura horneada (Hunyuan3D-2 usa 2048)
PASOS_LUZ = 30  # los de la imagen sin luz (Hunyuan3D-2 usa 50)
CPU = [  # (archivo, de, a): todas las veces
    ("hy3dgen/texgen/pipelines.py", "self.device = 'cuda'", "self.device = 'cpu'"),
    ("hy3dgen/texgen/pipelines.py", "self.render_size = 2048", "self.render_size = %d" % RENDER),
    ("hy3dgen/texgen/pipelines.py", "self.texture_size = 2048", "self.texture_size = %d" % RENDER),
    ("hy3dgen/texgen/utils/dehighlight_utils.py", "torch.float16", "torch.bfloat16"),
    ("hy3dgen/texgen/utils/dehighlight_utils.py", "num_inference_steps=50", "num_inference_steps=%d" % PASOS_LUZ),
    ("hy3dgen/texgen/utils/multiview_utils.py", "torch.float16", "torch.bfloat16"),
    ("hy3dgen/texgen/hunyuanpaint/pipeline.py", ").to('cuda')", ").to('cpu')"),
    ("hy3dgen/texgen/hunyuanpaint/pipeline.py", '.half().to("cuda")', ".to(torch.bfloat16)"),
    ("hy3dgen/texgen/hunyuanpaint/pipeline.py", "device='cuda'", "device='cpu'"),
    ("hy3dgen/texgen/hunyuanpaint/unet/modules.py", "position.half()", "position.to(torch.bfloat16)"),
    ("hy3dgen/texgen/differentiable_renderer/mesh_render.py", "device='cuda'", "device='cpu'"),
]
REPO_HF = "tencent/Hunyuan3D-2"
SUBCARPETAS = ("hunyuan3d-delight-v2-0", "hunyuan3d-paint-v2-0-turbo")  # la imagen sin luz y las vistas
PESOS = os.path.join(ROOT, "build", "hunyuan3d-2-pesos")
UNET = [  # (de, a) en el unet/modules.py de los pesos de las vistas: diffusers arma la UNet con el de su carpeta
    ("position.half()", "position.to(torch.bfloat16)"),
    # Armada ya en bfloat16 y con el checkpoint (5,5 GB en fp32) leido del disco (mmap): armada en fp32, con el
    # checkpoint entero en memoria, pasaba de los 15 GB.
    ("        unet = UNet2DConditionModel(**config)\n        unet = UNet2p5DConditionModel(unet)\n"
     "        unet_ckpt = torch.load(unet_ckpt_path, map_location='cpu', weights_only=True)\n",
     "        _d = torch.get_default_dtype()\n        torch.set_default_dtype(torch_dtype)\n"
     "        unet = UNet2p5DConditionModel(UNet2DConditionModel(**config))\n        torch.set_default_dtype(_d)\n"
     "        unet_ckpt = torch.load(unet_ckpt_path, map_location='cpu', weights_only=True, mmap=True)\n"),
]


def baricentricas(t, x, y):
    """Las baricentricas de los puntos (x, y) en los triangulos 2D t (..., 3, 2), con las cuentas del kernel de
    custom_rasterizer (rasterizer.h); -1 en los triangulos sin area."""
    import torch
    ax, ay, bx, by, cx, cy = t[..., 0, 0], t[..., 0, 1], t[..., 1, 0], t[..., 1, 1], t[..., 2, 0], t[..., 2, 1]
    area = (cx - ax) * (by - ay) - (bx - ax) * (cy - ay)
    inv = 1.0 / torch.where(area == 0, torch.ones_like(area), area)
    beta = ((cx - ax) * (y - ay) - (x - ax) * (cy - ay)) * inv
    gamma = ((x - ax) * (by - ay) - (bx - ax) * (y - ay)) * inv
    l = torch.stack(torch.broadcast_tensors(1.0 - beta - gamma, beta, gamma), -1)
    return torch.where((area == 0)[..., None], torch.full_like(l, -1.0), l)


def rasterizar(pos, tri, resolution, clamp_depth=None, use_depth_prior=0):
    """custom_rasterizer.rasterize de Hunyuan3D-2 en PyTorch (el suyo es un kernel CUDA), con sus mismas cuentas: de
    cada pixel, 1 + la cara mas cercana (0: ninguna) y sus baricentricas con perspectiva. pos: (1, n, 4), en el espacio
    de recorte. Los triangulos van por tandas del mismo tamano de caja, y la profundidad, como en el kernel: el minimo
    de (profundidad cuantizada, cara)."""
    import torch
    V, F = pos[0].float(), tri.long()
    alto, ancho = int(resolution[0]), int(resolution[1])
    w = V[:, 3]
    S = torch.stack([(V[:, 0] / w * 0.5 + 0.5) * (ancho - 1) + 0.5, (0.5 + 0.5 * V[:, 1] / w) * (alto - 1) + 0.5,
                     V[:, 2] / w * 0.49999 + 0.5], 1)
    T, m = S[F], len(F)
    vacio = torch.iinfo(torch.int64).max
    z = torch.full((alto * ancho,), vacio, dtype=torch.int64)
    x0, y0 = torch.floor(T[..., 0].min(1).values).long(), torch.floor(T[..., 1].min(1).values).long()
    x1, y1 = torch.ceil(T[..., 0].max(1).values).long(), torch.ceil(T[..., 1].max(1).values).long()
    lado = torch.maximum(x1 - x0, y1 - y0) + 1
    cubeta = torch.pow(2.0, torch.ceil(torch.log2(lado.float().clamp(min=1.0)))).long()
    dentro = (x1 >= 0) & (y1 >= 0) & (x0 < ancho) & (y0 < alto) & (lado <= 2 * max(alto, ancho))
    previa = None
    if use_depth_prior and clamp_depth is not None and clamp_depth.numel():
        previa = clamp_depth.reshape(-1).float() * 0.49999 + 0.5 + 1e-6
    for b in torch.unique(cubeta[dentro]).tolist():
        idx = torch.nonzero(dentro & (cubeta == b)).squeeze(1)
        oy, ox = torch.meshgrid(torch.arange(b), torch.arange(b), indexing="ij")
        tanda = max(1, (1 << 22) // (b * b))
        for i in range(0, len(idx), tanda):
            I = idx[i:i + tanda]
            px, py = x0[I, None, None] + ox, y0[I, None, None] + oy
            l = baricentricas(T[I, None, None, :, :2], px.float() + 0.5, py.float() + 0.5)
            ok = (l >= 0).all(-1) & (l <= 1).all(-1) & (px >= 0) & (px < ancho) & (py >= 0) & (py < alto)
            prof = (l * T[I, None, None, :, 2]).sum(-1)
            pix = (py * ancho + px).clamp(0, alto * ancho - 1)
            if previa is not None:
                ok &= prof >= previa[pix]
            tok = (prof * 262144).long() * (m + 1) + (I[:, None, None] + 1)
            z.scatter_reduce_(0, pix[ok], tok[ok], reduce="amin")
    hay = z != vacio
    cara = torch.where(hay, torch.remainder(z, m + 1), torch.zeros_like(z))
    bar = torch.zeros(alto * ancho, 3)
    pix = torch.nonzero(hay).squeeze(1)
    fi = cara[pix] - 1
    l = baricentricas(T[fi, :, :2], (pix % ancho).float() + 0.5, torch.div(pix, ancho, rounding_mode="floor").float()
                      + 0.5) / w[F[fi]]
    bar[pix] = l / l.sum(1, keepdim=True)
    return cara.view(alto, ancho).int(), bar.view(alto, ancho, 3)


def interpolar(col, findices, barycentric, tri):
    """custom_rasterizer.interpolate de Hunyuan3D-2, tal cual."""
    import torch
    f = findices - 1 + (findices == 0)
    vcol = col[0, tri.long()[f.long()]]
    return torch.sum(barycentric.view(*barycentric.shape, 1) * vcol, axis=-2).unsqueeze(0)


def preparar():
    """El codigo de Hunyuan3D-2 en su commit, adaptado a la CPU (CPU), y el rasterizador en PyTorch en lugar de su
    extension CUDA."""
    if not os.path.isdir(os.path.join(CODIGO, ".git")):
        subprocess.run(["git", "init", "-q", CODIGO], check=True)
        subprocess.run(["git", "-C", CODIGO, "fetch", "-q", "--depth", "1", HY3D_URL, HY3D], check=True)
    subprocess.run(["git", "-C", CODIGO, "checkout", "-q", "-f", HY3D], check=True)
    for ruta, de, a in CPU:
        p = os.path.join(CODIGO, ruta)
        with open(p, encoding="utf-8") as f:
            txt = f.read()
        if de not in txt:
            raise RuntimeError("%s: no esta %r" % (ruta, de))
        with open(p, "w", encoding="utf-8") as f:
            f.write(txt.replace(de, a))
    m = types.ModuleType("custom_rasterizer")
    m.rasterize, m.interpolate = rasterizar, interpolar
    sys.modules["custom_rasterizer"] = m
    sys.path.insert(0, CODIGO)


def vista_pesos():
    """Los pesos de Hugging Face (REPO_HF, SUBCARPETAS), vistos desde PESOS con enlaces, salvo el unet/modules.py de
    las vistas: una copia adaptada a la CPU (UNET). Devuelve PESOS."""
    import shutil
    from huggingface_hub import snapshot_download
    for sub in SUBCARPETAS:
        hf = os.path.join(snapshot_download(REPO_HF, allow_patterns=[sub + "/*"]), sub)
        dst = os.path.join(PESOS, sub)
        if os.path.isdir(dst):
            shutil.rmtree(dst)  # solo los enlaces y la copia
        for raiz, _, archivos in os.walk(hf):
            os.makedirs(os.path.join(dst, os.path.relpath(raiz, hf)), exist_ok=True)
            for a in archivos:
                o, d = os.path.realpath(os.path.join(raiz, a)), os.path.join(dst, os.path.relpath(raiz, hf), a)
                shutil.copyfile(o, d) if a == "modules.py" else os.symlink(o, d)
    mod = os.path.join(PESOS, SUBCARPETAS[1], "unet", "modules.py")
    with open(mod, encoding="utf-8") as f:
        txt = f.read()
    for de, a in UNET:
        if de not in txt:
            raise RuntimeError("%s: no esta %r" % (mod, de))
        txt = txt.replace(de, a)
    with open(mod, "w", encoding="utf-8") as f:
        f.write(txt)
    return PESOS


def guardar(p, ruta):
    """La malla pintada, con la textura en TAM x TAM y en JPEG tambien dentro del GLB."""
    from PIL import Image
    mat = p.visual.material
    campo = "baseColorTexture" if getattr(mat, "baseColorTexture", None) is not None else "image"
    b = io.BytesIO()
    getattr(mat, campo).convert("RGB").resize((TAM, TAM), Image.LANCZOS).save(b, "JPEG", quality=90)
    setattr(mat, campo, Image.open(io.BytesIO(b.getvalue())))
    p.export(ruta + ".tmp.glb")
    os.replace(ruta + ".tmp.glb", ruta)


def mascara_fondo(imagen, salida):
    """La silueta de una imagen de referencia sobre un fondo liso (el color de su borde), como en animales.py: lo que
    se aparta de el, la parte mas grande y sin agujeros."""
    import numpy as np
    from PIL import Image
    from scipy import ndimage
    img = np.asarray(Image.open(imagen).convert("RGB"), float)
    borde = np.concatenate([img[:4].reshape(-1, 3), img[-4:].reshape(-1, 3), img[:, :4].reshape(-1, 3),
                            img[:, -4:].reshape(-1, 3)])
    sil = ndimage.binary_opening(np.linalg.norm(img - np.median(borde, 0), axis=2) > 40, iterations=2)
    lab, n = ndimage.label(sil)
    if n:
        sil = ndimage.binary_fill_holes(lab == (np.argmax(np.bincount(lab.ravel())[1:]) + 1))
    os.makedirs(os.path.dirname(salida), exist_ok=True)
    Image.fromarray((sil * 255).astype(np.uint8)).save(salida)


def sin_verde(imagen, salida):
    """La imagen de un animal sobre un croma verde (la hiena, la vaca) sin el verde que el fondo derrama en el pelo (la
    cola de la hiena salia verde por debajo en su pintada): el verde de cada pixel, a lo sumo el promedio de su rojo y
    su azul, como en animales.color_de_imagen. La escribe en salida y devuelve esa ruta; si el fondo no es verde,
    devuelve imagen. Solo para los animales: el fondo de las personas es el color de su ropa, que puede ser verde."""
    import numpy as np
    from PIL import Image
    img = np.asarray(Image.open(imagen).convert("RGB")).astype(np.int16)
    borde = np.concatenate([img[:4].reshape(-1, 3), img[-4:].reshape(-1, 3), img[:, :4].reshape(-1, 3),
                            img[:, -4:].reshape(-1, 3)])
    fondo = np.median(borde, 0)
    if not (fondo[1] > fondo[0] + 40 and fondo[1] > fondo[2] + 40):
        return imagen
    img[..., 1] = np.minimum(img[..., 1], (img[..., 0] + img[..., 2]) // 2)
    os.makedirs(os.path.dirname(salida), exist_ok=True)
    Image.fromarray(img.astype(np.uint8)).save(salida)
    return salida


def lado_de(mid):
    """La vista de costado de un id en arte/referencias: la de vista «lado» en referencias.json, recortada de su hoja de
    tres vistas sobre fondo blanco y mirando a la izquierda, como las imagenes de las que salieron las mallas de
    Hunyuan3D. None si no tiene."""
    import json
    with open(os.path.join(ROOT, "arte", "referencias", "referencias.json"), encoding="utf-8") as a:
        refs = json.load(a)
    for e in refs.get(mid, {}).values():
        if e.get("vista") == "lado":
            return os.path.join(ROOT, e["archivo"])
    return None


def espejada(imagen, salida):
    """La imagen espejada de izquierda a derecha, en salida (devuelve esa ruta)."""
    from PIL import Image, ImageOps
    os.makedirs(os.path.dirname(salida), exist_ok=True)
    ImageOps.mirror(Image.open(imagen).convert("RGB")).save(salida)
    return salida


def trabajos_animales(repintar=False, solo=(), carpeta=None):
    """Los animales que salieron de una imagen (Hunyuan3D), con esa imagen: los de la ficha de animales.py (su malla, en
    arte/fuentes/animales/modelos) y los de MEJORES de rigs.py (en mejores/; los de pelaje, no: su color lo pone el
    juego). Los de MEJORES sin imagen propia (los caballos y el lobo, que tomaban el color de su malla de para_riggear),
    desde la vista de costado de su hoja de tres vistas (lado_de). Y las mallas de para_riggear (animales.PARA_RIGGEAR),
    tambien desde la suya (o desde la imagen del usuario, si su hoja es la de otro animal: animales.IMAGEN_PROPIA),
    espejada: esas miran a +X, y la vista de frente de Hunyuan3D-2 Paint (desde +Z) las ve con la cabeza a la derecha.
    A arte/fuentes/animales/pintadas, con el nombre de la malla (animales.pintada_de); las que ya
    estan, no, salvo repintar. Con solo (nombres de malla, sin .glb), solo esas, aunque ya esten. Las imagenes que arma
    (espejadas, sin verde, las mascaras), en carpeta (build/pintar)."""
    import animales
    import rigs
    base = os.path.join(ROOT, "arte", "fuentes", "animales")
    pares = [(os.path.join(base, "modelos", archivo), color, None)
             for archivo, _, color in (animales.FICHA[n] for n in sorted(animales.FICHA))]
    pares += [(os.path.join(rigs.MEJORES_DIR, mid.split(".")[-1] + ".glb"), m[3], mid) for mid, m in rigs.MEJORES.items()]
    pares += [(os.path.join(ROOT, "arte", "modelos", "para_riggear", mid + ".glb"), "espejada", mid)
              for mid in animales.PARA_RIGGEAR]
    out = []
    for malla, color, mid in pares:
        nombre = os.path.splitext(os.path.basename(malla))[0]
        salida = animales.pintada_de(malla)
        if (solo and nombre not in solo) or (os.path.exists(salida) and not (repintar or solo)):
            continue
        nombre = os.path.join(carpeta or os.path.join(ROOT, "build", "pintar"), nombre)
        if color in ("pintada", "espejada") and mid:
            img = (animales.imagen_de(os.path.join(base, "imagenes"), *animales.IMAGEN_PROPIA[mid])
                   if mid in animales.IMAGEN_PROPIA else lado_de(mid))
            if img and color == "espejada":
                img = espejada(img, nombre + "_espejada.png")
        elif isinstance(color, tuple) and isinstance(color[0], str) and color[0] != "pelaje":
            img = animales.imagen_de(os.path.join(base, "imagenes"), *color)
        else:
            img = None
        if img is None:
            continue
        mascara_fondo(img, nombre + "_mascara.png")
        out.append((malla, sin_verde(img, nombre + "_sin_verde.png"), nombre + "_mascara.png", salida))
    return out


NAVES = os.path.join(ROOT, "arte", "fuentes", "naves")
PUENTES = os.path.join(ROOT, "arte", "fuentes", "puentes")
MURALLAS = os.path.join(ROOT, "arte", "fuentes", "murallas")
CIUDADES = os.path.join(ROOT, "arte", "fuentes", "ciudades")
QUEMADAS = os.path.join(ROOT, "arte", "fuentes", "quemadas")
NAUFRAGIOS = os.path.join(ROOT, "arte", "fuentes", "naufragios")
CAMPAMENTO = os.path.join(ROOT, "arte", "fuentes", "campamento")
TITULO = os.path.join(ROOT, "arte", "fuentes", "titulo")


def personas():
    """Los numeros de las personas con malla (arte/fuentes/personajes/modelos/pNN.glb): las 67 de la ficha y el remero."""
    return sorted(int(a[1:3]) for a in os.listdir(os.path.join(FUENTES, "modelos")) if a[0] == "p" and a.endswith(".glb"))


def trabajos_fuente(fuente, repintar=False, solo=(), carpeta=None):
    """Las mallas de una carpeta de arte/fuentes con modelos/, imagenes/ y pintadas/ (las naves y el remo, NAVES; los
    puentes, PUENTES; las piezas de las murallas, MURALLAS; las casas, los palacios y los talleres de las ciudades,
    CIUDADES; los restos de naves, las anforas y los esqueletos, NAUFRAGIOS): cada malla de modelos/ desde su imagen de imagenes/ (el mismo nombre, sobre un fondo liso: blanco, o el
    gris de las de Gemini), a pintadas/. Las que ya estan, no, salvo repintar; con solo (nombres), solo esas. Las
    mascaras, en carpeta (build/pintar)."""
    out = []
    for archivo in sorted(os.listdir(os.path.join(fuente, "modelos"))):
        nombre = os.path.splitext(archivo)[0]
        salida = os.path.join(fuente, "pintadas", archivo)
        if (solo and nombre not in solo) or (os.path.exists(salida) and not (repintar or solo)):
            continue
        img = os.path.join(fuente, "imagenes", nombre + ".jpg")
        base = os.path.join(carpeta or os.path.join(ROOT, "build", "pintar"), os.path.basename(fuente) + "_" + nombre)
        mascara_fondo(img, base + "_mascara.png")
        out.append((os.path.join(fuente, "modelos", archivo), sin_verde(img, base + "_sin_verde.png"), base + "_mascara.png",
                    salida))
    return out


def trabajos_protagonista(repintar=False, solo=(), carpeta=None):
    """Las seis mallas nuevas del protagonista (arte/fuentes/protagonista_3, protagonista.NUEVAS), cada una desde su
    imagen de frente sobre fondo negro, con su mascara (protagonista.imagen_de_frente: la de hierro, la figura de frente
    de su hoja de vistas), a pintadas/. Las que ya estan, no, salvo repintar; con solo (nombres), solo esas. Las imagenes
    y las mascaras, en carpeta (build/pintar)."""
    import protagonista
    carpeta = carpeta or os.path.join(ROOT, "build", "pintar")
    os.makedirs(carpeta, exist_ok=True)
    out = []
    for n in protagonista.NUEVAS:
        salida = os.path.join(protagonista.FUENTES_3, "pintadas", n + ".glb")
        if (solo and n not in solo) or (os.path.exists(salida) and not (repintar or solo)):
            continue
        im, mm = protagonista.imagen_de_frente(n)
        base = os.path.join(carpeta, "protagonista_" + n)
        im.save(base + ".png")
        mm.save(base + "_mascara.png")
        out.append((os.path.join(protagonista.FUENTES_3, "modelos", n + ".glb"), base + ".png", base + "_mascara.png", salida))
    return out


def trabajos_quemadas(repintar=False, solo=(), carpeta=None):
    """Los brutos, los caidos, las ruinas, los campos y los arboles de las tierras quemadas (QUEMADAS), como
    trabajos_fuente, pero cada malla desde la imagen que dice quemadas.json (dos mallas salieron de la misma) y, si
    lleva recorte (x0, y0, x1, y1, en fracciones), solo ese pedazo: de la hoja de tres vistas, la de frente."""
    import json
    from PIL import Image
    with open(os.path.join(QUEMADAS, "quemadas.json"), encoding="utf-8") as fh:
        info = json.load(fh)
    out = []
    for archivo in sorted(os.listdir(os.path.join(QUEMADAS, "modelos"))):
        nombre = os.path.splitext(archivo)[0]
        salida = os.path.join(QUEMADAS, "pintadas", archivo)
        if (solo and nombre not in solo) or (os.path.exists(salida) and not (repintar or solo)):
            continue
        if not info.get(nombre, {}).get("imagen"):  # todavia sin su imagen (los modulos llegaron antes)
            continue
        img = os.path.join(QUEMADAS, "imagenes", info[nombre]["imagen"])
        base = os.path.join(carpeta or os.path.join(ROOT, "build", "pintar"), "quemadas_" + nombre)
        if "recorte" in info[nombre]:
            im = Image.open(img).convert("RGB")
            x0, y0, x1, y1 = info[nombre]["recorte"]
            os.makedirs(os.path.dirname(base), exist_ok=True)
            im.crop((round(x0 * im.width), round(y0 * im.height), round(x1 * im.width), round(y1 * im.height))).save(base + "_recorte.png")
            img = base + "_recorte.png"
        mascara_fondo(img, base + "_mascara.png")
        out.append((os.path.join(QUEMADAS, "modelos", archivo), img, base + "_mascara.png", salida))
    return out


def pintar(trabajos, log=print):
    """Cada (malla, imagen, mascara, salida), pintada. Una que falla no para las demas."""
    preparar()
    import torch
    import trimesh
    from PIL import Image
    from hy3dgen.texgen import Hunyuan3DPaintPipeline
    torch.set_num_threads(os.cpu_count() or 4)
    t0 = time.time()
    pipe = Hunyuan3DPaintPipeline.from_pretrained(vista_pesos())
    log("Hunyuan3D-2 Paint, cargado en %.0f s" % (time.time() - t0))
    for malla, imagen, mascara, salida in trabajos:
        t0 = time.time()
        try:
            im = Image.open(imagen)
            if mascara:
                im = im.convert("RGB")
                im.putalpha(Image.open(mascara).convert("L"))
            os.makedirs(os.path.dirname(salida), exist_ok=True)
            guardar(pipe(trimesh.load(malla, force="mesh"), image=im), salida)
            log("%s: %.0f s" % (os.path.basename(salida), time.time() - t0))
        except Exception as e:
            log("%s: %s: %s" % (os.path.basename(salida), type(e).__name__, e))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("numeros", nargs="*", type=int, help="las personas (1 a 68; ninguna: todas)")
    ap.add_argument("--animales", action="store_true",
                    help="los animales que salieron de una imagen (animales.py y rigs.py) y aun no tienen pintada")
    ap.add_argument("--naves", action="store_true",
                    help="las naves y el remo de arte/fuentes/naves que aun no tienen pintada (desde su imagen)")
    ap.add_argument("--murallas", action="store_true",
                    help="las piezas de las murallas de arte/fuentes/murallas que aun no tienen pintada (desde su imagen)")
    ap.add_argument("--ciudades", action="store_true",
                    help="las casas, los palacios y los talleres de arte/fuentes/ciudades que aun no tienen pintada (desde su imagen)")
    ap.add_argument("--quemadas", action="store_true",
                    help="los brutos, los caidos, las ruinas, los campos y los arboles de arte/fuentes/quemadas que aun no "
                         "tienen pintada (desde su imagen)")
    ap.add_argument("--puentes", action="store_true",
                    help="los puentes y sus modulos de arte/fuentes/puentes que aun no tienen pintada (desde su imagen)")
    ap.add_argument("--naufragios", action="store_true",
                    help="los restos de naves, las anforas y los esqueletos de arte/fuentes/naufragios que aun no tienen "
                         "pintada (desde su imagen)")
    ap.add_argument("--campamento", action="store_true",
                    help="la fogata, las yurtas, la tienda de cueros, la kibitka y el armero de arte/fuentes/campamento "
                         "que aun no tienen pintada (desde su imagen)")
    ap.add_argument("--titulo", action="store_true",
                    help="el logo de la pantalla de inicio de arte/fuentes/titulo, si aun no tiene pintada (desde su imagen)")
    ap.add_argument("--protagonista", action="store_true",
                    help="las seis mallas nuevas del protagonista (arte/fuentes/protagonista_3) que aun no tienen pintada, "
                         "desde su imagen de frente")
    ap.add_argument("--repintar", action="store_true",
                    help="con --animales, --naves, --puentes, --murallas, --ciudades, --quemadas o --naufragios, tambien los ya "
                         "pintados")
    ap.add_argument("--solo", nargs="+", default=[],
                    help="con --animales, --naves, --puentes, --murallas, --ciudades, --quemadas o --naufragios, solo estas mallas "
                         "(sin .glb), aunque ya esten")
    ap.add_argument("--malla")
    ap.add_argument("--imagen")
    ap.add_argument("--mascara")
    ap.add_argument("--salida")
    a = ap.parse_args()
    if a.malla:
        pintar([(a.malla, a.imagen, a.mascara, a.salida)])
        return 0
    if a.animales:
        pintar(trabajos_animales(a.repintar, a.solo))
        return 0
    if a.quemadas:
        pintar(trabajos_quemadas(a.repintar, a.solo))
        return 0
    if a.protagonista:
        pintar(trabajos_protagonista(a.repintar, a.solo))
        return 0
    if a.naves or a.puentes or a.murallas or a.ciudades or a.naufragios or a.campamento or a.titulo:
        fuente = (NAVES if a.naves else PUENTES if a.puentes else MURALLAS if a.murallas else CIUDADES if a.ciudades
                  else NAUFRAGIOS if a.naufragios else CAMPAMENTO if a.campamento else TITULO)
        pintar(trabajos_fuente(fuente, a.repintar, a.solo))
        return 0
    pintar([(os.path.join(FUENTES, "modelos", "p%02d.glb" % n), os.path.join(FUENTES, "imagenes", "p%02d.jpg" % n),
             os.path.join(FUENTES, "imagenes", "p%02d_mascara.png" % n), os.path.join(PINTADAS, "p%02d.glb" % n))
            for n in (a.numeros or personas())])
    return 0


if __name__ == "__main__":
    sys.exit(main())
