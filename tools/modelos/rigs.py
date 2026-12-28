#!/usr/bin/env python3
"""Los rigs de referencia de los animales, llevados a otras mallas.

El usuario subio a IMPORTED/Better animals/Modelos tres rigs hechos (en arte/fuentes/animales/rigs):
- caballo.glb: un burro con el esqueleto de caballo (56 huesos: la columna en seis, la cabeza con orejas, hocico y
  boca, cada pata en seis y la cola en cuatro) y sus clips (Idle, Walk, Trot, Run, Eating, Rear, Kick, Death...);
- hiena.glb: la hiena con su esqueleto (49 huesos) y sus clips (Idle, Sneak, Run, Bite, Howl, Fetch, Death...);
- aguila.glb: el esqueleto de un ave y sus clips (Flap, Glide, Idle, Walk), sin malla.

Llevar uno de ellos a otra malla (llevar):
1. Las marcas de las dos mallas (marcas): el pie, la rodilla y la cima de cada pata, la cadera, el lomo, el pecho, el
   cuello, la nuca, el hocico, la cola, el lomo por arriba (sobre la cadera y sobre los hombros), el vientre y los
   costados (animales.medir y animales.armar_esqueleto).
2. Un warp de placas delgadas (thin plate spline) de las marcas de la referencia a las de la malla nueva: cada hueso
   va a donde el warp lleva el suyo.
3. Los pesos: la malla de referencia, deformada con el mismo warp; cada vertice nuevo toma los del punto mas cercano de
   esa superficie.
4. Los clips: cada hueso guarda la orientacion del de referencia (solo cambian los largos), asi que las rotaciones
   locales de cada clip sirven tal cual. La traslacion de la cadera va a la escala de su altura, y las marchas, a su
   ritmo: el tiempo, por la raiz del cociente de las alturas de la cadera (el mismo numero de Froude).
Los clips del juego (assets/animaciones.tsv) salen de los de la referencia con MAPAS: uno tal cual, un trozo que
vuelve al principio ("trozo"), uno mas lento ("despacio"), en la hiena, el paso desde el acecho, erguido ("erguido":
sin lo agachado, el ciclo de las patas sobre la pose de reposo) y, en el caballo, pastar ("pastar"): el Eating de la
referencia abre las patas de adelante de costado, como una jirafa que bebe (el burro tiene el cuello corto), asi que
pastar es el cuerpo del Idle con la boca, las orejas y la cola del Eating, y el cuello bajado hasta que la boca toca el
suelo (cabeza_al_suelo). Los de la liebre ("liebre", clip) no vienen de la referencia: salen de poses (LIEBRE_POSES y
LIEBRE_CLIPS) sobre su esqueleto, sentada en cuclillas y a saltos, con los pies que apoyan en el suelo en cada cuadro.
Para mirarlos sin el juego: vista_clip (una tira de cuadros de lado, con la linea del suelo).
"""
import json
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import animales  # noqa: E402
import jinete  # noqa: E402
import patron  # noqa: E402

ROOT = patron.ROOT
RIGS = os.path.join(ROOT, "arte", "fuentes", "animales", "rigs")
FPS = 30.0
# Del marco de los archivos (el frente a +Z, la izquierda a +X) al del juego (el frente a +X, la izquierda a -Z).
G = np.array([[0.0, 0.0, 1.0], [0.0, 1.0, 0.0], [-1.0, 0.0, 0.0]])
# Los clips del juego desde los de cada referencia: el nombre de uno, ("trozo", clip, desde, hasta): ese tramo y de
# vuelta a su primer cuadro en lo mismo; ("despacio", clip, factor): mas largo; ("erguido", clip, reposo, factor): el
# ciclo de las patas de clip sobre el primer cuadro de reposo, sin lo agachado; ("pastar", cuerpo, comer): el cuerpo de
# un clip con la boca, las orejas y la cola de otro, y la cabeza al suelo (cabeza_al_suelo).
MAPAS = {
    "caballo": {"idle": "Idle", "montado_idle": "Idle", "pastar": ("pastar", "Idle", "Eating"), "caminar": "Walk", "trotar": "Trot",
                "galopar": "Run", "encabritarse": "Rear", "forcejear_lazo": "Rear", "atacar": "Kick", "morir": "Death",
                "tirar_carga": "Walk", "recibir_golpe": ("trozo", "Rear", 0.0, 0.3)},
    "hiena": {"idle": "Idle", "caminar": ("erguido", "Sneak", "Idle", 0.7), "trotar": ("despacio", "Run", 1.45),
              "galopar": "Run", "acechar": "Sneak", "atacar": "Bite", "aullar": "Howl", "comer_presa": "Fetch",
              "pastar": "Fetch", "encabritarse": "Bite", "forcejear_lazo": "Idle_Alert", "morir": "Death",
              "recibir_golpe": ("trozo", "Death", 0.0, 0.25)},
}
MARCHAS = {"caminar", "trotar", "galopar", "acechar", "tirar_carga"}  # los que van al ritmo de las patas
# Los huesos de la cabeza que se pliegan en ella (sus pesos, a la cabeza) en los que tienen cuernos: las orejas de la
# referencia caen donde la malla nueva tiene los cuernos, que no se mueven.
OREJAS = ("ear", "Ear")
# Los que en el caballo de referencia cuelgan de la base del cuello (spine_4) y van al tronco (hombros_al_tronco): asi
# el cuello baja solo, sin llevarse las patas de adelante ni el pecho.
AL_TRONCO = ("front_scapula_l", "front_scapula_r", "ribcage_front")


# ------------------------------------------------------------------ cuaterniones (x, y, z, w), en arreglos
def qmul(a, b):
    x1, y1, z1, w1 = np.moveaxis(np.asarray(a, float), -1, 0)
    x2, y2, z2, w2 = np.moveaxis(np.asarray(b, float), -1, 0)
    return np.stack([w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2, w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2,
                     w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2, w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2], axis=-1)


def qconj(q):
    return np.asarray(q, float) * np.array([-1.0, -1.0, -1.0, 1.0])


def q_a_m(q):
    x, y, z, w = np.moveaxis(np.asarray(q, float), -1, 0)
    return np.stack([np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], -1),
                     np.stack([2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], -1),
                     np.stack([2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)], -1)], -2)


def m_a_q(R):
    """El cuaternion de una rotacion 3x3."""
    R = np.asarray(R, float)
    t = np.trace(R)
    if t > 0:
        s = 2.0 * np.sqrt(t + 1.0)
        q = [(R[2, 1] - R[1, 2]) / s, (R[0, 2] - R[2, 0]) / s, (R[1, 0] - R[0, 1]) / s, 0.25 * s]
    elif R[0, 0] > R[1, 1] and R[0, 0] > R[2, 2]:
        s = 2.0 * np.sqrt(1.0 + R[0, 0] - R[1, 1] - R[2, 2])
        q = [0.25 * s, (R[0, 1] + R[1, 0]) / s, (R[0, 2] + R[2, 0]) / s, (R[2, 1] - R[1, 2]) / s]
    elif R[1, 1] > R[2, 2]:
        s = 2.0 * np.sqrt(1.0 + R[1, 1] - R[0, 0] - R[2, 2])
        q = [(R[0, 1] + R[1, 0]) / s, 0.25 * s, (R[1, 2] + R[2, 1]) / s, (R[0, 2] - R[2, 0]) / s]
    else:
        s = 2.0 * np.sqrt(1.0 + R[2, 2] - R[0, 0] - R[1, 1])
        q = [(R[0, 2] + R[2, 0]) / s, (R[1, 2] + R[2, 1]) / s, 0.25 * s, (R[1, 0] - R[0, 1]) / s]
    q = np.array(q)
    return q / np.linalg.norm(q)


