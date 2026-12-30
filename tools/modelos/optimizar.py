#!/usr/bin/env python3
"""Optimizar las mallas ya importadas: menos vertices y triangulos donde no se nota.

  python3 tools/modelos/optimizar.py <id o prefijo> ...      # p. ej. personaje.gente, estructura.muralla.muro_piedra
  python3 tools/modelos/optimizar.py --desde 2026-12-20      # las que cambiaron desde esa fecha (git)
  python3 tools/modelos/optimizar.py ... --probar            # solo el informe, sin escribir

Tres pasos, en el GLB de assets/models (lo demas del archivo, los huesos, los clips, el material y la imagen, no se toca):
1. Soldar: los vertices iguales en todo (posicion, normal, textura, color, juntas y pesos) quedan en uno, con indices.
   No cambia nada de lo que se ve: lowres, brutos.py y el esqueleto escriben tres vertices por cara aunque sus normales
   sean suaves, y la piel calcula cada uno.
2. Simplificar, con el error acotado en metros: lo que la superficie se corre como mucho.
   - Lo que tiene piel (la gente, los brutos, el esqueleto): se quitan vertices que ya estan, colapsando cada uno sobre
     un vecino (meshoptimizer: simplifyWithAttributes, con la textura y la normal en la cuenta del error). Lo que queda
     no se mueve: su textura, su normal, sus juntas y sus pesos siguen como estaban. El error, el de su clase
     (ERROR_PIEL): la cara y las manos no se tocan.
   - Lo quieto que salio de lowres (estructuras, decorado, utileria, naves): se suelda por posicion (sin las costuras
     de la textura, que frenaban todo), se simplifica igual y se vuelve a hornear como lowres: el atlas (xatlas), la
     textura desde la de antes (la nube de su superficie, sin la luz) y la luz del sol por cara (o por aristas, la
     arquitectura). Sin textura (facetado), cada cara con el color de la paleta que mas hay debajo. El error,
     ERROR_DIAG de la diagonal de la caja (menos de un pixel aunque el modelo llene la pantalla), y nunca mas de
     ERROR_MAX. Si no baja al menos GANANCIA_MIN de los triangulos, no se vuelve a hornear: queda soldada.
3. Ordenar los vertices para la cache (meshoptimizer).
Lo que no baja al menos GANANCIA_MIN (de los triangulos o de los vertices) queda como estaba, sin reescribirse.
No se tocan:
- el protagonista y los cuerpos de clase (NO_TOCAR);
- lo que tiene piel y la luz horneada cara por cara, sin indices (los brutos, el esqueleto, los animales): el juego se
  la saca con la normal de cada cara, de sus tres posiciones (model_light.c, unbake); con indices usaria la del vertice
  y se veria otra luz.
El manifiesto (arte/modelos/models_manifest.json) anota lo hecho en "optimizado" y los triangulos nuevos.
Necesita meshoptimizer (tools/modelos/requirements.txt). Despues: los .inc que salen de las mallas (murallas.py,
naves.py, puentes.py, quemadas.py) se rehacen con su script, y modelos.py check.
"""
import argparse
import ctypes
import io
import json
import os
import struct
import subprocess
import sys

import numpy as np

AQUI = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(AQUI))
sys.path.insert(0, AQUI)
import glb  # noqa: E402

MANIFIESTO = os.path.join(ROOT, "arte", "modelos", "models_manifest.json")
INVENTARIO = os.path.join(ROOT, "assets", "inventario.tsv")

ERROR_DIAG = 0.0015  # de la diagonal de la caja: lo quieto
ERROR_MAX = 0.02     # m: nunca mas, aunque el modelo sea grande
ERROR_PIEL = (("personaje.gente.", 0.004), ("personaje.bruto.", 0.006), ("personaje.restos.", 0.003))
PESO_UV = 1.5        # la textura en la cuenta del error: un texel de 256 px corrido pesa como ~6 mm
PESO_NORMAL = 0.005  # y la normal (lo que tiene piel la usa para la luz del shader)
GANANCIA_MIN = 0.08  # lo que no baja al menos esto (triangulos o vertices) no se reescribe; lo quieto, ni se rehornea
TRIS_MIN = 0.35      # nunca menos de esta parte de los triangulos
DESVIO_MAX = 2.0     # el desvio medido de verdad, como mucho estas veces el error (si no, esos vertices quedan fijos)
VUELTAS = 8          # las vueltas de simplificar, medir y fijar
# Lo que no se toca: el protagonista (piezas por muda con las costuras tapadas) y los cuerpos de clase (dan los clips, el
# esqueleto y las mascaras a la gente y a la ropa).
NO_TOCAR = ("personaje.narrativo.", "personaje.base.")

