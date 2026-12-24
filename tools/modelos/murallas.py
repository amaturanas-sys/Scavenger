#!/usr/bin/env python3
"""Los modulos de las murallas (estructura.muralla.*) para las capitales, los fuertes y las fortalezas derruidas. De
las mallas del usuario (arte/fuentes/murallas: Hunyuan3D, pintadas desde sus imagenes con hunyuan_pintar.py
--murallas) salen los muros, los portones con su hueco y sus hojas, las torres y la escalera que sube al adarve:

  python3 tools/modelos/murallas.py cortar       # los modulos, listos para traer: arte/modelos/fuentes/murallas/*.glb
  python3 tools/modelos/murallas.py medidas      # las medidas de cada modulo en el juego (assets/inventario.tsv)
  python3 tools/modelos/murallas.py              # mide los modulos importados y escribe src/sim/murallas.inc
  python3 tools/modelos/murallas.py --verificar  # falla si src/sim/murallas.inc no es el que sale de los GLB

Cada modulo sale en m y en el marco del juego: X hacia afuera de la muralla, Z a lo largo de ella, +Y arriba y el
origen en el centro de su base; entra con modelos.py traer --escala 1 --textura 256 --alisar 0.25 (las hojas,
--textura 128): su textura horneada, baja pero con lo que se ve de la piedra, el adobe y la madera, y lo rugoso aplanado
conservando las aristas (con el relieve en la textura: lowres.alisar_aristas). Sin alisar van las hojas, que son tablas
finas, y la escalera de madera y la terraza: sus escalones son lo que se camina (su perfil), y el alisado los corre.
Las escalas salen del adarve: el de los muros de piedra y de adobe y el de los portones, a ADARVE (CITY_WALL_HEIGHT,
src/sim/army.h); en la empalizada, ADARVE es el tope de las estacas (lo que se trepa) y el tablero queda mas abajo.

- El muro de piedra (hy3d-model_5) tiene un parapeto a cada lado del adarve: el de adentro se aplasta hasta el adarve
  para que se suba desde la escalera y se vea a los guardias desde la ciudad.
- La empalizada (hy3d-model_4): el talud de piedra afuera y el tablero sobre caballetes adentro. El talud se angosta
  (TALUD) para que entre el antemuro; la baranda del tablero se aplasta, como el parapeto de adentro del muro.
- Los portones (hy3d-model_9, de adobe; hy3d-model_10, de madera y piedra): las dos hojas de la puerta se sacan (lo
  que mira de frente en el hueco) y quedan como modulos aparte (hoja_*_izq y hoja_*_der, vistas desde afuera), que el
  juego abre y cierra; la columna de la puerta se ensancha hasta PUERTA (el hueco de las puertas de la ciudad).
- El muro de adobe sale del porton de adobe: sus dos costados, sin la columna de la puerta, pegados en una junta de
  sus pilastras.
- Los cortos (muro_piedra_corto, muro_adobe_corto, empalizada_corta): la mitad de su muro, para los tramos chicos
  junto a las puertas.
- Las torres no tienen puerta: el juego les pone las hojas de un porton, cerradas, de PUERTA_TORRE de alto. La de
  adobe (hy3d-model_7), en el desierto; la de madera sobre su zocalo de piedra (hy3d-model_11), en las demas: girada 180
  (su trampilla, del lado de adentro), con el zocalo metido hasta la cara de troncos en el vano de su puerta. La de
  piedra del altiplano (hy3d-model_35, su malla mejorada: antes, la de adobe pintada desde su imagen), redonda y en
  talud, con la puerta de su malla hacia adentro (girada -90, como las de los fiordos) y las hojas delante de ella; su
  terraza, pareja (el hoyo del medio, rellenado: TORRE_HOYO) y su parapeto, un poco mas fino por adentro.
- La escalera de madera (hy3d-model_6) sube por un costado del muro hasta su descanso, que da al adarve: la baranda
  de ese lado del descanso se aplasta.
- Las piezas de los fiordos (de imagenes de Gemini, docs/MODELOS_CIUDADES.md): la torre redonda (hy3d-model_15) y el
  torreon redondo (hy3d-model_16), con su terraza arriba y su puerta (la de su malla, sin hojas) hacia adentro; y la
  torre de la puerta (hy3d-model_17), hueca y de paredes finas: sus dos puertas se abren (hojas(), sin usar sus hojas:
  el juego le pone las del porton de adobe), la columna del paso se ensancha hasta PUERTA y el agujero de su plataforma
  se tapa.
- La terraza de adobe de los fuertes de la estepa seca (hy3d-model_18): lo de arriba, con su borde, y una escalera
  adelante (+X) que sube derecho; la de atras da contra el borde.
- Los tramos para las laderas (hy3d-model_28 a hy3d-model_34, de imagenes de Gemini: docs/MODELOS_CIUDADES.md, seccion
  6): las escalonadas de cada cultura, sus quiebres y la empalizada de ladera (LADERAS). Girados -90 (su -z, afuera; su
  x, a lo largo); las escalonadas y la de ladera suben hacia +Z. Cada uno, con su adarve (el de su punta baja; el de los
  quiebres, a nivel) al alto del de su cultura; a lo largo, a la misma escala, salvo la de ladera, del largo de la
  empalizada (va en su lugar); las escalonadas de piedra y de adobe, del grueso de su muro. Del quiebre de la empalizada
  se aplastan las estacas de sus puntas hasta su tablero, para que el adarve pase. medir saca su perfil (lo que se
  camina de -Z a +Z) y lo que sube su base (sube); el adarve de los quiebres, en sus puntas (las que dan con los muros:
  en el medio del de adobe esta su torrecita).

El color de cada modulo se lleva, en Lab, al de su imagen de referencia (puentes.igualar); en la empalizada, el talud
a lo gris (la piedra) y lo demas a lo pardo (la madera y la tierra). cortar escribe tambien cortes.json, con lo que
no se mide de los GLB del juego: donde van las hojas de cada porton (abiertas y cerradas) y la puerta y la trampilla
de las torres. Necesita numpy, pillow, scipy y trimesh (tools/modelos/requirements.txt).
"""
import argparse
import json
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
FUENTE = os.path.join(ROOT, "arte", "fuentes", "murallas")
PINTADAS = os.path.join(FUENTE, "pintadas")
IMAGENES = os.path.join(FUENTE, "imagenes")
CORTES = os.path.join(FUENTE, "cortes.json")
LISTOS = os.path.join(ROOT, "arte", "modelos", "fuentes", "murallas")  # fuera de git, como las otras fuentes
SALIDA = os.path.join(ROOT, "src", "sim", "murallas.inc")

ADARVE = 4.6         # m sobre el suelo: el adarve (CITY_WALL_HEIGHT); en la empalizada, el tope de las estacas
PUERTA = 3.0         # m: el hueco de las puertas (2 * CITY_GATE_HALF)
GRUESO = 2.6         # m: el grueso de los muros de piedra y de adobe y del porton de adobe
ESCALERA = 2.4       # m: el ancho de la escalera (su malla es mas ancha que larga para su alto)
TORRE = 6.5          # m: el lado de las torres de adobe y de piedra
TORRE_ALTO = 8.4     # m: el alto de las torres, hasta lo mas alto de sus almenas o de su parapeto
HOJA_TORRE = 0.8     # la puerta de las torres: tan alta como las hojas del porton de adobe por esto
ENTRA = 0.2          # m: las hojas de la torre de adobe, tanto adentro de lo que mas sale de ella (su pared va en talud)
VANO = 0.1           # m: el vano de la puerta de la torre de madera, tanto mas ancho que sus hojas
DELANTE = 0.07       # m: el medio de las hojas de la torre de madera, delante de la cara de troncos
HOJA = 0.2           # m: el grueso de las hojas (en la malla, la puerta es un bloque)
ASTILLA = 0.04       # unidades: lo que esta hasta esto del grueso de las hojas (en z) se recorta en el hueco
FONDO_HOJA = 0.004   # unidades: el fondo de cada hoja (tapa lo que su malla no cubre), apenas adentro de sus caras