def nlerp(a, b, u):
    """De a a b (por el camino corto) en u: los cuadros van a 30 por segundo, asi que basta con normalizar."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    b = np.where((np.sum(a * b, -1) < 0)[..., None], -b, b)
    q = a * (1 - u) + b * u
    return q / np.linalg.norm(q, axis=-1, keepdims=True)


def q_media(Q):
    """El cuaternion medio de Q (cuadros x 4), alineados al primero."""
    Q = np.where((Q @ Q[0] < 0)[:, None], -Q, Q)
    m = Q.mean(0)
    return m / np.linalg.norm(m)


def trs(t, q):
    M = np.eye(4)
    M[:3, :3] = q_a_m(q)
    M[:3, 3] = t
    return M


# ------------------------------------------------------------------ leer un rig
class Rig:
    """Un rig: los huesos (nombres, padres, la matriz de bind de cada uno en el mundo), la malla en bind con sus pesos
    (cuatro huesos por vertice) y los clips: {nombre: {t, R (cuadros x huesos x 4: la rotacion local de cada hueso),
    T (cuadros x 3: la traslacion local de la cadera)}}."""


def _muestrear(doc, b, smp, t):
    ti = patron.acc(doc, b, smp["input"]).reshape(-1).astype(float)
    vo = patron.acc(doc, b, smp["output"]).astype(float).reshape(len(ti), -1)
    if smp.get("interpolation") == "CUBICSPLINE":  # tangente de entrada, valor, tangente de salida
        vo = vo.reshape(len(ti), 3, -1)[:, 1]
    if len(ti) == 1:
        return np.repeat(vo, len(t), axis=0), None
    i1 = np.clip(np.searchsorted(ti, t, side="right"), 1, len(ti) - 1)
    i0 = i1 - 1
    u = np.clip((t - ti[i0]) / np.maximum(ti[i1] - ti[i0], 1e-9), 0.0, 1.0)[:, None]
    if smp.get("interpolation") == "STEP":
        u = np.zeros_like(u)
    return vo[i0], (vo[i1], u)


def leer(ruta):
    """El rig de un GLB riggeado (como lo dejan sus matrices de bind: los TRS de sus nodos pueden estar en otra pose)."""
    doc, b = patron.leer(ruta)
    nodes = doc["nodes"]
    skin = doc["skins"][0]
    J = skin["joints"]
    k_de = {n: k for k, n in enumerate(J)}
    padre_nodo = {c: i for i, nd in enumerate(nodes) for c in nd.get("children", [])}
    r = Rig()
    r.nombres = [nodes[n].get("name", f"hueso_{k}") for k, n in enumerate(J)]
    r.padres = np.array([k_de.get(padre_nodo.get(n), -1) for n in J])
    ibm = patron.acc(doc, b, skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
    r.bind = np.linalg.inv(ibm)
    pr = doc["meshes"][0]["primitives"][0]
    r.v = patron.acc(doc, b, pr["attributes"]["POSITION"]).astype(float)
    # Sin indices (las mallas del juego van cara por cara), los vertices de a tres.
    r.f = (patron.acc(doc, b, pr["indices"]) if "indices" in pr else np.arange(len(r.v))).reshape(-1, 3).astype(np.int64)
    r.juntas = patron.acc(doc, b, pr["attributes"]["JOINTS_0"]).astype(np.int64)
    r.pesos = patron.acc(doc, b, pr["attributes"]["WEIGHTS_0"]).astype(float)
    r.pesos /= np.maximum(r.pesos.sum(1, keepdims=True), 1e-9)
    L = local_de(r.bind, r.padres)
    q0 = np.array([m_a_q(m[:3, :3]) for m in L])
    r.clips, r.cadera = {}, None
    for a in doc.get("animations", []):
        dur = max(float(patron.acc(doc, b, a["samplers"][c["sampler"]]["input"]).max()) for c in a["channels"])
        t = np.arange(int(round(dur * FPS)) + 1) / FPS
        R = np.tile(q0, (len(t), 1, 1))
        T = None
        for c in a["channels"]:
            n = c["target"]["node"]
            if n not in k_de:
                continue
            k = k_de[n]
            v0, sig = _muestrear(doc, b, a["samplers"][c["sampler"]], t)
            if c["target"]["path"] == "rotation":
                R[:, k] = v0 / np.linalg.norm(v0, axis=1, keepdims=True) if sig is None else nlerp(v0, sig[0], sig[1])
            elif c["target"]["path"] == "translation":
                r.cadera = k
                T = v0 if sig is None else v0 * (1 - sig[1]) + sig[0] * sig[1]
        if r.cadera is None:
            r.cadera = int(np.argmax(r.padres == 0)) if (r.padres == 0).any() else 0
        if T is None:
            T = np.tile(L[r.cadera][:3, 3], (len(t), 1))
        r.clips[a.get("name", f"clip_{len(r.clips)}")] = {"t": t, "R": R, "T": T}
    return r


def local_de(B, padres):
    """La matriz local de cada hueso desde las del mundo."""
    return np.stack([B[k] if p < 0 else np.linalg.inv(B[p]) @ B[k] for k, p in enumerate(padres)])


def al_juego(r):
    """El rig, de frente a +X, la izquierda a -Z, el suelo en y = 0 y el medio en z = 0: la vuelta (G) y el corrimiento,
    en el reposo y en los clips de la raiz."""
    v = r.v @ G.T
    off = np.array([0.0, -v[:, 1].min(), -0.5 * (v[:, 2].min() + v[:, 2].max())])
    M = np.eye(4)
    M[:3, :3], M[:3, 3] = G, off
    r.v = v + off
    r.bind = np.einsum("ij,njk->nik", M, r.bind)
    qG = m_a_q(G)
    for c in r.clips.values():
        for k in np.nonzero(r.padres < 0)[0]:
            c["R"][:, k] = qmul(qG, c["R"][:, k])
    return r


def hombros_al_tronco(r):
    """Los omoplatos y el pecho (AL_TRONCO), hijos del tronco y no de la base del cuello: en cada clip, el giro local de
    cada uno pasa a ser el de la base del cuello por el suyo (la misma orientacion en el mundo; solo el punto donde se
    articula deja de girar con el cuello)."""
    k_de = {n: k for k, n in enumerate(r.nombres)}
    for n in AL_TRONCO:
        k = k_de.get(n)
        if k is None or r.padres[k] < 0 or r.padres[r.padres[k]] < 0:
            continue
        base = r.padres[k]
        for c in r.clips.values():
            c["R"][:, k] = qmul(c["R"][:, base], c["R"][:, k])
        r.padres[k] = r.padres[base]
    return r


def abrir(ruta):
    """Un rig de un GLB, listo para llevarlo a otra malla: en el marco del juego y con los hombros en el tronco."""
    return hombros_al_tronco(al_juego(leer(ruta)))


def cargar(nombre):
    """Un rig de arte/fuentes/animales/rigs (caballo, hiena, aguila), listo (abrir)."""
    return abrir(os.path.join(RIGS, nombre + ".glb"))


# ------------------------------------------------------------------ llevar un rig a otra malla
def medida(v, f):
    """Lo medido de un cuadrupedo (de frente a +X, el suelo en y = 0, el medio en z = 0): sus puntos, sus medidas y el
    esqueleto simple de animales.py (donde estan la cadera, el cuello, la nuca, el hocico y la cola)."""
    P = animales.muestras(v, f)
    m = animales.medir(P)
    return P, m, animales.armar_esqueleto(P, m)


def partes(v, f, m, e):
    """La parte de cada vertice: 0 a 3, la pata (animales.PATAS: bajo el vientre, junto a su eje, y los dedos que salen
    adelante de el); 4, la cabeza con lo que sale de ella (cuernos, orejas, trompa: animales.cerca_de_la_cabeza); 5, el
    tronco con el cuello y la cola."""
    vb, r = m["vientre"], m["radio"]
    parte = np.full(len(v), 5)
    parte[animales.cerca_de_la_cabeza(v, f, e, m)] = 4
    bajo = v[:, 1] < 1.1 * vb
    dmin = np.full(len(v), np.inf)
    dx, dz = {}, {}
    for k, n in enumerate(animales.PATAS):
        eje = m["ejes"][n]
        dx[k] = v[:, 0] - np.interp(v[:, 1], eje[:, 1], eje[:, 0])
        dz[k] = np.abs(v[:, 2] - np.interp(v[:, 1], eje[:, 1], eje[:, 2]))
        dd = np.hypot(dx[k], dz[k])
        mejor = bajo & (dd < dmin) & (dd < 1.2 * r)
        parte[mejor], dmin[mejor] = k, dd[mejor]
    # Los dedos largos (la liebre) salen adelante del eje mas que el radio: abajo, sin pata y a su costado, son de la
    # pata que tienen detras. Si no, tomaban los pesos del tronco mas cercano de la referencia (el brazo) y el pie
    # seguia al hombro. La cola cuelga detras de las patas: no cambia.
    tronco, dmin = parte == 5, np.full(len(v), np.inf)
    for k in dx:
        dedo = tronco & (v[:, 1] < 0.5 * vb) & (dx[k] > 0.0) & (dx[k] < 3.0 * r) & (dz[k] < 1.2 * r) & (dx[k] < dmin)
        parte[dedo], dmin[dedo] = k, dx[k][dedo]
    return parte


def marcas(v, f, medido=None):
    """Las marcas de un cuadrupedo (de frente a +X, el suelo en y = 0, el medio en z = 0), siempre en el mismo orden."""
    P, m, e = medido or medida(v, f)
    L, A, W, vb = m["L"], m["A"], m["W"], m["vientre"]
    out = []
    for n in animales.PATAS:
        eje = m["ejes"][n]
        for y in (0.0, 0.5 * vb, vb):
            out.append([np.interp(y, eje[:, 1], eje[:, 0]), y, np.interp(y, eje[:, 1], eje[:, 2])])
    for h in ("cadera", "lomo", "pecho", "cuello", "cabeza", "hocico", "cola", "cola_2", "cola_punta"):
        out.append(e.pos[e.i(h)])
    for x in (m["xt"], m["xd"]):  # el lomo por arriba
        s = P[(np.abs(P[:, 0] - x) < 0.03 * L) & (np.abs(P[:, 2]) < 0.15 * W)]
        out.append([x, s[:, 1].max() if len(s) else m["lomo"], 0.0])
    xm = 0.5 * (m["xt"] + m["xd"])
    s = P[np.abs(P[:, 0] - xm) < 0.03 * L]
    yc = float(e.pos[e.i("lomo")][1])
    out.append([xm, s[:, 1].min() if len(s) else vb, 0.0])  # el vientre
    lado = s[np.abs(s[:, 1] - yc) < 0.08 * A]
    if len(lado):
        out += [[xm, yc, lado[:, 2].min()], [xm, yc, lado[:, 2].max()]]
    else:
        out += [[xm, yc, -0.3 * W], [xm, yc, 0.3 * W]]
    return np.array(out, float)


def warp(src, dst):
    """El warp de placas delgadas que lleva las marcas src a dst (con algo de suavizado: marcas casi juntas)."""
    from scipy.interpolate import RBFInterpolator
    esc = float(np.ptp(src, axis=0).max())
    f = RBFInterpolator(src / esc, dst, kernel="thin_plate_spline", smoothing=1e-5)
    return lambda p: f(np.asarray(p, float).reshape(-1, 3) / esc)


def pesos_de(r, vw, v, parte_ref, parte, plegar=()):
    """Los pesos de los vertices v: los del punto mas cercano de la malla de referencia deformada (vw), de la misma
    parte (partes: una pata, la cabeza o el tronco; asi la giba o la oreja grande no toman los de la pata de al lado),
    mezclados en su triangulo. plegar: huesos cuyo peso pasa a su padre (de las puntas hacia la cabeza)."""
    from scipy.spatial import cKDTree
    rng = np.random.default_rng(3)
    tri = vw[r.f]
    area = 0.5 * np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
    n = 80000
    k = rng.choice(len(r.f), n, p=area / area.sum())
    s, u = np.sqrt(rng.random(n)), rng.random(n)
    bc = np.stack([1 - s, s * (1 - u), s * u], axis=1)
    pts = np.einsum("nc,ncj->nj", bc, tri[k])
    de = parte_ref[r.f[k, np.argmax(bc, axis=1)]]  # la parte de cada muestra: la de su esquina mas cercana
    i = np.zeros(len(v), np.int64)
    for p in np.unique(parte):
        quien = np.nonzero(parte == p)[0]
        cand = np.nonzero(de == p)[0]
        if len(cand) < 20:  # la referencia no tiene esa parte: de toda la malla
            cand = np.arange(n)
        i[quien] = cand[cKDTree(pts[cand]).query(v[quien])[1]]
    W = np.zeros((len(v), len(r.nombres)))
    filas = np.arange(len(v))
    for c in range(3):
        idx = r.f[k[i], c]
        for col in range(4):
            np.add.at(W, (filas, r.juntas[idx, col]), bc[i, c] * r.pesos[idx, col])
    for h in plegar:
        p = r.padres[h]
        W[:, p] += W[:, h]
        W[:, h] = 0.0
    top = np.argsort(-W, axis=1)[:, :4]
    w = np.clip(np.take_along_axis(W, top, axis=1), 0.0, None)
    w /= np.maximum(w.sum(1, keepdims=True), 1e-9)
    return top, w


def suavizar_pesos(juntas, pesos, f, n_huesos, veces=3, k=0.5):
    """Los pesos, suavizados sobre la malla (veces, cada vertice hacia el promedio de sus vecinos en k) y de vuelta a
    los cuatro mas fuertes: el paso de un hueso a otro se reparte en varios triangulos y no en uno (con un giro grande,
    como el del cuello al pastar, uno solo se estira en punta)."""
    from scipy.sparse import coo_matrix
    n = len(juntas)
    W = np.zeros((n, n_huesos))
    np.add.at(W, (np.repeat(np.arange(n), juntas.shape[1]), juntas.ravel()), pesos.ravel())
    a = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])
    a = np.concatenate([a, a[:, ::-1]])
    A = coo_matrix((np.ones(len(a)), (a[:, 0], a[:, 1])), shape=(n, n)).tocsr()
    A.data[:] = 1.0
    grado = np.maximum(np.asarray(A.sum(axis=1)).ravel(), 1.0)[:, None]
    for _ in range(veces):
        W = (1.0 - k) * W + k * (A @ W) / grado
    top = np.argsort(-W, axis=1)[:, :4]
    w = np.clip(np.take_along_axis(W, top, axis=1), 0.0, None)
    w /= np.maximum(w.sum(1, keepdims=True), 1e-9)
    return top, w


def plegables(r):
    """Los huesos de las orejas (y lo que cuelga de ellas), de las puntas hacia la cabeza."""
    hijos_de = {}
    for k, p in enumerate(r.padres):
        hijos_de.setdefault(p, []).append(k)
    out = []
    def bajar(k):
        for c in hijos_de.get(k, []):
            bajar(c)
        out.append(k)
    for k, n in enumerate(r.nombres):
        if n.startswith(OREJAS) and not r.nombres[r.padres[k]].startswith(OREJAS):
            bajar(k)
    return out


def llevar(r, v, f, vr, fr, cuernos=False):
    """El rig r en la malla (v, f) (del marco del juego): las matrices de bind de sus huesos y los pesos de los vertices
    de la malla ya reducida (vr, fr). Devuelve tambien las alturas de la cadera (la de la referencia y la nueva)."""
    med_ref, med = medida(r.v, r.f), medida(v, f)
    w = warp(marcas(r.v, r.f, med_ref), marcas(v, f, med))
    B = r.bind.copy()
    B[:, :3, 3] = w(r.bind[:, :3, 3])
    parte_ref = partes(r.v, r.f, med_ref[1], med_ref[2])
    parte = partes(vr, fr, med[1], med[2])
    juntas, pesos = pesos_de(r, w(r.v), vr, parte_ref, parte, plegables(r) if cuernos else ())
    juntas, pesos = suavizar_pesos(juntas, pesos, fr, len(r.nombres))
    juntas, pesos = pegar_sueltas(vr, fr, juntas, pesos, parte)
    return B, juntas, pesos, float(r.bind[r.cadera, 1, 3]), float(B[r.cadera, 1, 3])


def pegar_sueltas(v, f, juntas, pesos, parte, chica=0.05):
    """Las piezas sueltas chicas (menos de chica de los vertices: los dedos del perro pastor o un trozo de la pata de la
    vaca, que la reduccion separo), cada vertice con los pesos del mas cercano de la pieza grande en su misma parte
    (partes: la misma pata). El alisado no las alcanza: con sus propios pesos, sin alisar, los dedos se separaban de la
    mano; con los del mas cercano de cualquier parte, el trozo de la pata se estiraba hasta la otra."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    from scipy.spatial import cKDTree
    a = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])
    n, lab = connected_components(coo_matrix((np.ones(len(a)), (a[:, 0], a[:, 1])), shape=(len(v), len(v))), directed=False)
    if n < 2:
        return juntas, pesos
    tam = np.bincount(lab, minlength=n)
    grande = lab == np.argmax(tam)
    juntas, pesos = juntas.copy(), pesos.copy()
    for k in np.nonzero(tam < chica * len(v))[0]:
        sel = np.nonzero(lab == k)[0]
        cand = np.nonzero(grande & (parte == np.bincount(parte[sel]).argmax()))[0]
        if not len(cand):
            cand = np.nonzero(grande)[0]
        idx = cand[cKDTree(v[cand]).query(v[sel])[1]]
        juntas[sel], pesos[sel] = juntas[idx], pesos[idx]
    return juntas, pesos