COMP = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT2": 4, "MAT3": 9, "MAT4": 16}


class OptimizarError(Exception):
    pass


# ------------------------------------------------------------------ meshoptimizer (la biblioteca de C, con sus tipos)
def _meshopt():
    from meshoptimizer import _loader
    lib, P = _loader.lib, ctypes.POINTER
    u, f, z = ctypes.c_uint, ctypes.c_float, ctypes.c_size_t
    lib.meshopt_simplifyWithAttributes.argtypes = [P(u), P(u), z, P(f), z, z, P(f), z, P(f), z, P(ctypes.c_ubyte), z, f, u, P(f)]
    lib.meshopt_simplifyWithAttributes.restype = z
    lib.meshopt_optimizeVertexCache.argtypes = [P(u), P(u), z, z]
    lib.meshopt_optimizeVertexCache.restype = None
    lib.meshopt_optimizeVertexFetchRemap.argtypes = [P(u), P(u), z, z]
    lib.meshopt_optimizeVertexFetchRemap.restype = z
    return lib


SIMPLIFY_ERROR_ABSOLUTE = 4


def _simplificar_una(idx, pos, attrs, pesos, error_m, min_tris, fijos):
    lib, P = _meshopt(), ctypes.POINTER
    dest = np.zeros_like(idx)
    err = ctypes.c_float(0.0)
    lock = P(ctypes.c_ubyte)() if fijos is None else np.ascontiguousarray(fijos, dtype=np.uint8).ctypes.data_as(P(ctypes.c_ubyte))
    n = lib.meshopt_simplifyWithAttributes(
        dest.ctypes.data_as(P(ctypes.c_uint)), idx.ctypes.data_as(P(ctypes.c_uint)), len(idx),
        pos.ctypes.data_as(P(ctypes.c_float)), len(pos), 12, attrs.ctypes.data_as(P(ctypes.c_float)), attrs.shape[1] * 4,
        pesos.ctypes.data_as(P(ctypes.c_float)), len(pesos), lock, 3 * int(min_tris), float(error_m),
        SIMPLIFY_ERROR_ABSOLUTE, ctypes.byref(err))
    return dest[:n].copy(), float(err.value)


def simplificar(idx, pos, attrs, pesos, error_m, min_tris):
    """Los indices de la malla (idx, pos) simplificada hasta error_m metros (o min_tris triangulos): solo colapsos a
    vertices que ya estan. attrs (n x k) y pesos (k): lo que tambien cuenta en el error.
    La cuenta de meshoptimizer (cuadricas pesadas por area) subestima lo que se pierde en las puntas finas: un pico de
    tres caras angostas (el del muro de piedra, de 80 cm) le cuesta casi nada. Por eso cada vuelta se mide de verdad
    (desvio: la distancia de la superficie de antes a la nueva) y lo que se corrio mas de DESVIO_MAX veces el error queda
    fijo para la siguiente, hasta VUELTAS. Devuelve (indices, desvio medido en m)."""
    idx = np.ascontiguousarray(idx, dtype=np.uint32)
    pos = np.ascontiguousarray(pos, dtype=np.float32)
    attrs = np.ascontiguousarray(attrs, dtype=np.float32).reshape(len(pos), -1)
    pesos = np.ascontiguousarray(pesos, dtype=np.float32)
    f0 = idx.reshape(-1, 3).astype(np.int64)
    puntos, de_vertice = _muestras(pos.astype(np.float64), f0)
    fijos = np.zeros(len(pos), np.uint8)
    for _ in range(VUELTAS):
        nuevo, _ = _simplificar_una(idx, pos, attrs, pesos, error_m, min_tris, fijos)
        d = desvio(puntos, pos.astype(np.float64), nuevo.reshape(-1, 3).astype(np.int64), DESVIO_MAX * error_m)
        lejos = d > DESVIO_MAX * error_m
        if not lejos.any():
            return nuevo, float(d.max(initial=0.0))
        mas = np.unique(de_vertice[lejos].reshape(-1))
        if fijos[mas].all():
            break
        fijos[mas] = 1
    return idx.copy(), 0.0  # no hubo manera: queda como estaba


