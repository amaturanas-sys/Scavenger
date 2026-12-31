#!/usr/bin/env python3
"""Las 67 personas de IMPORTED/CHARACTERS (rama cline/modelos-animales) como la gente del juego
(docs/PLAN_BIBLIOTECAS_Y_MONTURA.md, fase 3).

Las mallas (MODELS, de Hunyuan3D: 5000 triangulos, sin color) salieron de las imagenes de IMAGES (de frente, en pose T,
sobre un croma verde o menta), pero los nombres no dicen cual es cual. El primer paso es emparejarlas:

  python3 tools/modelos/personajes.py candidatas <carpeta CHARACTERS>

1. La mascara de cada imagen (mascara): el fondo es lo parecido al color del borde (verde puro o menta: se estima en
   cada imagen) o igual de verde (las sombras del croma), conectado con el borde. La ropa verde dentro de la silueta
   queda.
2. La silueta de cada malla, de frente (+Z).
3. Las dos, al mismo alto y centradas en la mediana de sus columnas (el eje del cuerpo, aunque lleve algo a un lado).
   El parecido es la interseccion sobre la union, o la de la imagen espejada si da mas.
4. Uno a uno dentro de cada carpeta de fecha (27_11, 28_11 y 282_11): cada imagen, de a lo sumo una malla, con la
   asignacion de menor costo (uno_a_uno).
5. La ficha (docs/plan_personajes/ficha_candidatas_N.png): cada malla de frente, con luz, y tres imagenes. La A es la de
   la asignacion; la B y la C, las que siguen por la silueta. Las letras de cada numero quedan en candidatas.json, para
   leer la respuesta del usuario.
Las siluetas en pose T se parecen mucho, asi que decide el usuario, mirando el relieve: gorros, cinturones y mantos.
El usuario eligio el 29/11 todas las A. Despues:

  python3 tools/modelos/personajes.py traer <carpeta CHARACTERS>

lleva cada malla y su imagen a arte/fuentes/personajes, con el numero de la ficha: modelos/pNN.glb (la malla tal cual)
e imagenes/pNN.jpg (la persona recortada, a media resolucion, con el fondo del color de su borde: el verde del croma no
se cuela) con su mascara (pNN_mascara.png). personas.json dice de donde salio cada una. El 1/12 el usuario paso las
espaldas de todas las imagenes (dos hojas hechas con ChatGPT; ver espaldas, abajo):

  python3 tools/modelos/personajes.py espaldas <carpeta CHARACTERS> <hoja 1> <hoja 2>

recorta la de cada persona en imagenes/pNN_espalda.png, con su mascara. El 5/12, cada malla se pinto desde su imagen
de frente con Hunyuan3D-2 Paint, en la CPU de este entorno (el turntable: seis vistas sobre su geometria):

  .venv-pintar/bin/python tools/modelos/hunyuan_pintar.py 5 10 16 ...

deja pintadas/pNN.glb, de donde sale lo que no se ve de frente (si no esta, sale de la espalda). Y al final:

  python3 tools/modelos/personajes.py armar 5 10 16 ...

arma cada persona con el esqueleto del maniqui a su medida, sus pesos y su textura pintada por partes:
assets/models/personaje/gente/pNN.glb, su fila en el inventario y sus capas de color en src/sim/gente_capas.inc (el
metodo, en docs/PLAN_BIBLIOTECAS_Y_MONTURA.md, «Lo hecho en la fase 3»).

Una persona que no es de la ficha (el remero de las naves, #68, del PR #207) entra con su malla y su imagen:

  python3 tools/modelos/personajes.py agregar 68 <malla.glb> <imagen> --origen "<de donde viene>"

y sigue igual: se pinta (hunyuan_pintar.py 68) y se arma (armar 68). GENTE_MALLAS (src/sim/gente.h) crece con ella.
"""
import argparse
import contextlib
import glob
import json
import os
import shutil
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage, optimize

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
FICHAS = os.path.join(ROOT, "docs", "plan_personajes")
FUENTES = os.path.join(ROOT, "arte", "fuentes", "personajes")
ESCALA = 4  # las imagenes, de 2720x1536 a 680x384 para las mascaras
ALTO, ANCHO = 256, 384  # el lienzo donde se comparan las siluetas
FONDO = (64, 64, 64)  # el gris de la ficha
CW, CH = 210, 210  # cada celda de la ficha
FUENTE = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"


def numeracion():
    """[(numero, carpeta, archivo)] de la ficha (docs/PLAN_BIBLIOTECAS_Y_MONTURA.md, «La numeracion de la ficha»).
    27_11/hy3d-model.glb es el cofre (fase 4): no es una persona."""
    out = [(n, "27_11", "hy3d-model(%d).glb" % n) for n in range(1, 40)]
    out += [(40, "27_11", "white_mesh.glb"), (41, "28_11", "hy3d-model.glb")]
    out += [(n, "28_11", "hy3d-model(%d).glb" % (n - 41)) for n in range(42, 64)]
    out += [(64, "282_11", "hy3d-model.glb")]
    out += [(n, "282_11", "hy3d-model(%d).glb" % (n - 64)) for n in range(65, 68)]
    return out


def mascara(im):
    """La persona de una imagen (PIL, ya achicada): lo que no es fondo."""
    a = np.asarray(im.convert("RGB")).astype(np.float32)
    borde = np.concatenate([a[:3].reshape(-1, 3), a[-3:].reshape(-1, 3), a[:, :3].reshape(-1, 3), a[:, -3:].reshape(-1, 3)])
    fondo = np.median(borde, axis=0)
    d = np.linalg.norm(a - fondo, axis=2)
    verde = a[..., 1] - np.maximum(a[..., 0], a[..., 2])
    vf = fondo[1] - max(fondo[0], fondo[2])
    parecido = (d < 60.0) | ((verde > 0.5 * vf) & (verde > 30.0))
    lab, _ = ndimage.label(parecido)
    tocan = np.setdiff1d(np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]])), [0])
    m = ndimage.binary_opening(~np.isin(lab, tocan), iterations=1)
    m = ndimage.binary_fill_holes(m)
    # El croma encerrado por la silueta (entre las trenzas y el cuello, bajo un manto): casi el color del fondo, aunque
    # no toque el borde. La ropa verde queda: no es el verde del croma.
    m &= ~(d < 45.0)
    m = ndimage.binary_opening(m, iterations=1)
    lab, n = ndimage.label(m)
    if n > 1:  # lo suelto y chico (manchas del croma) no es la persona
        tam = ndimage.sum(m, lab, range(1, n + 1))
        m = np.isin(lab, [i + 1 for i, t in enumerate(tam) if t >= 0.02 * tam.max()])
    return m


