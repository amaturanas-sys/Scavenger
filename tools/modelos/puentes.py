#!/usr/bin/env python3
"""Los modulos de los puentes (estructura.puente.*) para los rios, los trenzados y el canal. Del puente completo del
usuario (arte/fuentes/puentes: su malla de Hunyuan3D, pintada desde su imagen con hunyuan_pintar.py --puentes) salen la
rampa de piedra y el arco de madera, cortados donde cambia el ancho: las rampas, con sus muretes, son mas anchas que el
arco. Con la pila y el tramo recto (sus propias mallas) son los cinco modulos con los que el juego arma un puente de
cualquier largo (src/sim/decor.c).

  python3 tools/modelos/puentes.py cortar       # los cinco, listos para traer: arte/modelos/fuentes/puentes/*.glb
  python3 tools/modelos/puentes.py medidas      # las medidas de cada modulo en el juego (assets/inventario.tsv)
  python3 tools/modelos/puentes.py              # mide los modulos importados y escribe src/sim/puentes.inc
  python3 tools/modelos/puentes.py --verificar  # falla si src/sim/puentes.inc no es el que sale de los GLB

cortar tambien iguala el color: Hunyuan pinto las mallas mas oscuras que las imagenes del usuario (y lo que no veia,
en manchas color oliva), asi que la textura de cada modulo se lleva, en Lab, a la media y el desvio de su referencia
(Reinhard): la piedra de la rampa, a la de la pila; la madera del arco, a la del tramo; el completo, cada parte a la suya.
Se mide solo lo que usa la malla (los texeles bajo sus triangulos en la UV) y, de la imagen, lo que no es su fondo.

Las escalas (m por unidad de cada malla): el completo y sus cortes, ESCALA_COMPLETO, con la baranda del arco a unos 0,9 m
de su tablero; el tramo y la pila, el ancho de la rampa (la pila, de costado: su largo cruza el puente). Despues de
cortar, cada modulo entra con modelos.py traer (el frente a +X: de una orilla a la otra), y este script mide de los GLB
del juego el tablero de cada uno (lo que se camina: el alto sobre su base a lo largo y su medio ancho) y el tope de la
pila, para src/sim/puentes.inc (generado: no se edita a mano).
Necesita numpy, pillow y trimesh (tools/modelos/requirements.txt).
"""
import argparse
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
FUENTE = os.path.join(ROOT, "arte", "fuentes", "puentes")
PINTADAS = os.path.join(FUENTE, "pintadas")
IMAGENES = os.path.join(FUENTE, "imagenes")
LISTOS = os.path.join(ROOT, "arte", "modelos", "fuentes", "puentes")  # fuera de git, como las fuentes de traer
SALIDA = os.path.join(ROOT, "src", "sim", "puentes.inc")

ESCALA_COMPLETO = 5.7  # m por unidad del completo: la baranda del arco, a 0,9 m de su tablero
ANGOSTO = 0.9          # el arco: donde el ancho baja de esta parte del de las rampas
PASO = 0.01            # unidades entre las muestras del ancho, a lo largo
VENTANA = 0.05         # unidades de cada muestra del ancho
# En el orden de PuenteModulo (src/sim/decor.h): crece al final.
MODULOS = ("estructura.puente.completo", "estructura.puente.rampa", "estructura.puente.arco", "estructura.puente.tramo",
           "estructura.puente.pila")
MUESTRAS = 17          # el alto del tablero, en tantos puntos a lo largo de cada modulo (PUENTE_MUESTRAS, decor.h)
FRANJA = 0.2           # el tablero: lo mas alto en la franja del medio, de esta parte del ancho
BARANDA = 0.3          # m sobre el tablero: desde ahi, la baranda o el murete (el borde de lo que se camina)
FONDO = 235            # de la imagen de referencia, el fondo: lo que tiene sus tres canales sobre esto
# El color de cada material: la imagen de referencia que lo muestra entero.
COLOR = {"piedra": "pila.jpg", "madera": "tramo.jpg"}


def cargar(ruta):
    import trimesh
    return trimesh.load(ruta, force="mesh", process=False)