# Las medidas de cada malla pintada, en sus unidades (con la base en y = 0): se ven con murallas.py medir-fuentes.
PIEDRA = dict(adarve=1.075, parapeto=-0.295)  # el muro: el adarve y, en z, desde donde esta el parapeto de adentro
EMPALIZADA = dict(estacas=1.07, tablero=0.67, talud=-0.22, baranda=0.33, linea=-0.15)  # x: el talud, afuera; la
# baranda, adentro; la linea, el medio de las estacas (donde va la linea de la muralla)
TALUD = 0.40         # cuanto se angosta el talud de la empalizada (y 0.85 lo de adentro)
ADOBE = dict(adarve=1.14, hojas=(-0.23, 0.19, 0.68, -0.09, 0.06), muro=(-0.405, 0.365))  # hojas: u0, u1, alto, z0, z1
MADERA = dict(adarve=1.07, hojas=(-0.30, 0.26, 0.83, -0.34, -0.16))
ESCALON = dict(descanso=1.10, desde=0.05, baranda=0.33)  # el descanso: su alto y desde donde (x); su baranda de +z
ZOCALO = 0.36        # la torre de madera: el alto de su zocalo de piedra
TORREON = 12.0       # m: el ancho del torreon redondo de los fiordos (su alto, el de su malla a esa escala)
PORTAL = 8.0         # m: el ancho de la torre de la puerta de los fiordos, a lo largo de la muralla (lo demas, a esa escala)
PORTAL_HUECOS = dict(frente=(-0.35, 0.35, 0.70, 0.65, 0.70), espalda=(-0.35, 0.35, 0.70, -0.75, -0.70))  # hojas(): u0,
# u1, alto, z0 y z1 de sus dos puertas, en su malla
PORTAL_TECHO = dict(y=1.69, x=(-0.57, 0.53), z=(-0.43, 0.39))  # el agujero de su plataforma: el alto de la tapa y su planta
TORRE_HOYO = dict(r=1.75, desde=6.0, escalon=(1.6, 2.15), afinar=0.12)  # la torre de piedra: el hoyo del medio de su
# terraza (su radio y desde que alto, en el juego), hundido bajo el escalon de adentro de su parapeto (de radio a radio); y
# cuanto se afina el parapeto por adentro (m), que lo que se pisa arriba tenga lugar
TERRAZA = 8.0        # m: el largo de la terraza de adobe, de lado a lado de su escalera (lo demas, a esa escala)
# Los tramos para las laderas: de cada uno, el muro llano de su cultura y el alto de su adarve en su malla (girada -90 y
# con la base en y = 0), en su punta baja (-Z) o, en los quiebres, a nivel.
LADERAS = {"empalizada_pendiente": ("empalizada", 0.47), "empalizada_escalonada": ("empalizada", 0.49),
           "empalizada_quiebre": ("empalizada", 1.15), "muro_piedra_escalonado": ("muro_piedra", 0.62),
           "muro_piedra_quiebre": ("muro_piedra", 1.18), "muro_adobe_escalonado": ("muro_adobe", 0.595),
           "muro_adobe_quiebre": ("muro_adobe", 0.99)}
PUNTAS_QUIEBRE = 0.60  # el quiebre de la empalizada: sus estacas de las puntas (|Z| de su malla girada, de mas) y adentro de
QUIEBRE_POSTES = 0.80  # los postes de las esquinas (|X| de menos) se aplastan hasta su tablero

MODULOS = ("empalizada", "empalizada_corta", "muro_piedra", "muro_piedra_corto", "muro_adobe", "muro_adobe_corto",
           "puerta_madera", "puerta_adobe", "hoja_madera_izq", "hoja_madera_der", "hoja_adobe_izq", "hoja_adobe_der",
           "torre_adobe", "escalera_madera", "torre_madera", "torre_piedra", "torre_redonda", "torreon_redondo", "torre_puerta",
           "terraza_adobe", "empalizada_pendiente", "empalizada_escalonada", "empalizada_quiebre", "muro_piedra_escalonado",
           "muro_piedra_quiebre", "muro_adobe_escalonado", "muro_adobe_quiebre")
IMAGEN = {"empalizada": "empalizada.jpg", "muro_piedra": "muro_piedra.jpg", "puerta_adobe": "puerta_adobe.jpg",
          "puerta_madera": "puerta_madera.jpg", "torre_adobe": "torre_adobe.jpg", "escalera_madera": "escalera_madera.jpg",
          "torre_madera": "torre_madera.jpg", "torre_piedra": "torre_piedra.jpg", "torre_redonda": "torre_redonda.jpg",
          "torreon_redondo": "torreon_redondo.jpg", "torre_puerta": "torre_puerta.jpg", "terraza_adobe": "terraza_adobe.jpg"}
FONDO = 235          # de la imagen de referencia, el fondo: lo que tiene sus tres canales por encima
GRIS = 14.0          # croma (Lab) hasta donde un texel de la referencia de la empalizada es piedra
MUESTRAS = 17        # el tablero de la escalera, en tantos puntos a lo largo de su Z
BARANDA = 0.3        # m sobre el adarve: desde ahi, el parapeto o la baranda (el borde de lo que se camina)


def cargar(ruta):
    import trimesh
    return trimesh.load(ruta, force="mesh", process=False)


def datos(nombre):
    """La malla pintada de nombre: (v, uv, caras, imagen), con la base en y = 0."""
    me = cargar(os.path.join(PINTADAS, nombre + ".glb"))
    v = np.asarray(me.vertices, float).copy()
    v[:, 1] -= v[:, 1].min()
    return v, np.asarray(me.visual.uv, float).copy(), np.asarray(me.faces).copy(), me.visual.material.baseColorTexture.convert("RGB")


def normales(v, f):
    n = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    return n / (np.linalg.norm(n, axis=1)[:, None] + 1e-12)


def compactar(v, uv, f):
    """Sin los vertices que no usa ninguna cara."""
    usa = np.unique(f)
    nuevo = np.full(len(v), -1, dtype=np.int64)
    nuevo[usa] = np.arange(len(usa))
    return v[usa], uv[usa], nuevo[f]


def unir(*partes):
    """Varias mallas (v, uv, caras) en una."""
    vs, uvs, fs, n = [], [], [], 0
    for v, uv, f in partes:
        vs.append(v)
        uvs.append(uv)
        fs.append(f + n)
        n += len(v)
    return np.vstack(vs), np.vstack(uvs), np.vstack(fs).astype(np.int64)


def recortar_donde(v, uv, f, donde, eje, x0, x1):
    """Las caras de donde (mascara), recortadas entre x0 y x1 en eje (puentes.recortar); las demas, enteras."""
    from puentes import recortar
    cv, cuv, cf = recortar(v, uv, f[donde], x0, x1, eje=eje)
    return compactar(*unir((v, uv, f[~donde]), (cv, cuv, cf)))


def quad(v0, v1, v2, v3, uvq, normal):
    """Un cuadrilatero (dos triangulos) que mira a normal, con la UV uvq en sus cuatro vertices."""
    q = np.array([v0, v1, v2, v3], float)
    f = np.array([[0, 1, 2], [0, 2, 3]])
    if np.dot(np.cross(q[1] - q[0], q[2] - q[0]), normal) < 0:
        f = f[:, ::-1]
    return q, np.tile(np.asarray(uvq, float), (4, 1)), f


