#!/usr/bin/env python3
"""El protagonista por piezas: cuatro mallas de Hunyuan3D del mismo cuerpo, en pose A: la base y la muda de cuero, de
arte/fuentes/protagonista_2 (protagonista_2.json; las nuevas, que paso el usuario el 29/12 para mejorar el diseno), y
la acolchada y la de hierro, de arte/fuentes/protagonista (protagonista.json). Las cuatro se arman con un solo esqueleto
y se cortan en cabeza, torso, piernas y pies: el juego viste al jugador pieza por pieza con lo que lleva puesto.

  python3 tools/modelos/protagonista.py armar         las cuatro mudas cortadas en sus piezas (sus GLB)
  python3 tools/modelos/protagonista.py ver <png>     el esqueleto en cada malla y las cuatro en unas poses (para mirar)
  python3 tools/modelos/protagonista.py ficha <png>   las 256 combinaciones de piezas, de frente (de los GLB)

1. Cada malla, con su esqueleto (personajes.armar_persona, como una persona mas: NUM). Se parte de las proporciones del
   cuerpo comun (plantilla) y de su escala por las manos (escala_por_manos), y los brazos caidos se miden a lo largo del
   brazo (pose_a).
2. Las cuatro, al esqueleto de la base (al_esqueleto): cada vertice va con los huesos que lo mueven, del esqueleto de su
   malla al de la base, en el reposo (los brazos abajo, de frente a +X y en metros).
3. Las cuatro se cortan en cabeza, torso, piernas y pies por tres planos (el cuello, la cintura y la rodilla: cortar),
   cada borde tapado (tapar); la cabeza de la base, ademas, sin su moño (con_mono: bajo un casco rigido no se ve).
4. La base lleva los clips del cuerpo comun (clips_comunes: los mismos huesos y giros; solo cambian los largos), sin
   los de yacer; las otras tres, ninguno: el juego las mueve con la pose de la base (props_draw_worn).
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
MUDAS = ("base", "cuero", "acolchado", "hierro")
# La carpeta de cada muda: la base y la de cuero, las de protagonista_2 (modelos/<n>.glb e imagenes/<n>.png, con el fondo
# transparente); la acolchada y la de hierro, las de protagonista (imagenes/<n>.jpg con su _mascara.png). Las cuatro, con
# su pintada de Hunyuan3D-2 Paint (pintadas/<n>.glb).
ORIGEN = {"base": FUENTES_2, "cuero": FUENTES_2, "acolchado": FUENTES, "hierro": FUENTES}
NUM = {"base": 91, "cuero": 92, "acolchado": 93, "hierro": 94}  # como personas de personajes.py, despues de las 68
# La hoja de vistas del usuario (protagonista_2/imagenes/hoja_vistas.webp, de 1344 x 756): las cuatro mudas de frente, de
# perfil, de espaldas y de tres cuartos. Su variante 1 es la muda de cuero vieja, con la tunica de mangas cortas (la de
# arte/fuentes/protagonista). La caja (x0, y0, x1, y1) de las figuras que se usan: la espalda pinta la de su muda
# (personajes.textura, 2b, sobre la pintada) y el frente lleva el color de la hoja al de su imagen (calibrar).
HOJA = os.path.join(FUENTES_2, "imagenes", "hoja_vistas.webp")
HOJA_CAJAS = {"base": {"frente": (48, 93, 213, 364), "espalda": (331, 93, 491, 364)},
              "cuero": {"frente": (699, 93, 865, 364), "espalda": (994, 93, 1129, 364)},
              "acolchado": {"frente": (48, 445, 213, 718), "espalda": (331, 445, 491, 718)},
              "hierro": {"frente": (699, 445, 866, 718), "espalda": (992, 445, 1128, 718)}}
HOJA_FONDO = 22  # distancia de color (RGB) al fondo de la hoja desde la que un pixel es de la persona
HOJA_MARGEN = 6  # px de fondo alrededor de cada figura recortada
# El frente con el que se calibra cada figura: la imagen de su muda, salvo la de cuero, cuya figura es la muda vieja: se
# calibra con la imagen de esa, y su espalda solo pinta lo que las dos tienen en comun (zona_cuero).
HOJA_CALIBRAR = {"cuero": os.path.join(FUENTES, "imagenes", "cuero.jpg")}
CUERO_RUEDO = 0.36  # bajo el ruedo de la tunica de la figura de cuero, de los pies (0) a lo alto del gorro (1)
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
    _mascara.png."""
    from scipy import ndimage
    carpeta = ORIGEN[n]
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


