#!/usr/bin/env python3
"""Las posturas de los caidos como clips quietos del cuerpo comun y del de mujer (los que usan sus personas y los restos).

  python3 tools/modelos/posturas.py              # arma las posturas en los dos cuerpos (reescribe sus GLB)
  python3 tools/modelos/posturas.py --ver DIR    # sin escribir: una imagen de cada postura en DIR, para mirarla
  python3 tools/modelos/posturas.py --check      # que cada cuerpo las traiga y que ninguna quede bajo el suelo

Salen de las referencias del usuario (arte/fuentes/restos, restos.json): boca arriba con los brazos y las piernas
abiertos, con una rodilla levantada o con un brazo sobre la cabeza; boca abajo con los brazos abiertos o estirandose
hacia adelante; de costado y encogido; y sentado contra algo (una pared, un madero), con la cabeza caida a un lado.

Cada una sale de la pose de reposo del GLB (de pie, los brazos abajo), tendida (la pelvis girada: lleva todo el cuerpo),
con la columna y la cabeza giradas y los brazos y las piernas puestos con la IK de dos huesos de humanoide.py
(brazo_a, pierna_a). Despues se apoya: la malla, con sus pesos, se mide en esa pose (lo mas bajo del torso, de cada
brazo y de cada pierna) y cada parte baja o sube hasta tocar el suelo, sin hundirse. Se escribe como un clip de dos
cuadros iguales (como _montar en humanoide.py), con el nombre del juego (assets/animaciones.tsv), en lugar del que ya
tuviera: lo demas del GLB queda igual (sus clips, su malla, sus pesos). El juego las toma por su nombre: las personas
(personaje.gente.pNN) y los restos (personaje.restos.*), con los clips de su clase (src/world/props.c, person_class).

Los ejes del cuerpo terminado: +Y arriba, el frente a +X, la izquierda a -Z (src/world/anclajes.inc, assets/models).
"""
import json
import os
import struct
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "assets"))
import humanoide as H  # noqa: E402

