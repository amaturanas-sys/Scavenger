#!/usr/bin/env python3
"""El protagonista por piezas: ocho mudas del mismo cuerpo, de mallas de Hunyuan3D, cada una cortada en cabeza, torso,
piernas y pies: el juego viste al jugador pieza por pieza con lo que lleva puesto (src/sim/mudas.h, en el mismo orden
que MUDAS). Las mallas:
  - la base, de arte/fuentes/protagonista_2 (protagonista_2.json), y la acolchada, de arte/fuentes/protagonista
    (protagonista.json);
  - las seis que paso el usuario el 30/12, de arte/fuentes/protagonista_3 (protagonista_3.json): la coraza de cuero
    sobre la tunica (la muda de cuero, con la cabeza del gorro de piel de la del torso desnudo), la de hierro, el torso
    desnudo, el peto de bronce sin mangas, la coraza sola y las laminas de hierro sobre el abrigo acolchado.

  python3 tools/modelos/protagonista.py armar         las ocho mudas cortadas en sus piezas (sus GLB)
  python3 tools/modelos/protagonista.py ver <png>     el esqueleto en cada malla y las ocho en unas poses (para mirar)
  python3 tools/modelos/protagonista.py ficha <png>   las combinaciones de piezas que el juego puede armar, de frente

1. Cada malla, con su esqueleto (personajes.armar_persona, como una persona mas: NUM). Se parte de las proporciones del
   cuerpo comun (plantilla) y de su escala por la altura del menton (escala_por_menton), y los brazos abiertos se miden a
   lo largo del brazo (pose_a).
2. Su textura, del albedo de su pintada de Hunyuan3D-2.1 Paint (hunyuan_albedo.py: el color de cada material, sin la luz
   del render y de todos sus lados; la cabeza, ademas, pintada de cerca: CABEZAS), al estilo del juego
   (textura_de_albedo): en bloques de 3 x 3 texeles y con una paleta corta. Es el flujo de la base texturizada que paso
   el usuario (arte/fuentes/protagonista_4). Una muda que aun no tiene su pintada, de sus imagenes (textura_de_imagenes).
3. Las ocho, al esqueleto de la base (al_esqueleto): cada vertice va con los huesos que lo mueven, del esqueleto de su
   malla al de la base, en el reposo (los brazos abajo, de frente a +X y en metros).
4. Cada una se corta en cabeza, torso, piernas y pies por tres planos (el cuello, la cintura y la rodilla: cortar),
   cada borde tapado (tapar); la cabeza de la base, ademas, sin su moño (con_mono: bajo un casco rigido no se ve). La
   muda de cuero junta piezas de dos mallas (PIEZAS_DE), cada una con su textura.
5. La base lleva los clips del cuerpo comun (clips_comunes: los mismos huesos y giros; solo cambian los largos), sin
   los de yacer; las otras siete, ninguno: el juego las mueve con la pose de la base (props_draw_worn).
"""
import argparse
import contextlib
import io
import itertools
import os
import sys
import tempfile

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import humanoide as H  # noqa: E402
import personajes as PJ  # noqa: E402
import rigs  # noqa: E402

FUENTES = os.path.join(ROOT, "arte", "fuentes", "protagonista")
FUENTES_2 = os.path.join(ROOT, "arte", "fuentes", "protagonista_2")
FUENTES_3 = os.path.join(ROOT, "arte", "fuentes", "protagonista_3")
# Las seis mallas que paso el usuario el 30/12 (protagonista_3.json): cada una con su imagen de frente sobre fondo negro
# (imagenes/<n>.jpg), salvo la de hierro, que sale de la figura de frente de su hoja de vistas.
NUEVAS = ("cuero", "hierro", "desnudo", "bronce", "coraza", "laminas")
MUDAS = ("base", "cuero", "acolchado", "hierro", "desnudo", "bronce", "coraza", "laminas")  # como Muda (src/sim/mudas.h)
# La carpeta de la malla de cada muda: la base, la de protagonista_2 (modelos/base.glb e imagenes/base.png, con el fondo
# transparente); la acolchada, la de protagonista (imagenes/acolchado.jpg con su _mascara.png); las demas, las de
# protagonista_3. Todas, con su pintada de Hunyuan3D-2.1 Paint (pintadas/<n>.glb; las CABEZAS, <n>_cabeza.glb).
ORIGEN = {"base": FUENTES_2, "acolchado": FUENTES, **{n: FUENTES_3 for n in NUEVAS}}
NUM = {n: 91 + k for k, n in enumerate(MUDAS)}  # como personas de personajes.py, despues de las 68
# Las hojas de vistas (protagonista_3/imagenes/hoja_<hoja>.jpg: la base, la de cuero, la acolchada y la de hierro) traen
# cinco figuras cada una, de izquierda a derecha: de frente, de tres cuartos, de perfil, de tres cuartos de atras y de
# espaldas, cada una de pie sobre un disco gris. Las cuatro mudas que la tienen se pintan tambien desde su figura de
# espaldas (para_pintar). Y en una muda sin su pintada (textura_de_imagenes), la espalda sale entera de la hoja de su muda
# o de la de la que mas se le parece (las de bronce y laminas, la acolchada; las del torso desnudo y la coraza sola, la de
# cuero), con el color de la imagen de frente de la muda de la hoja (calibrar, CALIBRAR).
VISTAS_HOJA = ("frente", "tres_cuartos", "perfil", "tres_cuartos_atras", "espalda")
ESPALDA = {"base": "base", "cuero": "cuero", "acolchado": "acolchado", "hierro": "hierro", "desnudo": "cuero",
           "bronce": "acolchado", "coraza": "cuero", "laminas": "acolchado"}
HOJA_MARGEN = 6  # px de fondo alrededor de cada figura recortada
HOJA_ALTO = 384  # px: la figura de espaldas (de unos 1100), como la lee personajes.textura (ESPALDA_AUMENTO la amplia)
# El ruedo de la tunica de la hoja de cuero y el del abrigo de la acolchada: de los pies (0) a lo mas alto (1), un poco
# bajo el de su figura de espaldas (0,375 y 0,361, donde la falda se abre en dos piernas). Bajo el, el pantalon y las
# botas, los de las mallas que no lo llevan.
RUEDO = {"cuero": 0.36, "acolchado": 0.34}
# Y lo de arriba del cinturon (de la coraza de la hoja de cuero, de las laminas de bronce de la acolchada), un poco sobre
# el borde de abajo del suyo (0,54 en las dos): bajo el, la falda de la tunica o del abrigo, que las mallas sin ellos no
# llevan.
CINTURA = 0.56
NEGRO_UMBRAL = 10  # niveles (de 255) sobre el negro del fondo desde los que un pixel es de la persona: con 16, la bota
# oscura del peto de bronce quedaba afuera
HUECO_MAX = 0.002  # los agujeros de la silueta que se rellenan: hasta esta parte de su caja (el pelo negro, una sombra);
# el hueco entre las piernas, mas grande, queda afuera
PARTE_MIN = 0.05  # las partes de la silueta que quedan, ademas de la mayor: desde esta parte de ella


def mascara_negra(a, umbral=NEGRO_UMBRAL):
    """La persona de una imagen sobre fondo negro (a: el arreglo RGB): lo que se aparta del color de su borde, la parte
    mas grande, con los agujeros chicos rellenos (HUECO_MAX)."""
    from scipy import ndimage
    borde = np.concatenate([a[:6].reshape(-1, 3), a[-6:].reshape(-1, 3), a[:, :6].reshape(-1, 3), a[:, -6:].reshape(-1, 3)])
    m = np.abs(a - np.median(borde, 0)).max(-1) > umbral
    return parte_mayor(ndimage.binary_opening(m, iterations=2))


def parte_mayor(m):
    """La parte mas grande de la mascara m y las que tienen al menos PARTE_MIN de ella (las piernas, bajo la sombra
    negra del ruedo de un abrigo, quedan sueltas), cerrada y con sus agujeros chicos (HUECO_MAX de su caja) rellenos."""
    from scipy import ndimage
    lab, _ = ndimage.label(m)
    tam = np.bincount(lab.ravel())[1:]
    m = ndimage.binary_closing(np.isin(lab, 1 + np.flatnonzero(tam >= PARTE_MIN * tam.max())), iterations=2)
    ys, xs = np.nonzero(m)
    hueco = ndimage.binary_fill_holes(m) & ~m
    lab, n = ndimage.label(hueco)
    if n:
        tam = ndimage.sum(np.ones_like(lab), lab, range(1, n + 1))
        chicos = [i + 1 for i, t in enumerate(tam) if t <= HUECO_MAX * (np.ptp(ys) + 1) * (np.ptp(xs) + 1)]
        m = m | np.isin(lab, chicos)
    return m


_FIGURAS = {}
CORTADA = {}  # (hoja, vista): los lados ("izq", "der") por los que el borde de la imagen corta la figura (figuras_de_hoja)


def figuras_de_hoja(nombre):
    """Las cinco figuras de la hoja de vistas de una muda (VISTAS_HOJA): {vista: (imagen RGB, mascara 'L')}, cada una
    recortada con HOJA_MARGEN de fondo alrededor. Los discos (lo ancho, gris y frio de abajo) separan las figuras: los
    brazos abiertos de la acolchada se tocan. Desde la fila donde el disco se ensancha, solo es de la persona lo tibio
    (las botas, la piel) o claro dentro del ancho de las piernas de justo encima: el disco brilla y refleja las botas.
    Los rotulos, debajo, tampoco son de ella."""
    if nombre in _FIGURAS:
        return _FIGURAS[nombre]
    from scipy import ndimage
    a = np.asarray(Image.open(os.path.join(FUENTES_3, "imagenes", "hoja_%s.jpg" % nombre)).convert("RGB"), float)
    alto, ancho = a.shape[:2]
    algo = a.max(-1) > NEGRO_UMBRAL + 2
    gris = (np.abs(a[..., 0] - a[..., 1]) < 14) & (a[..., 2] >= a[..., 0] - 8) & (a.max(-1) > 20) & (a.max(-1) < 110)
    banda = np.zeros_like(algo)
    banda[int(0.80 * alto):int(0.95 * alto)] = True
    lab, k = ndimage.label(ndimage.binary_opening(gris & banda, iterations=2))
    tam = ndimage.sum(np.ones_like(lab), lab, range(1, k + 1))
    centros = sorted(float(np.mean(np.nonzero(lab == i + 1)[1])) for i in np.argsort(-tam)[:len(VISTAS_HOJA)])
    bordes = [0] + [int(0.5 * (c0 + c1)) for c0, c1 in zip(centros, centros[1:])] + [ancho]
    filas = np.arange(alto)[:, None]
    out = {}
    for j, vista in enumerate(VISTAS_HOJA):
        x0, x1 = bordes[j], bordes[j + 1]
        sub, al = a[:, x0:x1], algo[:, x0:x1]
        w = al.sum(1).astype(float)
        fila_max = int(np.argmax(np.where(np.arange(alto) > 0.75 * alto, w, 0)))
        piernas = float(np.median(w[int(fila_max - 0.10 * alto):int(fila_max - 0.06 * alto)]))
        y_disco = fila_max
        while y_disco > 0.7 * alto and w[y_disco - 1] > 1.3 * piernas:
            y_disco -= 1
        xs_p = np.flatnonzero(al[y_disco - 6])
        tibio = (sub[..., 0] > sub[..., 2] + 6) | (sub.max(-1) > 140)
        if len(xs_p):
            tibio[:, :max(xs_p.min() - 10, 0)] = False
            tibio[:, xs_p.max() + 11:] = False
        m = al & ~((filas >= y_disco - 2) & ~tibio) & (filas < 0.93 * alto)
        m = parte_mayor(ndimage.binary_opening(m, iterations=1))
        ys, xs = np.nonzero(m)
        g = HOJA_MARGEN
        y0, y1 = max(ys.min() - g, 0), min(ys.max() + 1 + g, alto)
        c0, c1 = max(xs.min() - g, 0), min(xs.max() + 1 + g, x1 - x0)
        CORTADA[(nombre, vista)] = {lado for lado, si in (("izq", x0 == 0 and xs.min() < g),
                                                        ("der", x1 == ancho and xs.max() >= x1 - x0 - g)) if si}
        out[vista] = completar(sub[y0:y1, c0:c1], m[y0:y1, c0:c1])
    _FIGURAS[nombre] = out
    return out


def tronco(m):
    """El tronco de una figura (m, su mascara): la columna del medio del cuerpo y su ancho, las medianas del centro y
    del largo del tramo mas ancho de cada fila del torso (del 55 al 75 % de su alto, desde los pies), sin los brazos."""
    ys = np.flatnonzero(m.any(1))
    y0, y1 = ys.min(), ys.max()
    centros, anchos = [], []
    for y in range(int(y1 - 0.75 * (y1 - y0)), int(y1 - 0.55 * (y1 - y0))):
        d = np.diff(np.r_[0, m[y].astype(int), 0])
        a, b = np.flatnonzero(d == 1), np.flatnonzero(d == -1)
        if len(a):
            k = int(np.argmax(b - a))
            centros.append(0.5 * (a[k] + b[k]))
            anchos.append(float(b[k] - a[k]))
    return float(np.median(centros)), float(np.median(anchos))


def completar(a, m):
    """La figura (a: RGB, m: su mascara) con lo que le corta el borde de su franja: los brazos abiertos de la acolchada
    tocan los de la figura de al lado, y la mano izquierda de las de espaldas toca la de tres cuartos. Si la figura toca
    un costado y llega menos lejos del eje del cuerpo (tronco) que del otro, se agranda de ese lado y se llena
    con el otro, espejado sobre el eje (las figuras son casi simetricas), solo afuera de lo recortado. Con HOJA_MARGEN de
    fondo alrededor: (imagen RGB, mascara 'L')."""
    g = HOJA_MARGEN
    eje = tronco(m)[0]
    xs = np.flatnonzero(m.any(0))
    izq, der = eje - xs.min(), xs.max() - eje
    falta_izq = int(np.ceil(der - izq)) + g if m[:, :g].any() and der > izq else 0
    falta_der = int(np.ceil(izq - der)) + g if m[:, -g:].any() and izq > der else 0
    if falta_izq or falta_der:
        alto, ancho = m.shape
        A = np.zeros((alto, ancho + falta_izq + falta_der, 3))
        M = np.zeros((alto, A.shape[1]), bool)
        A[:, falta_izq:falta_izq + ancho], M[:, falta_izq:falta_izq + ancho] = a, m
        col = np.arange(A.shape[1])
        fuente = np.round(2.0 * (eje + falta_izq) - col).astype(int)
        nueva = ((col < falta_izq) | (col >= falta_izq + ancho)) & (fuente >= falta_izq) & (fuente < falta_izq + ancho)
        for c in np.flatnonzero(nueva):
            M[:, c] = M[:, fuente[c]]
            A[:, c] = A[:, fuente[c]]
        a, m = A, M
    return Image.fromarray(a.astype(np.uint8)), Image.fromarray((m * 255).astype(np.uint8))