def figura_de_la_hoja(n, vista):
    """La figura de una muda en la hoja (HOJA_CAJAS), con HOJA_MARGEN de fondo alrededor: (imagen RGB, mascara 'L'). La
    mascara, dentro de su caja (afuera estan las lineas de la hoja): lo que se aparta del fondo (el color de los bordes de
    la hoja) mas de HOJA_FONDO, la parte mas grande y sin agujeros."""
    from scipy import ndimage
    hoja = np.asarray(Image.open(HOJA).convert("RGB"), float)
    borde = np.concatenate([hoja[:5].reshape(-1, 3), hoja[-5:].reshape(-1, 3), hoja[:, :5].reshape(-1, 3),
                            hoja[:, -5:].reshape(-1, 3)])
    x0, y0, x1, y1 = HOJA_CAJAS[n][vista]
    m = np.linalg.norm(hoja[y0:y1, x0:x1] - np.median(borde, 0), axis=-1) > HOJA_FONDO
    lab, k = ndimage.label(ndimage.binary_closing(m, iterations=1))
    if k:
        m = ndimage.binary_fill_holes(lab == 1 + int(np.argmax(np.bincount(lab.ravel())[1:])))
    g = HOJA_MARGEN
    mm = np.zeros((y1 - y0 + 2 * g, x1 - x0 + 2 * g), bool)
    mm[g:-g, g:-g] = m
    im = hoja[y0 - g:y1 + g, x0 - g:x1 + g].astype(np.uint8)
    return Image.fromarray(im), Image.fromarray((mm * 255).astype(np.uint8))


def calibrar(src, ref):
    """La curva que lleva los colores src (n, 3) a los de ref (m, 3), canal por canal y por sus percentiles: la hoja es mas
    clara en las sombras que las imagenes de frente (unos 20 niveles en el percentil 10)."""
    q = np.linspace(1.0, 99.0, 50)
    ps, pr = np.percentile(src, q, axis=0), np.percentile(ref, q, axis=0)
    return lambda c: np.stack([np.interp(c[..., k], ps[:, k], pr[:, k]) for k in range(3)], -1)


def espalda_de_la_hoja(n):
    """La espalda de una muda, de la hoja, con el color de su imagen de frente (la curva de la figura de frente de la hoja
    a esa imagen, calibrar; la de cuero, a la de la muda vieja, HOJA_CALIBRAR): (imagen RGB, mascara 'L')."""
    fe, me = figura_de_la_hoja(n, "frente")
    ee, mm = figura_de_la_hoja(n, "espalda")
    if n in HOJA_CALIBRAR:
        ref = Image.open(HOJA_CALIBRAR[n]).convert("RGB")
        rm = Image.open(HOJA_CALIBRAR[n][:-4] + "_mascara.png").convert("L")
    else:
        ref, rm = imagen_y_mascara(n)
    curva = calibrar(np.asarray(fe, float)[np.asarray(me) > 0], np.asarray(ref, float)[np.asarray(rm) > 0])
    return Image.fromarray(np.clip(curva(np.asarray(ee, float)), 0, 255).astype(np.uint8)), mm