def cortes(v):
    """Donde termina la rampa de -X y donde empieza la de +X, en unidades de la malla: el arco es lo de en medio, mas
    angosto que las rampas (sin sus muretes de piedra): el tramo seguido mas largo donde el ancho (en ventanas de VENTANA,
    cada PASO) baja de ANGOSTO del de las rampas."""
    lo, hi = v[:, 0].min(), v[:, 0].max()
    xs = np.arange(lo, hi - VENTANA, PASO)
    anchos = []
    for a in xs:
        sel = (v[:, 0] >= a) & (v[:, 0] < a + VENTANA)
        anchos.append(np.ptp(v[sel, 2]) if sel.sum() > 2 else 0.0)
    anchos = np.array(anchos)
    angosto = (anchos > 0) & (anchos < ANGOSTO * np.percentile(anchos[anchos > 0], 90))
    mejor, inicio = (0, 0), None
    for k, a in enumerate(list(angosto) + [False]):
        if a and inicio is None:
            inicio = k
        elif not a and inicio is not None:
            if k - inicio > mejor[1] - mejor[0]:
                mejor = (inicio, k)
            inicio = None
    if mejor[1] == mejor[0]:
        raise SystemExit("completo: no se ve el arco (lo mas angosto del medio)")
    return float(xs[mejor[0]] + VENTANA / 2), float(xs[mejor[1] - 1] + VENTANA / 2)


def recortar(v, uv, caras, x0, x1):
    """Lo de la malla entre los planos x = x0 y x = x1: cada triangulo, recortado contra los dos (Sutherland-Hodgman),
    con la posicion y la UV interpoladas en los bordes; lo que queda de cada uno, en abanico. Devuelve (v, uv, caras)."""
    out_v, out_uv, out_f = [], [], []
    for tri in caras:
        poli = [(v[i], uv[i]) for i in tri]
        for plano, signo in ((x0, 1.0), (x1, -1.0)):  # adentro: signo * (x - plano) >= 0
            nuevo = []
            for k in range(len(poli)):
                (pa, ua), (pb, ub) = poli[k], poli[(k + 1) % len(poli)]
                da, db = signo * (pa[0] - plano), signo * (pb[0] - plano)
                if da >= 0:
                    nuevo.append((pa, ua))
                if (da >= 0) != (db >= 0):
                    t = da / (da - db)
                    nuevo.append((pa + t * (pb - pa), ua + t * (ub - ua)))
            poli = nuevo
            if len(poli) < 3:
                break
        if len(poli) < 3:
            continue
        base = len(out_v)
        for p, u in poli:
            out_v.append(p)
            out_uv.append(u)
        out_f += [(base, base + k, base + k + 1) for k in range(1, len(poli) - 1)]
    return np.array(out_v), np.array(out_uv), np.array(out_f, dtype=np.int64)


def lab(rgb):
    """sRGB (0 a 255, n x 3) a CIE Lab (D65)."""
    c = np.asarray(rgb, float) / 255.0
    c = np.where(c > 0.04045, ((c + 0.055) / 1.055) ** 2.4, c / 12.92)
    xyz = c @ np.array([[0.4124, 0.3576, 0.1805], [0.2126, 0.7152, 0.0722], [0.0193, 0.1192, 0.9505]]).T
    xyz /= np.array([0.95047, 1.0, 1.08883])
    f = np.where(xyz > 0.008856, np.cbrt(xyz), 7.787 * xyz + 16.0 / 116.0)
    return np.stack([116.0 * f[:, 1] - 16.0, 500.0 * (f[:, 0] - f[:, 1]), 200.0 * (f[:, 1] - f[:, 2])], 1)


def rgb(lab_):
    """CIE Lab a sRGB (0 a 255)."""
    fy = (lab_[:, 0] + 16.0) / 116.0
    f = np.stack([fy + lab_[:, 1] / 500.0, fy, fy - lab_[:, 2] / 200.0], 1)
    xyz = np.where(f > 0.206897, f ** 3, (f - 16.0 / 116.0) / 7.787) * np.array([0.95047, 1.0, 1.08883])
    c = xyz @ np.array([[3.2406, -1.5372, -0.4986], [-0.9689, 1.8758, 0.0415], [0.0557, -0.2040, 1.0570]]).T
    c = np.where(c > 0.0031308, 1.055 * np.clip(c, 0.0, None) ** (1.0 / 2.4) - 0.055, 12.92 * c)
    return np.clip(c * 255.0, 0.0, 255.0)


def usados(tam, uv, caras):
    """Los texeles de una textura de tam (ancho, alto) bajo los triangulos de caras en la UV."""
    from PIL import Image, ImageDraw
    w, h = tam
    m = Image.new("L", tam, 0)
    d = ImageDraw.Draw(m)
    for t in caras:
        d.polygon([(uv[i, 0] * (w - 1), (1.0 - uv[i, 1]) * (h - 1)) for i in t], fill=255)
    return np.asarray(m) > 0