def chica(ruta):
    im = Image.open(ruta).convert("RGB")
    return im.resize((im.width // ESCALA, im.height // ESCALA), Image.BILINEAR)


def malla(ruta):
    import trimesh
    me = trimesh.load(ruta, force="mesh")
    return np.asarray(me.vertices, np.float64), np.asarray(me.faces)


def silueta(v, f, alto=2 * ALTO):
    """La silueta de frente (+Z): x a la derecha, y arriba."""
    x, y = v[:, 0], v[:, 1]
    s = (alto - 1) / (y.max() - y.min())
    px, py = (x - x.min()) * s, (y.max() - y) * s
    img = Image.new("L", (int(np.ceil(px.max())) + 1, alto), 0)
    dr = ImageDraw.Draw(img)
    for t in f:
        dr.polygon([(px[t[0]], py[t[0]]), (px[t[1]], py[t[1]]), (px[t[2]], py[t[2]])], fill=255)
    return np.asarray(img) > 0


def normalizar(m):
    """Al alto del lienzo, centrada en la mediana de sus columnas."""
    ys, xs = np.nonzero(m)
    y0, y1 = ys.min(), ys.max() + 1
    s = ALTO / (y1 - y0)
    cx = (np.median(xs) - xs.min()) * s
    sub = m[y0:y1, xs.min():xs.max() + 1]
    nw = max(1, int(round(sub.shape[1] * s)))
    a = np.asarray(Image.fromarray((sub * 255).astype(np.uint8)).resize((nw, ALTO), Image.BILINEAR)).astype(np.float32) / 255
    out = np.zeros((ALTO, ANCHO), np.float32)
    x0 = int(round(ANCHO / 2 - cx))
    lo, hi = max(0, x0), min(ANCHO, x0 + nw)
    if hi > lo:
        out[:, lo:hi] = a[:, lo - x0:hi - x0]
    return out


def iou(a, b):
    return float(np.minimum(a, b).sum() / max(1e-6, np.maximum(a, b).sum()))


def uno_a_uno(puntos, nums, rels):
    """{numero: imagen}: cada imagen, de a lo sumo una malla, con la suma de parecidos mas alta."""
    costo = np.array([[1.0 - puntos[(n, r)] for r in rels] for n in nums])
    fi, co = optimize.linear_sum_assignment(costo)
    return {nums[i]: rels[j] for i, j in zip(fi, co)}


def render(v, f, alto=420):
    """De frente (+Z) con una luz de arriba a la izquierda, para ver el relieve. Las caras que miran atras se dan
    vuelta (los mantos traen triangulos invertidos)."""
    x, y, z = v[:, 0], v[:, 1], v[:, 2]
    s = (alto - 1) / (y.max() - y.min())
    px, py = (x - x.min()) * s, (y.max() - y) * s
    w = int(np.ceil(px.max())) + 2
    zb = np.full((alto + 1, w), -np.inf)
    col = np.zeros((alto + 1, w))
    tri = v[f]
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    n *= np.where(n[:, 2] < 0, -1.0, 1.0)[:, None]
    luz = np.array([-0.4, 0.5, 0.77])
    tono = 0.22 + 0.78 * np.clip(n @ (luz / np.linalg.norm(luz)), 0.0, 1.0)
    for i, t in enumerate(f):
        xs, ys, zs = px[t], py[t], z[t]
        x0, x1 = int(max(0, np.floor(xs.min()))), int(min(w - 1, np.ceil(xs.max())))
        y0, y1 = int(max(0, np.floor(ys.min()))), int(min(alto, np.ceil(ys.max())))
        d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
        if x1 < x0 or y1 < y0 or abs(d) < 1e-12:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        a = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / d
        b = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / d
        c = 1.0 - a - b
        zz = a * zs[0] + b * zs[1] + c * zs[2]
        sz, sc = zb[y0:y1 + 1, x0:x1 + 1], col[y0:y1 + 1, x0:x1 + 1]
        nuevo = (a >= -1e-6) & (b >= -1e-6) & (c >= -1e-6) & (zz > sz)
        sz[nuevo], sc[nuevo] = zz[nuevo], tono[i]
    hay = np.isfinite(zb)
    out = np.zeros(zb.shape + (3,), np.uint8)
    out[:] = FONDO
    g = (col * 235).astype(np.uint8)
    for k in range(3):
        out[..., k][hay] = g[hay]
    return Image.fromarray(out)


def recorte(ruta):
    """La persona de la imagen, recortada y sobre el gris de la ficha (sin el croma)."""
    m = mascara(chica(ruta))
    ys, xs = np.nonzero(m)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    sub = Image.open(ruta).convert("RGB").crop((x0 * ESCALA, y0 * ESCALA, x1 * ESCALA, y1 * ESCALA))
    alfa = Image.fromarray((m[y0:y1, x0:x1] * 255).astype(np.uint8)).resize(sub.size, Image.BILINEAR)
    return Image.composite(sub, Image.new("RGB", sub.size, FONDO), alfa)


def celda(im):
    s = min(CW / im.width, CH / im.height)
    im = im.resize((max(1, int(im.width * s)), max(1, int(im.height * s))), Image.LANCZOS)
    out = Image.new("RGB", (CW, CH), FONDO)
    out.paste(im, ((CW - im.width) // 2, (CH - im.height) // 2))
    return out


def candidatas(base, salida=FICHAS, log=print):
    """Empareja las mallas de base/MODELS con las imagenes de base/IMAGES y escribe la ficha y candidatas.json."""
    imagenes = os.path.join(base, "IMAGES")
    rels = sorted(os.path.relpath(f, imagenes) for f in glob.glob(os.path.join(imagenes, "*", "*.PNG")))
    ni, nf = {}, {}
    for r in rels:
        m = mascara(chica(os.path.join(imagenes, r)))
        ni[r], nf[r] = normalizar(m), normalizar(m[:, ::-1])
    puntos, mallas = {}, {}
    for num, carpeta, archivo in numeracion():
        v, f = malla(os.path.join(base, "MODELS", carpeta, archivo))
        mallas[num] = (carpeta, v, f)
        nm = normalizar(silueta(v, f))
        for r in rels:
            puntos[(num, r)] = max(iou(nm, ni[r]), iou(nm, nf[r]))
    elegida = {}
    for carpeta in sorted({c for _, c, _ in numeracion()}):
        nums = [n for n, c, _ in numeracion() if c == carpeta]
        elegida.update(uno_a_uno(puntos, nums, [r for r in rels if r.startswith(carpeta + "/")]))
    letras, bloques, recortes = {}, [], {}
    f_num, f_let, f_chico = (ImageFont.truetype(FUENTE, t) for t in (24, 22, 13))
    for num, (carpeta, v, f) in mallas.items():
        orden = sorted((r for r in rels if r.startswith(carpeta + "/")), key=lambda r: -puntos[(num, r)])
        cand = [elegida[num]] + [r for r in orden if r != elegida[num]][:2]
        letras[num] = {k: {"imagen": r, "parecido": round(puntos[(num, r)], 3)} for k, r in zip("ABC", cand)}
        b = Image.new("RGB", (8 + 4 * (CW + 8), CH + 34), (32, 32, 32))
        dr = ImageDraw.Draw(b)
        b.paste(celda(render(v, f)), (8, 28))
        dr.text((10, 0), "#%02d" % num, font=f_num, fill=(255, 220, 90))
        for k, r in enumerate(cand):
            if r not in recortes:
                recortes[r] = recorte(os.path.join(imagenes, r))
            x = 8 + (k + 1) * (CW + 8)
            b.paste(celda(recortes[r]), (x, 28))
            if k == 0:
                dr.rectangle([x - 3, 25, x + CW + 2, 28 + CH + 2], outline=(255, 200, 60), width=3)
            dr.text((x + 2, 1), "ABC"[k], font=f_let, fill=(255, 200, 60) if k == 0 else (235, 235, 235))
            dr.text((x + 26, 8), os.path.basename(r).replace("~1.PNG", "").replace(".PNG", ""), font=f_chico,
                    fill=(170, 170, 170))
        bloques.append(b)
        log("#%02d: A %s, B %s, C %s" % (num, *cand))
    os.makedirs(salida, exist_ok=True)
    json.dump({"%02d" % n: l for n, l in letras.items()}, open(os.path.join(salida, "candidatas.json"), "w"), indent=1)
    por_hoja = 18
    for h in range(0, len(bloques), por_hoja):
        grupo = bloques[h:h + por_hoja]
        filas = (len(grupo) + 1) // 2
        bw, bh = grupo[0].size
        out = Image.new("RGB", (2 * bw + 48, 70 + filas * (bh + 12) + 10), (24, 24, 24))
        dr = ImageDraw.Draw(out)
        dr.text((16, 10), "Ficha de candidatas: cada malla (de frente, sin color) y tres imágenes. A (en dorado) es la que "
                "propongo.", font=f_chico, fill=(235, 235, 235))
        dr.text((16, 32), "Responde con la letra de cada número, o «ninguna» si no está. Ej.: «todas A salvo 13 B y 49 "
                "ninguna».", font=f_chico, fill=(235, 235, 235))
        for i, b in enumerate(grupo):  # por columnas: de arriba abajo, y despues la de al lado
            out.paste(b, (16 + (i // filas) * (bw + 16), 70 + (i % filas) * (bh + 12)))
        ruta = os.path.join(salida, "ficha_candidatas_%d.png" % (h // por_hoja + 1))
        out.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG).save(ruta, optimize=True)
        log(ruta)
    return letras


def recorte_persona(im, pad=8):
    """(colores, mascara, caja) de la persona de una imagen: el recorte con un margen, y el fondo (y el borde de un pixel,
    que mezcla el croma) del color de la persona mas cercana."""
    m = mascara(im)
    ys, xs = np.nonzero(m)
    y0, y1 = max(0, ys.min() - pad), min(m.shape[0], ys.max() + 1 + pad)
    x0, x1 = max(0, xs.min() - pad), min(m.shape[1], xs.max() + 1 + pad)
    a = np.asarray(im.convert("RGB"))[y0:y1, x0:x1].copy()
    mm = m[y0:y1, x0:x1]
    # El reflejo del croma en el borde (4 pixeles): el verde, a lo sumo como el mayor de los otros dos. Adentro no se
    # toca: la ropa verde es verde.
    borde = mm & ~ndimage.binary_erosion(mm, iterations=4)
    g, tope = a[..., 1].astype(np.int32), np.maximum(a[..., 0], a[..., 2]).astype(np.int32)
    a[..., 1] = np.where(borde & (g > tope), tope, g).astype(np.uint8)
    adentro = ndimage.binary_erosion(mm, iterations=1)
    _, (iy, ix) = ndimage.distance_transform_edt(~adentro, return_indices=True)
    return a[iy, ix], mm, (int(x0), int(y0), int(x1), int(y1))


def traer(base, eleccion=None, destino=FUENTES, log=print):
    """Las mallas y sus imagenes elegidas (eleccion: {numero: letra}; las demas, la A) a destino, con los numeros de la
    ficha."""
    letras = json.load(open(os.path.join(FICHAS, "candidatas.json")))
    eleccion = eleccion or {}
    for sub in ("modelos", "imagenes"):
        os.makedirs(os.path.join(destino, sub), exist_ok=True)
    personas = {}
    for num, carpeta, archivo in numeracion():
        clave = "%02d" % num
        letra = eleccion.get(num, "A")
        rel = letras[clave][letra]["imagen"]
        shutil.copyfile(os.path.join(base, "MODELS", carpeta, archivo), os.path.join(destino, "modelos", "p%s.glb" % clave))
        im = Image.open(os.path.join(base, "IMAGES", rel)).convert("RGB")
        im = im.resize((im.width // 2, im.height // 2), Image.LANCZOS)
        colores, m, caja = recorte_persona(im)
        Image.fromarray(colores).save(os.path.join(destino, "imagenes", "p%s.jpg" % clave), quality=95, subsampling=0)
        Image.fromarray((m * 255).astype(np.uint8)).convert("1").save(os.path.join(destino, "imagenes", "p%s_mascara.png" % clave),
                                                                      optimize=True)
        personas[clave] = {"malla": carpeta + "/" + archivo, "imagen": rel, "letra": letra,
                           "recorte": [2 * c for c in caja], "escala_imagen": 0.5}
        log("#%s: %s y %s" % (clave, personas[clave]["malla"], rel))
    json.dump(personas, open(os.path.join(destino, "personas.json"), "w"), indent=1)
    return personas


def agregar(num, ruta_malla, ruta_imagen, origen, destino=FUENTES, log=print):
    """Una persona que no es de la ficha (el remero, #68, del PR #207): su malla de Hunyuan3D y la imagen de la que salio
    (de frente, en pose T, sobre un croma), a destino con el numero num, como traer: la malla tal cual y la persona
    recortada, a media resolucion, con su mascara. personas.json la anota con su origen (las demas quedan)."""
    clave = "%02d" % num
    for sub in ("modelos", "imagenes"):
        os.makedirs(os.path.join(destino, sub), exist_ok=True)
    shutil.copyfile(ruta_malla, os.path.join(destino, "modelos", "p%s.glb" % clave))
    im = Image.open(ruta_imagen).convert("RGB")
    im = im.resize((im.width // 2, im.height // 2), Image.LANCZOS)
    colores, m, caja = recorte_persona(im)
    Image.fromarray(colores).save(os.path.join(destino, "imagenes", "p%s.jpg" % clave), quality=95, subsampling=0)
    Image.fromarray((m * 255).astype(np.uint8)).convert("1").save(os.path.join(destino, "imagenes", "p%s_mascara.png" % clave),
                                                                  optimize=True)
    ruta_json = os.path.join(destino, "personas.json")
    personas = json.load(open(ruta_json)) if os.path.exists(ruta_json) else {}
    personas[clave] = {"malla": os.path.basename(ruta_malla), "imagen": os.path.basename(ruta_imagen), "origen": origen,
                       "recorte": [2 * c for c in caja], "escala_imagen": 0.5}
    json.dump(personas, open(ruta_json, "w"), indent=1)
    log("#%s: %s y %s (%s)" % (clave, personas[clave]["malla"], personas[clave]["imagen"], origen))
    return personas[clave]


# ------------------------------------------------------------------ las espaldas
# El usuario paso el 1/12 las espaldas de todas las imagenes de IMAGES, hechas con ChatGPT desde las de frente: no son
# exactas (la pose y las medidas cambian un poco, y los rotulos estan mal copiados), pero dicen como es cada persona de
# atras. Son dos hojas de 8 x 5 celdas, cada una con su rotulo y la persona en pose T sobre naranja, en el orden de las
# imagenes (por carpeta y nombre: 27_11, 282_11, 28_11, como las lista candidatas). La primera hoja trae las 40
# primeras; la segunda, las otras 38 y dos celdas de relleno.
ESPALDAS = os.path.join(FUENTES, "espaldas")
POR_HOJA = 40


def tramos(b):
    """[(principio, fin)] de cada tramo verdadero de un arreglo booleano."""
    d = np.diff(np.concatenate([[0], b.astype(np.int8), [0]]))
    return list(zip(np.nonzero(d == 1)[0].tolist(), np.nonzero(d == -1)[0].tolist()))


def celdas(a):
    """Las celdas de una hoja de espaldas (a: RGB), de izquierda a derecha y de arriba abajo: la caja (x0, y0, x1, y1)
    de la parte naranja de cada una (entre las celdas y en los rotulos no hay naranja), dos pixeles adentro."""
    a = a.astype(np.int32)
    naranja = (a[..., 0] > 150) & (a[..., 0] - a[..., 2] > 90) & (a[..., 0] - a[..., 1] > 60)
    filas = [t for t in tramos(naranja.mean(1) > 0.02) if t[1] - t[0] > 50]
    cols = [t for t in tramos(naranja.mean(0) > 0.02) if t[1] - t[0] > 50]
    return [(x0 + 2, y0 + 2, x1 - 2, y1 - 2) for y0, y1 in filas for x0, x1 in cols]


def mascara_espalda(a):
    """La persona de una celda de espaldas (RGB): lo que no es el naranja del fondo (el color mediano del borde de la
    celda; la sombra a los pies, tambien) conectado con el borde, sin agujeros ni motas sueltas."""
    c = a.astype(np.float32)
    borde = np.concatenate([c[:2].reshape(-1, 3), c[-2:].reshape(-1, 3), c[:, :2].reshape(-1, 3), c[:, -2:].reshape(-1, 3)])
    fondo = np.median(borde, axis=0)
    d = np.linalg.norm(c - fondo, axis=2)
    lab, _ = ndimage.label(d < 70.0)
    tocan = np.setdiff1d(np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]])), [0])
    m = ndimage.binary_fill_holes(ndimage.binary_opening(~np.isin(lab, tocan), iterations=1))
    # El naranja encerrado por la silueta (entre un manto y el cuerpo), casi el color del fondo aunque no toque el borde,
    # y el fondo en sombra junto a un ruedo: el matiz del fondo, muy saturado y claro. El carmin de un caftan (menos de
    # 5 grados) y el ocre o el dorado (mas de 20) quedan.
    h, s, v = tono(c / 255.0)
    naranja = (h > 8.0) & (h < 20.0) & (s > 0.6) & (v > 0.55)
    m = ndimage.binary_opening(m & ~(d < 45.0) & ~naranja, iterations=1)
    lab, n = ndimage.label(m)
    if n > 1:  # lo suelto y chico no es la persona
        tam = ndimage.sum(m, lab, range(1, n + 1))
        m = np.isin(lab, [i + 1 for i, t in enumerate(tam) if t >= 0.02 * tam.max()])
    return m


def espaldas(base, hojas, log=print):
    """Las espaldas de las personas: copia las hojas (hojas: la primera y la segunda) a arte/fuentes/personajes/espaldas,
    y de cada persona recorta su celda (la de su imagen, en el orden de base/IMAGES) a imagenes/pNN_espalda.png con su
    mascara (el fondo y el borde de un pixel, que mezcla el naranja, del color de la persona mas cercana). personas.json
    anota la hoja y la celda de cada una."""
    os.makedirs(ESPALDAS, exist_ok=True)
    imagenes = os.path.join(base, "IMAGES")
    rels = sorted(os.path.relpath(f, imagenes) for f in glob.glob(os.path.join(imagenes, "*", "*.PNG")))
    a, cajas = [], []
    for k, ruta in enumerate(hojas):
        destino = os.path.join(ESPALDAS, "hoja_%d.png" % (k + 1))
        if os.path.abspath(ruta) != os.path.abspath(destino):
            shutil.copyfile(ruta, destino)
        a.append(np.asarray(Image.open(destino).convert("RGB")))
        cajas.append(celdas(a[-1]))
        if len(cajas[-1]) != POR_HOJA:
            raise SystemExit("%s: %d celdas, no %d" % (ruta, len(cajas[-1]), POR_HOJA))
    if len(rels) > POR_HOJA * len(hojas):
        raise SystemExit("%d imagenes en %s y solo %d celdas" % (len(rels), imagenes, POR_HOJA * len(hojas)))
    ruta_json = os.path.join(FUENTES, "personas.json")
    personas = json.load(open(ruta_json))
    for clave in sorted(personas):
        hoja, celda = divmod(rels.index(personas[clave]["imagen"]), POR_HOJA)
        x0, y0, x1, y1 = cajas[hoja][celda]
        sub = a[hoja][y0:y1, x0:x1]
        m = mascara_espalda(sub)
        ys, xs = np.nonzero(m)
        y0, y1, x0, x1 = max(0, ys.min() - 2), min(m.shape[0], ys.max() + 3), max(0, xs.min() - 2), min(m.shape[1], xs.max() + 3)
        sub, m = sub[y0:y1, x0:x1], m[y0:y1, x0:x1]
        _, (iy, ix) = ndimage.distance_transform_edt(~ndimage.binary_erosion(m, iterations=1), return_indices=True)
        Image.fromarray(sub[iy, ix]).save(os.path.join(FUENTES, "imagenes", "p%s_espalda.png" % clave), optimize=True)
        Image.fromarray((m * 255).astype(np.uint8)).convert("1").save(
            os.path.join(FUENTES, "imagenes", "p%s_espalda_mascara.png" % clave), optimize=True)
        personas[clave]["espalda"] = {"hoja": hoja + 1, "celda": celda}
        log("#%s: %s, hoja %d, celda %d (%dx%d)" % (clave, personas[clave]["imagen"], hoja + 1, celda, m.shape[1], m.shape[0]))
    json.dump(personas, open(ruta_json, "w"), indent=1)
    return personas


# ------------------------------------------------------------------ armar una persona
ESQUELETO = os.path.join(ROOT, "arte", "fuentes", "humanoide", "exported-model.glb")
CUERPOS = os.path.join(ROOT, "assets", "models", "personaje", "base")
MUJERES = {2, 3, 15, 16, 17, 37, 38, 39}  # las de la ficha y las que mostraron sus imagenes (como src/sim/gente.c)
TEX = 256  # la textura, TEX x TEX: el frente en la mitad izquierda y la espalda (el frente espejado) en la derecha
# El hombro de cada malla: el borde de arriba de sus brazos abiertos, que esta sobre el hueso del hombro el grosor del
# brazo con su ropa (HOMBRO_GROSOR, en altos del esqueleto hasta head_leaf). En las personas sin tocado (#10, #16 y #37)
# ese borde queda al 83,5 % de la estatura (HOMBRO_ESTATURA): es el que se pone a la altura que le toca.
HOMBRO_GROSOR = 0.035
HOMBRO_TOPE = 0.86  # el borde de arriba de los brazos, a lo sumo a esta fraccion de la altura de la malla
HOMBRO_ESTATURA = 0.835


def clase_de(num):
    """El cuerpo de la clase de la persona: sus proporciones y, en el juego, sus clips."""
    return "cuerpo_mujer" if num in MUJERES else "cuerpo_comun"


def estatura(clase):
    """La estatura del cuerpo de la clase, la de assets/inventario.tsv (1,70 m el comun, 1,60 m la mujer): la de las
    personas de esa clase, sin lo que lleven sobre la cabeza."""
    sys.path.insert(0, os.path.join(HERE, "..", "assets"))
    import inventario
    with trabado():  # otra tanda puede estar reescribiendo el inventario
        items, _ = inventario.load()
    return float(next(it for it in items if it["id"] == "personaje.base." + clase)["medidas_m"].split("x")[1])


def pesos_por_partes(esq, PT, v, f, alto, pose_a=False):
    """Cada vertice (en la pose T), a los dos huesos mas cercanos de su parte del cuerpo (brazo, pierna, torso, cabeza;
    como humanoide.armar), suavizado sobre la malla: el paso de un hueso a otro se reparte en varios triangulos. pose_a:
    la malla tiene los brazos caidos (el protagonista, tools/modelos/protagonista.py): el brazo no es lo que esta a la
    altura de los hombros, sino lo que queda mas cerca de sus huesos que de los del tronco y las piernas (si no, la punta
    de los dedos, bajo la entrepierna, iba con el muslo)."""
    import humanoide as H
    import rigs
    i = esq.idx

    def dist(p, a, b):
        ab = b - a
        t = np.clip(((p - a) @ ab) / max(ab @ ab, 1e-12), 0.0, 1.0)
        return np.linalg.norm(p - (a + t[:, None] * ab), axis=1)

    suelo = PT[i["root"]][1]
    entrepierna = PT[i["thigh_l"]][1] - 0.05 * alto
    cuello = PT[i["neck_01"]][1] + 0.01 * alto
    alto_brazo = v[:, 1] > suelo + 0.6 * alto  # en pose T los brazos van a la altura de los hombros
    brazo_l = alto_brazo & (v[:, 0] > PT[i["upperarm_l"]][0] + 0.02 * alto)
    brazo_r = alto_brazo & (v[:, 0] < PT[i["upperarm_r"]][0] - 0.02 * alto)
    if pose_a:
        def cadena(huesos):
            return np.min(np.stack([dist(v, PT[i[b]], PT[i[H.TIP[b]]]) for b in huesos], axis=1), axis=1)
        resto = cadena(["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "thigh_l", "thigh_r", "calf_l", "calf_r"])
        brazo_l = cadena(["upperarm_l", "lowerarm_l", "hand_l"]) < resto
        brazo_r = ~brazo_l & (cadena(["upperarm_r", "lowerarm_r", "hand_r"]) < resto)
    parte = np.where(brazo_l, 2, np.where(brazo_r, 3,
             np.where(v[:, 1] < entrepierna, np.where(v[:, 0] > PT[i["pelvis"]][0], 4, 5), np.where(v[:, 1] > cuello, 1, 0))))
    juntas = np.zeros((len(v), 4), np.int64)
    pesos = np.zeros((len(v), 4))
    for pi, pn in enumerate(H.PARTS):
        sel = np.where(parte == pi)[0]
        if not len(sel):
            continue
        huesos = H.PARTS[pn]
        d = np.stack([dist(v[sel], PT[i[b]], PT[i[H.TIP[b]]]) for b in huesos], axis=1)
        orden = np.argsort(d, axis=1)[:, :2]
        w = 1.0 / (np.take_along_axis(d, orden, axis=1) + 0.02 * alto) ** 4
        w /= w.sum(axis=1, keepdims=True)
        for kk in range(2):
            juntas[sel, kk] = [i[huesos[o]] for o in orden[:, kk]]
            pesos[sel, kk] = w[:, kk]
    juntas, pesos = rigs.suavizar_pesos(juntas, pesos, f, len(esq.nodes), veces=4, k=0.5)
    # Lo que el suavizado trae de lejos por la malla (por una membrana, de la cadera, la nuca o el otro brazo a la punta
    # de los dedos, que con los brazos abajo salia como una espina) no cuenta: cada vertice, solo con los huesos que
    # tiene cerca (a 0,25 de la altura, o al doble de su hueso mas cercano).
    nombres = esq.names
    a = PT[juntas]
    b = PT[[[i[H.TIP[nombres[j]]] if nombres[j] in H.TIP else j for j in fila] for fila in juntas]]
    ab = b - a
    t = np.clip(np.einsum("nkj,nkj->nk", v[:, None] - a, ab) / np.maximum(np.einsum("nkj,nkj->nk", ab, ab), 1e-12), 0, 1)
    d = np.linalg.norm(v[:, None] - (a + t[..., None] * ab), axis=2)
    cerca = d <= np.maximum(0.25 * alto, 2.0 * np.where(pesos > 0.0, d, np.inf).min(1, keepdims=True))
    pesos = np.where(cerca, pesos, 0.0)
    return juntas, pesos / np.maximum(pesos.sum(1, keepdims=True), 1e-12)


def membranas(m, f, PT, i, alto):
    """Las membranas de Hunyuan3D (la malla en la pose T, m): triangulos largos y finos, de mas de 0,08 de la altura y
    seis veces el lado de las caras de sus vertices (o agujas, de alto menos de una decima de su largo, aunque alrededor
    las caras sean grandes: la de la mano al muslo del #32), que unen el brazo, mas alla del hombro, con otra parte del
    cuerpo (la cadera, el ruedo del manto) o con el otro brazo (las de #60, de un metro). En la imagen no hay nada (ni
    cuerda ni baston). Al suavizar los pesos sobre la malla le pasaban la pelvis a la punta de los dedos, que con los
    brazos abajo salia disparada como una espina; y con el brazo arriba quedaban como un hilo de la mano a la pierna.
    Devuelve, de cada una, (cara, su vertice del brazo)."""
    t = m[f]
    L = np.stack([np.linalg.norm(t[:, 1] - t[:, 0], axis=1), np.linalg.norm(t[:, 2] - t[:, 1], axis=1),
                  np.linalg.norm(t[:, 0] - t[:, 2], axis=1)], 1).max(1)
    aguja = np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) < 0.1 * L * L  # su alto, < L / 10
    vert, cara = f.ravel(), np.repeat(np.arange(len(f)), 3)
    orden = np.lexsort((L[cara], vert))
    vs, ls = vert[orden], L[cara][orden]
    cortes = np.flatnonzero(np.diff(vs)) + 1
    med = np.zeros(len(m))
    for g, l in zip(np.split(vs, cortes), np.split(ls, cortes)):
        med[g[0]] = l[len(l) // 2]  # la mediana del lado mas largo de las caras de cada vertice
    pel = PT[i["pelvis"]]
    afuera = np.abs(m[:, 0] - pel[0]) - np.abs(PT[i["upperarm_l"]][0] - pel[0]) - 0.08 * alto
    brazo = afuera > 0.0
    cruza = (brazo & (m[:, 0] > pel[0]))[f].any(1) & (brazo & (m[:, 0] < pel[0]))[f].any(1)  # de un brazo al otro
    web = (L > 0.08 * alto) & ((((L > 6.0 * med[f].min(1)) | aguja) & brazo[f].any(1) & (~brazo[f]).any(1)) | cruza)
    return [(c, int(f[c][np.argmax(afuera[f[c]])])) for c in np.flatnonzero(web)]


def colgados(esq, PT, m, juntas, pesos, alto):
    """Lo que en la pose T cuelga de los brazos fuera del cuerpo (las mangas anchas, un manto echado sobre ellos): sus
    vertices, del hueso del brazo de donde cuelgan, cada vez menos cuanto mas abajo (nada a 0,4 de la altura: no se
    balancea como una tabla). Lo demas, por ahora del pecho: armar_persona lo pasa a los huesos del cuerpo que le quedan
    cerca al descolgarlo. Cambia juntas y pesos y devuelve [(vertices, hueso, agarre en la T, caida)]."""
    i = esq.idx
    pel = PT[i["pelvis"]]
    out = []
    for lado in ("l", "r"):
        h, c, mano = PT[i["upperarm_" + lado]], PT[i["lowerarm_" + lado]], PT[i["hand_" + lado]]
        largo = mano[0] - h[0]
        t = (m[:, 0] - h[0]) / largo
        eje_y = h[1] + np.clip(t, 0.0, 1.0) * (mano[1] - h[1])
        caida = eje_y - 0.06 * alto - m[:, 1]  # bajo el brazo y su grosor
        afuera = np.abs(m[:, 0] - pel[0]) > np.abs(h[0] - pel[0]) + 0.08 * alto  # mas alla del hombro: no es el cuerpo
        sel = np.where((t > 0.0) & (t <= 1.0) & afuera & (caida > 0.0))[0]
        if not len(sel):
            continue
        hueso = np.where(t[sel] < (c[0] - h[0]) / largo, i["upperarm_" + lado], i["lowerarm_" + lado])
        w = np.clip(1.0 - caida[sel] / (0.4 * alto), 0.0, 1.0)
        juntas[sel] = 0
        pesos[sel] = 0.0
        juntas[sel, 0], pesos[sel, 0] = hueso, w
        juntas[sel, 1], pesos[sel, 1] = i["spine_03"], 1.0 - w
        out.append((sel, hueso, np.column_stack([m[sel, 0], m[sel, 1] + caida[sel], m[sel, 2]]), caida[sel]))
    return out


MANO_LARGO = 0.118  # de la muneca a la punta del dedo del medio, en altos del esqueleto (de la raiz a head_leaf, que
#                    queda bajo la coronilla): 0,108 de la estatura, 19 cm en una persona de 1,75 m


def muneca_en_a(esq, T, R, m, lado, sg, pel, alto, guia):
    """La muneca de una malla con los brazos caidos (pose A: el protagonista, tools/modelos/protagonista.py). guia: el
    medio de lo que esta mas lejos del cuerpo de ese lado (la mano y el final del antebrazo). La de la pose T (un largo de
    mano hacia adentro desde la punta, en horizontal) caia entre el brazo y la cadera. El brazo de la malla es lo que queda
    cerca de la recta del hombro hacia guia, y su punta, lo mas lejos del hombro (dos veces: la segunda, por la recta del
    hombro a esa punta). La muneca, un largo de mano (MANO_LARGO) antes de la punta, sobre la recta del hombro a ella."""
    i = esq.idx
    P, _ = esq.mundo(T, R)
    h = P[i["upperarm_" + lado]]
    punta = guia
    for _ in range(2):
        eje = (punta - h) / np.linalg.norm(punta - h)
        rel = m - h
        t = rel @ eje
        lejos = np.linalg.norm(rel - np.outer(t, eje), axis=1)
        brazo = m[(t > 0.1 * alto) & (lejos < 0.06 * alto) & (sg * (m[:, 0] - pel[0]) > 0.0)]
        if not len(brazo):
            return guia
        punta = brazo[np.argmax(np.linalg.norm(brazo - h, axis=1))]
    return punta - (punta - h) / np.linalg.norm(punta - h) * MANO_LARGO * alto


def armar_persona(num, log=print, hombro_malla=None, pose_a=False, plantilla=None, estatura_m=None):
    """La persona #num: la malla de arte/fuentes/personajes en la pose de reposo de su clase (los brazos abajo, de frente a
    +X y en metros), con el esqueleto del maniqui a su medida y sus pesos. Devuelve un dict con todo (escribir_glb lo
    escribe; posar la mueve con los clips de su clase). hombro_malla: el borde de arriba de los hombros, en las unidades
    de la malla, si se sabe de otro modo (las mallas en pose A del protagonista, tools/modelos/protagonista.py: con los
    brazos caidos, la recta de su borde de arriba no lo da). pose_a: los brazos caidos de esas mallas (muneca_en_a y
    pesos_por_partes; nada cuelga de los brazos, como en la T). plantilla: las traslaciones y los giros locales de donde
    se parte, en lugar del primer cuadro de Idle_A del maniqui (el protagonista parte de las proporciones del cuerpo
    comun). estatura_m: la estatura, si no es la de su clase (estatura)."""
    import humanoide as H
    import trimesh
    me = trimesh.load(os.path.join(FUENTES, "modelos", "p%02d.glb" % num), force="mesh")
    if not me.is_winding_consistent:  # las 67 lo son; si una no, el orden se arregla sin cambiar sus triangulos
        trimesh.repair.fix_winding(me)
    v0, f = np.asarray(me.vertices, float), np.asarray(me.faces, np.int64)
    esq = H.Esqueleto(ESQUELETO)
    i = esq.idx
    T, R = esq.pose_inicial("Idle_A") if plantilla is None else (plantilla[0].copy(), plantilla[1].copy())
    P, _ = esq.mundo(T, R)
    # 1. En las medidas del esqueleto: los pies en el suelo y el hombro de la malla en el del esqueleto. Lo de arriba de
    #    la cabeza no cuenta: un gorro alto no achica a la persona.
    lo, hi = v0.min(0), v0.max(0)
    cx = 0.5 * (lo[0] + hi[0])
    ancho = np.abs(v0[:, 0] - cx)
    # El hombro, por el borde de arriba de los brazos abiertos: en las imagenes los brazos caen unos grados y de ellos
    # cuelgan las mangas anchas o el manto (el medio del brazo queda muy abajo en una tunica), pero el borde de arriba
    # sigue al brazo. Su recta (por tramos, sin la mano ni el hombro, que puede llevar una piel) se lee donde va el
    # hombro: a un 21 % del ancho de los brazos abiertos, como en el cuerpo de la clase.
    def linea_brazos(desde):
        tramos = np.linspace(desde, 0.85, 11) * ancho.max()
        xs_b, ys_b = [], []
        for a0, a1 in zip(tramos[:-1], tramos[1:]):
            sel = (ancho >= a0) & (ancho < a1) & (v0[:, 1] > lo[1] + 0.5 * (hi[1] - lo[1]))
            if sel.sum() >= 6:
                xs_b.append(0.5 * (a0 + a1))
                ys_b.append(v0[sel, 1].max())
        return float(np.polyval(np.polyfit(xs_b, ys_b, 1), 0.21 * ancho.max()))

    y_brazos = linea_brazos(0.35)
    # Una piel de oso sobre los hombros sube ese borde (al 88-95 % de la altura, cuando en una persona va del 80 al 85):
    # la persona salia achicada (#67, 1,49 m). Entonces, la recta de los antebrazos, si es creible; si no, el tope.
    if (y_brazos - lo[1]) / (hi[1] - lo[1]) > HOMBRO_TOPE:
        y_ante = linea_brazos(0.55)
        creible = 0.74 <= (y_ante - lo[1]) / (hi[1] - lo[1]) <= HOMBRO_TOPE
        y_brazos = y_ante if creible else lo[1] + HOMBRO_TOPE * (hi[1] - lo[1])
    if hombro_malla is not None:
        y_brazos = float(hombro_malla)
    suelo = P[i["root"]][1]
    alto = P[i["head_leaf"]][1] - suelo
    hombro = 0.5 * (P[i["upperarm_l"]][1] + P[i["upperarm_r"]][1]) - suelo + HOMBRO_GROSOR * alto
    k = hombro / (y_brazos - lo[1])
    alto_t = y_brazos - lo[1]
    torso = v0[(v0[:, 1] > lo[1] + 0.5 * alto_t) & (v0[:, 1] < lo[1] + 0.9 * alto_t) & (ancho < 0.15 * alto_t)]
    pel = P[i["pelvis"]].copy()
    centro = np.array([torso[:, 0].mean(), lo[1], torso[:, 2].mean()])
    m = (v0 - centro) * k + np.array([pel[0], suelo, pel[2]])
    # 2. La pose T: los brazos hasta las munecas de la malla y las piernas hasta sus tobillos (como humanoide.armar).
    for lado, sg in (("l", 1.0), ("r", -1.0)):
        tip = m[:, 0].max() if sg > 0 else m[:, 0].min()
        brazo = m[sg * (m[:, 0] - pel[0]) > 0.75 * abs(tip - pel[0])]
        muneca = np.array([tip - sg * 0.11 * alto, brazo[:, 1].mean(), brazo[:, 2].mean()])
        if pose_a:
            muneca = muneca_en_a(esq, T, R, m, lado, sg, pel, alto, brazo.mean(0))
        P, _ = esq.mundo(T, R)
        h = P[i["upperarm_" + lado]]
        largo = np.linalg.norm(P[i["lowerarm_" + lado]] - h) + np.linalg.norm(P[i["hand_" + lado]] - P[i["lowerarm_" + lado]])
        # Lo que cuelga mas alla de la mano (las patas de una piel, una manga larga) no alarga el brazo mas de un 30 %.
        fb = float(np.clip(np.linalg.norm(muneca - h) / largo, 0.85, 1.3))
        muneca = h + (muneca - h) / np.linalg.norm(muneca - h) * largo * fb
        T[i["lowerarm_" + lado]] *= fb
        T[i["hand_" + lado]] *= fb
        for b, c in (("upperarm_", "lowerarm_"), ("lowerarm_", "hand_"), ("hand_", "middle_01_")):
            H.apuntar(esq, T, R, b + lado, c + lado, muneca + (muneca - h) * (0.3 if b == "hand_" else 0.0))
        pie = m[(m[:, 1] < suelo + 0.06 * alto) & (sg * (m[:, 0] - pel[0]) > 0.0)]
        P, _ = esq.mundo(T, R)
        cadera, tobillo = P[i["thigh_" + lado]], P[i["foot_" + lado]]
        destino = np.array([pie[:, 0].mean() if len(pie) else cadera[0], tobillo[1], cadera[2]])
        for b, c in (("thigh_", "calf_"), ("calf_", "foot_")):
            H.apuntar(esq, T, R, b + lado, c + lado, destino)
        P, _ = esq.mundo(T, R)
        tob, bola = P[i["foot_" + lado]], P[i["ball_" + lado]]
        H.apuntar(esq, T, R, "foot_" + lado, "ball_" + lado, np.array([tob[0], bola[1], tob[2] + 1.0]))
        P, _ = esq.mundo(T, R)
        H.apuntar(esq, T, R, "ball_" + lado, "ball_leaf_" + lado, P[i["ball_" + lado]] + np.array([0.0, 0.0, 1.0]))
        log("  brazo %s: x%.2f; tobillo a %s" % (lado, fb, destino.round(3)))
    PT, QT = esq.mundo(T, R)
    # Las membranas (membranas): siguen en la malla, con la misma cantidad de triangulos, pero con tres vertices propios
    # en el de su brazo. Sin area, no se ven en ninguna pose, y los pesos ya no pasan por ellas de la cadera a la mano.
    web = membranas(m, f, PT, i, alto)
    if web:
        f = f.copy()
        extra = np.repeat([b for _, b in web], 3)
        f[[c for c, _ in web]] = len(v0) + np.arange(3 * len(web)).reshape(-1, 3)
        v0, m = np.vstack([v0, v0[extra]]), np.vstack([m, m[extra]])
        log("  %d membranas, sin area" % len(web))
    juntas, pesos = pesos_por_partes(esq, PT, m, f, alto, pose_a)
    colgado = [] if pose_a else colgados(esq, PT, m, juntas, pesos, alto)
    # 3. El reposo de su clase: la T con los brazos abajo y un poco abiertos, de frente a +X (un cuarto de vuelta en la
    #    raiz) y en metros: el hombro, a la altura del de una persona de la estatura de su clase (estatura), con el
    #    esqueleto entero a esa escala (el juego lleva los clips de la clase a su medida, como posar). Lo que lleve sobre
    #    la cabeza la hace mas alta.
    TI, RI = T.copy(), R.copy()
    for lado, sg in (("l", 1.0), ("r", -1.0)):
        P, _ = esq.mundo(TI, RI)
        h = P[i["upperarm_" + lado]]
        abajo = h + np.array([sg * 0.2, -1.0, 0.0])
        for b, c in (("upperarm_", "lowerarm_"), ("lowerarm_", "hand_"), ("hand_", "middle_01_")):
            H.apuntar(esq, TI, RI, b + lado, c + lado, abajo + (abajo - h) * (0.3 if b == "hand_" else 0.0))
    raiz = i["root"]
    yaw = np.array([0.0, np.sin(np.pi / 4), 0.0, np.cos(np.pi / 4)])
    RI[raiz] = H.qmul(yaw, RI[raiz])
    s = HOMBRO_ESTATURA * (estatura_m or estatura(clase_de(num))) / hombro
    TI = TI * s
    PI, QI = esq.mundo(TI, RI)

    def matriz(p, q):
        M = np.eye(4)
        M[:3, :3], M[:3, 3] = H.qmat(q), p
        return M

    MT = np.stack([matriz(PT[j], QT[j]) for j in range(len(PT))])
    MT[:, :3, 3] *= s  # la pose T, tambien en metros (girada despues, con la malla)
    MI = np.stack([matriz(PI[j], QI[j]) for j in range(len(PI))])
    G = np.eye(4)
    G[:3, :3] = H.qmat(yaw)
    piel = MI @ np.linalg.inv(G @ MT)  # de la T (girada y en metros) al reposo
    vT = (m * s) @ G[:3, :3].T
    vh = np.column_stack([vT, np.ones(len(vT))])
    vi = np.zeros_like(vT)
    for kk in range(4):
        vi += pesos[:, kk:kk + 1] * np.einsum("nij,nj->ni", piel[juntas[:, kk]], vh)[:, :3]
    # Lo colgado de los brazos, descolgado: con los brazos abajo, cuelga derecho de donde toca el brazo, a lo sumo hasta
    # la altura que tenia (al bajarlo con el brazo quedaba como un faldon a los costados de la cadera, o adentro del
    # cuerpo), y nunca por encima de donde toca: lo que colgaba cerca de la muneca, con la mano en la cadera, quedaba
    # flotando a la altura del hombro, unido a la mano por triangulos estirados como hilos (#22, #29, #32, #46, #56).
    # En el reposo los pesos no mueven nada: el juego lo mueve desde aca.
    for sel, hueso, agarre, caida in colgado:
        ah = np.column_stack([(agarre * s) @ G[:3, :3].T, np.ones(len(sel))])
        arriba = np.einsum("nij,nj->ni", piel[hueso], ah)[:, :3]
        vi[sel, 0], vi[sel, 2] = arriba[:, 0], arriba[:, 2]
        vi[sel, 1] = np.maximum(arriba[:, 1] - caida * s, np.minimum(vT[sel, 1], arriba[:, 1]))
    # Y lo que no es del brazo, de los dos huesos del cuerpo (la cadera, la espalda, las piernas) mas cercanos a donde
    # quedo colgado en el reposo, como el ruedo de una tunica. Del pecho, el ruedo de un manto que llega al suelo salia
    # volando, a metro y medio, al girar el torso o levantar el brazo (#65 al lanzar la lanza, #64 en el ataque pesado).
    cuerpo = np.array([i[b] for b in ("pelvis", "spine_01", "spine_02", "spine_03", "thigh_l", "calf_l", "foot_l",
                                      "ball_l", "thigh_r", "calf_r", "foot_r", "ball_r")])
    a = PI[cuerpo]
    ab = PI[[i[H.TIP[esq.names[j]]] for j in cuerpo]] - a
    for sel, _, _, _ in colgado:
        p = vi[sel][:, None] - a
        t = np.clip(np.einsum("nkj,kj->nk", p, ab) / np.maximum((ab * ab).sum(1), 1e-12), 0.0, 1.0)
        d = np.linalg.norm(p - t[..., None] * ab, axis=2)
        orden = np.argsort(d, axis=1)[:, :2]
        w = 1.0 / (np.take_along_axis(d, orden, axis=1) + 0.02 * alto * s) ** 4
        juntas[sel, 1:3], pesos[sel, 1:3] = cuerpo[orden], w * (1.0 - pesos[sel, :1]) / w.sum(axis=1, keepdims=True)
        juntas[sel, 3], pesos[sel, 3] = 0, 0.0
    log("#%02d (%s): %d triangulos, de %.3f a %.3f m, %.2f m de ancho" % (num, clase_de(num), len(f), vi[:, 1].min(),
        vi[:, 1].max(), np.ptp(vi[:, 2])))
    return dict(num=num, v=vi, f=f, juntas=juntas, pesos=pesos, esq=esq, TI=TI, RI=RI, PI=PI, QI=QI, MI=MI, v0=v0,
                lo=lo, hi=hi, clase=clase_de(num), k=k, s=s, centro=centro, pel=pel, suelo=suelo, PT=PT, QT=QT, m=m)


# ------------------------------------------------------------------ la textura por partes
# La textura sale de la imagen, pero se pinta por partes para que la persona se vea bien desde todos lados: cada region
# del cuerpo (por el hueso que mas pesa: la cabeza, el torso, cada brazo y cada pierna) es una pieza; lo que se ve de
# frente en la imagen se toma de ella, lo que se ve de atras, de su espalda (la hoja del usuario, con los tonos de la
# imagen), y lo demas (los costados, arriba) se pinta con lo que se ve de la misma pieza a la misma altura, del lado mas
# cercano. Todo con un filtro de pintura (Kuwahara) y una paleta corta: pixelado y con pinceladas. Cada texel lleva en el alfa su capa de color (CAPAS, como las de src/sim/gente.h): el juego tiñe la
# ropa, el tocado, el pelo y la piel de cada persona.
REGIONES = ("cabeza", "torso", "brazo_l", "brazo_r", "pierna_l", "pierna_r")
CAPAS = ("piel", "pelo", "tocado", "ropa1", "ropa2", "cuero", "metal", "pieles")  # CAPA_* de src/sim/gente.h
# La piel (el juego la tiñe del tono de la persona), solo donde va: la cara de frente y de los lados (sin las orejas ni la
# nuca), del menton a la frente, el cuello y las manos. Un manto, un velo o una tunica del tono de la cara salian piel: el
# manto claro de #27, la tunica dorada de #56, la camisa crema de #68.
CARA_LADOS = 80.0  # grados alrededor de la cabeza, desde el frente, que son cara
CARA_FRENTE = 0.11  # m sobre la punta de la nariz: la frente
CARA_MENTON = 0.08  # m bajo la punta de la nariz: de ahi para abajo, el cuello
# El tono de la piel, de las manos y no de la cara: los que la llevan tapada con un velo (los del desierto, #26 a #33 y
# #35; #40, con una mascara parda) y aquellos cuya mancha de la cara es otra cosa (#56, su gorro dorado; #68, el cuello
# de su camisa crema).
PIEL_DE_MANOS = {26, 27, 28, 29, 30, 31, 32, 33, 35, 40, 56, 68}
# La piel del cuerpo (el pecho y los brazos al aire), solo en los que la llevan, como en su imagen: #60 (el pecho con
# correas) y #64, #66 y #67 (bajo la piel de oso).
PIEL_CUERPO = {60, 64, 66, 67}
CABEZA_DENSIDAD = 1.6  # la cabeza lleva mas texeles por metro que el resto: la cara se reconoce
FRENTE_DENSIDAD = 1.25  # y el frente, que trae el detalle de la imagen, mas que los lados pintados
VISTA = 0.45  # un texel sale de la imagen si se ve en ella: su normal mira a +Z al menos este coseno, y nada lo tapa
MARGEN = 1  # texeles alrededor de cada carta, con el color de su borde (el filtro al mas cercano no toma el fondo)
COLORES = 40  # la paleta de cada persona
# Las capas, por prendas (capas_por_prendas). El juego tiñe cada capa de un color, asi que una prenda partida en capas
# sale a manchas de colores. Y el color y lo rugoso de cada texel dicen poco de su prenda: un manto claro tiene sombras,
# una tunica naranja tiene texeles del tono de la piel, lo pintado de los costados trae motas. Entonces:
# 1. El cuerpo, en regiones del mismo color (Felzenszwalb y Huttenlocher, 2004) sobre los vecinos en 3D de cada texel
#    (en el atlas, una prenda queda partida en cartas chicas), sin cruzar de la piel a lo demas ni de la cabeza al cuerpo.
# 2. En la cabeza, cada region es de pelo, tocado o metal. En el cuerpo, las regiones de color parecido son una prenda
#    (las dos mangas, el ruedo y el pecho del mismo abrigo), con la capa que vote la mitad de sus texeles: cuero, pieles
#    o metal; si ninguna, ropa.
# 3. Las prendas de ropa, en dos colores si son bien distintos: ropa1 y ropa2.
# Antes, la piel suelta (una mancha que no toca la cabeza ni las manos) pasa a ropa: una tunica del tono de la piel.
# La ropa del tono de la cara y pegada a ella (el manto claro de #27, la tunica de #56) sigue saliendo piel.
CAPA_VECINOS = 10  # los vecinos de cada texel en el grafo
CAPA_JUNTO = 0.02  # m: lo mas lejos que esta un vecino (un brazo no es vecino del torso)
CAPA_K = 120.0  # la escala de las regiones (RGB 0-255): mas, regiones mas grandes
CAPA_ALISAR = 1  # el color de cada texel, antes, con el de sus vecinos, tantas veces: las motas no parten una tela
CAPA_MIN = 120  # texeles: la region mas chica (unos 5 cm²)
CAPA_PRENDA = 15.0  # ΔE (Lab): lo mas distintas que son dos regiones de la misma prenda
CAPA_MATERIAL = 0.5  # una prenda es de cuero, pieles o metal si lo vota al menos esta parte; si no, es ropa (en un
#                      abrigo pardo, los votos de cada texel van por tercios: sin mayoria, el material saldria al azar)
CAPA_TOCADO = 0.2  # una region de pelo con al menos esta parte de tocado (lejos del craneo, arriba) es tocado
CAPA_ROPA2 = 15.0  # ΔE (Lab): las dos ropas, si sus colores estan a mas de esto
CAPA_ROPA2_MIN = 0.05  # y la segunda es al menos esta parte de la ropa (una camisa bajo el delantal, una faja)


def region_de(nombre):
    """La region del cuerpo (REGIONES) de un hueso del maniqui."""
    if nombre.startswith(("head", "neck")):
        return 0
    if nombre[-2:] in ("_l", "_r"):
        lado = 0 if nombre.endswith("_l") else 1
        if nombre.startswith(("upperarm", "lowerarm", "hand", "index", "middle", "ring", "pinky", "thumb")):
            return 2 + lado
        if nombre.startswith(("thigh", "calf", "foot", "ball")):
            return 4 + lado
    return 1


def triangulos(p2, ancho, alto, estricto=False):
    """Los pixeles de cada triangulo 2D (p2: (m, 3, 2), en pixeles; un pixel es suyo si su centro cae dentro). Por cada
    triangulo con pixeles: (t, filas, columnas, l1, l2, l3), con las coordenadas baricentricas de cada centro."""
    eps = 1e-6 if estricto else -1e-6
    for t in range(len(p2)):
        xs, ys = p2[t, :, 0], p2[t, :, 1]
        x0, x1 = max(0, int(np.floor(xs.min()))), min(ancho - 1, int(np.ceil(xs.max())))
        y0, y1 = max(0, int(np.floor(ys.min()))), min(alto - 1, int(np.ceil(ys.max())))
        d = (ys[1] - ys[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (ys[0] - ys[2])
        if x1 < x0 or y1 < y0 or abs(d) < 1e-12:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        l1 = ((ys[1] - ys[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gy - ys[2])) / d
        l2 = ((ys[2] - ys[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gy - ys[2])) / d
        l3 = 1.0 - l1 - l2
        ok = (l1 > eps) & (l2 > eps) & (l3 > eps)
        if ok.any():
            yield t, (gy[ok] - 0.5).astype(np.int64), (gx[ok] - 0.5).astype(np.int64), l1[ok], l2[ok], l3[ok]


def atlas(v, f, reg, marcos, tam=TEX, margen=MARGEN):
    """Las UV de la persona, en cartas, como se despliega a mano un personaje: cada region del cuerpo (marcos: el origen
    y el eje de su hueso) es un cilindro alrededor de su eje, abierto en dos (el frente y la espalda, con la costura en
    los costados) y con sus dos tapas (lo que mira a lo largo del eje: la coronilla, los hombros, las suelas). Si dentro
    de una carta una cara tapa a otra (un faldon sobre el pantalon), la de adentro pasa a otra carta: ningun texel es de
    dos caras. Las cartas, en estantes, a la mayor escala que cabe en tam x tam, con margen texeles alrededor; la
    cabeza, CABEZA_DENSIDAD veces mas densa, y el frente, FRENTE_DENSIDAD.
    Devuelve (orig, uv, fn, carta, cajas): el vertice original de cada vertice nuevo, su UV, las caras con los vertices
    nuevos, la carta de cada cara y la caja de cada carta en texeles (x, y, ancho, alto)."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    O = np.array([o for o, _ in marcos], float)
    A = np.array([ax for _, ax in marcos], float)
    E1 = np.array([0.0, 0.0, 1.0]) - A[:, 2:3] * A  # el frente, perpendicular al eje
    E1 /= np.linalg.norm(E1, axis=1, keepdims=True)
    E2 = np.cross(A, E1)

    def local(p, r):
        """(a lo largo del eje, hacia el frente, hacia el costado) de los puntos p de la region r."""
        q = p - O[r]
        return (q * A[r]).sum(-1), (q * E1[r]).sum(-1), (q * E2[r]).sum(-1)

    def proyectar(p, r, t, R):
        """La proyeccion (u, w) y la profundidad (lo de afuera, mas) de los puntos p en una carta del tipo t (0 el frente
        del cilindro, 1 su espalda, 2 la tapa del final del eje, 3 la del principio) de radio R."""
        s, x1, x2 = local(p, r)
        if t < 2:
            th = np.arctan2(x2, x1)
            if t == 1:
                th = np.where(th < 0.0, th + 2.0 * np.pi, th)
            return np.stack([th * R, -s], -1), np.hypot(x1, x2)
        return np.stack([x2 if t == 2 else -x2, x1], -1), (s if t == 2 else -s)

    tri = v[f]
    nf = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    nf /= np.maximum(np.linalg.norm(nf, axis=1, keepdims=True), 1e-12)
    na = (nf * A[reg]).sum(1)
    _, x1c, x2c = local(tri.mean(1), reg)
    tipo = np.where(np.abs(na) < 0.7, np.where(np.abs(np.arctan2(x2c, x1c)) < np.pi / 2, 0, 1), np.where(na > 0, 2, 3))
    e = np.sort(np.stack([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]], 1).reshape(-1, 2), axis=1)
    clave = e[:, 0] * len(v) + e[:, 1]
    orden = np.argsort(clave, kind="stable")
    cs, cc = clave[orden], np.repeat(np.arange(len(f)), 3)[orden]
    par = cs[1:] == cs[:-1]
    a, b = cc[:-1][par], cc[1:][par]  # las caras que comparten una arista
    # La malla tiene relieve fino: una cara suelta de otro tipo que sus vecinas pasa al de ellas (si su normal lo
    # permite), y las cartas salen enteras en vez de en migas.
    misma = (reg[a] == reg[b]).astype(float)
    valido = np.stack([np.abs(na) < 0.92, np.abs(na) < 0.92, na > 0.3, na < -0.3], 1)
    filas = np.arange(len(f))
    for _ in range(8):
        votos = np.zeros((len(f), 4))
        np.add.at(votos, (a, tipo[b]), misma)
        np.add.at(votos, (b, tipo[a]), misma)
        votos[~valido] = -1.0
        nuevo = np.argmax(votos, axis=1)
        cambia = (votos[filas, nuevo] >= 2.0) & (votos[filas, nuevo] > votos[filas, tipo])
        if not cambia.any():
            break
        tipo = np.where(cambia, nuevo, tipo)
    grupo = tipo * len(REGIONES) + reg

    def piezas(caras):
        """Las caras, en piezas conexas (por sus aristas) del mismo tipo y la misma region."""
        if not len(caras):
            return []
        dentro = np.zeros(len(f), bool)
        dentro[caras] = True
        ok = dentro[a] & dentro[b] & (grupo[a] == grupo[b])
        g = coo_matrix((np.ones(int(ok.sum())), (a[ok], b[ok])), shape=(len(f), len(f)))
        _, comp = connected_components(g, directed=False)
        return [caras[comp[caras] == c] for c in np.unique(comp[caras])]

    celda = np.ptp(v[:, 1]) / 700.0  # para ver que tapa a que: unos 3 mm
    cartas = []
    for pieza in piezas(np.arange(len(f))):
        r, t = reg[pieza[0]], tipo[pieza[0]]
        _, x1, x2 = local(v[np.unique(f[pieza])], r)
        R = float(np.median(np.hypot(x1, x2))) if t < 2 else 1.0
        q, prof = proyectar(v[f[pieza]], r, t, R)
        orden = np.argsort(-prof.mean(1), kind="stable")  # de afuera hacia adentro
        pieza, q = pieza[orden], q[orden]
        q = (q - q.reshape(-1, 2).min(0)) / celda
        an, al = int(np.ceil(q[..., 0].max())) + 1, int(np.ceil(q[..., 1].max())) + 1
        capas, de_capa = [], np.zeros(len(pieza), np.int64)
        for k, fil, col, *_ in triangulos(q, an, al, estricto=True):
            c, tolera = 0, max(2, int(0.3 * len(fil)))  # un pliegue chico no saca a la cara de su carta
            while c < len(capas) and capas[c][fil, col].sum() > tolera:
                c += 1
            if c == len(capas):
                capas.append(np.zeros((al, an), bool))
            capas[c][fil, col] = True
            de_capa[k] = c
        for c in range(max(1, len(capas))):
            cartas += [(r, t, R, p) for p in piezas(pieza[de_capa == c])]
    # Las migas (cartas de pocas caras: pliegues, una cara de canto), a la carta vecina mas grande: se proyectan con ella.
    for _ in range(3):
        de = np.zeros(len(f), np.int64)
        for j, (_, _, _, caras) in enumerate(cartas):
            de[caras] = j
        tam_c = np.array([len(c[3]) for c in cartas])
        tipo_c = np.array([c[1] for c in cartas])
        borde = de[a] != de[b]
        vecinas = np.zeros((len(cartas), len(cartas)), np.int64)
        np.add.at(vecinas, (de[a][borde], de[b][borde]), 1)
        np.add.at(vecinas, (de[b][borde], de[a][borde]), 1)
        vecinas[:, tam_c <= 6] = 0
        vecinas[tipo_c[:, None] != tipo_c[None, :]] = 0  # una tapa no se proyecta como cilindro (cerca del eje se estira)
        destino = {j: int(np.argmax(vecinas[j])) for j in np.where(tam_c <= 6)[0] if vecinas[j].max() > 0}
        if not destino:
            break
        for j, k in destino.items():
            r, t, R, caras = cartas[k]
            cartas[k] = (r, t, R, np.concatenate([caras, cartas[j][3]]))
        cartas = [c for j, c in enumerate(cartas) if j not in destino]
    # El empaque: la huella de cada carta (sus texeles y el margen), de la mas grande a la mas chica, en el primer lugar
    # libre (de arriba abajo y de izquierda a derecha) del atlas; las chicas caen en los huecos de las grandes. La escala,
    # la mayor con la que caben todas.
    from scipy.signal import fftconvolve
    proy, area = [], 0.0
    for r, t, R, caras in cartas:
        vs = np.unique(f[caras])
        uw, _ = proyectar(v[vs], r, t, R)
        fa = (CABEZA_DENSIDAD if r == 0 else 1.0) * (FRENTE_DENSIDAD if t == 0 else 1.0)
        lf = np.searchsorted(vs, f[caras])
        uw = uw - uw.min(0)
        q = uw[lf]
        a_, b_ = q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]  # el area de cada triangulo 2D (cruz en el plano)
        area += 0.5 * np.abs(a_[:, 0] * b_[:, 1] - a_[:, 1] * b_[:, 0]).sum() * fa * fa
        proy.append((vs, uw, lf, fa))

    def huellas(esc):
        out = []
        for vs, uw, lf, fa in proy:
            p = uw * esc * fa + margen
            an, al = int(np.ceil(p[:, 0].max())) + margen + 1, int(np.ceil(p[:, 1].max())) + margen + 1
            m = np.zeros((al, an), bool)
            for _, fil, col, *_ in triangulos(p[lf], an, al):
                m[fil, col] = True
            m[np.clip(p[:, 1].astype(np.int64), 0, al - 1), np.clip(p[:, 0].astype(np.int64), 0, an - 1)] = True
            out.append(ndimage.binary_dilation(m, structure=np.ones((3, 3), bool), iterations=margen))
        return out

    def colocar(hs):
        G, pos = np.zeros((tam, tam)), [None] * len(hs)
        for j in sorted(range(len(hs)), key=lambda j: -int(hs[j].sum())):
            h = hs[j]
            if h.shape[0] > tam or h.shape[1] > tam:
                return None
            libres = np.argwhere(fftconvolve(G, h[::-1, ::-1].astype(float), mode="valid") < 0.5)
            if not len(libres):
                return None
            y, x = libres[0]
            G[y:y + h.shape[0], x:x + h.shape[1]] += h
            pos[j] = (int(x), int(y))
        return pos

    est = np.sqrt(tam * tam / max(area, 1e-12))
    lo_e, hi_e, mejor = 0.3 * est, 1.0 * est, None
    for _ in range(12):
        mitad = 0.5 * (lo_e + hi_e)
        hs = huellas(mitad)
        pos = colocar(hs)
        if pos:
            lo_e, mejor = mitad, (hs, pos)
        else:
            hi_e = mitad
    if mejor is None:
        lo_e = 0.3 * est
        hs = huellas(lo_e)
        mejor = (hs, colocar(hs))
    hs, pos = mejor
    orig, uv, cajas = [], [], []
    fn, carta, n = np.zeros_like(f), np.zeros(len(f), np.int64), 0
    for j, ((r, t, R, caras), (vs, uw, lf, fa)) in enumerate(zip(cartas, proy)):
        x0, y0 = pos[j]
        cajas.append((x0, y0, hs[j]))
        orig.append(vs)
        uv.append((uw * lo_e * fa + margen + np.array([x0, y0])) / tam)
        fn[caras] = lf + n
        carta[caras] = j
        n += len(vs)
    return np.concatenate(orig), np.concatenate(uv), fn, carta, cajas


def kuwahara(im, r=2):
    """El filtro de Kuwahara: cada pixel, el color medio del cuadrante de (r+1) x (r+1) mas parejo de los cuatro que lo
    tocan. Aplana lo fotografico en manchas de color con bordes netos, como pintado."""
    a = im.astype(np.float64)
    alto, ancho = a.shape[:2]
    p = np.pad(a, ((r, r), (r, r), (0, 0)), mode="edge")
    lum = p @ np.array([0.299, 0.587, 0.114])

    def integral(x):
        s = x.cumsum(0).cumsum(1)
        return np.pad(s, ((1, 0), (1, 0)) + ((0, 0),) * (x.ndim - 2))

    S, L, L2 = integral(p), integral(lum), integral(lum * lum)
    n, s = float((r + 1) ** 2), r + 1
    ys, xs = np.arange(alto)[:, None], np.arange(ancho)[None, :]
    mejor, out = np.full((alto, ancho), np.inf), np.zeros_like(a)
    for qy in (0, r):
        for qx in (0, r):
            y0, x0 = ys + qy, xs + qx

            def suma(I):
                return I[y0 + s, x0 + s] - I[y0, x0 + s] - I[y0 + s, x0] + I[y0, x0]

            ml = suma(L) / n
            var = suma(L2) / n - ml * ml
            gana = var < mejor
            mejor = np.where(gana, var, mejor)
            out[gana] = (suma(S) / n)[gana]
    return out


def tono(c):
    """Matiz (grados), saturacion y valor de colores RGB entre 0 y 1."""
    mx, mn = c.max(-1), c.min(-1)
    d = np.maximum(mx - mn, 1e-6)
    r, g, b = c[..., 0], c[..., 1], c[..., 2]
    h = np.where(mx == r, ((g - b) / d) % 6, np.where(mx == g, (b - r) / d + 2, (r - g) / d + 4)) * 60.0
    return h, np.where(mx > 1e-6, (mx - mn) / np.maximum(mx, 1e-6), 0.0), mx


def paleta(c, k, rng, vueltas=12):
    """k colores para los colores c (n, 3): k-medias desde k-medias++. Devuelve (centros, el de cada color)."""
    n = len(c)
    centros = [c[rng.integers(n)]]
    d2 = ((c - centros[0]) ** 2).sum(1)
    for _ in range(1, min(k, n)):
        centros.append(c[rng.choice(n, p=d2 / d2.sum())] if d2.sum() > 0 else c[rng.integers(n)])
        d2 = np.minimum(d2, ((c - centros[-1]) ** 2).sum(1))
    C = np.array(centros, float)
    for _ in range(vueltas):
        lab = np.argmin(((c[:, None, :] - C[None]) ** 2).sum(-1), axis=1)
        for j in range(len(C)):
            if (lab == j).any():
                C[j] = c[lab == j].mean(0)
    return C, np.argmin(((c[:, None, :] - C[None]) ** 2).sum(-1), axis=1)


def piel_de(im, mm, de_manos=False):
    """El color de la piel de la persona en su imagen: la mancha de piel mas grande de la cara (arriba y al centro) o,
    con la cara tapada, la de las manos (las puntas de los brazos abiertos). Con de_manos, la de las manos aunque la cara
    traiga una mancha (PIEL_DE_MANOS). None si no se le ve piel."""
    c = im.astype(float) / 255.0
    h, s, v = tono(c)
    pielosa = mm & (c[..., 0] > c[..., 1]) & (c[..., 1] > c[..., 2]) & (h < 40) & (s > 0.15) & (s < 0.7) & (v > 0.3)
    ys, xs = np.nonzero(mm)
    y0, y1, x0, x1 = ys.min(), ys.max(), xs.min(), xs.max()
    cx = 0.5 * (x0 + x1)
    zonas = (((ys.min(), int(y0 + 0.22 * (y1 - y0))), (int(cx - 0.12 * (x1 - x0)), int(cx + 0.12 * (x1 - x0)))),
             ((y0, y1), (x0, int(x0 + 0.06 * (x1 - x0)))), ((y0, y1), (int(x1 - 0.06 * (x1 - x0)), x1 + 1)))
    for (a0, a1), (b0, b1) in zonas[1:] if de_manos else zonas:
        zona = np.zeros_like(mm)
        zona[a0:a1, b0:b1] = True
        lab, n = ndimage.label(pielosa & zona)
        if n:
            tam = np.bincount(lab.ravel())[1:]
            if tam.max() >= 120:
                return np.median(im[lab == 1 + int(np.argmax(tam))].astype(float), axis=0)
    return None


ESPALDA_AUMENTO = 4  # la espalda de la hoja (unos 135 pixeles de alto), ampliada para pintarla como la imagen de frente
# Si la nuca de la hoja dista esto del pelo y el tocado de frente (RGB), es de otra cabeza. Entre 46 y 56 estaban el
# turbante de #29 y #31, el gorro de piel de #43 o el lobo de #62 vistos desde atras, con la luz de ChatGPT (con 45
# salian pintados de los costados, #31 con la nuca parda bajo un turbante blanco); de 68 para arriba, otra cabeza.
NUCA_AJENA = 60.0
# La hoja de espaldas exacta: la de vistas del protagonista (tools/modelos/protagonista.py llena estos dos mientras arma
# sus mudas), del mismo dibujo que su imagen de frente y con el color ya llevado al de ella. Va tambien sobre la pintada
# (2b, despues de 2c), sin acercar sus colores a los del frente; con ESPALDA_ZONA[num], solo donde esa funcion de (el
# lugar de cada texel en la caja de la malla, de 0 a 1; su region) lo deja.
ESPALDA_EXACTA = set()
ESPALDA_ZONA = {}


def hitos(m):
    """Los hitos de una silueta en pose T (m), en pixeles, para deformar una en otra por tramos: (filas, columnas,
    brazo). Las filas: la coronilla, el borde de arriba de los brazos, el de abajo (con lo que cuelga de ellos) y los
    pies. Las columnas: la punta de cada brazo, los costados del torso (un poco debajo de los brazos) y el eje (el medio
    de las piernas). brazo: el borde de arriba en cada columna fuera del torso (NaN en las demas). None si no es una
    pose T."""
    ys, xs = np.nonzero(m)
    y0, y1, x0, x1 = ys.min(), ys.max(), xs.min(), xs.max()
    cx = int(np.median(xs[ys > y0 + 0.6 * (y1 - y0)]))
    media = max(cx - x0, x1 - cx)
    arriba, abajo = [], []
    for c in range(x0, x1 + 1):
        if 0.4 * media <= abs(c - cx) <= 0.7 * media and m[:, c].any():
            t = tramos(m[:, c])[0]
            arriba.append(t[0])
            abajo.append(t[1])
    if len(arriba) < 4:
        return None
    ya, yb = float(np.median(arriba)), float(np.median(abajo))
    torso = [t for t in tramos(m[int(min(y1, yb + 0.04 * (y1 - y0)))]) if t[0] <= cx < t[1]]
    if not torso:
        return None
    tl, tr = torso[0]
    brazo = np.full(m.shape[1], np.nan)
    for c in range(x0, x1 + 1):
        if (c < tl or c >= tr) and m[:, c].any():
            brazo[c] = tramos(m[:, c])[0][0]
    filas = np.array([y0, ya, yb, y1 + 1], float)
    cols = np.array([x0, tl, cx, tr, x1 + 1], float)
    if (np.diff(filas) <= 0).any() or (np.diff(cols) <= 0).any():
        return None
    return filas, cols, brazo


def igualar(c, ref):
    """Los colores c (n, 3) corridos hasta la mediana de los colores ref, canal por canal: el dibujo de c queda, con el
    tono de ref. El contraste no se toca: lo que lleva ref y c no (una faja oscura de frente) lo exageraria."""
    return np.clip(c - np.median(c, 0) + np.median(ref, 0), 0.0, 255.0)


ACERCAR = 0.7  # cuanto se acerca el matiz de cada color de la espalda al del mas parecido de la paleta del frente
GRIS = np.array([0.299, 0.587, 0.114])  # la luz de un color RGB


def acercar(c, ref, rng, k=12, peso=ACERCAR):
    """Los colores c (n, 3) con el matiz y la saturacion acercados (peso) a los del mas parecido de la paleta de k colores
    de ref; su luz queda. La espalda, con los colores del frente (el reflejo naranja de la hoja en las telas claras y el
    cuero, fuera), y sus pliegues y sombras siguen siendo sombras: no pasan a ser otra tela."""
    from scipy.spatial import cKDTree
    P, _ = paleta(ref, k, rng)
    p = P[cKDTree(P).query(c)[1]]
    return np.clip(c + peso * ((p - (p @ GRIS)[:, None]) - (c - (c @ GRIS)[:, None])), 0.0, 255.0)


# Las pintadas: la malla de cada persona pintada por Hunyuan3D-2 Paint desde su imagen de frente, con seis vistas
# generadas sobre su propia geometria (tools/modelos/hunyuan_pintar.py, en la CPU). Es la misma malla, centrada y
# escalada: cada texel cae en su lugar (calce_pintada), y la textura toma de ahi lo que no se ve de frente (textura, 2c).
PINTADAS = os.path.join(FUENTES, "pintadas")


def leer_pintada(num, carpeta=None):
    """La persona pintada: (vertices, caras, uv de cada vertice, textura RGB (alto, ancho, 3)), o None si no esta. La
    carpeta, si no se da, la de PINTADAS al llamarla (tools/modelos/protagonista.py la cambia)."""
    ruta = os.path.join(carpeta or PINTADAS, "p%02d.glb" % num)
    return glb_pintado(ruta) if os.path.exists(ruta) else None


def colores_pintados(v, ruta, f=None, p=None, n=None):
    """El color de la malla pintada de ruta en cada vertice v de la misma malla, quiza en otras coordenadas (los
    animales: animales.py), o en los puntos p cerca de su superficie, con sus normales n (los de una malla rehecha en
    voxeles). Con sus caras f, solo de lo que vio alguna de las vistas de la pintada (visto_pintada, con la tolerancia de
    un animal de unos dos metros): cada punto que ninguna vio toma el color del visto mas cercano."""
    from scipy.spatial import cKDTree
    P, F, UV, tx = glb_pintado(ruta)
    R, s, t, _ = calce_pintada(v, P)
    if p is None:
        p, n = v, (normales(v, f) if f is not None else None)
    col = color_pintado(P, F, UV, tx, (p @ R.T) * s + t)
    if f is not None:
        visto = visto_pintada(v, f, p, n, float((v.max(0) - v.min(0)).max()) / 2.0)
        if visto.any() and not visto.all():
            col[~visto] = col[visto][cKDTree(p[visto]).query(p[~visto])[1]]
    return col


def glb_pintado(ruta):
    """Una malla pintada (GLB con textura): (vertices, caras, uv de cada vertice, textura RGB (alto, ancho, 3))."""
    import trimesh
    me = trimesh.load(ruta, force="mesh")
    mat = me.visual.material
    img = getattr(mat, "baseColorTexture", None) or getattr(mat, "image", None)
    return (np.asarray(me.vertices, float), np.asarray(me.faces, np.int64), np.asarray(me.visual.uv, float),
            np.asarray(img.convert("RGB")))


def calce_pintada(v, P):
    """La transformacion que lleva los vertices v a los de la pintada P (la misma malla, centrada y escalada, quiza con
    los ejes cambiados): de las 48 que llevan los ejes a los ejes, con la escala y el traslado de sus cajas, la que deja
    los vertices mas cerca. Devuelve (R, escala, traslado, distancia media relativa a la diagonal de la caja)."""
    from itertools import permutations, product
    from scipy.spatial import cKDTree
    arbol, diag = cKDTree(P), np.linalg.norm(P.max(0) - P.min(0))
    muestra = v[::max(1, len(v) // 3000)]
    mejor = None
    for perm in permutations(range(3)):
        for signos in product((1.0, -1.0), repeat=3):
            R = np.zeros((3, 3))
            R[np.arange(3), perm] = signos
            q = v @ R.T
            s = diag / max(np.linalg.norm(q.max(0) - q.min(0)), 1e-12)
            t = 0.5 * (P.max(0) + P.min(0)) - s * 0.5 * (q.max(0) + q.min(0))
            d = float(arbol.query((muestra @ R.T) * s + t)[0].mean() / diag)
            if mejor is None or d < mejor[3]:
                mejor = (R, s, t, d)
    return mejor


def color_pintado(P, F, UV, tex, p, k=6, n=None):
    """El color de la textura de la pintada en los puntos p (en sus coordenadas, sobre su superficie): del triangulo mas
    cercano entre los k de centro mas cercano, con sus baricentricas, la UV (con el origen abajo, como la da trimesh) y
    el texel. Con las normales n de los puntos (en las mismas coordenadas), entre los 2k mas cercanos y solo de los de
    cara al mismo lado (si hay alguno): en una tela delgada (un manto, una capa) la cara de adentro esta a milimetros de la
    de afuera, y ninguna vista la vio, asi que Hunyuan3D la rellena a manchas pardas y grises (salian en la espalda de
    los mantos de #24 y #30, y verde el chaleco de #54)."""
    from scipy.spatial import cKDTree
    tri = P[F]
    if n is not None:
        k = 2 * k
    _, cand = cKDTree(tri.mean(1)).query(p, k=min(k, len(F)))
    cand = cand.reshape(len(p), -1)
    a = tri[cand, 0]
    e1, e2, w = tri[cand, 1] - a, tri[cand, 2] - a, p[:, None] - a
    d11, d12, d22 = (e1 * e1).sum(-1), (e1 * e2).sum(-1), (e2 * e2).sum(-1)
    w1, w2 = (w * e1).sum(-1), (w * e2).sum(-1)
    den = np.maximum(d11 * d22 - d12 * d12, 1e-20)
    l2, l3 = (d22 * w1 - d12 * w2) / den, (d11 * w2 - d12 * w1) / den
    lam = np.clip(np.stack([1.0 - l2 - l3, l2, l3], -1), 0.0, 1.0)
    lam /= np.maximum(lam.sum(-1, keepdims=True), 1e-12)
    dist = np.linalg.norm((lam[..., None] * tri[cand]).sum(-2) - p[:, None], axis=-1)
    if n is not None:
        nf = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        nf /= np.maximum(np.linalg.norm(nf, axis=1, keepdims=True), 1e-12)
        dist = dist + 1e3 * ((nf[cand] * n[:, None]).sum(-1) <= 0.0)  # los de cara al otro lado, al final
    j = np.argmin(dist, axis=1)
    n = np.arange(len(p))
    return texel_de(tex, (lam[n, j][..., None] * UV[F[cand[n, j]]]).sum(-2))


def texel_de(tex, uv):
    """El color de la textura tex en las uv (con el origen abajo, como la da trimesh)."""
    alto, ancho = tex.shape[:2]
    col = np.clip(np.floor(uv[:, 0] * ancho).astype(np.int64), 0, ancho - 1)
    fil = np.clip(np.floor((1.0 - uv[:, 1]) * alto).astype(np.int64), 0, alto - 1)
    return tex[fil, col].astype(float)


def gemelas(v0, f, P, F, R, s, t):
    """La cara gemela en la pintada (P, F: la misma malla, con los vertices repetidos en las costuras de su UV) de cada
    cara de (v0, f), con los mismos tres puntos (calce_pintada: R, s, t): su indice, o -1 si no tiene (las membranas, con
    sus tres vertices en el mismo lugar), y para cada vertice de la nuestra, cual de los de ella esta en su lugar. Con la
    gemela, cada texel lee la pintada en su propio triangulo: el mas cercano por los centros podia ser otro (un pliegue,
    el pelo que cae sobre la espalda, la cara de adentro del manto) y dejaba manchas pardas en las espaldas claras."""
    from scipy.spatial import cKDTree
    _, lugar = np.unique(np.round(P, 6), axis=0, return_inverse=True)
    lugar = np.asarray(lugar).ravel()
    d, cerca = cKDTree(P).query((v0 @ R.T) * s + t)
    nuestro = np.where(d < 1e-5 * np.linalg.norm(P.max(0) - P.min(0)), lugar[cerca], -1)
    clave = {}
    for j, tri in enumerate(lugar[F]):
        clave.setdefault(tuple(sorted(tri.tolist())), j)
    gem, orden = np.full(len(f), -1, np.int64), np.zeros((len(f), 3), np.int64)
    for c, tri in enumerate(nuestro[f].tolist()):
        j = clave.get(tuple(sorted(tri)), -1) if min(tri) >= 0 and len(set(tri)) == 3 else -1
        if j >= 0:
            suyos = lugar[F[j]].tolist()
            gem[c], orden[c] = j, [suyos.index(x) for x in tri]
    return gem, orden


RACIMOS = 10  # los grupos de color de la pintada que se llevan, cada uno, a lo que muestra la imagen (calibrar_pintada)
RACIMO_SIGMA = 30.0  # el ancho de cada grupo, en niveles de 255


def calibrar_pintada(c, cpar, ipar, rng):
    """Los colores c de la pintada, llevados a los de la imagen por lo que se ve en las dos (cpar, de la pintada, e ipar,
    de la imagen, en los mismos texels; al menos 50):
    - el brillo: a la mediana de la imagen (por canal) y con el contraste de su brillo (el rango intercuartil, de 0,7 a
      1,4 veces), el mismo en los tres canales: por canal, un color lejos de la mediana cambiaba de matiz (las mangas
      crema de #10 salian verdes);
    - cada color: lo visto en las dos, en RACIMOS grupos de la pintada; cada grupo, corrido hasta la mediana de lo que
      muestra la imagen en sus texels, si son al menos 40 (el chaleco que la pintada hizo verde y la imagen, negro). Cada
      color se corre como los grupos cercanos (una gaussiana de RACIMO_SIGMA), y menos cuanto mas lejos de todos (a tres
      RACIMO_SIGMA del mas cercano, la mitad)."""
    qp, qi = np.percentile(cpar @ GRIS, (25, 75)), np.percentile(ipar @ GRIS, (25, 75))
    g = float(np.clip((qi[1] - qi[0]) / max(qp[1] - qp[0], 1.0), 0.7, 1.4))
    mp, mi = np.median(cpar, 0), np.median(ipar, 0)
    c, cpar = np.clip((c - mp) * g + mi, 0.0, 255.0), np.clip((cpar - mp) * g + mi, 0.0, 255.0)
    C, lab = paleta(cpar, RACIMOS, rng)
    ok = np.flatnonzero(np.bincount(lab, minlength=len(C)) >= 40)  # los grupos chicos no cuentan
    d = np.array([np.median(ipar[lab == j], 0) - np.median(cpar[lab == j], 0) for j in ok]).reshape(-1, 3)
    w = np.exp(-((c[:, None] - C[ok][None]) ** 2).sum(-1) / (2.0 * RACIMO_SIGMA ** 2))
    return np.clip(c + (w @ d) / (w.sum(1, keepdims=True) + np.exp(-4.5)), 0.0, 255.0)


# Las seis vistas de Hunyuan3D-2 Paint (candidate_camera_azims y _elevs en hy3dgen/texgen/pipelines.py): de frente, de
# los dos costados, de atras, de arriba y de abajo, ortogonales: a lo largo de los ejes de la malla. Cada una hornea lo
# que tiene de cara a menos de 75 grados (bake_angle_thres) y sin nada delante. Lo que ninguna ve (el cuerpo bajo un
# manto, el forro, el fondo de los pliegues) su pipeline lo rellena con lo de al lado: manchas grises y pardas. Eso, la
# textura lo pinta como lo que no se ve.
COS_PINTADA = float(np.cos(np.radians(75.0)))


def visto_pintada(v, f, pos, nor, metro, res=400):
    """Si alguna de las seis vistas de la pintada ve cada punto pos (con su normal nor; (..., 3), sobre la malla v, f):
    de cara a ella y adelante de todo en su pixel (a lo sumo 2 cm detras), con un pixel de res a lo largo de la malla."""
    lo, hi = v.min(0), v.max(0)
    paso = float((hi - lo).max()) / res
    visto = np.zeros(pos.shape[:-1], bool)
    for eje in range(3):
        a, b = [k for k in range(3) if k != eje]
        ancho, alto = int((hi[a] - lo[a]) / paso) + 1, int((hi[b] - lo[b]) / paso) + 1
        p2 = np.stack([(v[:, a] - lo[a]) / paso, (v[:, b] - lo[b]) / paso], -1)[f]
        col = np.clip(((pos[..., a] - lo[a]) / paso).astype(np.int64), 0, ancho - 1)
        fil = np.clip(((pos[..., b] - lo[b]) / paso).astype(np.int64), 0, alto - 1)
        for lado in (1.0, -1.0):
            z = lado * v[:, eje]
            zb = np.full((alto, ancho), -np.inf)
            for t, fl, cl, l1, l2, l3 in triangulos(p2, ancho, alto):
                zt = z[f[t]]
                zb[fl, cl] = np.maximum(zb[fl, cl], l1 * zt[0] + l2 * zt[1] + l3 * zt[2])
            visto |= (lado * nor[..., eje] > COS_PINTADA) & (lado * pos[..., eje] >= zb[fil, col] - 0.02 * metro)
    return visto


def lab_de(rgb):
    """El color en CIELAB (D65) de cada RGB (0-255, sRGB; (..., 3)): ahi la distancia se parece a la que se ve."""
    c = np.asarray(rgb, float) / 255.0
    c = np.where(c > 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)
    xyz = c @ np.array([[0.4124, 0.3576, 0.1805], [0.2126, 0.7152, 0.0722], [0.0193, 0.1192, 0.9505]]).T
    xyz = xyz / np.array([0.95047, 1.0, 1.08883])
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16.0 / 116.0)
    return np.stack([116.0 * f[..., 1] - 16.0, 500.0 * (f[..., 0] - f[..., 1]), 200.0 * (f[..., 1] - f[..., 2])], -1)


def rgb_de_lab(lab):
    """El RGB (0-255, sRGB) de cada color CIELAB (D65): la inversa de lab_de."""
    lab = np.asarray(lab, float)
    fy = (lab[..., 0] + 16.0) / 116.0
    f = np.stack([fy + lab[..., 1] / 500.0, fy, fy - lab[..., 2] / 200.0], -1)
    xyz = np.where(f > 0.206893, f ** 3, (f - 16.0 / 116.0) / 7.787) * np.array([0.95047, 1.0, 1.08883])
    c = xyz @ np.array([[3.2406, -1.5372, -0.4986], [-0.9689, 1.8758, 0.0415], [0.0557, -0.2040, 1.0570]]).T
    c = np.where(c > 0.0031308, 1.055 * np.maximum(c, 0.0) ** (1 / 2.4) - 0.055, 12.92 * c)
    return np.clip(c * 255.0, 0.0, 255.0)


def regiones_de_color(n, i, j, w, minimo):
    """Felzenszwalb y Huttenlocher (2004) sobre un grafo de n nodos con las aristas (i, j) de peso w (la diferencia de
    color): dos regiones se unen si su arista mas liviana no pesa mas que lo que varia cada una por dentro (mas
    CAPA_K / su tamaño); despues, las de menos de minimo nodos, con su vecina de la arista mas liviana. La region de
    cada nodo (0..m-1)."""
    padre, talla, interno = list(range(n)), [1] * n, [0.0] * n

    def raiz(a):
        r = a
        while padre[r] != r:
            r = padre[r]
        while padre[a] != r:
            padre[a], a = r, padre[a]
        return r

    orden = np.argsort(w, kind="stable")
    aristas = list(zip(i[orden].tolist(), j[orden].tolist(), w[orden].tolist()))
    for chicas in (False, True):
        for a, b, x in aristas:
            ra, rb = raiz(a), raiz(b)
            if ra == rb:
                continue
            if chicas:
                if talla[ra] >= minimo and talla[rb] >= minimo:
                    continue
            elif x > min(interno[ra] + CAPA_K / talla[ra], interno[rb] + CAPA_K / talla[rb]):
                continue
            if talla[ra] < talla[rb]:
                ra, rb = rb, ra
            padre[rb] = ra
            talla[ra] += talla[rb]
            interno[ra] = max(interno[ra], interno[rb], x)
    return np.unique([raiz(a) for a in range(n)], return_inverse=True)[1]


def dos_grupos(c, peso):
    """Los colores c (m, 3) en dos grupos (k-medias pesadas, desde el mas pesado y el que mas pesa lejos de el, como
    k-medias++): (cual es del segundo, la distancia entre los dos centros), o (None, 0) si no se separan."""
    a0 = c[np.argmax(peso)]
    a1 = c[np.argmax(peso * ((c - a0) ** 2).sum(axis=1))]
    for _ in range(20):
        dos = np.linalg.norm(c - a1, axis=1) < np.linalg.norm(c - a0, axis=1)
        if dos.all() or not dos.any():
            return None, 0.0
        b0, b1 = np.average(c[~dos], axis=0, weights=peso[~dos]), np.average(c[dos], axis=0, weights=peso[dos])
        if np.allclose(b0, a0) and np.allclose(b1, a1):
            break
        a0, a1 = b0, b1
    return dos, float(np.linalg.norm(a0 - a1))


def capas_por_prendas(capa, hay, pos, metro, color, cab, manos, cuerpo_al_aire=False):
    """Las capas de color de cada texel de hay (capa: de su color, rugoso y lugar; ver la nota de CAPA_K), por prendas:
    cada region del mismo color, de una capa, y cada prenda (las regiones de color parecido), de la misma. pos, en
    unidades de la malla (metro por metro); color, RGB; cab, la cabeza; manos, las manos. Con cuerpo_al_aire (PIEL_CUERPO),
    la piel suelta queda: las correas de #60 parten su pecho en manchas que no tocan la cabeza ni las manos."""
    from scipy.cluster.hierarchy import fcluster, linkage
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    from scipy.spatial import cKDTree
    PIEL, PELO, TOCADO = CAPAS.index("piel"), CAPAS.index("pelo"), CAPAS.index("tocado")
    R1, R2, METAL = CAPAS.index("ropa1"), CAPAS.index("ropa2"), CAPAS.index("metal")
    CUERPO = np.array([R1, CAPAS.index("cuero"), CAPAS.index("pieles"), METAL])
    p, lab, rgb, cb = pos[hay], capa[hay].copy(), color[hay].astype(float), cab[hay]
    n = len(p)
    if n <= CAPA_VECINOS:
        return capa
    lab[lab == R2] = R1  # las dos ropas se separan por prendas, al final
    # El grafo: cada texel con sus vecinos sobre el cuerpo, a lo sumo a CAPA_JUNTO.
    d, k = cKDTree(p).query(p, k=CAPA_VECINOS + 1)
    i, j = np.repeat(np.arange(n), CAPA_VECINOS), k[:, 1:].ravel()
    cerca = d[:, 1:].ravel() < CAPA_JUNTO * metro
    par = np.unique(np.column_stack([np.minimum(i, j), np.maximum(i, j)])[cerca], axis=0)
    i, j = par[:, 0], par[:, 1]
    # La piel suelta: una mancha que no toca la cabeza ni las manos no es piel (un brazo o un pecho desnudos, si).
    es = lab == PIEL
    m = es[i] & es[j]
    nc, comp = connected_components(coo_matrix((np.ones(m.sum()), (i[m], j[m])), shape=(n, n)), directed=False)
    ancla = np.zeros(nc, bool)
    ancla[comp[es & (cb | manos[hay])]] = True
    suelta = es & ~ancla[comp] & ~cuerpo_al_aire
    lab[suelta] = np.where(cb[suelta], PELO, R1)
    # 1. Las regiones, sin cruzar de la piel a lo demas ni de la cabeza al cuerpo; el color, con el de sus vecinos.
    grupo = np.where(lab == PIEL, 0, np.where(cb, 1, 2))
    misma = grupo[i] == grupo[j]
    i, j = i[misma], j[misma]
    A = coo_matrix((np.ones(2 * len(i)), (np.r_[i, j], np.r_[j, i])), shape=(n, n)).tocsr()
    grado = (np.asarray(A.sum(axis=1)).ravel() + 1.0)[:, None]
    liso = rgb
    for _ in range(CAPA_ALISAR):
        liso = (A @ liso + liso) / grado
    seg = regiones_de_color(n, i, j, np.linalg.norm(liso[i] - liso[j], axis=1), CAPA_MIN)
    ns = seg.max() + 1
    cuenta = np.zeros((ns, len(CAPAS)))
    np.add.at(cuenta, (seg, lab), 1.0)
    tam = cuenta.sum(axis=1)
    g = np.zeros(ns, np.int64)
    g[seg] = grupo
    nueva = np.full(ns, R1)
    nueva[g == 0] = PIEL
    # 2. En la cabeza, cada region: pelo, tocado o metal, lo que mas tenga; pelo con bastante tocado, tocado.
    CABEZA = np.array([PELO, TOCADO, METAL])
    nueva[g == 1] = CABEZA[cuenta[g == 1][:, CABEZA].argmax(axis=1)]
    tocado = (g == 1) & (nueva == PELO) & (cuenta[:, TOCADO] >= CAPA_TOCADO * cuenta[:, CABEZA].sum(axis=1))
    nueva[tocado] = TOCADO
    #    En el cuerpo, las regiones de color parecido (en Lab, enlace completo: ninguna a mas de CAPA_PRENDA de otra), una
    #    prenda, con la capa que mas tengan entre todas.
    cuerpo = np.flatnonzero(g == 2)
    prenda = np.zeros(ns, np.int64)
    if len(cuerpo):
        lab_c = lab_de(rgb)
        med = np.array([np.median(lab_c[seg == s], axis=0) for s in cuerpo])
        prenda[cuerpo] = fcluster(linkage(med, method="complete"), t=CAPA_PRENDA, criterion="distance") \
            if len(cuerpo) > 1 else 1
        for q in np.unique(prenda[cuerpo]):
            ss = cuerpo[prenda[cuerpo] == q]
            votos = cuenta[ss][:, CUERPO].sum(axis=0)
            otra = int(votos[1:].argmax()) + 1
            nueva[ss] = CUERPO[otra] if votos[otra] >= CAPA_MATERIAL * votos.sum() else R1
    # 3. Las prendas de ropa, en dos colores si son bien distintos (y la segunda no es poca): ropa1, la de mas.
    ropas = np.unique(prenda[(g == 2) & (nueva == R1)])
    if len(ropas) > 1:
        peso = np.array([tam[prenda == q].sum() for q in ropas])
        cq = np.array([np.median(lab_c[np.isin(seg, np.flatnonzero(prenda == q))], axis=0) for q in ropas])
        dos, dif = dos_grupos(cq, peso)
        if dos is not None and dif > CAPA_ROPA2:
            menos = dos if peso[dos].sum() < peso[~dos].sum() else ~dos
            if peso[menos].sum() >= CAPA_ROPA2_MIN * peso.sum():
                nueva[np.isin(prenda, ropas[menos]) & (g == 2)] = R2
    out = capa.copy()
    out[hay] = nueva[seg]
    return out


def articulacion(d, nm):
    """El lugar de la articulacion nm de la persona d (armar_persona) en su malla (v0), en la pose T de la malla."""
    return (d["PT"][d["esq"].idx[nm]] - np.array([d["pel"][0], d["suelo"], d["pel"][2]])) / d["k"] + d["centro"]


def despliegue(d):
    """El atlas de la persona d: la region de cada hueso y la de cada cara (la del hueso que mas pesa), el marco de cada
    region (el origen y el eje de su hueso, en la pose T de la malla) y las cartas. Devuelve (reg_hueso, reg, marcos,
    (orig, uv, fn, carta, cajas): atlas)."""
    v0, f = d["v0"], d["f"]
    reg_hueso = np.array([region_de(nm) for nm in d["esq"].names])
    r3 = reg_hueso[d["juntas"][np.arange(len(v0)), np.argmax(d["pesos"], axis=1)]][f]
    reg = np.where(r3[:, 1] == r3[:, 2], r3[:, 1], r3[:, 0])

    def J(nm):
        return articulacion(d, nm)

    arriba = np.array([0.0, 1.0, 0.0])
    marcos = [(J("head"), arriba), (0.5 * (J("pelvis") + J("spine_03")), arriba)]
    for h0, h1 in (("upperarm_l", "hand_l"), ("upperarm_r", "hand_r"), ("thigh_l", "foot_l"), ("thigh_r", "foot_r")):
        marcos.append((J(h0), (J(h1) - J(h0)) / np.linalg.norm(J(h1) - J(h0))))
    return reg_hueso, reg, marcos, atlas(v0, f, reg, marcos)


def textura(d, log=print):
    """La textura de la persona (TEX x TEX, RGBA), pintada por partes, y la UV de cada vertice (los de los bordes de las
    cartas, repetidos). Ver la nota de arriba (REGIONES). Devuelve (imagen, v, f, juntas, pesos, uv, base): base, el
    color medio de cada capa (CAPAS; None si la persona no la lleva), sobre el que el juego tiñe."""
    from scipy.spatial import cKDTree
    num, v0, f = d["num"], d["v0"], d["f"]
    rng = np.random.default_rng(num)
    im = np.asarray(Image.open(os.path.join(FUENTES, "imagenes", "p%02d.jpg" % num)).convert("RGB"))
    mm = np.asarray(Image.open(os.path.join(FUENTES, "imagenes", "p%02d_mascara.png" % num))) > 0
    ys, xs = np.nonzero(mm)
    bx0, bx1, by0, by1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    lo, hi = v0.min(0), v0.max(0)
    metro = 1.0 / (d["s"] * d["k"])  # unidades de la malla por metro
    # La malla con los brazos como en su imagen de frente (v0_frente) y en su hoja de espaldas (v0_espalda), si se lo
    # pasan (el protagonista: protagonista.py; su malla los abre y la hoja los baja). Solo para proyectar: el atlas, la
    # pintada, la piel y lo que no se ve van con la malla tal cual.
    vf, ve = d.get("v0_frente", v0), d.get("v0_espalda", v0)
    lof, hif = vf.min(0), vf.max(0)

    def a_imagen(p):  # la malla salio de la imagen, de frente: la caja de su silueta es la de la mascara
        return np.stack([bx0 + (p[..., 0] - lof[0]) / (hif[0] - lof[0]) * (bx1 - bx0),
                         by0 + (hif[1] - p[..., 1]) / (hif[1] - lof[1]) * (by1 - by0)], -1)

    # 1. Las regiones, sus ejes y el atlas (despliegue); cada texel, con su punto y su normal en la malla.
    reg_hueso, reg, marcos, (orig, uv, fn, carta, cajas) = despliegue(d)

    def J(nm):
        return articulacion(d, nm)

    vn = normales(v0, f)
    cara = np.full((TEX, TEX), -1, np.int64)
    pos, nor, bar = np.zeros((TEX, TEX, 3)), np.zeros((TEX, TEX, 3)), np.zeros((TEX, TEX, 3))
    for t, fil, col, l1, l2, l3 in triangulos(uv[fn] * TEX, TEX, TEX):
        ia = f[t]
        cara[fil, col] = t
        bar[fil, col] = np.stack([l1, l2, l3], -1)
        pos[fil, col] = l1[:, None] * v0[ia[0]] + l2[:, None] * v0[ia[1]] + l3[:, None] * v0[ia[2]]
        nn = l1[:, None] * vn[ia[0]] + l2[:, None] * vn[ia[1]] + l3[:, None] * vn[ia[2]]
        nor[fil, col] = nn / np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-12)
    hay = cara >= 0
    treg = np.where(hay, reg[np.maximum(cara, 0)], -1)

    def en_pose(vp):  # el punto y la normal de cada texel con la malla en otra pose (los mismos vertices, movidos)
        if vp is v0:
            return pos, nor
        ia = f[np.maximum(cara, 0)]
        p_ = (bar[..., None] * vp[ia]).sum(-2)
        n_ = (bar[..., None] * normales(vp, f)[ia]).sum(-2)
        return p_, n_ / np.maximum(np.linalg.norm(n_, axis=-1, keepdims=True), 1e-12)
    posf, norf = en_pose(vf)
    # 2. Lo que se ve en la imagen: lo de adelante en cada pixel, de frente. Su color, el de la imagen pintada (Kuwahara)
    #    tres pixeles adentro de la silueta: el borde y el fondo no se cuelan aunque la malla no calce justo.
    zb = np.full(mm.shape, -np.inf)
    for t, fil, col, l1, l2, l3 in triangulos(a_imagen(vf[f]), mm.shape[1], mm.shape[0]):
        z = vf[f[t], 2]
        zb[fil, col] = np.maximum(zb[fil, col], l1 * z[0] + l2 * z[1] + l3 * z[2])
    pi = a_imagen(posf)
    ci = np.clip(pi[..., 0].astype(np.int64), 0, mm.shape[1] - 1)
    ri = np.clip(pi[..., 1].astype(np.int64), 0, mm.shape[0] - 1)
    visto = hay & (norf[..., 2] > VISTA) & (posf[..., 2] >= zb[ri, ci] - 0.02 * metro)
    _, (iy, ix) = ndimage.distance_transform_edt(~ndimage.binary_erosion(mm, iterations=3), return_indices=True)
    pint = kuwahara(im, 2)
    lum = im.astype(float) @ np.array([0.299, 0.587, 0.114]) / 255.0
    media = ndimage.uniform_filter(lum, 7)
    relieve = np.sqrt(np.maximum(ndimage.uniform_filter(lum * lum, 7) - media * media, 0.0))  # lo rugoso: pieles, metal
    color, rugoso = np.zeros((TEX, TEX, 3)), np.zeros((TEX, TEX))
    py, px = iy[ri[visto], ci[visto]], ix[ri[visto], ci[visto]]
    color[visto], rugoso[visto] = pint[py, px], relieve[py, px]
    # La piel: del tono de la de su cara (o de sus manos: PIEL_DE_MANOS), y solo donde va (zona_piel, abajo: la cara, el
    # cuello y las manos; el cuerpo, en PIEL_CUERPO). Un cuero o una lana beige del mismo tono no es piel.
    ref = piel_de(im, mm, num in PIEL_DE_MANOS)
    piel = np.zeros_like(visto)
    parece = np.zeros_like(visto)
    manos = np.zeros_like(visto)
    for r_, (h0, h1) in ((2, ("upperarm_l", "hand_l")), (3, ("upperarm_r", "hand_r"))):
        o, ax = marcos[r_]
        manos |= (treg == r_) & ((pos - o) @ ax > 0.85 * np.linalg.norm(J(h1) - J(h0)))
    if ref is not None:
        hr, sr, vr = tono(ref / 255.0)
        hp, sp, vp = tono(color / 255.0)
        parece = visto & (np.linalg.norm(color - ref, axis=-1) < 60.0) & (np.abs((hp - hr + 180.0) % 360.0 - 180.0) < 10.0) & \
            (np.abs(sp - sr) < 0.15) & (np.abs(vp - vr) < 0.3)
    # 3. Lo que no se ve: el color de lo visto de la misma region, a la misma altura (a lo largo de su hueso) y del lado
    #    mas cercano alrededor de el, con un temblor de pincel. La espalda sigue a los costados (la faja da la vuelta, el
    #    frente abierto de un abrigo no) y la nuca, al pelo o al tocado de los lados, no a la cara.
    banda = np.sin(np.radians(3.0)) * 2.0 / (0.01 * metro)  # 1 cm de altura pesa como 3 grados alrededor

    def cilindro(p, r_, temblor=False):
        o, ax = marcos[r_]
        q = p - o
        s_ = q @ ax
        e1 = np.array([0.0, 0.0, 1.0]) - ax[2] * ax
        e1 /= np.linalg.norm(e1)
        an = np.arctan2(q @ np.cross(ax, e1), q @ e1)
        if temblor:
            s_ = s_ + rng.normal(0.0, 0.003 * metro, len(s_))
            an = an + rng.normal(0.0, np.radians(2.5), len(an))
        return np.column_stack([s_ * banda, np.cos(an), np.sin(an)])

    # La cara (de frente, entre el menton y las cejas, alrededor de la nariz: lo mas adelantado de la cabeza) no se
    # repite en la nuca.
    cab = treg == 0
    nariz = pos[cab & visto][np.argmax(pos[cab & visto][:, 2])] if (cab & visto).any() else None
    cara_zona = np.zeros_like(hay)
    # Donde puede ir la piel (CARA_LADOS): la cara de frente y de los lados, del cuello a la frente, y las manos; el
    # cuerpo, solo en los que lo llevan al aire (PIEL_CUERPO), aunque no sea liso: un pecho de musculos marcados tiene
    # sombras.
    zona_piel = manos.copy()
    if num in PIEL_CUERPO:
        zona_piel |= ~cab
    if nariz is not None:
        emb = cilindro(pos[cab & visto], 0)
        frontal = np.abs(np.arctan2(emb[:, 2], emb[:, 1])) < np.radians(45.0)
        y_ = pos[cab & visto][:, 1]
        cara_zona[cab & visto] = frontal & (y_ > nariz[1] - 0.08 * metro) & (y_ < nariz[1] + 0.06 * metro)
        emb_c, y_c = cilindro(pos[cab], 0), pos[cab][:, 1]
        lados = np.abs(np.arctan2(emb_c[:, 2], emb_c[:, 1])) < np.radians(CARA_LADOS)
        zona_piel[cab] = (lados & (y_c < nariz[1] + CARA_FRENTE * metro)) | (y_c < nariz[1] - CARA_MENTON * metro)
    piel = parece & zona_piel
    if nariz is not None:
        if ref is not None:  # en la cara, la piel en sombra o con rubor tambien es piel (la barba y los ojos, no)
            hp, sp, vp = tono(color / 255.0)
            hr, sr, vr = tono(ref / 255.0)
            piel |= cara_zona & (np.abs((hp - hr + 180.0) % 360.0 - 180.0) < 20.0) & (np.abs(sp - sr) < 0.25) & \
                (np.abs(vp - vr) < 0.45)
    # Para la nuca, la piel en sentido amplio (las orejas y las sienes en sombra tambien): si queda pelo o tocado, de ahi.
    hh, ss, vv = tono(color / 255.0)
    pielosa = (hh < 40) & (ss > 0.15) & (ss < 0.7) & (vv > 0.35) & (color[..., 0] > color[..., 1])
    if ref is not None:
        pielosa |= np.linalg.norm(color - ref, axis=-1) < 70.0
    # 2c. Lo pintado por Hunyuan3D-2 Paint (pintadas/pNN.glb; ver leer_pintada): la misma malla, con una textura hecha
    #     desde la imagen de frente con seis vistas sobre su geometria. Lo que no se ve de frente sale de ahi, con los
    #     colores llevados a los de la imagen por lo que se ve en las dos (calibrar_pintada: el brillo y cada grupo de
    #     color); lo rugoso, de lo visto de frente de su mismo color, y la piel, como de frente (la nuca, no).
    #     Solo lo que vio alguna de sus vistas (visto_pintada): lo demas lo relleno su pipeline a manchas, y se pinta
    #     como lo que no se ve (3). Las manos tampoco: las pinta mas rosadas que la piel de la imagen, y salen de lo que
    #     se ve de ellas de frente. Con pintada, la hoja de espaldas (2b) no hace falta, salvo la exacta
    #     (ESPALDA_EXACTA).
    visto_p = np.zeros_like(visto)
    pint, calce_p = leer_pintada(num), None
    if pint is not None:
        P, F, UV, tx = pint
        R, s_, t_, calce_p = calce_pintada(v0, P)
        cp = np.zeros((TEX, TEX, 3))
        gem, orden = gemelas(v0, f, P, F, R, s_, t_)
        exacta = hay & (gem[np.maximum(cara, 0)] >= 0)
        c_ = cara[exacta]
        uvs = UV[F[gem[c_][:, None], orden[c_]]]  # las uv de las esquinas de la gemela, en el orden de las nuestras
        cp[exacta] = texel_de(tx, (bar[exacta][..., None] * uvs).sum(1))
        resto = hay & ~exacta
        if resto.any():
            cp[resto] = color_pintado(P, F, UV, tx, (pos[resto] @ R.T) * s_ + t_,
                                      n=np.linalg.det(R) * (nor[resto] @ R.T))
        par = visto & (nor[..., 2] > 0.7)
        if par.sum() >= 50:
            cp[hay] = calibrar_pintada(cp[hay], cp[par], color[par], rng)
        visto_p = hay & ~visto & ~manos & visto_pintada(v0, f, pos, nor, metro)
        color[visto_p] = cp[visto_p]
        for r_ in range(len(REGIONES)):
            dst, src = visto_p & (treg == r_), visto & (treg == r_)
            if not dst.any():
                continue
            if src.sum() < 8:
                src = visto
            rugoso[dst] = rugoso[src][cKDTree(color[src]).query(color[dst])[1]]
        if ref is not None:
            hp, sp, vp = tono(color / 255.0)
            piel |= visto_p & (np.linalg.norm(color - ref, axis=-1) < 60.0) & \
                (np.abs((hp - hr + 180.0) % 360.0 - 180.0) < 10.0) & (np.abs(sp - sr) < 0.15) & \
                (np.abs(vp - vr) < 0.3) & zona_piel & (~cab | (nor[..., 2] > -0.3))
    # 2b. Lo que se ve de espaldas, en la hoja del usuario (espaldas: hecha con ChatGPT, no es exacta). La malla, de
    #     atras y espejada (la derecha de la imagen es -X), se deforma por tramos hasta la silueta de la hoja (hitos: sus
    #     filas y columnas, y en los brazos su borde de arriba, columna a columna). Lo de atras en cada pixel, si mira
    #     hacia atras, toma el color pintado de la hoja, y lo rugoso (pieles, metal), de lo visto de frente de su mismo
    #     color: la hoja es chica para medirlo. Si la nuca de la hoja no se parece al pelo ni al tocado de frente
    #     (ChatGPT le puso capucha a quien no la tiene), la cabeza se pinta desde los lados, como sin hoja.
    visto_e = np.zeros_like(visto)
    calce, nuca = None, None
    ruta_e = os.path.join(FUENTES, "imagenes", "p%02d_espalda.png" % num)
    if os.path.exists(ruta_e) and (pint is None or num in ESPALDA_EXACTA):
        e0 = Image.open(ruta_e).convert("RGB")
        tam = (e0.width * ESPALDA_AUMENTO, e0.height * ESPALDA_AUMENTO)
        ie = np.asarray(e0.resize(tam, Image.BICUBIC))
        me = np.asarray(Image.open(ruta_e[:-4] + "_mascara.png").convert("L").resize(tam, Image.BILINEAR)) >= 128
        ys, xs = np.nonzero(me)
        ex0, ex1, ey0, ey1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
        if "caja_espalda" in d:  # la caja de la persona entera, si la hoja la corta (en pixeles de la hoja: protagonista.py)
            ex0, ex1, ey0, ey1 = (c * ESPALDA_AUMENTO for c in d["caja_espalda"])
        loe, hie = ve.min(0), ve.max(0)
        pose_e, nore = en_pose(ve)

        def caja_e(p):
            return np.stack([ex0 + (hie[0] - p[..., 0]) / (hie[0] - loe[0]) * (ex1 - ex0),
                             ey0 + (hie[1] - p[..., 1]) / (hie[1] - loe[1]) * (ey1 - ey0)], -1)

        def de_atras(p2):  # en cada pixel de la hoja, lo de mas atras de la malla (z menor); inf, nada
            zz = np.full(me.shape, np.inf)
            for t, fil, col, l1, l2, l3 in triangulos(p2[f], me.shape[1], me.shape[0]):
                z = ve[f[t], 2]
                zz[fil, col] = np.minimum(zz[fil, col], l1 * z[0] + l2 * z[1] + l3 * z[2])
            return zz

        zbe = de_atras(caja_e(ve))
        s0 = np.isfinite(zbe)
        hm, he = hitos(s0), hitos(me)

        def a_espalda(p, brazo, por_hitos, por_brazos):
            q = caja_e(p)
            if not por_hitos or hm is None or he is None:
                return q
            c1, r1 = np.interp(q[..., 0], hm[1], he[1]), np.interp(q[..., 1], hm[0], he[0])
            if not por_brazos:
                return np.stack([c1, r1], -1)
            c0i = np.clip(q[..., 0].astype(np.int64), 0, me.shape[1] - 1)
            c1i = np.clip(c1.astype(np.int64), 0, me.shape[1] - 1)
            dy = he[2][c1i] - np.interp(hm[2][c0i], hm[0], he[0])
            return np.stack([c1, np.where(brazo & np.isfinite(dy), r1 + dy, r1)], -1)

        # De las tres (la caja sola, los hitos, los hitos y el borde de los brazos), la que mejor calza con la hoja.
        brazo_v = np.isin(reg_hueso[d["juntas"][np.arange(len(v0)), np.argmax(d["pesos"], axis=1)]], (2, 3))
        calce, modo = (iou(s0, me), iou(s0, me)), (False, False)
        for prueba in ((True, False), (True, True)):
            zz = de_atras(a_espalda(ve, brazo_v, *prueba))
            puntos = iou(np.isfinite(zz), me)
            if puntos > calce[1] + 0.005:
                calce, modo, zbe = (calce[0], puntos), prueba, zz
        pe = a_espalda(pose_e, np.isin(treg, (2, 3)), *modo)
        ce = np.clip(pe[..., 0].astype(np.int64), 0, me.shape[1] - 1)
        re = np.clip(pe[..., 1].astype(np.int64), 0, me.shape[0] - 1)
        # Lo que cae fuera de la persona de la hoja (la malla lleva tela donde la hoja muestra fondo: un hueco junto a un
        # manto), a mas de dos pixeles de la hoja, se pinta como lo que no se ve: el borde no se estira.
        fuera = ndimage.distance_transform_edt(~me)
        visto_e = hay & ~visto & (nore[..., 2] < -VISTA) & (pose_e[..., 2] <= zbe[re, ce] + 0.02 * metro) & \
            (fuera[re, ce] <= 2 * ESPALDA_AUMENTO)
        if num in ESPALDA_ZONA:
            visto_e &= ESPALDA_ZONA[num]((pose_e - loe) / (hie - loe), treg)
        _, (jy, jx) = ndimage.distance_transform_edt(~ndimage.binary_erosion(me, iterations=2), return_indices=True)
        color[visto_e] = kuwahara(ie, 2)[jy[re[visto_e], ce[visto_e]], jx[re[visto_e], ce[visto_e]]]
        # La nuca, comparada sobre la boca: el cuello de la ropa no cuenta como pelo.
        pelo_f = visto & cab & ~pielosa & ~cara_zona
        sobre_boca = pos[..., 1] > (nariz[1] if nariz is not None else hi[1]) - 0.05 * metro
        if (visto_e & cab & sobre_boca).sum() >= 20 and (pelo_f & sobre_boca).sum() >= 20:
            nuca = float(np.median(cKDTree(color[pelo_f & sobre_boca]).query(color[visto_e & cab & sobre_boca])[0]))
            if nuca > NUCA_AJENA:
                visto_e &= ~cab
        # La piel de atras (las manos, un brazo desnudo; la nuca, no), del tono de la de la cara, queda como en la hoja.
        piel_e = np.zeros_like(visto_e)
        if ref is not None:
            hp, sp, vp = tono(color / 255.0)
            piel_e = visto_e & np.isin(treg, (2, 3)) & zona_piel & (np.linalg.norm(color - ref, axis=-1) < 60.0) & \
                (np.abs((hp - hr + 180.0) % 360.0 - 180.0) < 10.0) & (np.abs(sp - sr) < 0.15) & (np.abs(vp - vr) < 0.3)
        # Lo demas, con la mediana de la ropa vista de frente en la misma region y el matiz de sus colores (en la cabeza,
        # los del pelo y el tocado, sin correr la mediana: de frente mezcla el turbante, el pelo y la barba, y de atras
        # suele ser una sola cosa). ChatGPT aclara u oscurece y tiñe de naranja, pero el dibujo de la espalda queda.
        for r_ in range(len(REGIONES)):
            dst = visto_e & ~piel_e & (treg == r_)
            src = pelo_f if r_ == 0 else visto & ~piel & (treg == r_)
            if dst.sum() >= 8 and src.sum() >= 24 and num not in ESPALDA_EXACTA:
                color[dst] = acercar(color[dst] if r_ == 0 else igualar(color[dst], color[src]), color[src], rng)
        for r_ in range(len(REGIONES)):
            dst, src = visto_e & (treg == r_), visto & (treg == r_)
            if not dst.any():
                continue
            if src.sum() < 8:
                src = visto
            _, k_ = cKDTree(color[src]).query(color[dst])
            rugoso[dst] = rugoso[src][k_]
        piel |= piel_e
    vistos = visto | visto_e | visto_p
    de = np.full((TEX, TEX, 2), -1, np.int64)
    de[vistos] = np.argwhere(vistos)
    for r_ in range(len(REGIONES)):
        dst = hay & ~vistos & (treg == r_)
        if not dst.any():
            continue
        src = vistos & (treg == r_)
        if r_ == 0:  # de frente, sin la cara ni la piel; lo visto de atras ya es nuca
            for quita in (pielosa | cara_zona, piel | cara_zona, piel):
                if (src & ~(quita & visto)).sum() >= 40:
                    src = src & ~(quita & visto)
                    break
        if src.sum() < 8:
            src = vistos
        k = min(2, int(src.sum()))
        _, idx = cKDTree(cilindro(pos[src], r_)).query(cilindro(pos[dst], r_, True), k=k)
        idx = idx.reshape(len(idx), -1)[np.arange(len(idx)), rng.integers(0, k, len(idx))]
        de[dst] = np.argwhere(src)[idx]
    sy, sx = de[hay][:, 0], de[hay][:, 1]
    color[hay], rugoso[hay], piel[hay] = color[sy, sx], rugoso[sy, sx], piel[sy, sx]
    # Las manos, del tono de la piel de la cara (en la imagen salen mas rosadas): su luz queda, con el matiz y la
    # saturacion de ref. En PIEL_DE_MANOS, ref ya es el de ellas.
    if ref is not None and num not in PIEL_DE_MANOS:
        m_ = hay & piel & manos
        color[m_] = np.clip((color[m_] @ GRIS)[:, None] + (ref - ref @ GRIS), 0.0, 255.0)
    # Lo pintado sin verse, sin motas: la mediana de sus vecinos de la misma carta (las cartas no se tocan).
    sint = hay & ~vistos
    vec = np.full((TEX + 2, TEX + 2, 3), np.nan)
    vec[1:-1, 1:-1][hay] = color[hay]
    color[sint] = np.nanmedian(np.stack([vec[dy:dy + TEX, dx:dx + TEX][sint] for dy in range(3) for dx in range(3)]),
                               axis=0)
    # 4. La paleta corta: el pixelado.
    C, lab = paleta(color[hay], COLORES, rng)
    color[hay] = C[lab]
    # 5. Las capas de color: la de cada texel, por su color, lo rugoso y su lugar; despues, por prendas (CAPA_K).
    h, s, v = tono(color / 255.0)
    metal = (s < 0.16) & (rugoso > 0.085) & (v > 0.2)
    pieles = ~metal & (rugoso > 0.07) & (s < 0.55) & ((h < 50) | (s < 0.2))
    cuero = (h > 12) & (h < 45) & (s > 0.25) & (s < 0.8) & (v < 0.55) & (rugoso <= 0.07)
    capa = np.full((TEX, TEX), CAPAS.index("ropa1"))
    capa[cuero], capa[pieles], capa[metal] = CAPAS.index("cuero"), CAPAS.index("pieles"), CAPAS.index("metal")
    if cab.any():
        nariz = nariz if nariz is not None else pos[cab][0]
        craneo = nariz + np.array([0.0, 0.02, -0.09]) * metro
        lejos = np.linalg.norm(pos - craneo, axis=-1) > 0.13 * metro
        arriba_cara = pos[..., 1] > nariz[1] - 0.03 * metro
        capa[cab & ~metal] = CAPAS.index("pelo")
        capa[cab & ~metal & lejos & arriba_cara] = CAPAS.index("tocado")
    capa[piel] = CAPAS.index("piel")
    capa = capas_por_prendas(capa, hay, pos, metro, color, cab, manos, num in PIEL_CUERPO)
    base = [np.median(color[hay & (capa == c)], axis=0).round().astype(int).tolist() if (hay & (capa == c)).sum() >= 30
            else None for c in range(len(CAPAS))]
    # 6. El margen de cada carta, con el color de su borde; afuera, el color medio.
    rgba = np.zeros((TEX, TEX, 4), np.uint8)
    rgba[..., :3] = np.median(color[hay], axis=0).astype(np.uint8)
    rgba[..., 3] = 255
    rgba[hay, :3] = np.clip(color[hay], 0, 255).astype(np.uint8)
    rgba[hay, 3] = 254 - capa[hay]
    for j, (x0, y0, huella) in enumerate(cajas):  # las huellas no se pisan: cada carta llena su margen con lo suyo
        caja = (slice(y0, y0 + huella.shape[0]), slice(x0, x0 + huella.shape[1]))
        propio = (cara[caja] >= 0) & (carta[np.maximum(cara[caja], 0)] == j)
        llenar = huella & ~propio
        if propio.any() and llenar.any():
            _, (jy, jx) = ndimage.distance_transform_edt(~propio, return_indices=True)
            sub = rgba[caja][jy, jx]
            rgba[caja][llenar] = sub[llenar]
    log("  textura %dx%d: %d cartas, %d%% del atlas, %d%% de frente, %d%% de espalda%s, %d%% pintado%s; %d vertices; "
        "capas %s" % (
            TEX, TEX, len(cajas), round(100 * hay.mean()), round(100 * visto.sum() / hay.sum()),
            round(100 * visto_e.sum() / hay.sum()), "" if not calce else " (calce %.2f a %.2f; nuca %s)" % (
                calce + ("-" if nuca is None else "%.0f%s" % (nuca, ", de los lados" if nuca > NUCA_AJENA else ""),)),
            round(100 * visto_p.sum() / hay.sum()), "" if calce_p is None else " (calce %.1e)" % calce_p,
            len(orig),
            " ".join("%s %d%%" % (CAPAS[c], round(100 * ((capa == c) & hay).sum() / hay.sum()))
                     for c in range(len(CAPAS)) if ((capa == c) & hay).any())))
    return (Image.fromarray(rgba, "RGBA"), d["v"][orig], fn, d["juntas"][orig], d["pesos"][orig], uv, base)


def normales(v, f):
    n = np.zeros_like(v)
    tri = v[f]
    fn = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    for kk in range(3):
        np.add.at(n, f[:, kk], fn)
    largo = np.linalg.norm(n, axis=1, keepdims=True)
    n[largo[:, 0] < 1e-12] = (0.0, 1.0, 0.0)  # los de una membrana sin area: una normal valida cualquiera
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def escribir_glb(d, tex, v, f, juntas, pesos, uv, nombre):
    """El GLB de la persona: la malla con sus indices, su UV y su textura (con el filtro al mas cercano: pixelada), la
    piel y el esqueleto del maniqui en el reposo de su clase. Sin clips: el juego le pone los de su clase."""
    import io
    import struct
    esq = d["esq"]
    buf = bytearray()
    views, accs = [], []

    def vista(b, target=None):
        while len(buf) % 4:
            buf.append(0)
        views.append({"buffer": 0, "byteOffset": len(buf), "byteLength": len(b), **({"target": target} if target else {})})
        buf.extend(b)
        return len(views) - 1

    def accesor(a, ctype, tipo, target=None, minmax=False):
        a = np.ascontiguousarray(a)
        dd = {"bufferView": vista(a.tobytes(), target), "componentType": ctype, "count": len(a), "type": tipo}
        if minmax:
            dd["min"], dd["max"] = a.min(axis=0).tolist(), a.max(axis=0).tolist()
        accs.append(dd)
        return len(accs) - 1

    attrs = {"POSITION": accesor(v.astype(np.float32), 5126, "VEC3", 34962, minmax=True),
             "NORMAL": accesor(normales(v, f).astype(np.float32), 5126, "VEC3", 34962),
             "TEXCOORD_0": accesor(uv.astype(np.float32), 5126, "VEC2", 34962),
             "JOINTS_0": accesor(juntas.astype(np.uint8), 5121, "VEC4", 34962),
             "WEIGHTS_0": accesor(pesos.astype(np.float32), 5126, "VEC4", 34962)}
    ind = accesor(f.reshape(-1, 1).astype(np.uint16), 5123, "SCALAR", 34963)
    png = io.BytesIO()
    tex.save(png, format="PNG", optimize=True)
    img = vista(png.getvalue())
    nodes = []
    for j, nd0 in enumerate(esq.nodes):
        nd = {"name": esq.names[j], "translation": [float(x) for x in d["TI"][j]], "rotation": [float(x) for x in d["RI"][j]]}
        if nd0.get("children"):
            nd["children"] = nd0["children"]
        nodes.append(nd)
    nodes.append({"name": nombre, "mesh": 0, "skin": 0})
    ibm = np.stack([np.linalg.inv(M).T.reshape(-1) for M in d["MI"]]).astype(np.float32)
    raiz = esq.idx["root"]
    doc = {"asset": {"version": "2.0", "generator": "tools/modelos/personajes.py"},
           "scene": 0, "scenes": [{"nodes": [raiz, len(nodes) - 1]}], "nodes": nodes,
           "meshes": [{"name": nombre, "primitives": [{"attributes": attrs, "indices": ind, "material": 0, "mode": 4}]}],
           "materials": [{"name": nombre, "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.0,
                                                                   "roughnessFactor": 1.0}}],
           "textures": [{"source": 0, "sampler": 0}], "samplers": [{"magFilter": 9728, "minFilter": 9728}],
           "images": [{"bufferView": img, "mimeType": "image/png"}],
           "skins": [{"joints": list(range(len(esq.nodes))), "skeleton": raiz,
                      "inverseBindMatrices": accesor(ibm, 5126, "MAT4")}],
           "accessors": accs, "bufferViews": views, "buffers": [{"byteLength": len(buf)}]}
    js = json.dumps(doc, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    while len(buf) % 4:
        buf.append(0)
    total = 12 + 8 + len(js) + 8 + len(buf)
    return struct.pack("<III", 0x46546C67, 2, total) + struct.pack("<II", len(js), 0x4E4F534A) + js + \
        struct.pack("<II", len(buf), 0x004E4942) + bytes(buf)


def posar(d, v, juntas, pesos, clase_rig, clip, t):
    """La persona en el cuadro t (s) del clip de su clase, como la va a mover el juego: cada hueso gira lo que gira el de
    la clase desde su reposo (en el mundo), y sus articulaciones siguen sus propios largos. La cadera se corre lo que la
    de la clase, a la escala de su altura."""
    import rigs
    rc = clase_rig
    c = rc.clips[clip]
    q = min(int(round(t * rigs.FPS)), len(c["t"]) - 1)
    W = rigs.fk(rigs.local_de(rc.bind, rc.padres), c["R"][q:q + 1], c["T"][q:q + 1], rc.padres, rc.cadera)[0]
    dG = W[:, :3, :3] @ np.transpose(rc.bind[:, :3, :3], (0, 2, 1))  # el giro de cada hueso desde el reposo
    PI = d["MI"][:, :3, 3]
    p = np.zeros_like(PI)
    cad = rc.cadera
    escala = PI[cad][1] / rc.bind[cad][1, 3]
    for b in range(len(PI)):  # los padres antes que los hijos (el orden de los huesos del maniqui)
        a = rc.padres[b]
        if a < 0:
            p[b] = PI[b]
        elif b == cad:
            p[b] = PI[b] + (W[b][:3, 3] - rc.bind[b][:3, 3]) * escala
        else:
            p[b] = p[a] + dG[a] @ (PI[b] - PI[a])
    out = np.zeros_like(v)
    for kk in range(4):
        jb = juntas[:, kk]
        out += pesos[:, kk:kk + 1] * (p[jb] + np.einsum("nij,nj->ni", dG[jb], v - PI[jb]))
    return out


GENTE = os.path.join(ROOT, "assets", "models", "personaje", "gente")
NOTA_GENTE = ("La persona #{n:02d} {origen}, con tools/modelos/personajes.py: la malla "
              "de Hunyuan3D tal cual ({tris} triangulos), el esqueleto del maniqui a su medida, sus pesos por partes y la "
              "textura pintada por partes desde su imagen y {de_atras}, con sus capas de color. Sin clips: el juego le pone "
              "los de personaje.base.{clase}. Sin equipo encima: la ropa es la de su malla.")
DE_ATRAS = {True: "su pintada (lo de frente, de ella; lo demas, de su malla pintada desde la misma imagen por Hunyuan3D-2 "
                  "Paint, con los tonos de la imagen)",
            False: "su espalda (lo de frente, de ella; lo de atras, de la hoja de espaldas con sus tonos; los costados, "
                   "con lo que se ve de cada region)"}
BASES = os.path.join(ROOT, "src", "sim", "gente_capas.inc")
SIN_CAPA = 0xFFFFFFFF


def fichas():
    """Lo que personas.json dice de cada persona ("01" a "68"): las de la ficha y las agregadas (agregar)."""
    return json.load(open(os.path.join(FUENTES, "personas.json")))


def origen_de(n):
    """De donde viene la persona n, para su nota del inventario: la ficha o, si se agrego, lo que diga su origen."""
    return fichas().get("%02d" % n, {}).get("origen", "de IMPORTED/CHARACTERS (docs/plan_personajes)")


def escribir_bases(bases):
    """src/sim/gente_capas.inc: el color medio de cada capa de cada persona (bases: numero -> lista de CAPAS con
    [r, g, b] o None), sobre el que el juego la tiñe. Las personas que no estan en bases quedan como estaban."""
    tabla = {}
    if os.path.exists(BASES):
        for linea in open(BASES, encoding="utf-8"):
            if linea.strip().startswith("/* "):
                tabla[int(linea.split("/* ")[1][:2])] = linea.rstrip("\n")
    for n, base in bases.items():
        valores = ", ".join("0x%06xu" % ((c[0] << 16) | (c[1] << 8) | c[2]) if c else "GENTE_SIN_CAPA" for c in base)
        tabla[n] = "    /* %02d */ { %s }," % (n, valores)
    vacia = "{ " + ", ".join(["GENTE_SIN_CAPA"] * len(CAPAS)) + " },"
    lineas = ["// Generado por tools/modelos/personajes.py armar: no editar a mano. El color medio de cada capa (CAPA_*) de",
              "// la textura de cada persona, 0xRRGGBB, o GENTE_SIN_CAPA si no la lleva: el juego la tiñe sobre el.",
              "static const unsigned GENTE_BASE[GENTE_MALLAS][GENTE_CAPAS] = {"]
    lineas += [tabla.get(n, "    /* %02d */ %s" % (n, vacia)) for n in range(1, len(fichas()) + 1)]
    lineas.append("};")
    escribir_entero(BASES, "\n".join(lineas) + "\n")


def escribir_entero(ruta, texto):
    """El archivo de una vez (a un temporal al lado y despues os.replace): quien lo lea a la par lo ve viejo o nuevo,
    nunca a medio escribir."""
    with open(ruta + ".tmp", "w", encoding="utf-8") as a:
        a.write(texto)
    os.replace(ruta + ".tmp", ruta)


@contextlib.contextmanager
def trabado():
    """Una traba de archivo (en la carpeta temporal del sistema): varias tandas de armar en paralelo escriben el
    inventario y las capas de a una. Sin fcntl (Windows), sin traba: una tanda por vez."""
    try:
        import fcntl
    except ImportError:
        yield
        return
    import tempfile
    with open(os.path.join(tempfile.gettempdir(), "personajes_armar.traba"), "w") as t:
        fcntl.flock(t, fcntl.LOCK_EX)
        try:
            yield
        finally:
            fcntl.flock(t, fcntl.LOCK_UN)


def registrar(tsv, fila, n, base):
    """La fila de la persona n en el inventario (en su lugar: despues de la ultima persona de numero menor, o de lo
    ultimo de personaje) y sus capas, releyendo los dos archivos con la traba puesta."""
    with trabado():
        filas = open(tsv, encoding="utf-8").read().split("\n")
        ids = [x.split("\t")[0] for x in filas]
        clave = fila.split("\t")[0]
        if clave in ids:
            filas[ids.index(clave)] = fila
        else:
            gente = [k for k, x in enumerate(ids) if x.startswith("personaje.gente.") and x < clave]
            todos = [k for k, x in enumerate(ids) if x.startswith("personaje.")]
            filas.insert((gente or todos)[-1] + 1, fila)
        escribir_entero(tsv, "\n".join(filas))
        escribir_bases({n: base})


def armar(nums, log=print):
    """Las personas nums, a assets/models/personaje/gente/pNN.glb, con su fila en el inventario (personaje.gente.pNN) y
    sus capas en src/sim/gente_capas.inc. Cada una se anota al terminarla, asi que se pueden armar varias tandas en
    paralelo; si una falla, sigue con las demas y al final dice cuales."""
    import traceback
    sys.path.insert(0, os.path.join(HERE, "..", "assets"))
    import inventario
    os.makedirs(GENTE, exist_ok=True)
    fallas = []
    for n in nums:
        try:
            d = armar_persona(n, log)
            tex, v, f, juntas, pesos, uv, base = textura(d, log)
        except Exception:
            log("#%02d fallo:\n%s" % (n, traceback.format_exc()))
            fallas.append(n)
            continue
        glb = os.path.join(GENTE, "p%02d.glb" % n)  # de una vez: si se corta, queda la de antes
        open(glb + ".tmp", "wb").write(escribir_glb(d, tex, v, f, juntas, pesos, uv, "p%02d" % n))
        os.replace(glb + ".tmp", glb)
        caja = v.max(0) - v.min(0)
        pintada = os.path.exists(os.path.join(PINTADAS, "p%02d.glb" % n))
        fila = "\t".join(["personaje.gente.p%02d" % n, "Persona #%02d" % n, "rig:humanoide,clips:clase,talla:comun",
                          "%gx%gx%g" % (round(caja[2], 2), round(caja[1], 2), round(caja[0], 2)), str(len(f)), "importado",
                          NOTA_GENTE.format(n=n, origen=origen_de(n), tris=len(f), clase=d["clase"],
                                            de_atras=DE_ATRAS[pintada])])
        registrar(inventario.TSV, fila, n, base)
    if fallas:
        raise SystemExit("fallaron: " + " ".join("#%02d" % n for n in fallas))
    log("Sigue: python3 tools/assets/inventario.py doc && python3 tools/assets/animaciones.py doc")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="orden", required=True)
    c = sub.add_parser("candidatas", help="la ficha de las 3 imagenes candidatas de cada malla")
    c.add_argument("base", help="la carpeta CHARACTERS (con IMAGES y MODELS)")
    c.add_argument("--salida", default=FICHAS)
    t = sub.add_parser("traer", help="las mallas y las imagenes elegidas, a arte/fuentes/personajes")
    t.add_argument("base", help="la carpeta CHARACTERS (con IMAGES y MODELS)")
    t.add_argument("--eleccion", default="", help="las que no son la A, como 34=C,51=B (el 29/11: todas A)")
    e = sub.add_parser("espaldas", help="las espaldas de las dos hojas del usuario, recortadas para cada persona")
    e.add_argument("base", help="la carpeta CHARACTERS (con IMAGES: el orden de las celdas)")
    e.add_argument("hojas", nargs=2, help="la hoja que empieza en 27_11/CL0278 y la que empieza en 27_11/CLE600")
    g = sub.add_parser("agregar", help="una persona que no es de la ficha (malla e imagen), a arte/fuentes/personajes")
    g.add_argument("numero", type=int, help="su numero (el 68: el remero)")
    g.add_argument("malla", help="la malla de Hunyuan3D (.glb, sin color)")
    g.add_argument("imagen", help="la imagen de la que salio (de frente, en pose T, sobre un croma)")
    g.add_argument("--origen", required=True, help="de donde viene, para personas.json")
    r = sub.add_parser("armar", help="las personas, a assets/models/personaje/gente con su fila en el inventario")
    r.add_argument("numeros", nargs="+", type=int, help="los numeros de la ficha (1 a 67) y el 68, el remero")
    a = ap.parse_args()
    if a.orden == "armar":
        armar(a.numeros)
        return 0
    if a.orden == "agregar":
        agregar(a.numero, a.malla, a.imagen, a.origen)
        return 0
    if a.orden == "candidatas":
        candidatas(a.base, a.salida)
    elif a.orden == "traer":
        eleccion = {int(k): v.strip().upper() for k, v in (p.split("=") for p in a.eleccion.split(",") if p.strip())}
        traer(a.base, eleccion)
    elif a.orden == "espaldas":
        espaldas(a.base, a.hojas)


if __name__ == "__main__":
    sys.exit(main())