# ------------------------------------------------------------------ los clips del juego
def _clip(r, receta):
    """El clip de la referencia para una receta de MAPAS: {t, R, T}."""
    if isinstance(receta, str):
        c = r.clips[receta]
        return {"t": c["t"].copy(), "R": c["R"].copy(), "T": c["T"].copy()}
    tipo = receta[0]
    if tipo == "trozo":
        c = r.clips[receta[1]]
        dentro = (c["t"] >= receta[2] - 1e-9) & (c["t"] <= receta[3] + 1e-9)
        R, T, t = c["R"][dentro], c["T"][dentro], c["t"][dentro] - receta[2]
        n = len(t)
        u = (np.arange(1, n + 1) / n)[:, None, None]
        vuelta_R = nlerp(np.repeat(R[-1:], n, axis=0), np.repeat(R[:1], n, axis=0), u)
        vuelta_T = T[-1] + (T[0] - T[-1]) * u[:, :, 0]
        return {"t": np.concatenate([t, t[-1] + np.arange(1, n + 1) / FPS]), "R": np.concatenate([R, vuelta_R]),
                "T": np.concatenate([T, vuelta_T])}
    if tipo == "despacio":
        c = _clip(r, receta[1])
        c["t"] = c["t"] * receta[2]
        return c
    if tipo == "erguido":
        c, reposo = _clip(r, receta[1]), r.clips[receta[2]]
        media = np.stack([q_media(c["R"][:, k]) for k in range(c["R"].shape[1])])
        c["R"] = qmul(reposo["R"][0][None], qmul(qconj(media)[None], c["R"]))
        c["T"] = reposo["T"][0] + (c["T"] - c["T"].mean(0))
        c["t"] = c["t"] * receta[3]
        return c
    if tipo == "pastar":
        c, comer = _clip(r, receta[1]), r.clips[receta[2]]
        cuadro = np.round(np.linspace(0, len(comer["t"]) - 1, len(c["t"]))).astype(int)
        for k, n in enumerate(r.nombres):
            if n.lower().startswith(("mouth", "ear", "tail")):
                c["R"][:, k] = comer["R"][cuadro, k]
        return c
    raise ValueError(f"receta desconocida: {receta}")


def fk(L, R, T, padres, cadera):
    """Las matrices del mundo de cada hueso en cada cuadro (cuadros x huesos x 4 x 4): las locales de reposo L con las
    rotaciones R y la traslacion T de la cadera (los padres, antes que sus hijos)."""
    n, J = R.shape[:2]
    W = np.zeros((n, J, 4, 4))
    for k in range(J):
        M = np.tile(L[k], (n, 1, 1))
        M[:, :3, :3] = q_a_m(R[:, k])
        if k == cadera:
            M[:, :3, 3] = T
        W[:, k] = M if padres[k] < 0 else W[:, padres[k]] @ M
    return W


def q_eje(eje, grados):
    """El giro de grados alrededor de eje (... x 3, unitario)."""
    a = np.radians(np.asarray(grados, float))[..., None] * 0.5
    return np.concatenate([np.asarray(eje, float) * np.sin(a), np.cos(a) * np.ones_like(eje[..., :1])], axis=-1)


def cabeza_al_suelo(clip, B, nombres, padres, cadera, cabeza_mundo=-80.0, cuello_max=-70.0):
    """La cabeza de un clip, al suelo sin mover el cuerpo: el cuello baja en el plano del lomo (un giro alrededor del
    eje de costado, casi todo en la base, en la cruz) hasta que la boca toca el suelo en todo el clip, y la cabeza
    queda casi vertical (cabeza_mundo grados respecto de la horizontal, hasta 60 de giro propio). El cuello no pasa de
    cuello_max grados (de la cruz a la nuca): si no llega antes (el pivote de la referencia esta en la cruz, alto), la
    boca queda lo mas abajo que da esa pose, en el pasto alto. Devuelve el clip y el giro del cuello (grados)."""
    t, R, T = clip
    k_de = {n: k for k, n in enumerate(nombres)}
    boca = next((k_de[n] for n in ("mouth_tip", "nose") if n in k_de), None)
    nariz = k_de.get("nose", boca)
    cabeza = k_de.get("head")
    hombro = padres[k_de["front_scapula_l"]] if "front_scapula_l" in k_de else None
    if None in (boca, cabeza, hombro):
        return clip, 0.0
    cuello, k = [], padres[cabeza]
    while k >= 0 and k != hombro:  # de la nuca al tronco, de donde cuelgan los hombros (hombros_al_tronco)
        cuello.append(k)
        k = padres[k]
    cuello = cuello[::-1]  # de la base a la nuca
    L = local_de(B, padres)
    W = fk(L, R, T, padres, cadera)
    # El eje de costado del mundo en el marco de cada hueso: girar ahi es girar en el plano del lomo, y los giros de los
    # de arriba (alrededor del mismo eje) no lo cambian.
    eje = {c: W[:, c, 2, :3] for c in cuello + [cabeza]}
    peso = np.r_[0.8, 0.2 * np.arange(len(cuello) - 1, 0, -1) / max(1, sum(range(len(cuello))))]
    peso /= peso.sum()
    d = W[0, nariz, :3, 3] - W[0, cabeza, :3, 3]
    cabeza_reposo = float(np.degrees(np.arctan2(d[1], d[0])))
    d = W[0, cabeza, :3, 3] - W[0, cuello[0], :3, 3]
    g_max = min(0.0, cuello_max - float(np.degrees(np.arctan2(d[1], d[0]))))
    suelo = 0.03 * B[cadera, 1, 3]

    def posar(g):
        R2 = R.copy()
        giros = [(c, w * g) for c, w in zip(cuello, peso)]
        giros.append((cabeza, float(np.clip(cabeza_mundo - cabeza_reposo - g, -60.0, 60.0))))
        for c, a in giros:
            R2[:, c] = qmul(R[:, c], q_eje(eje[c], np.full(len(R), a)))
        return R2

    def altura(g):
        return float(fk(L, posar(g), T, padres, cadera)[:, boca, 1, 3].min())

    if altura(g_max) > suelo:
        return (t, posar(g_max), T), g_max
    lo, hi = 0.0, g_max  # lo: todavia arriba; hi: ya en el suelo
    for _ in range(14):
        mid = 0.5 * (lo + hi)
        lo, hi = (mid, hi) if altura(mid) > suelo else (lo, mid)
    return (t, posar(hi), T), hi