CUERPOS = ("assets/models/personaje/base/cuerpo_comun.glb", "assets/models/personaje/base/cuerpo_mujer.glb")
ARRIBA, FRENTE, IZQ = np.array([0.0, 1.0, 0.0]), np.array([1.0, 0.0, 0.0]), np.array([0.0, 0.0, -1.0])
# Lo que se aparta del suelo cada parte apoyada (m): la malla toca el suelo sin hundirse, como apoyada en la tierra.
APOYO = 0.005
# Las partes que se apoyan, por sus huesos (los de humanoide.PARTS, con la cabeza en el torso).
PARTES = {
    "torso": ["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "head", "clavicle_l", "clavicle_r"],
    "brazo_l": ["upperarm_l", "lowerarm_l", "hand_l"],
    "brazo_r": ["upperarm_r", "lowerarm_r", "hand_r"],
    "pierna_l": ["thigh_l", "calf_l", "foot_l", "ball_l"],
    "pierna_r": ["thigh_r", "calf_r", "foot_r", "ball_r"],
}


# ------------------------------------------------------------------ el GLB: leer, la piel, escribir
class Cuerpo:
    """Un cuerpo terminado (cuerpo_comun.glb): su esqueleto (humanoide.Esqueleto) y su malla con sus pesos."""

    def __init__(self, path):
        self.path = path
        self.esq = H.Esqueleto(path)
        self.doc, self.bin = self.esq.doc, self.esq.bin
        prim = self.doc["meshes"][0]["primitives"][0]
        at = prim["attributes"]
        self.pos = H.acc(self.doc, self.bin, at["POSITION"]).astype(float)
        col = H.acc(self.doc, self.bin, at["COLOR_0"]).astype(float)
        self.col = col / 255.0 if self.doc["accessors"][at["COLOR_0"]]["componentType"] == 5121 else col
        self.jnt = H.acc(self.doc, self.bin, at["JOINTS_0"]).astype(int)
        w = H.acc(self.doc, self.bin, at["WEIGHTS_0"]).astype(float)
        self.w = w / np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
        skin = self.doc["skins"][0]
        self.joints = skin["joints"]
        ibm = H.acc(self.doc, self.bin, skin["inverseBindMatrices"]).astype(float).reshape(-1, 4, 4)
        self.ibm = np.transpose(ibm, (0, 2, 1))  # glTF: por columnas
        # La parte de cada vertice: la del hueso que mas pesa en el.
        nombre_parte = {}
        for parte, huesos in PARTES.items():
            for h in huesos:
                nombre_parte[self.esq.idx[h]] = parte
        fuerte = self.jnt[np.arange(len(self.jnt)), np.argmax(self.w, axis=1)]
        self.parte = np.array([nombre_parte.get(self.joints[j], "otro") for j in fuerte])

    def reposo(self):
        return self.esq.T.copy(), self.esq.R.copy()

    def piel(self, T, R):
        """Los vertices de la malla en esa pose (la piel lineal: cada vertice, con los huesos que lo mueven)."""
        P, Q = self.esq.mundo(T, R)
        S = np.zeros((len(self.joints), 4, 4))
        for k, n in enumerate(self.joints):
            M = np.eye(4)
            M[:3, :3] = H.qmat(Q[n])
            M[:3, 3] = P[n]
            S[k] = M @ self.ibm[k]
        v = np.concatenate([self.pos, np.ones((len(self.pos), 1))], axis=1)
        out = np.zeros((len(self.pos), 3))
        for c in range(4):
            out += self.w[:, c:c + 1] * np.einsum("nij,nj->ni", S[self.jnt[:, c]], v)[:, :3]
        return out

    def bajo(self, T, R, parte=None):
        """Lo mas bajo de la malla (o de una de sus partes) en esa pose."""
        v = self.piel(T, R)
        return float(v[:, 1].min() if parte is None else v[self.parte == parte, 1].min())


def clip(cuerpo, T, R, nombre):
    """El clip quieto: la rotacion de cada hueso de la piel y la traslacion de la pelvis, en dos cuadros iguales."""
    esq = cuerpo.esq
    pel = esq.idx["pelvis"]
    t = np.array([0.0, 0.5])
    chans = []
    for n in cuerpo.joints:
        q = R[n] / np.linalg.norm(R[n])
        chans.append((n, "rotation", t, np.array([q, q]), "LINEAR"))
    chans.append((pel, "translation", t, np.array([T[pel], T[pel]]), "LINEAR"))
    return nombre, chans


def escribir(cuerpo, clips):
    """El GLB del cuerpo con esos clips en lugar de los de su nombre; lo demas, igual. Lo que ya no usa ninguno (los
    datos de los clips reemplazados) sale del bloque binario."""
    doc = json.loads(json.dumps(cuerpo.doc))
    buf = bytearray(cuerpo.bin)
    nombres = {n for n, _ in clips}
    doc["animations"] = [a for a in doc.get("animations", []) if a.get("name") not in nombres]

    def agregar(arr, tipo):
        while len(buf) % 4:
            buf.append(0)
        datos = np.ascontiguousarray(arr, np.float32).tobytes()
        doc["bufferViews"].append({"buffer": 0, "byteOffset": len(buf), "byteLength": len(datos)})
        buf.extend(datos)
        a = {"bufferView": len(doc["bufferViews"]) - 1, "componentType": 5126, "count": int(arr.shape[0]), "type": tipo}
        if tipo == "SCALAR":
            a["min"], a["max"] = [float(arr.min())], [float(arr.max())]
        doc["accessors"].append(a)
        return len(doc["accessors"]) - 1

    for nombre, chans in clips:
        tiempo = agregar(chans[0][2].reshape(-1, 1), "SCALAR")
        samplers, channels = [], []
        for node, path, _, vals, interp in chans:
            samplers.append({"input": tiempo, "output": agregar(vals, "VEC4" if path == "rotation" else "VEC3"), "interpolation": interp})
            channels.append({"sampler": len(samplers) - 1, "target": {"node": node, "path": path}})
        doc["animations"].append({"name": nombre, "samplers": samplers, "channels": channels})
    doc, buf = compactar(doc, bytes(buf))
    js = json.dumps(doc, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    buf += b"\0" * (-len(buf) % 4)
    total = 12 + 8 + len(js) + 8 + len(buf)
    datos = struct.pack("<III", 0x46546C67, 2, total) + struct.pack("<II", len(js), 0x4E4F534A) + js + \
        struct.pack("<II", len(buf), 0x004E4942) + buf
    open(cuerpo.path, "wb").write(datos)
    return len(datos)


def compactar(doc, buf):
    """Saca los accesores y las vistas que nadie usa y rearma el bloque binario con las que quedan, en su orden."""
    usados = set()
    for m in doc.get("meshes", []):
        for p in m["primitives"]:
            usados.update(p["attributes"].values())
            if "indices" in p:
                usados.add(p["indices"])
            for tgt in p.get("targets", []):
                usados.update(tgt.values())
    for s in doc.get("skins", []):
        if "inverseBindMatrices" in s:
            usados.add(s["inverseBindMatrices"])
    for a in doc.get("animations", []):
        for s in a["samplers"]:
            usados.update((s["input"], s["output"]))
    acc_nuevo = {old: new for new, old in enumerate(sorted(usados))}
    vistas = {doc["accessors"][i]["bufferView"] for i in usados if "bufferView" in doc["accessors"][i]}
    vistas |= {img["bufferView"] for img in doc.get("images", []) if "bufferView" in img}
    vista_nueva, nuevo = {}, bytearray()
    for old in sorted(vistas):
        v = dict(doc["bufferViews"][old])
        while len(nuevo) % 4:
            nuevo.append(0)
        ini = v.get("byteOffset", 0)
        nuevo_off = len(nuevo)
        nuevo.extend(buf[ini:ini + v["byteLength"]])
        v["byteOffset"] = nuevo_off
        vista_nueva[old] = v
    orden = sorted(vista_nueva)
    indice_vista = {old: k for k, old in enumerate(orden)}
    doc["bufferViews"] = [vista_nueva[o] for o in orden]
    accs = []
    for old in sorted(usados):
        a = dict(doc["accessors"][old])
        if "bufferView" in a:
            a["bufferView"] = indice_vista[a["bufferView"]]
        accs.append(a)
    doc["accessors"] = accs
    for m in doc.get("meshes", []):
        for p in m["primitives"]:
            p["attributes"] = {k: acc_nuevo[v] for k, v in p["attributes"].items()}
            if "indices" in p:
                p["indices"] = acc_nuevo[p["indices"]]
            if "targets" in p:
                p["targets"] = [{k: acc_nuevo[v] for k, v in t.items()} for t in p["targets"]]
    for s in doc.get("skins", []):
        if "inverseBindMatrices" in s:
            s["inverseBindMatrices"] = acc_nuevo[s["inverseBindMatrices"]]
    for a in doc.get("animations", []):
        for s in a["samplers"]:
            s["input"], s["output"] = acc_nuevo[s["input"]], acc_nuevo[s["output"]]
    for img in doc.get("images", []):
        if "bufferView" in img:
            img["bufferView"] = indice_vista[img["bufferView"]]
    doc["buffers"] = [{"byteLength": len(nuevo)}]
    return doc, bytes(nuevo)


# ------------------------------------------------------------------ una imagen para mirar la postura
def imagen(cuerpo, T, R, ruta, vistas=((35.0, 30.0), (0.0, 90.0)), lado=420, escala=1.0):
    """La malla en esa pose, de dos lados (elevacion y giro, en grados), con el suelo: la primera como las referencias
    (de tres cuartos, desde arriba) y la segunda de costado, a ras del suelo (lo que se hunde se ve)."""
    from PIL import Image, ImageDraw
    v = cuerpo.piel(T, R)
    tris = v.reshape(-1, 3, 3)
    col = cuerpo.col[:, :3].reshape(-1, 3, 3).mean(axis=1)
    hoja = Image.new("RGB", (lado * len(vistas), lado), (214, 214, 214))
    centro = np.array([(v[:, 0].min() + v[:, 0].max()) * 0.5, 0.0, (v[:, 2].min() + v[:, 2].max()) * 0.5])
    escala *= lado * 0.42 / 1.1
    luz = np.array([0.4, 0.8, 0.3]) / np.linalg.norm([0.4, 0.8, 0.3])
    for k, (elev, giro) in enumerate(vistas):
        e, g = np.radians(elev), np.radians(giro)
        der = np.array([np.cos(g), 0.0, -np.sin(g)])
        atras = np.array([np.sin(g) * np.cos(e), np.sin(e), np.cos(g) * np.cos(e)])  # hacia la camara
        arr = np.cross(atras, der)
        d = ImageDraw.Draw(hoja)
        # El suelo: una grilla de 2 x 2 m, de a 25 cm.
        for s in np.arange(-1.0, 1.01, 0.25):
            for a0, a1 in (((s, -1.0), (s, 1.0)), ((-1.0, s), (1.0, s))):
                p0 = np.array([centro[0] + a0[0], 0.0, centro[2] + a0[1]]) - centro
                p1 = np.array([centro[0] + a1[0], 0.0, centro[2] + a1[1]]) - centro
                q0 = (k * lado + lado / 2 + p0 @ der * escala, lado * 0.62 - p0 @ arr * escala)
                q1 = (k * lado + lado / 2 + p1 @ der * escala, lado * 0.62 - p1 @ arr * escala)
                d.line([q0, q1], fill=(188, 188, 188))
        rel = tris - centro
        prof = (rel @ atras).mean(axis=1)
        for i in np.argsort(prof):
            t = rel[i]
            n = np.cross(t[1] - t[0], t[2] - t[0])
            nn = np.linalg.norm(n)
            if nn < 1e-12:
                continue
            luzc = 0.45 + 0.55 * abs(n @ luz) / nn
            c = tuple(int(255 * min(1.0, col[i][j] * luzc)) for j in range(3))
            d.polygon([(k * lado + lado / 2 + p @ der * escala, lado * 0.62 - p @ arr * escala) for p in t], fill=c)
    hoja.save(ruta)


# ------------------------------------------------------------------ apoyar
def subir(cuerpo, T, R, dy):
    """Sube (o baja) todo el cuerpo dy metros: la traslacion de la pelvis, en el espacio de la raiz."""
    esq = cuerpo.esq
    pel = esq.idx["pelvis"]
    Qr = esq.mundo(T, R)[1][esq.parent[pel]]
    T[pel] = T[pel] + H.qrot(H.qconj(Qr), np.array([0.0, dy, 0.0]))


def correr(cuerpo, T, R, d):
    """Corre todo el cuerpo d metros (en el mundo): la traslacion de la pelvis, en el espacio de la raiz."""
    esq = cuerpo.esq
    pel = esq.idx["pelvis"]
    Qr = esq.mundo(T, R)[1][esq.parent[pel]]
    T[pel] = T[pel] + H.qrot(H.qconj(Qr), np.asarray(d, float))


def apoyar(cuerpo, T, R, parte=None):
    """Baja (o sube) todo el cuerpo hasta que lo mas bajo de esa parte (o de todo) quede a APOYO del suelo."""
    subir(cuerpo, T, R, APOYO - cuerpo.bajo(T, R, parte))


# ------------------------------------------------------------------ las posturas
def unit(v):
    v = np.asarray(v, float)
    return v / np.linalg.norm(v)


def doblar(esq, T, R, hueso, hijo, hacia, ang):
    """Gira el hueso ang radianes en el plano de su eje (de el a su hijo) y de hacia: su hijo se va hacia alli."""
    P, _ = esq.mundo(T, R)
    eje = np.cross(P[esq.idx[hijo]] - P[esq.idx[hueso]], np.asarray(hacia, float))
    if np.linalg.norm(eje) > 1e-9:
        H.girar(esq, T, R, hueso, unit(eje), ang)


class Pose:
    """Una postura en armado: el cuerpo, su pose (T, R) y sus ejes en el mundo (hacia la cabeza, el frente, la
    izquierda), los del giro de la pelvis respecto del reposo."""

    def __init__(self, cuerpo, como, inclina=0.0):
        self.c, self.esq = cuerpo, cuerpo.esq
        self.T, self.R = cuerpo.reposo()
        self.Q0 = self.esq.mundo(self.T, self.R)[1]
        giro = {"arriba": ((0.0, 0.0, 1.0), np.pi / 2), "abajo": ((0.0, 0.0, 1.0), -np.pi / 2),
                "costado": ((1.0, 0.0, 0.0), -np.pi / 2), "sentado": ((0.0, 0.0, 1.0), inclina)}[como]
        H.girar(self.esq, self.T, self.R, "pelvis", giro[0], giro[1])
        q = H.qmul(self.mundo()[1][self.esq.idx["pelvis"]], H.qconj(self.Q0[self.esq.idx["pelvis"]]))
        self.cabeza, self.frente, self.izq = (unit(H.qrot(q, d)) for d in (ARRIBA, FRENTE, IZQ))
        self.miembros = {}  # parte -> (lado, destino, polo, al_suelo)

    def mundo(self):
        return self.esq.mundo(self.T, self.R)

    def en(self, hueso):
        return self.mundo()[0][self.esq.idx[hueso]].copy()

    def doblar(self, hueso, hijo, hacia, ang):
        doblar(self.esq, self.T, self.R, hueso, hijo, hacia, ang)

    def girar(self, hueso, eje, ang):
        H.girar(self.esq, self.T, self.R, hueso, unit(eje), ang)

    def apoyar(self, parte="torso"):
        apoyar(self.c, self.T, self.R, parte)

    def brazo(self, lado, destino, polo, al_suelo=True):
        self.miembros["brazo_" + lado] = (lado, np.array(destino, float), unit(polo), al_suelo)

    def pierna(self, lado, destino, polo, al_suelo=True, pie=None):
        self.miembros["pierna_" + lado] = (lado, np.array(destino, float), unit(polo), al_suelo, pie)

    def _poner(self, parte):
        m = self.miembros[parte]
        if parte.startswith("brazo"):
            H.brazo_a(self.esq, self.T, self.R, m[0], m[1], m[2])
        else:
            H.pierna_a(self.esq, self.T, self.R, m[0], m[1], m[2])
            if m[4] is not None:  # el pie, hacia alli (desde el tobillo): la punta, como cae
                H.apuntar(self.esq, self.T, self.R, "foot_" + m[0], "ball_" + m[0], self.en("foot_" + m[0]) + unit(m[4]))

    def terminar(self, vueltas=4, respaldo=False):
        """Pone los miembros y apoya en el suelo los que van en el (bajando o subiendo su destino), y al final apoya todo
        el cuerpo: nada queda bajo el suelo. Despues lo corre sobre el suelo: tendido, el medio de lo que ocupa, en el
        origen; sentado contra algo (respaldo), lo de mas atras de la espalda en el origen y el cuerpo hacia +X."""
        for parte in self.miembros:
            self._poner(parte)
        for _ in range(vueltas):
            for parte, m in self.miembros.items():
                if not m[3]:
                    continue
                m[1][1] += APOYO - self.c.bajo(self.T, self.R, parte)
                self._poner(parte)
        bajo = self.c.bajo(self.T, self.R)
        if bajo < APOYO:
            subir(self.c, self.T, self.R, APOYO - bajo)
        v = self.c.piel(self.T, self.R)
        if respaldo:
            torso = v[self.c.parte == "torso"]
            dx, dz = -float(torso[:, 0].min()), -float(self.en("pelvis")[2])
        else:
            dx, dz = -0.5 * float(v[:, 0].min() + v[:, 0].max()), -0.5 * float(v[:, 2].min() + v[:, 2].max())
        correr(self.c, self.T, self.R, np.array([dx, 0.0, dz]))
        return self.T, self.R


def boca_arriba(c):
    """Boca arriba, abierto de brazos y de piernas, la cabeza echada atras y a un lado (boca_arriba_abierto)."""
    p = Pose(c, "arriba")
    p.girar("neck_01", p.cabeza, 0.35)
    p.doblar("head", "head_leaf", -p.frente, 0.25)
    p.apoyar()
    for lado, s in (("l", 1.0), ("r", -1.0)):
        hombro, cadera = p.en("upperarm_" + lado), p.en("thigh_" + lado)
        p.brazo(lado, hombro + p.izq * s * 0.52 + p.cabeza * 0.12, -p.cabeza + p.izq * s * 0.3)
        p.pierna(lado, cadera - p.cabeza * 0.82 + p.izq * s * 0.24, ARRIBA + p.izq * s * 0.6, pie=ARRIBA * 0.5 + p.izq * s - p.cabeza * 0.4)
    return p.terminar()


def rodilla(c):
    """Boca arriba con la rodilla derecha levantada, la mano derecha en el vientre y el brazo izquierdo abierto hacia
    arriba (boca_arriba_rodilla)."""
    p = Pose(c, "arriba")
    p.girar("neck_01", p.cabeza, -0.3)
    p.apoyar()
    hombro_l, cadera_l, cadera_r = p.en("upperarm_l"), p.en("thigh_l"), p.en("thigh_r")
    p.brazo("l", hombro_l + p.izq * 0.4 + p.cabeza * 0.32, -p.cabeza + p.izq * 0.5)
    vientre = p.en("spine_01") + ARRIBA * 0.14 - p.izq * 0.04
    p.brazo("r", vientre, -p.izq + ARRIBA * 0.3, al_suelo=False)
    p.pierna("l", cadera_l - p.cabeza * 0.84 + p.izq * 0.12, ARRIBA + p.izq * 0.4, pie=ARRIBA * 0.5 + p.izq - p.cabeza * 0.4)
    p.pierna("r", cadera_r - p.cabeza * 0.5 - p.izq * 0.12, ARRIBA - p.izq * 0.2, pie=-p.cabeza * 0.6 - ARRIBA * 0.3)
    return p.terminar()


def brazo(c):
    """Boca arriba, estirado, con el brazo izquierdo sobre la cabeza y el derecho junto al cuerpo; las piernas casi
    juntas y un poco dobladas (boca_arriba_brazo)."""
    p = Pose(c, "arriba")
    p.girar("neck_01", p.cabeza, 0.25)
    p.apoyar()
    hombro_l, hombro_r, cadera_l, cadera_r = p.en("upperarm_l"), p.en("upperarm_r"), p.en("thigh_l"), p.en("thigh_r")
    p.brazo("l", hombro_l + p.cabeza * 0.5 + p.izq * 0.12, p.izq + ARRIBA * 0.2)
    p.brazo("r", hombro_r - p.cabeza * 0.48 - p.izq * 0.2, -p.izq + ARRIBA * 0.2)
    p.pierna("l", cadera_l - p.cabeza * 0.82 + p.izq * 0.06, ARRIBA + p.izq * 0.8, pie=ARRIBA * 0.5 + p.izq - p.cabeza * 0.4)
    p.pierna("r", cadera_r - p.cabeza * 0.8 - p.izq * 0.1, ARRIBA - p.izq * 0.8, pie=ARRIBA * 0.5 - p.izq - p.cabeza * 0.4)
    return p.terminar()


def boca_abajo(c):
    """Boca abajo, el brazo derecho abierto hacia adelante, el izquierdo doblado junto a la cabeza, las piernas
    estiradas y algo abiertas, la cara vuelta a la izquierda (boca_abajo_abierto)."""
    p = Pose(c, "abajo")
    p.girar("neck_01", p.cabeza, 0.75)
    p.apoyar()
    hombro_l, hombro_r = p.en("upperarm_l"), p.en("upperarm_r")
    p.brazo("r", hombro_r + p.cabeza * 0.32 - p.izq * 0.45, -p.cabeza - p.izq * 0.3)
    p.brazo("l", hombro_l + p.cabeza * 0.2 + p.izq * 0.24, -p.cabeza + p.izq * 0.8)
    for lado, s in (("l", 1.0), ("r", -1.0)):
        cadera = p.en("thigh_" + lado)
        p.pierna(lado, cadera - p.cabeza * 0.84 + p.izq * s * 0.18, -ARRIBA + p.izq * s * 0.3, pie=-p.cabeza - ARRIBA * 0.35 + p.izq * s * 0.3)
    return p.terminar()


def estirado(c):
    """Boca abajo, estirandose hacia adelante como quien se arrastraba: los dos brazos al frente, las piernas estiradas
    atras, una un poco abierta, y la cara contra el suelo (boca_abajo_estirado)."""
    p = Pose(c, "abajo")
    p.girar("neck_01", p.cabeza, -0.35)
    p.apoyar()
    for lado, s, abre in (("l", 1.0, 0.1), ("r", -1.0, 0.22)):
        hombro, cadera = p.en("upperarm_" + lado), p.en("thigh_" + lado)
        p.brazo(lado, hombro + p.cabeza * 0.56 + p.izq * s * 0.08, -ARRIBA * 0.3 + p.izq * s)
        p.pierna(lado, cadera - p.cabeza * 0.84 + p.izq * s * abre, -ARRIBA * 0.2 + p.izq * s, pie=-p.cabeza - ARRIBA * 0.3)
    return p.terminar()


def costado(c):
    """De costado (sobre el lado izquierdo) y encogido: las rodillas hacia el pecho, los brazos recogidos delante y la
    cabeza apoyada (costado_encogido)."""
    p = Pose(c, "costado")
    for hueso, hijo in (("spine_01", "spine_02"), ("spine_02", "spine_03"), ("spine_03", "neck_01")):
        p.doblar(hueso, hijo, p.frente, 0.16)
    p.doblar("neck_01", "head", p.frente, 0.25)
    p.apoyar()
    for lado, adelante in (("l", 0.0), ("r", 0.08)):
        cadera = p.en("thigh_" + lado)
        p.pierna(lado, cadera + p.frente * (0.3 + adelante) - p.cabeza * 0.38 + ARRIBA * (0.0 if lado == "l" else 0.12),
                 p.frente + p.cabeza * 0.4, al_suelo=lado == "l", pie=-p.cabeza - p.frente * 0.2)
    pecho = p.en("spine_03")
    p.brazo("l", pecho + p.frente * 0.3 + p.cabeza * 0.05, -p.cabeza - p.izq * 0.4)
    p.brazo("r", pecho + p.frente * 0.32 - p.cabeza * 0.06 + ARRIBA * 0.1, -p.cabeza + p.frente * 0.3, al_suelo=False)
    return p.terminar()


def sentado(c):
    """Sentado en el suelo y recostado contra algo (una pared, un madero, el casco de una nave): las piernas estiradas y
    abiertas hacia adelante, la cabeza caida a un lado, una mano en el suelo y la otra en el muslo (sentado_madero)."""
    p = Pose(c, "sentado", np.radians(46.0))
    p.doblar("spine_02", "spine_03", p.frente, 0.1)
    p.doblar("spine_03", "neck_01", p.frente, 0.08)
    p.doblar("neck_01", "head", p.frente - p.izq * 0.8, 0.6)  # la cabeza, caida adelante y sobre el hombro derecho
    p.doblar("head", "head_leaf", p.frente - p.izq * 0.5, 0.45)
    p.apoyar()
    for lado, s in (("l", 1.0), ("r", -1.0)):
        cadera = p.en("thigh_" + lado)
        p.pierna(lado, cadera + FRENTE * 0.8 + p.izq * s * 0.26, ARRIBA + p.izq * s * 0.5, pie=ARRIBA * 0.6 + p.izq * s * 0.6 + FRENTE * 0.4)
    cadera_l, muslo_r = p.en("thigh_l"), (p.en("thigh_r") + p.en("calf_r")) * 0.5
    p.brazo("l", cadera_l + p.izq * 0.2 + FRENTE * 0.08, -FRENTE + p.izq * 0.6)
    p.brazo("r", muslo_r + ARRIBA * 0.1, -p.izq - FRENTE * 0.3, al_suelo=False)
    return p.terminar(respaldo=True)


def encogido(c):
    """Sentado contra la pared con las rodillas recogidas, la cabeza caida sobre ellas y los brazos colgando al suelo:
    el preso que murio en su celda (cabe en 0,7 m desde la pared, CAVE_REMAINS_REACH en src/sim/caves.h). De
    sentado_madero, recogido."""
    p = Pose(c, "sentado", np.radians(14.0))
    p.doblar("spine_02", "spine_03", p.frente, 0.3)
    p.doblar("spine_03", "neck_01", p.frente, 0.25)
    p.doblar("neck_01", "head", p.frente - p.izq * 0.5, 0.7)
    p.doblar("head", "head_leaf", p.frente - p.izq * 0.4, 0.4)
    p.apoyar()
    for lado, s in (("l", 1.0), ("r", -1.0)):
        cadera = p.en("thigh_" + lado)
        p.pierna(lado, cadera + FRENTE * 0.27 + p.izq * s * 0.12, ARRIBA + FRENTE * 0.6 + p.izq * s * 0.25,
                 pie=FRENTE * 0.5 + p.izq * s * 0.4 - ARRIBA * 0.6)
    for lado, s in (("l", 1.0), ("r", -1.0)):
        cadera = p.en("thigh_" + lado)
        p.brazo(lado, cadera + p.izq * s * 0.2 + FRENTE * 0.1, -FRENTE + p.izq * s * 0.7)
    return p.terminar(respaldo=True)


def revisar():
    """Lo que --check comprueba en los GLB escritos: cada cuerpo trae cada postura, apoyada (lo mas bajo de la malla,
    entre 0 y 2 cm del suelo) y tendida (lo mas alto, por debajo de 0,6 m; sentado, de 1 m)."""
    errores = []
    for ruta in CUERPOS:
        c = Cuerpo(os.path.join(ROOT, ruta))
        for nombre in POSTURAS:
            if nombre not in c.esq.clips:
                errores.append(f"{ruta}: no trae {nombre}")
                continue
            v = c.piel(*c.esq.pose_inicial(nombre))
            bajo, alto = float(v[:, 1].min()), float(v[:, 1].max())
            if not 0.0 <= bajo <= 0.02:
                errores.append(f"{ruta} {nombre}: lo mas bajo, a {bajo:.3f} m del suelo")
            if alto > (1.0 if nombre in ("yacer_sentado", "yacer_encogido") else 0.6):
                errores.append(f"{ruta} {nombre}: lo mas alto, a {alto:.2f} m")
    return errores


# Las posturas: el clip del juego (assets/animaciones.tsv) y como se arma.
POSTURAS = {
    "yacer_boca_arriba": boca_arriba, "yacer_rodilla": rodilla, "yacer_brazo": brazo, "yacer_boca_abajo": boca_abajo,
    "yacer_estirado": estirado, "yacer_costado": costado, "yacer_sentado": sentado, "yacer_encogido": encogido,
}


def main():
    args = sys.argv[1:]
    if "--ver" in args:  # una imagen de cada postura, sin escribir los GLB
        out = args[args.index("--ver") + 1]
        os.makedirs(out, exist_ok=True)
        for ruta in CUERPOS:
            c = Cuerpo(os.path.join(ROOT, ruta))
            for nombre, armar in POSTURAS.items():
                T, R = armar(c)
                v = c.piel(T, R)
                imagen(c, T, R, os.path.join(out, f"{os.path.basename(ruta)[:-4]}_{nombre}.png"))
                imagen(c, T, R, os.path.join(out, f"{os.path.basename(ruta)[:-4]}_{nombre}_cerca.png"), vistas=((25.0, -40.0), (20.0, 140.0)), escala=1.6)
                print(f"{os.path.basename(ruta)} {nombre}: lo mas bajo {v[:, 1].min():.3f} m, lo mas alto {v[:, 1].max():.2f} m, "
                      f"de {np.ptp(v[:, 0]):.2f} x {np.ptp(v[:, 2]):.2f} m")
        return
    if "--check" in args:
        errores = revisar()
        for e in errores:
            print("error:", e)
        print(f"posturas: {len(POSTURAS)} en {len(CUERPOS)} cuerpos, {len(errores)} errores")
        sys.exit(1 if errores else 0)
    if not args:
        for ruta in CUERPOS:
            c = Cuerpo(os.path.join(ROOT, ruta))
            clips = [clip(c, *armar(c), nombre) for nombre, armar in POSTURAS.items()]
            n = escribir(c, clips)
            print(f"{ruta}: {len(clips)} posturas ({n} bytes)")
        print("Sigue: python3 tools/assets/animaciones.py doc")
        return
    if "--prueba-piel" in args:  # la piel en reposo es la malla: el error mas grande, en m
        for ruta in CUERPOS:
            c = Cuerpo(os.path.join(ROOT, ruta))
            T, R = c.reposo()
            print(os.path.basename(ruta), "error de la piel en reposo:", float(np.abs(c.piel(T, R) - c.pos).max()),
                  "partes:", {p: int((c.parte == p).sum()) for p in list(PARTES) + ["otro"]})
        return


if __name__ == "__main__":
    main()