def imagen_de_frente(n):
    """La imagen de frente de una malla nueva (NUEVAS) y su mascara: (imagen RGB, mascara 'L'). La de hierro, la figura
    de frente de su hoja de vistas (no hay otra de frente con los brazos abiertos como su malla)."""
    if n == "hierro":
        return figuras_de_hoja("hierro")["frente"]
    im = Image.open(os.path.join(FUENTES_3, "imagenes", n + ".jpg")).convert("RGB")
    return im, Image.fromarray((mascara_negra(np.asarray(im, float)) * 255).astype(np.uint8))
CUERPO_COMUN = os.path.join(ROOT, "assets", "models", "personaje", "base", "cuerpo_comun.glb")
PROTAGONISTA = os.path.join(ROOT, "assets", "models", "personaje", "narrativo", "protagonista.glb")
ESTATURA = 1.75  # m: la del inventario (personaje.narrativo.protagonista), sin el mono
CORONILLA = 0.935  # lo alto del craneo de la base, bajo el mono, en unidades de su malla (el suelo esta en -1)
SUELO = -1.0
TRIS_MUDA = 3000  # cada malla (10 000 triangulos), antes de armarla: con los cortes y sus tapas, en los 4000 del protagonista
IMAGEN_ALTO = 768  # px: las imagenes (2304 de alto), como las de la gente (unos 750): los filtros de textura son en pixeles


def imagen_y_mascara(n):
    """La imagen de una muda como la lee personajes.textura: (imagen RGB, mascara 'L'), la de su carpeta (ORIGEN). La de
    protagonista_2 es un PNG con el fondo transparente: la mascara es su alfa (>= 128) y el fondo lleva el color del
    pixel mas cercano de la persona (asi el borde no mezcla con el transparente). La de protagonista es su JPEG y su
    _mascara.png; las de protagonista_3, imagen_de_frente."""
    from scipy import ndimage
    carpeta = ORIGEN[n]
    if carpeta == FUENTES_3:
        return imagen_de_frente(n)
    ruta = os.path.join(carpeta, "imagenes", n + (".png" if carpeta == FUENTES_2 else ".jpg"))
    im = Image.open(ruta)
    if carpeta != FUENTES_2:
        return im.convert("RGB"), Image.open(os.path.join(carpeta, "imagenes", n + "_mascara.png")).convert("L")
    if im.mode != "RGBA":
        im = im.convert("RGBA")
    a = np.asarray(im)
    mm = a[..., 3] >= 128
    _, (iy, ix) = ndimage.distance_transform_edt(~mm, return_indices=True)
    return Image.fromarray(a[iy, ix, :3]), Image.fromarray((mm * 255).astype(np.uint8))


def para_pintar(n):
    """Con que se pinta la malla de una muda (tools/modelos/hunyuan_albedo.py, pintar): la malla, sus imagenes, la
    principal primero, y donde va la pintada. La principal es de la misma tanda que la de la referencia del usuario
    (protagonista_4: de tres cuartos, los brazos abiertos): la suya o, si su malla salio de otra peor (la acolchada, con
    un halo; la de hierro, de la figura chica de su hoja), la de tres cuartos. Las que tienen su hoja de vistas (ESPALDA),
    ademas, con su figura de espaldas: el pintor copia la espalda en vez de inventarla."""
    if n in ("acolchado", "hierro"):
        ruta = os.path.join(FUENTES_3, "imagenes", n + "_tres_cuartos.jpg")
    else:
        ruta = os.path.join(ORIGEN[n], "imagenes", n + (".png" if ORIGEN[n] == FUENTES_2 else ".jpg"))
    imagenes = [Image.open(ruta)]
    if ESPALDA[n] == n:
        imagenes.append(figuras_de_hoja(n)["espalda"][0])
    return dict(malla=os.path.join(ORIGEN[n], "modelos", n + ".glb"), imagenes=imagenes, salida=pintada(n))


def pintada(n):
    """El albedo de la malla de una muda (tools/modelos/hunyuan_albedo.py)."""
    return os.path.join(ORIGEN[n], "pintadas", n + ".glb")


# Las cabezas que el juego elige (ELEGIBLES; la de la muda de cuero es la del torso desnudo: PIEZAS_DE), pintadas ademas
# de cerca, cada una sola: en las vistas del cuerpo entero la cara mide unos 60 pixeles, y los ojos, la boca y la
# pintura salen borrosos. De cada una: la altura del corte en su malla (bajo el menton, que un gorro alto baja: en la de
# hierro, con parte del cuello de piel) y hasta donde llega el recorte en su imagen (de lo mas alto de la figura, 0, a
# los pies, 1). Los dos tienen que mostrar lo mismo: con la cara afuera del corte, el pintor la pone en el casco.
CABEZAS = {"base": (0.65, 0.20), "desnudo": (0.60, 0.20), "acolchado": (0.55, 0.25), "hierro": (0.50, 0.25)}
CABEZA_LADO = 0.31  # hasta donde de cada lado del eje, en las unidades de la malla (los hombros, a la altura del corte, no)


def pintada_cabeza(n):
    return pintada(n)[:-4] + "_cabeza.glb"


def para_pintar_cabeza(n):
    """Con que se pinta de cerca la cabeza de una muda (CABEZAS), como para_pintar: la malla ya cortada (v, f), la entera
    y, de su imagen y de la espalda de su hoja (la del torso desnudo, la de la de cuero: el mismo gorro), solo hasta donde
    llega el recorte (alto). Sin la nuca de la hoja, el pintor le ponia un brillo claro."""
    import hunyuan_albedo
    t = para_pintar(n)
    v, f = entera = hunyuan_albedo.leer_malla(t["malla"])
    c = v[f].mean(1)
    f = f[(c[:, 1] > CABEZAS[n][0]) & (np.abs(c[:, 0]) < CABEZA_LADO)]
    usados = np.unique(f)
    return dict(malla=(v[usados], np.searchsorted(usados, f)), entera=entera, salida=pintada_cabeza(n),
                alto=CABEZAS[n][1], imagenes=[t["imagenes"][0], figuras_de_hoja(ESPALDA[n])["espalda"][0]])


def espalda_de_hoja(hoja):
    """La figura de espaldas de una hoja (figuras_de_hoja) con el color de la imagen de frente de su muda (calibrar: la
    curva de la figura de frente de la hoja a esa imagen; la de hierro, que no tiene otra, tal cual), al alto HOJA_ALTO:
    (imagen RGB, mascara 'L')."""
    fig = figuras_de_hoja(hoja)
    (fe, me), (ee, mm) = fig["frente"], fig["espalda"]
    if hoja != "hierro":
        ref, rm = imagen_y_mascara(hoja)
        curva = calibrar(np.asarray(fe, float)[np.asarray(me) > 0], np.asarray(ref, float)[np.asarray(rm) > 0])
        ee = Image.fromarray(np.clip(curva(np.asarray(ee, float)), 0, 255).astype(np.uint8))
    tam = (round(ee.width * HOJA_ALTO / ee.height), HOJA_ALTO)
    return ee.resize(tam, Image.LANCZOS), mm.resize(tam, Image.BILINEAR).point(lambda x: 255 if x >= 128 else 0)


def zona(cabeza=False, torso=False, brazos=False, bajo=None, torso_sobre=0.0):
    """Donde pinta la espalda de una hoja que es de otra muda (personajes.ESPALDA_ZONA: p, el lugar en la caja de la
    malla, de 0 a 1, y la region de cada texel): las regiones que las dos tienen en comun (el torso, sobre la altura
    torso_sobre) y, de las piernas, lo que esta bajo la altura bajo (1, todas)."""
    R = PJ.REGIONES

    def z(p, region):
        out = np.zeros(region.shape, bool)
        for si, nombres in ((cabeza, ("cabeza",)), (torso, ("torso",)), (brazos, ("brazo_l", "brazo_r"))):
            if si:
                sobre = p[..., 1] > torso_sobre if nombres == ("torso",) else True
                out |= np.isin(region, [R.index(nm) for nm in nombres]) & sobre
        if bajo is not None:
            out |= np.isin(region, (R.index("pierna_l"), R.index("pierna_r"))) & (p[..., 1] < bajo)
        return out
    return z


# Lo que pinta la hoja de cada malla, si es de otra muda o la malla no es la de la hoja: la de cuero, todo menos la
# cabeza (la hoja lleva el gorro de piel; la malla, el moño); la acolchada, todo menos los brazos (en su hoja, uno sale
# del borde de la imagen y el otro lo tapa el de la figura de al lado); el torso desnudo, el gorro, el pantalon y las
# botas; la coraza sola, la coraza sobre el cinturon (CINTURA; sin los brazos: en la hoja van las mangas de la tunica),
# el pantalon y las botas; el peto de bronce, el gorro y las laminas de la espalda sobre el cinturon, el pantalon y las
# botas; las laminas de hierro, el pantalon y las botas (su gorro lleva pluma y su coraza es de hierro).
ZONAS = {"cuero": zona(torso=True, brazos=True, bajo=1.0),
         "acolchado": zona(cabeza=True, torso=True, bajo=1.0),
         "desnudo": zona(cabeza=True, bajo=RUEDO["cuero"]),
         "coraza": zona(torso=True, bajo=RUEDO["cuero"], torso_sobre=CINTURA),
         "bronce": zona(cabeza=True, torso=True, bajo=RUEDO["acolchado"], torso_sobre=CINTURA),
         "laminas": zona(bajo=RUEDO["acolchado"])}
AL_AIRE = ("base", "desnudo", "bronce", "coraza")  # con el cuerpo (o los brazos) al aire: personajes.PIEL_CUERPO


def calibrar(src, ref):
    """La curva que lleva los colores src (n, 3) a los de ref (m, 3), canal por canal y por sus percentiles: la hoja es mas
    clara en las sombras que las imagenes de frente (unos 20 niveles en el percentil 10)."""
    q = np.linspace(1.0, 99.0, 50)
    ps, pr = np.percentile(src, q, axis=0), np.percentile(ref, q, axis=0)
    return lambda c: np.stack([np.interp(c[..., k], ps[:, k], pr[:, k]) for k in range(3)], -1)


def decimar(v, f, tris):
    """La malla con tris triangulos a lo sumo (cuadricas, como lowres: normalizada y en vueltas si se frena)."""
    import fast_simplification
    for _ in range(16):
        if len(f) <= tris:
            break
        centro, tam = v.mean(0), float(np.linalg.norm(v.max(0) - v.min(0)))
        v2, f2 = fast_simplification.simplify((v - centro) / tam, f, target_reduction=1.0 - tris / len(f))
        if len(f2) >= len(f):
            break
        v, f = np.asarray(v2, float) * tam + centro, np.asarray(f2, np.int64)
    return v, f


@contextlib.contextmanager
def como_personas(log=print):
    """Las ocho mallas, como personas de personajes.py (NUM), en una carpeta temporal que personajes usa mientras dura:
    la malla, reducida (TRIS_MUDA). Y para las que aun no tienen su pintada, lo que pide textura_de_imagenes: la imagen y
    su mascara, al alto de las de la gente (IMAGEN_ALTO), y la espalda de su hoja de vistas (ESPALDA, espalda_de_hoja),
    exacta (personajes.ESPALDA_EXACTA), en lo que tiene en comun con la malla (ZONAS). Las que llevan el cuerpo al aire,
    con su piel (AL_AIRE: personajes.PIEL_CUERPO)."""
    import trimesh
    import patron
    with tempfile.TemporaryDirectory(prefix="protagonista_") as tmp:
        for sub in ("modelos", "imagenes", "pintadas"):
            os.makedirs(os.path.join(tmp, sub))
        espaldas = {}
        for n, k in NUM.items():
            malla = trimesh.load(os.path.join(ORIGEN[n], "modelos", n + ".glb"), force="mesh")
            v, f = decimar(np.asarray(malla.vertices, float), np.asarray(malla.faces, np.int64), TRIS_MUDA)
            log("%s: %d -> %d triangulos" % (n, len(malla.faces), len(f)))
            with open(os.path.join(tmp, "modelos", "p%02d.glb" % k), "wb") as fh:
                fh.write(patron.glb_mallas([(n, v, f)], "tools/modelos/protagonista.py"))
            if os.path.exists(pintada(n)):  # su textura sale entera del albedo (textura_de_albedo)
                continue
            log("%s: sin pintada (%s)" % (n, os.path.relpath(pintada(n), ROOT)))
            im, mm = imagen_y_mascara(n)
            tam = (round(im.width * IMAGEN_ALTO / im.height), IMAGEN_ALTO)
            im.resize(tam, Image.LANCZOS).save(os.path.join(tmp, "imagenes", "p%02d.jpg" % k), quality=95)
            mm.resize(tam, Image.NEAREST).save(os.path.join(tmp, "imagenes", "p%02d_mascara.png" % k))
            if ESPALDA[n] not in espaldas:
                espaldas[ESPALDA[n]] = espalda_de_hoja(ESPALDA[n])
            ee, me = espaldas[ESPALDA[n]]
            ee.save(os.path.join(tmp, "imagenes", "p%02d_espalda.png" % k))
            me.save(os.path.join(tmp, "imagenes", "p%02d_espalda_mascara.png" % k))
        antes = PJ.FUENTES, PJ.PINTADAS, PJ.PIEL_CUERPO, PJ.ESPALDA_EXACTA, PJ.ESPALDA_ZONA
        PJ.FUENTES, PJ.PINTADAS = tmp, os.path.join(tmp, "pintadas")
        PJ.PIEL_CUERPO = PJ.PIEL_CUERPO | {NUM[n] for n in AL_AIRE}
        PJ.ESPALDA_EXACTA = PJ.ESPALDA_EXACTA | set(NUM.values())
        PJ.ESPALDA_ZONA = {**PJ.ESPALDA_ZONA, **{NUM[n]: z for n, z in ZONAS.items()}}
        try:
            yield tmp
        finally:
            PJ.FUENTES, PJ.PINTADAS, PJ.PIEL_CUERPO, PJ.ESPALDA_EXACTA, PJ.ESPALDA_ZONA = antes