# ------------------------------------------------------------------ la liebre: sus clips, de poses (rig de la hiena)
# La liebre no camina: se sienta en cuclillas y salta (docs/PLAN_BIBLIOTECAS_Y_MONTURA.md, fase 2). Cada pose dice, en el
# plano del lomo (grados; +, hacia arriba y atras):
# - cuerpo: la inclinacion del lomo (+, el pecho arriba; None, la que deja las cuatro patas en el suelo);
# - cuello, cabeza, oreja y cola: su giro desde el de reposo, cada uno sobre el anterior (la cola, sobre el lomo): sus
#   huesos no siguen el eje de la malla (la cola de la hiena cuelga; la de la liebre sale atras);
# - del y tras: el angulo en el mundo (desde +X, el frente; -90, abajo) de cada tramo de las patas de adelante (brazo,
#   antebrazo, mano, dedos) y de atras (muslo, pierna, pie desde el corvejon, dedos): asi un pie plano es 0 aunque el
#   cuerpo se incline. adelanto: la de adelante izquierda, mas adelante que la derecha (no apoyan juntas);
# - apoyo: lo que toca el suelo (las cuatro, "del" o "tras"); aire, si nada: lo que queda el pie mas bajo sobre el
#   suelo, en altos de la cadera de reposo.
LIEBRE_GIROS = {  # los huesos de cada giro y cuanto del suyo toma cada uno (el cuello se dobla en dos: al comer, baja)
    "cuello": (("Spine_3", 0.5), ("Spine_4", 1.0)), "cabeza": (("Head", 1.0),), "oreja": (("Ear_L", 1.0), ("Ear_R", 1.0)),
    "cola": (("Tail_Base", 1.0),),
}
LIEBRE_TRAMOS = {
    "del": ("Front_Leg_Upper", "Front_Leg_Lower", "Front_Leg_Ankle", "Front_Leg_Foot"),
    "tras": ("Back_Leg_Upper", "Back_Leg_Lower", "Back_Leg_Ankle", "Back_Leg_Foot"),
}
LIEBRE_PIES = {"del": ("Front_Leg_Ankle", "Front_Leg_Foot", "Front_Leg_Tip"),
               "tras": ("Back_Leg_Ankle", "Back_Leg_Foot", "Back_Leg_Foot_1", "Back_Leg_Tip")}
LIEBRE_POSES = {
    # Sentada (la foto del usuario): las traseras en cuclillas (el muslo adelante, la pierna atras y el pie entero en el
    # suelo, del talon a los dedos), las de adelante derechas bajo el pecho, el lomo apenas inclinado y las orejas paradas.
    # El talon, bajo la grupa (el muslo adelante, a lo largo del vientre): si queda atras, la pierna asoma como un palo.
    "sentada": dict(cuerpo=None, cuello=10, cabeza=-5, oreja=0, cola=0, del_=(-95, -90, -80, -5),
                    tras=(0, -131, 0, 0), apoyo="ambas"),
    # Alerta: sentada, mas erguida, con la cabeza alta.
    "alerta": dict(cuerpo=None, cuello=25, cabeza=0, oreja=-8, cola=0, del_=(-95, -90, -80, -5),
                   tras=(-10, -128, 0, 0), apoyo="ambas"),
    # Comiendo: las traseras igual, las de adelante dobladas (el codo atras, el antebrazo adelante: el pecho baja) y la
    # boca en el pasto (la cabeza a unos -70 grados).
    "comiendo": dict(cuerpo=None, cuello=-68, cabeza=18, oreja=25, cola=0, del_=(-165, -20, -5, -5),
                     tras=(0, -131, 0, 0), apoyo="ambas"),
    # Mirando: agachada como al comer (las manos no se mueven), con la cabeza alta.
    "mirando": dict(cuerpo=None, cuello=5, cabeza=-5, oreja=-5, cola=0, del_=(-165, -20, -5, -5),
                    tras=(0, -131, 0, 0), apoyo="ambas"),
    # El empuje: las traseras se estiran atras (los dedos, todavia en el suelo), el cuerpo se alarga y las de adelante
    # van adelante.
    "empuje": dict(cuerpo=6, cuello=-5, cabeza=0, oreja=25, cola=10, del_=(-35, -45, -55, -20),
                   tras=(-110, -130, -145, -170), apoyo="tras"),
    # En el aire, estirada: las de adelante buscan el suelo y las traseras quedan atras.
    "vuelo": dict(cuerpo=-4, cuello=0, cabeza=0, oreja=35, cola=15, del_=(-55, -65, -70, -15),
                  tras=(-140, -160, -165, -175), aire=0.12),
    # Cae sobre las de adelante (una antes que la otra) y las traseras vienen por debajo.
    "aterrizaje": dict(cuerpo=-6, cuello=12, cabeza=-5, oreja=30, cola=10, del_=(-110, -85, -75, -5),
                       tras=(-65, -105, -80, -30), apoyo="del", adelanto=10),
    # Al galope, recogida: las traseras caen delante de las de adelante (la huella de la liebre) y las de adelante se van
    # atras, dobladas.
    "recogida": dict(cuerpo=8, cuello=5, cabeza=-5, oreja=30, cola=10, del_=(-115, -150, -170, -175),
                     tras=(-20, -115, -30, 0), apoyo="tras"),
}
# Los clips: lo que dura cada uno (s) y sus poses en orden, en la fraccion de la vuelta en que llega cada una (la ultima
# vuelve a la primera). El salto (caminar): sentada, y en la ventana del salto (HOP_FROM a HOP_TO de src/sim/anim_index.h,
# la misma con que el juego la avanza: anim_hop_frame) empuja, vuela, cae sobre las manos y se vuelve a sentar
# (LIEBRE_SALTO, de 0 a 1 en la ventana). Al trote y al galope, saltos seguidos.
LIEBRE_SALTO = [("empuje", 0.22), ("vuelo", 0.48), ("aterrizaje", 0.72)]
LIEBRE_CLIPS = {
    "sentada": (3.0, [("sentada", 0.0), ("sentada", 0.5), ("alerta", 0.6), ("alerta", 0.8), ("sentada", 0.9)]),
    "comiendo": (2.4, [("comiendo", 0.0), ("comiendo", 0.35), ("mirando", 0.5), ("mirando", 0.7), ("comiendo", 0.85)]),
    "salto": (0.75, None),
    "saltos": (0.40, [("recogida", 0.0), ("empuje", 0.25), ("vuelo", 0.5), ("aterrizaje", 0.75)]),
    "carrera": (0.30, [("recogida", 0.0), ("empuje", 0.25), ("vuelo", 0.5), ("aterrizaje", 0.75)]),
}
ANIM_INDEX_H = os.path.join(ROOT, "src", "sim", "anim_index.h")


def ventana_del_salto():
    """HOP_FROM y HOP_TO de src/sim/anim_index.h: la parte del clip caminar de la liebre en que salta."""
    import re
    texto = open(ANIM_INDEX_H, encoding="utf-8").read()
    return tuple(float(re.search(rf"#define {n} ([0-9.]+)f", texto).group(1)) for n in ("HOP_FROM", "HOP_TO"))


def liebre_claves(nombre):
    """Las poses de un clip de LIEBRE_CLIPS con su tiempo (s), de la primera a la primera de vuelta."""
    dura, claves = LIEBRE_CLIPS[nombre]
    if claves is None:  # el salto, en su ventana
        a, b = ventana_del_salto()
        claves = [("sentada", 0.0), ("sentada", a)] + [(p, a + (b - a) * x) for p, x in LIEBRE_SALTO] + [("sentada", b)]
    return [(p, x * dura) for p, x in claves] + [(claves[0][0], dura)]


def _rz(grados):
    a = np.radians(grados)
    c, s = np.cos(a), np.sin(a)
    return np.array([[c, -s, 0.0], [s, c, 0.0], [0.0, 0.0, 1.0]])


def liebre_pose(B, nombres, padres, cadera, pose, cuerpo=None):
    """Una pose de LIEBRE_POSES en el esqueleto B: las rotaciones locales (huesos x 4) y la traslacion de la cadera."""
    k_de = {n: k for k, n in enumerate(nombres)}
    J = len(nombres)
    P0 = B[:, :3, 3]
    hijo = {}
    for k, p in enumerate(padres):
        hijo.setdefault(int(p), k)
    L = local_de(B, padres)
    phi = np.zeros(J)
    fijo = np.zeros(J, bool)

    def girar(n, grados):  # su giro en el mundo, desde el de reposo
        k = k_de.get(n)
        if k is not None:
            phi[k], fijo[k] = grados, True

    def tramo(n, theta):  # el tramo (de su cabeza a la de su hijo) a theta grados en el mundo
        k = k_de.get(n)
        if k is not None and k in hijo:
            d = P0[hijo[k]] - P0[k]
            girar(n, theta - np.degrees(np.arctan2(d[1], d[0])))

    inclina = pose["cuerpo"] if cuerpo is None else cuerpo
    giro = {"cuello": pose["cuello"], "cola": inclina + pose["cola"]}
    giro["cabeza"] = giro["cuello"] + pose["cabeza"]
    giro["oreja"] = giro["cabeza"] + pose["oreja"]
    for n, g in giro.items():
        for h, parte in LIEBRE_GIROS[n]:  # parte: del lomo (0) a su giro entero (1)
            girar(h, inclina + parte * (g - inclina))
    for lado, mas in (("_L", pose.get("adelanto", 0.0)), ("_R", 0.0)):
        for h, a in zip(LIEBRE_TRAMOS["del"], pose["del_"]):
            tramo(h + lado, a + mas)
        for h, a in zip(LIEBRE_TRAMOS["tras"], pose["tras"]):
            tramo(h + lado, a)
    Rw = np.zeros((J, 3, 3))
    P = np.zeros((J, 3))
    for k in range(J):
        p = padres[k]
        if not fijo[k]:  # el lomo se inclina entero; lo demas sigue a su padre
            phi[k] = inclina if (p >= 0 and padres[p] < 0) or k == cadera else (phi[p] if p >= 0 else 0.0)
        Rw[k] = _rz(phi[k]) @ B[k, :3, :3]
        P[k] = B[k, :3, 3] if p < 0 else P[p] + Rw[p] @ L[k, :3, 3]
    R = np.array([m_a_q(Rw[k] if padres[k] < 0 else Rw[padres[k]].T @ Rw[k]) for k in range(J)])
    return R, P


