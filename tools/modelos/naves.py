#!/usr/bin/env python3
"""Las naves del juego (vehiculo.agua.nave_*): donde se sientan los remeros, donde va el timonel y cuanto se hunde cada
una, medidas de su GLB. Escribe src/sim/naves.inc (generado: no se edita a mano), que lee src/sim/navega.c.

  python3 tools/modelos/naves.py              # mide los GLB y escribe src/sim/naves.inc
  python3 tools/modelos/naves.py --verificar  # falla si src/sim/naves.inc no es el que sale de los GLB

Cada GLB, como lo deja modelos.py traer: en metros, el largo en X con la proa a +X, Y arriba, el origen en el centro de
la base (la quilla) y la manga en Z, +Z a estribor (la derecha de quien mira a la proa). Desde arriba, el mapa de alturas
(lo mas alto de cada celda de RES m) dice:
1. El fondo de adentro: lo mas bajo del medio de la manga, en la mitad del medio del largo.
2. Las bancadas: franjas que cruzan la nave, planas en el medio de la manga y por encima del fondo, con su alto.
3. Los asientos: en cada bancada, uno a cada lado, lo mas cerca de la borda de adentro que se pueda (ASIENTO_BORDA: la
   cadera contra ella, y el asta del remo por fuera; si ahi no cabe, un poco mas adentro) y a ASIENTO_MIN m del eje como
   poco. Un asiento sirve si estan libres (nada mas alto que el banco):
   - el banco y la espalda, de ESPALDA m detras a RODILLA m delante;
   - las piernas, hasta PIES m delante (el fondo, o la bancada de adelante, vacia: hasta LIBRE_PIES m mas alta);
   - la palada: la borda de su lado, de PALADA_ATRAS m detras a PALADA_ADELANTE m delante, a lo sumo BORDA_MAX m sobre el
     banco (los escudos de la borda no dejan pasar la pala).
   Desde la proa, las dos filas en las mismas bancadas, una cada PASO m como poco: si van mas juntas, una si y una no.
   Una bancada es de borda a borda: lo plano que no llega a un costado (la cubierta de la proa, un cofre) no cuenta.
4. El timonel: en la bancada de mas atras con el medio libre; los remeros, delante de el.
5. El calado: el fondo de adentro menos SECO m. El agua del juego es un plano, y lo de adentro que quedara por debajo se
   veria inundado.
Necesita numpy y trimesh (tools/modelos/requirements.txt).
"""
import argparse
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
SALIDA = os.path.join(ROOT, "src", "sim", "naves.inc")
# En el orden de NaveTipo (src/sim/navega.h): crece al final.
NAVES = ("vehiculo.agua.nave_larga", "vehiculo.agua.nave_carga", "vehiculo.agua.nave_escudos")
ASIENTOS_MAX = 16  # NAVE_ASIENTOS_MAX (src/sim/navega.h)

RES = 0.02             # m por celda del mapa de alturas
# m de la pelvis del remero a la borda de adentro de su lado, del mejor al que todavia deja sentarlo: con 0,27, la cadera
# contra ella y el asta del remo (a 0,47 m de la pelvis a la altura de la borda: REMO_FASES, humanoide.py), por fuera.
ASIENTO_BORDA = (0.27, 0.31, 0.35, 0.38)
ASIENTO_MIN = 0.22     # m del eje, como poco: dos filas lado a lado (los hombros, casi juntos)
ESPALDA, RODILLA = 0.15, 0.12  # al remar se inclina adelante: la espalda no llega mas atras
PIES = 0.55
PALADA_ATRAS, PALADA_ADELANTE = 0.30, 0.60
BORDA_MAX = 0.45
LIBRE = 0.05           # m sobre el banco que todavia cuentan como libres (las vetas de la madera)
LIBRE_PIES = 0.10      # las piernas pasan bajo la bancada de adelante aunque suba hacia la proa (la carga, no)
PASO = 0.9             # m entre dos remeros de la misma fila
SECO = 0.08            # m del fondo de adentro sobre el agua