def zona_cuero(p, region):
    """Donde la espalda de la hoja pinta la muda de cuero (personajes.ESPALDA_ZONA; p, el lugar en la caja de la malla,
    de 0 a 1): la cabeza (el gorro de piel y el moño) y las piernas bajo el ruedo de la tunica de la figura (el pantalon y
    las botas). El chaleco sin mangas y los brazos desnudos de la muda no estan en la figura."""
    piernas = (region == PJ.REGIONES.index("pierna_l")) | (region == PJ.REGIONES.index("pierna_r"))
    return (region == PJ.REGIONES.index("cabeza")) | (piernas & (p[..., 1] < CUERO_RUEDO))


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
    """Las cuatro mallas, como personas de personajes.py (NUM), en una carpeta temporal que personajes usa mientras dura:
    la malla, reducida (TRIS_MUDA); la imagen y su mascara, al alto de las de la gente (IMAGEN_ALTO); la pintada, tal
    cual (personajes la calza por su caja); y la espalda de la hoja de vistas (espalda_de_la_hoja), exacta: va sobre la
    pintada (personajes.ESPALDA_EXACTA; la de cuero, en zona_cuero). La base lleva el cuerpo al aire (PIEL_CUERPO)."""
    import trimesh
    import patron
    with tempfile.TemporaryDirectory(prefix="protagonista_") as tmp:
        for sub in ("modelos", "imagenes", "pintadas"):
            os.makedirs(os.path.join(tmp, sub))
        for n, k in NUM.items():
            me = trimesh.load(os.path.join(ORIGEN[n], "modelos", n + ".glb"), force="mesh")
            v, f = decimar(np.asarray(me.vertices, float), np.asarray(me.faces, np.int64), TRIS_MUDA)
            log("%s: %d -> %d triangulos" % (n, len(me.faces), len(f)))
            with open(os.path.join(tmp, "modelos", "p%02d.glb" % k), "wb") as fh:
                fh.write(patron.glb_mallas([(n, v, f)], "tools/modelos/protagonista.py"))
            im, mm = imagen_y_mascara(n)
            tam = (round(im.width * IMAGEN_ALTO / im.height), IMAGEN_ALTO)
            im.resize(tam, Image.LANCZOS).save(os.path.join(tmp, "imagenes", "p%02d.jpg" % k), quality=95)
            mm.resize(tam, Image.NEAREST).save(os.path.join(tmp, "imagenes", "p%02d_mascara.png" % k))
            pintada = os.path.join(ORIGEN[n], "pintadas", n + ".glb")
            if os.path.exists(pintada):  # pintada por Hunyuan3D-2 Paint desde su imagen de frente
                os.symlink(pintada, os.path.join(tmp, "pintadas", "p%02d.glb" % k))
            if n in HOJA_CAJAS:  # la espalda de la hoja de vistas, con el color de la imagen de frente
                ee, me = espalda_de_la_hoja(n)
                ee.save(os.path.join(tmp, "imagenes", "p%02d_espalda.png" % k))
                me.save(os.path.join(tmp, "imagenes", "p%02d_espalda_mascara.png" % k))
            elif not os.path.exists(pintada):  # sin hoja ni pintada: la espalda, de su imagen de frente espejada
                im.resize(tam, Image.LANCZOS).transpose(Image.FLIP_LEFT_RIGHT).save(
                    os.path.join(tmp, "imagenes", "p%02d_espalda.png" % k))
                mm.resize(tam, Image.NEAREST).transpose(Image.FLIP_LEFT_RIGHT).save(
                    os.path.join(tmp, "imagenes", "p%02d_espalda_mascara.png" % k))
        antes = PJ.FUENTES, PJ.PINTADAS, PJ.PIEL_CUERPO, PJ.ESPALDA_EXACTA, PJ.ESPALDA_ZONA
        PJ.FUENTES, PJ.PINTADAS, PJ.PIEL_CUERPO = tmp, os.path.join(tmp, "pintadas"), PJ.PIEL_CUERPO | {NUM["base"]}
        PJ.ESPALDA_EXACTA = PJ.ESPALDA_EXACTA | {NUM[n] for n in HOJA_CAJAS}
        PJ.ESPALDA_ZONA = {**PJ.ESPALDA_ZONA, NUM["cuero"]: zona_cuero}
        try:
            yield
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
    return np.asarray(trimesh.load(os.path.join(ORIGEN[n], "modelos", n + ".glb"), force="mesh").vertices, float)


def escala_por_manos(v, base):
    """La escala del cuerpo de una malla respecto del de la base: Hunyuan3D lleva cada malla a la misma caja, y un gorro
    alto achica el cuerpo. Las manos van desnudas en las cuatro y en la misma pose: su distancia al suelo bajo los pies."""
    def manos(p):
        lo = p.min(0)
        pies = p[p[:, 1] < lo[1] + 0.05]
        suelo = np.array([pies[:, 0].mean(), lo[1], pies[:, 2].mean()])
        d = []
        for sg in (1.0, -1.0):
            lat = sg * p[:, 0]
            d.append(np.linalg.norm(p[lat > lat.max() - 0.12].mean(0) - suelo))
        return np.mean(d)
    return manos(base) / manos(v)