def _pies(nombres, que):
    return [k for k, n in enumerate(nombres) if any(n.startswith(h) for h in LIEBRE_PIES[que])]


def _apoyo(nombres, pose):
    """Los pies que apoyan en una pose: los cuatro, los de adelante, los de atras o, en el aire, ninguno."""
    if "aire" in pose:
        return []
    return {"del": _pies(nombres, "del"), "tras": _pies(nombres, "tras")}.get(pose.get("apoyo"),
                                                                            _pies(nombres, "del") + _pies(nombres, "tras"))


def liebre_pose_al_suelo(B, nombres, padres, cadera, pose):
    """La pose con sus apoyos en el suelo: la inclinacion que deja las dos patas abajo (cuerpo None) y la cadera a la
    altura que pone lo mas bajo de los pies que apoyan donde estaban en reposo (en el aire, el pie mas bajo a aire altos
    de la cadera de reposo sobre el). Devuelve las rotaciones, la traslacion de la cadera y donde queda cada hueso."""
    del_, tras = _pies(nombres, "del"), _pies(nombres, "tras")
    suelo = float(B[del_ + tras, 1, 3].min())
    inclina = pose["cuerpo"]
    if inclina is None:  # la que iguala lo mas bajo de las de adelante y de las de atras
        lo, hi = -30.0, 70.0
        for _ in range(30):
            mid = 0.5 * (lo + hi)
            _, P = liebre_pose(B, nombres, padres, cadera, pose, mid)
            lo, hi = (mid, hi) if P[del_, 1].min() < P[tras, 1].min() else (lo, mid)
        inclina = 0.5 * (lo + hi)
    R, P = liebre_pose(B, nombres, padres, cadera, pose, inclina)
    apoyo = _apoyo(nombres, pose) or del_ + tras
    dy = suelo - float(P[apoyo, 1].min()) + pose.get("aire", 0.0) * float(B[cadera, 1, 3])
    T = local_de(B, padres)[cadera][:3, 3].copy()
    p = padres[cadera]
    T += (np.linalg.inv(B[p, :3, :3]) if p >= 0 else np.eye(3)) @ np.array([0.0, dy, 0.0])
    return R, T, P + [0.0, dy, 0.0]


def _puntas(B, nombres, malla, por_hueso=40):
    """Puntos de la malla de los pies (los vertices de cada hueso de LIEBRE_PIES, hasta por_hueso), en el marco de su
    hueso: los dedos pasan el ultimo hueso y, al doblarse la muneca, bajan mas que las juntas."""
    v, juntas, pesos = malla
    dom = juntas[np.arange(len(v)), np.argmax(pesos, axis=1)]
    ks, ps = [], []
    for k in sorted(set(_pies(nombres, "del") + _pies(nombres, "tras"))):
        sel = np.nonzero(dom == k)[0]
        sel = sel[np.linspace(0, len(sel) - 1, min(len(sel), por_hueso)).astype(int)] if len(sel) else sel
        loc = (np.linalg.inv(B[k]) @ np.column_stack([v[sel], np.ones(len(sel))]).T).T
        ks += [k] * len(sel)
        ps.append(loc)
    return np.array(ks, np.int64), (np.concatenate(ps) if ps else np.zeros((0, 4)))


def liebre_clip(B, nombres, padres, cadera, nombre, malla=None):
    """Un clip de LIEBRE_CLIPS a FPS: de una pose a la siguiente con nlerp y un arranque y una llegada suaves. En cada
    cuadro, los pies que apoyan en las dos poses siguen en el suelo y ninguno lo atraviesa (de una pose a otra, las
    patas que se doblan o se estiran bajaban hasta 10 cm de mas); con la malla (v, juntas, pesos), tampoco los dedos
    (hasta 1 cm: lo que ya baja la malla de un pie apoyado)."""
    claves = liebre_claves(nombre)
    pk, pp = _puntas(B, nombres, malla) if malla is not None else (np.zeros(0, np.int64), np.zeros((0, 4)))
    poses = [liebre_pose_al_suelo(B, nombres, padres, cadera, LIEBRE_POSES[p]) for p, _ in claves]
    apoyos = [set(_apoyo(nombres, LIEBRE_POSES[p])) for p, _ in claves]
    pies = _pies(nombres, "del") + _pies(nombres, "tras")
    patas = [k for k, n in enumerate(nombres) if "_Leg_" in n]  # con el codo o la rodilla doblados, tambien bajan
    suelo = float(B[pies, 1, 3].min())
    L = local_de(B, padres)
    p = padres[cadera]
    arriba = (np.linalg.inv(B[p, :3, :3]) if p >= 0 else np.eye(3)) @ np.array([0.0, 1.0, 0.0])
    tk = np.array([s for _, s in claves])
    t = np.arange(int(round(tk[-1] * FPS)) + 1) / FPS
    R = np.zeros((len(t), len(nombres), 4))
    T = np.zeros((len(t), 3))
    for i, s in enumerate(t):
        j = min(int(np.searchsorted(tk, s, side="right")) - 1, len(tk) - 2)
        u = float(np.clip((s - tk[j]) / max(tk[j + 1] - tk[j], 1e-9), 0.0, 1.0))
        u = u * u * (3.0 - 2.0 * u)
        R[i] = nlerp(poses[j][0], poses[j + 1][0], u)
        T[i] = poses[j][1] * (1.0 - u) + poses[j + 1][1] * u
        W = fk(L, R[i:i + 1], T[i:i + 1], padres, cadera)[0]
        y = W[:, 1, 3]
        comun = sorted(apoyos[j] & apoyos[j + 1])
        dy = max(suelo - float(y[comun].min()) if comun else 0.0, suelo - float(y[patas].min()))
        if len(pk):
            dy = max(dy, -0.01 - float(np.einsum("nj,nj->n", W[pk, 1], pp).min()))
        T[i] += dy * arriba
    return t, R, T


def clips_de(r, mapa, suyos, h_ref, h_nueva, B, malla=None):
    """Los clips del juego (los de suyos que la referencia tiene en su mapa): {nombre: (t, R, T)}, con la traslacion
    de la cadera a la escala de su altura, las marchas a su ritmo y, en los de receta "pastar", la cabeza al suelo
    (cabeza_al_suelo); los de receta "liebre", de sus poses (liebre_clip, con la malla: v, juntas, pesos).
    clips_de.cuellos: el giro del cuello de cada uno de los de pastar (grados)."""
    k = h_nueva / h_ref
    ritmo = float(np.sqrt(k))
    reposo_ref = local_de(r.bind, r.padres)[r.cadera][:3, 3]
    cadera_reposo = local_de(B, r.padres)[r.cadera][:3, 3]
    out, clips_de.cuellos = {}, {}
    for nombre in sorted(suyos):
        if nombre not in mapa:
            continue
        if isinstance(mapa[nombre], tuple) and mapa[nombre][0] == "liebre":  # de poses, ya en su esqueleto y su ritmo
            out[nombre] = liebre_clip(B, r.nombres, r.padres, r.cadera, mapa[nombre][1], malla)
            continue
        c = _clip(r, mapa[nombre])
        t = c["t"] * (ritmo if nombre in MARCHAS else 1.0)
        out[nombre] = (t, c["R"], cadera_reposo + k * (c["T"] - reposo_ref))
        if isinstance(mapa[nombre], tuple) and mapa[nombre][0] == "pastar":
            out[nombre], clips_de.cuellos[nombre] = cabeza_al_suelo(out[nombre], B, r.nombres, r.padres, r.cadera)
    return out


def posar(B, padres, cadera, v, juntas, pesos, clip, t):
    """Los vertices v (en bind, con sus cuatro huesos y pesos) en el cuadro de t segundos de un clip (t, R, T): para
    mirar un clip sin el juego (vista_clip)."""
    tc, R, T = clip
    i = min(int(round(t * FPS)), len(tc) - 1)
    W = fk(local_de(B, padres), R[i:i + 1], T[i:i + 1], padres, cadera)[0]
    S = W @ np.linalg.inv(B)
    vh = np.column_stack([v, np.ones(len(v))])
    out = np.zeros((len(v), 3))
    for c in range(juntas.shape[1]):
        out += pesos[:, c, None] * np.einsum("nij,nj->ni", S[juntas[:, c]], vh)[:, :3]
    return out


def vista_clip(B, padres, cadera, v, f, juntas, pesos, caras, clip, ruta, cuadros=8, mira=(0.0, 0.0, -1.0)):
    """Una tira de cuadros de un clip, de lado (patron.render), con la linea del suelo: para ver que las patas apoyan."""
    from PIL import Image, ImageDraw
    tc = clip[0]
    poses = [posar(B, padres, cadera, v, juntas, pesos, clip, tc[-1] * k / cuadros) for k in range(cuadros)]
    todos = np.concatenate(poses)
    pad = 0.1 * float(np.ptp(todos[:, 0]))
    caja = (todos[:, 0].min() - pad, todos[:, 0].max() + pad, -0.05, todos[:, 1].max() + pad)
    tira = Image.new("RGB", (240 * cuadros, 240), (236, 236, 236))
    for k, p in enumerate(poses):
        im, _ = patron.render([(p, f, caras)], np.array(mira, float), 240, 240, caja=caja)
        d = ImageDraw.Draw(im)
        y0 = 240 / 2 - (0.0 - (caja[2] + caja[3]) / 2) * min(240 / (caja[1] - caja[0]), 240 / (caja[3] - caja[2])) * 0.88
        d.line([(0, y0), (240, y0)], fill=(90, 140, 90))
        d.text((4, 4), f"{tc[-1] * k / cuadros:.2f} s", fill=(0, 0, 0))
        tira.paste(im, (240 * k, 0))
    tira.save(ruta)


