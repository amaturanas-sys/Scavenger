#!/usr/bin/env python3
"""Texturas del agua de ESTEPA (low-res, pixeles nitidos) y la guia del atlas del suelo.

Uso:
  python3 tools/assets/texturas_terreno.py generar [--forzar]   escribe assets/terrain/agua.png, hielo.png y espuma.png
                                                               (los que faltan: no pisa tus cambios sin --forzar)
  python3 tools/assets/texturas_terreno.py guia                 assets/terrain/texturas_guia.png (x4, con nombres)

El atlas del suelo (assets/terrain/texturas.png) ya no sale de aca: cada celda es un grafo de nodos en
arte/fuentes/texturas/terreno.json, y lo dibuja tools/assets/nodos.py (a la manera de Material Maker; v0.18.6).
Tiene celdas de 32x32 en 4 columnas (128x128). Cada celda es un detalle en tonos casi grises: el juego la multiplica
por el color del suelo (que cambia con la region y la estacion), asi que conviene pintar luces y sombras, no colores
fuertes. Una celda cubre 8 m de suelo. El orden de las celdas lo fija el juego (src/world/terrain.c, TerrainTex): no
lo cambies.
"""
import math
import os
import random
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "assets", "terrain", "texturas.png")
GUIDE = os.path.join(ROOT, "assets", "terrain", "texturas_guia.png")
WATER = os.path.join(ROOT, "assets", "terrain", "agua.png")
ICE = os.path.join(ROOT, "assets", "terrain", "hielo.png")
FOAM = os.path.join(ROOT, "assets", "terrain", "espuma.png")
CELL = 32
COLS = 4

NAMES = [
    "estepa_matas", "estepa_pasto_alto", "bosque_suelo", "altiplano_tundra",
    "costa_musgo", "desierto_arena", "estratos", "grava_trenzada",
    "nieve_glaciar", "roca", "barro_orilla", "muro_hielo",
    "arena_volcanica", "cantos_rodados", "hielo_seracs", "blanco",
]


def clamp(v):
    return max(0, min(255, int(v)))


def tile(fn, seed):
    rnd = random.Random(seed)
    img = Image.new("RGB", (CELL, CELL))
    px = img.load()
    for y in range(CELL):
        for x in range(CELL):
            r, g, b = fn(x, y, rnd)
            px[x, y] = (clamp(r), clamp(g), clamp(b))
    return img


def wrap_noise(seed, freq):
    """Ruido de valores que se repite en la celda (sin costuras al repetir)."""
    rnd = random.Random(seed)
    n = freq
    grid = [[rnd.random() for _ in range(n)] for _ in range(n)]

    def f(x, y):
        fx, fy = x / CELL * n, y / CELL * n
        x0, y0 = int(fx) % n, int(fy) % n
        x1, y1 = (x0 + 1) % n, (y0 + 1) % n
        tx, ty = fx - int(fx), fy - int(fy)
        tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
        a = grid[y0][x0] * (1 - tx) + grid[y0][x1] * tx
        b = grid[y1][x0] * (1 - tx) + grid[y1][x1] * tx
        return a * (1 - ty) + b * ty

    return f


def gray(v, tint=(1.0, 1.0, 1.0)):
    return v * tint[0], v * tint[1], v * tint[2]


def water_tile():
    """El agua: ondas claras sobre un fondo casi blanco (el juego la tiñe con el color de cada agua).
    32x32, potencia de 2: se repite sin costuras (OpenGL ES 2)."""
    n = wrap_noise(21, 4)
    n2 = wrap_noise(22, 8)

    def f(x, y, rnd):
        w = math.sin((y + 5.0 * n(x, y)) * 2 * math.pi / 8.0 + 2.0 * n2(x, y))
        v = 214 + 22 * w
        if w > 0.86:
            v = 255  # cresta que brilla
        return gray(v, (1.0, 1.0, 1.0))

    return tile(f, 300)


def ice_tile():
    """El hielo de lagos, rios y mar (docs/AGUA.md, fase 2): casi blanco, con nubes de burbujas y escarcha y
    grietas finas (el juego lo tiñe con el color de cada agua helada). 32x32: se repite sin costuras."""
    n = wrap_noise(23, 4)
    n2 = wrap_noise(24, 8)
    rnd = random.Random(25)
    pts = [(rnd.uniform(0, CELL), rnd.uniform(0, CELL)) for _ in range(6)]

    def f(x, y, r):
        v = 226 + 16 * (n(x, y) - 0.5) + 10 * (n2(x, y) - 0.5) + r.uniform(-4, 4)
        ds = sorted(min(math.hypot(x - px - ox, y - py - oy) for ox in (-CELL, 0, CELL) for oy in (-CELL, 0, CELL)) for px, py in pts)
        if ds[1] - ds[0] < 0.7:
            v = 196  # grieta
        elif ds[1] - ds[0] < 1.6:
            v += 12  # el borde claro de la grieta
        if r.random() < 0.012:
            v = 255  # escarcha que brilla
        return gray(v, (0.98, 1.0, 1.03))

    return tile(f, 301)


def foam_tile():
    """La espuma del agua (docs/AGUA.md, fase 4): una red de burbujas, clara en los bordes de las celdas y
    con manchas, en grises de todo el rango (el shader del agua la corta con umbrales para hacer jirones).
    32x32: se repite sin costuras."""
    n = wrap_noise(26, 4)
    rnd = random.Random(27)
    pts = [(rnd.uniform(0, CELL), rnd.uniform(0, CELL)) for _ in range(14)]

    def f(x, y, r):
        ds = sorted(min(math.hypot(x - px - ox, y - py - oy) for ox in (-CELL, 0, CELL) for oy in (-CELL, 0, CELL)) for px, py in pts)
        edge = max(0.0, 1.0 - (ds[1] - ds[0]) / 4.0)  # los bordes de las burbujas
        v = 255 * (0.55 * edge + 0.45 * n(x, y)) + r.uniform(-10, 10)
        return gray(v)

    return tile(f, 302)


def generar(force):
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    for path, make in ((WATER, water_tile), (ICE, ice_tile), (FOAM, foam_tile)):
        if os.path.exists(path) and not force:
            print(f"{path} ya existe (puede tener tus cambios): usa --forzar para rehacerlo.")
            continue
        make().save(path)
        print(f"Escrito {path}")


def guia():
    atlas = Image.open(OUT).convert("RGB")
    big = atlas.resize((atlas.width * 4, atlas.height * 4), Image.NEAREST)
    out = Image.new("RGB", (big.width, big.height + 12 * COLS), (20, 16, 12))
    out.paste(big, (0, 0))
    d = ImageDraw.Draw(out)
    for i, name in enumerate(NAMES):
        x, y = (i % COLS) * CELL * 4, (i // COLS) * CELL * 4
        d.rectangle((x, y, x + 110, y + 11), fill=(0, 0, 0))
        d.text((x + 2, y), f"{i} {name}", fill=(255, 230, 150))
    out.save(GUIDE)
    print(f"Escrito {GUIDE}")


def main():
    args = sys.argv[1:]
    if not args or args[0] not in ("generar", "guia"):
        print(__doc__)
        return 1
    if args[0] == "generar":
        generar("--forzar" in args)
    else:
        guia()
    return 0


if __name__ == "__main__":
    sys.exit(main())