def girar(v, grados):
    """Alrededor de +Y: x' = x cos + z sen, z' = -x sen + z cos (como lowres --girar)."""
    a = np.radians(grados)
    c, s = np.cos(a), np.sin(a)
    out = v.copy()
    out[:, 0] = v[:, 0] * c + v[:, 2] * s
    out[:, 2] = -v[:, 0] * s + v[:, 2] * c
    return out


def tramos(x, cortes, escalas):
    """x -> lineal por tramos y continua: cortes, crecientes; escalas, una por tramo (len(cortes) + 1)."""
    x = np.asarray(x, float)
    out = np.empty_like(x)
    en_corte = [0.0]
    for k in range(1, len(cortes)):
        en_corte.append(en_corte[-1] + escalas[k] * (cortes[k] - cortes[k - 1]))
    for k, e in enumerate(escalas):
        lo = -np.inf if k == 0 else cortes[k - 1]
        hi = np.inf if k == len(escalas) - 1 else cortes[k]
        m = (x >= lo) & (x < hi)
        out[m] = e * (x[m] - cortes[0]) if k == 0 else en_corte[k - 1] + e * (x[m] - cortes[k - 1])
    return out


def al_centro(v):
    """El origen en el centro de la base (como lowres): devuelve la malla corrida y lo que se corrio."""
    lo, hi = v.min(0), v.max(0)
    c = np.array([0.5 * (lo[0] + hi[0]), lo[1], 0.5 * (lo[2] + hi[2])])
    return v - c, c


# ---------------------------------------------------------------- el color
def referencia(nombre, croma=None):
    """La media y el desvio en Lab de lo que no es fondo en la imagen de referencia de nombre; croma (lo, hi): solo
    los texeles con su croma en ese rango. El fondo: el blanco (las imagenes de las primeras piezas: lo que tiene sus tres
    canales por encima de FONDO) o, si el borde de la imagen es de otro color (el gris de las de Gemini), lo que se
    parece a el (como hunyuan_pintar.mascara_fondo)."""
    from PIL import Image
    from puentes import lab
    img = np.asarray(Image.open(os.path.join(IMAGENES, IMAGEN.get(nombre, nombre + ".jpg"))).convert("RGB"), float)
    borde = np.median(np.concatenate([img[:4].reshape(-1, 3), img[-4:].reshape(-1, 3), img[:, :4].reshape(-1, 3),
                                      img[:, -4:].reshape(-1, 3)]), 0)
    a = img.reshape(-1, 3)
    c = lab(a[a.min(1) < FONDO] if borde.min() >= FONDO else a[np.linalg.norm(a - borde, axis=1) > 40])
    if croma:
        cr = np.hypot(c[:, 1], c[:, 2])
        c = c[(cr >= croma[0]) & (cr < croma[1])]
    return c.mean(0), c.std(0)


def igualar(img, uv, partes):
    """La textura img con lo de cada parte llevado al color de su referencia: partes, [((media, desvio), caras)]."""
    from PIL import Image
    from puentes import lab, rgb, usados
    a = np.asarray(img, float).copy()
    for (mu_t, sd_t), caras in partes:
        m = usados(img.size, uv, caras)
        c = lab(a[m])
        mu, sd = c.mean(0), c.std(0)
        a[m] = rgb((c - mu) / np.maximum(sd, 1e-3) * sd_t + mu_t)
        print(f"    L {mu[0]:.1f} +- {sd[0]:.1f} -> {mu_t[0]:.1f} +- {sd_t[0]:.1f} ({m.sum()} texeles)")
    return Image.fromarray(a.round().astype(np.uint8))


# ---------------------------------------------------------------- los cortes
def aplastar(v, donde, hasta):
    """Lo de los vertices de donde (mascara) que pasa de hasta, bajado a hasta: un parapeto o una baranda quedan a ras
    de lo que se camina, sin agujeros (la malla sigue de una pieza; lowres diezma lo que queda chato)."""
    out = v.copy()
    m = donde & (out[:, 1] > hasta)
    out[m, 1] = hasta
    return out


def hojas(v, uv, f, u0, u1, alto, z0, z1):
    """Las hojas de la puerta (x de u0 a u1, hasta alto; su grueso, en z de z0 a z1): lo de la malla cerca de ellas se
    recorta en los planos del hueco (puentes.recortar); lo de adentro del hueco que mira de frente (+z o -z) son las
    hojas, y lo demas de adentro (los cantos y las astillas) se va. Las hojas se cierran con sus cantos y un fondo.
    Devuelve (la malla con el hueco, la hoja de -x, la de +x)."""
    c = v[f].mean(1)
    lo, hi = v[f].min(1), v[f].max(1)
    cerca = (c[:, 2] > z0 - ASTILLA) & (c[:, 2] < z1 + ASTILLA) & (hi[:, 0] > u0) & (lo[:, 0] < u1) & (lo[:, 1] < alto)
    bv, buv, bf = compactar(v, uv, f[cerca])

    def corte(m, eje, a, b):
        return recortar_donde(m[0], m[1], m[2], np.ones(len(m[2]), bool), eje, a, b)

    banda = (bv, buv, bf)
    medio = corte(banda, 0, u0, u1)
    afuera = [corte(banda, 0, -np.inf, u0), corte(banda, 0, u1, np.inf), corte(medio, 1, alto, np.inf)]
    dv, duv, df = corte(medio, 1, -np.inf, alto)
    frente = np.abs(normales(dv, df)[:, 2]) > 0.5
    if frente.sum() < 8:
        raise SystemExit(f"no se ven las hojas de la puerta ({frente.sum()} caras)")
    resto = compactar(*unir(compactar(v, uv, f[~cerca]), *afuera))
    hv, huv, hf = compactar(dv, duv, df[frente])
    za, zb = hv[:, 2].min(), hv[:, 2].max()
    um = 0.5 * (u0 + u1)
    uvq = huv[np.argmin(np.abs(hv[:, 1] - 0.5 * alto) + np.abs(hv[:, 0] - um))]
    salen = []
    for a, b in ((u0, um), (um, u1)):
        pv, puv, pf = corte((hv, huv, hf), 0, a, b)
        cantos = [quad((a, 0, za + FONDO_HOJA), (b, 0, za + FONDO_HOJA), (b, alto, za + FONDO_HOJA), (a, alto, za + FONDO_HOJA), uvq, (0, 0, -1)),
                  quad((a, 0, zb - FONDO_HOJA), (b, 0, zb - FONDO_HOJA), (b, alto, zb - FONDO_HOJA), (a, alto, zb - FONDO_HOJA), uvq, (0, 0, 1)),
                  quad((a, 0, za), (a, 0, zb), (a, alto, zb), (a, alto, za), uvq, (-1, 0, 0)),
                  quad((b, 0, za), (b, 0, zb), (b, alto, zb), (b, alto, za), uvq, (1, 0, 0)),
                  quad((a, alto, za), (b, alto, za), (b, alto, zb), (a, alto, zb), uvq, (0, 1, 0)),
                  quad((a, 0, za), (b, 0, za), (b, 0, zb), (a, 0, zb), uvq, (0, -1, 0))]
        salen.append(unir((pv, puv, pf), *cantos))
    return resto, salen[0], salen[1]


def sin_columna(v, uv, f, x0, x1):
    """Sin lo de x entre x0 y x1: lo de +x se corre hasta x0 (las dos partes, pegadas)."""
    todo = np.ones(len(f), bool)
    av, auv, af = recortar_donde(v, uv, f, todo, 0, -np.inf, x0)
    bv, buv, bf = recortar_donde(v, uv, f, todo, 0, x1, np.inf)
    bv = bv.copy()
    bv[:, 0] -= x1 - x0
    return unir((av, auv, af), (bv, buv, bf))