# ------------------------------------------------------------------ el GLB
def escribir(nombres, padres, B, cadera, pos, nor, col, juntas, pesos, clips, nombre, uv=None, imagen=None):
    """El GLB de un animal con su esqueleto (B: la matriz de bind de cada hueso en el mundo; los nodos, en esa pose)
    y sus clips ({nombre: (t, R, T)}: la rotacion local de cada hueso y la traslacion local de la cadera). Con uv (una
    por vertice) e imagen (PIL), su textura, con el filtro al mas cercano (pixelada, como la de la gente: los brutos)."""
    buf = bytearray()
    views, accs = [], []

    def accesor(a, ctype, tipo, target=None, normalized=False, minmax=False):
        a = np.ascontiguousarray(a)
        while len(buf) % 4:
            buf.append(0)
        views.append({"buffer": 0, "byteOffset": len(buf), "byteLength": a.nbytes, **({"target": target} if target else {})})
        buf.extend(a.tobytes())
        d = {"bufferView": len(views) - 1, "componentType": ctype, "count": len(a), "type": tipo}
        if normalized:
            d["normalized"] = True
        if minmax:
            d["min"] = np.atleast_1d(a.min(axis=0)).tolist()
            d["max"] = np.atleast_1d(a.max(axis=0)).tolist()
        accs.append(d)
        return len(accs) - 1

    rgba = col if col.shape[1] == 4 else np.column_stack([col, np.full(len(col), 255)])  # el alfa: la capa del pelaje
    attrs = {"POSITION": accesor(pos.astype(np.float32), 5126, "VEC3", 34962, minmax=True),
             "NORMAL": accesor(nor.astype(np.float32), 5126, "VEC3", 34962),
             "COLOR_0": accesor(rgba.astype(np.uint8), 5121, "VEC4", 34962, normalized=True),
             "JOINTS_0": accesor(juntas.astype(np.uint8), 5121, "VEC4", 34962),
             "WEIGHTS_0": accesor(pesos.astype(np.float32), 5126, "VEC4", 34962)}
    if uv is not None:
        attrs["TEXCOORD_0"] = accesor(uv.astype(np.float32), 5126, "VEC2", 34962)
    img_vista = None
    if imagen is not None:
        import io
        png = io.BytesIO()
        imagen.save(png, format="PNG", optimize=True)
        while len(buf) % 4:
            buf.append(0)
        views.append({"buffer": 0, "byteOffset": len(buf), "byteLength": len(png.getvalue())})
        buf.extend(png.getvalue())
        img_vista = len(views) - 1
    L = local_de(B, padres)
    q0 = [m_a_q(m[:3, :3]) for m in L]
    nodes = []
    for k, n in enumerate(nombres):
        nd = {"name": n, "translation": [float(x) for x in L[k][:3, 3]], "rotation": [float(x) for x in q0[k]]}
        hijos = [int(c) for c in np.nonzero(padres == k)[0]]
        if hijos:
            nd["children"] = hijos
        nodes.append(nd)
    nodes.append({"name": "cuerpo", "mesh": 0, "skin": 0})
    ibm = np.linalg.inv(B)
    ibm_acc = accesor(np.stack([m.T.reshape(-1) for m in ibm]).astype(np.float32), 5126, "MAT4")
    anims = []
    for clip, (t, R, T) in clips.items():
        entrada = accesor(t.astype(np.float32).reshape(-1, 1), 5126, "SCALAR", minmax=True)
        R = R.copy()
        for c in range(1, len(R)):  # el camino corto de un cuadro al siguiente
            R[c][np.sum(R[c] * R[c - 1], axis=1) < 0] *= -1
        samplers, channels = [], []
        for k in range(len(nombres)):
            samplers.append({"input": entrada, "output": accesor(R[:, k].astype(np.float32), 5126, "VEC4"),
                             "interpolation": "LINEAR"})
            channels.append({"sampler": len(samplers) - 1, "target": {"node": k, "path": "rotation"}})
        samplers.append({"input": entrada, "output": accesor(T.astype(np.float32), 5126, "VEC3"), "interpolation": "LINEAR"})
        channels.append({"sampler": len(samplers) - 1, "target": {"node": int(cadera), "path": "translation"}})
        anims.append({"name": clip, "samplers": samplers, "channels": channels})
    raices = [int(k) for k in np.nonzero(padres < 0)[0]]
    doc = {"asset": {"version": "2.0", "generator": "tools/modelos/rigs.py"},
           "scene": 0, "scenes": [{"nodes": raices + [len(nodes) - 1]}], "nodes": nodes,
           "meshes": [{"name": nombre, "primitives": [{"attributes": attrs, "mode": 4}]}],
           "skins": [{"joints": list(range(len(nombres))), "skeleton": raices[0], "inverseBindMatrices": ibm_acc}],
           "animations": anims, "accessors": accs, "bufferViews": views, "buffers": [{"byteLength": len(buf)}]}
    if img_vista is not None:
        doc["meshes"][0]["primitives"][0]["material"] = 0
        doc["materials"] = [{"name": nombre, "pbrMetallicRoughness": {"baseColorTexture": {"index": 0},
                                                                     "metallicFactor": 0.0, "roughnessFactor": 1.0}}]
        doc["textures"] = [{"source": 0, "sampler": 0}]
        doc["samplers"] = [{"magFilter": 9728, "minFilter": 9728}]
        doc["images"] = [{"bufferView": img_vista, "mimeType": "image/png"}]
    js = json.dumps(doc, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    while len(buf) % 4:
        buf.append(0)
    total = 12 + 8 + len(js) + 8 + len(buf)
    return struct.pack("<III", 0x46546C67, 2, total) + struct.pack("<II", len(js), 0x4E4F534A) + js + \
        struct.pack("<II", len(buf), 0x004E4942) + bytes(buf)


# ------------------------------------------------------------------ armar un id con un rig de referencia
def cruz_de(v, f):
    """La altura a la cruz (de frente a +X, el suelo en y = 0, el medio en z = 0): lo mas alto del lomo sobre la parte
    de atras de las patas de adelante (donde la busca piezas.py en la vista de lado), sin el cuello, que sale delante."""
    P = animales.muestras(v, f)
    m = animales.medir(P)
    x = m["xd"] - 0.5 * m["radio"]
    s = P[(np.abs(P[:, 0] - x) < 0.025 * m["L"]) & (np.abs(P[:, 2]) < 0.2 * m["W"])]
    return float(s[:, 1].max())


def con_asiento(B, nombres, padres, clips, asiento):
    """El hueso asiento de una montura: donde va la pelvis del jinete (jinete.asiento_de), hijo del hueso del tronco
    mas cercano a lo largo (asi sube y baja con el lomo al galope), sin pesos y quieto en su padre en cada clip. El
    juego pone ahi la silla y al jinete (props_bone_point)."""
    tronco = [k for k, n in enumerate(nombres) if n in ("hips", "spine_1", "spine_2", "spine_3", "Hips", "Spine", "Spine1",
                                                        "Spine2", "Spine3")]
    if not tronco:
        return B, nombres, padres, clips
    padre = min(tronco, key=lambda k: abs(B[k, 0, 3] - asiento[0]))
    M = B[padre].copy()
    M[:3, 3] = asiento
    quieto = np.array([0.0, 0.0, 0.0, 1.0])
    clips = {n: (t, np.concatenate([R, np.tile(quieto, (len(R), 1, 1))], axis=1), T) for n, (t, R, T) in clips.items()}
    return np.concatenate([B, M[None]]), nombres + ["asiento"], np.append(padres, padre), clips


def armar(malla_t, it, rig, nombre_rig, cruz=None, cuernos=False, mapa=None, valle=False, log=print):
    """Como animales.armar (su tris_max, el color con la luz horneada), con el esqueleto, los pesos y los clips del rig
    de referencia. La medida: la altura a la cruz (cruz, docs/TAMANOS.md) o, sin ella, el alto del inventario; lo demas
    sale de la malla (armar.ultimo["medidas"]: la caja que resulta, para el inventario). mapa: lo que cambia de MAPAS
    para este animal (el elefante pasta con la trompa: idle). Las monturas (uso:montable) llevan el hueso asiento
    (con_asiento; valle: entre las gibas del camello bactriano)."""
    import lowres
    _, alto, _ = (float(x) for x in it["medidas_m"].split("x"))
    tmax = int(it["tris_max"]) or 800
    v, f, col = malla_t
    v = v - [0.0, v[:, 1].min(), 0.5 * (v[:, 2].min() + v[:, 2].max())]
    s = cruz / cruz_de(v, f) if cruz else alto / float(np.ptp(v[:, 1]))
    v = v * s
    m = animales.medir(animales.muestras(v, f))
    v = v - [0.5 * (m["xd"] + m["xt"]), 0.0, 0.0]
    vr, fr, cr = animales.reducir(v, f, col, tmax)
    B, juntas, pesos, h_ref, h_nueva = llevar(rig, v, f, vr, fr, cuernos)
    filas, _ = animales.indice.load_clips()
    suyos = {c["clip"] for c in filas if c["rig"] == "cuadrupedo" and any(animales.indice.matches(it, x) for x in c["filtros"])}
    padres, nombres = rig.padres, list(rig.nombres)
    clips = clips_de(rig, {**MAPAS[nombre_rig], **(mapa or {})}, suyos, h_ref, h_nueva, B, (vr, juntas, pesos))
    if "uso:montable" in it["tags"]:
        B, nombres, padres, clips = con_asiento(B, nombres, padres, clips, jinete.asiento_de(v, f, valle=valle))
    tri = vr[fr]
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    sol = np.array(lowres.SUN, float)
    sol /= np.linalg.norm(sol)
    luz = 0.72 + 0.38 * np.clip(n @ sol, 0.0, 1.0)
    alfa = None
    if cr.shape[1] == 4:  # el pelaje: la capa de cada cara, la de la mayoria de sus vertices (src/sim/coats.h)
        c = np.round(cr[:, 3]).astype(np.int64)[fr]
        alfa = np.where(c[:, 0] == c[:, 1], c[:, 0], c[:, 2])
        cr = cr[:, :3]
    caras = np.clip(cr[fr].mean(axis=1) * luz[:, None], 0, 255)
    col = np.repeat(caras, 3, axis=0)
    if alfa is not None:
        col = np.column_stack([col, np.repeat(alfa, 3)])
    datos = escribir(nombres, padres, B, rig.cadera, tri.reshape(-1, 3), lowres.normales_aristas(vr, fr).reshape(-1, 3),
                     col, juntas[fr].reshape(-1, 4), pesos[fr].reshape(-1, 4), clips, it["id"])
    c = vr.max(0) - vr.min(0)
    armar.ultimo = dict(B=B, nombres=nombres, padres=padres, v=vr, f=fr, m=m, juntas=juntas, pesos=pesos,
                        medidas=f"{c[2]:.2f}x{c[1]:.2f}x{c[0]:.2f}", cadera=rig.cadera, caras=caras, clips=clips)
    faltan = sorted(suyos - set(clips))
    cuellos = ", ".join(f"{n} con el cuello a {g:.0f} grados" for n, g in sorted(clips_de.cuellos.items()))
    log(f"{it['id']}: {len(fr)} triangulos, {c[0]:.2f} x {c[1]:.2f} x {c[2]:.2f} m (largo x alto x ancho), "
        f"cadera a {h_nueva:.2f} m, rig {nombre_rig}, {len(clips)} clips" + (f" (sin {', '.join(faltan)})" if faltan else "")
        + (f"; {cuellos}" if cuellos else ""))
    return datos, len(fr)


# ------------------------------------------------------------------ los animales de Better animals
MEJORES_DIR = os.path.join(ROOT, "arte", "fuentes", "animales", "mejores")
IMAGENES = os.path.join(ROOT, "arte", "fuentes", "animales", "imagenes")
PINTADAS = os.path.join(ROOT, "arte", "modelos", "para_riggear")
# id: (de donde vino la malla en IMPORTED/Better animals/Modelos, rig, altura a la cruz en m (docs/TAMANOS.md; None: el
# alto del inventario, la giba del camello), color, opciones). La malla, en arte/fuentes/animales/mejores/<lo ultimo
# del id>.glb. El color: (clave, sufijo) de la imagen de referencia (animales.imagen_de: la de silueta mas parecida),
# "pintada" (el de su malla de arte/modelos/para_riggear: no hay imagen del caballo ni del lobo; su pintada de
# Hunyuan3D-2 Paint sale de la vista de costado de la hoja de tres vistas de esa malla, en arte/referencias, y si esta,
# manda: preparar), un RGB liso (el
# mastin y el oso, como antes) o ("pelaje", especie): las capas de su pelaje (color_de_capas), que el juego pinta con
# el de cada animal (src/sim/coats.h); esas mallas no se alisan. Opciones: cuernos (los huesos de las orejas de la
# referencia, plegados en la cabeza: ahi caen los cuernos, que no se mueven; en la oveja, tambien la capa de los
# cuernos) y mapa (lo que cambia de MAPAS).
MEJORES = {
    "animal.montura.caballo_estepario": ("24_11/white_mesh(5)", "caballo", 1.58, "pintada", {}),
    "animal.montura.caballo_estepario_2": ("25_11/white_mesh(8)", "caballo", 1.58, "pintada", {}),
    "animal.montura.caballo_estepario_3": ("24_11/hy3d-model", "caballo", 1.58, "pintada", {}),
    "animal.montura.caballo_guerra": ("25_11/white_mesh(1)", "caballo", 1.75, "pintada", {}),
    "animal.montura.burro": ("24_11/white_mesh", "caballo", 1.55, ("steppe donkey", ""), {}),
    "animal.montura.burro_2": ("25_11/hy3d-model(3)", "caballo", 1.55, ("steppe donkey", "-1"), {}),
    "animal.montura.camello_bactriano": ("24_11/hy3d-model(1)", "caballo", None, ("Bactrian camel", ""), {"valle": True}),
    "animal.montura.dromedario": ("24_11/hy3d-model(2)", "caballo", 2.00, ("dromedary camel", "-1"), {}),
    "animal.montura.elefante_guerra": ("25_11/hy3d-model(5)", "caballo", 3.20, ("war elephant", "-1"),
                                       {"mapa": {"pastar": "Idle", "atacar": "Rear"}}),
    "animal.ganado.buey": ("25_11/white_mesh(9)", "caballo", 1.88, ("draft ox", ""), {"cuernos": True}),
    "animal.ganado.vaca": ("24_11/white_mesh(2)", "caballo", 1.62, ("steppe herd cow", ""), {}),
    "animal.ganado.perro_pastor": ("24_11/white_mesh(3)", "hiena", 0.78, (178, 142, 98), {}),
    "animal.salvaje.lobo": ("24_11/white_mesh(1)", "hiena", 0.85, "pintada", {}),
    "animal.salvaje.oso": ("25_11/white_mesh", "hiena", 1.50, (96, 68, 44), {}),
    "animal.salvaje.hiena": ("25_11/white_mesh(6)", "hiena", 0.90, ("striped hyena", ""), {}),
    "animal.salvaje.zorro": ("25_11/white_mesh(7)", "hiena", 0.50, ("red fox", "-1"), {}),
    "animal.salvaje.gacela": ("25_11/hy3d-model(4)", "caballo", 0.80, ("goitered gazelle", ""), {"cuernos": True}),
    # Las del 27/11 (docs/PLAN_BIBLIOTECAS_Y_MONTURA.md, fase 2): con pelaje.
    "animal.ganado.oveja": ("27_11/hy3d-model", "caballo", 0.85, ("pelaje", "SHEEP"), {"cuernos": True}),
    "animal.ganado.oveja_2": ("27_11/white_mesh", "caballo", 0.85, ("pelaje", "SHEEP"), {}),
    "animal.salvaje.liebre": ("27_11/hy3d-model(1)", "hiena", 0.40, ("pelaje", "HARE"),
                              {"mapa": {"idle": ("liebre", "sentada"), "pastar": ("liebre", "comiendo"),
                                        "caminar": ("liebre", "salto"), "trotar": ("liebre", "saltos"),
                                        "galopar": ("liebre", "carrera")}}),
}
# Las variantes nuevas (id_2) que no estaban en el inventario: una fila como la de su especie.
VARIANTES = {"animal.montura.burro_2": "animal.montura.burro", "animal.ganado.oveja_2": "animal.ganado.oveja"}
NOTA = ("Malla de IMPORTED/Better animals/Modelos ({origen}.glb), con el esqueleto y los clips del rig de referencia "
        "{rig} (tools/modelos/rigs.py).")
DEL_RIG = {"caballo": "del caballo", "hiena": "de la hiena", "aguila": "del águila"}
NOTA_PELAJE = "Con pelajes: cada animal pinta sus capas con el suyo (src/sim/coats.h); la malla, sin alisar."
MEDIDAS = "Medidas: {cruz} m a la cruz, la de los ejemplares más grandes de la especie (docs/TAMANOS.md); lo demás, de la malla."
MEDIDAS_ALTO = "Medidas: el alto, el de la giba (el del inventario); lo demás, de la malla."
# Lo que dejan las notas viejas de la medida y de la malla (animales.py, piezas.py y esta), para no repetirlas.
VIEJAS = (r"Medidas: .*?; lo demás, de la (?:imagen|malla)\. ?", r"Medidas: el alto, .*?; lo demás, de la malla\. ?",
          r"Malla .*?\(tools/modelos/[a-z]+\.py[^)]*\)\. ?", r"La hoja la dibuja mirando a la derecha \(--voltear-lado\)\. ?",
          r"Con pelajes: .*?sin alisar\. ?")


def color_de_pintada(v, ruta):
    """El color de cada vertice (de frente a +X) desde una malla pintada de para_riggear (la misma especie, de frente a
    +X): el de la cara mas cercana con las dos mallas en su caja (cada eje de 0 a 1, asi la cabeza va con la cabeza y
    las patas con las patas aunque cambien las proporciones)."""
    import trimesh
    from scipy.spatial import cKDTree
    sc = trimesh.load(ruta, force="scene")
    g = sc.to_geometry() if hasattr(sc, "to_geometry") else sc.dump(concatenate=True)
    v0, f0, uv = np.asarray(g.vertices, float), np.asarray(g.faces, np.int64), np.asarray(g.visual.uv, float)
    img = np.asarray(g.visual.material.baseColorTexture.convert("RGB"), float)
    h, w = img.shape[:2]
    c = uv[f0].mean(axis=1)
    px = np.clip(np.round((c[:, 0] % 1.0) * (w - 1)), 0, w - 1).astype(int)
    py = np.clip(np.round((1.0 - c[:, 1] % 1.0) * (h - 1)), 0, h - 1).astype(int)

    def caja(p, ref):
        lo, hi = ref.min(0), ref.max(0)
        return (p - lo) / np.maximum(hi - lo, 1e-9)

    _, cerca = cKDTree(caja(v0[f0].mean(axis=1), v0)).query(caja(v, v))
    return img[py, px][cerca]


# ------------------------------------------------------------------ los pelajes (src/sim/coats.h)
COATS_C = os.path.join(ROOT, "src", "sim", "coats.c")


def pelaje_base(especie):
    """El color de cada capa del pelaje de base de una especie (SHEEP, HARE): la primera de sus filas en
    src/sim/coats.c, la tabla del juego. Asi el modelo y el shader parten de la misma base."""
    import re
    for linea in open(COATS_C, encoding="utf-8"):
        m = re.search(r'\{\s*SPECIES_(\w+),\s*"\w+",\s*\d+,\s*(?:true|false),\s*\{([^}]*)\}', linea)
        if m and m.group(1) == especie:
            return np.array([[(int(x, 16) >> s) & 255 for s in (16, 8, 0)] for x in m.group(2).split(",")], float)
    raise SystemExit(f"{especie}: no tiene pelaje en src/sim/coats.c")


def normales_vertices(v, f):
    """La normal de cada vertice: la suma de las de sus caras (pesadas por el area)."""
    fn = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    n = np.zeros_like(v)
    for k in range(3):
        np.add.at(n, f[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def alisar_capas(capa, f, n_capas, veces=2):
    """Cada vertice, a la capa de la mayoria entre el y sus vecinos: sin islas de un vertice en el borde de dos capas."""
    from scipy.sparse import coo_matrix
    a = np.concatenate([f[:, 0], f[:, 1], f[:, 2], f[:, 1], f[:, 2], f[:, 0]])
    b = np.concatenate([f[:, 1], f[:, 2], f[:, 0], f[:, 0], f[:, 1], f[:, 2]])
    A = coo_matrix((np.ones(len(a)), (a, b)), shape=(len(capa), len(capa))).tocsr()
    A.data[:] = 1.0
    for _ in range(veces):
        votos = np.zeros((len(capa), n_capas))
        votos[np.arange(len(capa)), capa] = 1.5  # el suyo pesa algo mas: un empate no lo cambia
        votos += A @ np.eye(n_capas)[capa]
        capa = np.argmax(votos, axis=1)
    return capa


def capas_oveja(v, f, cuernos=False):
    """La capa de cada vertice de una oveja (de frente a +X, el suelo en y = 0; las de src/sim/coats.h):
    - la cabeza (partes), la cara; sus costados (la normal de lado), las mejillas: la parda tiene la cara blanca con los
      lados pardos;
    - las patas, por debajo del vellon (el 75 % de la altura del vientre);
    - los cuernos, si los tiene: lo de la cabeza que sale mas a los lados que el craneo, detras del hocico;
    - lo demas, el vellon."""
    P, m, e = medida(v, f)
    parte = partes(v, f, m, e)
    n = normales_vertices(v, f)
    capa = np.zeros(len(v), np.int64)
    cabeza = parte == 4
    capa[cabeza] = 1
    capa[cabeza & (np.abs(n[:, 2]) > 0.7)] = 2
    capa[(parte <= 3) & (v[:, 1] < 0.75 * m["vientre"])] = 3
    if cuernos:
        hocico, nuca = e.pos[e.i("hocico")], e.pos[e.i("cabeza")]
        craneo = cabeza & (v[:, 0] > 0.5 * (hocico[0] + nuca[0]))  # la mitad de adelante, sin cuernos
        ancho = np.percentile(np.abs(v[craneo, 2]), 90) if craneo.any() else 0.1 * m["W"]
        capa[cabeza & (np.abs(v[:, 2]) > 1.15 * ancho) & (v[:, 0] < hocico[0] - 0.4 * (hocico[0] - nuca[0]))] = 4
    return alisar_capas(capa, f, COAT_CAPAS)


def capas_liebre(v, f):
    """La capa de cada vertice de una liebre (de frente a +X, el suelo en y = 0; las de src/sim/coats.h):
    - las orejas: lo de la cabeza por encima de la coronilla; su cuarto de arriba, las puntas;
    - la cabeza, la cara;
    - el tronco por arriba (la normal hacia arriba), el lomo; por abajo, el vientre; lo demas, los costados;
    - las patas y la cola, con el vientre (blancas)."""
    P, m, e = medida(v, f)
    parte = partes(v, f, m, e)
    n = normales_vertices(v, f)
    capa = np.full(len(v), 1, np.int64)
    tronco = parte == 5
    capa[tronco & (n[:, 1] > 0.45)] = 0
    capa[tronco & (n[:, 1] < -0.3)] = 2
    capa[parte <= 3] = 2
    capa[tronco & (v[:, 0] < m["xt"] - 0.6 * m["radio"]) & (v[:, 1] > 0.8 * m["vientre"])] = 2  # la cola
    cabeza = parte == 4
    capa[cabeza] = 5
    nuca = e.pos[e.i("cabeza")]
    coronilla = nuca[1] + 0.06 * m["L"]
    oreja = cabeza & (v[:, 1] > coronilla)
    capa[oreja] = 3
    if oreja.any():
        alto = v[oreja, 1].max()
        capa[oreja & (v[:, 1] > alto - 0.25 * (alto - coronilla))] = 4
    return alisar_capas(capa, f, COAT_CAPAS)


COAT_CAPAS = 6  # COAT_LAYERS (src/sim/coats.h)
CAPAS = {"SHEEP": capas_oveja, "HARE": capas_liebre}


def color_de_capas(v, f, especie, cuernos=False, log=print):
    """El color de cada vertice desde su capa y el pelaje de base (pelaje_base), con algo de grano (como los mechones:
    un ruido de valor por posicion, de +-6 %), y la capa en la cuarta columna (la del alfa: 254 - capa)."""
    capa = CAPAS[especie](v, f, cuernos) if especie == "SHEEP" else CAPAS[especie](v, f)
    base = pelaje_base(especie)
    celda = np.floor(v / 0.035).astype(np.int64)  # el grano, de unos 3,5 cm en la malla sin escalar
    h = (celda[:, 0] * 73856093 ^ celda[:, 1] * 19349663 ^ celda[:, 2] * 83492791) & 0xFFFF
    grano = 1.0 + 0.12 * (h / 65535.0 - 0.5)
    col = np.clip(base[capa] * grano[:, None], 0, 255)
    log(f"  capas: {', '.join(str(int((capa == k).sum())) for k in range(COAT_CAPAS))} vertices")
    return np.column_stack([col, 254 - capa])


def preparar(mid, log=print):
    """La malla de MEJORES de un id: limpia, de frente a +X, alisada y con su color (sin escala: va en armar). Las de
    pelaje ("pelaje", especie) no se alisan: la superficie queda como vino (solo salen las piezas sueltas, pezuñas
    repetidas que flotan lejos de las patas) y el color sale de sus capas (color_de_capas). Las de imagen y las de
    para_riggear (los caballos y el lobo), si tienen su pintada (animales.pintada_de: Hunyuan3D-2 Paint desde su imagen o
    desde la vista de costado de su hoja de tres vistas), toman de ahi el color de todos lados, como las de animales.py;
    si no, de la imagen proyectada de costado o de su malla de para_riggear."""
    origen, _, _, color, op = MEJORES[mid]
    ruta = os.path.join(MEJORES_DIR, mid.split(".")[-1] + ".glb")
    v, f, _ = animales.cargar(ruta)
    de_imagen = isinstance(color, tuple) and isinstance(color[0], str) and color[0] != "pelaje"
    col = None
    if (de_imagen or color == "pintada") and os.path.exists(animales.pintada_de(ruta)):
        import personajes
        col = personajes.colores_pintados(v, animales.pintada_de(ruta), f)  # el calce, con todas las piezas
    v, f, col, sueltas = animales.limpiar(v, f, col)
    if isinstance(color, tuple) and color[0] == "pelaje":
        v = animales.orientar(v, False)
        v = v - [0.0, v[:, 1].min(), 0.5 * (v[:, 2].min() + v[:, 2].max())]
        col = color_de_capas(v, f, color[1], op.get("cuernos", False), log)
    elif de_imagen:
        if col is None:
            col = animales.color_de_imagen(v, animales.imagen_de(IMAGENES, *color))  # de lado, la cabeza a -X
        v = animales.orientar(animales.suavizar(v, f), False)
    else:
        v = animales.orientar(animales.suavizar(v, f), False)
        if col is None:
            col = color_de_pintada(v, os.path.join(PINTADAS, mid + ".glb")) if color == "pintada" else \
                animales.color_liso(np.column_stack([-v[:, 0], v[:, 1], v[:, 2]]), color)  # color_liso: el hocico a -X
    log(f"  {origen}: {len(f)} triangulos, {sueltas} piezas sueltas fuera")
    return v, f, col


def main():
    """python3 tools/modelos/rigs.py [<id> ...]: arma los de MEJORES (todos si no se dice) en su GLB del inventario,
    con su fila al dia (la caja que resulta, importado y su nota)."""
    import re
    import inventario
    mids = sys.argv[1:] or list(MEJORES)
    for mid in mids:
        if mid not in MEJORES:
            raise SystemExit(f"{mid}: no esta en MEJORES")
    filas = open(inventario.TSV, encoding="utf-8").read().split("\n")

    def indice():
        return {f.split("\t")[0]: k for k, f in enumerate(filas) if f and not f.startswith("#")}

    for nuevo, base in VARIANTES.items():  # la fila de la variante, como la de su especie
        if nuevo not in indice():
            c = filas[indice()[base]].split("\t")
            c[0], c[1] = nuevo, c[1] + " (variante 2)"
            filas.insert(indice()[base] + 1, "\t".join(c))
    open(inventario.TSV, "w", encoding="utf-8").write("\n".join(filas))
    items, errores = inventario.load()
    if errores:
        raise SystemExit("\n".join(errores))
    por_id = {it["id"]: it for it in items}
    rigs_ = {}
    for mid in mids:
        origen, nombre_rig, cruz, color, op = MEJORES[mid]
        if nombre_rig not in rigs_:
            rigs_[nombre_rig] = cargar(nombre_rig)
        datos, _ = armar(preparar(mid), por_id[mid], rigs_[nombre_rig], nombre_rig, cruz, op.get("cuernos", False),
                         op.get("mapa"), op.get("valle", False))
        ruta = os.path.join(ROOT, inventario.path_of(por_id[mid]))
        os.makedirs(os.path.dirname(ruta), exist_ok=True)
        open(ruta, "wb").write(datos)
        k = indice()[mid]
        c = filas[k].split("\t")
        c[3], c[5] = armar.ultimo["medidas"], "importado"
        nota = c[6]
        for patron_ in VIEJAS:
            nota = re.sub(patron_, "", nota)
        medidas = MEDIDAS.format(cruz=f"{cruz:g}") if cruz else MEDIDAS_ALTO
        pelaje = NOTA_PELAJE if isinstance(color, tuple) and color[0] == "pelaje" else ""
        c[6] = " ".join(x for x in (nota.strip(), medidas, NOTA.format(origen=origen, rig=DEL_RIG[nombre_rig]), pelaje) if x)
        filas[k] = "\t".join(c)
    open(inventario.TSV, "w", encoding="utf-8").write("\n".join(filas))
    print("Sigue: python3 tools/assets/inventario.py doc && python3 tools/assets/animaciones.py doc")


if __name__ == "__main__":
    main()