def _muestras(v, f):
    """Puntos de la superficie para medir el desvio: cada vertice, el centro de cada cara y los BARY de cada una; y los
    vertices a fijar si ese punto se corre (los de su cara; el vertice solo, si es un vertice)."""
    usados = np.unique(f)
    bary = np.array([[1 / 3, 1 / 3, 1 / 3], [0.6, 0.2, 0.2], [0.2, 0.6, 0.2], [0.2, 0.2, 0.6], [0.5, 0.5, 0.0],
                     [0.0, 0.5, 0.5], [0.5, 0.0, 0.5]])
    pts = np.einsum("kj,fjd->fkd", bary, v[f]).reshape(-1, 3)
    de_cara = np.repeat(f, len(bary), axis=0)
    return np.vstack([v[usados], pts]), np.vstack([np.repeat(usados[:, None], 3, axis=1), de_cara])


def _dist_triangulo(p, a, b, c):
    """La distancia de cada punto p a su triangulo (a, b, c), todos (n x 3): la region de Voronoi (Ericson, 5.1.5)."""
    ab, ac, ap = b - a, c - a, p - a
    d1, d2 = np.einsum("ij,ij->i", ab, ap), np.einsum("ij,ij->i", ac, ap)
    bp = p - b
    d3, d4 = np.einsum("ij,ij->i", ab, bp), np.einsum("ij,ij->i", ac, bp)
    cp = p - c
    d5, d6 = np.einsum("ij,ij->i", ab, cp), np.einsum("ij,ij->i", ac, cp)
    va, vb, vc = d3 * d6 - d5 * d4, d5 * d2 - d1 * d6, d1 * d4 - d3 * d2
    q = np.empty_like(p)
    hecho = np.zeros(len(p), bool)

    def poner(m, val):
        m = m & ~hecho
        q[m] = val[m] if val.ndim == 2 else val
        hecho[m] = True

    poner((d1 <= 0) & (d2 <= 0), a)
    poner((d3 >= 0) & (d4 <= d3), b)
    with np.errstate(divide="ignore", invalid="ignore"):
        poner((vc <= 0) & (d1 >= 0) & (d3 <= 0), a + ab * np.nan_to_num(d1 / (d1 - d3))[:, None])
        poner((d6 >= 0) & (d5 <= d6), c)
        poner((vb <= 0) & (d2 >= 0) & (d6 <= 0), a + ac * np.nan_to_num(d2 / (d2 - d6))[:, None])
        poner((va <= 0) & ((d4 - d3) >= 0) & ((d5 - d6) >= 0),
              b + (c - b) * np.nan_to_num((d4 - d3) / ((d4 - d3) + (d5 - d6)))[:, None])
        den = va + vb + vc
        v_ = np.nan_to_num(vb / den)
        w_ = np.nan_to_num(vc / den)
    poner(np.ones(len(p), bool), a + ab * v_[:, None] + ac * w_[:, None])
    return np.linalg.norm(p - q, axis=1)


def desvio(puntos, v, f, umbral=0.0, vecinos=16):
    """La distancia de cada punto a la superficie (v, f): exacta a los triangulos candidatos, los de las muestras mas
    cercanas de esa superficie (densas: cada triangulo con sus BARY y mas segun su area). Con caras angostas, las
    muestras cercanas pueden ser todas de las vecinas: los puntos que pasan de umbral se miden contra todas."""
    mejor = _desvio_candidatos(puntos, v, f, vecinos)
    revisar = np.flatnonzero(mejor > umbral)
    tri = v[f]
    for i in range(0, len(revisar), 256):
        r = revisar[i:i + 256]
        p = np.repeat(puntos[r], len(tri), axis=0)
        t = np.tile(tri, (len(r), 1, 1))
        mejor[r] = _dist_triangulo(p, t[:, 0], t[:, 1], t[:, 2]).reshape(len(r), len(tri)).min(axis=1)
    return mejor