def mitad(v, uv, f, eje, hasta):
    """Lo de la malla con su eje hasta hasta."""
    return recortar_donde(v, uv, f, np.ones(len(f), bool), eje, -np.inf, hasta)


def bordes(v, uv, f, eje, plano, xb, normal):
    """Lo que cierra un vano de la cara de -X: de cada arista de la malla sobre el plano (eje = plano) que sale de x = xb,
    un cuadrilatero hasta xb, que mira a normal, con la UV de sus puntas estirada."""
    sobre = np.abs(v[:, eje] - plano) < 1e-7
    aristas = set()
    for tri in f:
        for a, b in ((tri[0], tri[1]), (tri[1], tri[2]), (tri[2], tri[0])):
            if sobre[a] and sobre[b] and min(v[a, 0], v[b, 0]) < xb - 1e-4:
                aristas.add((min(a, b), max(a, b)))
    partes = []
    for a, b in sorted(aristas):
        q = np.array([v[a], v[b], v[b], v[a]], float)
        q[2:, 0] = np.maximum(q[2:, 0], xb)
        n = np.cross(q[1] - q[0], q[2] - q[0]) + np.cross(q[2] - q[0], q[3] - q[0])
        if np.linalg.norm(n) < 1e-9:  # chato: la arista va a lo largo de x (el borde de arriba o de abajo)
            continue
        cf = np.array([[0, 1, 2], [0, 2, 3]])
        if np.dot(n, normal) < 0:
            cf = cf[:, ::-1]
        partes.append((q, np.array([uv[a], uv[b], uv[b], uv[a]], float), cf))
    return partes


def vano(v, uv, f, xb, z0, z1, alto):
    """El vano de una puerta en la cara de -X, de z0 a z1 y hasta alto: lo que sale de x = xb ahi (el zocalo de la torre
    de madera) se mete hasta xb, recortado justo en los bordes del vano (puentes.recortar); sus costados y su dintel se
    cierran con la textura de su borde, estirada."""
    from puentes import recortar
    cerca = v[f][:, :, 0].min(1) < xb

    def corte(m, eje, a, b):  # lo de m entre a y b en eje (o nada)
        cv, cuv, cf = recortar(m[0], m[1], m[2], a, b, eje=eje) if len(m[2]) else ([], [], [])
        if len(cf) == 0:
            return np.zeros((0, 3)), np.zeros((0, 2)), np.zeros((0, 3), np.int64)
        return compactar(cv, cuv, cf)

    banda = compactar(v, uv, f[cerca])
    medio = corte(banda, 2, z0, z1)
    lados = [corte(corte(banda, 2, -np.inf, z0), 1, -np.inf, alto), corte(corte(banda, 2, z1, np.inf), 1, -np.inf, alto)]
    altos = [corte(corte(banda, 2, -np.inf, z0), 1, alto, np.inf), corte(corte(banda, 2, z1, np.inf), 1, alto, np.inf)]
    dentro, arriba = corte(medio, 1, -np.inf, alto), corte(medio, 1, alto, np.inf)
    paredes = (bordes(*lados[0], 2, z0, xb, (0, 0, 1)) + bordes(*lados[1], 2, z1, xb, (0, 0, -1))
               + bordes(*arriba, 1, alto, xb, (0, -1, 0)))
    dv = dentro[0].copy()
    dv[:, 0] = np.maximum(dv[:, 0], xb)
    return compactar(*unir(compactar(v, uv, f[~cerca]), (dv, dentro[1], dentro[2]), *lados, *altos, arriba, *paredes))


def guardar(nombre, v, uv, f, img):
    import trimesh
    os.makedirs(LISTOS, exist_ok=True)
    mat = trimesh.visual.material.PBRMaterial(baseColorTexture=img, metallicFactor=0.0, roughnessFactor=1.0)
    trimesh.Trimesh(v, f, process=False, visual=trimesh.visual.TextureVisuals(uv=uv, material=mat)).export(
        os.path.join(LISTOS, nombre + ".glb"))
    c = np.ptp(v, axis=0)
    print(f"  {nombre}: {len(f)} triangulos, {c[2]:.2f} x {c[1]:.2f} x {c[0]:.2f} m (ancho x alto x largo)")


def al_juego(v, grados, ex, ey, ez, cortes_x=None, escalas_x=None, cortes_z=None, escalas_z=None):
    """De la malla en sus unidades al marco del juego, en m: girada, y cada eje con su escala (o por tramos)."""
    out = girar(v, grados)
    out[:, 0] = tramos(out[:, 0], cortes_x, escalas_x) if cortes_x else out[:, 0] * ex
    out[:, 1] *= ey
    out[:, 2] = tramos(out[:, 2], cortes_z, escalas_z) if cortes_z else out[:, 2] * ez
    return out