def alturas(v, f):
    """El mapa de alturas visto desde arriba: lo mas alto de cada celda (H x W, filas en Z y columnas en X; -inf donde
    no hay nada) y la esquina (x, z) de la celda [0, 0]."""
    lo, hi = v.min(0), v.max(0)
    W, H = int((hi[0] - lo[0]) / RES) + 2, int((hi[2] - lo[2]) / RES) + 2
    top = np.full((H, W), -np.inf)
    px, pz = (v[:, 0] - lo[0]) / RES, (v[:, 2] - lo[2]) / RES
    for a, b, c in f:
        xs, zs = (px[a], px[b], px[c]), (pz[a], pz[b], pz[c])
        x0, x1 = int(np.floor(min(xs))), min(W - 1, int(np.ceil(max(xs))))
        z0, z1 = int(np.floor(min(zs))), min(H - 1, int(np.ceil(max(zs))))
        d = (zs[1] - zs[2]) * (xs[0] - xs[2]) + (xs[2] - xs[1]) * (zs[0] - zs[2])
        if abs(d) < 1e-12:
            continue
        gx, gz = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(z0, z1 + 1) + 0.5)
        l1 = ((zs[1] - zs[2]) * (gx - xs[2]) + (xs[2] - xs[1]) * (gz - zs[2])) / d
        l2 = ((zs[2] - zs[0]) * (gx - xs[2]) + (xs[0] - xs[2]) * (gz - zs[2])) / d
        l3 = 1.0 - l1 - l2
        dentro = (l1 >= -1e-6) & (l2 >= -1e-6) & (l3 >= -1e-6)
        y = l1 * v[a, 1] + l2 * v[b, 1] + l3 * v[c, 1]
        sub = top[z0:z1 + 1, x0:x1 + 1]
        np.maximum(sub, np.where(dentro, y, -np.inf), out=sub)
    return top, lo


class Mapa:
    def __init__(self, v, f):
        self.top, self.lo = alturas(v, f)
        self.H, self.W = self.top.shape

    def col(self, x):
        return int(np.clip(round((x - self.lo[0]) / RES - 0.5), 0, self.W - 1))

    def fila(self, z):
        return int(np.clip(round((z - self.lo[2]) / RES - 0.5), 0, self.H - 1))

    def alto(self, x0, x1, z0, z1):
        """Lo mas alto en el rectangulo [x0, x1] x [z0, z1] (m); -inf si alli no hay nada."""
        c0, c1 = sorted((self.col(x0), self.col(x1)))
        f0, f1 = sorted((self.fila(z0), self.fila(z1)))
        return float(self.top[f0:f1 + 1, c0:c1 + 1].max())

    def x_de(self, c):
        return self.lo[0] + (c + 0.5) * RES


def borda_adentro(m, x, y, lado):
    """Desde el eje hacia el lado (+1 estribor, -1 babor), a la altura y del banco en x: donde empieza el costado (lo
    primero mas alto que el banco). Devuelve |z| en m, o 0 si no hay costado mas alto (no es una bancada: la cubierta
    de la proa, la tapa de un cofre)."""
    c = m.col(x)
    for k in range(1, m.H):
        f = m.fila(lado * k * RES)
        if f in (0, m.H - 1):
            return 0.0
        if m.top[f, c] > y + 0.08:
            return k * RES
    return 0.0


