#!/usr/bin/env python3
"""Las ruinas, los campos y los arboles muertos de las tierras quemadas (estructura.quemada.*, mapa.quemada.*): las
mallas del usuario (arte/fuentes/quemadas/modelos: Hunyuan3D, sin color), pintadas desde sus imagenes con
hunyuan_pintar.py --quemadas (arte/fuentes/quemadas/pintadas). El juego las pone en cada mancha (src/sim/quemadas.h):

  python3 tools/modelos/quemadas.py medidas      # las medidas de cada una en el juego (assets/inventario.tsv), de su alto
  python3 tools/modelos/quemadas.py traer        # las trae al juego desde su pintada (modelos.py traer)
  python3 tools/modelos/quemadas.py              # mide lo que choca de cada una y escribe src/sim/quemadas.inc
  python3 tools/modelos/quemadas.py --verificar  # falla si src/sim/quemadas.inc no es el que sale de las mallas

Las medidas salen de su alto (ALTO, en m: el del torreon, el de una torre, el de un arbol) y de las proporciones de su
malla, sin girarla: el lado mas largo manda, como en modelos.py traer (lowres._a_medidas), asi que no se deforma.

Lo que choca se mide del modelo del juego (assets/models/..., o, si todavia no esta, de la malla de la fuente con lo
mismo que le hace traer: sin las migajas, con el origen en el medio de su base y a sus medidas). Se muestrea su
superficie y se toma lo que esta a la altura del cuerpo (de CUERPO[0] a CUERPO[1] m: lo de mas abajo, los escombros,
se pasa por encima o se rodea a ojo):
- las ruinas, una caja (lo que esta de pie, sin las puntas sueltas: de RECORTE a 1 - RECORTE de lo que hay); la puerta,
  dos (sus torres: el paso del medio, el hueco mas ancho de lo que esta a la altura del cuerpo, queda libre);
- los arboles, su tronco (una caja cuadrada del ancho de lo que hay a esa altura, alrededor de su medio);
- los campos, nada: se pisan. De ellos se mide el alto de su suelo sobre su base (el de la mayoria de su superficie de
  arriba), que el juego hunde para que su suelo quede al ras del de la mancha.
radio: hasta donde llega cada una desde su origen (en la planta): el juego las separa con el.

Necesita numpy y trimesh (tools/modelos/requirements.txt).
"""
import argparse
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
FUENTE = os.path.join(ROOT, "arte", "fuentes", "quemadas")
MODELOS = os.path.join(FUENTE, "modelos")
PINTADAS = os.path.join(FUENTE, "pintadas")
INVENTARIO = os.path.join(ROOT, "assets", "inventario.tsv")
SALIDA = os.path.join(ROOT, "src", "sim", "quemadas.inc")

CUERPO = (0.9, 1.8)  # m: la altura del cuerpo (lo que choca)
CELDA = 0.5          # m: la cuadricula de la planta
RECORTE = 0.02       # lo que se deja afuera de cada punta (las astillas y las vigas sueltas)
MUESTRAS = 120000    # puntos de la superficie
PASO_MIN = 1.2       # m: el paso de la puerta, al menos