def plantilla():
    """De donde parte el esqueleto de cada malla: los huesos (las traslaciones) del cuerpo comun, que salen de las
    articulaciones de la malla riggeada de arte/fuentes/humanoide (humanoide.py), con los giros del primer cuadro de
    Idle_A del maniqui. Los del maniqui tienen un hombro y una cadera mas atras que los otros y las rodillas altas (al 40 %
    de la altura): en el protagonista, siempre cerca de la camara, se notaba."""
    esq = H.Esqueleto(PJ.ESQUELETO)
    _, R = esq.pose_inicial("Idle_A")
    cc = H.Esqueleto(CUERPO_COMUN)
    return np.array([cc.T[cc.idx[n]] for n in esq.names]), R


def leer_malla(n):
    import trimesh
    m = trimesh.load(os.path.join(ORIGEN[n], "modelos", n + ".glb"), force="mesh")
    return np.asarray(m.vertices, float), np.asarray(m.faces, np.int64)


def menton(v, f, entre=(0.5, 0.75), paso=0.005):
    """La altura del menton de una malla (+Y arriba, de frente a +Z, el medio en X = 0): donde el perfil de la cara, al
    subir del cuello, sale mas de golpe hacia adelante. entre: las alturas donde se busca."""
    ys = np.arange(entre[0], entre[1], paso)
    z = np.full(len(ys), -np.inf)
    for x0 in (-0.02, 0.0, 0.02):  # el perfil: lo mas adelante de tres cortes a lo largo
        d = v[f][:, :, 0] - x0
        for t in np.flatnonzero((d.min(1) < 0.0) & (d.max(1) > 0.0)):
            p = [v[f[t, a]] + (v[f[t, b]] - v[f[t, a]]) * d[t, a] / (d[t, a] - d[t, b]) for a, b in ((0, 1), (1, 2), (2, 0))
                 if d[t, a] * d[t, b] < 0.0]
            if len(p) == 2 and abs(p[1][1] - p[0][1]) > 1e-9:
                k = (ys - p[0][1]) / (p[1][1] - p[0][1])
                en = (k >= 0.0) & (k <= 1.0)
                z[en] = np.maximum(z[en], p[0][2] + k[en] * (p[1][2] - p[0][2]))
    n = int(round(0.02 / paso))
    k = int(np.argmax(np.nan_to_num(z[n:] - z[:-n], nan=-1.0, posinf=-1.0, neginf=-1.0)))
    return float(ys[k] + 0.5 * n * paso)


def escala_por_menton(n):
    """La escala del cuerpo de una malla respecto del de la base: Hunyuan3D lleva cada malla a la misma caja, y un gorro
    alto achica el cuerpo. La altura del menton la da: las hombreras y una piel sobre los hombros suben la silueta (con
    ella, el esqueleto de la muda de hierro salia un 9 % grande y su cuello, en los ojos), y la cara no."""
    return (menton(*leer_malla(n)) - SUELO) / (menton(*leer_malla("base")) - SUELO)


BRAZOS_PASO = 3.0  # grados: la busqueda del angulo de los brazos (brazos_como); despues, de a 1 cada uno
BRAZOS_ALTO = 400  # px: la silueta con la que se compara, de este alto


def brazos(d, ang):
    """La malla de d (v0, en sus unidades) con cada brazo bajado ang[lado] grados desde el hombro, en el plano de frente
    (XY): cada vertice, con lo que pesan en el los huesos de ese brazo (BRAZO; piel lineal: el hombro se dobla de a
    poco). Solo para proyectar la imagen y la hoja (personajes.textura: v0_frente, v0_espalda)."""
    esq, PT, v0 = d["esq"], d["PT"], d["v0"]
    i = esq.idx

    def J(nm):  # una articulacion de la pose de la malla, en sus unidades (como en personajes.textura)
        return (PT[i[nm]] - np.array([d["pel"][0], d["suelo"], d["pel"][2]])) / d["k"] + d["centro"]
    out = v0.copy()
    for lado in ("l", "r"):
        o, mano = J("upperarm_" + lado), J("hand_" + lado)
        a = np.arctan2(mano[0] - o[0], o[1] - mano[1])  # desde la vertical hacia abajo; positivo hacia +X
        phi = -np.sign(a) * np.radians(ang[lado])
        c, s_ = np.cos(phi), np.sin(phi)
        del_brazo = np.array([nm.startswith(BRAZO) and nm.endswith("_" + lado) for nm in esq.names])
        w = (d["pesos"] * del_brazo[d["juntas"]]).sum(1)
        q = v0[:, :2] - o[:2]
        giro = np.column_stack([q[:, 0] * c - q[:, 1] * s_, q[:, 0] * s_ + q[:, 1] * c]) + o[:2]
        out[:, :2] += w[:, None] * (giro - v0[:, :2])
    return out


def silueta(p2, f, forma):
    """Lo que cubren los triangulos f de los puntos p2 (en pixeles) en una imagen de forma (alto, ancho)."""
    im = Image.new("L", (forma[1], forma[0]), 0)
    dr = ImageDraw.Draw(im)
    for tri in p2[f]:
        dr.polygon([tuple(x) for x in tri], fill=255)
    return np.asarray(im) > 0


def brazos_como(d, mascara, espalda, cortada=False):
    """La malla de d con los brazos bajados para que su silueta calce con mascara (la de su imagen de frente o, con
    espalda, la de su hoja de espaldas, espejada), con la caja de la malla en la de la mascara, como la lleva
    personajes.textura: los dos brazos a la vez, de a BRAZOS_PASO grados, y despues cada uno, de a uno. Si la figura
    sale cortada por el borde de la hoja (cortada: los brazos de la acolchada, que ademas tapa el brazo de la figura de
    al lado), su caja no es la de la persona: la malla va a la escala de su alto, con la cadera en el eje del cuerpo de
    la figura (tronco), y el calce se mide solo en el cuerpo (hasta un ancho y medio de su tronco del eje), sin los
    brazos. Devuelve la malla (v0 movida), los grados de cada brazo, el calce (iou) de la malla
    tal cual y con los brazos bajados y, si la figura esta cortada, la caja de la persona entera en la mascara (x0, x1,
    y0, y1, en sus pixeles: personajes.textura, caja_espalda)."""
    k = BRAZOS_ALTO / mascara.height
    m = np.asarray(mascara.resize((round(mascara.width * k), BRAZOS_ALTO), Image.BILINEAR)) >= 128
    ys, xs = np.nonzero(m)
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    f = d["f"]
    eje, ancho = tronco(m)
    mira = np.ones(m.shape[1], bool)
    if cortada:  # solo el cuerpo: los brazos de la figura no son de fiar
        mira = np.abs(np.arange(m.shape[1]) - eje) <= 0.75 * ancho
    i = d["esq"].idx
    cadera = ((d["PT"][i["pelvis"]] - np.array([d["pel"][0], d["suelo"], d["pel"][2]])) / d["k"] + d["centro"])[0]

    def caja(v):  # la de la persona entera en la mascara: la de la mascara o, cortada, la de su alto y su eje
        lo, hi = v.min(0), v.max(0)
        if not cortada:
            return x0, x1, y0, y1
        s_ = (y1 - y0) / (hi[1] - lo[1])
        c0 = eje - ((hi[0] - cadera) if espalda else (cadera - lo[0])) * s_
        return c0, c0 + (hi[0] - lo[0]) * s_, y0, y1

    def calce(ang):
        v = brazos(d, ang)
        lo, hi = v.min(0), v.max(0)
        c0, c1, r0, r1 = caja(v)
        u = (hi[0] - v[:, 0]) if espalda else (v[:, 0] - lo[0])
        p2 = np.column_stack([c0 + u / (hi[0] - lo[0]) * (c1 - c0), r0 + (hi[1] - v[:, 1]) / (hi[1] - lo[1]) * (r1 - r0)])
        return PJ.iou(silueta(p2, f, m.shape)[:, mira], m[:, mira])
    tal_cual = calce({"l": 0.0, "r": 0.0})
    mejor, ang = tal_cual, {"l": 0.0, "r": 0.0}
    for g in np.arange(BRAZOS_PASO, 75.0, BRAZOS_PASO):
        c = calce({"l": g, "r": g})
        if c > mejor:
            mejor, ang = c, {"l": g, "r": g}
    for lado in ("l", "r"):
        base_g = ang[lado]
        for dg in (-3.0, -2.0, -1.0, 1.0, 2.0, 3.0):
            prueba = dict(ang, **{lado: max(base_g + dg, 0.0)})
            c = calce(prueba)
            if c > mejor:
                mejor, ang = c, prueba
    v = brazos(d, ang)
    return v, ang, (tal_cual, mejor), (tuple(float(c) / k for c in caja(v)) if cortada else None)


# ------------------------------------------------------------------ el estilo del juego
# El mundo del juego es de pixeles grandes y colores planos: cada bloque de ESTILO_BLOQUE x ESTILO_BLOQUE texeles de una
# carta va de un color (como una textura de 85 px, con el filtro al mas cercano), con una paleta corta, y la piel de
# todas las mudas es la de la base (las piezas de mudas distintas se juntan en el cuello, la cintura y la rodilla). Las
# mudas con su pintada lo hacen desde el albedo (textura_de_albedo). La textura de personajes.textura, en cambio, sale de
# renders con su luz (la de un estudio de foto) y con su ruido: estilo_juego, ademas, saca casi toda esa luz (la pone el
# juego) y alisa el ruido.
ESTILO_BLOQUE = 3  # texeles por lado de cada bloque de un color
ESTILO_COLORES = 24  # la paleta de cada muda
ESTILO_KUWAHARA = 3  # el radio del alisado (personajes.kuwahara): sin el ruido de la foto, con los bordes
ESTILO_SIGMA = 10.0  # texeles: lo que cambia mas despacio que esto en una carta es la luz del render
ESTILO_PLANO = 0.75  # la parte de esa luz que se va
ESTILO_DETALLE = 0.8  # la parte del detalle (lo que cambia mas rapido) que queda
ESTILO_LUZ = 1.2  # todo, mas claro: los renders son oscuros (fondo negro y luz de costado)
ESTILO_SATURACION = 1.1
ESTILO_PIEL = 0.6  # un color de la paleta es de piel si al menos esta parte de sus texeles es piel (la capa de textura)
ESTILO_PIEL_TONO = (30.0, 5.0, 8.0)  # y es claro y calido (L*, a* y b* minimos): no la pintura negra de los ojos
ESTILO_LIMPIAR = 5  # un bloque distinto de todos sus vecinos de la misma carta toma el color que tengan al menos 5 de 8


def cartas_del_atlas(uv, f, tam):
    """Los texeles de las cartas del atlas (los que cubre algun triangulo de la UV) y la carta de cada uno (1..n): las
    partes conexas. Devuelve (hay, carta, n)."""
    from scipy import ndimage
    hay = np.zeros((tam, tam), bool)
    for _, fil, col, _, _, _ in PJ.triangulos(uv[f] * tam, tam, tam):
        hay[fil, col] = True
    carta, n = ndimage.label(hay)
    return hay, carta, n


def limpiar_sueltos(by, bx, carta, idx):
    """Los colores (idx) de los bloques (su fila by, su columna bx y su carta), sin los sueltos: uno distinto de todos sus
    vecinos de la misma carta toma el color que tengan al menos ESTILO_LIMPIAR de los ocho. Devuelve (idx, cuantos)."""
    celda = {(int(a), int(b), int(c)): k for k, (a, b, c) in enumerate(zip(by, bx, carta))}
    nuevo, limpios = idx.copy(), 0
    for k in range(len(idx)):
        vec = [celda.get((int(by[k]) + dy, int(bx[k]) + dx, int(carta[k]))) for dy in (-1, 0, 1) for dx in (-1, 0, 1)
               if dy or dx]
        vec = [idx[w] for w in vec if w is not None]
        if len(vec) < ESTILO_LIMPIAR or idx[k] in vec:
            continue
        val, cnt = np.unique(vec, return_counts=True)
        if cnt.max() >= ESTILO_LIMPIAR:
            nuevo[k], limpios = val[cnt.argmax()], limpios + 1
    return nuevo, limpios