def medir(ruta):
    import trimesh
    me = trimesh.load(ruta, force="mesh", process=False)
    v, f = np.asarray(me.vertices, float), np.asarray(me.faces)
    m = Mapa(v, f)
    largo, manga = float(np.ptp(v[:, 0])), float(np.ptp(v[:, 2]))
    zc = m.fila(0.0)
    medio = m.top[zc - 3:zc + 4]  # el medio de la manga, +-7 cm
    # 1. El fondo de adentro.
    c0, c1 = m.col(-0.25 * largo), m.col(0.25 * largo)
    centro = medio[:, c0:c1 + 1]
    fondo = float(np.percentile(centro[np.isfinite(centro)], 10))
    # 2. Las bancadas: en el medio de la manga, plano y por encima del fondo, y de borda a borda.
    es = np.zeros(m.W, bool)
    alto_col = np.full(m.W, np.nan)
    for c in range(m.W):
        col = medio[:, c]
        if not np.isfinite(col).all() or np.ptp(col) > 0.03:
            continue
        y = float(np.median(col))
        borda = float(m.top[:, c][np.isfinite(m.top[:, c])].max())
        if not (fondo + 0.25 < y < borda - 0.05):
            continue
        x = m.x_de(c)
        ancho = borda_adentro(m, x, y, 1) + borda_adentro(m, x, y, -1)
        ocupado = np.isfinite(m.top[:, c]).sum() * RES
        if ancho >= 0.6 * ocupado:
            es[c], alto_col[c] = True, y
    bancos, c = [], 0
    while c < m.W:
        if not es[c]:
            c += 1
            continue
        d = c
        while d + 1 < m.W and (es[d + 1] or (d + 2 < m.W and es[d + 2])):
            d += 1
        cs = [k for k in range(c, d + 1) if es[k]]
        if len(cs) >= 2:
            bancos.append((float(np.mean([m.x_de(k) for k in cs])), float(np.median(alto_col[cs]))))
        c = d + 1
    # 3. y 4. El timonel y los asientos.
    def libre(x, y, z, palada_lado=0):
        if m.alto(x - ESPALDA, x + RODILLA, z - 0.2, z + 0.2) > y + LIBRE:
            return False
        if m.alto(x + RODILLA, x + PIES, z - 0.18, z + 0.18) > y + LIBRE_PIES:
            return False
        if palada_lado:
            w = borda_adentro(m, x, y, palada_lado)
            borde = m.alto(x - PALADA_ATRAS, x + PALADA_ADELANTE, palada_lado * w, palada_lado * (w + 0.25))
            if borde > y + BORDA_MAX:
                return False
        return True

    timon = None
    for x, y in sorted(bancos):
        if borda_adentro(m, x, y, 1) >= 0.2 and borda_adentro(m, x, y, -1) >= 0.2 and libre(x, y, 0.0):
            timon = (x, y, 0.0)
            break
    if timon is None:
        raise SystemExit(f"{ruta}: no hay donde sentar al timonel")
    # Las dos filas en las mismas bancadas (parejas, a la misma distancia del eje: la borda mas cerca de las dos).
    asientos, ultimo = [], None
    for x, y in sorted(bancos, reverse=True):  # desde la proa
        if x < timon[0] + 0.5 or (ultimo is not None and ultimo - x < PASO):
            continue
        borda, sirven = min(borda_adentro(m, x, y, 1), borda_adentro(m, x, y, -1)), []
        for d in ASIENTO_BORDA:  # lo mas cerca de la borda donde se sientan los dos (o uno, si no caben los dos)
            z = round(borda - d, 3)  # 0,49 - 0,27 < 0,22
            s = [(x, y, lado * z) for lado in (1, -1) if z >= ASIENTO_MIN and libre(x, y, lado * z, lado)]
            if len(s) > len(sirven):
                sirven = s
            if len(sirven) == 2:
                break
        if sirven:
            asientos += sirven
            ultimo = x
    if len(asientos) > ASIENTOS_MAX:
        raise SystemExit(f"{ruta}: {len(asientos)} asientos (NAVE_ASIENTOS_MAX {ASIENTOS_MAX})")
    calado = round(fondo - SECO, 2)
    return dict(largo=largo, manga=manga, calado=calado, fondo=fondo, bancos=bancos, asientos=asientos, timon=timon)


def num(x):
    return f"{x:.2f}f"


def texto(medidas):
    out = ["// Generado por tools/modelos/naves.py: no editar a mano. Las naves (vehiculo.agua.nave_*), medidas de su GLB:",
           "// el largo, la manga y el calado (m); los asientos de los remeros y el del timonel (x hacia la proa, y el alto",
           "// del banco y z hacia estribor, en m desde el centro de la base), desde la proa.",
           "static const NaveForma NAVE_FORMAS[NAVE_COUNT] = {"]
    for mid, d in zip(NAVES, medidas):
        out.append(f'    {{ "{mid}", {num(d["largo"])}, {num(d["manga"])}, {num(d["calado"])}, {len(d["asientos"])},')
        filas = [f"{{ {num(x)}, {num(y)}, {num(z)} }}" for x, y, z in d["asientos"]]
        out.append("      {")
        for k in range(0, len(filas), 4):
            out.append("        " + ", ".join(filas[k:k + 4]) + ",")
        out.append("      },")
        x, y, z = d["timon"]
        out.append(f"      {{ {num(x)}, {num(y)}, {num(z)} }} }},")
    out.append("};")
    return "\n".join(out) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--verificar", action="store_true", help="falla si src/sim/naves.inc no es el que sale de los GLB")
    a = ap.parse_args()
    sys.path.insert(0, os.path.join(HERE, "..", "assets"))
    import inventario
    items, errores = inventario.load()
    if errores:
        raise SystemExit("\n".join(errores))
    por_id = {it["id"]: it for it in items}
    medidas = []
    for mid in NAVES:
        d = medir(os.path.join(ROOT, inventario.path_of(por_id[mid])))
        print(f"{mid}: {d['largo']:.2f} x {d['manga']:.2f} m, fondo a {d['fondo']:.2f} m, calado {d['calado']:.2f} m, "
              f"{len(d['bancos'])} bancadas, {len(d['asientos'])} remeros, el timonel en x {d['timon'][0]:+.2f}")
        medidas.append(d)
    nuevo = texto(medidas)
    if a.verificar:
        viejo = open(SALIDA, encoding="utf-8").read() if os.path.exists(SALIDA) else ""
        if viejo != nuevo:
            raise SystemExit(f"{os.path.relpath(SALIDA, ROOT)} no es el que sale de los GLB: python3 tools/modelos/naves.py")
        print("naves.inc al dia")
        return 0
    open(SALIDA, "w", encoding="utf-8").write(nuevo)
    print(f"escrito {os.path.relpath(SALIDA, ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