# Las ruinas, en el orden de QuemadaRuinaKind (src/sim/quemadas.h): (nombre, id, alto en m, como se trae).
RUINAS = [
    ("torreon", "estructura.quemada.torreon", 12.0, "ruina"),
    ("cuartel", "estructura.quemada.cuartel", None, "ruina"),  # su alto sale de su largo: 17,5 m
    ("casa_ruina", "estructura.quemada.casa_ruina", 5.0, "ruina"),
    ("casa_ruina_2", "estructura.quemada.casa_ruina_2", 5.5, "ruina"),
    ("torre_alta", "estructura.quemada.torre_alta", 16.0, "ruina"),
    ("torre_vigia", "estructura.quemada.torre_vigia", 12.0, "ruina"),
    ("torre_redonda", "estructura.quemada.torre_redonda", 12.0, "ruina"),
    ("portal", "estructura.quemada.portal", 10.0, "puerta"),
    ("muro_brecha", "estructura.quemada.muro_brecha", 6.0, "ruina"),
    ("muro_adarve", "estructura.quemada.muro_adarve", 7.0, "ruina"),
    ("muro_escalera", "estructura.quemada.muro_escalera", 7.0, "ruina"),
    ("campo_lanzas", "mapa.quemada.campo_lanzas", None, "campo"),
    ("campo_estandarte", "mapa.quemada.campo_estandarte", None, "campo"),
    ("campo_caidos", "mapa.quemada.campo_caidos", None, "campo"),
    ("campo_huesos", "mapa.quemada.campo_huesos", None, "campo"),
]
# Los arboles muertos, en el orden de su variante (QUEMADA_ARBOLES).
ARBOLES = [
    ("arbol_muerto", "mapa.quemada.arbol_muerto", 9.0, "arbol"),
    ("arbol_hueco", "mapa.quemada.arbol_hueco", 8.0, "arbol"),
    ("arbol_retorcido", "mapa.quemada.arbol_retorcido", 9.0, "arbol"),
    ("arbol_curvo", "mapa.quemada.arbol_curvo", 8.0, "arbol"),
    ("tronco_roto", "mapa.quemada.tronco_roto", 6.0, "arbol"),
]
LARGO = {"cuartel": 17.55}  # los que se miden por su largo (X), no por su alto
DIAMETRO_CAMPO = 10.0       # m: los campos, por su ancho
# Como se traen (modelos.py traer): la textura horneada y el alisado de la arquitectura, como las murallas.
TRAER = {
    "ruina": ["--textura", "256", "--alisar", "0.25"],
    "puerta": ["--textura", "256", "--alisar", "0.25"],
    "campo": ["--textura", "256"],
    "arbol": ["--textura", "128"],
}


def todas():
    return RUINAS + ARBOLES


def inventario():
    """id -> (ancho Z, alto Y, largo X) en m, de assets/inventario.tsv."""
    out = {}
    with open(INVENTARIO, encoding="utf-8") as fh:
        for line in fh:
            if line.startswith("#") or not line.strip():
                continue
            cols = line.rstrip("\n").split("\t")
            if len(cols) > 3 and "x" in cols[3]:
                try:
                    out[cols[0]] = tuple(float(x) for x in cols[3].split("x"))
                except ValueError:
                    pass
    return out


def cargar(ruta):
    import trimesh
    m = trimesh.load(ruta, force="mesh", process=False)
    return np.asarray(m.vertices, dtype=np.float64), np.asarray(m.faces, dtype=np.int64)


def medidas_de(nombre, alto):
    """Las medidas (ancho Z, alto Y, largo X) de la malla de la fuente con su alto (o su largo, o su diametro)."""
    v, f = cargar(os.path.join(MODELOS, nombre + ".glb"))
    v, f = sin_migajas(v, f)
    e = v.max(axis=0) - v.min(axis=0)
    if nombre in LARGO:
        s = LARGO[nombre] / e[0]
    elif alto is None:  # un campo: por su ancho
        s = DIAMETRO_CAMPO / max(e[0], e[2])
    else:
        s = alto / e[1]
    return e[2] * s, e[1] * s, e[0] * s


def sin_migajas(v, f):
    """Lo mismo que le saca traer (lowres._drop_crumbs, con su limpiar de siempre)."""
    sys.path.insert(0, HERE)
    import trimesh
    from lowres import _drop_crumbs
    m = _drop_crumbs(trimesh.Trimesh(v, f, process=False), 0.01)
    return np.asarray(m.vertices, dtype=np.float64), np.asarray(m.faces, dtype=np.int64)


def del_juego(nombre, ident, med):
    """La malla como esta en el juego: la importada, o la de la fuente con lo que le hace traer."""
    cat, sub, nom = ident.split(".")
    ruta = os.path.join(ROOT, "assets", "models", cat, sub, nom + ".glb")
    if os.path.exists(ruta):
        return cargar(ruta)
    v, f = sin_migajas(*cargar(os.path.join(MODELOS, nombre + ".glb")))
    lo, hi = v.min(axis=0), v.max(axis=0)
    ancho, alto, largo = med
    target = np.array([largo, alto, ancho])
    eje = int(np.argmax(target))
    s = target[eje] / (hi[eje] - lo[eje])
    base = np.array([(lo[0] + hi[0]) * 0.5, lo[1], (lo[2] + hi[2]) * 0.5])
    return (v - base) * s, f