def cortar():
    """Los modulos, listos para traer, a LISTOS (en m y en el marco del juego, con el origen en el centro de su base);
    y cortes.json."""
    info = {}
    # El muro de piedra: sin el parapeto de adentro; afuera (+X) es su +z. Su grueso, a GRUESO.
    print("muro_piedra:")
    v, uv, f, img = datos("muro_piedra")
    v = aplastar(v, v[:, 2] < PIEDRA["parapeto"], PIEDRA["adarve"])
    s = ADARVE / PIEDRA["adarve"]
    img = igualar(img, uv, [(referencia("muro_piedra"), f)])
    for nombre, (pv, puv, pf) in (("muro_piedra", (v, uv, f)), ("muro_piedra_corto", mitad(v, uv, f, 0, 0.5 * (v[:, 0].min() + v[:, 0].max())))):
        g = al_juego(pv, 90.0, GRUESO / np.ptp(v[:, 2]), s, s)
        guardar(nombre, al_centro(g)[0], puv, pf, img)
    # La empalizada: afuera, el talud (-x); su largo en z. Sin la baranda del tablero; el talud, angosto.
    print("empalizada:")
    v, uv, f, img = datos("empalizada")
    e = EMPALIZADA
    v = aplastar(v, v[:, 0] > e["baranda"], e["tablero"] + 0.02)
    c, n = v[f].mean(1), normales(v, f)
    talud = (c[:, 0] < e["talud"]) & (n[:, 0] < 0.2)
    img = igualar(img, uv, [(referencia("empalizada", (0.0, GRIS)), f[talud]), (referencia("empalizada", (GRIS, 999.0)), f[~talud])])
    s = ADARVE / e["estacas"]
    for nombre, (pv, puv, pf) in (("empalizada", (v, uv, f)), ("empalizada_corta", mitad(v, uv, f, 2, 0.5 * (v[:, 2].min() + v[:, 2].max())))):
        g = al_juego(pv, 180.0, 0.0, s, s, cortes_x=[-e["talud"]], escalas_x=[0.85 * s, TALUD * s])
        g, c0 = al_centro(g)
        guardar(nombre, g, puv, pf, img)
        if nombre == "empalizada":  # donde quedan las estacas: la linea de la muralla
            info["empalizada"] = {"linea": float(tramos(np.array([-e["linea"]]), [-e["talud"]], [0.85 * s, TALUD * s])[0] - c0[0])}
    # Los portones: sin sus hojas, con la columna de la puerta ancha como PUERTA.
    for nombre, d, grados in (("puerta_adobe", ADOBE, 90.0), ("puerta_madera", MADERA, -90.0)):
        print(f"{nombre}:")
        v, uv, f, img = datos(nombre)
        img = igualar(img, uv, [(referencia(nombre), f)])
        u0, u1, alto, z0, z1 = d["hojas"]
        if nombre == "puerta_adobe":  # el muro de adobe: los dos costados, sin la columna de la puerta
            mv, muv, mf = sin_columna(v, uv, f, *d["muro"])
        (v, uv, f), hoja_a, hoja_b = hojas(v, uv, f, u0, u1, alto, z0, z1)
        s = ADARVE / d["adarve"]
        ex = GRUESO / np.ptp(v[:, 2]) if nombre == "puerta_adobe" else s
        # la columna de la puerta: en el marco del juego, z = -x (girada 90) o x (girada -90)
        signo = -1.0 if grados > 0 else 1.0
        za, zb = sorted((signo * u0, signo * u1))
        k = PUERTA / (s * (u1 - u0))
        cz, ez = [za, zb], [s, k * s, s]
        partes = {nombre: (v, uv, f)}
        tipo = nombre.split("_")[1]
        # Vistas desde afuera (mirando hacia -X), la izquierda es +Z: la hoja de -x de la malla, si se gira 90.
        partes[f"hoja_{tipo}_izq"], partes[f"hoja_{tipo}_der"] = (hoja_a, hoja_b) if grados > 0 else (hoja_b, hoja_a)
        _, c0 = al_centro(al_juego(v, grados, ex, s, s, cortes_z=cz, escalas_z=ez))
        for parte, (pv, puv, pf) in partes.items():
            g = al_juego(pv, grados, ex, s, s, cortes_z=cz, escalas_z=ez) - c0
            if parte.startswith("hoja"):
                medio = 0.5 * (g[:, 0].min() + g[:, 0].max())
                g[:, 0] = medio + (g[:, 0] - medio) * HOJA / np.ptp(g[:, 0])
                lo, hi = g.min(0), g.max(0)
                info[parte] = {"x": float(0.5 * (lo[0] + hi[0])), "z": float(0.5 * (lo[2] + hi[2])),
                               "gozne": float(hi[2] if parte.endswith("izq") else lo[2]), "ancho": float(hi[2] - lo[2]),
                               "alto": float(hi[1]), "grueso": float(hi[0] - lo[0])}
                g, _ = al_centro(g)
            guardar(parte, g, puv, pf, img)
        info[nombre] = {"puerta": float(PUERTA), "alto_puerta": float(alto * s)}
        if nombre == "puerta_adobe":
            g = al_juego(mv, grados, ex, s, s)
            guardar("muro_adobe", al_centro(g)[0], muv, mf, img)
            cv, cuv, cf = mitad(mv, muv, mf, 0, d["muro"][0])
            guardar("muro_adobe_corto", al_centro(al_juego(cv, grados, ex, s, s))[0], cuv, cf, img)
    # Las torres: TORRE_ALTO de alto. Su puerta, en su cara de adentro (-X): las hojas de un porton, cerradas, de
    # alto_puerta (las del porton de adobe en las de adobe y de piedra, las del de madera en la de madera).
    alto_puerta = HOJA_TORRE * info["puerta_adobe"]["alto_puerta"]
    for nombre in ("torre_adobe",):  # TORRE de lado
        print(f"{nombre}:")
        v, uv, f, img = datos(nombre)
        img = igualar(img, uv, [(referencia(nombre), f)])
        exz, ey = TORRE / max(np.ptp(v[:, 0]), np.ptp(v[:, 2])), TORRE_ALTO / np.ptp(v[:, 1])
        g, _ = al_centro(al_juego(v, 0.0, exz, ey, exz))
        guardar(nombre, g, uv, f, img)
        info[nombre] = {"hoja_x": float(g[:, 0].min() + ENTRA), "alto_puerta": float(alto_puerta)}
    # La de madera: girada 180 (la trampilla, del lado de adentro); el zocalo, gris como la piedra de su imagen, y lo
    # demas, pardo como su madera. En el vano de la puerta, lo que sale de la cara de troncos (el zocalo) se mete hasta
    # ella, y las hojas van delante.
    print("torre_madera:")
    v, uv, f, img = datos("torre_madera")
    zocalo = v[f].mean(1)[:, 1] < ZOCALO
    img = igualar(img, uv, [(referencia("torre_madera", (0.0, GRIS)), f[zocalo]), (referencia("torre_madera", (GRIS, 999.0)), f[~zocalo])])
    e = TORRE_ALTO / np.ptp(v[:, 1])
    g, _ = al_centro(al_juego(v, 180.0, e, e, e))
    medio = alto_puerta / info["puerta_madera"]["alto_puerta"] * info["hoja_madera_izq"]["ancho"] + VANO
    cara = []
    for y in np.linspace(ZOCALO * e + 0.3, alto_puerta + 0.6, 6):  # la cara de troncos, sobre el zocalo
        banda = (np.abs(g[:, 2]) < medio) & (np.abs(g[:, 1] - y) < 0.2) & (g[:, 0] < 0.0)
        cara.append(g[banda, 0].min())
    xb = float(np.median(cara))
    g, uv, f = vano(g, uv, f, xb, -medio, medio, alto_puerta)
    print(f"  la cara de troncos, en x = {xb:+.2f} m; el vano, de {2 * medio:.2f} x {alto_puerta:.2f} m")
    guardar("torre_madera", g, uv, f, img)
    info["torre_madera"] = {"hoja_x": xb - DELANTE, "alto_puerta": float(alto_puerta)}
    # La escalera: sube hacia -Z hasta el descanso, que da a +X (al muro); su ancho, a ESCALERA.
    print("escalera_madera:")
    v, uv, f, img = datos("escalera_madera")
    d = ESCALON
    v = aplastar(v, (v[:, 0] > d["desde"]) & (v[:, 2] > d["baranda"]), d["descanso"] + 0.02)
    img = igualar(img, uv, [(referencia("escalera_madera"), f)])
    s = ADARVE / d["descanso"]
    g, _ = al_centro(al_juego(v, 90.0, ESCALERA / np.ptp(v[:, 2]), s, s))
    guardar("escalera_madera", g, uv, f, img)
    # Las torres redondas de los fiordos: su puerta, la de su malla (en su +z), hacia adentro (-X: giradas -90), sin
    # hojas; su ancho, el de lado a lado (en X, la torre tiene el marco de su puerta y el torreon su escalera). La torre,
    # TORRE de ancho y TORRE_ALTO de alto, como las otras; el torreon, TORREON de ancho y su alto a esa escala.
    for nombre in ("torre_redonda", "torreon_redondo"):
        print(f"{nombre}:")
        v, uv, f, img = datos(nombre)
        img = igualar(img, uv, [(referencia(nombre), f)])
        g = girar(v, -90.0)
        exz = (TORRE if nombre == "torre_redonda" else TORREON) / np.ptp(g[:, 2])
        ey = TORRE_ALTO / np.ptp(g[:, 1]) if nombre == "torre_redonda" else exz
        g, _ = al_centro(al_juego(v, -90.0, exz, ey, exz))
        guardar(nombre, g, uv, f, img)
        info[nombre] = {"hoja_x": float(g[:, 0].min()), "alto_puerta": 0.0}
    # La torre de la puerta: sus dos puertas, abiertas (sus hojas no se usan); el agujero de su plataforma, tapado con un
    # cuadrilatero del color de lo de alrededor; PORTAL de ancho y la columna del paso, de PUERTA. Afuera (+X), su +z.
    print("torre_puerta:")
    v, uv, f, img = datos("torre_puerta")
    img = igualar(img, uv, [(referencia("torre_puerta"), f)])
    u0, u1, alto, z0, z1 = PORTAL_HUECOS["frente"]
    (v, uv, f), _, _ = hojas(v, uv, f, u0, u1, alto, z0, z1)
    (v, uv, f), _, _ = hojas(v, uv, f, *PORTAL_HUECOS["espalda"])
    t = PORTAL_TECHO
    c, arriba = v[f].mean(1), np.where(normales(v, f)[:, 1] > 0.8)[0]
    borde = arriba[np.argmin(np.linalg.norm(c[arriba] - np.array([t["x"][1] + 0.08, t["y"], t["z"][1] + 0.08]), axis=1))]
    (xa, xb), (za, zb), y = t["x"], t["z"], t["y"]
    v, uv, f = unir((v, uv, f), quad((xa, y, za), (xb, y, za), (xb, y, zb), (xa, y, zb), uv[f[borde]].mean(0), (0, 1, 0)))
    s = PORTAL / np.ptp(v[:, 0])
    cz, ez = sorted((-u0, -u1)), [s, PUERTA / (s * (u1 - u0)) * s, s]  # girada 90, su z es -x
    g, c0 = al_centro(al_juego(v, 90.0, s, s, s, cortes_z=cz, escalas_z=ez))
    guardar("torre_puerta", g, uv, f, img)
    info["torre_puerta"] = {"puerta": float(PUERTA), "alto_puerta": float(alto * s), "hoja_x": float(0.5 * (z0 + z1) * s - c0[0])}
    # La terraza: su escalera de adelante (+z en su malla) hacia +X; TERRAZA de largo.
    print("terraza_adobe:")
    v, uv, f, img = datos("terraza_adobe")
    img = igualar(img, uv, [(referencia("terraza_adobe"), f)])
    s = TERRAZA / np.ptp(v[:, 0])
    g, _ = al_centro(al_juego(v, 90.0, s, s, s))
    guardar("terraza_adobe", g, uv, f, img)
    # La torre de piedra del altiplano (hy3d-model_35): redonda, TORRE de ancho y TORRE_ALTO de alto; su puerta, la de su
    # malla (en su +z), hacia adentro (-X: girada -90). Sus hojas, delante de su pared a media puerta: a su radio ahi,
    # medido a los costados del vano (lo de afuera: la torre es hueca y su malla tiene tambien la pared de adentro). Su
    # terraza, pareja: el hoyo del medio (su malla lo trae 1.2 m bajo el escalon de adentro del parapeto, que da 0.9 m de
    # parapeto), rellenado hasta ese escalon; y su parapeto (de casi medio metro), mas fino por adentro: el cuadrado que
    # cabe en lo que se pisa, de mas de 3 m de lado como en las otras torres.
    print("torre_piedra:")
    v, uv, f, img = datos("torre_piedra")
    img = igualar(img, uv, [(referencia("torre_piedra"), f)])
    g = girar(v, -90.0)
    exz, ey = TORRE / max(np.ptp(g[:, 0]), np.ptp(g[:, 2])), TORRE_ALTO / np.ptp(g[:, 1])
    g, _ = al_centro(al_juego(v, -90.0, exz, ey, exz))
    r = np.hypot(g[:, 0], g[:, 2])
    a, b = TORRE_HOYO["escalon"]
    escalon = float(np.median(g[(r > a) & (r < b) & (g[:, 1] > TORRE_HOYO["desde"] + 1.0), 1]))
    hoyo = (r < TORRE_HOYO["r"]) & (g[:, 1] > TORRE_HOYO["desde"]) & (g[:, 1] < escalon)
    g[hoyo, 1] = escalon
    print(f"  el hoyo de su terraza ({int(hoyo.sum())} vertices), rellenado hasta {escalon:.2f} m")
    arriba = g[:, 1] > escalon - 0.05
    adentro = float(np.percentile(r[arriba & (g[:, 1] > escalon + 0.1) & (r > b) & (r < b + 0.4)], 5))
    cara = arriba & (r > adentro - 0.05) & (r < adentro + 0.06)
    g[cara, 0] *= (r[cara] + TORRE_HOYO["afinar"]) / r[cara]
    g[cara, 2] *= (r[cara] + TORRE_HOYO["afinar"]) / r[cara]
    print(f"  su parapeto, de {adentro:.2f} m de radio por adentro, a {adentro + TORRE_HOYO['afinar']:.2f} ({int(cara.sum())} vertices)")
    guardar("torre_piedra", g, uv, f, img)
    banda = (np.abs(g[:, 1] - 0.5 * alto_puerta) < 0.3) & (np.abs(g[:, 2]) > 1.0) & (np.abs(g[:, 2]) < 2.0) & (g[:, 0] < 0.0)
    radio = float(np.percentile(np.hypot(g[banda, 0], g[banda, 2]), 90))
    print(f"  su pared, a {radio:.2f} m del medio a media puerta")
    info["torre_piedra"] = {"hoja_x": -radio - DELANTE, "alto_puerta": float(alto_puerta)}
    # Los tramos para las laderas: girados -90; el adarve (el de su punta baja, o a nivel) al alto del de su cultura (en
    # la empalizada, su tablero); las escalonadas de piedra y de adobe, del grueso de su muro; la de ladera, del largo de
    # la empalizada. Su linea: en la empalizada, sus estacas (las de mas afuera, por encima de su adarve); en las demas, el
    # medio de sus puntas (donde dan con el muro llano).
    largo_empalizada = float(np.ptp(np.asarray(cargar(os.path.join(LISTOS, "empalizada.glb")).vertices)[:, 2]))
    for nombre, (llano, adarve) in LADERAS.items():
        print(f"{nombre}:")
        v, uv, f, img = datos(nombre)
        img = igualar(img, uv, [(referencia(nombre), f)])
        empalizada = llano == "empalizada"
        alto = ADARVE * EMPALIZADA["tablero"] / EMPALIZADA["estacas"] if empalizada else ADARVE
        g0 = girar(v, -90.0)
        if nombre == "empalizada_quiebre":  # las estacas de sus puntas, a ras de su tablero: el adarve pasa
            puntas = (np.abs(g0[:, 2]) > PUNTAS_QUIEBRE) & (np.abs(g0[:, 0]) < QUIEBRE_POSTES)
            v = aplastar(v, puntas, adarve)
            g0 = girar(v, -90.0)
        s = alto / adarve
        ex = GRUESO / np.ptp(g0[:, 0]) if nombre in ("muro_piedra_escalonado", "muro_adobe_escalonado") else s
        ez = largo_empalizada / np.ptp(g0[:, 2]) if nombre == "empalizada_pendiente" else s
        g, _ = al_centro(al_juego(v, -90.0, ex, s, ez))
        guardar(nombre, g, uv, f, img)
        lo, hi = g.min(0), g.max(0)
        if empalizada:  # las estacas: lo de afuera (+X) que pasa de su adarve mas de un metro, cerca de su punta baja
            cerca = g[:, 2] < lo[2] + 0.3 * (hi[2] - lo[2])
            estacas = cerca & (g[:, 0] > 0.0) & (g[:, 1] > alto + 1.0)
            linea = float(np.median(g[estacas, 0]))
        else:
            puntas = np.abs(g[:, 2]) > 0.4 * (hi[2] - lo[2])
            linea = float(0.5 * (g[puntas, 0].min() + g[puntas, 0].max()))
        info[nombre] = {"linea": linea}
        print(f"  su linea, en x = {linea:+.2f} m")
    with open(CORTES, "w", encoding="utf-8") as fh:
        json.dump(info, fh, indent=1, ensure_ascii=False, sort_keys=True)
        fh.write("\n")
    print(f"escrito {os.path.relpath(CORTES, ROOT)}")
    return 0