def _desvio_candidatos(puntos, v, f, vecinos):
    from scipy.spatial import cKDTree
    if len(f) == 0:
        return np.full(len(puntos), np.inf)
    tri = v[f]
    area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1) * 0.5
    extra = np.minimum(np.ceil(area / max(area.sum(), 1e-12) * 200000).astype(int), 400)
    rng = np.random.default_rng(7)
    r = rng.random((int(extra.sum()), 2))
    r = np.where(r.sum(1, keepdims=True) > 1, 1 - r, r)
    de = np.repeat(np.arange(len(f)), extra)
    pts = tri[de, 0] + (tri[de, 1] - tri[de, 0]) * r[:, :1] + (tri[de, 2] - tri[de, 0]) * r[:, 1:]
    bary = np.array([[1, 0, 0], [0, 1, 0], [0, 0, 1], [1 / 3, 1 / 3, 1 / 3]], float)
    pts = np.vstack([np.einsum("kj,fjd->fkd", bary, tri).reshape(-1, 3), pts])
    de = np.concatenate([np.repeat(np.arange(len(f)), len(bary)), de])
    _, k = cKDTree(pts).query(puntos, k=min(vecinos, len(pts)))
    cand = de[k]
    mejor = np.full(len(puntos), np.inf)
    for j in range(cand.shape[1]):
        t = tri[cand[:, j]]
        mejor = np.minimum(mejor, _dist_triangulo(puntos, t[:, 0], t[:, 1], t[:, 2]))
    return mejor


def ordenar(idx, n_vert):
    """Los indices en el orden de la cache de vertices, y el orden de los vertices (remap: el nuevo de cada viejo)."""
    lib, P = _meshopt(), ctypes.POINTER
    idx = np.ascontiguousarray(idx, dtype=np.uint32)
    out = np.zeros_like(idx)
    lib.meshopt_optimizeVertexCache(out.ctypes.data_as(P(ctypes.c_uint)), idx.ctypes.data_as(P(ctypes.c_uint)), len(idx), n_vert)
    remap = np.zeros(n_vert, dtype=np.uint32)
    lib.meshopt_optimizeVertexFetchRemap(remap.ctypes.data_as(P(ctypes.c_uint)), out.ctypes.data_as(P(ctypes.c_uint)),
                                         len(out), n_vert)
    return out, remap


# ------------------------------------------------------------------ el GLB: leer y reescribir la primitiva
def leer_bytes(data):
    """(json, bin) de un GLB en memoria."""
    if data[:4] != b"glTF":
        raise OptimizarError("no es un GLB")
    js, bn, pos = None, b"", 12
    while pos + 8 <= len(data):
        size, kind = struct.unpack("<I4s", data[pos:pos + 8])
        if kind == b"JSON":
            js = json.loads(data[pos + 8:pos + 8 + size].decode("utf-8"))
        elif kind == b"BIN\x00":
            bn = data[pos + 8:pos + 8 + size]
        pos += 8 + size
    if js is None:
        raise OptimizarError("falta el bloque JSON")
    return js, bn


def accesor(js, bn, i):
    a = js["accessors"][i]
    if "sparse" in a or "bufferView" not in a:
        raise OptimizarError(f"accesor {i} disperso o sin datos")
    bv = js["bufferViews"][a["bufferView"]]
    dt, k = np.dtype(COMP[a["componentType"]]), NCOMP[a["type"]]
    off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    paso = bv.get("byteStride", dt.itemsize * k)
    if paso == dt.itemsize * k:
        return np.frombuffer(bn, dtype=dt, count=a["count"] * k, offset=off).reshape(a["count"], k).copy()
    filas = [np.frombuffer(bn, dtype=dt, count=k, offset=off + r * paso) for r in range(a["count"])]
    return np.array(filas, dtype=dt).reshape(a["count"], k)


def primitiva(js, bn):
    """La unica primitiva de triangulos del GLB: (primitiva, atributos {nombre: array}, indices o None)."""
    prims = [p for m in js.get("meshes", []) for p in m["primitives"]]
    if len(prims) != 1 or prims[0].get("mode", 4) != 4:
        raise OptimizarError(f"{len(prims)} primitivas: solo una de triangulos")
    pr = prims[0]
    if pr.get("targets"):
        raise OptimizarError("tiene morph targets")
    at = {k: accesor(js, bn, v) for k, v in pr["attributes"].items()}
    idx = accesor(js, bn, pr["indices"]).reshape(-1).astype(np.int64) if "indices" in pr else None
    return pr, at, idx