def armar_mallas(log=print, pintar=False):
    """Cada malla con su esqueleto (personajes.armar_persona): {muda: el dict de armar_persona}. Con pintar, ademas su
    textura (personajes.textura, opaca: el alfa de las capas de la gente no va en el protagonista), en el dict: tex, y v,
    f, juntas, pesos y uv de la malla con las costuras de su atlas."""
    T, R = plantilla()
    base = leer_malla("base")
    hombro = SUELO + PJ.HOMBRO_ESTATURA * (CORONILLA - SUELO)  # el borde de arriba de los hombros, en la base
    ds = {}
    with como_personas(log):
        for n in MUDAS:
            e = escala_por_manos(leer_malla(n), base)
            log("%s: escala %.4f respecto de la base" % (n, e))
            ds[n] = PJ.armar_persona(NUM[n], log, hombro_malla=SUELO + (hombro - SUELO) / e, pose_a=True,
                                     plantilla=(T, R), estatura_m=ESTATURA)
            if pintar:
                tex, v, f, juntas, pesos, uv, _ = PJ.textura(ds[n], log)
                rgba = np.asarray(tex).copy()
                rgba[..., 3] = 255
                ds[n]["pintada"] = dict(tex=Image.fromarray(rgba, "RGBA"), v=v, f=f, juntas=juntas, pesos=pesos, uv=uv)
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
# Los huesos del brazo que cuelga junto a la cadera (no se corta en la cintura). La clavicula no: lo que mueve (el
# hombro, la base del cuello) se corta como el tronco, y el borde del cuello queda entero en el plano (tapar).
BRAZO = ("upperarm_", "lowerarm_", "hand_", "thumb_", "index_", "middle_", "ring_", "pinky_")
SUELO_PIE = 0.12  # m: lo que llega hasta aca desde la rodilla es una pierna (el resto, el ruedo de un abrigo largo)


def planos(b):
    """Las alturas de los cortes en el reposo del esqueleto de b (las mismas en las cuatro mudas): el cuello, entre su base
    y la cabeza (sobre el cuello de las ropas, bajo la mandibula); la cintura, en la cadera (bajo el cinturon: la tunica
    de la de cuero sigue en las piernas, como un faldon); la rodilla, bajo la rotula (la caña de las botas y las grebas,
    en los pies)."""
    i = H.Esqueleto(PJ.ESQUELETO).idx
    P = b["PI"]
    cuello = P[i["neck_01"]][1] + 0.55 * (P[i["head"]][1] - P[i["neck_01"]][1])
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


def componentes(f, lugar):
    """La componente conexa de cada cara (por las aristas, con los vertices de un mismo lugar juntos)."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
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
    m = coo_matrix((np.ones(len(a_)), (a_, c_)), shape=(len(f), len(f)))
    return connected_components(m, directed=False)[1]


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
       un cuello alto, con el torso); entre el cuello y la cintura, el torso, salvo lo que cuelga de la cabeza (la crin, las
       orejeras); entre la cintura y la rodilla, las piernas; bajo la rodilla, los pies (lo que llega al suelo) o las
       piernas (el ruedo de un abrigo largo).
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
    comp = componentes(f[resto], lugar) * 4 + zona[resto]  # las componentes, dentro de cada zona
    comp = np.unique(comp, return_inverse=True)[1].ravel()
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
    numero), su textura (de punto, como la gente), el esqueleto del maniqui en el reposo del de b, con su piel, y los
    clips (clips_comunes) si los lleva: solo la base; las otras mudas se mueven con su pose."""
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
                      "material": 0, "mode": 4})
    png = io.BytesIO()
    tex.save(png, format="PNG", optimize=True)
    img = vista(png.getvalue())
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
           "materials": [{"name": nombre, "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.0,
                                                                   "roughnessFactor": 1.0}}],
           "textures": [{"source": 0, "sampler": 0}], "samplers": [{"magFilter": 9728, "minFilter": 9728}],
           "images": [{"bufferView": img, "mimeType": "image/png"}],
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
    raw = leer_malla("base")
    return (CORONILLA - SUELO) * v[:, 1].max() / (raw[:, 1].max() - SUELO) - MONO_BAJO


def ruta_muda(muda):
    """El GLB de una muda: la base es el protagonista; las otras, personaje.narrativo.protagonista_<muda>."""
    return PROTAGONISTA if muda == "base" else PROTAGONISTA[:-4] + "_" + muda + ".glb"