def referencia(material):
    """La media y el desvio en Lab de lo que no es fondo en la imagen de referencia de un material."""
    from PIL import Image
    a = np.asarray(Image.open(os.path.join(IMAGENES, COLOR[material])).convert("RGB"), float).reshape(-1, 3)
    c = lab(a[a.min(1) < FONDO])
    return c.mean(0), c.std(0)


def igualar(me, partes):
    """La textura de me con cada parte llevada al color de su material: partes, [(material, caras)]. Devuelve la imagen."""
    from PIL import Image
    img = me.visual.material.baseColorTexture.convert("RGB")
    a = np.asarray(img, float).copy()
    uv = np.asarray(me.visual.uv, float)
    for material, caras in partes:
        m = usados(img.size, uv, caras)
        c = lab(a[m])
        mu, sd = c.mean(0), c.std(0)
        mu_t, sd_t = referencia(material)
        a[m] = rgb((c - mu) / np.maximum(sd, 1e-3) * sd_t + mu_t)
        print(f"  {material}: L {mu[0]:.1f} +- {sd[0]:.1f} -> {mu_t[0]:.1f} +- {sd_t[0]:.1f} ({m.sum()} texeles)")
    return Image.fromarray(a.round().astype(np.uint8))


def guardar(nombre, v, f, uv, img):
    import trimesh
    mat = trimesh.visual.material.PBRMaterial(baseColorTexture=img, metallicFactor=0.0, roughnessFactor=1.0)
    trimesh.Trimesh(v, f, process=False, visual=trimesh.visual.TextureVisuals(uv=uv, material=mat)).export(
        os.path.join(LISTOS, nombre + ".glb"))


def cortar():
    """Los cinco modulos, listos para traer, a LISTOS: la rampa (la de -X: sube hacia +X) y el arco, lo de la malla del
    completo antes del primer corte y entre los dos (cortes), con los triangulos recortados en los planos; el completo, el
    tramo y la pila enteros. Cada uno, con el color de su material (igualar)."""
    import trimesh
    me = cargar(os.path.join(PINTADAS, "completo.glb"))
    v, uv, f = np.asarray(me.vertices, float), np.asarray(me.visual.uv, float), np.asarray(me.faces)
    x1, x2 = cortes(v)
    os.makedirs(LISTOS, exist_ok=True)
    cx = v[f].mean(1)[:, 0]
    arco = (cx >= x1) & (cx <= x2)
    print("completo:")
    img = igualar(me, [("piedra", f[~arco]), ("madera", f[arco])])
    guardar("completo", v, f, uv, img)
    for nombre, (a, b) in (("rampa", (v[:, 0].min() - 1.0, x1)), ("arco", (x1, x2))):
        pv, puv, pf = recortar(v, uv, f, a, b)
        guardar(nombre, pv, pf, puv, img)
        caja = np.ptp(pv, axis=0)
        print(f"{nombre}: {len(pf)} triangulos, x de {pv[:, 0].min():+.3f} a {pv[:, 0].max():+.3f}, "
              f"caja {caja[0]:.3f} x {caja[1]:.3f} x {caja[2]:.3f} (unidades)")
    print(f"cortes en x {x1:+.3f} y {x2:+.3f} (de {v[:, 0].min():+.3f} a {v[:, 0].max():+.3f})")
    for nombre, material in (("tramo", "madera"), ("pila", "piedra")):
        me = cargar(os.path.join(PINTADAS, nombre + ".glb"))
        print(f"{nombre}:")
        guardar(nombre, np.asarray(me.vertices, float), np.asarray(me.faces), np.asarray(me.visual.uv, float),
                igualar(me, [(material, np.asarray(me.faces))]))
    return 0


def medidas():
    """Las medidas de cada modulo en el juego (ancho x alto x largo, como assets/inventario.tsv), de sus fuentes."""
    caja = {}
    for nombre in ("completo", "rampa", "arco", "tramo", "pila"):
        caja[nombre] = np.ptp(np.asarray(cargar(os.path.join(LISTOS, nombre + ".glb")).vertices), axis=0)  # x, y, z
    ancho = caja["rampa"][2] * ESCALA_COMPLETO
    escala = {"completo": ESCALA_COMPLETO, "rampa": ESCALA_COMPLETO, "arco": ESCALA_COMPLETO,
              "tramo": ancho / caja["tramo"][2], "pila": ancho / caja["pila"][0]}
    for nombre, c in caja.items():
        x, y, z = c * escala[nombre]
        if nombre == "pila":  # entra de costado (--girar 90): su largo cruza el puente
            x, z = z, x
        print(f"{nombre}: {z:.2f}x{y:.2f}x{x:.2f} (ancho x alto x largo, m; {escala[nombre]:.3f} m por unidad)")
    return 0