def reescribir(js, bn, pr, at, idx):
    """El GLB (bytes) con la primitiva pr hecha de at (los mismos atributos, nuevos datos) e idx (indices; u16 si
    alcanza). Lo demas del archivo queda igual."""
    js = json.loads(json.dumps(js))
    pr = next(p for m in js["meshes"] for p in m["primitives"])
    usados = {}  # bufferView -> accesores que lo usan
    for i, a in enumerate(js["accessors"]):
        if "bufferView" in a:
            usados.setdefault(a["bufferView"], set()).add(i)
    propios = set(pr["attributes"].values()) | ({pr["indices"]} if "indices" in pr else set())
    for i in propios:
        if usados.get(js["accessors"][i]["bufferView"], set()) - propios:
            raise OptimizarError("la primitiva comparte sus datos con otra cosa")
    nuevo = {}  # bufferView -> bytes
    n = len(next(iter(at.values())))
    for nombre, acc_i in pr["attributes"].items():
        a = js["accessors"][acc_i]
        datos = np.ascontiguousarray(at[nombre], dtype=COMP[a["componentType"]])
        nuevo[a["bufferView"]] = datos.tobytes()
        a["count"], a["byteOffset"] = n, 0
        js["bufferViews"][a["bufferView"]].pop("byteStride", None)
        if nombre == "POSITION":
            a["min"], a["max"] = datos.min(axis=0).tolist(), datos.max(axis=0).tolist()
        else:
            a.pop("min", None), a.pop("max", None)
    tipo = 5123 if n < 65536 else 5125
    datos = np.ascontiguousarray(idx, dtype=COMP[tipo]).tobytes()
    if "indices" in pr:
        a = js["accessors"][pr["indices"]]
    else:
        js["bufferViews"].append({"buffer": 0, "byteOffset": 0, "byteLength": 0, "target": 34963})
        js["accessors"].append({"bufferView": len(js["bufferViews"]) - 1})
        pr["indices"] = len(js["accessors"]) - 1
        a = js["accessors"][-1]
    a.update({"componentType": tipo, "count": int(len(idx)), "type": "SCALAR", "byteOffset": 0})
    a.pop("min", None), a.pop("max", None)
    nuevo[a["bufferView"]] = datos
    blob = bytearray()
    for i, bv in enumerate(js["bufferViews"]):
        trozo = nuevo.get(i)
        if trozo is None:
            o = bv.get("byteOffset", 0)
            trozo = bn[o:o + bv["byteLength"]]
        blob += b"\x00" * (-len(blob) % 4)
        bv["byteOffset"], bv["byteLength"], bv["buffer"] = len(blob), len(trozo), 0
        blob += trozo
    blob += b"\x00" * (-len(blob) % 4)
    js["buffers"] = [{"byteLength": len(blob)}]
    texto = json.dumps(js, separators=(",", ":")).encode("utf-8")
    texto += b" " * (-len(texto) % 4)
    out = io.BytesIO()
    out.write(struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(texto) + 8 + len(blob)))
    out.write(struct.pack("<I4s", len(texto), b"JSON") + texto)
    out.write(struct.pack("<I4s", len(blob), b"BIN\x00") + bytes(blob))
    return out.getvalue()


# ------------------------------------------------------------------ los pasos
def soldar(at, idx):
    """Los vertices iguales en todos sus atributos, en uno: (atributos, indices). Sin perdida."""
    n = len(at["POSITION"])
    if idx is None:
        idx = np.arange(n)
    clave = np.concatenate([np.ascontiguousarray(a).view(np.uint8).reshape(n, -1) for a in at.values()], axis=1)
    _, primero, inv = np.unique(clave, axis=0, return_index=True, return_inverse=True)
    return {k: a[primero] for k, a in at.items()}, inv.reshape(-1)[idx]


def compactar(at, idx):
    """Sin los vertices que no usa ninguna cara, y en el orden de la cache."""
    usados, nuevo = np.unique(idx, return_inverse=True)
    at = {k: a[usados] for k, a in at.items()}
    idx, remap = ordenar(nuevo.reshape(-1), len(usados))
    orden = np.argsort(remap)
    return {k: a[orden] for k, a in at.items()}, remap[idx].astype(np.int64)