def medidas():
    """Las medidas de cada modulo en el juego (ancho x alto x largo, como assets/inventario.tsv: Z x Y x X)."""
    for nombre in MODULOS:
        c = np.ptp(np.asarray(cargar(os.path.join(LISTOS, nombre + ".glb")).vertices), axis=0)
        print(f"estructura.muralla.{nombre}: {c[2]:.2f}x{c[1]:.2f}x{c[0]:.2f}")
    return 0


def corrida(ok):
    """La corrida mas larga de True en ok: (primero, ultimo), o None."""
    mejor, k = None, 0
    while k < len(ok):
        if ok[k]:
            j = k
            while j + 1 < len(ok) and ok[j + 1]:
                j += 1
            if mejor is None or j - k > mejor[1] - mejor[0]:
                mejor = (k, j)
            k = j + 1
        else:
            k += 1
    return mejor


def mapa(ruta):
    import naves  # el mapa de alturas visto desde arriba
    me = cargar(ruta)
    v, f = np.asarray(me.vertices, float), np.asarray(me.faces)
    return naves.Mapa(v, f), v.min(0), v.max(0), naves.RES


def muro(ruta, esperado, donde=(0.3, 0.5, 0.7)):
    """De un muro o un porton del juego (X a traves, Z a lo largo): el alto del adarve (el de lo que se camina, cerca
    de esperado), de donde a donde se camina en X y lo mas alto de afuera (el parapeto, las estacas, las almenas). Se
    mira en donde (fracciones de su largo): en los quiebres, en sus puntas, las que dan con los muros (en el medio del
    de adobe, su torre)."""
    m, lo, hi, res = mapa(ruta)
    xs = np.arange(lo[0] + res / 2, hi[0], res)
    h = np.median([[m.alto(x - 0.01, x + 0.01, z - 0.15, z + 0.15) for x in xs]
                   for z in lo[2] + np.array(donde) * (hi[2] - lo[2])], axis=0)
    run = corrida(np.abs(h - esperado) < 0.35)
    if run is None:
        raise SystemExit(f"{os.path.basename(ruta)}: no se ve el adarve cerca de {esperado:.2f} m")
    adarve = float(np.median(h[run[0]:run[1] + 1]))
    afuera = h[run[1] + 1:]
    return adarve, float(xs[run[0]] - res / 2), float(xs[run[1]] + res / 2), float(afuera.max() if len(afuera) else adarve)


