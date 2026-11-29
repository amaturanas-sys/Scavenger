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
se cuela) con su mascara (pNN_mascara.png). personas.json dice de donde salio cada una.
"""
import argparse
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


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="orden", required=True)
    c = sub.add_parser("candidatas", help="la ficha de las 3 imagenes candidatas de cada malla")
    c.add_argument("base", help="la carpeta CHARACTERS (con IMAGES y MODELS)")
    c.add_argument("--salida", default=FICHAS)
    t = sub.add_parser("traer", help="las mallas y las imagenes elegidas, a arte/fuentes/personajes")
    t.add_argument("base", help="la carpeta CHARACTERS (con IMAGES y MODELS)")
    t.add_argument("--eleccion", default="", help="las que no son la A, como 34=C,51=B (el 29/11: todas A)")
    a = ap.parse_args()
    if a.orden == "candidatas":
        candidatas(a.base, a.salida)
    elif a.orden == "traer":
        eleccion = {int(k): v.strip().upper() for k, v in (p.split("=") for p in a.eleccion.split(",") if p.strip())}
        traer(a.base, eleccion)


if __name__ == "__main__":
    sys.exit(main())