def perfil(ruta):
    """De un modulo del juego (en m, el largo en X y el origen en el centro de su base): el largo, el alto del tablero
    sobre la base en MUESTRAS puntos a lo largo (lo mas alto de la franja del medio) y su medio ancho caminable (hasta
    la baranda o el murete), en el medio del largo."""
    import naves  # el mapa de alturas visto desde arriba
    me = cargar(ruta)
    v, f = np.asarray(me.vertices, float), np.asarray(me.faces)
    m = naves.Mapa(v, f)
    lo, hi = v.min(0), v.max(0)
    largo, ancho = hi[0] - lo[0], hi[2] - lo[2]
    xs = np.linspace(lo[0] + 0.02 * largo, hi[0] - 0.02 * largo, MUESTRAS)
    alto = [m.alto(x - 0.04, x + 0.04, -FRANJA * ancho / 2, FRANJA * ancho / 2) for x in xs]
    medio = alto[MUESTRAS // 2]
    borde = 0.0
    for k in range(1, m.H):
        z = k * naves.RES
        if z > ancho / 2 or max(m.alto(-0.1, 0.1, z, z), m.alto(-0.1, 0.1, -z, -z)) > medio + BARANDA:
            break
        borde = z
    return largo, [float(a) for a in alto], borde, hi[1] - lo[1]


def texto(datos):
    def num(x):
        return f"{x:.2f}f"
    out = ["// Generado por tools/modelos/puentes.py: no editar a mano. Los modulos de los puentes (estructura.puente.*),",
           "// medidos de su GLB: el largo, el alto, el medio ancho de lo que se camina y, en PUENTE_MUESTRAS puntos de una",
           "// punta a la otra de su X, el alto del tablero sobre su base (la pila: su tope, donde apoya el tramo).",
           "static const PuenteForma PUENTE_FORMAS[PUENTE_MODULOS] = {"]
    for mid, (largo, alto, borde, tope) in zip(MODULOS, datos):
        out.append(f'    {{ "{mid}", {num(largo)}, {num(tope)}, {num(borde)},')
        out.append("      { " + ", ".join(num(a) for a in alto) + " } },")
    out.append("};")
    return "\n".join(out) + "\n"


def medir(decir=False):
    """De cada modulo importado (en el orden de MODULOS), lo de perfil; la pila, con su tope en vez del tablero."""
    sys.path.insert(0, os.path.join(HERE, "..", "assets"))
    import inventario
    items, errores = inventario.load()
    if errores:
        raise SystemExit("\n".join(errores))
    por_id = {it["id"]: it for it in items}
    datos = []
    for mid in MODULOS:
        largo, alto, borde, tope = perfil(os.path.join(ROOT, inventario.path_of(por_id[mid])))
        if mid.endswith(".pila"):  # lo que se camina no es la pila: su tope, donde apoya el tramo
            alto, borde = [tope] * MUESTRAS, 0.0
        if decir:
            print(f"{mid}: {largo:.2f} m de largo, {tope:.2f} de alto, el tablero de {alto[0]:.2f} a {max(alto):.2f} m "
                  f"({alto[MUESTRAS // 2]:.2f} en el medio), {2 * borde:.2f} m de ancho caminable")
        datos.append((largo, alto, borde, tope))
    return datos


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("que", nargs="?", choices=("cortar", "medidas"))
    ap.add_argument("--verificar", action="store_true", help="falla si src/sim/puentes.inc no es el que sale de los GLB")
    a = ap.parse_args()
    if a.que == "cortar":
        return cortar()
    if a.que == "medidas":
        return medidas()
    nuevo = texto(medir(decir=True))
    if a.verificar:
        viejo = open(SALIDA, encoding="utf-8").read() if os.path.exists(SALIDA) else ""
        if viejo != nuevo:
            raise SystemExit(f"{os.path.relpath(SALIDA, ROOT)} no es el que sale de los GLB: python3 tools/modelos/puentes.py")
        print("puentes.inc al dia")
        return 0
    open(SALIDA, "w", encoding="utf-8").write(nuevo)
    print(f"escrito {os.path.relpath(SALIDA, ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