def muestrear(v, f, n=MUESTRAS):
    """n puntos de la superficie, parejos por su area (con una semilla fija: siempre los mismos)."""
    tri = v[f]
    area = 0.5 * np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
    rng = np.random.default_rng(1206)
    k = rng.choice(len(f), size=n, p=area / area.sum())
    a, b = rng.random(n), rng.random(n)
    sw = a + b > 1.0
    a[sw], b[sw] = 1.0 - a[sw], 1.0 - b[sw]
    t = tri[k]
    return t[:, 0] + (t[:, 1] - t[:, 0]) * a[:, None] + (t[:, 2] - t[:, 0]) * b[:, None]


def caja(p):
    """La caja (medio X, medio Z, medio lado X, medio lado Z) de los puntos p (x, z), sin sus puntas."""
    x0, x1 = np.quantile(p[:, 0], [RECORTE, 1.0 - RECORTE])
    z0, z1 = np.quantile(p[:, 1], [RECORTE, 1.0 - RECORTE])
    return (0.5 * (x0 + x1), 0.5 * (z0 + z1), 0.5 * (x1 - x0), 0.5 * (z1 - z0))


def poblados(p, celda=CELDA, minimo=3):
    """Los puntos de p (x, z) en las celdas con al menos minimo puntos y alguna vecina poblada (sin los sueltos)."""
    c = np.floor(p / celda).astype(np.int64)
    keys, inv, cnt = np.unique(c, axis=0, return_inverse=True, return_counts=True)
    inv = inv.reshape(-1)
    llenas = {tuple(k) for k, n in zip(keys, cnt) if n >= minimo}
    vale = np.array([n >= minimo and any((k[0] + dx, k[1] + dz) in llenas for dx in (-1, 0, 1) for dz in (-1, 0, 1)
                                         if dx or dz) for k, n in zip(keys, cnt)])
    return p[vale[inv]]


def medir(nombre, ident, clase, med):
    v, f = del_juego(nombre, ident, med)
    pts = muestrear(v, f)
    planta = pts[:, [0, 2]]
    radio = float(np.max(np.linalg.norm(planta, axis=1)))
    if clase == "campo":
        # El suelo: en cada celda de lo de adentro (hasta 0,8 de su radio), lo mas alto; el de la mayoria (lo que
        # asoma, las lanzas y los muertos, va arriba de eso).
        dentro = np.linalg.norm(planta, axis=1) < 0.8 * radio
        c = np.floor(planta[dentro] / CELDA).astype(np.int64)
        keys, inv = np.unique(c, axis=0, return_inverse=True)
        top = np.full(len(keys), -1e9)
        np.maximum.at(top, inv.reshape(-1), pts[dentro, 1])
        return [], float(np.quantile(top, 0.3)), radio
    banda = (pts[:, 1] > CUERPO[0]) & (pts[:, 1] < CUERPO[1])
    p = poblados(planta[banda])
    if len(p) < 20:
        raise SystemExit(f"{ident}: casi nada a la altura del cuerpo ({len(p)} puntos)")
    if clase == "arbol":  # su tronco
        cx, cz = np.median(p[:, 0]), np.median(p[:, 1])
        r = float(np.quantile(np.linalg.norm(p - [cx, cz], axis=1), 0.8))
        return [(float(cx), float(cz), r, r)], 0.0, radio
    if clase == "puerta":  # sus torres, a los costados del paso (el hueco mas ancho cerca del medio, en su X)
        xs = np.sort(p[:, 0])
        huecos = np.diff(xs)
        medio = np.abs(0.5 * (xs[1:] + xs[:-1])) < 0.3 * (xs[-1] - xs[0])
        huecos[~medio] = 0.0
        k = int(np.argmax(huecos))
        if huecos[k] < PASO_MIN:
            raise SystemExit(f"{ident}: no se encuentra el paso de la puerta (el hueco mas ancho: {huecos[k]:.2f} m)")
        a, b = xs[k], xs[k + 1]
        return [caja(p[p[:, 0] <= a]), caja(p[p[:, 0] >= b])], 0.0, radio
    return [caja(p)], 0.0, radio