def caras_validas(v, f):
    tri = v[f]
    area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
    return f[area > 1e-12 * max(1.0, float(area.max(initial=0.0)))]


def error_de(mid, pos):
    for prefijo, e in ERROR_PIEL:
        if mid.startswith(prefijo):
            return e
    diag = float(np.linalg.norm(pos.max(axis=0) - pos.min(axis=0)))
    return min(ERROR_MAX, ERROR_DIAG * diag)


def con_piel(mid, js, at):
    """Lo que se simplifica conservando los vertices: lo que tiene piel o ya viene con indices (la gente)."""
    return "JOINTS_0" in at or bool(js.get("skins"))


def simplificar_conservando(at, idx, error_m):
    """Paso 2 de lo que tiene piel: los indices simplificados, con la textura y la normal en la cuenta."""
    cols, pesos = [], []
    if "TEXCOORD_0" in at:
        cols.append(at["TEXCOORD_0"].astype(np.float32))
        pesos += [PESO_UV, PESO_UV]
    if "NORMAL" in at:
        cols.append(at["NORMAL"].astype(np.float32))
        pesos += [PESO_NORMAL] * 3
    attrs = np.concatenate(cols, axis=1) if cols else np.zeros((len(at["POSITION"]), 1), np.float32)
    pesos = pesos or [0.0]
    tris = len(idx) // 3
    nuevo, err = simplificar(idx, at["POSITION"], attrs, pesos, error_m, max(4, int(np.ceil(TRIS_MIN * tris))))
    return nuevo.astype(np.int64), err


def _luz(nrm):
    import lowres
    return lowres.AMBIENT + lowres.DIFFUSE * np.clip(np.asarray(nrm) @ lowres.SUN, 0.0, 1.0)


def rehornear(path, js, bn, at, error_m, params, nombre):
    """Paso 2 de lo quieto de lowres: soldada por posicion, simplificada y horneada otra vez. Devuelve (bytes, informe) o
    None si no baja GANANCIA_MIN."""
    import lowres
    pos = at["POSITION"].astype(np.float64)
    tris_in = len(pos) // 3
    escala = max(float(np.ptp(pos, axis=0).max()), 1e-9) * 1e-6
    _, primero, inv = np.unique(np.round(pos / escala).astype(np.int64), axis=0, return_index=True, return_inverse=True)
    v, f = pos[primero], inv.reshape(-1, 3)
    nuevo, _ = simplificar(f.reshape(-1), v, np.zeros((len(v), 1), np.float32), [0.0], error_m,
                           max(4, int(np.ceil(TRIS_MIN * tris_in))))
    f2 = caras_validas(v, nuevo.reshape(-1, 3).astype(np.int64))
    if len(f2) > (1.0 - GANANCIA_MIN) * tris_in:
        return None
    luz = bool(params.get("luz", not np.all(at["COLOR_0"][:, :3] == 255))) if "COLOR_0" in at else False
    nrm = at["NORMAL"].reshape(-1, 3, 3)
    tri = pos.reshape(-1, 3, 3)
    fn = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    fn /= np.maximum(np.linalg.norm(fn, axis=1, keepdims=True), 1e-12)
    aristas = lowres.ARQ_ARISTAS if float(np.einsum("fkc,fc->fk", nrm, fn).min()) < 0.9999 else 0.0
    if "TEXCOORD_0" in at:
        _, cloud_p, cloud_c, cloud_n = lowres._load(path, lowres.TEXTURA_PUNTOS, normales=True)
        usados = v[np.unique(f2)]
        lo, hi = usados.min(axis=0), usados.max(axis=0)
        base = np.array([(lo[0] + hi[0]) * 0.5, lo[1], (lo[2] + hi[2]) * 0.5])  # como lowres: asi queda donde estaba
        return lowres._convertir_textura(v, f2, cloud_p, cloud_c, (1.0, 1.0, 1.0), tris_in, 0.0, None, 1.0, -base, luz,
                                         nombre, tam_textura(js, bn), aristas, cloud_n)
    # Facetado: cada cara nueva, con el color de la cara de antes que mas hay debajo (sus puntos BARY), sin la luz de
    # aquella y con la suya.
    from scipy.spatial import cKDTree
    viejo = at["COLOR_0"].reshape(-1, 3, at["COLOR_0"].shape[1])[:, 0, :3].astype(np.float64) if "COLOR_0" in at else \
        np.full((tris_in, 3), 255.0)
    if luz:
        viejo = viejo / _luz(fn)[:, None]
    nube = np.einsum("kj,fjd->fkd", lowres.BARY, tri).reshape(-1, 3)
    de_cara = np.repeat(np.arange(tris_in), len(lowres.BARY))
    t2 = v[f2]
    muestras = np.einsum("kj,fjd->fkd", lowres.BARY, t2).reshape(-1, 3)
    _, k = cKDTree(nube).query(muestras, k=1)
    votos = de_cara[k].reshape(len(t2), len(lowres.BARY))
    paleta, cual = np.unique(np.rint(viejo).astype(np.int64), axis=0, return_inverse=True)
    cual = cual.reshape(-1)[votos]
    color = paleta[np.array([np.bincount(r).argmax() for r in cual])].astype(np.float64)
    n2 = np.cross(t2[:, 1] - t2[:, 0], t2[:, 2] - t2[:, 0])
    n2 /= np.maximum(np.linalg.norm(n2, axis=1, keepdims=True), 1e-12)
    if luz:
        color = color * _luz(n2)[:, None]
    data = lowres._glb_bytes(t2.reshape(-1, 3), np.repeat(n2, 3, axis=0), np.repeat(np.clip(np.rint(color), 0, 255), 3, axis=0),
                             nombre)
    return data, {"tris": int(len(f2))}


