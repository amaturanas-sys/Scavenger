#!/usr/bin/env python3
"""Los brutos de las tierras quemadas (docs/MUNDO.md, «Las tierras quemadas»): las mallas del usuario (Hunyuan3D, en
arte/fuentes/quemadas/modelos; de donde salio cada una, en quemadas.json), pintadas desde su imagen
(hunyuan_pintar.py --quemadas, en arte/fuentes/quemadas/pintadas), con el esqueleto del cuerpo del gigante
(personaje.base.cuerpo_gigante) a su medida y sus pesos, como rigs.py lleva el rig de un animal a otra malla:

  python3 tools/modelos/brutos.py [<nombre> ...] [--vistas <carpeta>]

(los nombres, los de BRUTOS: bruto_hoja, bruto_hiena...; sin nombres, todos). Para cada uno:
1. La malla pintada, con el color de su textura en cada cara (el del medio de su UV).
2. Lo que salio mal de la imagen (LIMPIAR): el humo y las llamas de los hombros, que Hunyuan3D hizo bultos (los de
   bruto_bronce y bruto_puas, y uno del hombro izquierdo de bruto_jabali), aplastados hasta el alto de la hombrera (lo
   que sube sobre el, a un quinto) y, lo que de ellos tenia color de llama, del color de la armadura de alrededor.
3. De frente a +X (las mallas miran a +Z), la izquierda a -Z, los pies en el suelo y del alto del inventario (2,7 m).
4. El esqueleto del gigante, a esa altura, llevado a la malla por un warp de placas delgadas (rigs.warp) entre las marcas
   de los dos cuerpos (marcas: la coronilla, el cuello, el pecho, la cadera y, de cada lado, el tobillo, la punta del pie,
   la rodilla, la mano, la punta de los dedos, el codo y el hombro). Los huesos giran como los del gigante: solo se
   corren sus articulaciones.
5. La malla reducida a su tris_max, con el color de la cara mas cercana de la pintada y la luz del sol horneada
   (lowres.SUN), y los pesos del punto mas cercano del gigante deformado, de la misma parte del cuerpo (partes: la cabeza,
   el tronco, cada brazo y cada pierna, por el hueso mas cercano), suavizados (rigs.pesos_de, rigs.suavizar_pesos).
Escribe assets/models/personaje/bruto/<id>.glb sin clips (clips:clase: el juego le pone los del gigante a su medida, como
a la gente: src/world/props.c) y su fila del inventario al dia (su caja e importado). Con --vistas, para revisarlo:
cada bruto de frente y de lado con su esqueleto, y sus clips de caminar, correr, el golpe pesado y morir, cuadro a cuadro.
"""
import argparse
import colorsys
import json
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "assets"))

QUEMADAS = os.path.join(ROOT, "arte", "fuentes", "quemadas")
GIGANTE = "personaje.base.cuerpo_gigante"
# nombre: (id del inventario, lo que se limpia: None, o (el alto de la hombrera en la malla de Hunyuan3D, de -1 a 1, y
# los lados de sus bultos: +1 el de su +X, -1 el de su -X)).
BRUTOS = {
    "bruto_hoja": ("personaje.bruto.hoja", None),
    "bruto_hiena": ("personaje.bruto.hiena", None),
    "bruto_hiena_2": ("personaje.bruto.hiena_2", None),
    "bruto_bronce": ("personaje.bruto.bronce", (0.66, (-1, 1))),
    "bruto_puas": ("personaje.bruto.puas", (0.64, (-1, 1))),
    "bruto_jabali": ("personaje.bruto.jabali", (0.68, (-1,))),
}
LIMPIAR_X = 0.15     # los bultos, mas alla del cuello (en la malla de Hunyuan3D, de -1 a 1)
LIMPIAR_QUEDA = 0.2  # lo que queda de lo que sube sobre la hombrera
FALDON_ABAJO = 0.26  # el faldon (faldon): de la rodilla (de la altura) a la pelvis,
FALDON_DE = 0.06     # desde esta distancia al eje del muslo (de la altura) va pasando a la pelvis,
FALDON_A = 0.10      # y desde esta, del todo
NOTA = ("La malla del usuario (Hunyuan3D, arte/fuentes/quemadas: {malla}), pintada desde su imagen ({imagen}), con el "
        "esqueleto del gigante a su medida y sus pesos (tools/modelos/brutos.py); sin clips: los del gigante, a su medida.")