def escalonada(ruta, esperado):
    """De una escalonada o de la empalizada de ladera del juego (X a traves, Z a lo largo; sube hacia +Z): de donde a
    donde se camina en X y lo mas alto de afuera (cerca de su punta baja, donde su adarve esta a esperado), su adarve en
    MUESTRAS puntos de -Z a +Z (por el medio de lo que se camina) y lo que sube su base de -Z a +Z."""
    m, lo, hi, res = mapa(ruta)
    z = lo[2] + 0.06 * (hi[2] - lo[2])
    xs = np.arange(lo[0] + res / 2, hi[0], res)
    h = np.array([m.alto(x - 0.01, x + 0.01, z - 0.15, z + 0.15) for x in xs])
    run = corrida(np.abs(h - esperado) < 0.35)
    if run is None:
        raise SystemExit(f"{os.path.basename(ruta)}: no se ve el adarve cerca de {esperado:.2f} m en su punta baja")
    ax0, ax1 = float(xs[run[0]] - res / 2), float(xs[run[1]] + res / 2)
    afuera = h[run[1] + 1:]
    tope = float(afuera.max() if len(afuera) else h[run[0]:run[1] + 1].max())
    xc = 0.5 * (ax0 + ax1)
    zs = np.linspace(lo[2] + 0.02 * (hi[2] - lo[2]), hi[2] - 0.02 * (hi[2] - lo[2]), MUESTRAS)
    perfil = [float(m.alto(xc - 0.3, xc + 0.3, zz - 0.05, zz + 0.05)) for zz in zs]
    v = np.asarray(cargar(ruta).vertices, float)
    sube = float(v[v[:, 2] > hi[2] - 0.05 * (hi[2] - lo[2]), 1].min() - lo[1])
    return perfil[0], ax0, ax1, tope, perfil, sube


