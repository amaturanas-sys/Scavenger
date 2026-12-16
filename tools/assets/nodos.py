#!/usr/bin/env python3
"""Texturas con nodos, a la manera de Material Maker (MIT, Rodolphe Suescun).

Cada textura es un grafo de nodos, escrito en un JSON de arte/fuentes/texturas/, y este script lo dibuja. Del programa
se toma la idea, no el codigo (es una aplicacion de Godot y pide GPU):
  - los nodos son periodicos: la textura empalma sola al repetirse;
  - la forma sale de un mapa de alturas, y la luz, de su relieve (de arriba a la izquierda), como sus nodos de normal y
    de oclusion. El brillo de cada pixel sigue a su altura, y el shader del suelo usa ese brillo para mezclar una
    textura con su vecina (src/world/terrain.c, GROUND_GLSL_FS): la piedra tapa a la junta, no al reves.

Uso (con el Python de .venv, que tiene numpy y Pillow):
  .venv/bin/python tools/assets/nodos.py terreno             rehace assets/terrain/texturas.png desde
                                                             arte/fuentes/texturas/terreno.json, y su guia
  .venv/bin/python tools/assets/nodos.py ver <nombre> <png>  una textura sola, repetida 3x3 y a x8, para mirarla
  .venv/bin/python tools/assets/nodos.py check               que el atlas sea el que sale de los grafos

Cada textura del JSON: nombre, celda (su lugar en el atlas: lo fija el juego, TerrainTex en terrain.c), nodos, salida
(el nodo que se pinta), gris [bajo, alto] (de 0 a 255: lo que valen 0 y 1), niveles (cuantos grises, para que el pixel
se lea nitido a 640x360) y tinte [r, g, b] o colores [[t, [r, g, b]], ...] (un degradado). Se dibuja a SUPER veces la
celda y se promedia: el borde de una piedra no sale dentado. Despues se estira para que use todo [bajo, alto]
(estirar: false lo evita).

Los nodos (cada uno da un arreglo de 0 a 1; donde va un numero, puede ir el nombre de otro nodo):
  ruido     escala (celdas de su rejilla por vuelta), octavas, ganancia, semilla       Perlin en fbm, de 0 a 1
  celdas    escala, semilla, jitter, salida: f1 | f2 | borde | valor                    Voronoi (Worley), de 0 a 1
  piedras   escala, semilla, jitter, radio [min, max], alto [min, max], alargar,
            forma: cupula | cono | meseta                                               cantos sueltos (alturas)
  ondas     kx, ky (vueltas por celda: enteros), fase, forma: seno | triangulo | duna    bandas
  torcer    entrada, campo_x, campo_y, fuerza (en celdas)                                deforma el dominio
  mezclar   a, b, modo: mezcla (con t) | suma | resta | producto | maximo | minimo, peso
  niveles   entrada, de [bajo, alto], gamma
  umbral    entrada, corte, suave
  invertir  entrada
  pliegue   entrada                                                                       1 - |2x - 1|: crestas
  franjas   anchos, tonos, junta, oscuro                                                   capas horizontales
  relieve   entrada (alturas), fuerza (px de alto por 1), luz [x, y], elevacion (grados)   la luz: 0,5 en lo llano
  cavidad   entrada (alturas), radio (px), fuerza                                         lo hondo, mas oscuro
  constante valor
"""
import json
import math
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
GRAFOS = os.path.join(ROOT, "arte", "fuentes", "texturas", "terreno.json")
ATLAS = os.path.join(ROOT, "assets", "terrain", "texturas.png")
CELDA = 32
COLS = 4
SUPER = 4
S = CELDA * SUPER

_T = (np.arange(S) + 0.5) / S
U, V = np.meshgrid(_T, _T)  # u: a la derecha (columnas); v: hacia abajo (filas)


def _rng(semilla):
    return np.random.default_rng(int(semilla) * 7919 + 17)


def _norm(a):
    lo, hi = float(a.min()), float(a.max())
    return (a - lo) / (hi - lo) if hi > lo else np.zeros_like(a)


def _smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0) if b != a else (x >= a).astype(float)
    return t * t * (3.0 - 2.0 * t)