def armar(log=print):
    """Las cuatro mudas: armadas, pintadas, al esqueleto de la base, cortadas en sus piezas y escritas (ruta_muda). La
    base lleva los clips. Devuelve {muda: (piezas, textura)} y el dict de la base."""
    ds = armar_mallas(log, pintar=True)
    b = ds["base"]
    clips = clips_comunes(b["s"])
    out = {}
    for n in MUDAS:
        pi = ds[n]["pintada"]
        v = pi["v"] if n == "base" else al_esqueleto(ds[n], b, pi["v"], pi["juntas"], pi["pesos"])
        juntas, pesos, nf = faldones(b, v, pi["juntas"], pi["pesos"])
        log("%s: %d vertices de faldon" % (n, nf))
        piezas = cortar(b, dict(pi, v=v, juntas=juntas, pesos=pesos), log, alto_mono(v) if n == "base" else None)
        datos = escribir(b, piezas, pi["tex"], "protagonista" if n == "base" else "protagonista_" + n,
                         clips if n == "base" else None)
        with open(ruta_muda(n), "wb") as fh:
            fh.write(datos)
        log("  %s: %d triangulos, %.0f KB" % (os.path.relpath(ruta_muda(n), ROOT), sum(len(p["f"]) for p in piezas),
                                              len(datos) / 1024))
        out[n] = (piezas, pi["tex"])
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
    # 2. Las cuatro en unas poses de los clips del protagonista.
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
    """Las piezas de las cuatro mudas como las dibuja el juego (sus GLB, ruta_muda): {muda: [(v, f, el color de cada
    cara: su textura en el centro de su UV), ...]}, en el orden de PIEZAS (la base, con el moño al final)."""
    import patron
    out = {}
    for n in MUDAS:
        doc, bb = patron.leer(ruta_muda(n))
        bv = doc["bufferViews"][doc["images"][0]["bufferView"]]
        o = bv.get("byteOffset", 0)
        img = np.asarray(Image.open(io.BytesIO(bb[o:o + bv["byteLength"]])).convert("RGB"), float)
        h, w = img.shape[:2]
        piezas = []
        for pr in doc["meshes"][0]["primitives"]:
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


def ficha(salida, tam=150, log=print):
    """Las 256 combinaciones de frente (de sus GLB: leer_mudas), en 16 filas (la muda de la cabeza y la del torso) por
    16 columnas (la de las piernas y la de los pies). Las letras: b (la base), c (cuero), a (acolchado), h (hierro)."""
    mudas = leer_mudas()
    letra = "bcah"
    margen = 70
    out = Image.new("RGB", (margen + 16 * tam, margen + 16 * tam), (30, 30, 30))
    dr = ImageDraw.Draw(out)
    pares = list(itertools.product(range(len(MUDAS)), repeat=2))
    for j, (pi, pe) in enumerate(pares):
        dr.text((margen + j * tam + tam // 2 - 30, 8), "piernas %s" % letra[pi], fill=(220, 220, 220))
        dr.text((margen + j * tam + tam // 2 - 30, 26), "pies %s" % letra[pe], fill=(220, 220, 220))
    for i, (ca, to) in enumerate(pares):
        dr.text((6, margen + i * tam + tam // 2 - 18), "cabeza %s" % letra[ca], fill=(220, 220, 220))
        dr.text((6, margen + i * tam + tam // 2), "torso %s" % letra[to], fill=(220, 220, 220))
        for j, (pi, pe) in enumerate(pares):
            v, f, c = combinacion(mudas, (ca, to, pi, pe))
            out.paste(dibujo(v, f, "frente", col=c, tam=tam, caja=((-0.5, -0.03), (0.5, 1.83))),
                      (margen + j * tam, margen + i * tam))
    out.save(salida)
    log("escrito %s: %d combinaciones" % (salida, len(pares) ** 2))


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="orden", required=True)
    sub.add_parser("armar", help="las cuatro mudas, cortadas en sus piezas, en assets/models/personaje/narrativo")
    v = sub.add_parser("ver", help="el esqueleto en cada malla y unas poses")
    v.add_argument("png")
    fi = sub.add_parser("ficha", help="las 256 combinaciones de piezas, de sus GLB")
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