def estilo_juego(rgba, f, uv, piel=None, log=print):
    """La textura de una muda (rgba: la de personajes.textura, con el alfa de las capas: 254 menos la capa) al estilo
    del juego (ver arriba). piel: el color medio de la piel de la base (CIELAB) al que se lleva el de esta muda; None
    para la base. Devuelve (la imagen RGBA, opaca; el color medio de su piel, o None si no tiene)."""
    from scipy import ndimage
    rgba = np.asarray(rgba)
    tam = rgba.shape[0]
    hay, carta, n = cartas_del_atlas(uv, f, tam)
    capa = np.clip(254 - rgba[..., 3].astype(int), 0, len(PJ.CAPAS) - 1)
    es_piel = hay & (capa == PJ.CAPAS.index("piel"))
    c = PJ.kuwahara(rgba[..., :3].astype(float), ESTILO_KUWAHARA)
    # 1. La luz del render: lo que cambia despacio en cada carta y en cada capa (el promedio de la luz alrededor de cada
    #    texel, sin salir de su carta ni de su capa: el pelo negro junto a la frente no es sombra), en parte afuera, hacia
    #    la luz mediana de esa capa en esa carta (el cuero que salio piel por su color queda tan oscuro como es); el
    #    detalle queda.
    Y = np.maximum(c @ PJ.GRIS, 1.0)
    loc, G = Y.copy(), Y.copy()
    pad = int(3 * ESTILO_SIGMA) + 1
    for j, (sy, sx) in enumerate(ndimage.find_objects(carta), 1):
        caja = (slice(max(0, sy.start - pad), sy.stop + pad), slice(max(0, sx.start - pad), sx.stop + pad))
        cj = carta[caja] == j
        for k in np.unique(capa[caja][cj]):
            m = (cj & (capa[caja] == k)).astype(float)
            media = ndimage.gaussian_filter(Y[caja] * m, ESTILO_SIGMA) / np.maximum(
                ndimage.gaussian_filter(m, ESTILO_SIGMA), 1e-6)
            loc[caja][m > 0] = media[m > 0]
            G[caja][m > 0] = np.median(Y[caja][m > 0])
    Y2 = np.clip(G + (1.0 - ESTILO_PLANO) * (loc - G) + ESTILO_DETALLE * (Y - loc), 2.0, 255.0)
    c = np.clip(c * (Y2 / Y)[..., None], 0.0, 255.0)
    # 2. Los bloques: cada bloque de la grilla, en cada carta, con el color medio de sus texeles.
    B = ESTILO_BLOQUE
    ys, xs = np.nonzero(hay)
    gu, inv = np.unique(((ys // B) * (tam // B) + xs // B).astype(np.int64) * (n + 1) + carta[ys, xs],
                        return_inverse=True)
    inv = inv.ravel()
    peso = np.bincount(inv).astype(float)
    color = np.stack([np.bincount(inv, weights=c[ys, xs, k]) for k in range(3)], 1) / peso[:, None]
    piel_b = np.bincount(inv, weights=es_piel[ys, xs].astype(float)) / peso
    # 3. La paleta: k-medias en Lab de los bloques (cada uno, tantas veces como pesa, de una muestra), y cada color el
    #    promedio de los suyos.
    lab = PJ.lab_de(color)
    rng = np.random.default_rng(0)
    muestra = rng.choice(len(lab), min(6000, len(lab)), p=peso / peso.sum())
    pal, _ = PJ.paleta(lab[muestra], ESTILO_COLORES, rng)
    idx = np.argmin(((lab[:, None] - pal[None]) ** 2).sum(-1), 1)
    pal = np.array([np.average(lab[idx == q], axis=0, weights=peso[idx == q]) if (idx == q).any() else pal[q]
                    for q in range(len(pal))])
    # 4. Los bloques sueltos: uno distinto de todos sus vecinos de la misma carta, con el color de la mayoria.
    lado = tam // B
    idx, limpios = limpiar_sueltos((gu // (n + 1)) // lado, (gu // (n + 1)) % lado, gu % (n + 1), idx)
    # 5. La piel: los colores de la paleta que son de piel, corridos todos lo mismo hasta que su promedio sea el de la
    #    base (en Lab: mas o menos claros, el mismo tono).
    peso_q = np.bincount(idx, weights=peso, minlength=len(pal))
    piel_q = np.bincount(idx, weights=peso * piel_b, minlength=len(pal)) / np.maximum(peso_q, 1e-9)
    son = (piel_q >= ESTILO_PIEL) & np.all(pal >= np.array(ESTILO_PIEL_TONO), axis=1)
    media = np.average(pal[son], axis=0, weights=peso_q[son] * piel_q[son]) if son.any() else None
    if media is not None and piel is not None:
        pal[son] += np.asarray(piel) - media
        media = np.asarray(piel, float)
    # 6. Mas claro y algo mas vivo; afuera de las cartas, el color medio (las tapas de los cortes lo usan); el margen, el
    #    del texel de carta mas cercano.
    rgb = PJ.rgb_de_lab(pal) * ESTILO_LUZ
    gris = (rgb @ PJ.GRIS)[:, None]
    rgb = np.clip(np.round(gris + ESTILO_SATURACION * (rgb - gris)), 0, 255)
    out = np.zeros((tam, tam, 4), np.uint8)
    out[..., 3] = 255
    out[ys, xs, :3] = rgb[idx[inv]]
    out[~hay, :3] = np.median(out[hay, :3], axis=0).astype(np.uint8)
    d, (iy, ix) = ndimage.distance_transform_edt(~hay, return_indices=True)
    cerca = ~hay & (d <= 2)
    out[cerca, :3] = out[iy[cerca], ix[cerca], :3]
    log("  estilo del juego: %d bloques de %dx%d, %d colores, %d bloques sueltos limpiados, %d colores de piel%s" % (
        len(gu), B, B, len(np.unique(idx)), limpios, int(son.sum()),
        "" if media is None else " (L* %.0f)" % media[0]))
    return Image.fromarray(out, "RGBA"), (None if media is None else media.tolist())


# ------------------------------------------------------------------ del albedo a la textura del juego
# Cada malla lleva su pintada de Hunyuan3D-2.1 Paint (tools/modelos/hunyuan_albedo.py): su albedo, el color de cada
# material sin luz ni sombras, de todos sus lados y con mas detalle del que pide el juego. textura_de_albedo lo lleva a la
# textura de la muda, y todo sale de ahi (antes, cada texel salia de la foto, de la hoja de espaldas, de la pintada o de
# sus vecinos, segun de donde se viera, y las cuatro no eran del mismo color):
# 1. El albedo se lee en MUESTRAS x MUESTRAS puntos de cada texel del atlas, por su lugar en la superficie.
# 2. La paleta: ESTILO_COLORES colores por muda, CABEZA_COLORES de ellos para la cabeza, que lleva los suyos (la cara es
#    lo que mas se mira, y con una sola paleta la barba salia del beige de la faja). La piel de todas las mudas, la de la
#    base: las piezas de mudas distintas se juntan en el cuello, la cintura y la rodilla.
# 3. Cada bloque de ESTILO_BLOQUE x ESTILO_BLOQUE texeles de una carta, de un color de la paleta: el que mas lo llena, y no
#    el de su media, que en el borde de un cinturon no es ni el cuero ni la piel. Dentro de un mismo tono, si, la media: las
#    rendijas entre las laminas de una coraza la oscurecen, y se ven sus hileras (color_de_bloques).
# 4. Una cara que asi no sale como su albedo (el atlas la deja de canto o la tapa con otra, o un borde le cruza un bloque)
#    y de un solo color si, entera de ese color: el borde de un paño sigue los triangulos y no los bloques.
MUESTRAS = 4  # por lado de cada texel
CABEZA_COLORES = 9
PIEL_CARA = (25.0, 12.0, 20.0)  # L*, a* y croma minimos de la piel de la cara (sin la pintura de los ojos, el pelo, las pieles
# ni el metal)
PIEL_CERCA = (24.0, 15.0, 14.0)  # un color de la paleta es de piel si esta a menos de esto de la de la cara (L*, a*, b*)
PIEL_LEJOS = 12.0  # dos tonos a mas de esto (en L*, a* o b*) no son dos pieles: uno se midio en otra cosa
CAPA_AFUERA = 0.02  # en las unidades de la malla (casi 2 cm): de dos capas mas pegadas que esto, el color de la de afuera
CAPA_VECINAS = 32  # los triangulos de la pintada (de unos 2 cm) entre los que se busca lo mas cercano
PESO_TONO = np.array([0.7, 1.0, 1.0])  # al elegir un color (L*, a*, b*), el tono pesa mas que la luz: un gris claro va a un
# gris, y no a la piel, que es igual de clara
TONO = (35.0, 12.0)  # el mismo tono que un color de la paleta: a menos de esto de el en L* y en a* y b*
CARA_GANA = 2.0  # una cara va de un color si asi queda esto (CIELAB) mas cerca de su albedo que con su pedazo del atlas
CARA_POCO = 0.5  # y en la cabeza, solo las que tienen menos de esta parte de su lugar en el atlas: ahi se leen mejor los bloques


def lector_de_albedo(d, ruta):
    """Una funcion que da el albedo de una pintada (ruta) de la malla de la muda d, entera o un pedazo y sin reducir, en
    puntos de la malla: (la cara de cada uno, sus baricentricas) -> CIELAB (n, 3). La pintada va en las coordenadas de la
    malla (hunyuan_albedo.guardar). Cada punto toma el color de lo mas cercano de ella que mira para su lado, y de dos
    capas pegadas, el de la de afuera (hasta CAPA_AFUERA): la malla reducida se mete unos milimetros en la entera, y en
    un paño sobre un pantalon lo mas cercano era a ratos el pantalon."""
    from scipy.spatial import cKDTree
    P, F, UV, tx = PJ.glb_pintado(ruta)
    a, e1, e2 = P[F[:, 0]], P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]
    nt = np.cross(e1, e2)
    d11, d12, d22 = (e1 * e1).sum(1), (e1 * e2).sum(1), (e2 * e2).sum(1)
    den = np.maximum(d11 * d22 - d12 * d12, 1e-20)
    arbol = cKDTree(P[F].mean(1))
    tri = d["v0"][d["f"]]
    nf = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    nf /= np.maximum(np.linalg.norm(nf, axis=1, keepdims=True), 1e-12)

    def leer(cara, bar):
        out = np.zeros((len(cara), 3))
        for i in range(0, len(cara), 20000):
            c, n = cara[i:i + 20000], nf[cara[i:i + 20000], None]
            p = np.einsum("nk,nkc->nc", bar[i:i + 20000], tri[c])
            k = arbol.query(p, k=min(CAPA_VECINAS, len(F)))[1].reshape(len(p), -1)
            w = p[:, None] - a[k]  # lo mas cercano de cada triangulo vecino: sus baricentricas, sin salir de el
            w1, w2 = (w * e1[k]).sum(-1), (w * e2[k]).sum(-1)
            l2, l3 = (d22[k] * w1 - d12[k] * w2) / den[k], (d11[k] * w2 - d12[k] * w1) / den[k]
            lam = np.maximum(np.stack([1.0 - l2 - l3, l2, l3], -1), 0.0)
            lam /= np.maximum(lam.sum(-1, keepdims=True), 1e-12)
            o = lam[..., 1:2] * e1[k] + lam[..., 2:] * e2[k] - w  # de cada punto a el: lo de afuera y lo de costado
            fuera = (o * n).sum(-1)
            costado = np.maximum((o * o).sum(-1) - fuera * fuera, 0.0)
            lejos = np.sqrt(costado + np.minimum(fuera, 0.0) ** 2) - 0.05 * np.clip(fuera, 0.0, CAPA_AFUERA) + \
                10.0 * np.maximum(fuera - CAPA_AFUERA, 0.0) + 1e3 * ((nt[k] * n).sum(-1) <= 0.0)
            q, j = np.arange(len(p)), np.argmin(lejos, axis=1)
            out[i:i + 20000] = PJ.texel_de(tx, (lam[q, j][..., None] * UV[F[k[q, j]]]).sum(1))
        return PJ.lab_de(out)
    return leer


def piel_de_la_cara(d, reg, cara, bar, lab):
    """El tono de la piel de una muda (CIELAB), de su cara: la mediana de lo que en la boca, las mejillas y el menton
    tiene color de piel (PIEL_CARA). None si no se ve (un velo)."""
    metro = 1.0 / (d["s"] * d["k"])
    tri = d["v0"][d["f"]]
    q = np.einsum("nk,nkc->nc", bar, tri[cara])
    nz = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])[:, 2][cara]
    o = PJ.articulacion(d, "head")
    zona = (reg[cara] == 0) & (nz > 0.0) & (np.abs(q[:, 0] - o[0]) < 0.05 * metro) & \
        (q[:, 1] > o[1] - 0.02 * metro) & (q[:, 1] < o[1] + 0.08 * metro)
    c = lab[zona]
    c = c[(c[:, 0] > PIEL_CARA[0]) & (c[:, 1] > PIEL_CARA[1]) & (np.hypot(c[:, 1], c[:, 2]) > PIEL_CARA[2])]
    return np.median(c, axis=0) if len(c) >= 50 else None


def es_piel(lab, tono):
    """Que colores (CIELAB) son de piel: los que estan cerca (PIEL_CERCA) del tono de la de la cara."""
    return (np.abs(lab - np.asarray(tono)) < np.array(PIEL_CERCA)).all(-1)


def llevar_piel(lab, tono, otro):
    """Los colores lab, con los de piel (es_piel, segun el tono de su cara) corridos hasta el tono de otra cara. Si falta
    un tono, o estan a mas de PIEL_LEJOS, tal cual: con el tono medido en un casco, toda la coraza salia naranja."""
    if tono is None or otro is None or np.abs(np.asarray(otro) - tono).max() > PIEL_LEJOS:
        return lab
    out = lab.copy()
    out[es_piel(lab, tono)] += np.asarray(otro) - tono
    return out


def caras_de_cabeza(d, reg):
    """Que caras de la muda d van con la cabeza (su pintada de cerca, sus colores): las que mueve ella (reg: la region de
    cada una) y, de las que mueve el tronco, las que quedan sobre el corte del cuello (planos), como la solapa de un gorro.
    La piel de los hombros, que sube un poco del corte, no (HOMBRERA)."""
    t = d["v0"][d["f"]]
    n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    cuello, cabeza = PJ.articulacion(d, "neck_01"), PJ.articulacion(d, "head")
    m = (t.mean(1) - cuello) * (d["s"] * d["k"])  # en metros
    alto = m[:, 1] - CUELLO * (cabeza[1] - cuello[1]) * (d["s"] * d["k"])
    hombro = (np.abs(m[:, 0]) > HOMBRERA[0]) & (alto < HOMBRERA[1]) & (n[:, 1] > HOMBRERA[2] * np.linalg.norm(n, axis=1))
    return (reg == 0) | ((reg == 1) & (alto > 0.0) & ~hombro)


def lector_de_muda(d, reg, ruta):
    """El albedo de la muda d (como lector_de_albedo): el de su pintada (ruta) y, en la cabeza (caras_de_cabeza), el de la
    de cerca (CABEZAS), si la tiene, con su piel llevada a la del cuerpo: son dos pintadas, y se juntan en el cuello."""
    cuerpo, de_cerca = lector_de_albedo(d, ruta), ruta[:-4] + "_cabeza.glb"
    if not os.path.exists(de_cerca):
        return cuerpo
    cabeza = lector_de_albedo(d, de_cerca)
    piso = PJ.glb_pintado(de_cerca)[0][:, 1].min()
    alto, suya = d["v0"][d["f"]][..., 1], caras_de_cabeza(d, reg)
    k = np.flatnonzero(reg == 0)  # unos puntos de cada cara de la cabeza, para medir el tono de la piel en las dos
    b = np.array([[i + 1, j + 1, 7 - i - j] for i in range(7) for j in range(7 - i)], float) / 9.0
    c, b = np.repeat(k, len(b)), np.tile(b, (len(k), 1))
    del_cuerpo, de_la_cabeza = (piel_de_la_cara(d, reg, c, b, lector(c, b)) for lector in (cuerpo, cabeza))

    def leer(cara, bar):
        lab = cuerpo(cara, bar)
        s = np.flatnonzero(suya[cara] & ((bar * alto[cara]).sum(1) > piso))
        if len(s):
            lab[s] = llevar_piel(cabeza(cara[s], bar[s]), de_la_cabeza, del_cuerpo)
        return lab
    return leer


def color_de_bloques(bloque, color, lab, pal):
    """El color de la paleta pal de cada bloque. De cada muestra: su bloque, su color de la paleta y su CIELAB. En la
    cabeza (los primeros CABEZA_COLORES), el que mas lo llena: la boca y los ojos son de uno o dos bloques. En el cuerpo,
    el mas cercano a la media de lo que en el bloque es del mismo tono que ese (TONO)."""
    from scipy.spatial import cKDTree
    votos = np.zeros((bloque.max() + 1, len(pal)), np.int64)
    np.add.at(votos, (bloque, color), 1)
    out = votos.argmax(1)
    dif = lab - pal[out[bloque]]
    suyo = (np.abs(dif[:, 0]) < TONO[0]) & (np.hypot(dif[:, 1], dif[:, 2]) < TONO[1])
    n = np.bincount(bloque, weights=suyo)
    media = np.stack([np.bincount(bloque, weights=lab[:, k] * suyo) for k in range(3)], 1) / np.maximum(n, 1.0)[:, None]
    del_cuerpo = (out >= CABEZA_COLORES) & (n > 0)
    if del_cuerpo.any():
        out[del_cuerpo] = CABEZA_COLORES + cKDTree(pal[CABEZA_COLORES:] * PESO_TONO).query(media[del_cuerpo] * PESO_TONO)[1]
    return out


def caras_de_un_color(leer, tri, esq, puesto, pal, cabeza, poco):
    """Las caras que, con su pedazo del atlas, no salen como su albedo y de un solo color si (CARA_GANA mas cerca, en
    promedio, en quince puntos de cada una): las que el atlas deja de canto o tapa con otra, y las que un borde cruza por
    la mitad de un bloque. En la cabeza, solo las del primer caso (poco). leer: el albedo (lector_de_albedo); tri y esq:
    las esquinas de cada cara, en la malla y en la UV; puesto: el color de la paleta pal que va en cada texel (-1:
    ninguno); cabeza: que caras son de ella (lleva sus colores). Devuelve (las caras, el color de cada una)."""
    tam = len(puesto)
    b = np.array([[i + 1, j + 1, 7 - i - j] for i in range(5) for j in range(5 - i)], float) / 9.0
    caras = np.flatnonzero(np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1) > 1e-12)
    caras = caras[~cabeza[caras] | poco[caras]]
    lab = leer(np.repeat(caras, len(b)), np.tile(b, (len(caras), 1))).reshape(len(caras), len(b), 3)
    t = np.clip((np.einsum("bk,nkc->nbc", b, esq[caras]) * tam).astype(int), 0, tam - 1)
    q = puesto[t[..., 1], t[..., 0]]
    del_atlas = np.where(q >= 0, np.linalg.norm(lab - pal[q], axis=-1), np.inf).mean(1)
    hay = np.isin(np.arange(len(pal)), puesto)
    de_uno = np.full((len(caras), len(pal)), np.inf)
    for si in (True, False):
        k, c = cabeza[caras] == si, np.flatnonzero(hay & ((np.arange(len(pal)) < CABEZA_COLORES) == si))
        de_uno[np.ix_(k, c)] = np.linalg.norm(lab[k][:, :, None] - pal[c], axis=-1).mean(1)
    solas = de_uno.min(1) < del_atlas - CARA_GANA
    return caras[solas], de_uno[solas].argmin(1)