# Las partes del cuerpo, por sus huesos (los de humanoide.PARTS, sin repetir: cada uno en la suya).
PARTES = (("neck_01", "head"), ("pelvis", "spine_01", "spine_02", "spine_03", "clavicle_l", "clavicle_r"),
          ("upperarm_l", "lowerarm_l", "hand_l"), ("upperarm_r", "lowerarm_r", "hand_r"),
          ("thigh_l", "calf_l", "foot_l", "ball_l"), ("thigh_r", "calf_r", "foot_r", "ball_r"))


def pintada(nombre):
    """La malla pintada (vertices, caras) y el color de cada cara: el de su textura en el medio de su UV."""
    import trimesh
    m = trimesh.load(os.path.join(QUEMADAS, "pintadas", nombre + ".glb"), force="mesh", process=False)
    v, f = np.asarray(m.vertices, float), np.asarray(m.faces, np.int64)
    img = np.asarray(m.visual.material.baseColorTexture.convert("RGB"), float)
    c = np.asarray(m.visual.uv, float)[f].mean(1)
    h, w = img.shape[:2]
    px = np.clip(np.round((c[:, 0] % 1.0) * (w - 1)), 0, w - 1).astype(int)
    py = np.clip(np.round((1.0 - c[:, 1] % 1.0) * (h - 1)), 0, h - 1).astype(int)
    return v, f, img[py, px]


def soldar(v, f, col):
    """Los vertices repetidos (las costuras de la UV), uno solo; sin las caras que quedan sin area."""
    _, ui, inv = np.unique(np.round(v, 6), axis=0, return_index=True, return_inverse=True)
    f2 = inv.ravel()[f]
    ok = (f2[:, 0] != f2[:, 1]) & (f2[:, 1] != f2[:, 2]) & (f2[:, 0] != f2[:, 2])
    return v[ui], f2[ok], col[ok]


def llama(col):
    """Las caras de color de llama: rojo, naranja o rosado, saturado y claro."""
    hsv = np.array([colorsys.rgb_to_hsv(*(c / 255.0)) for c in col])
    return ((hsv[:, 0] > 0.93) | (hsv[:, 0] < 0.07)) & (hsv[:, 1] > 0.4) & (hsv[:, 2] > 0.4)


def limpiar(v, f, col, tope, lados, log=print):
    """Los bultos de los hombros (LIMPIAR): lo que sube sobre la hombrera (tope), a LIMPIAR_QUEDA; lo de color de llama
    de lo que se aplasto, del color de la armadura de alrededor (la mediana de lo que no es llama, hasta 0,2 debajo)."""
    v, col = v.copy(), col.copy()
    movido = np.zeros(len(v), bool)
    for lado in lados:
        sel = (lado * v[:, 0] > LIMPIAR_X) & (v[:, 1] > tope)
        v[sel, 1] = tope + (v[sel, 1] - tope) * LIMPIAR_QUEDA
        movido |= sel
    c = v[f].mean(1)
    bulto = movido[f].any(1)
    rojas = bulto & llama(col)
    alrededor = ~llama(col) & (np.abs(c[:, 0]) > LIMPIAR_X) & (c[:, 1] > tope - 0.2) & (c[:, 1] <= tope)
    if rojas.any() and alrededor.any():
        col[rojas] = np.median(col[alrededor], axis=0)
    log(f"  limpio: {movido.sum()} vertices aplastados a {tope:.2f}, {rojas.sum()} caras de color de llama")
    return v, col


def al_juego(v, alto):
    """De frente a +X (la malla mira a +Z), la izquierda a -Z, los pies en y = 0 y del alto pedido."""
    v = np.column_stack([v[:, 2], v[:, 1], -v[:, 0]])
    v = v - [0.0, v[:, 1].min(), 0.0]
    return v * (alto / float(v[:, 1].max()))