def _perlin(n, semilla):
    """Ruido de gradiente con n x n celdas por vuelta: se repite en la celda."""
    r = _rng(semilla)
    ang = r.uniform(0.0, 2.0 * math.pi, (n, n))
    gx, gy = np.cos(ang), np.sin(ang)
    x, y = U * n, V * n
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - x0, y - y0

    def esquina(ix, iy, dx, dy):
        ix, iy = ix % n, iy % n
        return gx[iy, ix] * dx + gy[iy, ix] * dy

    n00, n10 = esquina(x0, y0, fx, fy), esquina(x0 + 1, y0, fx - 1.0, fy)
    n01, n11 = esquina(x0, y0 + 1, fx, fy - 1.0), esquina(x0 + 1, y0 + 1, fx - 1.0, fy - 1.0)
    wx, wy = fx ** 3 * (fx * (fx * 6 - 15) + 10), fy ** 3 * (fy * (fy * 6 - 15) + 10)
    return (n00 * (1 - wx) + n10 * wx) * (1 - wy) + (n01 * (1 - wx) + n11 * wx) * wy


def _vecinos(n, semilla, jitter):
    """Las semillas de una rejilla de n x n (una corrida en cada celda) vistas desde cada pixel: por cada una de las 9
    celdas de alrededor, (dx, dy) del pixel a su semilla (en celdas) y su numero."""
    r = _rng(semilla)
    jx, jy = jitter * (r.random((n, n)) - 0.5), jitter * (r.random((n, n)) - 0.5)
    x, y = U * n, V * n
    cx, cy = np.floor(x).astype(int), np.floor(y).astype(int)
    for oy in (-1, 0, 1):
        for ox in (-1, 0, 1):
            ix, iy = cx + ox, cy + oy
            wx, wy = ix % n, iy % n
            qx, qy = ix + 0.5 + jx[wy, wx], iy + 0.5 + jy[wy, wx]
            yield x - qx, y - qy, wy * n + wx