def tam_textura(js, bn):
    """El lado de la textura embebida (256 si no se puede medir)."""
    for im in js.get("images", []):
        if "bufferView" in im:
            bv = js["bufferViews"][im["bufferView"]]
            o = bv.get("byteOffset", 0)
            wh = glb._image_size(bn[o:o + bv["byteLength"]])
            if wh:
                return int(max(wh))
    return 256


def optimizar_glb(mid, path, params=None, simplificar_ok=True, forzar=False):
    """Lo optimizado (bytes) y el informe de un GLB: los tres pasos. Lo que ya se optimizo (asset.extras.optimizado)
    no se vuelve a simplificar (el error se sumaria): solo con forzar."""
    with open(path, "rb") as fh:
        crudo = fh.read()
    js, bn = leer_bytes(crudo)
    if mid.startswith(NO_TOCAR):
        raise OptimizarError("se deja como esta")
    if js.get("asset", {}).get("extras", {}).get("optimizado") and not forzar:
        raise OptimizarError("ya optimizada")
    pr, at, idx = primitiva(js, bn)
    if idx is None and "COLOR_0" in at and con_piel(mid, js, at):
        raise OptimizarError("luz horneada cara por cara: el juego la saca por cara (model_light.c)")
    tris0 = (len(idx) if idx is not None else len(at["POSITION"])) // 3
    vert0 = len(at["POSITION"])
    informe = {"tris_antes": int(tris0), "vertices_antes": int(vert0), "modo": "soldada"}
    error_m = error_de(mid, at["POSITION"].astype(np.float64))
    generador = js.get("asset", {}).get("generator", "")
    if simplificar_ok and not con_piel(mid, js, at) and "lowres" in generador and idx is None and not js.get("skins"):
        nombre = js.get("nodes", [{}])[0].get("name", mid)
        hecho = rehornear(path, js, bn, at, error_m, params or {}, nombre)
        if hecho is not None:
            js, bn = leer_bytes(hecho[0])
            pr, at, idx = primitiva(js, bn)
            informe.update({"modo": "rehorneada", "error_m": round(error_m, 4)})
    at, idx = soldar(at, idx)
    if simplificar_ok and con_piel(mid, js, at):
        nuevo, err = simplificar_conservando(at, idx, error_m)
        if len(nuevo) < len(idx):
            idx = nuevo
            informe.update({"modo": "simplificada", "error_m": round(error_m, 4), "error_medido_m": round(err, 5)})
    at, idx = compactar(at, idx)
    informe.update({"tris": int(len(idx) // 3), "vertices": int(len(at["POSITION"]))})
    if informe["tris"] > (1.0 - GANANCIA_MIN) * tris0 and informe["vertices"] > (1.0 - GANANCIA_MIN) * vert0:
        raise OptimizarError(f"gana poco: {tris0} -> {informe['tris']} triangulos, {vert0} -> {informe['vertices']} vertices")
    extras = js.setdefault("asset", {}).setdefault("extras", {})
    extras["optimizado"] = {k: informe[k] for k in ("modo", "error_m", "tris_antes", "vertices_antes") if k in informe}
    data = reescribir(js, bn, pr, at, idx)
    informe.update({"bytes_antes": len(crudo), "bytes": len(data)})
    return data, informe


# ------------------------------------------------------------------ que optimizar
def inventario():
    filas = {}
    with open(INVENTARIO, encoding="utf-8") as fh:
        for linea in fh:
            c = linea.rstrip("\n").split("\t")
            if len(c) > 5 and "." in c[0] and not c[0].startswith("#"):
                filas[c[0]] = c
    return filas


def ruta(mid):
    cat, sub, nombre = mid.split(".", 2)
    return os.path.join(ROOT, "assets", "models", cat, sub, nombre + ".glb")


def cambiadas_desde(fecha):
    out = subprocess.run(["git", "log", f"--since={fecha}", "--name-only", "--format=", "--", "assets/models"], cwd=ROOT,
                         capture_output=True, text=True, check=True).stdout
    return {os.path.join(ROOT, line.strip()) for line in out.splitlines() if line.strip().endswith(".glb")}


def elegir(pedidos, desde):
    inv = inventario()
    cambiadas = cambiadas_desde(desde) if desde else None
    ids = []
    for mid in sorted(inv):
        p = ruta(mid)
        if not os.path.exists(p):
            continue
        if cambiadas is not None and p not in cambiadas:
            continue
        if pedidos and not any(mid == q or mid.startswith(q.rstrip(".") + ".") for q in pedidos):
            continue
        ids.append(mid)
    return ids


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ids", nargs="*", help="ids del inventario o prefijos (personaje.gente)")
    ap.add_argument("--desde", help="las que cambiaron desde esta fecha (git log), p. ej. 2026-12-20")
    ap.add_argument("--probar", action="store_true", help="solo el informe")
    ap.add_argument("--solo-soldar", action="store_true", help="sin simplificar (sin perdida)")
    ap.add_argument("--forzar", action="store_true", help="tambien lo ya optimizado (el error se suma)")
    a = ap.parse_args(argv)
    if not a.ids and not a.desde:
        ap.error("di que modelos (ids o --desde)")
    ids = elegir(a.ids, a.desde)
    with open(MANIFIESTO, encoding="utf-8") as fh:
        manifiesto = json.load(fh)
    total = [0, 0, 0, 0]
    hechos = 0
    for mid in ids:
        entrada = manifiesto["models"].get(mid, {})
        try:
            data, inf = optimizar_glb(mid, ruta(mid), entrada.get("params"), not a.solo_soldar, a.forzar)
        except OptimizarError as e:
            print(f"{mid}: sin tocar ({e})")
            continue
        hechos += 1
        total[0] += inf["tris_antes"]
        total[1] += inf["tris"]
        total[2] += inf["vertices_antes"]
        total[3] += inf["vertices"]
        print(f"{mid}: {inf['modo']}, {inf['tris_antes']} -> {inf['tris']} triangulos, {inf['vertices_antes']} -> "
              f"{inf['vertices']} vertices" + (f" (error {inf['error_m'] * 100:.2f} cm)" if "error_m" in inf else ""))
        if a.probar:
            continue
        with open(ruta(mid), "wb") as fh:
            fh.write(data)
        if mid in manifiesto["models"]:
            entrada["optimizado"] = {k: inf[k] for k in ("modo", "error_m", "tris_antes", "vertices_antes", "vertices") if k in inf}
            entrada["tris"] = inf["tris"]
    if not a.probar:
        with open(MANIFIESTO, "w", encoding="utf-8") as fh:
            json.dump(manifiesto, fh, ensure_ascii=False, indent=2)
            fh.write("\n")
    print(f"{hechos} de {len(ids)} modelos: {total[0]} -> {total[1]} triangulos, {total[2]} -> {total[3]} vertices")


if __name__ == "__main__":
    main()