def marcas(v):
    """Las marcas de un cuerpo de pie (de frente a +X, la izquierda a -Z, los pies en y = 0), siempre en el mismo orden:
    la coronilla, el cuello, el pecho (su medio, adelante y atras) y la cadera; de cada lado, el tobillo, la punta del pie,
    la rodilla, la mano (lo mas afuera entre la cadera y el pecho: los brazos caen a los costados), la punta de los dedos,
    el codo (lo de afuera a media altura entre la mano y el hombro) y el hombro (adentro de la hombrera)."""
    h = float(v[:, 1].max())
    tronco = v[(v[:, 1] > 0.45 * h) & (v[:, 1] < 0.8 * h)]
    zc = float(np.median(tronco[:, 2]))

    def banda(y0, y1, ancho=None, lado=0):
        s = v[(v[:, 1] >= y0 * h) & (v[:, 1] <= y1 * h)]
        if ancho is not None:
            s = s[np.abs(s[:, 2] - zc) <= ancho * h]
        if lado:
            s = s[lado * (s[:, 2] - zc) > 0.0]
        return s

    arriba = v[v[:, 1] > 0.97 * h]
    out = [[arriba[:, 0].mean(), h, arriba[:, 2].mean()]]
    cuello = banda(0.84, 0.88, 0.07)
    out.append([np.median(cuello[:, 0]), 0.86 * h, np.median(cuello[:, 2])])
    pecho = banda(0.70, 0.74, 0.10)
    for x in (np.median(pecho[:, 0]), pecho[:, 0].max(), pecho[:, 0].min()):
        out.append([x, 0.72 * h, zc])
    cadera = banda(0.50, 0.55, 0.10)
    out.append([np.median(cadera[:, 0]), 0.52 * h, zc])
    for lado in (-1, 1):
        pie = banda(0.0, 0.05, None, lado)
        out.append(pie.mean(0))
        out.append(pie[np.argmax(pie[:, 0])])
        out.append(np.median(banda(0.26, 0.30, 0.22, lado), axis=0))
        brazos = banda(0.32, 0.62, None, lado)
        afuera = lado * (brazos[:, 2] - zc)
        mano = brazos[afuera >= np.quantile(afuera, 0.97)].mean(0)
        out.append(mano)
        cerca = v[np.linalg.norm(v - mano, axis=1) < 0.08 * h]
        out.append(cerca[np.argmin(cerca[:, 1])])
        y_codo = 0.5 * (mano[1] + 0.8 * h) / h
        codo = banda(y_codo - 0.015, y_codo + 0.015, None, lado)
        afuera = lado * (codo[:, 2] - zc)
        out.append(codo[afuera >= np.quantile(afuera, 0.85)].mean(0))
        hombro = banda(0.78, 0.82, None, lado)
        out.append([np.median(hombro[:, 0]), 0.8 * h, zc + lado * 0.6 * float((lado * (hombro[:, 2] - zc)).max())])
    return np.array(out, float)


def partes(v, P, nombres):
    """La parte de cada vertice (PARTES: la cabeza, el tronco, el brazo izquierdo, el derecho, la pierna izquierda y la
    derecha): la de su hueso mas cercano (del hueso a su hijo, humanoide.TIP), con los huesos en P."""
    import humanoide
    k = {n: i for i, n in enumerate(nombres)}
    d = np.full((len(v), len(PARTES)), np.inf)
    for g, huesos in enumerate(PARTES):
        for b in huesos:
            a, c = P[k[b]], P[k[humanoide.TIP[b]]]
            ab = c - a
            t = np.clip(((v - a) @ ab) / max(float(ab @ ab), 1e-12), 0.0, 1.0)
            d[:, g] = np.minimum(d[:, g], np.linalg.norm(v - (a + t[:, None] * ab), axis=1))
    return np.argmin(d, axis=1)


def faldon(v, juntas, pesos, P, nombres, alto, parte):
    """El faldon (la falda de escamas o de cuero que cuelga de la cintura): lo del tronco y de las piernas (parte: partes;
    las manos cuelgan a esa altura y no van) que esta entre la cadera y la rodilla, lejos del eje del muslo (FALDON_DE a
    FALDON_A de la altura), va con la pelvis y no con la pierna; si no, al dar un paso largo (el golpe pesado) se estiraba
    hacia atras como una capa."""
    k = {n: i for i, n in enumerate(nombres)}
    n = len(v)
    W = np.zeros((n, len(nombres)))
    np.add.at(W, (np.repeat(np.arange(n), juntas.shape[1]), juntas.ravel()), pesos.ravel())
    d = np.full(n, np.inf)
    for lado in ("l", "r"):
        a, c = P[k["thigh_" + lado]], P[k["calf_" + lado]]
        ab = c - a
        t = np.clip(((v - a) @ ab) / max(float(ab @ ab), 1e-12), 0.0, 1.0)
        d = np.minimum(d, np.linalg.norm(v - (a + t[:, None] * ab), axis=1))
    zona = (v[:, 1] > FALDON_ABAJO * alto) & (v[:, 1] < P[k["pelvis"]][1]) & np.isin(parte, (1, 4, 5))
    f = np.where(zona, np.clip((d - FALDON_DE * alto) / ((FALDON_A - FALDON_DE) * alto), 0.0, 1.0), 0.0)[:, None]
    W = W * (1.0 - f)
    W[:, k["pelvis"]] += f[:, 0]
    top = np.argsort(-W, axis=1)[:, :4]
    w = np.clip(np.take_along_axis(W, top, axis=1), 0.0, None)
    return top, w / np.maximum(w.sum(1, keepdims=True), 1e-9)