class Grafo:
    def __init__(self, nodos):
        self.nodos, self.hechos = nodos, {}

    def valor(self, p, clave, defecto=0.0):
        """Un parametro: un numero o el nombre de otro nodo."""
        v = p.get(clave, defecto)
        return self.nodo(v) if isinstance(v, str) else float(v)

    def nodo(self, nombre):
        if nombre not in self.hechos:
            if nombre not in self.nodos:
                raise SystemExit(f"no hay un nodo '{nombre}'")
            p = self.nodos[nombre]
            hacer = getattr(self, "n_" + p["tipo"], None)
            if hacer is None:
                raise SystemExit(f"'{nombre}': no hay nodos de tipo '{p['tipo']}'")
            self.hechos[nombre] = np.asarray(hacer(p), dtype=float) * np.ones((S, S))
        return self.hechos[nombre]

    # ------------------------------------------------------------------ los nodos
    def n_constante(self, p):
        return float(p.get("valor", 0.0))

    def n_ruido(self, p):
        n, total, amp, norma = int(p.get("escala", 4)), 0.0, 1.0, 0.0
        for o in range(int(p.get("octavas", 1))):
            total = total + amp * _perlin(n * 2 ** o, int(p.get("semilla", 0)) + 101 * o)
            norma += amp
            amp *= float(p.get("ganancia", 0.5))
        return _norm(total / norma)

    def n_celdas(self, p):
        n, salida = int(p.get("escala", 4)), p.get("salida", "f1")
        f1, f2, cual = np.full((S, S), 9.0), np.full((S, S), 9.0), np.zeros((S, S), dtype=int)
        for dx, dy, k in _vecinos(n, p.get("semilla", 0), float(p.get("jitter", 0.8))):
            d = np.hypot(dx, dy)
            cerca = d < f1
            f2 = np.where(cerca, f1, np.minimum(f2, d))
            cual = np.where(cerca, k, cual)
            f1 = np.where(cerca, d, f1)
        if salida == "valor":
            return _rng(int(p.get("semilla", 0)) + 3).random(n * n)[cual]
        return np.clip({"f1": f1, "f2": f2 * 0.6, "borde": (f2 - f1) * 2.0}[salida], 0.0, 1.0)

    def n_piedras(self, p):
        n = int(p.get("escala", 4))
        rmin, rmax = p.get("radio", [0.4, 0.55])
        amin, amax = p.get("alto", [0.7, 1.0])
        alargar, forma = float(p.get("alargar", 1.0)), p.get("forma", "cupula")
        r = _rng(int(p.get("semilla", 0)) + 5)
        rad, alto = rmin + (rmax - rmin) * r.random(n * n), amin + (amax - amin) * r.random(n * n)
        ang, asp = r.uniform(0, math.pi, n * n), 1.0 + (alargar - 1.0) * r.random(n * n)
        h = np.zeros((S, S))
        for dx, dy, k in _vecinos(n, p.get("semilla", 0), float(p.get("jitter", 0.7))):
            c, s = np.cos(ang[k]), np.sin(ang[k])
            ex, ey = (dx * c + dy * s) / asp[k], (-dx * s + dy * c) * asp[k]
            t = np.hypot(ex, ey) / rad[k]
            if forma == "cono":
                f = np.clip(1.0 - t, 0.0, 1.0)
            elif forma == "meseta":
                f = _smooth(1.0, 0.75, t)
            else:
                f = np.sqrt(np.clip(1.0 - t * t, 0.0, 1.0))
            h = np.maximum(h, alto[k] * f)
        return h

    def n_ondas(self, p):
        fase = 2.0 * math.pi * (int(p.get("kx", 0)) * U + int(p.get("ky", 1)) * V) + float(p.get("fase", 0.0))
        forma = p.get("forma", "seno")
        if forma == "seno":
            return 0.5 + 0.5 * np.sin(fase)
        t = np.mod(fase / (2.0 * math.pi), 1.0)
        if forma == "triangulo":
            return 1.0 - np.abs(2.0 * t - 1.0)
        a = float(p.get("cresta", 0.75))  # duna: sube despacio hasta la cresta y cae de golpe
        return np.where(t < a, t / a, (1.0 - t) / (1.0 - a))

    def n_torcer(self, p):
        img, f = self.nodo(p["entrada"]), float(p.get("fuerza", 0.05))
        x = U + f * 2.0 * (self.nodo(p["campo_x"]) - 0.5)
        y = V + f * 2.0 * (self.nodo(p["campo_y"]) - 0.5) if "campo_y" in p else V
        fx, fy = x * S - 0.5, y * S - 0.5
        x0, y0 = np.floor(fx).astype(int), np.floor(fy).astype(int)
        tx, ty = fx - x0, fy - y0
        x0, y0 = x0 % S, y0 % S
        x1, y1 = (x0 + 1) % S, (y0 + 1) % S
        arriba = img[y0, x0] * (1 - tx) + img[y0, x1] * tx
        abajo = img[y1, x0] * (1 - tx) + img[y1, x1] * tx
        return arriba * (1 - ty) + abajo * ty

    def n_mezclar(self, p):
        a, b, modo, peso = self.valor(p, "a"), self.valor(p, "b"), p.get("modo", "mezcla"), self.valor(p, "peso", 1.0)
        if modo == "mezcla":
            t = self.valor(p, "t", 0.5)
            return a * (1 - t) + b * t
        hecho = {"suma": lambda: a + peso * b, "resta": lambda: a - peso * b, "producto": lambda: a * b,
                 "maximo": lambda: np.maximum(a, peso * b), "minimo": lambda: np.minimum(a, b)}
        if modo not in hecho:
            raise SystemExit(f"mezclar: no hay un modo '{modo}'")
        return np.clip(hecho[modo](), 0.0, 1.0)

    def n_niveles(self, p):
        lo, hi = p.get("de", [0.0, 1.0])
        x = np.clip((self.nodo(p["entrada"]) - lo) / max(hi - lo, 1e-6), 0.0, 1.0)
        return x ** float(p.get("gamma", 1.0))

    def n_umbral(self, p):
        c, s = float(p.get("corte", 0.5)), float(p.get("suave", 0.05))
        return _smooth(c - s, c + s, self.nodo(p["entrada"]))

    def n_invertir(self, p):
        return 1.0 - self.nodo(p["entrada"])

    def n_pliegue(self, p):  # las crestas: 1 - |2x - 1| (lo del medio queda arriba)
        return 1.0 - np.abs(2.0 * self.nodo(p["entrada"]) - 1.0)

    def n_franjas(self, p):  # capas horizontales: anchos (se reparten la celda), tonos, la junta oscura arriba de cada una
        anchos = np.asarray(p["anchos"], dtype=float)
        fin = np.cumsum(anchos / anchos.sum())
        i = np.clip(np.searchsorted(fin, V, side="right"), 0, len(anchos) - 1)
        desde = np.concatenate([[0.0], fin[:-1]])[i]
        tono = np.asarray(p["tonos"], dtype=float)[i]
        return np.where(V - desde < float(p.get("junta", 0.025)), tono * (1.0 - float(p.get("oscuro", 0.3))), tono)

    def n_relieve(self, p):
        h = self.nodo(p["entrada"]) * float(p.get("fuerza", 3.0)) * SUPER  # en px de la celda, por px de S
        gx = (np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)) / 2.0
        gy = (np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)) / 2.0
        lx, ly = p.get("luz", [-1.0, -1.0])
        el = math.radians(float(p.get("elevacion", 45.0)))
        ll = math.hypot(lx, ly) or 1.0
        L = (math.cos(el) * lx / ll, math.cos(el) * ly / ll, math.sin(el))
        nz = 1.0 / np.sqrt(gx * gx + gy * gy + 1.0)
        lam = np.clip((-gx * L[0] - gy * L[1] + L[2]) * nz, 0.0, 1.0)
        return np.clip(0.5 * lam / L[2], 0.0, 1.0)

    def n_cavidad(self, p):
        h, r = self.nodo(p["entrada"]), max(1, int(round(float(p.get("radio", 2)) * SUPER)))
        borr = h.copy()
        for eje in (0, 1):  # una caja de 2r+1, que da la vuelta
            acc = np.zeros_like(borr)
            for k in range(-r, r + 1):
                acc += np.roll(borr, k, axis=eje)
            borr = acc / (2 * r + 1)
        return np.clip(0.5 + float(p.get("fuerza", 2.0)) * (h - borr), 0.0, 1.0)