def textura_de_albedo(d, ruta, piel=None, log=print):
    """La textura de la muda d (armar_persona) desde su albedo (ruta: su pintada de Hunyuan3D-2.1 Paint), al estilo del
    juego (ver arriba). piel: el tono de la piel de la base (piel_de_la_cara) al que se lleva el de esta; None para la
    base. Devuelve (la imagen RGBA, opaca; v, f, juntas, pesos y uv de la malla con las costuras de su atlas; el tono de
    su piel)."""
    from scipy import ndimage
    from scipy.spatial import cKDTree
    tam, B, L = PJ.TEX, ESTILO_BLOQUE, PJ.TEX * MUESTRAS
    _, reg, _, (orig, uv, fn, carta, _) = PJ.despliegue(d)
    nc = int(carta.max()) + 1
    # 1. Las muestras: de que cara es cada una, y su albedo.
    quien, bari = np.full((L, L), -1, np.int64), np.zeros((L, L, 3))
    for t, fil, col, l1, l2, l3 in PJ.triangulos(uv[fn] * L, L, L):
        quien[fil, col], bari[fil, col] = t, np.stack([l1, l2, l3], -1)
    fil, col = np.nonzero(quien >= 0)
    cara, bar = quien[fil, col], bari[fil, col]
    leer = lector_de_muda(d, reg, ruta)
    lab = leer(cara, bar)
    # 2. Las dos paletas (los primeros CABEZA_COLORES colores, los de la cabeza), y la piel llevada a la de la base.
    rng = np.random.default_rng(0)
    pal, idx = np.zeros((ESTILO_COLORES, 3)), np.zeros(len(lab), np.int64)
    cabeza = caras_de_cabeza(d, reg)
    for sel, desde, hasta in ((cabeza[cara], 0, CABEZA_COLORES), (~cabeza[cara], CABEZA_COLORES, ESTILO_COLORES)):
        x = lab[sel] * PESO_TONO
        c, _ = PJ.paleta(x[rng.choice(len(x), min(12000, len(x)), replace=False)], hasta - desde, rng)
        for _ in range(2):  # cada color, la mediana de los suyos
            k = cKDTree(c).query(x)[1]
            c = np.array([np.median(x[k == q], axis=0) if (k == q).any() else c[q] for q in range(len(c))])
        pal[desde:hasta], idx[sel] = c / PESO_TONO, desde + cKDTree(c).query(x)[1]
    tono = piel_de_la_cara(d, reg, cara, bar, lab)
    final = llevar_piel(pal, tono, piel)
    # 3. Los bloques, sin los sueltos.
    lado = tam // B + 1
    clave = ((fil // (B * MUESTRAS)) * lado + col // (B * MUESTRAS)) * nc + carta[cara]
    gu, inv = np.unique(clave, return_inverse=True)
    inv = inv.ravel()
    bloque, limpios = limpiar_sueltos((gu // nc) // lado, (gu // nc) % lado, gu % nc, color_de_bloques(inv, idx, lab, pal))
    # La textura: cada texel, de la carta que mas lo cubre; el margen, el del texel de carta mas cercano; afuera, el color
    # medio (las tapas de los cortes lo usan).
    tx, cuantas = np.unique(((fil // MUESTRAS) * tam + col // MUESTRAS) * nc + carta[cara], return_counts=True)
    orden = np.lexsort((cuantas, tx // nc))
    tx = tx[orden][np.append(np.diff(tx[orden] // nc) > 0, True)]  # de cada texel, la ultima: la de mas muestras
    y, x = (tx // nc) // tam, (tx // nc) % tam
    puesto = np.full((tam, tam), -1, np.int64)  # el color de la paleta que va en cada texel
    puesto[y, x] = bloque[np.searchsorted(gu, ((y // B) * lado + x // B) * nc + tx % nc)]
    lejos, (iy, ix) = ndimage.distance_transform_edt(puesto < 0, return_indices=True)
    puesto = np.where(lejos <= 2, puesto[iy, ix], -1)
    rgb = np.clip(np.round(PJ.rgb_de_lab(final)), 0, 255).astype(np.uint8)
    out = np.full((tam, tam, 4), 255, np.uint8)
    out[..., :3] = rgb[puesto]
    out[puesto < 0, :3] = np.median(out[y, x, :3], axis=0).astype(np.uint8)
    # 4. Las caras que salen mejor de un color.
    tri, esq = d["v0"][d["f"]], uv[fn]
    e1, e2 = esq[:, 1] - esq[:, 0], esq[:, 2] - esq[:, 0]
    pide = 0.5 * np.abs(e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]) * L * L  # las muestras que caben en su lugar
    poco = np.bincount(cara, minlength=len(fn)) < CARA_POCO * pide + 1
    solas, color = caras_de_un_color(leer, tri, esq, puesto, pal, cabeza, poco)
    if len(solas):  # todas las de un color, al mismo texel (el de mas adentro de el): las vecinas comparten sus vertices
        nuevos, cual = np.unique(np.column_stack([orig[fn[solas]].ravel(), np.repeat(color, 3)]), axis=0, return_inverse=True)
        fn = fn.copy()
        fn[solas] = len(uv) + cual.reshape(-1, 3)
        orig = np.concatenate([orig, nuevos[:, 0]])
        texel = {k: np.unravel_index(ndimage.distance_transform_edt(np.pad(puesto == k, 1))[1:-1, 1:-1].argmax(), puesto.shape)
                 for k in np.unique(color)}
        uv = np.vstack([uv, [((texel[k][1] + 0.5) / tam, (texel[k][0] + 0.5) / tam) for k in nuevos[:, 1]]])
    dif = np.linalg.norm(lab - pal[bloque[inv]], axis=1)
    log("  del albedo: %d muestras, %d bloques de %dx%d, %d colores (%d sueltos limpiados), %d caras de un color; "
        "a %.1f de su albedo (CIELAB), %.1f %% a mas de 20; piel %s" % (
            len(lab), len(gu), B, B, len(np.unique(bloque)), limpios, len(solas), dif.mean(), 100 * (dif > 20).mean(),
            "-" if tono is None else "L* %.0f a* %.0f b* %.0f" % tuple(tono)))
    return (Image.fromarray(out, "RGBA"), d["v"][orig], fn, d["juntas"][orig], d["pesos"][orig], uv,
            None if tono is None else tono.tolist())


def textura_de_imagenes(d, n, tmp, piel=None, log=print):
    """La textura de una muda que aun no tiene su pintada (hunyuan_albedo.py pide unos 13 GB de memoria): la de
    personajes.textura, de su imagen de frente y, por atras, de la figura de espaldas de su hoja (en tmp:
    como_personas), con los brazos como en cada una (brazos_como), al estilo del juego (estilo_juego: opaca, el alfa de
    las capas de la gente no va en el protagonista). Devuelve lo mismo que textura_de_albedo."""
    ruta = os.path.join(tmp, "imagenes", "p%02d" % NUM[n])
    cortada = bool(CORTADA[(ESPALDA[n], "espalda")])
    d["v0_espalda"], ang, (c0, c1), caja = brazos_como(
        d, Image.open(ruta + "_espalda_mascara.png").convert("L"), True, cortada)
    if caja is not None:
        d["caja_espalda"] = caja
    log("  de espaldas%s: los brazos %.0f y %.0f grados abajo (calce %.3f a %.3f)" % (
        " (la hoja la corta: por su alto)" if cortada else "", ang["l"], ang["r"], c0, c1))
    if n == "hierro":  # su imagen de frente es la figura de su hoja: los brazos caidos
        d["v0_frente"], ang, (c0, c1), _ = brazos_como(d, Image.open(ruta + "_mascara.png").convert("L"), False)
        log("  de frente: los brazos %.0f y %.0f grados abajo (calce %.3f a %.3f)" % (ang["l"], ang["r"], c0, c1))
    tex, v, f, juntas, pesos, uv, _ = PJ.textura(d, log)
    tex, su_piel = estilo_juego(tex, f, uv, piel, log)
    return tex, v, f, juntas, pesos, uv, su_piel


def armar_mallas(log=print, pintar=False):
    """Cada malla con su esqueleto (personajes.armar_persona): {muda: el dict de armar_persona}. El hombro de cada una
    sale de la coronilla de la base y de su escala (escala_por_menton): las ocho son del mismo cuerpo. Con pintar, ademas
    su textura, en el dict: tex, y v, f, juntas, pesos y uv de la malla con las costuras de su atlas. Sale del albedo de
    su pintada (textura_de_albedo) o, si aun no la tiene, de sus imagenes (textura_de_imagenes); la piel, llevada a la de
    la base, que va primera."""
    T, R = plantilla()
    hombro = SUELO + PJ.HOMBRO_ESTATURA * (CORONILLA - SUELO)  # el borde de arriba de los hombros, en la base
    ds = {}
    piel = None  # la de la base (la primera): estilo_juego lleva a ella la de las demas
    with como_personas(log) as tmp:
        for n in MUDAS:
            e = escala_por_menton(n)
            log("%s: escala %.4f respecto de la base" % (n, e))
            ds[n] = PJ.armar_persona(NUM[n], log, hombro_malla=SUELO + (hombro - SUELO) * e, pose_a=True,
                                     plantilla=(T, R), estatura_m=ESTATURA)
            if pintar:
                d = ds[n]
                if os.path.exists(pintada(n)):
                    tex, v, f, juntas, pesos, uv, su_piel = textura_de_albedo(d, pintada(n), piel, log)
                else:
                    tex, v, f, juntas, pesos, uv, su_piel = textura_de_imagenes(d, n, tmp, piel, log)
                if n == "base":
                    piel = su_piel
                d["pintada"] = dict(tex=tex, v=v, f=f, juntas=juntas, pesos=pesos, uv=uv)
    return ds


def al_esqueleto(d, b, v=None, juntas=None, pesos=None):
    """Los vertices de la malla de d (en su reposo; o v, con sus juntas y pesos), llevados al esqueleto de b: cada uno,
    con los huesos que lo mueven, del reposo del esqueleto de su malla al del de b."""
    if v is None:
        v, juntas, pesos = d["v"], d["juntas"], d["pesos"]
    piel = b["MI"] @ np.linalg.inv(d["MI"])
    vh = np.column_stack([v, np.ones(len(v))])
    out = np.zeros_like(v)
    for kk in range(4):
        out += pesos[:, kk:kk + 1] * np.einsum("nij,nj->ni", piel[juntas[:, kk]], vh)[:, :3]
    return out


# ------------------------------------------------------------------ las piezas
PIEZAS = ("cabeza", "torso", "piernas", "pies")  # en este orden en cada GLB: el juego muestra cada una por su numero
CABEZA, TORSO, PIERNAS, PIES = range(4)
CUELLO = 0.55  # el corte del cuello: de su base (0) a la cabeza (1)
# Los huesos del brazo que cuelga junto a la cadera (no se corta en la cintura). La clavicula no: lo que mueve (el
# hombro, la base del cuello) se corta como el tronco, y el borde del cuello queda entero en el plano (tapar).
BRAZO = ("upperarm_", "lowerarm_", "hand_", "thumb_", "index_", "middle_", "ring_", "pinky_")
HOMBRERA = (0.07, 0.04, 0.5)  # una piel sobre los hombros: a mas de esto del eje del cuello (m), hasta esto sobre su corte
# (m) y mirando arriba al menos esto (la y de su normal)
SUELO_PIE = 0.12  # m: lo que llega hasta aca desde la rodilla es una pierna (el resto, el ruedo de un abrigo largo)
# Las piezas de una muda que salen de otra malla: la cabeza de la de cuero (el gorro de piel), de la del torso desnudo;
# su malla lleva el moño. Cada una, con la textura de la suya (el GLB lleva una por malla: hasta 256 px cada una).
PIEZAS_DE = {"cuero": {CABEZA: "desnudo"}}
# Las mudas de cada pieza que el juego elige (src/sim/mudas.c): la cabeza, las piernas y los pies, de las cuatro primeras;
# el torso, de las ocho. La ficha muestra esas combinaciones.
ELEGIBLES = (4, len(MUDAS), 4, 4)


def planos(b):
    """Las alturas de los cortes en el reposo del esqueleto de b (las mismas en las cuatro mudas): el cuello, entre su base
    y la cabeza (sobre el cuello de las ropas, bajo la mandibula); la cintura, en la cadera (bajo el cinturon: la tunica
    de la de cuero sigue en las piernas, como un faldon); la rodilla, bajo la rotula (la caña de las botas y las grebas,
    en los pies)."""
    i = H.Esqueleto(PJ.ESQUELETO).idx
    P = b["PI"]
    cuello = P[i["neck_01"]][1] + CUELLO * (P[i["head"]][1] - P[i["neck_01"]][1])
    return {"cuello": cuello, "cintura": P[i["pelvis"]][1] - 0.01,
            "rodilla": 0.5 * (P[i["calf_l"]][1] + P[i["calf_r"]][1]) - 0.05}


def grupos(juntas, pesos):
    """De cada vertice, la parte del hueso que mas lo mueve: 0 la cabeza, 1 el tronco y las piernas, 2 un brazo."""
    nombres = np.array(H.Esqueleto(PJ.ESQUELETO).names)
    dom = nombres[juntas[np.arange(len(juntas)), np.argmax(pesos, axis=1)]]
    return np.where(np.isin(dom, ("head", "head_leaf")), 0, np.where([n.startswith(BRAZO) for n in dom], 2, 1))


def mezclar_pesos(j1, w1, j2, w2, t):
    """Los pesos de un punto entre dos vertices (a t del primero): los de los dos, mezclados; los cuatro mayores."""
    out_j = np.zeros((len(t), 4), np.int64)
    out_w = np.zeros((len(t), 4))
    for k in range(len(t)):
        acum = {}
        for j, w in zip(j1[k], w1[k] * (1.0 - t[k])):
            acum[j] = acum.get(j, 0.0) + w
        for j, w in zip(j2[k], w2[k] * t[k]):
            acum[j] = acum.get(j, 0.0) + w
        mejores = sorted(acum.items(), key=lambda x: -x[1])[:4]
        for c, (j, w) in enumerate(mejores):
            out_j[k, c], out_w[k, c] = j, w
    return out_j, out_w / np.maximum(out_w.sum(1, keepdims=True), 1e-12)


def lugares(v):
    """El lugar de cada vertice: los repetidos en las costuras de la UV comparten el suyo."""
    _, lugar = np.unique(np.round(v, 6), axis=0, return_inverse=True)
    return np.asarray(lugar).ravel()


def vecinas(f, lugar):
    """Las caras que comparten una arista (con los vertices de un mismo lugar juntos), de a pares: (unas, otras)."""
    aristas = {}
    a_, c_ = [], []
    for k, tri in enumerate(lugar[f]):
        for u, w in ((tri[0], tri[1]), (tri[1], tri[2]), (tri[2], tri[0])):
            clave = (min(u, w), max(u, w))
            if clave in aristas:
                a_.append(aristas[clave])
                c_.append(k)
            else:
                aristas[clave] = k
    return np.array(a_, np.int64), np.array(c_, np.int64)


def componentes(f, lugar):
    """La componente conexa de cada cara (por las aristas, con los vertices de un mismo lugar juntos)."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    a, c = vecinas(f, lugar)
    return connected_components(coo_matrix((np.ones(len(a)), (a, c)), shape=(len(f), len(f))), directed=False)[1]


def partir(V, J, W, UV, brazo, f, y):
    """Corta en el plano y las caras f que lo cruzan (salvo las de un brazo: dos de sus vertices en brazo), con un vertice
    nuevo en cada arista cortada, compartido por las caras de los dos lados: su lugar en el plano, sus pesos (la mezcla
    de los de la arista, mezclar_pesos) y su UV. V, J, W, UV y brazo son listas (por vertice) y crecen. Lo que esta casi
    en el plano (0,1 mm) pasa al plano: sin astillas. Devuelve las caras y cuantas corto."""
    cerca = np.abs(np.array(V)[:, 1] - y) < 1e-4
    for k in np.flatnonzero(cerca):
        V[k] = np.array([V[k][0], y, V[k][2]])
    nuevos, F2, cortadas = {}, [], 0
    for tri in f:
        d = np.array([V[k][1] - y for k in tri])
        if sum(brazo[k] for k in tri) >= 2 or d.max() <= 0.0 or d.min() >= 0.0:
            F2.append(list(tri))
            continue
        cortadas += 1
        arriba, abajo = [], []
        for e in range(3):  # Sutherland-Hodgman: el poligono de cada lado, en el orden de la cara
            a, c = tri[e], tri[(e + 1) % 3]
            da, dc = d[e], d[(e + 1) % 3]
            if da >= 0.0:
                arriba.append(a)
            if da <= 0.0:
                abajo.append(a)
            if (da > 0.0 > dc) or (da < 0.0 < dc):
                clave = (min(a, c), max(a, c))
                if clave not in nuevos:
                    p, q = (a, c) if a < c else (c, a)
                    u = (y - V[p][1]) / (V[q][1] - V[p][1])
                    jj, ww = mezclar_pesos(np.array([J[p]]), np.array([W[p]]), np.array([J[q]]), np.array([W[q]]),
                                           np.array([u]))
                    V.append(np.array([V[p][0] + u * (V[q][0] - V[p][0]), y, V[p][2] + u * (V[q][2] - V[p][2])]))
                    J.append(jj[0])
                    W.append(ww[0])
                    UV.append(UV[p] + u * (UV[q] - UV[p]))
                    brazo.append(False)
                    nuevos[clave] = len(V) - 1
                arriba.append(nuevos[clave])
                abajo.append(nuevos[clave])
        for poli in (arriba, abajo):
            F2 += [[poli[0], poli[k], poli[k + 1]] for k in range(1, len(poli) - 1)]
    return np.array(F2, np.int64).reshape(-1, 3), cortadas


def con_mono(cabeza, y, uv_tapa):
    """La cabeza de la base y su moño, aparte: lo que esta sobre el plano y (el alto del craneo), con su tapa. Un casco
    rigido va sobre la cabeza sin el moño (el moño lo atravesaba): el juego no lo dibuja (src/sim/mudas.h, PIEZA_MONO)."""
    V, J, W, UV = list(cabeza["v"]), list(cabeza["juntas"]), list(cabeza["pesos"]), list(cabeza["uv"])
    f, _ = partir(V, J, W, UV, [False] * len(V), cabeza["f"], y)
    V, J, W, UV = np.array(V), np.array(J), np.array(W), np.array(UV)
    arriba = V[f][:, :, 1].mean(1) > y
    out = []
    for sel in (~arriba, arriba):
        fk = f[sel]
        usados = np.unique(fk)
        mapa = np.full(len(V), -1, np.int64)
        mapa[usados] = np.arange(len(usados))
        pz, _ = tapar(dict(v=V[usados], f=mapa[fk], juntas=J[usados], pesos=W[usados], uv=UV[usados]), y, uv_tapa)
        out.append(pz)
    return out


def cortar(b, malla, log=print, mono=None):
    """La malla de una muda (dict con v, f, juntas, pesos y uv, en el reposo del esqueleto de b) en sus cuatro piezas:
    [dict con v, f, juntas, pesos y uv].
    1. Lo que cruza un plano (planos: cuello, cintura y rodilla) se corta justo en el, con vertices nuevos que comparten
       los dos lados; los brazos no (cuelgan junto a la cadera: van enteros con el torso).
    2. Entre dos planos, cada trozo conexo va a su pieza: sobre el cuello, la cabeza (si la mueve la cabeza; el borde de
       un cuello alto o de una piel, con el torso); entre el cuello y la cintura, el torso, salvo lo que cuelga de la
       cabeza (la crin, las orejeras); entre la cintura y la rodilla, las piernas; bajo la rodilla, los pies (lo que
       llega al suelo) o las piernas (el ruedo de un abrigo largo).
    Asi el borde de una pieza de una muda es el de la vecina, en cada muda a la misma altura, y cada borde en un plano se
    tapa (tapar): la pieza se ve cerrada aunque la de al lado sea de otra muda. mono: el alto del plano del moño (solo la
    base): la quinta pieza (con_mono)."""
    v, f, juntas, pesos, uv = (np.asarray(malla[k]).copy() for k in ("v", "f", "juntas", "pesos", "uv"))
    t = v[f]
    f = f[np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) > 1e-12]  # sin las membranas
    grupo = grupos(juntas, pesos)
    pl = planos(b)
    alturas = (pl["cuello"], pl["cintura"], pl["rodilla"])
    V, J, W, UV = list(v), list(juntas), list(pesos), list(uv)
    brazo = list(grupo == 2)
    cortadas = 0
    for y in alturas:
        f, n = partir(V, J, W, UV, brazo, f, y)
        cortadas += n
    V, J, W, UV = np.array(V), np.array(J), np.array(W), np.array(UV)
    brazo = np.array(brazo)
    grupo = grupos(J, W)  # los nuevos, por sus pesos (la mezcla de los de su arista)
    # 2. Cada cara, a su pieza: los trozos conexos de cada zona (entre dos planos) y quien toca a quien en cada plano.
    yc = V[f][:, :, 1].mean(1)
    zona = np.searchsorted(-np.array(alturas), -yc, side="right")  # 0 sobre el cuello ... 3 bajo la rodilla
    pieza = np.full(len(f), -1, np.int64)
    pieza[brazo[f].sum(1) >= 2] = TORSO
    lugar = lugares(V)
    resto = np.flatnonzero(pieza < 0)
    # Una piel sobre los hombros sube un poco mas que el corte, y la reduccion la suelda al casco: lo que mueve el tronco,
    # a los costados del cuello, apenas sobre el corte y mirando arriba (el penacho y las orejeras cuelgan, y miran a los
    # lados), aparte: abajo va con el torso, de donde sale. Y las caras que quedan entre esas.
    t = V[f[resto]]
    n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    medio = t.mean(1) - b["PI"][H.Esqueleto(PJ.ESQUELETO).idx["neck_01"]]
    cerca = (zona[resto] == 0) & ((grupo[f[resto]] == 1).sum(1) >= 2) & (np.abs(medio[:, 2]) > HOMBRERA[0]) & \
        (t[..., 1].mean(1) < alturas[0] + HOMBRERA[1])
    aparte = cerca & (n[:, 1] > HOMBRERA[2] * np.linalg.norm(n, axis=1))
    unas, otras = vecinas(f[resto], lugar)
    for _ in range(2):
        lados = np.bincount(unas, aparte[otras], len(resto)) + np.bincount(otras, aparte[unas], len(resto))
        aparte |= cerca & (lados >= 2)
    comp = np.zeros(len(resto), np.int64)
    for si in (True, False):
        if (aparte == si).any():
            comp[aparte == si] = 2 * componentes(f[resto[aparte == si]], lugar) + si
    comp = np.unique(comp * 4 + zona[resto], return_inverse=True)[1].ravel()  # las componentes, dentro de cada zona
    nc = comp.max() + 1
    zona_c = np.zeros(nc, np.int64)
    zona_c[comp] = zona[resto]
    tam = np.bincount(comp, minlength=nc)
    vert_c = [np.unique(f[resto[comp == c]]) for c in range(nc)]
    en_plano = [set(lugar[vs][np.abs(V[vs, 1][:, None] - np.array(alturas)[None]).min(1) < 1e-6].tolist())
                for vs in vert_c]

    def tocan(c, d):  # dos trozos de zonas vecinas que comparten vertices en el plano entre ellas
        return bool(en_plano[c] & en_plano[d])

    def mayor(z):
        cs = np.flatnonzero(zona_c == z)
        return int(cs[np.argmax(tam[cs])]) if len(cs) else -1

    cabeza = max(np.flatnonzero(zona_c == 0), key=lambda c: V[vert_c[c], 1].max(), default=-1)  # lo mas alto: el craneo
    torso, piernas = mayor(1), mayor(2)
    asignada = np.full(nc, -1, np.int64)
    for c in range(nc):
        z = zona_c[c]
        if z == 0:  # sobre el cuello: la cabeza; el borde de un cuello alto que sube del torso, con el
            asignada[c] = TORSO if c != cabeza and torso >= 0 and tocan(c, torso) else CABEZA
        elif z == 1:  # lo que cuelga de la cabeza (la crin suelta, las orejeras), con la cabeza
            asignada[c] = CABEZA if c != torso and cabeza >= 0 and tocan(c, cabeza) else TORSO
        elif z == 2:
            asignada[c] = PIERNAS
        else:  # bajo la rodilla: lo que llega al suelo es una pierna; lo demas, el ruedo de un abrigo largo
            asignada[c] = PIES if V[vert_c[c], 1].min() < SUELO_PIE else PIERNAS
    pieza[resto] = asignada[comp]
    uv_tapa = hueco_del_atlas(uv, malla["f"])
    out = []
    bordes = {CABEZA: ("cuello",), TORSO: ("cuello", "cintura"), PIERNAS: ("cintura", "rodilla"), PIES: ("rodilla",)}
    for k, nombre in enumerate(PIEZAS):
        fk = f[pieza == k]
        usados = np.unique(fk)
        mapa = np.full(len(V), -1, np.int64)
        mapa[usados] = np.arange(len(usados))
        pz = dict(v=V[usados], f=mapa[fk], juntas=J[usados], pesos=W[usados], uv=UV[usados])
        for nombre_plano in bordes[k]:
            pz, _ = tapar(pz, pl[nombre_plano], uv_tapa)
        out.append(pz)
    if mono is not None:
        cabeza, moño = con_mono(out[CABEZA], mono, uv_tapa)
        out[CABEZA] = cabeza
        out.append(moño)
    log("  piezas: %s; %d caras cortadas en los planos" % (
        ", ".join("%s %d caras" % (nm, len(p["f"])) for nm, p in zip(PIEZAS + ("mono",), out)), cortadas))
    return out


def hueco_del_atlas(uv, f, tam=PJ.TEX):
    """La UV de un texel lejos de las cartas del atlas: ahi la textura tiene el color medio de la muda (personajes.textura
    llena con el lo que no es de ninguna carta). Las tapas van de ese color."""
    from scipy import ndimage
    lleno = np.zeros((tam, tam), bool)
    for t, fil, col, _, _, _ in PJ.triangulos((uv[f] * [tam, tam]), tam, tam):
        lleno[fil, col] = True
    d = ndimage.distance_transform_edt(~lleno)
    fil, col = np.unravel_index(np.argmax(d), d.shape)
    return np.array([(col + 0.5) / tam, (fil + 0.5) / tam])


def tapar(pieza, y, uv_tapa, eps=1e-6):
    """Tapa los bordes de la pieza en el plano y: cada lazo de aristas de borde con los dos extremos en el plano, con un
    abanico desde su centro, plano y del color de uv_tapa (vertices propios: su normal es la del plano). La cara de la
    tapa sigue el sentido de la pieza, asi que mira hacia afuera. Las costuras de la UV repiten vertices: el borde se
    busca por lugar, no por indice. Devuelve la pieza y cuantos lazos tapo."""
    v, f = pieza["v"], pieza["f"]
    _, lugar = np.unique(np.round(v, 6), axis=0, return_inverse=True)
    lugar = np.asarray(lugar).ravel()
    aristas = {}
    for tri in f:
        for a, c in ((tri[0], tri[1]), (tri[1], tri[2]), (tri[2], tri[0])):
            aristas[(lugar[a], lugar[c])] = (a, c)
    en_plano = np.abs(v[:, 1] - y) < eps
    siguiente = {}
    for (la, lc), (a, c) in aristas.items():
        if (lc, la) not in aristas and en_plano[a] and en_plano[c]:
            siguiente[la] = (lc, a, c)
    vistos, lazos = set(), []
    for inicio in list(siguiente):
        if inicio in vistos:
            continue
        lazo, l = [], inicio
        while l in siguiente and l not in vistos:
            vistos.add(l)
            lc, a, c = siguiente[l]
            lazo.append((a, c))
            l = lc
        if len(lazo) >= 3:
            lazos.append(lazo)
    if not lazos:
        return pieza, 0
    V, J, W, UV, F = [v], [pieza["juntas"]], [pieza["pesos"]], [pieza["uv"]], [f]
    n = len(v)
    for lazo in lazos:
        borde = [a for a, _ in lazo]
        centro = v[borde].mean(0)
        jj, ww = pieza["juntas"][borde[0]:borde[0] + 1], pieza["pesos"][borde[0]:borde[0] + 1]
        for k, a in enumerate(borde[1:], 2):  # el promedio de los pesos del borde
            jj, ww = mezclar_pesos(jj, ww, pieza["juntas"][a:a + 1], pieza["pesos"][a:a + 1], np.array([1.0 / k]))
        copia = {}
        for a in borde + [c for _, c in lazo]:
            if a not in copia:
                copia[a] = n + len(copia)
        orden = sorted(copia, key=copia.get)
        V += [v[orden], centro[None]]
        J += [pieza["juntas"][orden], jj]
        W += [pieza["pesos"][orden], ww]
        UV += [np.tile(uv_tapa, (len(orden) + 1, 1))]
        c0 = n + len(orden)
        F.append(np.array([[copia[c], copia[a], c0] for a, c in lazo], np.int64))
        n = c0 + 1
    return dict(v=np.concatenate(V), f=np.concatenate(F), juntas=np.concatenate(J), pesos=np.concatenate(W),
                uv=np.concatenate(UV)), len(lazos)


# ------------------------------------------------------------------ el GLB
def clips_comunes(escala):
    """Los clips del cuerpo comun (humanoide.py), tal cual (sus cuadros y su interpolacion), sin las posturas de los
    caidos (yacer_*, posturas.py: no son del jugador): [(nombre, [(hueso, camino, tiempos, valores, interpolacion)])]. La
    cadera se corre a la escala de la del protagonista (escala: la de su esqueleto respecto del cuerpo comun)."""
    esq = H.Esqueleto(CUERPO_COMUN)
    out = []
    for nombre, canales in esq.clips.items():
        if nombre.startswith("yacer_"):
            continue
        out.append((nombre, [(esq.names[nodo], camino, t, vals * escala if camino == "translation" else vals, interp)
                             for nodo, camino, t, vals, interp in canales]))
    return out


def escribir(b, piezas, tex, nombre, clips=None):
    """El GLB de una muda: sus piezas (una primitiva cada una, en el orden de PIEZAS: el juego muestra cada una por su
    numero), su textura (de punto, como la gente; o una lista, una por malla de donde salen sus piezas, y cada pieza
    con la suya en mat: un material por textura), el esqueleto del maniqui en el reposo del de b, con su piel, y los
    clips (clips_comunes) si los lleva: solo la base; las otras mudas se mueven con su pose."""
    texs = list(tex) if isinstance(tex, (list, tuple)) else [tex]
    import io
    import json
    import struct
    esq = H.Esqueleto(PJ.ESQUELETO)
    buf = bytearray()
    views, accs = [], []

    def vista(datos, target=None):
        while len(buf) % 4:
            buf.append(0)
        views.append({"buffer": 0, "byteOffset": len(buf), "byteLength": len(datos), **({"target": target} if target else {})})
        buf.extend(datos)
        return len(views) - 1

    def accesor(a, ctype, tipo, target=None, minmax=False):
        a = np.ascontiguousarray(a)
        d = {"bufferView": vista(a.tobytes(), target), "componentType": ctype, "count": len(a), "type": tipo}
        if minmax:
            d["min"], d["max"] = a.min(axis=0).tolist(), a.max(axis=0).tolist()
        accs.append(d)
        return len(accs) - 1

    prims = []
    for p in piezas:
        if not len(p["f"]):
            raise SystemExit("%s: una pieza sin caras" % nombre)
        attrs = {"POSITION": accesor(p["v"].astype(np.float32), 5126, "VEC3", 34962, minmax=True),
                 "NORMAL": accesor(PJ.normales(p["v"], p["f"]).astype(np.float32), 5126, "VEC3", 34962),
                 "TEXCOORD_0": accesor(p["uv"].astype(np.float32), 5126, "VEC2", 34962),
                 "JOINTS_0": accesor(p["juntas"].astype(np.uint8), 5121, "VEC4", 34962),
                 "WEIGHTS_0": accesor(p["pesos"].astype(np.float32), 5126, "VEC4", 34962)}
        prims.append({"attributes": attrs, "indices": accesor(p["f"].reshape(-1, 1).astype(np.uint16), 5123, "SCALAR", 34963),
                      "material": int(p.get("mat", 0)), "mode": 4})
    imgs = []
    for t in texs:
        png = io.BytesIO()
        t.save(png, format="PNG", optimize=True)
        imgs.append(vista(png.getvalue()))
    nodes = []
    for j, nd0 in enumerate(esq.nodes):
        nd = {"name": esq.names[j], "translation": [float(x) for x in b["TI"][j]], "rotation": [float(x) for x in b["RI"][j]]}
        if nd0.get("children"):
            nd["children"] = nd0["children"]
        nodes.append(nd)
    nodes.append({"name": nombre, "mesh": 0, "skin": 0})
    ibm = np.stack([np.linalg.inv(M).T.reshape(-1) for M in b["MI"]]).astype(np.float32)
    raiz = esq.idx["root"]
    anims, tiempos, valores = [], {}, {}
    for clip, canales in clips or ():
        samplers, channels = [], []
        for hueso, camino, t, vals, interp in canales:
            clave = t.astype(np.float32).tobytes()
            if clave not in tiempos:  # los tiempos, una vez por lista distinta (el GLB pesa menos)
                tiempos[clave] = accesor(t.astype(np.float32).reshape(-1, 1), 5126, "SCALAR", minmax=True)
            v32 = vals.astype(np.float32)
            clave_v = (camino, v32.tobytes())
            if clave_v not in valores:  # y los valores: los clips que salen del mismo (jinete_idle y jinete_paso, de _montar)
                valores[clave_v] = accesor(v32, 5126, "VEC4" if camino == "rotation" else "VEC3")
            samplers.append({"input": tiempos[clave], "interpolation": interp, "output": valores[clave_v]})
            channels.append({"sampler": len(samplers) - 1, "target": {"node": esq.idx[hueso], "path": camino}})
        anims.append({"name": clip, "samplers": samplers, "channels": channels})
    doc = {"asset": {"version": "2.0", "generator": "tools/modelos/protagonista.py"},
           "scene": 0, "scenes": [{"nodes": [raiz, len(nodes) - 1]}], "nodes": nodes,
           "meshes": [{"name": nombre, "primitives": prims}],
           "materials": [{"name": nombre if k == 0 else "%s_%d" % (nombre, k),
                          "pbrMetallicRoughness": {"baseColorTexture": {"index": k}, "metallicFactor": 0.0,
                                                   "roughnessFactor": 1.0}} for k in range(len(texs))],
           "textures": [{"source": k, "sampler": 0} for k in range(len(texs))],
           "samplers": [{"magFilter": 9728, "minFilter": 9728}],
           "images": [{"bufferView": img, "mimeType": "image/png"} for img in imgs],
           "skins": [{"joints": list(range(len(esq.nodes))), "skeleton": raiz,
                      "inverseBindMatrices": accesor(ibm, 5126, "MAT4")}],
           "accessors": accs, "bufferViews": views, "buffers": [{"byteLength": len(buf)}]}
    if anims:
        doc["animations"] = anims
    js = json.dumps(doc, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    while len(buf) % 4:
        buf.append(0)
    doc["buffers"][0]["byteLength"] = len(buf)
    js = json.dumps(doc, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    total = 12 + 8 + len(js) + 8 + len(buf)
    return struct.pack("<III", 0x46546C67, 2, total) + struct.pack("<II", len(js), 0x4E4F534A) + js + \
        struct.pack("<II", len(buf), 0x004E4942) + bytes(buf)


def clips_de(ruta=PROTAGONISTA):
    """Los clips de un cuerpo (rigs.leer): los giros de cada hueso y la traslacion de la cadera, cuadro por cuadro."""
    return rigs.leer(ruta)


def posar(b, v, juntas, pesos, rc, clip, t):
    """La malla v (en el reposo del esqueleto de b) en el cuadro t (s) del clip de rc: sus giros, en los huesos de b, y la
    cadera, a la escala de su altura."""
    c = rc.clips[clip]
    q = min(int(round(t * rigs.FPS)), len(c["t"]) - 1)
    L = rigs.local_de(b["MI"], rc.padres)
    escala = np.linalg.norm(L[rc.cadera][:3, 3]) / np.linalg.norm(rigs.local_de(rc.bind, rc.padres)[rc.cadera][:3, 3])
    W = rigs.fk(L, c["R"][q:q + 1], c["T"][q:q + 1] * escala, rc.padres, rc.cadera)[0]
    piel = W @ np.linalg.inv(b["MI"])
    vh = np.column_stack([v, np.ones(len(v))])
    out = np.zeros_like(v)
    for kk in range(4):
        out += pesos[:, kk:kk + 1] * np.einsum("nij,nj->ni", piel[juntas[:, kk]], vh)[:, :3]
    return out


FALDON_CERCA, FALDON_LEJOS = 0.10, 0.16  # m del eje del muslo: hasta aca es la pierna; desde aca, todo faldon
FALDON_ENTRE = (0.10, 0.25)  # de lado, del eje de una pierna (0) al de la otra (1): hasta 0.10, suyo; desde 0.25, del medio
FALDON_RODILLA = 0.10  # m bajo el corte de la rodilla: ahi ya no hay faldon (gemelos, caña de las botas, talones)


def faldones(b, v, juntas, pesos):
    """Lo que cuelga de la cintura entre las piernas, lejos de los muslos (el taparrabos, el faldon de la tunica, el medio
    de los abrigos largos): a medias con la cadera y con los dos muslos, mas con el del lado del que esta. Con los pesos
    de su lado nada mas (personajes.pesos_por_partes), el medio se rajaba al abrir las piernas (una estocada, el paso
    largo). Lo que esta cerca de un muslo (el pantalon, la pierna) queda como estaba; entre FALDON_CERCA y FALDON_LEJOS,
    se mezcla. Solo el medio (FALDON_ENTRE) y sobre la rodilla (FALDON_RODILLA): lo de adelante, atras o afuera de una
    pierna, aunque quede lejos de su eje (el muslo grueso, el pantalon ancho, los gemelos, el talon), sigue a su pierna.
    Con la distancia nada mas, eso iba a medias con la cadera y se estiraba en puntas al patear, correr o montar."""
    i = H.Esqueleto(PJ.ESQUELETO).idx
    P, pl = b["PI"], planos(b)
    def pierna(lado):  # del muslo a la punta del pie: los dedos, delante del tobillo, son de la pierna
        cadena = ("thigh_", "calf_", "foot_", "ball_", "ball_leaf_")
        return np.min([dist_segmento(v, P[i[a + lado]], P[i[c + lado]]) for a, c in zip(cadena, cadena[1:])], axis=0)
    def eje(lado):  # de lado (z), el eje de la pierna a la altura de cada vertice: del muslo a la rodilla y al tobillo
        a, k, t = P[i["thigh_" + lado]], P[i["calf_" + lado]], P[i["foot_" + lado]]
        y = v[:, 1]
        arriba = a[2] + np.clip((a[1] - y) / (a[1] - k[1]), 0.0, 1.0) * (k[2] - a[2])
        abajo = k[2] + np.clip((k[1] - y) / (k[1] - t[1]), 0.0, 1.0) * (t[2] - k[2])
        return np.where(y >= k[1], arriba, abajo)
    dl, dr = pierna("l"), pierna("r")
    cuelga = np.clip((np.minimum(dl, dr) - FALDON_CERCA) / (FALDON_LEJOS - FALDON_CERCA), 0.0, 1.0)
    zl, zr = eje("l"), eje("r")
    s = (v[:, 2] - zl) / (zr - zl)  # 0 en el eje de la pierna izquierda, 1 en el de la derecha
    cuelga *= np.clip((np.minimum(s, 1.0 - s) - FALDON_ENTRE[0]) / (FALDON_ENTRE[1] - FALDON_ENTRE[0]), 0.0, 1.0)
    cuelga *= np.clip((v[:, 1] - (pl["rodilla"] - FALDON_RODILLA)) / FALDON_RODILLA, 0.0, 1.0)
    cuelga[v[:, 1] >= pl["cintura"]] = 0.0
    nombres = np.array(H.Esqueleto(PJ.ESQUELETO).names)
    de_brazo = np.array([[n.startswith(BRAZO) for n in fila] for fila in nombres[juntas]])
    cuelga[(pesos * de_brazo).sum(1) > 0.05] = 0.0  # las manos cuelgan junto a la cadera: siguen al brazo
    sel = np.flatnonzero(cuelga > 0.0)
    lado = dr[sel] / np.maximum(dl[sel] + dr[sel], 1e-9)  # 1 junto al muslo izquierdo
    jf = np.tile([i["pelvis"], i["thigh_l"], i["thigh_r"], 0], (len(sel), 1))
    wf = np.column_stack([np.full(len(sel), 0.5), 0.5 * lado, 0.5 * (1.0 - lado), np.zeros(len(sel))])
    juntas, pesos = juntas.copy(), pesos.copy()
    jn, wn = mezclar_pesos(juntas[sel], pesos[sel], jf, wf, cuelga[sel])
    juntas[sel], pesos[sel] = jn, wn
    return juntas, pesos, len(sel)


def dist_segmento(p, a, c):
    ac = c - a
    t = np.clip(((p - a) @ ac) / max(ac @ ac, 1e-12), 0.0, 1.0)
    return np.linalg.norm(p - (a + t[:, None] * ac), axis=1)


MONO_BAJO = 0.005  # m bajo el alto del craneo: el corte del moño rodea la coronilla, no el moño


def alto_mono(v):
    """El plano del moño en el reposo de la base (v): el alto de su craneo (CORONILLA, en su malla, bajo el moño), a la
    escala de su reposo (de lo mas alto de la malla, la punta del moño, a la del reposo)."""
    raw, _ = leer_malla("base")
    return (CORONILLA - SUELO) * v[:, 1].max() / (raw[:, 1].max() - SUELO) - MONO_BAJO


def ruta_muda(muda):
    """El GLB de una muda: la base es el protagonista; las otras, personaje.narrativo.protagonista_<muda>."""
    return PROTAGONISTA if muda == "base" else PROTAGONISTA[:-4] + "_" + muda + ".glb"


def juntar(n, cortadas, texturas):
    """Las piezas de la muda n y sus texturas: las de su malla, salvo las que salen de otra (PIEZAS_DE), cada una con la
    textura de la suya (mat: el numero de su textura en la lista)."""
    de = PIEZAS_DE.get(n, {})
    fuentes = [n] + sorted(set(de.values()) - {n})
    piezas = [dict(cortadas[de.get(k, n)][k] if k in de else pz, mat=fuentes.index(de.get(k, n)))
              for k, pz in enumerate(cortadas[n])]
    return piezas, [texturas[m] for m in fuentes]


def armar(log=print):
    """Las ocho mudas: cada malla armada, pintada, al esqueleto de la base y cortada en sus piezas; cada muda, con sus
    piezas (las de su malla, o de otra: PIEZAS_DE, juntar), escrita (ruta_muda). La base lleva los clips. Devuelve
    {muda: (piezas, texturas)} y el dict de la base."""
    ds = armar_mallas(log, pintar=True)
    b = ds["base"]
    clips = clips_comunes(b["s"])
    cortadas = {}
    for n in MUDAS:
        pi = ds[n]["pintada"]
        v = pi["v"] if n == "base" else al_esqueleto(ds[n], b, pi["v"], pi["juntas"], pi["pesos"])
        juntas, pesos, nf = faldones(b, v, pi["juntas"], pi["pesos"])
        log("%s: %d vertices de faldon" % (n, nf))
        cortadas[n] = cortar(b, dict(pi, v=v, juntas=juntas, pesos=pesos), log, alto_mono(v) if n == "base" else None)
    out = {}
    for n in MUDAS:
        piezas, texs = juntar(n, cortadas, {m: ds[m]["pintada"]["tex"] for m in MUDAS})
        datos = escribir(b, piezas, texs, "protagonista" if n == "base" else "protagonista_" + n,
                         clips if n == "base" else None)
        with open(ruta_muda(n), "wb") as fh:
            fh.write(datos)
        log("  %s: %d triangulos, %d textura%s, %.0f KB" % (
            os.path.relpath(ruta_muda(n), ROOT), sum(len(p["f"]) for p in piezas), len(texs),
            "" if len(texs) == 1 else "s", len(datos) / 1024))
        out[n] = (piezas, texs)
    return out, b


# ------------------------------------------------------------------ para el equipo (tools/modelos/patron.py)
def cuerpo_patron(s_comun, log=print):
    """El protagonista como lo necesita patron.py para vestirlo y poner sus anclajes (lo que humanoide.armar deja en
    armar.ultimo para los otros cuerpos): la malla de la base en la pose de su ajuste (la A, en las medidas del
    esqueleto) con sus pesos, las matrices de esa pose (MT), el paso de ella al reposo (skin; s, a metros) y el esqueleto
    del GLB. Las medidas del esqueleto, las del cuerpo comun (s_comun: su escala a metros; las del protagonista parten de
    las del cuerpo comun en metros): patron.py lleva las prendas de un cuerpo a otro hueso por hueso, sin escalarlas. Y
    su GLB en reposo (lo que se dibuja): las cuatro piezas, sin el moño (los cascos no se calzan sobre el)."""
    import patron
    T, R = plantilla()
    with como_personas(log):
        e = 1.0
        hombro = SUELO + PJ.HOMBRO_ESTATURA * (CORONILLA - SUELO)
        d = PJ.armar_persona(NUM["base"], log, hombro_malla=SUELO + (hombro - SUELO) / e, pose_a=True, plantilla=(T, R),
                             estatura_m=ESTATURA)
    esq = d["esq"]

    def matriz(p, q):
        M = np.eye(4)
        M[:3, :3], M[:3, 3] = H.qmat(q), p
        return M
    k = d["s"] / s_comun  # de las medidas de su ajuste a las del cuerpo comun
    MT = [matriz(d["PT"][j] * k, d["QT"][j]) for j in range(len(esq.names))]
    MI = [matriz(d["PI"][j] / s_comun, d["QI"][j]) for j in range(len(esq.names))]
    u = dict(m=d["m"] * k, idx=d["f"], jf=d["juntas"], wf=d["pesos"], MT=MT,
             skin=[MI[j] @ np.linalg.inv(MT[j]) for j in range(len(MT))], s=s_comun, PT=d["PT"] * k, PI=d["PI"],
             TI=d["TI"], RI=d["RI"], ibm=[np.linalg.inv(M) for M in d["MI"]],
             names=list(esq.names), nodos=esq.nodes, root=esq.idx["root"])
    doc, bb = patron.leer(PROTAGONISTA)
    vs, fs, n = [], [], 0
    for pr in doc["meshes"][0]["primitives"][:len(PIEZAS)]:  # sin el moño
        v = patron.acc(doc, bb, pr["attributes"]["POSITION"]).astype(float)
        vs.append(v)
        fs.append(patron.acc(doc, bb, pr["indices"]).reshape(-1, 3).astype(np.int64) + n)
        n += len(v)
    return u, (np.concatenate(vs), np.concatenate(fs))


# ------------------------------------------------------------------ para mirar
def dibujo(v, f, eje, P=None, col=None, tam=360, caja=((-0.75, -0.05), (0.75, 1.95))):
    """La malla con luz plana (el reposo mira a +X): de frente, de lado (desde su izquierda) o de atras; P, articulaciones."""
    rot = {"frente": lambda p: np.c_[-p[:, 2], p[:, 1], p[:, 0]], "lado": lambda p: np.c_[p[:, 0], p[:, 1], -p[:, 2]],
           "atras": lambda p: np.c_[p[:, 2], p[:, 1], -p[:, 0]]}[eje]
    p = rot(v)
    lo, hi = np.array(caja[0]), np.array(caja[1])
    s = (tam - 10) / (hi - lo).max()

    def a2d(q):
        xy = (q[:, :2] - lo) * s + 5
        xy[:, 1] = tam - xy[:, 1]
        return xy
    xy = a2d(p)
    t = p[f]
    n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    luz = 0.5 + 0.5 * np.clip(np.abs(n @ np.array([0.3, 0.5, 0.8])), 0, 1)
    im = Image.new("RGB", (tam, tam), (60, 60, 60))
    dr = ImageDraw.Draw(im)
    for k in np.argsort(t[:, :, 2].mean(1)):
        c = (200, 200, 200) if col is None else col[k]
        dr.polygon([tuple(xy[i]) for i in f[k]], fill=tuple(int(x * luz[k]) for x in c))
    if P is not None:
        for q in a2d(rot(P)):
            dr.ellipse([q[0] - 2.5, q[1] - 2.5, q[0] + 2.5, q[1] + 2.5], fill=(255, 60, 40))
    return im


def ver(salida, log=print):
    ds = armar_mallas(log)
    b = ds["base"]
    rc = clips_de()
    filas = []
    # 1. Cada malla en su reposo con el esqueleto de la base, de frente y de lado.
    fila = Image.new("RGB", (360 * 2 * len(MUDAS), 360))
    vs = {}
    for k, n in enumerate(MUDAS):
        vs[n] = b["v"] if n == "base" else al_esqueleto(ds[n], b)
        fila.paste(dibujo(vs[n], ds[n]["f"], "frente", b["PI"]), (720 * k, 0))
        fila.paste(dibujo(vs[n], ds[n]["f"], "lado", b["PI"]), (720 * k + 360, 0))
    filas.append(fila)
    # 2. Las ocho en unas poses de los clips del protagonista.
    poses = (("caminar", 0.25), ("ataque_una_1", 0.35), ("agacharse_trabajar", 0.8), ("jinete_idle", 0.0),
             ("correr", 0.2), ("bloquear", 0.3), ("lanzar", 0.4), ("parry", 0.2))
    for n in MUDAS:
        d = ds[n]
        fila = Image.new("RGB", (360 * len(poses), 360))
        for k, (clip, t) in enumerate(poses):
            pv = posar(b, vs[n], d["juntas"], d["pesos"], rc, clip, t)
            fila.paste(dibujo(pv, d["f"], "lado" if k % 2 else "frente"), (360 * k, 0))
        filas.append(fila)
    ancho = max(f.width for f in filas)
    out = Image.new("RGB", (ancho, sum(f.height for f in filas)), (30, 30, 30))
    y = 0
    for f in filas:
        out.paste(f, (0, y))
        y += f.height
    out.save(salida)
    log("escrito %s" % salida)


def leer_mudas():
    """Las piezas de las ocho mudas como las dibuja el juego (sus GLB, ruta_muda): {muda: [(v, f, el color de cada
    cara: la textura de su material en el centro de su UV), ...]}, en el orden de PIEZAS (la base, con el moño al
    final)."""
    import patron
    out = {}
    for n in MUDAS:
        doc, bb = patron.leer(ruta_muda(n))
        imgs = []
        for im in doc["images"]:
            bv = doc["bufferViews"][im["bufferView"]]
            o = bv.get("byteOffset", 0)
            imgs.append(np.asarray(Image.open(io.BytesIO(bb[o:o + bv["byteLength"]])).convert("RGB"), float))
        piezas = []
        for pr in doc["meshes"][0]["primitives"]:
            mat = doc["materials"][pr.get("material", 0)]["pbrMetallicRoughness"]["baseColorTexture"]["index"]
            img = imgs[doc["textures"][mat]["source"]]
            h, w = img.shape[:2]
            a = pr["attributes"]
            v = patron.acc(doc, bb, a["POSITION"]).astype(float)
            f = patron.acc(doc, bb, pr["indices"]).reshape(-1, 3).astype(np.int64)
            uv = patron.acc(doc, bb, a["TEXCOORD_0"]).astype(float)[f].mean(1)
            col = img[np.clip((uv[:, 1] * h).astype(int), 0, h - 1), np.clip((uv[:, 0] * w).astype(int), 0, w - 1)]
            piezas.append((v, f, col))
        out[n] = piezas
    return out


def combinacion(mudas, eleccion):
    """Una combinacion de piezas en una sola malla: eleccion, la muda de la cabeza, el torso, las piernas y los pies
    (indices de MUDAS). Con la cabeza de la base, su moño (sin casco rigido: src/sim/mudas.c)."""
    elegidas = [mudas[MUDAS[m]][k] for k, m in enumerate(eleccion)]
    if eleccion[CABEZA] == 0:
        elegidas.append(mudas["base"][len(PIEZAS)])
    vs, fs, cs, n = [], [], [], 0
    for v, f, c in elegidas:
        vs.append(v)
        fs.append(f + n)
        cs.append(c)
        n += len(v)
    return np.concatenate(vs), np.concatenate(fs), np.concatenate(cs)


def ficha(salida, tam=120, log=print):
    """Las combinaciones que el juego puede armar (ELEGIBLES), de frente (de sus GLB: leer_mudas): en filas, la muda del
    torso y la de la cabeza; en columnas, la de las piernas y la de los pies."""
    mudas = leer_mudas()
    margen = 110
    filas = list(itertools.product(range(ELEGIBLES[TORSO]), range(ELEGIBLES[CABEZA])))
    cols = list(itertools.product(range(ELEGIBLES[PIERNAS]), range(ELEGIBLES[PIES])))
    out = Image.new("RGB", (margen + len(cols) * tam, margen + len(filas) * tam), (30, 30, 30))
    dr = ImageDraw.Draw(out)
    for j, (pi, pe) in enumerate(cols):
        dr.text((margen + j * tam + 6, 8), "piernas %s" % MUDAS[pi], fill=(220, 220, 220))
        dr.text((margen + j * tam + 6, 26), "pies %s" % MUDAS[pe], fill=(220, 220, 220))
    for i, (to, ca) in enumerate(filas):
        dr.text((6, margen + i * tam + tam // 2 - 18), "torso %s" % MUDAS[to], fill=(220, 220, 220))
        dr.text((6, margen + i * tam + tam // 2), "cabeza %s" % MUDAS[ca], fill=(220, 220, 220))
        for j, (pi, pe) in enumerate(cols):
            v, f, c = combinacion(mudas, (ca, to, pi, pe))
            out.paste(dibujo(v, f, "frente", col=c, tam=tam, caja=((-0.5, -0.03), (0.5, 1.83))),
                      (margen + j * tam, margen + i * tam))
    out.save(salida)
    log("escrito %s: %d combinaciones" % (salida, len(filas) * len(cols)))


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="orden", required=True)
    sub.add_parser("armar", help="las ocho mudas, cortadas en sus piezas, en assets/models/personaje/narrativo")
    v = sub.add_parser("ver", help="el esqueleto en cada malla y unas poses")
    v.add_argument("png")
    fi = sub.add_parser("ficha", help="las combinaciones de piezas que arma el juego, de sus GLB")
    fi.add_argument("png")
    a = ap.parse_args()
    if a.orden == "armar":
        armar()
    elif a.orden == "ver":
        ver(a.png)
    elif a.orden == "ficha":
        ficha(a.png)


if __name__ == "__main__":
    main()