def sin_clips(datos):
    """El GLB de rigs.escribir sin su lista de clips vacia (glTF no la admite vacia)."""
    largo = struct.unpack("<I", datos[12:16])[0]
    doc = json.loads(datos[20:20 + largo])
    if doc.get("animations"):
        return datos
    doc.pop("animations", None)
    js = json.dumps(doc, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    resto = datos[20 + largo:]
    total = 12 + 8 + len(js) + len(resto)
    return struct.pack("<III", 0x46546C67, 2, total) + struct.pack("<II", len(js), 0x4E4F534A) + js + resto


def armar(nombre, it, ref, log=print):
    """El bruto nombre (BRUTOS) con la fila it del inventario y el rig del gigante (rigs.leer). Devuelve el GLB y lo que
    hace falta para mirarlo (armar.ultimo)."""
    import animales
    import lowres
    import rigs
    from scipy.spatial import cKDTree
    _, limpieza = BRUTOS[nombre]
    alto = float(it["medidas_m"].split("x")[1])
    tmax = int(it["tris_max"]) or 4000
    v, f, col = pintada(nombre)
    if limpieza:
        v, col = limpiar(v, f, col, limpieza[0], limpieza[1], log)
    v, f, col = soldar(v, f, col)
    v = al_juego(v, alto)
    # El gigante, del mismo alto; el bruto, con los tobillos donde los suyos.
    s = alto / float(ref.v[:, 1].max())
    vref = ref.v * s
    B0 = ref.bind.copy()
    B0[:, :3, 3] *= s
    mr, mb = marcas(vref), marcas(v)
    tob_r, tob_b = 0.5 * (mr[6] + mr[13]), 0.5 * (mb[6] + mb[13])
    corre = np.array([tob_r[0] - tob_b[0], 0.0, tob_r[2] - tob_b[2]])
    v, mb = v + corre, mb + corre
    w = rigs.warp(mr, mb)
    B = B0.copy()
    B[:, :3, 3] = w(B0[:, :3, 3])
    raiz = ref.nombres.index("root")
    B[raiz, :3, 3] = 0.0
    # La malla reducida, con el color de la cara mas cercana de la pintada y la luz horneada.
    vr, fr, _ = animales.reducir(v, f, np.zeros((len(v), 3)), tmax)
    _, cerca = cKDTree(v[f].mean(1)).query(vr[fr].mean(1))
    caras_col = col[cerca]
    nombres = list(ref.nombres)
    juntas, pesos = rigs.pesos_de(ref, w(vref), vr, partes(vref, B0[:, :3, 3], nombres), partes(vr, B[:, :3, 3], nombres))
    juntas, pesos = faldon(vr, juntas, pesos, B[:, :3, 3], nombres, alto, partes(vr, B[:, :3, 3], nombres))
    juntas, pesos = rigs.suavizar_pesos(juntas, pesos, fr, len(nombres))
    juntas, pesos = rigs.pegar_sueltas(vr, fr, juntas, pesos, partes(vr, B[:, :3, 3], nombres))
    tri = vr[fr]
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    sol = np.array(lowres.SUN, float)
    sol /= np.linalg.norm(sol)
    caras = np.clip(caras_col * (0.72 + 0.38 * np.clip(n @ sol, 0.0, 1.0))[:, None], 0, 255)
    datos = rigs.escribir(nombres, ref.padres, B, ref.cadera, tri.reshape(-1, 3), lowres.normales_aristas(vr, fr).reshape(-1, 3),
                          np.repeat(caras, 3, axis=0), juntas[fr].reshape(-1, 4), pesos[fr].reshape(-1, 4), {}, it["id"])
    c = vr.max(0) - vr.min(0)
    armar.ultimo = dict(B=B, B0=B0, v=vr, f=fr, juntas=juntas, pesos=pesos, caras=caras, medidas=f"{c[2]:.2f}x{c[1]:.2f}x{c[0]:.2f}",
                        cadera=(float(B0[ref.cadera, 1, 3]), float(B[ref.cadera, 1, 3])))
    log(f"{it['id']}: {len(fr)} triangulos, {c[0]:.2f} x {c[1]:.2f} x {c[2]:.2f} m (fondo x alto x ancho), cadera a "
        f"{B[ref.cadera, 1, 3]:.2f} m (la del gigante a esa altura, {B0[ref.cadera, 1, 3]:.2f})")
    return sin_clips(datos)


def vistas(nombre, ref, d, carpeta):
    """Para revisarlo: de frente y de lado con su esqueleto (cada articulacion, un punto), y sus clips de caminar, correr,
    el golpe pesado y morir, cuadro a cuadro (rigs.vista_clip, con los del gigante a su medida)."""
    import patron
    import rigs
    from PIL import Image, ImageDraw
    hojas = []
    for mira in ((-1.0, 0.0, 0.0), (0.0, 0.0, -1.0)):  # de frente (desde +X) y de lado (desde +Z)
        m = np.array(mira, float)
        im, (u0, u1, v0, v1) = patron.render([(d["v"], d["f"], d["caras"])], m, 320, 320)
        arriba = np.array([0.0, 1.0, 0.0]) - m * m[1]
        arriba /= np.linalg.norm(arriba)
        der = np.cross(m, arriba)
        esc = min(320 / (u1 - u0), 320 / (v1 - v0)) * (1 - 2 * 0.06)
        dr = ImageDraw.Draw(im)
        for p in d["B"][:, :3, 3]:  # como patron.render proyecta
            x, y = (p @ der - (u0 + u1) / 2) * esc + 160, 160 - (p @ arriba - (v0 + v1) / 2) * esc
            dr.ellipse([x - 2, y - 2, x + 2, y + 2], fill=(230, 40, 40))
        hojas.append(im)
    hoja = Image.new("RGB", (640, 320), (255, 255, 255))
    for k, im in enumerate(hojas):
        hoja.paste(im, (320 * k, 0))
    hoja.save(os.path.join(carpeta, nombre + "_esqueleto.png"))
    suyos = {"caminar", "correr", "ataque_pesado", "morir"}
    clips = rigs.clips_de(ref, {c: c for c in suyos}, suyos, d["cadera"][0], d["cadera"][1], d["B"])
    for c, clip in clips.items():
        rigs.vista_clip(d["B"], ref.padres, ref.cadera, d["v"], d["f"], d["juntas"], d["pesos"], d["caras"], clip,
                        os.path.join(carpeta, f"{nombre}_{c}.png"), cuadros=6)


def main():
    import inventario
    import rigs
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("nombres", nargs="*", help="de BRUTOS (sin nombres, todos)")
    ap.add_argument("--vistas", help="la carpeta de las vistas para revisarlo")
    a = ap.parse_args()
    nombres = a.nombres or list(BRUTOS)
    for n in nombres:
        if n not in BRUTOS:
            raise SystemExit(f"{n}: no esta en BRUTOS")
    items, errores = inventario.load()
    if errores:
        raise SystemExit("\n".join(errores))
    por_id = {it["id"]: it for it in items}
    ref = rigs.leer(os.path.join(ROOT, inventario.path_of(por_id[GIGANTE])))
    fuentes = json.load(open(os.path.join(QUEMADAS, "quemadas.json"), encoding="utf-8"))
    filas = open(inventario.TSV, encoding="utf-8").read().split("\n")
    indice = {fila.split("\t")[0]: k for k, fila in enumerate(filas) if fila and not fila.startswith("#")}
    for n in nombres:
        mid = BRUTOS[n][0]
        if mid not in por_id:
            raise SystemExit(f"{mid}: falta su fila en assets/inventario.tsv")
        datos = armar(n, por_id[mid], ref)
        ruta = os.path.join(ROOT, inventario.path_of(por_id[mid]))
        os.makedirs(os.path.dirname(ruta), exist_ok=True)
        open(ruta, "wb").write(datos)
        if a.vistas:
            os.makedirs(a.vistas, exist_ok=True)
            vistas(n, ref, armar.ultimo, a.vistas)
        c = filas[indice[mid]].split("\t")
        c[3], c[5] = armar.ultimo["medidas"], "importado"
        c[6] = NOTA.format(malla=fuentes[n]["malla"], imagen=fuentes[n]["imagen"])
        filas[indice[mid]] = "\t".join(c)
    open(inventario.TSV, "w", encoding="utf-8").write("\n".join(filas))
    print("Sigue: python3 tools/assets/inventario.py doc")


if __name__ == "__main__":
    main()