def pintar(tex):
    """Una textura del JSON: su celda de CELDA x CELDA, en RGB (uint8)."""
    v = Grafo(tex["nodos"]).nodo(tex["salida"])
    v = v.reshape(CELDA, SUPER, CELDA, SUPER).mean(axis=(1, 3))  # promediar SUPER x SUPER
    if tex.get("estirar", True):  # que use todo [bajo, alto] (del 2 % al 98 % de sus pixeles): se lee a 640x360
        lo, hi = np.percentile(v, [2.0, 98.0])
        if hi - lo > 1e-6:
            v = (v - lo) / (hi - lo)
    n = int(tex.get("niveles", 12))
    v = np.round(np.clip(v, 0.0, 1.0) * (n - 1)) / (n - 1)
    lo, hi = tex.get("gris", [100, 230])
    if "colores" in tex:
        ts = [c[0] for c in tex["colores"]]
        rgb = np.stack([np.interp(v, ts, [c[1][i] for c in tex["colores"]]) for i in range(3)], axis=-1)
    else:
        g = lo + (hi - lo) * v
        rgb = np.stack([g * k for k in tex.get("tinte", [1.0, 1.0, 1.0])], axis=-1)
    return np.clip(np.round(rgb), 0, 255).astype(np.uint8)


def leer():
    with open(GRAFOS, encoding="utf-8") as f:
        return json.load(f)["texturas"]


def atlas(texs):
    img = np.zeros((CELDA * COLS, CELDA * COLS, 3), dtype=np.uint8)
    vistas = set()
    for tex in texs:
        c = int(tex["celda"])
        if c in vistas or not 0 <= c < COLS * COLS:
            raise SystemExit(f"{tex['nombre']}: la celda {c} ya esta o no existe")
        vistas.add(c)
        y, x = (c // COLS) * CELDA, (c % COLS) * CELDA
        img[y:y + CELDA, x:x + CELDA] = pintar(tex)
    faltan = sorted(set(range(COLS * COLS)) - vistas)
    if faltan:
        raise SystemExit(f"faltan las celdas {faltan}")
    return Image.fromarray(img, "RGB")


def main():
    args = sys.argv[1:]
    if not args or args[0] not in ("terreno", "ver", "check"):
        print(__doc__)
        return 1
    texs = leer()
    if args[0] == "terreno":
        atlas(texs).save(ATLAS)
        print(f"Escrito {ATLAS}")
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import texturas_terreno  # la guia, con los nombres

        texturas_terreno.guia()
        return 0
    if args[0] == "ver":
        if len(args) < 3:
            print("uso: nodos.py ver <nombre> <png>")
            return 1
        tex = next((t for t in texs if t["nombre"] == args[1]), None)
        if tex is None:
            print(f"no hay una textura '{args[1]}' en {GRAFOS}")
            return 1
        img = Image.fromarray(np.tile(pintar(tex), (3, 3, 1)), "RGB")
        img.resize((img.width * 8, img.height * 8), Image.NEAREST).save(args[2])
        print(f"Escrito {args[2]}")
        return 0
    hecho = np.asarray(atlas(texs), dtype=int)
    actual = np.asarray(Image.open(ATLAS).convert("RGB"), dtype=int)
    dif = int(np.abs(hecho - actual).max()) if hecho.shape == actual.shape else 999
    print(f"atlas: {'al dia' if dif <= 2 else 'distinto de los grafos'} (diferencia maxima {dif})")
    return 0 if dif <= 2 else 1


if __name__ == "__main__":
    sys.exit(main())