def escalera(ruta):
    """De la escalera del juego (sube hacia -Z; X a traves): el alto de sus escalones en MUESTRAS puntos de -Z a +Z
    (por el medio) y de donde a donde se camina en X (entre las barandas, en el medio del tramo que sube)."""
    m, lo, hi, res = mapa(ruta)
    xc = 0.5 * (lo[0] + hi[0])
    zs = np.linspace(lo[2] + 0.02 * (hi[2] - lo[2]), hi[2] - 0.02 * (hi[2] - lo[2]), MUESTRAS)
    perfil = [m.alto(xc - 0.3, xc + 0.3, z - 0.05, z + 0.05) for z in zs]
    zm = zs[MUESTRAS * 2 // 3]  # en el tramo que sube
    y = m.alto(xc - 0.3, xc + 0.3, zm - 0.05, zm + 0.05)
    bordes = []
    for lado in (-1, 1):
        x = xc
        while lo[0] < x + lado * res < hi[0] and m.alto(x + lado * res - 0.01, x + lado * res + 0.01, zm - 0.05, zm + 0.05) < y + BARANDA:
            x += lado * res
        bordes.append(x)
    return [float(a) for a in perfil], float(bordes[0]), float(bordes[1])


def cuerpo(ruta):
    """De la torre del juego: el medio lado de su cuerpo a la altura del adarve (hasta donde llegan los muros), sin el
    zocalo ni lo que vuela arriba."""
    seccion = cargar(ruta).section(plane_origin=[0.0, ADARVE, 0.0], plane_normal=[0.0, 1.0, 0.0])
    lo, hi = seccion.bounds
    return float(min(-lo[0], hi[0], -lo[2], hi[2]))


def terraza(ruta, redonda=False):
    """De la torre del juego: el alto de su terraza (lo del medio) y su medio ancho adentro de las almenas (mirando en una
    franja de 1 m, que no se cuele por las troneras). En las redondas, lo que se pisa arriba es un cuadrado: el que cabe en
    lo redondo (el radio, de donde la franja da con el parapeto)."""
    m, lo, hi, res = mapa(ruta)
    alto = float(np.median([m.alto(x - 0.05, x + 0.05, z - 0.05, z + 0.05) for x in np.linspace(-1.0, 1.0, 9)
                            for z in np.linspace(-1.0, 1.0, 9)]))
    x, franja = 0.0, 0.5
    while x + res < hi[0] and m.alto(x + res - 0.01, x + res + 0.01, -franja, franja) < alto + BARANDA:
        x += res
    return alto, float(np.sqrt((x * x + franja * franja) / 2.0) if redonda else x)


def terraza_adobe(ruta):
    """De la terraza del juego (su escalera de adelante hacia +X): el alto de lo de arriba, de donde a donde se camina
    arriba en X (entre sus bordes, lejos de las escaleras), el medio ancho de su escalera de adelante y el alto de lo que
    se pisa por su medio, en MUESTRAS puntos de -X a +X (las dos escaleras y lo de arriba)."""
    m, lo, hi, res = mapa(ruta)
    alto = float(np.median([m.alto(x - 0.05, x + 0.05, z - 0.05, z + 0.05) for x in np.linspace(-0.6, 0.6, 7)
                            for z in np.linspace(-2.0, 2.0, 9)]))
    zl = 0.25 * (hi[2] - lo[2])  # a lo largo, lejos de las escaleras
    bordes = []
    for lado in (-1, 1):
        x = 0.0
        while lo[0] < x + lado * res < hi[0] and m.alto(x + lado * res - 0.01, x + lado * res + 0.01, zl - 0.1, zl + 0.1) < alto + BARANDA:
            x += lado * res
        bordes.append(x)
    xs = np.linspace(lo[0] + 0.02 * (hi[0] - lo[0]), hi[0] - 0.02 * (hi[0] - lo[0]), MUESTRAS)
    perfil = [m.alto(x - 0.05, x + 0.05, -0.3, 0.3) for x in xs]
    perfil = [a if np.isfinite(a) else 0.0 for a in perfil]  # mas alla del pie de una escalera, el suelo
    xm = 0.5 * (bordes[1] + hi[0])  # el medio de la escalera de adelante: de su medio hacia un costado, hasta su pared
    y, z = m.alto(xm - 0.05, xm + 0.05, -0.1, 0.1), 0.0
    while z + res < hi[2] and m.alto(xm - 0.05, xm + 0.05, z + res - 0.01, z + res + 0.01) < y + 0.2:
        z += res
    return alto, float(bordes[0]), float(bordes[1]), float(z), [float(a) for a in perfil]


def medir(decir=False):
    """De cada modulo importado (en el orden de MODULOS): (largo, alto, x0, x1, adarve, ax0, ax1, tope, linea, hueco,
    alto del hueco, x de las hojas, cuerpo, perfil)."""
    sys.path.insert(0, os.path.join(HERE, "..", "assets"))
    import inventario
    items, errores = inventario.load()
    if errores:
        raise SystemExit("\n".join(errores))
    por_id = {it["id"]: it for it in items}
    with open(CORTES, encoding="utf-8") as fh:
        cortes = json.load(fh)
    datos = []
    for nombre in MODULOS:
        ruta = os.path.join(ROOT, inventario.path_of(por_id["estructura.muralla." + nombre]))
        v = np.asarray(cargar(ruta).vertices, float)
        lo, hi = v.min(0), v.max(0)
        adarve, ax0, ax1, tope, linea, hueco, hueco_alto, hoja_x, medio = 0.0, 0.0, 0.0, float(hi[1]), 0.0, 0.0, 0.0, 0.0, 0.0
        perfil = [0.0] * MUESTRAS
        sube = 0.0
        if nombre in LADERAS:  # el adarve, a nivel (los quiebres) o su perfil (de -Z a +Z), y lo que sube su base
            esperado = ADARVE * EMPALIZADA["tablero"] / EMPALIZADA["estacas"] if nombre.startswith("empalizada") else ADARVE
            if "quiebre" in nombre:
                adarve, ax0, ax1, tope = muro(ruta, esperado, (0.1, 0.15, 0.85, 0.9))
            else:
                adarve, ax0, ax1, tope, perfil, sube = escalonada(ruta, esperado)
            linea = cortes[nombre]["linea"]
        elif nombre.startswith(("empalizada", "muro", "puerta")):
            esperado = ADARVE * EMPALIZADA["tablero"] / EMPALIZADA["estacas"] if nombre.startswith("empalizada") else ADARVE
            adarve, ax0, ax1, tope = muro(ruta, esperado)
            if nombre.startswith("empalizada"):
                linea = cortes["empalizada"]["linea"]
            if nombre.startswith("puerta"):
                tipo = nombre.split("_")[1]
                hueco, hueco_alto = 0.5 * cortes[nombre]["puerta"], cortes[nombre]["alto_puerta"]
                hoja_x = cortes[f"hoja_{tipo}_izq"]["x"]
        elif nombre == "escalera_madera":
            perfil, ax0, ax1 = escalera(ruta)
            adarve = max(perfil)
        elif nombre == "torre_puerta":  # el paso y sus hojas; arriba no se camina
            hueco, hueco_alto, hoja_x = 0.5 * cortes[nombre]["puerta"], cortes[nombre]["alto_puerta"], cortes[nombre]["hoja_x"]
        elif nombre == "terraza_adobe":  # el medio ancho de su escalera, en hueco
            adarve, ax0, ax1, hueco, perfil = terraza_adobe(ruta)
        elif nombre.startswith("torre"):
            adarve, ax1 = terraza(ruta, redonda="redond" in nombre or nombre == "torre_piedra")
            ax0 = -ax1
            hoja_x, hueco_alto, medio = cortes[nombre]["hoja_x"], cortes[nombre]["alto_puerta"], cuerpo(ruta)
        if decir:
            print(f"{nombre}: {hi[2] - lo[2]:.2f} m de largo, {hi[1] - lo[1]:.2f} de alto, x de {lo[0]:+.2f} a {hi[0]:+.2f}; "
                  f"se camina a {adarve:.2f} m, x de {ax0:+.2f} a {ax1:+.2f}; afuera, {tope:.2f}"
                  + (f"; el hueco, {2 * hueco:.2f} x {hueco_alto:.2f} m" if hueco and nombre != "terraza_adobe" else "")
                  + (f"; la escalera, de {2 * hueco:.2f} m" if nombre == "terraza_adobe" else "")
                  + (f"; el cuerpo, {2 * medio:.2f} m; la puerta, de {hueco_alto:.2f} m en x = {hoja_x:+.2f}" if medio else ""))
        if decir and nombre in LADERAS:
            print(f"  {nombre}: su adarve, de {perfil[0]:.2f} a {perfil[-1]:.2f} m; su base sube {sube:.2f} m")
        datos.append((float(hi[2] - lo[2]), float(hi[1] - lo[1]), float(lo[0]), float(hi[0]), adarve, ax0, ax1, tope, linea,
                      hueco, hueco_alto, hoja_x, medio, perfil, sube))
    return datos


def texto(datos):
    def num(x):
        return f"{x:.2f}f"
    out = ["// Generado por tools/modelos/murallas.py: no editar a mano. Los modulos de las murallas (estructura.muralla.*),",
           "// medidos de su GLB: largo (Z), alto, lo que ocupa en X (adentro, afuera), lo que se camina arriba (su alto y de",
           "// donde a donde en X), lo mas alto de afuera, la linea de la muralla, el hueco de los portones (medio ancho y",
           "// alto; en las torres, el alto de su puerta) y donde van sus hojas (X), el medio lado del cuerpo de las torres",
           "// y el alto de los escalones de la escalera de -Z a +Z (MURALLA_MUESTRAS); en la terraza, el medio ancho de su",
           "// escalera (en el hueco) y el alto de lo que se pisa por su medio, de -X a +X; en las escalonadas y la empalizada",
           "// de ladera, su adarve de -Z a +Z; y lo que sube su base de -Z a +Z (las escalonadas).",
           "static const MurallaForma MURALLA_FORMAS[MURALLA_MODULOS] = {"]
    for nombre, (largo, alto, x0, x1, adarve, ax0, ax1, tope, linea, hueco, hueco_alto, hoja_x, medio, perfil, sube) in zip(MODULOS, datos):
        out.append(f'    {{ "estructura.muralla.{nombre}", ' + ", ".join(num(a) for a in (largo, alto, x0, x1, adarve, ax0, ax1, tope,
                                                                                         linea, hueco, hueco_alto, hoja_x, medio)) + ",")
        out.append("      { " + ", ".join(num(a) for a in perfil) + " }, " + num(sube) + " },")
    out.append("};")
    return "\n".join(out) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("que", nargs="?", choices=("cortar", "medidas"))
    ap.add_argument("--verificar", action="store_true", help="falla si src/sim/murallas.inc no es el que sale de los GLB")
    a = ap.parse_args()
    sys.path.insert(0, HERE)
    if a.que == "cortar":
        return cortar()
    if a.que == "medidas":
        return medidas()
    nuevo = texto(medir(decir=True))
    if a.verificar:
        viejo = open(SALIDA, encoding="utf-8").read() if os.path.exists(SALIDA) else ""
        if viejo != nuevo:
            raise SystemExit(f"{os.path.relpath(SALIDA, ROOT)} no es el que sale de los GLB: python3 tools/modelos/murallas.py")
        print("murallas.inc al dia")
        return 0
    open(SALIDA, "w", encoding="utf-8").write(nuevo)
    print(f"escrito {os.path.relpath(SALIDA, ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