def tabla(nombre_c, filas):
    out = [f"static const QuemadaForma {nombre_c}[] = {{"]
    for ident, cajas, hundir, radio in filas:
        cs = [f"{{ {c[0]:.2f}f, {c[1]:.2f}f, {c[2]:.2f}f, {c[3]:.2f}f }}" for c in cajas] or ["{ 0.0f, 0.0f, 0.0f, 0.0f }"]
        while len(cs) < 2:
            cs.append("{ 0.0f, 0.0f, 0.0f, 0.0f }")
        out.append(f'    {{ "{ident}", {len(cajas)}, {{ {cs[0]}, {cs[1]} }}, {hundir:.2f}f, {radio:.2f}f }},')
    out.append("};")
    return out


def generar():
    inv = inventario()
    lineas = [
        "// Generado por tools/modelos/quemadas.py: no editar a mano. Lo que choca de las ruinas de las tierras quemadas",
        "// (estructura.quemada.* y los campos, mapa.quemada.campo_*) y de sus arboles muertos (mapa.quemada.*), medido de su",
        "// modelo: hasta dos cajas en su marco (su medio y su medio lado en X y en Z) de lo que esta a la altura del cuerpo",
        "// (los arboles, su tronco; los campos, nada); de los campos, el alto de su suelo sobre su base (se hunden eso); y",
        "// hasta donde llega cada una desde su origen, en la planta.",
    ]
    for nombre_c, lista in (("QUEMADA_RUINA_FORMAS", RUINAS), ("QUEMADA_ARBOL_FORMAS", ARBOLES)):
        filas = []
        for nombre, ident, _alto, clase in lista:
            if ident not in inv:
                raise SystemExit(f"{ident}: no esta en assets/inventario.tsv")
            cajas, hundir, radio = medir(nombre, ident, clase, inv[ident])
            filas.append((ident, cajas, hundir, radio))
        lineas += tabla(nombre_c, filas)
    return "\n".join(lineas) + "\n"


def cmd_medidas():
    inv = inventario()
    malas = 0
    for nombre, ident, alto, _clase in todas():
        z, y, x = medidas_de(nombre, alto)
        tiene = inv.get(ident)
        ok = tiene is not None and all(abs(a - b) < 0.02 for a, b in zip(tiene, (z, y, x)))
        malas += not ok
        print(f"{ident:36s} {z:.2f}x{y:.2f}x{x:.2f}  {'' if ok else '(el inventario: %s)' % ('x'.join('%.2f' % t for t in tiene) if tiene else 'no esta')}")
    return 1 if malas else 0


def cmd_traer(reemplazar):
    for nombre, ident, _alto, clase in todas():
        pintada = os.path.join(PINTADAS, nombre + ".glb")
        if not os.path.exists(pintada):
            print(f"{ident}: sin pintar todavia ({os.path.relpath(pintada, ROOT)})")
            continue
        cat, sub, nom = ident.split(".")
        if os.path.exists(os.path.join(ROOT, "assets", "models", cat, sub, nom + ".glb")) and not reemplazar:
            print(f"{ident}: ya esta en el juego (--reemplazar lo trae otra vez)")
            continue
        cmd = [sys.executable, os.path.join(HERE, "modelos.py"), "traer", ident, "--archivo", pintada, "--fuente", "otro"] + TRAER[clase]
        if reemplazar:
            cmd.append("--reemplazar")
        print(" ".join(os.path.relpath(c, ROOT) if os.path.isabs(c) else c for c in cmd[1:]), flush=True)
        r = subprocess.run(cmd)
        if r.returncode:
            return r.returncode
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("cmd", nargs="?", choices=("medidas", "traer"))
    ap.add_argument("--verificar", action="store_true")
    ap.add_argument("--reemplazar", action="store_true", help="traer: pisa los que ya estan")
    a = ap.parse_args()
    if a.cmd == "medidas":
        return cmd_medidas()
    if a.cmd == "traer":
        return cmd_traer(a.reemplazar)
    texto = generar()
    if a.verificar:
        with open(SALIDA, encoding="utf-8") as fh:
            if fh.read() != texto:
                print("src/sim/quemadas.inc no es el que sale de las mallas: correr python3 tools/modelos/quemadas.py")
                return 1
        print("src/sim/quemadas.inc al dia")
        return 0
    with open(SALIDA, "w", encoding="utf-8") as fh:
        fh.write(texto)
    print(f"escrito {os.path.relpath(SALIDA, ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
