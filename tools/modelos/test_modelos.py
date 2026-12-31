#!/usr/bin/env python3
"""Pruebas de la tuberia de modelos (tools/modelos), sin GPU ni red: una fuente sintetica hace de
salida de TRELLIS.2 (una vasija densa con textura). Corre en el CI (con las dependencias de
requirements.txt) y a mano: python3 tools/modelos/test_modelos.py
"""
import itertools
import json
import os
import shutil
import struct
import sys
import tempfile
import traceback

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "assets"))
sys.path.insert(0, os.path.join(HERE, ".."))

import numpy as np  # noqa: E402
import trimesh  # noqa: E402
from PIL import Image  # noqa: E402

import animaciones  # noqa: E402
import fetch_pipeline_asset  # noqa: E402
import glb  # noqa: E402
import inventario  # noqa: E402
import lowres  # noqa: E402
import modelos  # noqa: E402

RED, CLAY, BLACK = (200, 30, 30), (176, 98, 60), (30, 24, 20)


def fuente_trellis(path):
    """Una vasija de revolucion como las de TRELLIS: densa, con textura, +Y arriba, de un metro, con
    una mancha roja hacia -Z (para ver el giro) y un pedacito suelto (el ruido de la generacion)."""
    prof = np.array([[0.0, 0.0], [0.30, 0.0], [0.42, 0.25], [0.40, 0.55], [0.22, 0.80], [0.18, 0.95], [0.24, 1.0], [0.0, 1.0]])
    jar = trimesh.creation.revolve(prof, sections=96).subdivide().subdivide()
    jar.apply_transform(trimesh.transformations.rotation_matrix(-np.pi / 2, [1, 0, 0]))
    v = jar.vertices
    u = (np.arctan2(v[:, 0], v[:, 2]) / (2 * np.pi)) % 1.0  # 0: hacia +Z; 0.5: hacia -Z
    tex = np.zeros((128, 256, 3), np.uint8)
    tex[:] = CLAY
    tex[40:52, :] = BLACK
    tex[60:100, 112:144] = RED
    mat = trimesh.visual.material.PBRMaterial(baseColorTexture=Image.fromarray(tex), baseColorFactor=[255, 255, 255, 255])
    jar.visual = trimesh.visual.TextureVisuals(uv=np.column_stack([u, v[:, 1]]), material=mat)
    crumb = trimesh.creation.icosphere(subdivisions=1, radius=0.01)
    crumb.apply_translation([0.8, 0.5, 0.0])
    trimesh.Scene([jar, crumb]).export(path)
    return len(jar.faces)


def faces_of(data):
    """(posiciones por cara, color por cara) de un GLB de lowres."""
    with tempfile.NamedTemporaryFile(suffix=".glb", delete=False) as f:
        f.write(data)
        name = f.name
    try:
        g = glb.Glb(name)
    finally:
        os.unlink(name)
    acc = g.json["accessors"]
    view = g.json["bufferViews"]

    def read(i, dtype, width):
        a, v = acc[i], view[acc[i]["bufferView"]]
        start = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(g.bin[start:start + v["byteLength"]], dtype=dtype).reshape(-1, width)

    attrs = g.json["meshes"][0]["primitives"][0]["attributes"]
    pos = read(attrs["POSITION"], "<f4", 3).reshape(-1, 3, 3)
    col = read(attrs["COLOR_0"], np.uint8, 4)[::3, :3].astype(np.float64)
    return g, pos, col


def test_convertir(tmp):
    src = os.path.join(tmp, "vasija.glb")
    n = fuente_trellis(src)
    data, inf = lowres.convertir(src, (0.35, 0.5, 0.35), 120, girar=90, colores=12, nombre="prueba")
    g, pos, col = faces_of(data)
    assert inf["tris_fuente"] > n * 0.99 and inf["tris"] <= 120 and g.triangulos() == inf["tris"], inf
    lo, hi = g.limites()
    assert abs((hi[1] - lo[1]) - 0.5) < 1e-3, "el alto del inventario manda (es su medida mas larga)"
    assert abs(lo[1]) < 1e-4 and abs(lo[0] + hi[0]) < 1e-3 and abs(lo[2] + hi[2]) < 1e-3, "origen en el centro de la base"
    assert hi[0] - lo[0] < 0.6 and hi[2] - lo[2] < 0.6, "el pedacito suelto no cuenta"
    assert {"POSITION", "NORMAL", "COLOR_0"} <= g.atributos() and not g.imagenes(), "facetado de colores, sin texturas"
    dark = col.sum(axis=1) < 120
    assert dark.any(), "la franja negra sobrevive al diezmado"
    # El giro: la mancha roja estaba hacia -Z; con 90 grados alrededor de +Y queda hacia -X. Es chica:
    # con 120 caras se pierde (cada cara toma un solo color, el que mas cubre); con 400, no.
    _, pos400, col400 = faces_of(lowres.convertir(src, (0.35, 0.5, 0.35), 400, girar=90, colores=12)[0])
    red = (col400[:, 0] > 2.5 * col400[:, 1]) & (col400[:, 0] > 100)  # el barro tambien es rojizo (176, 98, 60)
    assert red.any(), "la mancha roja"
    centers = pos400.mean(axis=1)
    assert centers[red, 0].mean() < -0.1 and abs(centers[red, 2].mean()) < 0.08, centers[red].mean(axis=0)
    # La paleta corta (antes de la luz) y la luz del sol: las caras de arriba, mas claras.
    assert inf["paleta"] <= 12, inf
    flat, _ = lowres.convertir(src, (0.35, 0.5, 0.35), 120, girar=90, colores=12, luz=False)
    _, _, col_flat = faces_of(flat)
    assert (col <= col_flat + 1).all() and (col < col_flat - 2).any(), "la luz horneada oscurece, no aclara"


def test_convertir_textura(tmp):
    """lowres --textura: el modelo bajo con su atlas (TEXCOORD_0) y una textura de a lo sumo el tamano pedido, horneada
    de la fuente (la franja negra y la mancha roja, en su lugar despues del giro), y la luz del sol en el color de sus
    vertices (lo de arriba, mas claro)."""
    import io
    src = os.path.join(tmp, "vasija_textura.glb")
    fuente_trellis(src)
    data, inf = lowres.convertir(src, (0.35, 0.5, 0.35), 400, girar=90, colores=12, nombre="prueba", textura=64)
    g, pos, col = faces_of(data)
    assert inf["textura"] == 64 and inf["tris"] <= 400 and g.triangulos() == inf["tris"], inf
    assert {"POSITION", "NORMAL", "TEXCOORD_0", "COLOR_0"} <= g.atributos(), g.atributos()
    imgs = g.imagenes()
    assert len(imgs) == 1 and imgs[0][1] <= 64 and imgs[0][2] <= 64, imgs
    acc, view = g.json["accessors"], g.json["bufferViews"]
    a = acc[g.json["meshes"][0]["primitives"][0]["attributes"]["TEXCOORD_0"]]
    v = view[a["bufferView"]]
    uv = np.frombuffer(g.bin[v["byteOffset"]:v["byteOffset"] + v["byteLength"]], "<f4").reshape(-1, 3, 2).mean(1)
    iv = view[g.json["images"][0]["bufferView"]]
    img = np.asarray(Image.open(io.BytesIO(g.bin[iv["byteOffset"]:iv["byteOffset"] + iv["byteLength"]])).convert("RGB"), float)
    h, w = img.shape[:2]
    tex = img[np.clip((uv[:, 1] * h).astype(int), 0, h - 1), np.clip((uv[:, 0] * w).astype(int), 0, w - 1)]
    assert (tex.sum(axis=1) < 150).any(), "la franja negra, en la textura"
    red = (tex[:, 0] > 2.5 * tex[:, 1]) & (tex[:, 0] > 100)
    centers = pos.mean(axis=1)
    assert red.any() and centers[red, 0].mean() < -0.1, "la mancha roja, hacia -X despues del giro"
    t = pos
    n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    assert col[n[:, 1] > 0.9].min() > 200 and col[n[:, 1] < -0.9].max() < 150, "la luz del sol, en el color de los vertices"
    for malo in (8, 300):
        try:
            lowres.convertir(src, (0.35, 0.5, 0.35), 400, textura=malo)
            raise AssertionError(f"textura={malo} tendria que fallar")
        except lowres.ConversionError:
            pass


def test_rotar_y_escala(tmp):
    # Una espada acostada a lo largo de X (como sale de una foto) que va de pie (el inventario: alto).
    blade = trimesh.creation.box(extents=[1.0, 0.04, 0.12])
    blade.visual.face_colors = [180, 180, 190, 255]
    src = os.path.join(tmp, "espada.glb")
    blade.export(src)
    data, inf = lowres.convertir(src, (0.07, 0.6, 0.03), 100, rotar=[("z", 90)])
    g, _, _ = faces_of(data)
    lo, hi = g.limites()
    assert abs((hi[1] - lo[1]) - 0.6) < 1e-3 and hi[0] - lo[0] < 0.05, (lo, hi)
    data, inf = lowres.convertir(src, (0.07, 0.6, 0.03), 100, rotar=[("z", 90)], escala=0.5, origen=(0.0, 0.1, 0.0))
    g, _, _ = faces_of(data)
    lo, hi = g.limites()
    assert abs((hi[1] - lo[1]) - 0.5) < 1e-3 and abs(lo[1] + 0.1) < 1e-3, "escala a mano y el agarre en el origen"
    assert modelos.parse_rotations("z:90, y:-45") == [("z", 90.0), ("y", -45.0)]
    assert modelos.parse_origin("0,0.1,0") == [0.0, 0.1, 0.0] and modelos.parse_origin("") is None


def test_check_model(tmp):
    it = {"id": "utileria.objeto.caldero", "tags": [], "tris_max": "80", "medidas_m": "0.6x0.5x0.6", "categoria": "utileria"}
    src = os.path.join(tmp, "vasija.glb")
    if not os.path.isfile(src):
        fuente_trellis(src)
    ok_path = os.path.join(tmp, "bien.glb")
    with open(ok_path, "wb") as f:
        f.write(lowres.convertir(src, (0.6, 0.5, 0.6), 80, girar=90)[0])
    errors, warnings = modelos.check_model(it, ok_path)
    assert not errors and not warnings, (errors, warnings)
    big = dict(it, tris_max="20")
    errors, _ = modelos.check_model(big, ok_path)
    assert errors and "tris_max" in errors[0], errors
    # Una textura grande (la de TRELLIS sin bajar) es un error; el modelo flotando, un aviso.
    box = trimesh.creation.box(extents=[0.6, 0.5, 0.6])
    box.apply_translation([0, 0.6, 0])
    img = Image.fromarray(np.zeros((512, 512, 3), np.uint8) + 120)
    box.visual = trimesh.visual.TextureVisuals(uv=np.random.default_rng(1).random((len(box.vertices), 2)),
                                               material=trimesh.visual.material.PBRMaterial(baseColorTexture=img))
    tex_path = os.path.join(tmp, "textura.glb")
    box.export(tex_path)
    errors, warnings = modelos.check_model(it, tex_path)
    assert any("512x512" in e for e in errors) and any("base" in w for w in warnings), (errors, warnings)


def test_cline(tmp):
    items, _ = inventario.load()
    assert fetch_pipeline_asset.resolve(items, "akinakes", "prop") == "arma.corta.akinakes"
    assert fetch_pipeline_asset.resolve(items, "lobo", "creature") == "animal.salvaje.lobo"
    assert fetch_pipeline_asset.resolve(items, "arma.corta.akinakes", "other") == "arma.corta.akinakes"
    try:
        fetch_pipeline_asset.resolve(items, "lobo", "other")
        raise AssertionError("'lobo' sin categoria es ambiguo")
    except SystemExit as e:
        assert "ambiguous" in str(e)


def test_traer(tmp):
    """traer en una copia del repositorio: el inventario, los documentos y el manifiesto."""
    root = os.path.join(tmp, "repo")
    items, _ = inventario.load()
    imported = [inventario.path_of(it) for it in items if it["estado"] != "pendiente"]  # sus GLB y sus .vox
    for rel in ["assets/inventario.tsv", "assets/animaciones.tsv", "docs/INVENTARIO.md"] + imported:
        if not os.path.isfile(os.path.join(inventario.ROOT, rel)):
            continue
        os.makedirs(os.path.dirname(os.path.join(root, rel)), exist_ok=True)
        shutil.copyfile(os.path.join(inventario.ROOT, rel), os.path.join(root, rel))
    saved = {}
    patches = [(inventario, "ROOT", root), (inventario, "TSV", os.path.join(root, "assets", "inventario.tsv")),
               (inventario, "DOC", os.path.join(root, "docs", "INVENTARIO.md")), (animaciones, "ROOT", root),
               (animaciones, "TSV", os.path.join(root, "assets", "animaciones.tsv")), (modelos, "ROOT", root),
               (modelos, "ARTE", os.path.join(root, "arte", "modelos")),
               (modelos, "FUENTES", os.path.join(root, "arte", "modelos", "fuentes")),
               (modelos, "PARA_RIGGEAR", os.path.join(root, "arte", "modelos", "para_riggear")),
               (modelos, "MANIFEST", os.path.join(root, "arte", "modelos", "models_manifest.json"))]
    for mod, name, value in patches:
        saved[(mod, name)] = getattr(mod, name)
        setattr(mod, name, value)
    try:
        src = os.path.join(tmp, "vasija.glb")
        if not os.path.isfile(src):
            fuente_trellis(src)
        quiet = lambda *_: None  # noqa: E731
        assert modelos.traer("utileria.objeto.yunque", archivo=src, girar=90, fuente="trellis2", log=quiet) == 0
        out = os.path.join(root, "assets", "models", "utileria", "objeto", "yunque.glb")
        assert os.path.isfile(out) and glb.Glb(out).triangulos() <= 80
        items, _ = inventario.load()
        assert modelos.find_item(items, "utileria.objeto.yunque")["estado"] == "importado"
        doc = open(os.path.join(root, "docs", "INVENTARIO.md"), encoding="utf-8").read()
        assert doc == inventario.render_doc(items) + "\n", "docs/INVENTARIO.md al dia"
        entry = modelos.load_manifest()["models"]["utileria.objeto.yunque"]
        assert entry["source"]["tool"] == "trellis2" and len(entry["source"]["sha256"]) == 64 and entry["params"]["girar"] == 90
        try:
            modelos.traer("utileria.objeto.yunque", archivo=src, log=quiet)
            raise AssertionError("sin --reemplazar no pisa un modelo")
        except SystemExit:
            pass
        # Un animal necesita esqueleto y clips: la version low-poly queda para riggear, sin entrar al juego.
        # Va con un animal que sigue sin modelo (la liebre lo tiene desde la v0.17.5).
        assert modelos.find_item(items, "animal.salvaje.antilope")["estado"] == "pendiente"
        assert modelos.traer("animal.salvaje.antilope", archivo=src, log=quiet) == 0
        assert os.path.isfile(os.path.join(root, "arte", "modelos", "para_riggear", "animal.salvaje.antilope.glb"))
        items, _ = inventario.load()
        assert modelos.find_item(items, "animal.salvaje.antilope")["estado"] == "pendiente"
        assert not os.path.isfile(os.path.join(root, "assets", "models", "animal", "salvaje", "antilope.glb"))
        errors, _ = inventario.validate(items)
        clips, _ = animaciones.load_clips()
        aerrors, _ = animaciones.validate(items, clips)
        assert not errors and not aerrors, errors + aerrors
    finally:
        for (mod, name), value in saved.items():
            setattr(mod, name, value)


def test_suave(tmp):
    """--suave (estilo PS2): vertices compartidos con indices, normales unitarias y el color por vertice; el
    mismo presupuesto, la base en el suelo y la mancha roja (hacia -Z en la fuente) hacia +X."""
    src = os.path.join(tmp, "vasija.glb")
    if not os.path.isfile(src):
        fuente_trellis(src)
    data, info = lowres.convertir(src, (0.6, 0.5, 0.6), 200, girar=90, colores=0, suave=True)
    assert info["suave"] and info["tris"] <= 200, info
    with tempfile.NamedTemporaryFile(suffix=".glb", delete=False) as f:
        f.write(data)
        name = f.name
    try:
        g = glb.Glb(name)
    finally:
        os.unlink(name)
    assert g.triangulos() == info["tris"]
    prim = g.json["meshes"][0]["primitives"][0]
    assert "indices" in prim and {"POSITION", "NORMAL", "COLOR_0"} <= set(prim["attributes"])
    acc, view = g.json["accessors"], g.json["bufferViews"]

    def read(i, dtype, width):
        a, v = acc[i], view[acc[i]["bufferView"]]
        start = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(g.bin[start:start + a["count"] * width * np.dtype(dtype).itemsize], dtype=dtype).reshape(-1, width)

    pos = read(prim["attributes"]["POSITION"], "<f4", 3)
    nor = read(prim["attributes"]["NORMAL"], "<f4", 3)
    col = read(prim["attributes"]["COLOR_0"], "u1", 4)[:, :3].astype(int)
    assert len(pos) < 3 * info["tris"]  # comparte vertices (el facetado repite tres por cara)
    assert np.allclose(np.linalg.norm(nor, axis=1), 1.0, atol=1e-3)
    assert abs(pos[:, 1].min()) < 1e-4 and abs(pos[:, 1].max() - 0.5) < 0.12  # la base en el suelo
    red = (col[:, 0] > col[:, 1] + 30) & (col[:, 0] > col[:, 2] + 30)
    assert red.any() and pos[red][:, 0].mean() > 0


def test_refs_anigen(tmp):
    """Las referencias de AniGen (preparar_refs_anigen.py), sin rembg: separar las tres vistas de una hoja, limpiar el
    recorte, elegir el fondo y componer el cuadrado con el fondo exacto."""
    import preparar_refs_anigen as pra

    # Una hoja de tres vistas en columnas, sobre un gris con viñeta: las cajas, en orden y cada una con su sujeto.
    h, w = 300, 900
    yy, xx = np.mgrid[0:h, 0:w]
    hoja = np.stack([170 + 20 * xx / w] * 3, axis=2).astype(np.float32)
    for k, cx in enumerate((150, 450, 750)):
        hoja[60:260, cx - 40 - 20 * k:cx + 40 + 20 * k] = (120, 70, 30)
    cajas = pra.recortes(hoja, "columnas")
    assert len(cajas) == 3
    for (x0, y0, x1, y1), cx in zip(cajas, (150, 450, 750)):
        assert x0 < cx - 60 and cx + 60 < x1 and y0 == 0 and y1 == h
    assert cajas[0][2] <= cajas[1][0] and cajas[1][2] <= cajas[2][0]  # no se pisan
    # En filas (las aves) y en paneles con líneas blancas (las personas).
    filas = np.transpose(hoja, (1, 0, 2)).copy()
    assert [c[1] < c[3] for c in pra.recortes(filas, "filas")] == [True] * 3
    paneles = hoja.copy()
    paneles[:, 299:302] = 250
    paneles[:, 599:602] = 250
    assert [(c[0], c[2]) for c in pra.recortes(paneles, "paneles")] == [(3, 296), (304, 596), (604, 897)]

    # Limpiar: se van las motas (un texto) y se rellena un hueco chico dentro del sujeto; los grandes quedan.
    alfa = np.zeros((200, 200), np.float32)
    alfa[40:180, 40:160] = 1.0
    alfa[5:9, 5:30] = 1.0          # un texto arriba
    alfa[100:103, 100:103] = 0.0   # una mancha blanca del pelaje
    alfa[60:160, 70:90] = 0.0      # el hueco entre las patas: abierto abajo, no se rellena
    alfa[160:180, 70:90] = 0.0
    limpio, toca, piezas = pra.limpiar(alfa)
    assert limpio[5:9, 5:30].max() == 0 and limpio[100:103, 100:103].min() == 1.0
    assert limpio[100:150, 75:85].max() == 0 and not toca and piezas == 1
    _, toca, _ = pra.limpiar(np.pad(np.ones((50, 50), np.float32), ((0, 0), (0, 20))))
    assert toca  # el sujeto toca el borde de su vista: avisa

    # El fondo: blanco a lo pardo, negro a lo blanco, verde a lo de dos tonos; los de la tabla, el suyo.
    def sujeto(*colores):
        c = np.zeros((10, 10 * len(colores), 3), np.float32)
        for i, col in enumerate(colores):
            c[:, i * 10:(i + 1) * 10] = col
        return c, np.ones(c.shape[:2], np.float32)

    assert pra.elegir_fondo(*sujeto((120, 80, 40)), "animal.salvaje.oso")[0] == pra.BLANCO
    assert pra.elegir_fondo(*sujeto((235, 232, 220)), "animal.ganado.oveja")[0] == pra.NEGRO
    assert pra.elegir_fondo(*sujeto((120, 120, 120), (40, 40, 40), (240, 240, 240)), "animal.salvaje.lobo")[0] == pra.VERDE
    assert pra.elegir_fondo(*sujeto((120, 80, 40)), "animal.salvaje.tigre")[0] == pra.VERDE

    # Componer: un cuadrado de 256 con el fondo exacto alrededor, el sujeto centrado y con margen; el chequeo lo pasa.
    color, a = sujeto((120, 80, 40), (60, 40, 20))
    a = np.pad(a, 5)
    color = np.pad(color, ((5, 5), (5, 5), (0, 0)), mode="edge")
    img = pra.componer(color, a, pra.VERDE, tam=256)
    assert img.shape == (256, 256, 3) and (img[0] == pra.VERDE).all() and (img[:, -1] == pra.VERDE).all()
    ruta = os.path.join(tmp, "unica_01.png")
    Image.fromarray(img).save(ruta)
    assert pra.revisar(ruta, pra.VERDE) == []
    assert pra.revisar(ruta, pra.BLANCO)  # con otro fondo, el chequeo falla


def test_refs_anigen_registro(tmp):
    """Las referencias de AniGen que están en el repo siguen bien: el archivo con su sha256, el fondo exacto, los
    márgenes y una sola pieza (lo mismo que preparar_refs_anigen.py --check)."""
    import preparar_refs_anigen as pra

    assert pra.chequear(pra.cargar_registro()) == 0


def colores_glb(data):
    """El COLOR_0 (RGB) de un GLB facetado de lowres.py, un color por vértice."""
    largo = struct.unpack_from("<I", data, 12)[0]
    doc = json.loads(data[20:20 + largo])
    acc = doc["accessors"][doc["meshes"][0]["primitives"][0]["attributes"]["COLOR_0"]]
    vista = doc["bufferViews"][acc["bufferView"]]
    return np.frombuffer(data[20 + largo + 8:], np.uint8, acc["count"] * 4, vista.get("byteOffset", 0)).reshape(-1, 4)[:, :3]


def test_adaptar_oga(tmp):
    """adaptar_oga: color por partes (la pieza chica, de hierro), luz horneada, la altura pedida con el origen
    en el centro de la base, y repetirlo da lo mismo."""
    import adaptar_oga
    cuerpo = trimesh.creation.icosphere(subdivisions=1, radius=1.0)
    aro = trimesh.creation.box(extents=(0.3, 0.3, 0.3))
    aro.apply_translation((3.0, 0.5, 0.0))
    pos = np.concatenate([cuerpo.vertices[cuerpo.faces], aro.vertices[aro.faces]]).reshape(-1, 3)
    normales = np.concatenate([cuerpo.face_normals, aro.face_normals])
    gris = np.full((len(pos), 3), 60)
    data = lowres._glb_bytes(pos, np.repeat(normales, 3, axis=0), gris, "prueba")
    salida, informe = adaptar_oga.adaptar(data, "madera_herrajes", alto=0.5)
    assert informe["partes"] == 2, informe
    nuevo, _ = adaptar_oga.leer_glb(salida)
    lo, hi = nuevo.min(axis=0), nuevo.max(axis=0)
    assert abs(hi[1] - lo[1] - 0.5) < 1e-5 and abs(lo[1]) < 1e-6, (lo, hi)
    assert abs(lo[0] + hi[0]) < 1e-5 and abs(lo[2] + hi[2]) < 1e-5, (lo, hi)
    col = colores_glb(salida).reshape(-1, 3, 3)[:, 0].astype(int)
    n = len(cuerpo.faces)
    madera, hierro = col[:n], col[n:]
    assert (madera[:, 0] - madera[:, 2]).min() > 30, madera[:3]  # parda, no gris
    assert np.abs(hierro[:, 0] - hierro[:, 2]).max() < 12 and hierro.max() < 90, hierro[:3]  # hierro
    arriba, abajo = normales[n:, 1].argmax(), normales[n:, 1].argmin()
    assert hierro[arriba].sum() > hierro[abajo].sum()  # la luz del sol, horneada
    assert adaptar_oga.adaptar(salida, "madera_herrajes", alto=0.5)[0] == salida


def test_animales(tmp):
    """animales.py: sin las piezas sueltas, el color desde una imagen con fondo de color, y el esqueleto de un
    cuadrupedo de cajas (cuatro patas, la cabeza adelante, la cola atras) con sus clips."""
    import animales
    import mcubes
    partes = [((0.0, 1.0, 0.0), (1.2, 0.5, 0.4)),    # el cuerpo
              ((0.85, 1.35, 0.0), (0.5, 0.25, 0.22)),  # el cuello y la cabeza, adelante (+X)
              ((-0.8, 1.05, 0.0), (0.45, 0.08, 0.08))]  # la cola
    for x in (0.45, -0.45):
        for z in (0.13, -0.13):
            partes.append(((x, 0.4, z), (0.12, 0.8, 0.12)))  # las patas
    # Una sola malla, cerrada y soldada (como las de Hunyuan3D): las cajas en una grilla, con marching cubes.
    paso = 0.04
    xs, ys, zs = (np.arange(a, b, paso) for a, b in ((-1.2, 1.3), (-0.1, 2.8), (-0.4, 0.4)))
    X, Y, Z = np.meshgrid(xs, ys, zs, indexing="ij")
    lleno = np.zeros(X.shape, bool)
    for (cx, cy, cz), (lx, ly, lz) in partes + [((0.0, 2.5, 0.0), (0.12, 0.12, 0.12))]:  # y una pieza suelta, arriba
        lleno |= (np.abs(X - cx) <= lx / 2) & (np.abs(Y - cy) <= ly / 2) & (np.abs(Z - cz) <= lz / 2)
    vv, ff = mcubes.marching_cubes(lleno.astype(float), 0.5)
    m = trimesh.Trimesh(vv * paso + [xs[0], ys[0], zs[0]], ff)
    v, f = np.asarray(m.vertices, float), np.asarray(m.faces, np.int64)
    v2, f2, _, quitadas = animales.limpiar(v, f, None)
    assert quitadas == 1 and v2[:, 1].max() < 2.0, (quitadas, v2[:, 1].max())
    # El color: un rectangulo rojo sobre fondo verde, que cubre la silueta de lado; nada del verde en el animal.
    img = np.zeros((200, 300, 3), np.uint8)
    img[:] = (90, 220, 120)
    img[40:180, 30:270] = RED
    ruta = os.path.join(tmp, "ref.png")
    Image.fromarray(img).save(ruta)
    col = animales.color_de_imagen(v2, ruta)
    assert np.abs(col - np.array(RED)).max() < 2, col[:3]
    # El esqueleto y los clips (las patas, unidas al cuerpo; las cajas, con el frente a +X, como despues de orientar).
    it = {"id": "animal.salvaje.puma", "tags": ["faccion:salvaje", "rig:cuadrupedo"], "medidas_m": "0.5x1.5x2.1",
          "tris_max": "400", "categoria": "animal"}
    datos, tris = animales.armar((v2, f2, np.full((len(v2), 3), 150.0)), it, log=lambda *a: None)
    assert tris <= 400, tris
    u = animales.armar.ultimo
    e, med = u["e"], u["m"]
    pie = {n: e.pos[e.i(n + "_punta")] for n in animales.PATAS}
    assert pie["di"][0] > 0 and pie["ti"][0] < 0 and pie["di"][2] < 0 and pie["dd"][2] > 0, pie
    assert e.pos[e.i("hocico")][0] > e.pos[e.i("pecho")][0] > e.pos[e.i("cadera")][0] > e.pos[e.i("cola_punta")][0]
    assert 0.6 < med["vientre"] < 1.0, med["vientre"]  # las patas, de 0.8 m en la caja (escaladas)
    n = struct.unpack_from("<I", datos, 12)[0]
    doc = json.loads(datos[20:20 + n])
    clips = {a["name"] for a in doc["animations"]}  # los del puma en assets/animaciones.tsv: caza, no pasta
    assert {"idle", "caminar", "trotar", "galopar", "atacar", "morir", "acechar", "comer_presa"} <= clips, clips
    assert "pastar" not in clips and "montado_idle" not in clips, clips
    assert len(doc["skins"][0]["joints"]) == len(e.nombres), len(doc["skins"][0]["joints"])


def test_animales_fantasma(tmp):
    """animales.en_voxeles: el volumen de una hoja de tres vistas con las patas de atras escalonadas trae dos columnas de
    cada lado (dos fantasma): quedan las de mas volumen; las de adelante, pegadas de un lado al otro, se separan."""
    import animales
    import mcubes
    partes = [((0.0, 1.0, 0.0), (1.2, 0.5, 0.4)), ((0.85, 1.35, 0.0), (0.5, 0.25, 0.22)),
              ((0.45, 0.4, 0.0), (0.12, 0.8, 0.38))]  # el cuerpo, la cabeza y las patas de adelante, pegadas
    for z in (0.13, -0.13):
        partes += [((-0.45, 0.4, z), (0.12, 0.8, 0.12)), ((-0.15, 0.4, z), (0.08, 0.8, 0.08))]  # la pata y la fantasma
    paso = 0.02
    xs, ys, zs = (np.arange(a, b, paso) for a, b in ((-0.8, 1.2), (-0.05, 1.6), (-0.3, 0.3)))
    X, Y, Z = np.meshgrid(xs, ys, zs, indexing="ij")
    lleno = np.zeros(X.shape, bool)
    for (cx, cy, cz), (lx, ly, lz) in partes:
        lleno |= (np.abs(X - cx) <= lx / 2) & (np.abs(Y - cy) <= ly / 2) & (np.abs(Z - cz) <= lz / 2)
    vv, ff = mcubes.marching_cubes(lleno.astype(float), 0.5)
    m = trimesh.Trimesh(vv * paso + [xs[0], ys[0], zs[0]], ff)
    v, f = np.asarray(m.vertices, float), np.asarray(m.faces, np.int64)
    v2, f2, col, fantasmas, separadas = animales.en_voxeles(v, f, np.full((len(f), 3), 150.0))
    assert fantasmas == 2 and separadas > 0 and len(col) == len(v2), (fantasmas, separadas)
    P = animales.muestras(v2, f2)
    sl = P[np.abs(P[:, 1] - 0.2) < 0.02]
    patas = sorted(round(float(sl[:, 0].min() + gx.mean() * 0.02), 1) for gx, _ in animales._componentes(sl, sl.min(0), 0.02))
    assert patas == [-0.5, -0.5, 0.4, 0.4] or patas == [-0.4, -0.4, 0.5, 0.5] or len(patas) == 4 and \
        all(abs(abs(x) - 0.45) < 0.08 for x in patas), patas


def test_capa_de_afuera(tmp):
    """Una cascara con grosor (como rigged-model.glb): una esfera hacia afuera y otra, 4 cm adentro, mirando al hueco.
    Quedan solo las caras de la de afuera; una esfera sola queda entera. Y un agujero chico, tapado con el sentido de
    sus vecinas."""
    import humanoide
    afuera = trimesh.creation.icosphere(subdivisions=3, radius=1.0)
    adentro = trimesh.creation.icosphere(subdivisions=3, radius=0.96)
    v = np.concatenate([afuera.vertices, adentro.vertices])
    f = np.concatenate([afuera.faces, adentro.faces[:, ::-1] + len(afuera.vertices)])
    m = lowres.capa_de_afuera(v, f)
    n = len(afuera.faces)
    assert m[:n].all() and not m[n:].any(), (m[:n].mean(), m[n:].mean())
    assert lowres.capa_de_afuera(afuera.vertices, afuera.faces).all()
    f2 = humanoide.tapar_agujeros(np.asarray(afuera.faces[1:], dtype=np.int64))
    e = np.concatenate([f2[:, [0, 1]], f2[:, [1, 2]], f2[:, [2, 0]]])
    dirigidas = set(map(tuple, e.tolist()))
    assert len(f2) == n and all((b, a) in dirigidas for a, b in e.tolist()), len(f2)


def test_tapar_rendijas(tmp):
    """Un tubo abierto (la cana de una bota) con un agujero chico en el costado: el agujero se tapa con el sentido de
    sus vecinas y las dos bocas, de contorno mas largo que el maximo, quedan abiertas."""
    import patron
    # 9 anillos de 16 vertices, de z = -0,2 a 0,2 m, sin tapas: dos bocas de 0,38 m de contorno
    a = np.linspace(0, 2 * np.pi, 16, endpoint=False)
    v = np.array([(0.06 * np.cos(t), 0.06 * np.sin(t), z) for z in np.linspace(-0.2, 0.2, 9) for t in a])
    f = []
    for r in range(8):
        for s in range(16):
            p, q, w, x = r * 16 + s, r * 16 + (s + 1) % 16, (r + 1) * 16 + (s + 1) % 16, (r + 1) * 16 + s
            f += [(p, q, w), (p, w, x)]
    f = np.array(f, np.int64)
    f = np.delete(f, [4 * 32 + 6, 4 * 32 + 7], axis=0)  # un agujero en el costado (un cuadrado: 0,15 m de contorno)
    v2, f2 = patron.tapar_rendijas(v, f, 0.3)
    e = np.concatenate([f2[:, [0, 1]], f2[:, [1, 2]], f2[:, [2, 0]]])
    dirigidas = set(map(tuple, e.tolist()))
    borde = [(p, q) for p, q in e.tolist() if (q, p) not in dirigidas]
    assert len(f2) == len(f) + 4 and len(v2) == len(v) + 1, (len(f2), len(f), len(v2))  # el abanico desde su centro
    assert len(borde) == 32 and all(abs(abs(v2[p, 2]) - 0.2) < 1e-9 for p, _ in borde), len(borde)  # solo las bocas
    repetidas = len(e) - len(dirigidas)  # una arista dos veces en el mismo sentido: una cara al reves
    assert repetidas == 0, repetidas
    # Una raja: una columna de cuatro cuadrados del costado del tubo entero (0,45 m de contorno, 2 cm de ancho medio).
    # Mas larga que el maximo: abierta, salvo que sea mas angosta que angosto (y entonces, un abanico de 10 caras).
    entero = []
    for r in range(8):
        for s in range(16):
            p, q, w, x = r * 16 + s, r * 16 + (s + 1) % 16, (r + 1) * 16 + (s + 1) % 16, (r + 1) * 16 + s
            entero += [(p, q, w), (p, w, x)]
    raja = np.delete(np.array(entero, np.int64), [r * 32 + 2 * 10 + k for r in range(1, 5) for k in (0, 1)], axis=0)
    assert len(patron.tapar_rendijas(v, raja, 0.3)[1]) == len(raja)
    assert len(patron.tapar_rendijas(v, raja, 0.3, angosto=0.03)[1]) == len(raja) + 10


def test_sanear(tmp):
    """Un tubo con una aleta (una cara chica de mas sobre una arista: tres caras en ella) y una cara dada vuelta:
    saneado, ninguna arista con mas de dos caras y todas las caras con el sentido de sus vecinas."""
    import patron
    a = np.linspace(0, 2 * np.pi, 12, endpoint=False)
    v = np.array([(0.06 * np.cos(t), 0.06 * np.sin(t), z) for z in np.linspace(0, 0.3, 4) for t in a])
    f = []
    for r in range(3):
        for s in range(12):
            p, q, w, x = r * 12 + s, r * 12 + (s + 1) % 12, (r + 1) * 12 + (s + 1) % 12, (r + 1) * 12 + s
            f += [(p, q, w), (p, w, x)]
    f = np.array(f, np.int64)
    n = len(f)
    v = np.concatenate([v, [[0.0, 0.0, 0.1]]])  # la aleta: hacia adentro, sobre la arista (0, 13)
    f = np.concatenate([f, [[0, 13, len(v) - 1]]])
    f[5] = f[5][[0, 2, 1]]  # una cara al reves
    v2, f2 = patron.sanear(v, f)
    e = np.concatenate([f2[:, [0, 1]], f2[:, [1, 2]], f2[:, [2, 0]]])
    _, cuantas = np.unique(np.sort(e, axis=1), axis=0, return_counts=True)
    assert len(f2) == n and cuantas.max() <= 2, (len(f2), cuantas.max())
    assert len(set(map(tuple, e.tolist()))) == len(e), "quedo una cara al reves"


def _casquete(radio, adentro=False, sub=3):
    """La mitad de arriba (y > 0) de una esfera: las normales afuera, o adentro (la cara de adentro de un casco)."""
    s = trimesh.creation.icosphere(subdivisions=sub, radius=radio)
    v, f = np.asarray(s.vertices, float), np.asarray(s.faces, np.int64)
    f = f[v[f][:, :, 1].mean(1) > 0]
    return v, (f[:, ::-1] if adentro else f)


def _juntar(*mallas):
    vs, fs, n = [], [], 0
    for v, f in mallas:
        vs.append(v)
        fs.append(f + n)
        n += len(v)
    return np.concatenate(vs), np.concatenate(fs)


def test_girar_casco(tmp):
    """Un casco simetrico de oreja a oreja (una caja con una visera adelante) girado 12 grados de mas: girar_casco
    encuentra la correccion y lo deja de frente a +X."""
    import patron
    caja = trimesh.creation.box(extents=(0.22, 0.2, 0.16))
    visera = trimesh.creation.box(extents=(0.04, 0.05, 0.04))
    visera.apply_translation((0.13, 0.0, 0.0))
    B, f = _juntar((np.asarray(caja.vertices, float), np.asarray(caja.faces)), (np.asarray(visera.vertices, float), np.asarray(visera.faces)))
    o = B @ patron.rot_y(90 + 12)  # lo que hace falta para que rot_y(90 + az + g) lo traiga, con az = 0 y g = 12
    R, g = patron.girar_casco(o, f, 0)
    assert abs(g - 12) < 0.6, g
    assert (o @ R.T)[len(caja.vertices):, 0].mean() > 0.1  # la visera, adelante (+X)


def test_cabeza_signo(tmp):
    """La distancia con signo a la piel de la cabeza (una esfera): negativa adentro y positiva afuera, con su modulo, y
    el mismo signo con caras dadas vuelta (los pliegues de las orejas miran adentro: el signo no sale de las normales)."""
    import patron
    s = trimesh.creation.icosphere(subdivisions=3, radius=0.1)
    c = np.array([0.0, 1.6, 0.0])
    v, f = np.asarray(s.vertices, float) + c, np.asarray(s.faces, np.int64)
    q = c + np.array([[0.05, 0, 0], [0.15, 0, 0], [0, 0.07, 0], [0, -0.13, 0.0]])
    for caras in (f, np.concatenate([f[:100, ::-1], f[100:]])):
        d, _ = patron.Cabeza(v, caras, c).distancia(q)
        assert np.allclose(d, [-0.05, 0.05, -0.03, 0.03], atol=0.004), d


def test_abertura(tmp):
    """El tope de la abertura de la cara: una cupula con una ventana adelante hasta 5 cm de alto (la nasal y las
    carrilleras no cuentan: abajo de la ventana no hay casco)."""
    import patron
    v, f = _casquete(0.12, sub=4)
    cen = v[f].mean(1)
    f = f[~((cen[:, 0] > 0) & (cen[:, 1] < 0.05) & (np.abs(cen[:, 2]) < 0.07))]
    b = patron.abertura(v, f, 0.0, 0.0, 0.03)
    assert b is not None and abs(b - 0.05) < 0.012, b
    cerrada = patron.abertura(*_casquete(0.12), 0.0, 0.0, 0.03)  # sin ventana: a lo sumo, el borde de abajo
    assert cerrada is None or cerrada < 0.01, cerrada


def test_forro(tmp):
    """Un casco hueco con la boca cerrada por un forro (una capa de 3 mm) echado 20 grados atras: forro_de lo encuentra
    y pendiente_forro mide cuanto sube la boca hacia adelante; sin el forro, ninguno de los dos."""
    import patron
    t = np.linspace(0, 2 * np.pi, 24, endpoint=False)
    anillo = np.column_stack([0.075 * np.cos(t), np.zeros(24), 0.075 * np.sin(t)])

    def disco(y, arriba):
        p = np.concatenate([[[0.0, 0, 0]], anillo]) @ patron.rot_z(20).T + [0, y, 0]
        fan = np.array([(0, 1 + (i + 1) % 24, 1 + i) if arriba else (0, 1 + i, 1 + (i + 1) % 24) for i in range(24)])
        return p, fan
    hueco = _juntar(_casquete(0.12), _casquete(0.1, adentro=True))
    v, f = _juntar(hueco, disco(0.02, False), disco(0.023, True))
    assert abs(patron.pendiente_forro(v, f) - 20) < 1.0, patron.pendiente_forro(v, f)
    en_forro = patron.forro_de(v, f)
    assert en_forro is not None and en_forro(np.array([[0.0, 0.03, 0.0]]))[0] and not en_forro(np.array([[0.0, 0.11, 0.0]]))[0]
    assert patron.pendiente_forro(*hueco) is None and patron.forro_de(*hueco) is None


def test_penetran(tmp):
    """Los vertices del craneo (arriba de la barbilla) a menos de la holgura de un casco (una cupula alrededor de una
    cabeza esferica de 10 cm): a 1 mm, todos los de arriba; a 5 mm, ninguno."""
    import patron
    s = trimesh.creation.icosphere(subdivisions=3, radius=0.1)
    c = np.array([0.0, 1.6, 0.0])
    cr = dict(centro=c, v=np.asarray(s.vertices, float) + c, f=np.asarray(s.faces, np.int64), barbilla=c[1] + 0.01)
    arriba = int((cr["v"][:, 1] > cr["barbilla"]).sum())
    assert patron.penetran(*_casquete(0.101, adentro=True, sub=4), cr) == arriba
    assert patron.penetran(*_casquete(0.105, adentro=True, sub=4), cr) == 0


def _cabeza(radios=(0.1, 0.1, 0.1), sub=3):
    """Una cabeza de prueba (un elipsoide en 1,6 m) con las medidas que usa el calce de los cascos (patron.craneo)."""
    import patron
    s = trimesh.creation.icosphere(subdivisions=sub, radius=1.0)
    c = np.array([0.0, 1.6, 0.0])
    v, f = np.asarray(s.vertices, float) * radios + c, np.asarray(s.faces, np.int64)
    return dict(id="prueba", centro=c, v=v, f=f, piel=patron.Cabeza(v, f, c), barbilla=c[1] - 0.6 * radios[1],
                cejas=c[1], alto=c[1] + radios[1], borde=c[1] + patron.BORDE_CEJAS, fondo=2 * radios[0], ancho=2 * radios[2])


def _cascara(r_afuera, r_adentro, sub=4):
    """Un casco de prueba: la mitad de arriba de una esfera hueca (la cara de afuera y la de adentro)."""
    return _juntar(_casquete(r_afuera, sub=sub), _casquete(r_adentro, adentro=True, sub=sub))


def test_asoman(tmp):
    """La piel de una cabeza esferica de 10 cm contra un casco hueco de 7 mm de grosor: dentro del hueco, no asoma; metida
    en el grosor (entre la cara de adentro y la de afuera), tampoco: no se ve; pasando la cara de afuera, si."""
    import patron
    cr = _cabeza()
    for (afuera, adentro), asoma in (((0.112, 0.105), False), ((0.102, 0.095), False), ((0.097, 0.09), True)):
        v, f = _cascara(afuera, adentro)
        n = patron.asoman(v + cr["centro"], f, cr)
        assert (n > 0) == asoma, (afuera, adentro, n)


def test_contacto(tmp):
    """Lo que la piel entra en el casco: con la cara de adentro a 9,5 cm de una cabeza de 10, 5 mm; afuera, nada."""
    import patron
    cr = _cabeza(sub=4)
    v, f = _cascara(0.102, 0.095)
    assert abs(patron.contacto(v + cr["centro"], f, cr) + 0.005) < 0.0012, patron.contacto(v + cr["centro"], f, cr)
    v, f = _cascara(0.112, 0.105)
    assert patron.contacto(v + cr["centro"], f, cr) > 0.003


def test_regla_casco(tmp):
    """La regla de los cascos colocados por el usuario con un casco redondo (una esfera hueca de 7 % de grosor, abierta
    abajo, con la ventana de la cara adelante, a +Z como en Props) en una cabeza ovalada (19 cm de fondo, 15 de ancho):
    el fondo se estira (la cabeza es mas honda que ancha), queda apoyado (la piel entra lo que deja CONTACTO_CASCO), la
    cabeza no asoma y el borde de la ventana va BORDE_CEJAS sobre las cejas."""
    import patron
    cr = _cabeza((0.095, 0.09, 0.075), sub=4)
    s = trimesh.creation.icosphere(subdivisions=4, radius=1.0)
    v1, f1 = np.asarray(s.vertices, float), np.asarray(s.faces, np.int64)
    v, f = _juntar((v1 * 0.5, f1), (v1 * 0.465, f1[:, ::-1]))  # en otras unidades, como sale de la reconstruccion
    cen = v[f].mean(1) / 0.5
    ventana = (cen[:, 2] > 0) & (cen[:, 1] < 0.1) & (np.abs(cen[:, 0]) < 0.45)
    o, f = v, f[(cen[:, 1] > -0.45) & ~ventana]
    M, info = patron.calzar_casco(o, f, {"id": "prueba", "az": 0}, cr)
    w = patron.aplicar(M, o)
    assert info["estirado"] > 1.1, info["estirado"]
    d = patron.contacto(w, f, cr)
    assert -patron.CONTACTO_CASCO - 0.0005 <= d <= -patron.CONTACTO_CASCO + 0.0025, d
    assert patron.asoman(w, f, cr) == 0
    b = patron.abertura(w, f, cr["centro"][0], cr["centro"][2], patron.OJOS)
    assert b is not None and abs(b - cr["borde"]) < 0.004, (b, cr["borde"])


def test_glb_mallas(tmp):
    """Los cascos colocados se guardan como mallas sueltas con su nombre y se leen igual."""
    import patron
    a, b = _casquete(0.1), _casquete(0.2, sub=2)
    ruta = os.path.join(tmp, "colocados.glb")
    open(ruta, "wb").write(patron.glb_mallas([("ref_02:casco", *a), ("ref_03:otro", *b)], "prueba"))
    leidas = patron.mallas(ruta)
    assert [n for n, _, _ in leidas] == ["ref_02:casco", "ref_03:otro"]
    for (_, v, f), (va, fa) in zip(leidas, (a, b)):
        assert np.allclose(v, va, atol=1e-6) and np.array_equal(f, fa)


def _cuadrupedo(patas, paso=0.04):
    """Un cuadrupedo de cajas en una sola malla cerrada (como las de Hunyuan3D), de frente a +X: el cuerpo, la cabeza y
    la cola, con las patas (x, z) dadas."""
    import mcubes
    partes = [((0.0, 1.0, 0.0), (1.2, 0.5, 0.4)), ((0.85, 1.35, 0.0), (0.5, 0.25, 0.22)), ((-0.8, 1.05, 0.0), (0.45, 0.08, 0.08))]
    partes += [((x, 0.4, z), (0.12, 0.8, 0.12)) for x, z in patas]
    xs, ys, zs = (np.arange(a, b, paso) for a, b in ((-1.2, 1.3), (-0.1, 1.8), (-0.4, 0.4)))
    X, Y, Z = np.meshgrid(xs, ys, zs, indexing="ij")
    lleno = np.zeros(X.shape, bool)
    for (cx, cy, cz), (lx, ly, lz) in partes:
        lleno |= (np.abs(X - cx) <= lx / 2) & (np.abs(Y - cy) <= ly / 2) & (np.abs(Z - cz) <= lz / 2)
    vv, ff = mcubes.marching_cubes(lleno.astype(float), 0.5)
    m = trimesh.Trimesh(vv * paso + [xs[0], ys[0], zs[0]], ff)
    v = np.asarray(m.vertices, float)
    return v - [0.0, v[:, 1].min(), 0.0], np.asarray(m.faces, np.int64)


def test_medir_paso(tmp):
    """animales.medir con las patas en un paso (las de adelante y las de atras escalonadas, como el burro de referencia de
    Better animals): las dos de mas adelante son las delanteras, y de cada par, la de -Z es la izquierda."""
    import animales
    v, f = _cuadrupedo([(0.55, -0.13), (0.22, 0.13), (-0.25, -0.13), (-0.55, 0.13)])
    m = animales.medir(animales.muestras(v, f))
    pie = {n: m["ejes"][n][0] for n in animales.PATAS}
    assert pie["di"][0] > 0.4 and pie["dd"][0] > 0.1 and pie["ti"][0] < -0.1 and pie["td"][0] < -0.4, pie
    assert pie["di"][2] < 0 < pie["dd"][2] and pie["ti"][2] < 0 < pie["td"][2], pie


def test_rigs_cuaterniones(tmp):
    """rigs.py: el giro de un eje (q_eje), el de vuelta y adelante entre cuaternion y matriz, y nlerp en sus extremos."""
    import rigs
    q = rigs.q_eje(np.array([[0.0, 0.0, 1.0]]), np.array([90.0]))[0]
    assert np.allclose(rigs.q_a_m(q) @ [1.0, 0.0, 0.0], [0.0, 1.0, 0.0], atol=1e-9)  # +X a +Y, alrededor de +Z
    r = rigs.qmul(q, rigs.q_eje(np.array([[1.0, 0.0, 0.0]]), np.array([35.0]))[0])
    assert np.allclose(np.abs(rigs.m_a_q(rigs.q_a_m(r)) @ r), 1.0, atol=1e-9)
    a, b = np.array([[0.0, 0.0, 0.0, 1.0]]), q[None]
    assert np.allclose(rigs.nlerp(a, b, 0.0), a) and np.allclose(rigs.nlerp(a, b, 1.0), b)


def _rig_de_prueba():
    """Un rig de caballo minimo (rigs.Rig): la cadera, el tronco, la base del cuello con el omoplato, el cuello y la
    cabeza; un clip de dos cuadros con la base del cuello girada 30 grados."""
    import rigs
    r = rigs.Rig()
    r.nombres = ["root", "hips", "spine_3", "spine_4", "front_scapula_l", "spine_5", "spine_6", "head", "nose", "mouth_tip"]
    r.padres = np.array([-1, 0, 1, 2, 3, 3, 5, 6, 7, 8])
    pos = [(0, 0, 0), (-0.5, 1.0, 0), (0.3, 1.0, 0), (0.4, 1.1, 0), (0.35, 1.0, -0.1), (0.6, 1.3, 0), (0.8, 1.45, 0),
           (1.0, 1.5, 0), (1.3, 1.3, 0), (1.35, 1.25, 0)]
    r.bind = np.tile(np.eye(4), (len(pos), 1, 1))
    r.bind[:, :3, 3] = pos
    r.cadera = 1
    L = rigs.local_de(r.bind, r.padres)
    R = np.tile([0.0, 0.0, 0.0, 1.0], (2, len(pos), 1))
    R[1, 3] = rigs.q_eje(np.array([[0.0, 0.0, 1.0]]), np.array([-30.0]))[0]
    r.clips = {"Idle": {"t": np.array([0.0, 0.5]), "R": R, "T": np.tile(L[1][:3, 3], (2, 1))}}
    return r


def test_rigs_hombros_y_asiento(tmp):
    """rigs.hombros_al_tronco: el omoplato pasa a colgar del tronco con la misma orientacion en el mundo en cada cuadro;
    con_asiento: el hueso asiento, hijo del hueso del tronco mas cercano, quieto en su padre y donde se pidio."""
    import rigs
    r = _rig_de_prueba()
    c = r.clips["Idle"]
    W0 = rigs.fk(rigs.local_de(r.bind, r.padres), c["R"], c["T"], r.padres, r.cadera)
    rigs.hombros_al_tronco(r)
    k = r.nombres.index("front_scapula_l")
    assert r.nombres[r.padres[k]] == "spine_3", r.padres
    W1 = rigs.fk(rigs.local_de(r.bind, r.padres), c["R"], c["T"], r.padres, r.cadera)
    assert np.allclose(W0[:, k, :3, :3], W1[:, k, :3, :3], atol=1e-9)
    clips = {"idle": (c["t"], c["R"], c["T"])}
    B, nombres, padres, clips = rigs.con_asiento(r.bind, list(r.nombres), r.padres, clips, np.array([0.25, 1.4, 0.0]))
    j = nombres.index("asiento")
    assert nombres[padres[j]] == "spine_3" and clips["idle"][1].shape[1] == len(nombres), (nombres[padres[j]], clips["idle"][1].shape)
    W = rigs.fk(rigs.local_de(B, padres), clips["idle"][1], clips["idle"][2], padres, r.cadera)
    assert np.allclose(W[:, j, :3, 3], [0.25, 1.4, 0.0], atol=1e-9)


def test_rigs_cabeza_al_suelo(tmp):
    """rigs.cabeza_al_suelo: el cuello baja (giro negativo, hasta su tope) y la boca queda mucho mas abajo, sin mover
    el omoplato (colgado del tronco) ni la cadera."""
    import rigs
    r = rigs.hombros_al_tronco(_rig_de_prueba())
    c = r.clips["Idle"]
    R = np.tile(c["R"][:1], (2, 1, 1))  # quieto: el reposo
    clip, g = rigs.cabeza_al_suelo((c["t"], R, c["T"]), r.bind, r.nombres, r.padres, r.cadera)
    # El tope: el cuello (de su base a la nuca, que en reposo sube 33.7 grados) hasta 70 bajo la horizontal.
    assert -103.7 - 1e-6 <= g < -20.0, g
    L = rigs.local_de(r.bind, r.padres)
    antes, despues = rigs.fk(L, R, c["T"], r.padres, r.cadera), rigs.fk(L, clip[1], clip[2], r.padres, r.cadera)
    boca, omoplato = r.nombres.index("mouth_tip"), r.nombres.index("front_scapula_l")
    assert despues[:, boca, 1, 3].max() < 0.6 * antes[:, boca, 1, 3].min(), (antes[:, boca, 1, 3], despues[:, boca, 1, 3])
    assert np.allclose(antes[:, omoplato], despues[:, omoplato], atol=1e-9)


def test_rigs_suavizar_pesos(tmp):
    """rigs.suavizar_pesos: en una tira de triangulos que pasa de golpe de un hueso al otro, el paso se reparte en
    varios vertices, y los pesos de cada uno siguen sumando 1."""
    import rigs
    n = 20
    v = np.array([[i * 0.1, y, 0.0] for i in range(n) for y in (0.0, 0.1)])
    f = np.array([[2 * i, 2 * i + 2, 2 * i + 1] for i in range(n - 1)] + [[2 * i + 1, 2 * i + 2, 2 * i + 3] for i in range(n - 1)])
    juntas = np.zeros((2 * n, 4), np.int64)
    juntas[2 * (n // 2):, 0] = 1
    pesos = np.zeros((2 * n, 4))
    pesos[:, 0] = 1.0
    j2, p2 = rigs.suavizar_pesos(juntas, pesos, f, 2)
    assert np.allclose(p2.sum(axis=1), 1.0)
    w1 = np.array([p2[i][j2[i] == 1].sum() for i in range(2 * n)])
    mezclados = ((w1 > 0.05) & (w1 < 0.95)).sum()
    assert mezclados >= 4 and w1[0] < 0.05 and w1[-1] > 0.95, w1


def test_jinete(tmp):
    """jinete.py (con la referencia del usuario guardada en arte/fuentes/patron/jinete.glb): el asiento de la silla
    entre las patas y sobre el lomo, como en la referencia; los estribos bajo la pelvis y a los costados; la silla, con
    su origen en la base y el asiento adentro."""
    import inventario
    import jinete
    med = jinete.medido()
    assert 0.55 < med["parte"] < 0.75 and 0.08 < med["sobre_lomo"] < 0.25, (med["parte"], med["sobre_lomo"])
    assert 0.45 < med["estribo_abajo"] < 0.7 and 0.2 < med["estribo_lado"] < 0.35, (med["estribo_abajo"], med["estribo_lado"])
    v, f = _cuadrupedo([(0.45, -0.13), (0.45, 0.13), (-0.45, -0.13), (-0.45, 0.13)])
    asiento = jinete.asiento_de(v, f)
    assert 0.05 < asiento[0] < 0.4 and asiento[1] > 1.25 + med["sobre_lomo"], asiento  # el lomo de las cajas, a 1.25 m
    adelante, arriba, costado = jinete.estribos_del_jinete()
    assert arriba < -0.5 and abs(adelante) < 0.3 and 0.2 < costado < 0.35, (adelante, arriba, costado)
    items, _ = inventario.load()
    it = {i["id"]: i for i in items}[jinete.SILLA]
    datos, en_silla, caja, n = jinete.silla(it)
    assert n <= int(it["tris_max"]), n
    largo = float(caja.split("x")[2])
    assert 0.0 < en_silla[1] < float(caja.split("x")[1]) and abs(en_silla[0]) < 0.5 * largo, (en_silla, caja)


def test_personajes_mascara(tmp):
    """El croma menta (no solo el verde puro) queda afuera, con su degrade; la ropa verde dentro de la silueta, adentro."""
    import personajes
    a = np.zeros((160, 280, 3), np.uint8)
    a[:] = (93, 239, 153)
    a[:, :, 1] = 239 - np.arange(280)[None, :] // 20
    a[20:150, 120:160] = (120, 80, 50)  # el cuerpo
    a[40:50, 60:220] = (120, 80, 50)  # los brazos en T
    a[70:100, 130:150] = (60, 140, 70)  # una faja verde
    m = personajes.mascara(Image.fromarray(a))
    assert m[75, 140], "la ropa verde dentro de la silueta es de la persona"
    assert not m[5, 5] and not m[150, 30] and not m[100, 270], "el fondo menta no"
    assert abs(int(m.sum()) - (130 * 40 + 10 * 160 - 10 * 40)) < 200, int(m.sum())


def test_personajes_uno_a_uno(tmp):
    """Cada imagen, de a lo sumo una malla: la que gana en dos mallas va a la que mejor calza, y la otra toma la que
    sigue. Y la numeracion de la ficha: 67 personas, cada una con su archivo."""
    import personajes
    puntos = {(1, "x"): 0.90, (1, "y"): 0.80, (2, "x"): 0.95, (2, "y"): 0.70}
    assert personajes.uno_a_uno(puntos, [1, 2], ["x", "y"]) == {1: "y", 2: "x"}
    num = personajes.numeracion()
    assert [n for n, _, _ in num] == list(range(1, 68))
    assert len({(c, a) for _, c, a in num}) == 67
    por_num = {n: (c, a) for n, c, a in num}
    assert por_num[40] == ("27_11", "white_mesh.glb") and por_num[41] == ("28_11", "hy3d-model.glb")
    assert por_num[63] == ("28_11", "hy3d-model(22).glb") and por_num[67] == ("282_11", "hy3d-model(3).glb")


def test_personajes_atlas(tmp):
    """El atlas de la gente (tools/modelos/personajes.py): cada cara con su lugar en la textura, sin pisarse con otra ni
    las cartas entre ellas, y el atlas aprovechado. Un torso (una capsula parada) y un brazo (un cilindro acostado)."""
    import personajes
    import trimesh
    torso = trimesh.creation.capsule(height=0.8, radius=0.2, count=[24, 12])
    torso.apply_transform(trimesh.transformations.rotation_matrix(-np.pi / 2, [1, 0, 0]))
    brazo = trimesh.creation.cylinder(radius=0.06, height=0.5, sections=14)
    brazo.apply_transform(trimesh.transformations.rotation_matrix(np.pi / 2, [0, 1, 0]))
    brazo.apply_translation([0.5, 0.3, 0.0])
    v = np.vstack([torso.vertices, brazo.vertices])
    f = np.vstack([torso.faces, brazo.faces + len(torso.vertices)]).astype(np.int64)
    reg = np.r_[np.ones(len(torso.faces), np.int64), np.full(len(brazo.faces), 2, np.int64)]
    arriba = np.array([0.0, 1.0, 0.0])
    marcos = [(np.zeros(3), arriba), (np.zeros(3), arriba), (np.array([0.25, 0.3, 0.0]), np.array([1.0, 0.0, 0.0]))]
    marcos += [(np.zeros(3), -arriba)] * 3
    orig, uv, fn, carta, cajas = personajes.atlas(v, f, reg, marcos)
    assert uv.min() >= 0.0 and uv.max() <= 1.0
    assert np.array_equal(orig[fn], f), "cada vertice nuevo es el de su cara"
    tam = personajes.TEX
    cuenta = np.zeros((tam, tam), np.int64)
    for _, fil, col, *_ in personajes.triangulos(uv[fn] * tam, tam, tam, estricto=True):
        cuenta[fil, col] += 1
    assert (cuenta > 1).sum() <= 0.005 * (cuenta > 0).sum(), "las caras no se pisan: %d" % (cuenta > 1).sum()
    assert (cuenta > 0).mean() > 0.25, "el atlas aprovechado: %.2f" % (cuenta > 0).mean()
    huellas = np.zeros((tam, tam), np.int64)
    for x0, y0, h in cajas:
        huellas[y0:y0 + h.shape[0], x0:x0 + h.shape[1]] += h
    assert huellas.max() <= 1, "las cartas no se pisan"
    assert len(cajas) <= 16, "pocas cartas: el cilindro de cada region, en frente y espalda, y sus tapas (%d)" % len(cajas)


def test_personajes_membranas(tmp):
    """Las membranas de Hunyuan3D (tools/modelos/personajes.py): un triangulo largo y fino de la punta del brazo a la
    cadera es una, y tambien una aguja entre caras grandes (la de la mano al muslo del #32) y una de un brazo al otro
    (#60); las caras grandes y parejas de un manto o de la manga al manto, no."""
    import personajes

    def rejilla(x0, x1, y0, y1, nx, ny, base):
        xs, ys = np.meshgrid(np.linspace(x0, x1, nx + 1), np.linspace(y0, y1, ny + 1))
        v = np.column_stack([xs.ravel(), ys.ravel(), np.zeros(xs.size)])
        q = (np.arange(ny)[:, None] * (nx + 1) + np.arange(nx)[None, :]).ravel()
        f = np.r_[np.column_stack([q, q + 1, q + nx + 2]), np.column_stack([q, q + nx + 2, q + nx + 1])]
        return v, f + base

    vt, ft = rejilla(-0.15, 0.15, 0.9, 1.5, 6, 12, 0)  # el torso, de a 5 cm
    va, fa = rejilla(0.2, 0.8, 1.37, 1.43, 12, 2, len(vt))  # el brazo
    vm, fm = rejilla(-0.3, 0.3, 0.1, 0.9, 2, 2, len(vt) + len(va))  # un manto de caras grandes
    v = np.vstack([vt, va, vm])
    punta = len(vt) + 12  # la punta del brazo, abajo
    cadera = 0  # la esquina de abajo del torso
    f = np.vstack([ft, fa, fm, [[punta, punta + 13, cadera]]])
    PT = np.array([[0.0, 0.9, 0.0], [0.2, 1.4, 0.0]])
    web = personajes.membranas(v, f, PT, {"pelvis": 0, "upperarm_l": 1}, 1.7)
    assert [c for c, _ in web] == [len(f) - 1], web
    assert web[0][1] in (punta, punta + 13), "su vertice del brazo, el de la punta"
    # La aguja: de la manga (un cuadro de 40 cm) a la esquina del manto y a un vertice a 7 mm de ella. Ninguno de los
    # tres tiene caras chicas, asi que no es seis veces mas larga que las suyas; pero su alto es una decima de su largo.
    vs, fs = rejilla(0.4, 0.8, 1.0, 1.4, 1, 1, len(v))
    v2 = np.vstack([v, vs, [[0.3, 0.107, 0.0]], [[-0.7, 1.4, 0.0]]])
    mano, esquina, roce, otro = len(v) + 1, len(vt) + len(va) + 2, len(v2) - 2, len(v2) - 1
    # Y la de un brazo al otro (las de #60): todos sus vertices son de brazo, pero de los dos lados.
    f2 = np.vstack([ft, fa, fm, fs, [[mano, esquina, roce]], [[len(v), mano, esquina]], [[punta, punta + 13, otro]]])
    web = personajes.membranas(v2, f2, PT, {"pelvis": 0, "upperarm_l": 1}, 1.7)
    assert [(c, b) for c, b in web] == [(len(f2) - 3, mano), (len(f2) - 1, punta)], web


def test_personajes_espaldas(tmp):
    """Las espaldas de la hoja del usuario (tools/modelos/personajes.py): las celdas de la hoja en orden, la persona sin
    el naranja del fondo (tampoco el encerrado entre un manto y el cuerpo, ni su sombra) y con su caftan carmin, los
    hitos de una silueta en pose T y los colores de la espalda con los tonos de los de frente."""
    import personajes
    naranja, oscuro, gris = (245, 78, 32), (24, 24, 28), (110, 104, 96)
    # Una hoja de 2 x 3 celdas: el rotulo oscuro arriba y una persona gris sobre naranja.
    hoja = np.zeros((2 * 90, 3 * 120, 3), np.uint8)
    hoja[:] = oscuro
    for f in range(2):
        for c in range(3):
            y0, x0 = f * 90 + 12, c * 120 + 4
            hoja[y0:y0 + 74, x0:x0 + 112] = naranja
            hoja[y0 + 20:y0 + 60, x0 + 50:x0 + 62] = gris
    cajas = personajes.celdas(hoja)
    assert len(cajas) == 6, cajas
    assert cajas[1][0] > cajas[0][0] and cajas[3][1] > cajas[0][1], "de izquierda a derecha y de arriba abajo"
    # Una persona en pose T con un caftan carmin y un manto que cuelga del brazo y se cierra con el cuerpo: el hueco entre
    # los dos es fondo encerrado, con una sombra.
    s = np.zeros((140, 160), bool)
    s[10:30, 72:88] = s[30:90, 60:100] = s[34:44, 20:140] = s[90:135, 62:76] = s[90:135, 84:98] = True
    celda = np.zeros((140, 160, 3), np.uint8)
    celda[:] = naranja
    celda[s] = gris
    celda[30:90, 60:100] = (150, 32, 34)
    celda[44:80, 40:46] = celda[78:82, 40:60] = gris
    celda[60:66, 46:60] = (196, 76, 36)
    m = personajes.mascara_espalda(celda)
    assert m[60, 80] and m[20, 80] and m[38, 30] and m[120, 68], "la persona, con su caftan carmin"
    assert not m[50, 52] and not m[63, 52] and not m[5, 5], "sin el naranja encerrado, ni su sombra, ni el fondo"
    # Los hitos: la coronilla, el borde de arriba y de abajo de los brazos y los pies; las puntas, los costados del torso
    # y el eje; el borde de arriba de los brazos, solo fuera del torso.
    filas, cols, brazo = personajes.hitos(s)
    assert filas.tolist() == [10, 34, 44, 135], filas
    assert cols.tolist() == [20, 60, 79, 100, 140], cols
    assert brazo[30] == 34 and brazo[120] == 34 and np.isnan(brazo[80])
    # Los colores de la espalda, con la mediana de los de frente y su propio contraste.
    rng = np.random.default_rng(1)
    c, r = rng.normal(150.0, 10.0, (500, 3)), rng.normal(70.0, 20.0, (400, 3))
    g = personajes.igualar(c, r)
    assert np.allclose(np.median(g, 0), np.median(r, 0), atol=0.5)
    assert np.allclose(g - g.mean(0), c - c.mean(0)), "el dibujo de la espalda queda"
    # Y con el matiz de la paleta del frente: un blanco con el reflejo naranja de la hoja, hacia el blanco; un cuero
    # rojizo, hacia el cuero. La luz de cada uno queda (un pliegue en sombra sigue en sombra).
    ref = np.r_[np.full((200, 3), 230.0), np.tile([[120.0, 80.0, 50.0]], (200, 1))]
    x = np.array([[240.0, 200.0, 170.0], [150.0, 70.0, 40.0]])
    a = personajes.acercar(x, ref, np.random.default_rng(2), k=2)
    gris = personajes.GRIS
    assert np.allclose(a @ gris, x @ gris), "la luz queda"

    def croma(y):
        return y - (y @ gris)[:, None]

    destino = np.array([[230.0, 230.0, 230.0], [120.0, 80.0, 50.0]])
    assert np.allclose(croma(a), croma(x) + personajes.ACERCAR * (croma(destino) - croma(x))), a


def test_personajes_pintada(tmp):
    """La pintada de Hunyuan3D-2 Paint (tools/modelos/personajes.py): la misma malla (dos cajas, sin simetrias), centrada,
    escalada y con los ejes cambiados, con un color por cara en su textura, guardada en GLB y leida de vuelta. El calce
    encuentra la transformacion, y un punto de cada cara toma el color de la suya."""
    import personajes
    me = trimesh.util.concatenate([trimesh.creation.box((0.4, 1.7, 0.25)), trimesh.creation.box(
        (0.15, 0.3, 0.2), trimesh.transformations.translation_matrix((0.3, 0.5, 0.1)))])
    me.unmerge_vertices()
    v, f = np.asarray(me.vertices, float).copy(), np.asarray(me.faces)
    lado = 8  # una celda de 8 x 8 texeles por cara, en una grilla de 8 x 8 celdas
    tex = np.zeros((8 * lado, 8 * lado, 3), np.uint8)
    colores = np.random.default_rng(3).integers(0, 256, (len(f), 3))
    uv = np.zeros((len(v), 2))
    for i, cara in enumerate(f):
        cx, cy = i % 8, i // 8
        tex[cy * lado:(cy + 1) * lado, cx * lado:(cx + 1) * lado] = colores[i]
        u0, v0 = (cx + 0.2) / 8, 1.0 - (cy + 0.8) / 8  # la UV, con el origen abajo
        uv[cara] = [[u0, v0], [u0 + 0.6 / 8, v0], [u0, v0 + 0.6 / 8]]
    R = np.array([[0.0, 0.0, -1.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]])
    P = (v @ R.T) * 0.6 + np.array([0.1, -0.2, 0.05])
    carpeta = os.path.join(tmp, "pintadas")
    os.makedirs(carpeta, exist_ok=True)
    trimesh.Trimesh(P, f, process=False, visual=trimesh.visual.TextureVisuals(uv=uv, image=Image.fromarray(tex))).export(
        os.path.join(carpeta, "p07.glb"))
    assert personajes.leer_pintada(8, carpeta) is None
    P2, F2, UV2, T2 = personajes.leer_pintada(7, carpeta)
    R2, s, t, d = personajes.calce_pintada(v, P2)
    assert np.allclose(R2, R) and abs(s - 0.6) < 1e-5 and d < 1e-5, (R2, s, d)
    c = personajes.color_pintado(P2, F2, UV2, T2, (v[f].mean(1) @ R2.T) * s + t)
    assert np.abs(c - colores).max() <= 1, np.abs(c - colores).max(axis=1)


def test_personajes_visto_pintada(tmp):
    """Lo que ven las seis vistas de la pintada (personajes.visto_pintada, las de Hunyuan3D-2 Paint: a lo largo de los
    ejes): una caja dentro de otra (el cuerpo bajo un manto) no se ve desde ningun lado, y la de afuera, toda; la de
    afuera con la normal hacia adentro, no. Un punto se ve si mira a la vista a menos de 75 grados: el del medio de la
    tapa de adelante, con la normal casi de costado (a 76 grados de la de adelante), no; casi de frente (a 76 de la del
    costado), si."""
    import personajes
    afuera, adentro = trimesh.creation.box((1.0, 2.0, 1.0)), trimesh.creation.box((0.5, 1.0, 0.5))
    me = trimesh.util.concatenate([afuera, adentro])
    v, f = np.asarray(me.vertices, float), np.asarray(me.faces)
    pa, na = afuera.triangles_center, afuera.face_normals
    pd, nd = adentro.triangles_center, adentro.face_normals
    pos = np.concatenate([pa, pd, pa])[:, None]
    nor = np.concatenate([na, nd, -na])[:, None]
    visto = personajes.visto_pintada(v, f, pos, nor, 1.0)[:, 0]
    assert visto[:len(pa)].all() and not visto[len(pa):].any(), visto
    a = np.radians(76.0)
    pos = np.array([[[0.0, 0.0, 0.49]], [[0.0, 0.0, 0.49]]])  # un centimetro adentro: no en el borde del pixel
    nor = np.array([[[np.sin(a), 0.0, np.cos(a)]], [[np.cos(a), 0.0, np.sin(a)]]])
    assert personajes.visto_pintada(v, f, pos, nor, 1.0)[:, 0].tolist() == [False, True]


def test_personajes_colores_pintados(tmp):
    """El color de la pintada en cada vertice (personajes.colores_pintados, el de los animales): una caja dentro de otra,
    la de afuera roja y la de adentro azul en la textura. Sin las caras, cada vertice toma el de su caja; con ellas, los
    de adentro, que ninguna vista ve, toman el del vertice visto mas cercano: rojo."""
    import personajes
    afuera, adentro = trimesh.creation.box((1.0, 2.0, 1.0)), trimesh.creation.box((0.5, 1.0, 0.5))
    me = trimesh.util.concatenate([afuera, adentro])
    me.unmerge_vertices()
    v, f = np.asarray(me.vertices, float).copy(), np.asarray(me.faces)
    tex = np.zeros((8, 16, 3), np.uint8)
    tex[:, :8], tex[:, 8:] = (200, 30, 30), (30, 30, 200)
    uv = np.zeros((len(v), 2))
    for i, cara in enumerate(f):
        u0 = 0.1 if i < len(afuera.faces) else 0.6
        uv[cara] = [[u0, 0.2], [u0 + 0.3, 0.2], [u0, 0.8]]
    ruta = os.path.join(tmp, "cajas.glb")
    trimesh.Trimesh(v, f, process=False, visual=trimesh.visual.TextureVisuals(uv=uv, image=Image.fromarray(tex))).export(
        ruta)
    de_adentro = np.abs(v[:, 0]) < 0.3
    sin, con = personajes.colores_pintados(v, ruta), personajes.colores_pintados(v, ruta, f)
    assert np.abs(sin[de_adentro] - (30, 30, 200)).max() <= 2 and np.abs(sin[~de_adentro] - (200, 30, 30)).max() <= 2
    assert np.abs(con - (200, 30, 30)).max() <= 2, con[de_adentro][:4]
    # En otros puntos con sus normales (los de una malla rehecha en voxeles): el medio de cada cara de las dos cajas.
    p = np.concatenate([afuera.triangles_center, adentro.triangles_center])
    n = np.concatenate([afuera.face_normals, adentro.face_normals])
    sin, con = personajes.colores_pintados(v, ruta, None, p, n), personajes.colores_pintados(v, ruta, f, p, n)
    k = len(afuera.faces)
    assert np.abs(sin[k:] - (30, 30, 200)).max() <= 2 and np.abs(sin[:k] - (200, 30, 30)).max() <= 2
    assert np.abs(con - (200, 30, 30)).max() <= 2, con[k:][:4]


def test_personajes_calibrar_pintada(tmp):
    """Los colores de la pintada llevados a los de la imagen (personajes.calibrar_pintada), por lo que se ve en las dos:
    un chaleco verde en la pintada y negro en la imagen, y una manga crema en las dos. Lo verde de la pintada (el chaleco
    por detras) sale negro, y lo crema, crema: sin el matiz que le cambia llevar la mediana del verde al negro con el
    contraste de la imagen."""
    import personajes
    rng = np.random.default_rng(0)
    verde, negro, crema = np.array([60.0, 110.0, 50.0]), np.array([30.0, 30.0, 32.0]), np.array([225.0, 215.0, 190.0])
    cpar = np.concatenate([verde + rng.normal(0.0, 4.0, (240, 3)), crema + rng.normal(0.0, 4.0, (160, 3))])
    ipar = np.concatenate([negro + rng.normal(0.0, 4.0, (240, 3)), crema + rng.normal(0.0, 4.0, (160, 3))])
    out = personajes.calibrar_pintada(np.array([verde, crema]), cpar, ipar, np.random.default_rng(1))
    assert np.linalg.norm(out[0] - negro) < 12 and np.linalg.norm(out[1] - crema) < 12, out


def test_hunyuan_sin_verde(tmp):
    """La imagen de un animal sobre un croma verde, sin el verde que derrama (hunyuan_pintar.sin_verde): un pelo verdoso
    queda gris, un pardo pierde lo que su verde pasa del promedio de su rojo y su azul, y el blanco queda blanco. Sobre
    un fondo blanco, la imagen es la misma (la ruta de antes, sin copia)."""
    import hunyuan_pintar
    img = np.full((20, 20, 3), (40, 220, 120), np.uint8)  # el croma
    img[8, 8], img[8, 9], img[8, 10] = (40, 200, 60), (180, 160, 110), (250, 250, 250)
    ruta, salida = os.path.join(tmp, "verde.png"), os.path.join(tmp, "sin_verde.png")
    Image.fromarray(img).save(ruta)
    assert hunyuan_pintar.sin_verde(ruta, salida) == salida
    out = np.asarray(Image.open(salida))
    assert out[8, 8].tolist() == [40, 50, 60] and out[8, 9].tolist() == [180, 145, 110], out[8, 8:11]
    assert out[8, 10].tolist() == [250, 250, 250]
    img[:] = 255
    Image.fromarray(img).save(ruta)
    assert hunyuan_pintar.sin_verde(ruta, os.path.join(tmp, "otra.png")) == ruta


def test_hunyuan_lado_de(tmp):
    """La vista de costado de los que no tienen imagen propia (hunyuan_pintar.lado_de, de arte/referencias): la del lobo y
    la de cada caballo de MEJORES con color de para_riggear existen y miran a la izquierda (lo oscuro de la cabeza y el
    pecho, en la mitad izquierda de la silueta, mas alto que la cola); un id sin referencias, ninguna."""
    import hunyuan_pintar
    import rigs
    sin_imagen = [mid for mid, m in rigs.MEJORES.items() if m[3] == "pintada"]
    assert "animal.salvaje.lobo" in sin_imagen and len(sin_imagen) == 5, sin_imagen
    for mid in sin_imagen:
        ruta = hunyuan_pintar.lado_de(mid)
        assert ruta and os.path.isfile(ruta), (mid, ruta)
        a = np.asarray(Image.open(ruta).convert("L"), float)
        ys, xs = np.nonzero(a < 200)
        medio = 0.5 * (xs.min() + xs.max())
        assert ys[xs < medio].min() < ys[xs > medio].min(), mid  # la cabeza, arriba y a la izquierda
    assert hunyuan_pintar.lado_de("animal.no.existe") is None


def test_hunyuan_imagen_propia(tmp):
    """Las mallas de para_riggear cuya hoja de tres vistas es la de otro animal (animales.IMAGEN_PROPIA: el coyote, que
    tiene la del lobo) se pintan desde la imagen del usuario: es de una malla de PARA_RIGGEAR, existe y mira a la
    izquierda (la cabeza, arriba en la mitad izquierda de la silueta), y su trabajo (hunyuan_pintar.trabajos_animales)
    la lleva espejada, como las demas de para_riggear, a su pintada."""
    import animales
    import hunyuan_pintar
    from PIL import ImageOps
    imagenes = os.path.join(HERE, "..", "..", "arte", "fuentes", "animales", "imagenes")
    assert "animal.salvaje.coyote" in animales.IMAGEN_PROPIA
    for mid, clave in animales.IMAGEN_PROPIA.items():
        assert mid in animales.PARA_RIGGEAR, mid
        ruta = animales.imagen_de(imagenes, *clave)
        a = np.asarray(Image.open(ruta).convert("L"), float)
        ys, xs = np.nonzero(a < 200)
        medio = 0.5 * (xs.min() + xs.max())
        assert ys[xs < medio].min() < ys[xs > medio].min(), mid  # la cabeza, arriba y a la izquierda
        trabajos = hunyuan_pintar.trabajos_animales(solo=(mid,), carpeta=tmp)
        assert len(trabajos) == 1, trabajos
        malla, imagen, mascara, salida = trabajos[0]
        assert malla.endswith(os.path.join("para_riggear", mid + ".glb")) and salida == animales.pintada_de(malla)
        espejo = np.asarray(ImageOps.mirror(Image.open(ruta).convert("RGB")))
        assert np.array_equal(np.asarray(Image.open(imagen).convert("RGB")), espejo), (mid, imagen)
        assert os.path.isfile(mascara), mascara


def test_animales_calibrar(tmp):
    """Las mallas de para_riggear cuya pintada se lleva a los colores de su textura (animales.CALIBRAR: el oso polar, que
    Hunyuan3D-2 Paint pinta caqui) son de PARA_RIGGEAR, tienen su pintada (si no, no hay que calibrar) y ninguna es de
    IMAGEN_PROPIA (su textura es la de la hoja de otro animal: la calibracion la llevaria a ese)."""
    import animales
    assert "animal.salvaje.oso_polar" in animales.CALIBRAR
    for mid in animales.CALIBRAR:
        assert mid in animales.PARA_RIGGEAR and mid not in animales.IMAGEN_PROPIA, mid
        malla = os.path.join(HERE, "..", "..", "arte", "modelos", "para_riggear", mid + ".glb")
        assert os.path.isfile(animales.pintada_de(malla)), mid


def test_hunyuan_rasterizar(tmp):
    """El rasterizador de Hunyuan3D-2 hecho en PyTorch (tools/modelos/hunyuan_pintar.py): un triangulo cercano tapa al
    lejano donde se cruzan (y el lejano queda entero donde no), las baricentricas suman uno y van corregidas por la
    perspectiva, y la interpolacion da el color de la cara de adelante. Sin torch (el CI), no corre."""
    try:
        import torch
    except ImportError:
        return
    import hunyuan_pintar as h
    pos = torch.tensor([[[-0.8, -0.8, 0.5, 1], [0.8, -0.8, 0.5, 1], [0, 0.8, 0.5, 1],
                         [-0.3, -0.3, -0.5, 1], [0.3, -0.3, -0.5, 1], [0, 0.3, -0.5, 1]]])
    tri = torch.tensor([[0, 1, 2], [3, 4, 5]], dtype=torch.int32)
    solo, _ = h.rasterizar(pos[:, :3], tri[:1], (64, 64))
    cara, bar = h.rasterizar(pos, tri, (64, 64))
    assert int((cara == 1).sum() + (cara == 2).sum()) == int((solo == 1).sum()) > 0, "el cercano tapa, no agrega"
    assert int(cara[32, 32]) == 2 and int((cara == 2).sum()) > 100
    assert torch.allclose(bar[cara > 0].sum(-1), torch.ones(int((cara > 0).sum())), atol=1e-5)
    col = torch.tensor([[[1.0, 0, 0], [0, 1.0, 0], [0, 0, 1.0], [1.0, 1, 1], [1.0, 1, 1], [1.0, 1, 1]]])
    assert torch.allclose(h.interpolar(col, cara, bar, tri)[0, 32, 32], torch.ones(3))
    # La perspectiva: con w distinto en cada vertice, la baricentrica de pantalla se divide por w y se normaliza.
    pw = torch.tensor([[[-0.8, -0.8, 0.0, 1.0], [1.6, -1.6, 0.0, 2.0], [0.0, 2.4, 0.0, 3.0]]])
    cw, bw = h.rasterizar(pw, tri[:1], (32, 32))
    fil, col_ = [int(x) for x in torch.nonzero(cw == 1)[len(torch.nonzero(cw == 1)) // 2]]
    S = torch.stack([(pw[0, :, 0] / pw[0, :, 3] * 0.5 + 0.5) * 31 + 0.5, (0.5 + 0.5 * pw[0, :, 1] / pw[0, :, 3]) * 31
                     + 0.5], 1)
    l = h.baricentricas(S[None], torch.tensor([col_ + 0.5]), torch.tensor([fil + 0.5]))[0] / pw[0, :, 3]
    assert torch.allclose(bw[fil, col_], l / l.sum(), atol=1e-5), (bw[fil, col_], l / l.sum())


def test_remar_remo_de_pie(tmp):
    """El clip de remar (humanoide.sintetizar_remar). En el maniqui con el que se sintetiza (x a la izquierda, y arriba, z
    adelante; en m del cuerpo comun de 1,70): el remo (de la mano de arriba por la de abajo, 1,9 m desde la empuñadura, 6
    cm sobre la mano) va casi de pie, abierto hacia el agua 10 a 32 grados, no tendido como el de una galera, y en la
    palada (la primera mitad) pasa por fuera de la borda de la nave larga (0,14 m sobre la pelvis, a 0,43 de ella:
    naves.ASIENTO_BORDA mas su grosor) y la pala se hunde (la punta, 0,85 m o mas bajo la pelvis: el agua de la nave larga
    esta a 0,65). Los dos lados igual. En el cuerpo comun del juego (x adelante, y arriba, z a la derecha), con otros
    brazos: la mano de abajo, donde el juego apoya el remo (src/game/botes_game.c), queda del lado del agua y por debajo de
    la otra."""
    import humanoide
    import naves
    esq = humanoide.Esqueleto(os.path.join(HERE, "..", "..", "arte", "fuentes", "humanoide", "exported-model.glb"))
    humanoide.sintetizar_remar(esq)
    T0, R0 = esq.pose_inicial("Idle_A")
    P0, _ = esq.mundo(T0, R0)
    k = 1.70 / P0[esq.idx["head_leaf"]][1]
    borda = naves.ASIENTO_BORDA[0] + 0.16
    for clip, lado, mano_arriba, mano_abajo in (("_remar_der", -1.0, "hand_l", "hand_r"), ("_remar_izq", 1.0, "hand_r", "hand_l")):
        n = humanoide.REMO_CUADROS
        for c in range(n):
            T, R = T0.copy(), R0.copy()
            for i, kind, _, vals, _ in esq.clips[clip]:
                if kind == "rotation":
                    R[i] = vals[c] / np.linalg.norm(vals[c])
                elif kind == "translation":
                    T[i] = vals[c]
            P = esq.mundo(T, R)[0] * k
            arriba, abajo = (P[esq.idx[h]] - P[esq.idx["pelvis"]] for h in (mano_arriba, mano_abajo))
            u = (abajo - arriba) / np.linalg.norm(abajo - arriba)
            afuera = np.degrees(np.arctan2(lado * u[0], -u[1]))
            assert 10.0 <= afuera <= 32.0, f"{clip}, cuadro {c}: el remo, {afuera:.1f} grados afuera de la vertical"
            if c < n // 2:
                punta = arriba - u * 0.06 + u * 1.9
                x_borda = lado * (arriba[0] + u[0] * (0.14 - arriba[1]) / u[1])
                assert x_borda >= borda, f"{clip}, cuadro {c}: el asta, a {x_borda:.2f} m de la pelvis en la borda"
                assert punta[1] <= -0.85, f"{clip}, cuadro {c}: la punta, a {punta[1]:.2f} m de la pelvis"
    juego = humanoide.Esqueleto(os.path.join(HERE, "..", "..", "assets", "models", "personaje", "base", "cuerpo_comun.glb"))
    pel = juego.idx["pelvis"]
    for clip, lado, mano_arriba, mano_abajo in (("remar_der", 1.0, "hand_l", "hand_r"), ("remar_izq", -1.0, "hand_r", "hand_l")):
        chans = juego.clips[clip]
        for c in range(len(chans[0][2]) - 1):
            T, R = juego.T.copy(), juego.R.copy()
            for i, kind, _, vals, _ in chans:
                if kind == "rotation":
                    R[i] = vals[c] / np.linalg.norm(vals[c])
                elif kind == "translation":
                    T[i] = vals[c]
            P, _ = juego.mundo(T, R)
            arriba, abajo = P[juego.idx[mano_arriba]] - P[pel], P[juego.idx[mano_abajo]] - P[pel]
            assert lado * abajo[2] >= 0.25, f"{clip}, cuadro {c}: la mano de abajo, a {lado * abajo[2]:.2f} m del lado del agua"
            assert arriba[1] - abajo[1] >= 0.10, f"{clip}, cuadro {c}: la mano de arriba, {arriba[1] - abajo[1]:.2f} m mas alta"


def test_puentes(tmp):
    """Los modulos de los puentes (tools/modelos/puentes.py): src/sim/puentes.inc es el que sale de los GLB del juego (lo
    que se camina de cada uno); Lab va y vuelve; y la igualacion lleva el color de una textura oscura (lo que usa la
    malla) a la media de la imagen de referencia de su material, sin tocar lo que no usa."""
    import trimesh
    from PIL import Image
    import puentes
    with open(puentes.SALIDA, encoding="utf-8") as f:
        assert f.read() == puentes.texto(puentes.medir()), "src/sim/puentes.inc no esta al dia: python3 tools/modelos/puentes.py"
    rgb = np.random.RandomState(3).randint(0, 256, (500, 3)).astype(float)
    assert np.abs(puentes.rgb(puentes.lab(rgb)) - rgb).max() < 1.0
    img = Image.new("RGB", (64, 64), (40, 36, 25))
    v = np.array([[0, 0, 0], [1, 0, 0], [1, 0, 1], [0, 0, 1]], float)
    uv = np.array([[0.0, 0.0], [0.5, 0.0], [0.5, 1.0], [0.0, 1.0]])  # la mitad izquierda de la textura
    f = np.array([[0, 1, 2], [0, 2, 3]])
    me = trimesh.Trimesh(v, f, process=False, visual=trimesh.visual.TextureVisuals(
        uv=uv, material=trimesh.visual.material.PBRMaterial(baseColorTexture=img)))
    out = np.asarray(puentes.igualar(me, [("piedra", f)]), float)
    usado = puentes.usados(img.size, uv, f)
    mu, _ = puentes.referencia("piedra")
    assert abs(puentes.lab(out[usado])[:, 0].mean() - mu[0]) < 1.5
    assert np.all(out[~usado] == np.array([40, 36, 25]))


def test_puentes_cimiento(tmp):
    """El cimiento de la pila alta (puentes.cimiento): en una pila de prueba (un zocalo de 2 x 0,7 y, encima, un fuste
    que se angosta hacia arriba), el zocalo se ve donde termina; la banda del fuste sale de CIMIENTO de alto, derecha y
    con la planta del zocalo en todo su alto (uno calza sobre otro), con la tapa de abajo mirando abajo y la de arriba,
    arriba."""
    import trimesh
    from PIL import Image
    import puentes
    zocalo = trimesh.creation.box(extents=[2.0, 0.15, 0.7])
    zocalo.apply_translation([0.0, -0.925, 0.0])
    fuste = trimesh.convex.convex_hull(np.array([[x * a, y, z * b] for y, a, b in ((-0.85, 0.87, 0.28), (0.9, 0.7, 0.2))
                                                 for x in (-1, 1) for z in (-1, 1)], float))
    me = trimesh.util.concatenate([zocalo, fuste])
    v, f = np.asarray(me.vertices, float), np.asarray(me.faces)
    tope, (x0, x1, z0, z1) = puentes.zocalo(trimesh.Trimesh(v, f, process=False))
    assert -0.86 < tope < -0.83, tope
    assert abs(x0 + 1.0) < 1e-6 and abs(x1 - 1.0) < 1e-6 and abs(z0 + 0.35) < 1e-6 and abs(z1 - 0.35) < 1e-6
    cv, cuv, cf = puentes.cimiento(v, np.zeros((len(v), 2)), f, Image.new("RGB", (8, 8), (120, 110, 100)))
    assert len(cuv) == len(cv) and cf.max() < len(cv)
    assert abs(cv[:, 1].min()) < 1e-6 and abs(cv[:, 1].max() - puentes.CIMIENTO) < 1e-6
    for y in np.linspace(0.01, puentes.CIMIENTO - 0.01, 9):  # derecho: la misma planta en todo su alto
        c = puentes.seccion(trimesh.Trimesh(cv, cf, process=False), y)
        assert c is not None and np.allclose(c, (-1.0, 1.0, -0.35, 0.35), atol=1e-4), (y, c)
    tri = cv[cf]
    nrm = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    abajo, arriba = np.all(np.abs(tri[:, :, 1]) < 1e-6, axis=1), np.all(np.abs(tri[:, :, 1] - puentes.CIMIENTO) < 1e-6, axis=1)
    assert abajo.any() and arriba.any() and np.all(nrm[abajo, 1] < 0) and np.all(nrm[arriba, 1] > 0)



def test_murallas(tmp):
    """Los modulos de las murallas (tools/modelos/murallas.py): src/sim/murallas.inc es el que sale de los GLB del juego;
    tramos es continua y lleva cada tramo a su escala; aplastar baja solo lo de su mascara que pasa del alto; y hojas
    abre el hueco de una puerta de prueba (un muro con una losa adelante, en su hueco) y saca las dos hojas, cada una
    con la mitad del ancho y el alto del hueco."""
    import trimesh
    import murallas
    with open(murallas.SALIDA, encoding="utf-8") as f:
        assert f.read() == murallas.texto(murallas.medir()), "src/sim/murallas.inc no esta al dia: python3 tools/modelos/murallas.py"
    x = np.linspace(-2.0, 3.0, 51)
    y = murallas.tramos(x, [0.0, 1.0], [2.0, 0.5, 3.0])
    assert np.allclose(np.diff(y)[x[:-1] < -0.01], 0.2) and abs(murallas.tramos(np.array([1.0]), [0.0, 1.0], [2.0, 0.5, 3.0])[0] - 0.5) < 1e-9
    assert np.all(np.diff(y) > 0)
    v = np.array([[0, 0, 0], [0, 2, 0], [1, 2, 0], [1, 0.5, 0]], float)
    out = murallas.aplastar(v, np.array([True, True, False, True]), 1.0)
    assert np.allclose(out[:, 1], [0, 1.0, 2.0, 0.5])
    # Una puerta de prueba: un muro de 2 x 1,2 x 0,4 (en z) con el hueco de x -0,3 a 0,3 hasta 0,8, tapado por una losa.
    muro = trimesh.creation.box(extents=[2.0, 1.2, 0.4])
    muro.apply_translation([0.0, 0.6, 0.0])
    losa = trimesh.creation.box(extents=[0.6, 0.8, 0.1])
    losa.apply_translation([0.0, 0.4, 0.25])
    me = trimesh.util.concatenate([muro, losa])
    vv, ff = np.asarray(me.vertices, float), np.asarray(me.faces)
    resto, a, b = murallas.hojas(vv, np.zeros((len(vv), 2)), ff, -0.3, 0.3, 0.8, 0.19, 0.31)
    for hv, huv, hf in (a, b):
        caja = np.ptp(hv, axis=0)
        assert abs(caja[0] - 0.3) < 1e-6 and abs(caja[1] - 0.8) < 1e-6 and len(huv) == len(hv)
    assert a[0][:, 0].max() <= 1e-6 and b[0][:, 0].min() >= -1e-6
    rv, _, rf = resto
    c = rv[rf].mean(1)
    assert not np.any((np.abs(c[:, 0]) < 0.29) & (c[:, 1] < 0.79) & (c[:, 2] > 0.19)), "algo de la losa quedo en el hueco"

def test_murallas_vano(tmp):
    """murallas.vano: en una torre de prueba (un cuerpo de 2 x 2 x 2 sobre un zocalo de 2,8 x 0,5 x 2,8), el vano de la
    puerta (z de -0,3 a 0,3, hasta 0,8) queda metido hasta la cara del cuerpo (x = -1) y cerrado a los costados por
    paredes que miran adentro; lo de afuera del vano, como estaba."""
    import trimesh
    import murallas
    cuerpo = trimesh.creation.box(extents=[2.0, 2.0, 2.0])
    cuerpo.apply_translation([0.0, 1.0, 0.0])
    zocalo = trimesh.creation.box(extents=[2.8, 0.5, 2.8])
    zocalo.apply_translation([0.0, 0.25, 0.0])
    me = trimesh.util.concatenate([cuerpo, zocalo])
    v, f = np.asarray(me.vertices, float), np.asarray(me.faces)
    rv, ruv, rf = murallas.vano(v, np.zeros((len(v), 2)), f, -1.0, -0.3, 0.3, 0.8)
    assert len(ruv) == len(rv)
    t = rv[rf]
    c = t.mean(1)
    en = (np.abs(c[:, 2]) < 0.29) & (c[:, 1] < 0.79)
    assert t[en][:, :, 0].min() >= -1.0 - 1e-9, "algo sale de la cara del cuerpo en el vano"
    n = murallas.normales(rv, rf)
    for z, nz in ((-0.3, 1.0), (0.3, -1.0)):
        lado = np.all(np.abs(t[:, :, 2] - z) < 1e-6, axis=1) & (c[:, 0] < -1.0)
        assert lado.any() and np.allclose(n[lado, 2], nz), (z, int(lado.sum()))
        caja = t[lado].reshape(-1, 3)
        assert abs(caja[:, 0].min() + 1.4) < 1e-6 and abs(caja[:, 0].max() + 1.0) < 1e-6 and abs(caja[:, 1].max() - 0.5) < 1e-6
        area = 0.5 * np.linalg.norm(np.cross(t[lado][:, 1] - t[lado][:, 0], t[lado][:, 2] - t[lado][:, 0]), axis=1).sum()
        assert abs(area - 0.4 * 0.5) < 1e-6, area
    assert abs(t[np.abs(c[:, 2]) > 0.31][:, :, 0].min() + 1.4) < 1e-9, "el zocalo, afuera del vano, sale como antes"


def test_alisar_aristas(tmp):
    """lowres.alisar_aristas (la arquitectura): una caja de 2 x 1 x 1 m con su superficie rugosa (bultos de 3 cm, como las
    piedras de un muro) queda con sus caras planas (las normales de cada lado, todas juntas) y sus esquinas en su lugar
    (la caja, igual a 1 cm): lo rugoso se aplana, las aristas de 90 grados no se redondean. Con alisar, convertir aplana
    la malla antes de diezmarla y lleva la luz por esquina."""
    box = trimesh.creation.box(extents=(2.0, 1.0, 1.0))
    for _ in range(4):
        box = box.subdivide()
    v, f = np.asarray(box.vertices, dtype=np.float64), np.asarray(box.faces)
    rng = np.random.default_rng(3)
    en_borde = np.abs(v) > np.array([0.999, 0.499, 0.499])  # que coordenadas estan en su cara
    cara = en_borde.sum(axis=1) == 1  # en el medio de una cara (no en una arista): se mueve hacia afuera o hacia adentro
    rugosa = v + (rng.normal(0.0, 0.03, len(v)) * cara)[:, None] * en_borde * np.sign(v)
    def desvio(vv):  # cuanto se apartan las normales de cada lado de la de su lado
        t = vv[f]
        n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        lado = np.argmax(np.abs(box.face_normals), axis=1)
        return float(np.mean([1.0 - np.abs(n[lado == k][:, k]).mean() for k in range(3)]))
    va, na = lowres.alisar_aristas(rugosa, f, 0.12)
    assert desvio(va) < 0.25 * desvio(rugosa), (desvio(rugosa), desvio(va))
    assert np.allclose(va.max(axis=0) - va.min(axis=0), (2.0, 1.0, 1.0), atol=0.06), va.max(axis=0) - va.min(axis=0)
    assert na.shape == (len(f), 3) and np.allclose(np.linalg.norm(na, axis=1), 1.0, atol=1e-6)
    src = os.path.join(tmp, "caja_rugosa.glb")
    trimesh.Trimesh(rugosa, f, process=False).export(src)
    data, inf = lowres.convertir(src, (1.0, 1.0, 2.0), 200, nombre="caja", alisar=0.12)
    g, pos, col = faces_of(data)
    assert inf["tris"] <= 200 and g.triangulos() == inf["tris"], inf
    lo, hi = pos.reshape(-1, 3).min(axis=0), pos.reshape(-1, 3).max(axis=0)
    assert np.allclose(hi - lo, (2.0, 1.0, 1.0), atol=0.08), hi - lo


def test_personajes_tela_delgada(tmp):
    """El color de la pintada en una tela delgada (personajes.color_pintado con normales): un manto de dos caras a 2 mm,
    la de afuera (de cara a +Z) roja y la de adentro (de cara a -Z) parda en la textura. Los puntos de nuestra malla, a
    1,5 mm de la de afuera y a 0,5 mm de la de adentro, toman sin normales el pardo de la de adentro (las manchas de las
    espaldas de los mantos) y, con su normal (+Z), el rojo de la de afuera."""
    import personajes
    cuadro = np.array([[0.0, 0.0], [1.0, 0.0], [1.0, 1.0], [0.0, 1.0]])
    P = np.vstack([np.column_stack([cuadro, np.full(4, 0.002)]), np.column_stack([cuadro, np.zeros(4)])])
    F = np.array([[0, 1, 2], [0, 2, 3], [4, 6, 5], [4, 7, 6]])  # la de afuera, de cara a +Z; la de adentro, a -Z
    UV = np.array([[0.1, 0.1], [0.4, 0.1], [0.4, 0.4], [0.1, 0.4], [0.6, 0.6], [0.9, 0.6], [0.9, 0.9], [0.6, 0.9]])
    tex = np.zeros((16, 16, 3), np.uint8)
    tex[8:, :8], tex[:8, 8:] = (200, 30, 30), (90, 60, 40)  # con el origen de las UV abajo: afuera abajo a la izquierda
    g = np.linspace(0.2, 0.8, 4)
    p = np.array([[x, y, 0.0005] for x in g for y in g])
    sin = personajes.color_pintado(P, F, UV, tex, p)
    con = personajes.color_pintado(P, F, UV, tex, p, n=np.tile([0.0, 0.0, 1.0], (len(p), 1)))
    assert np.all(sin == (90, 60, 40)), sin[:3]
    assert np.all(con == (200, 30, 30)), con[:3]


def test_personajes_gemelas(tmp):
    """La cara gemela de cada cara en la pintada (personajes.gemelas): la misma malla, girada, escalada y corrida, con
    los vertices repetidos en las costuras de su UV, las caras en otro orden y sus esquinas rotadas. Cada cara encuentra
    la suya con sus vertices en el mismo lugar; una membrana (sus tres vertices en el mismo lugar), ninguna."""
    import personajes
    caja = trimesh.creation.box((1.0, 2.0, 0.5))
    v0, f = np.asarray(caja.vertices, float), np.asarray(caja.faces, np.int64)
    v0 = np.vstack([v0, np.repeat(v0[:1], 3, axis=0)])
    f = np.vstack([f, [[8, 9, 10]]])  # la membrana
    R = trimesh.transformations.rotation_matrix(0.3, [0.0, 1.0, 0.0])[:3, :3]
    s, t = 1.7, np.array([0.2, -0.1, 0.4])
    orden = np.random.default_rng(1).permutation(len(f) - 1)
    P = (v0[f[orden]].reshape(-1, 3) @ R.T) * s + t  # cada cara con sus tres vertices: todas las costuras
    F = np.arange(3 * len(orden)).reshape(-1, 3)[:, [1, 2, 0]]
    gem, esquina = personajes.gemelas(v0, f, P, F, R, s, t)
    assert gem[-1] == -1, gem[-1]
    assert np.all(gem[orden] == np.arange(len(orden))), gem[:12]
    caras = np.arange(len(f) - 1)
    assert np.allclose(P[F[gem[caras][:, None], esquina[caras]]], (v0[f[caras]] @ R.T) * s + t)


def test_personajes_piel_de_manos(tmp):
    """El tono de la piel de una persona en su imagen (personajes.piel_de): una figura con la cara de un tono y las manos
    (las puntas de los brazos abiertos) de otro. Sale el de la cara; con de_manos (PIEL_DE_MANOS: la cara tapada por un
    velo o una mascara del color de la piel), el de las manos."""
    import personajes
    im = np.full((200, 200, 3), (40, 160, 60), np.uint8)  # el croma
    mm = np.zeros((200, 200), bool)
    mm[10:190, 20:180] = True
    im[mm] = (70, 70, 90)  # la ropa, azulada: no es piel
    cara, manos = (205, 160, 130), (150, 100, 70)
    im[12:40, 85:115] = cara  # arriba y al centro
    im[100:130, 20:29], im[100:130, 171:180] = manos, manos  # las puntas de los dos lados
    assert np.allclose(personajes.piel_de(im, mm), cara)
    assert np.allclose(personajes.piel_de(im, mm, de_manos=True), manos)
    im[12:40, 85:115] = (70, 70, 90)  # la cara tapada: las manos
    assert np.allclose(personajes.piel_de(im, mm), manos)


def test_rigs_escribir_textura(tmp):
    """El GLB de rigs.escribir con su textura (los brutos): las UV en TEXCOORD_0, la imagen (PNG) en el buffer, el
    material que la usa y el filtro al mas cercano (pixelada). Sin imagen, ni material ni textura."""
    import io
    import rigs
    nombres, padres = ["root", "pelvis"], np.array([-1, 0])
    B = np.stack([np.eye(4), np.eye(4)])
    B[1, 1, 3] = 1.0
    pos = np.array([[0.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]])
    nor = np.tile([1.0, 0.0, 0.0], (3, 1))
    juntas = np.zeros((3, 4), np.int64)
    juntas[:, 0] = 1
    pesos = np.zeros((3, 4))
    pesos[:, 0] = 1.0
    uv = np.array([[0.0, 0.0], [1.0, 0.0], [0.0, 1.0]])
    pix = np.zeros((4, 4, 3), np.uint8)
    pix[:2] = (10, 200, 30)
    args = (nombres, padres, B, 1, pos, nor, np.full((3, 3), 255.0), juntas, pesos, {}, "prueba")
    ruta = os.path.join(tmp, "rig_textura.glb")
    open(ruta, "wb").write(rigs.escribir(*args, uv=uv, imagen=Image.fromarray(pix)))
    g = glb.Glb(ruta)
    prim = g.json["meshes"][0]["primitives"][0]
    acc = g.json["accessors"][prim["attributes"]["TEXCOORD_0"]]
    vista = g.json["bufferViews"][acc["bufferView"]]
    leido = np.frombuffer(g.bin[vista["byteOffset"]:vista["byteOffset"] + vista["byteLength"]], "<f4").reshape(-1, 2)
    assert acc["count"] == 3 and np.allclose(leido, uv), leido
    mat = g.json["materials"][prim["material"]]
    tx = g.json["textures"][mat["pbrMetallicRoughness"]["baseColorTexture"]["index"]]
    samp = g.json["samplers"][tx["sampler"]]
    assert samp["magFilter"] == 9728 and samp["minFilter"] == 9728, samp
    im = g.json["images"][tx["source"]]
    vista = g.json["bufferViews"][im["bufferView"]]
    png = g.bin[vista["byteOffset"]:vista["byteOffset"] + vista["byteLength"]]
    assert im["mimeType"] == "image/png" and np.array_equal(np.asarray(Image.open(io.BytesIO(png)).convert("RGB")), pix)
    open(ruta, "wb").write(rigs.escribir(*args))
    g = glb.Glb(ruta)
    assert "materials" not in g.json and "images" not in g.json
    assert "TEXCOORD_0" not in g.json["meshes"][0]["primitives"][0]["attributes"]


def test_brutos_quitar_humo(tmp):
    """El humo y las llamas de los hombros de un bruto, fuera de la textura de su pintada (brutos.quitar_humo): en una
    cara del bulto (lo que limpiar aplasto), el humo rosado, la llama y el bronce pasan al color de la armadura, y la
    armadura oscura queda; en una de la hombrera, solo lo claro: el bronce (de color de llama, sin ser claro) queda."""
    import brutos
    tex = np.zeros((16, 16, 3))
    # Con el origen de las UV abajo: el bulto, el triangulo de abajo a la izquierda; la hombrera, el de arriba a la derecha.
    uvc = np.array([[[0.0, 0.0], [0.5, 0.0], [0.0, 0.5]], [[1.0, 1.0], [0.5, 1.0], [1.0, 0.5]]])
    humo, llama, bronce, oscura, claro = (230, 170, 180), (220, 80, 30), (150, 80, 40), (60, 45, 35), (210, 190, 185)
    tex[14, 1], tex[13, 2], tex[12, 1], tex[15, 3] = humo, llama, bronce, oscura
    tex[1, 14], tex[2, 15] = bronce, claro
    armadura = np.array([58.0, 46.0, 37.0])
    out = brutos.quitar_humo(tex, uvc, np.array([True, False]), np.array([False, True]), armadura)
    for fil, col in ((14, 1), (13, 2), (12, 1), (2, 15)):
        assert np.allclose(out[fil, col], armadura), (fil, col, out[fil, col])
    assert np.allclose(out[15, 3], oscura) and np.allclose(out[1, 14], bronce), (out[15, 3], out[1, 14])
    otros = np.ones((16, 16), bool)
    otros[[14, 13, 12, 15, 1, 2], [1, 2, 1, 3, 14, 15]] = False
    assert np.all(out[otros] == 0.0)


def test_brutos_hornear(tmp):
    """La textura horneada de un bruto (brutos.hornear): una caja pintada de un pardo oscuro (de brillo 44) con la luz de
    una imagen mas clara (la mediana de su brillo, 80). Lo de frente (+X) sale con ese brillo y con el mismo matiz (los
    tres canales por el mismo factor: sumando lo mismo a los tres, el bronce salia palido); las UV, dentro de la textura,
    y cada esquina, de un vertice de la malla."""
    import brutos
    caja = trimesh.creation.box((1.0, 2.0, 0.6))
    v, f = np.asarray(caja.vertices, float), np.asarray(caja.faces, np.int64)
    uvc = np.tile([[0.1, 0.1], [0.9, 0.1], [0.1, 0.9]], (len(f), 1, 1))
    pardo = np.array([60.0, 40.0, 25.0])
    tex = np.tile(pardo, (8, 8, 1))
    fo, uvf, img, caras = brutos.hornear(v, f, v[f], uvc, tex, (80.0, np.array([60.0, 100.0])), "bruto_prueba", tam=32)
    assert fo.shape == uvf.shape[:2] == (len(f), 3) and fo.min() >= 0 and fo.max() < len(v)
    assert uvf.min() >= 0.0 and uvf.max() <= 1.0 and img.shape == (32, 32, 3) and caras.shape == (len(f), 3)
    n = np.cross(v[fo[:, 1]] - v[fo[:, 0]], v[fo[:, 2]] - v[fo[:, 0]])
    frente = n[:, 0] > 0.5 * np.linalg.norm(n, axis=1)
    c = caras[frente]
    assert frente.any() and np.allclose(c @ brutos.GRIS, 80.0, atol=1.5), c @ brutos.GRIS
    assert np.allclose(c / c.sum(1, keepdims=True), pardo / pardo.sum(), atol=0.01), c


def test_posturas(tmp):
    """Las posturas de los caidos (posturas.py): los dos cuerpos traen las siete, cada una apoyada en el suelo (lo mas
    bajo de la malla, entre 0 y 2 cm) y tendida (o sentada), y distintas entre si; y escribir el cuerpo otra vez con
    ellas lo deja del mismo tamano y con los mismos clips (los reemplaza, no los suma)."""
    import posturas
    assert posturas.revisar() == []
    c = posturas.Cuerpo(os.path.join(posturas.ROOT, posturas.CUERPOS[0]))
    poses = {n: c.piel(*c.esq.pose_inicial(n)) for n in posturas.POSTURAS}
    nombres = list(poses)
    for i, a in enumerate(nombres):
        for b in nombres[i + 1:]:
            assert np.abs(poses[a] - poses[b]).max() > 0.2, (a, b)
    copia = os.path.join(tmp, "cuerpo.glb")
    shutil.copy(c.path, copia)
    antes = os.path.getsize(copia)
    cc = posturas.Cuerpo(copia)
    posturas.escribir(cc, [posturas.clip(cc, *cc.esq.pose_inicial(n), n) for n in posturas.POSTURAS])
    nombres_glb = [a["name"] for a in posturas.Cuerpo(copia).doc["animations"]]
    assert os.path.getsize(copia) == antes and len(nombres_glb) == len(set(nombres_glb)) == len(c.doc["animations"])


def _tubo(n=12, anillos=5, radio=0.1):
    """Un tubo vertical abierto de un metro (las caras miran afuera), con dos huesos: el peso del 1 es la altura."""
    V, J, W, UV, f = [], [], [], [], []
    for r in range(anillos):
        y = r / (anillos - 1)
        for k in range(n):
            a = 2 * np.pi * k / n
            V.append(np.array([radio * np.cos(a), y, radio * np.sin(a)]))
            J.append(np.array([0, 1, 0, 0]))
            W.append(np.array([1.0 - y, y, 0.0, 0.0]))
            UV.append(np.array([k / n, y]))
    for r in range(anillos - 1):
        for k in range(n):
            a, b = r * n + k, r * n + (k + 1) % n
            f += [[a, a + n, b], [b, a + n, b + n]]
    return V, J, W, UV, np.array(f, np.int64)


def _area(v, f):
    return 0.5 * np.linalg.norm(np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]]), axis=1).sum()


def _bordes_por_lugar(v, f):
    """Las aristas de borde de una malla, juntando los vertices repetidos en el mismo lugar."""
    _, lugar = np.unique(np.round(v, 6), axis=0, return_inverse=True)
    lugar = np.asarray(lugar).ravel()
    ar = {(lugar[a], lugar[c]): (a, c) for t in f for a, c in ((t[0], t[1]), (t[1], t[2]), (t[2], t[0]))}
    return [ac for (la, lc), ac in ar.items() if (lc, la) not in ar]


def test_protagonista_partir(tmp):
    """protagonista.partir: un tubo cortado en un plano queda en caras de un lado o del otro, con la misma area; los
    vertices nuevos (uno por arista cortada, compartido por los dos lados), en el plano, con los pesos y la UV de su
    arista mezclados."""
    import protagonista as P
    n = 12
    V, J, W, UV, f = _tubo(n)
    a0 = _area(np.array(V), f)
    y = 0.6
    f2, cortadas = P.partir(V, J, W, UV, [False] * len(V), f, y)
    V, J, W, UV = np.array(V), np.array(J), np.array(W), np.array(UV)
    assert cortadas == 2 * n, cortadas  # el anillo de cuadrados entre 0.5 y 0.75
    d = V[f2][:, :, 1] - y
    assert ((d.max(1) <= 1e-12) | (d.min(1) >= -1e-12)).all(), "una cara cruza el plano"
    assert abs(_area(V, f2) - a0) < 1e-9, (_area(V, f2), a0)
    nuevos = np.arange(5 * n, len(V))
    assert len(nuevos) == 2 * n, len(nuevos)  # las aristas verticales y las diagonales
    assert np.allclose(V[nuevos, 1], y) and np.allclose(W[nuevos].sum(1), 1.0)
    del_1 = (W[nuevos] * (J[nuevos] == 1)).sum(1)  # el peso del hueso 1 (los pesos van de mayor a menor)
    assert np.allclose(del_1, y) and np.allclose(UV[nuevos, 1], y), (del_1, UV[nuevos, 1])


def test_protagonista_tapar(tmp):
    """protagonista.tapar: el trozo de abajo de un tubo cortado queda cerrado en el plano del corte (y abierto abajo,
    que no es del plano), con una tapa que mira afuera (+Y) y lleva la UV del hueco del atlas."""
    import protagonista as P
    n = 12
    V, J, W, UV, f = _tubo(n)
    y = 0.6
    f2, _ = P.partir(V, J, W, UV, [False] * len(V), f, y)
    V, J, W, UV = np.array(V), np.array(J), np.array(W), np.array(UV)
    fk = f2[V[f2][:, :, 1].mean(1) < y]
    usados = np.unique(fk)
    mapa = np.full(len(V), -1, np.int64)
    mapa[usados] = np.arange(len(usados))
    pieza = dict(v=V[usados], f=mapa[fk], juntas=J[usados], pesos=W[usados], uv=UV[usados])
    assert len([1 for a, c in _bordes_por_lugar(pieza["v"], pieza["f"]) if abs(pieza["v"][a][1] - y) < 1e-9]) == 2 * n
    uv_tapa = np.array([0.9, 0.95])
    tapada, lazos = P.tapar(pieza, y, uv_tapa)
    assert lazos == 1, lazos
    bordes = _bordes_por_lugar(tapada["v"], tapada["f"])
    assert not [1 for a, c in bordes if abs(tapada["v"][a][1] - y) < 1e-9 and abs(tapada["v"][c][1] - y) < 1e-9], bordes
    assert len(bordes) == n, len(bordes)  # el borde de abajo, en y = 0
    tapa = tapada["f"][len(pieza["f"]):]
    t = tapada["v"][tapa]
    nrm = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    assert (nrm[:, 1] > 0).all() and np.allclose(tapada["uv"][np.unique(tapa)], uv_tapa)
    assert np.allclose(tapada["pesos"].sum(1), 1.0)


def test_protagonista_mudas(tmp):
    """Las ocho mudas del protagonista (protagonista.py armar): la base, con sus cuatro piezas, el moño y los clips del
    cuerpo comun sin los de yacer; las otras siete, con sus cuatro piezas y sin clips. Las ocho, con el mismo
    esqueleto, dentro de su tris_max, con los pies en el suelo y cada pieza en su franja (los pies bajo la rodilla, las
    piernas bajo la cintura), y una textura de hasta 256 px por malla de donde salen sus piezas (la de cuero, dos: la
    cabeza, de la del torso desnudo). Todas las combinaciones (combinacion), con el moño solo sobre la cabeza de la
    base."""
    import inventario
    import patron
    import protagonista as P
    items, _ = inventario.load()
    it = {i["id"]: i for i in items}
    esqueleto = None
    for n in P.MUDAS:
        doc, b = patron.leer(P.ruta_muda(n))
        prims = doc["meshes"][0]["primitives"]
        assert len(prims) == len(P.PIEZAS) + (1 if n == "base" else 0), (n, len(prims))
        sk = doc["skins"][0]
        nombres = [doc["nodes"][j]["name"] for j in sk["joints"]]
        ibm = patron.acc(doc, b, sk["inverseBindMatrices"]).reshape(-1, 4, 4)
        if esqueleto is None:
            esqueleto = (nombres, ibm)
        assert nombres == esqueleto[0] and np.allclose(ibm, esqueleto[1], atol=1e-6), n
        tris = sum(patron.acc(doc, b, p["indices"]).size // 3 for p in prims)
        mid = "personaje.narrativo.protagonista" + ("" if n == "base" else "_" + n)
        assert 0 < tris <= int(it[mid]["tris_max"]), (n, tris)
        ys = [patron.acc(doc, b, p["attributes"]["POSITION"])[:, 1].astype(float) for p in prims]
        B = np.linalg.inv(ibm.transpose(0, 2, 1))
        i = {nm: k for k, nm in enumerate(nombres)}
        cintura = B[i["pelvis"]][1, 3] - 0.01
        rodilla = 0.5 * (B[i["calf_l"]][1, 3] + B[i["calf_r"]][1, 3]) - 0.05
        assert abs(ys[P.PIES].min()) < 0.01 and ys[P.PIES].max() <= rodilla + 1e-4, (n, ys[P.PIES].min(), ys[P.PIES].max())
        assert ys[P.PIERNAS].max() <= cintura + 1e-4, (n, ys[P.PIERNAS].max(), cintura)
        assert ys[P.CABEZA].max() == max(y.max() for y in ys[:len(P.PIEZAS)]), n
        for p in prims:
            w = patron.acc(doc, b, p["attributes"]["WEIGHTS_0"]).astype(float)
            assert np.allclose(w.sum(1), 1.0, atol=0.01), n
        de = P.PIEZAS_DE.get(n, {})
        assert len(doc["materials"]) == len(doc["images"]) == 1 + len(set(de.values())), (n, len(doc["materials"]))
        for k, p in enumerate(prims[:len(P.PIEZAS)]):
            assert (p.get("material", 0) > 0) == (k in de), (n, k, p.get("material", 0))
        clips = sorted(a["name"] for a in doc.get("animations", []))
        if n == "base":
            cc, _ = patron.leer(P.CUERPO_COMUN)
            assert clips == sorted(a["name"] for a in cc["animations"] if not a["name"].startswith("yacer_")), clips
        else:
            assert not clips, (n, clips)
    mudas = P.leer_mudas()
    con_mono = 0
    for eleccion in itertools.product(range(len(P.MUDAS)), repeat=len(P.PIEZAS)):
        v, f, c = P.combinacion(mudas, eleccion)
        partes = [mudas[P.MUDAS[m]][k] for k, m in enumerate(eleccion)]
        extra = len(mudas["base"][len(P.PIEZAS)][1]) if eleccion[P.CABEZA] == 0 else 0
        con_mono += extra > 0
        assert len(f) == sum(len(p[1]) for p in partes) + extra and len(c) == len(f) and f.max() < len(v)
    assert con_mono == len(P.MUDAS) ** (len(P.PIEZAS) - 1), con_mono


def test_jinete_holgura(tmp):
    """jinete.py: sin ruta, la holgura y la pelvis del jinete son las medidas (HOLGURA, PELVIS), las mismas de
    src/world/monturas.inc; con ruta, medida en ese cuerpo, con todas sus primitivas (el protagonista va en piezas)."""
    import jinete
    import patron
    assert jinete.holgura() == jinete.HOLGURA and jinete.pelvis_del_protagonista() == jinete.PELVIS
    assert "#define RIDER_SEAT_CLEARANCE %.4ff" % jinete.HOLGURA in open(jinete.INC, encoding="utf-8").read()
    doc, b = patron.leer(jinete.PROTAGONISTA)
    pelvis, v = jinete._pelvis(jinete.PROTAGONISTA)
    assert len(v) == sum(doc["accessors"][p["attributes"]["POSITION"]]["count"] for p in doc["meshes"][0]["primitives"])
    assert 0.8 < pelvis[1] < 1.1, pelvis
    comun = os.path.join(jinete.ROOT, "assets", "models", "personaje", "base", "cuerpo_comun.glb")
    assert 0.12 < jinete.holgura(comun) < 0.25, jinete.holgura(comun)


def test_humanoide_no_pisa_al_protagonista(tmp):
    """humanoide.py no rehace al protagonista ni sus mudas (salen de protagonista.py): se niega antes de leer nada."""
    import humanoide
    viejo = sys.argv
    sys.argv = ["humanoide.py", os.path.join(tmp, "no.glb"), os.path.join(tmp, "no.glb"), "personaje.base.cuerpo_comun",
                "personaje.narrativo.protagonista_hierro"]
    try:
        humanoide.main()
    except SystemExit as e:
        assert "protagonista_hierro" in str(e) and "protagonista.py" in str(e), e
    else:
        raise AssertionError("humanoide.py rehizo al protagonista")
    finally:
        sys.argv = viejo


def test_protagonista_faldon(tmp):
    """protagonista.faldones: solo lo de entre las piernas y sobre la rodilla cuelga a medias con la cadera (el taparrabos);
    lo de adelante de un muslo grueso, el talon y lo de entre las pantorrillas siguen a su pierna. En los GLB de las
    cuatro mudas, bajo la rodilla (menos FALDON_RODILLA) nada lleva peso de la cadera ni de la otra pierna."""
    import patron
    import protagonista as P
    doc, b = patron.leer(P.ruta_muda("base"))
    nombres = [doc["nodes"][j]["name"] for j in doc["skins"][0]["joints"]]
    ibm = patron.acc(doc, b, doc["skins"][0]["inverseBindMatrices"]).reshape(-1, 4, 4)
    PI = np.linalg.inv(ibm.transpose(0, 2, 1))[:, :3, 3].astype(float)
    i = {nm: k for k, nm in enumerate(nombres)}
    muslo = 0.5 * (PI[i["thigh_l"]] + PI[i["calf_l"]])
    centro = 0.5 * (PI[i["thigh_l"]] + PI[i["thigh_r"]])
    v = np.array([centro + [0.12, -0.15, 0.0],                  # el taparrabos: adelante, entre los muslos
                  muslo + [0.13, 0.0, 0.0],                     # adelante de un muslo grueso, lejos de su eje
                  PI[i["foot_l"]] + [-0.08, -0.09, 0.0],        # el talon, detras y debajo del tobillo
                  [centro[0] + 0.10, 0.20, centro[2]]])         # entre las pantorrillas, bajo la rodilla
    juntas = np.tile([i["thigh_l"], 0, 0, 0], (len(v), 1))
    pesos = np.tile([1.0, 0.0, 0.0, 0.0], (len(v), 1))
    jn, wn, k = P.faldones({"PI": PI}, v, juntas, pesos)
    cadera = (wn * (jn == i["pelvis"])).sum(1)
    assert k == 1 and cadera[0] > 0.3, (k, cadera)
    assert np.array_equal(jn[1:], juntas[1:]) and np.allclose(wn[1:], pesos[1:]), (jn[1:], wn[1:])
    for n in P.MUDAS:
        doc, b = patron.leer(P.ruta_muda(n))
        nj = np.array([doc["nodes"][j]["name"] for j in doc["skins"][0]["joints"]])
        bajo = 0.5 * (PI[i["calf_l"]][1] + PI[i["calf_r"]][1]) - 0.05 - P.FALDON_RODILLA
        for pieza in (P.PIERNAS, P.PIES):
            a = doc["meshes"][0]["primitives"][pieza]["attributes"]
            j = nj[patron.acc(doc, b, a["JOINTS_0"]).astype(int)]
            w = patron.acc(doc, b, a["WEIGHTS_0"]).astype(float)
            m = patron.acc(doc, b, a["POSITION"])[:, 1] < bajo
            pel = (w * (j == "pelvis")).sum(1)[m]
            otra = np.minimum((w * np.char.endswith(j, "_l")).sum(1), (w * np.char.endswith(j, "_r")).sum(1))[m]
            assert pel.max(initial=0.0) <= 0.01 and otra.max(initial=0.0) <= 0.01, (n, pieza, pel.max(), otra.max())


def test_protagonista_hoja(tmp):
    """protagonista.py y las hojas de vistas: cada una trae sus cinco figuras (figuras_de_hoja), cada una casi entera en
    una sola silueta (sin el disco ni los rotulos de abajo), con su margen de fondo; la espalda, al alto con que la lee
    personajes (espalda_de_hoja); calibrar lleva los percentiles de un color a los de otro; la espalda de una hoja que no
    es la de la malla solo pinta lo que tienen en comun (zona, ZONAS: la del torso desnudo, la cabeza y las piernas bajo
    el ruedo de la tunica; la de cuero, todo menos la cabeza; la coraza sola, el torso sobre el cinturon y las piernas
    bajo el ruedo; la acolchada, todo menos los brazos)."""
    from scipy import ndimage
    import personajes as PJ
    import protagonista as P
    for hoja in sorted(set(P.ESPALDA.values())):
        figs = P.figuras_de_hoja(hoja)
        assert tuple(figs) == P.VISTAS_HOJA, (hoja, tuple(figs))
        for vista, (im, mm) in figs.items():
            m = np.asarray(mm) > 0
            g = P.HOJA_MARGEN
            assert im.size == mm.size, (hoja, vista, im.size, mm.size)
            lab, _ = ndimage.label(m)
            assert np.bincount(lab.ravel())[1:].max() >= 0.9 * m.sum(), (hoja, vista)
            assert not m[:g].any() and not m[-g:].any(), (hoja, vista)
            if vista in ("frente", "espalda"):  # las que se usan: con su margen, salvo lo que corta el borde de la
                cortes = P.CORTADA[(hoja, vista)]  # imagen (los brazos de la acolchada), y completas (completar)
                assert ("izq" in cortes or not m[:, :g].any()) and ("der" in cortes or not m[:, -g:].any()), (hoja, vista)
                eje, _ = P.tronco(m)
                xs = np.flatnonzero(m.any(0))
                assert abs((eje - xs.min()) - (xs.max() - eje)) <= 0.05 * m.shape[1], (hoja, vista)
            assert 0.2 < m.mean() < 0.7, (hoja, vista, m.mean())
        ee, me = P.espalda_de_hoja(hoja)
        assert ee.size == me.size and ee.height == P.HOJA_ALTO, (hoja, ee.size)
    rng = np.random.default_rng(3)
    ref = rng.uniform(0.0, 255.0, (4000, 3))
    curva = P.calibrar(0.5 * ref + 60.0, ref)
    assert np.abs(curva(0.5 * ref + 60.0) - ref)[(ref > 10) & (ref < 245)].max() < 8.0
    p = np.array([[0.5, 0.95, 0.5], [0.5, 0.6, 0.5], [0.5, 0.5, 0.5], [0.5, 0.1, 0.5]])
    r = np.array([PJ.REGIONES.index("cabeza"), PJ.REGIONES.index("torso"), PJ.REGIONES.index("pierna_l"),
                  PJ.REGIONES.index("pierna_r")])
    assert P.ZONAS["desnudo"](p, r).tolist() == [True, False, False, True]
    assert P.ZONAS["cuero"](p, r).tolist() == [False, True, True, True]
    assert P.ZONAS["coraza"](p, r).tolist() == [False, True, False, True]
    falda = np.array([[0.5, P.CINTURA - 0.02, 0.5]])  # el torso bajo el cinturon: la falda de la tunica de la hoja
    torso = np.array([PJ.REGIONES.index("torso")])
    assert not P.ZONAS["coraza"](falda, torso).any() and P.ZONAS["cuero"](falda, torso).all()
    assert all(n in P.ZONAS for n, hoja in P.ESPALDA.items() if hoja != n), sorted(P.ZONAS)
    assert P.ZONAS["acolchado"](p, r).tolist() == [True, True, True, True]
    brazo = np.array([PJ.REGIONES.index("brazo_l"), PJ.REGIONES.index("brazo_r")])
    assert not P.ZONAS["acolchado"](p[:2], brazo).any() and P.ZONAS["cuero"](p[:2], brazo).all()


def test_protagonista_brazos(tmp):
    """protagonista.brazos: lo que mueve un brazo gira desde el hombro, en el plano de frente, los grados pedidos hacia
    abajo (a la misma distancia del hombro); lo que no es del brazo queda; lo que es mitad del brazo, a mitad de camino.
    juntar: la muda de cuero lleva la cabeza de la del torso desnudo, con su textura (mat 1); lo demas, de la suya."""
    import humanoide as H
    import personajes as PJ
    import protagonista as P
    esq = H.Esqueleto(PJ.ESQUELETO)
    i = esq.idx
    T, R = esq.pose_inicial("Idle_A")
    PT, _ = esq.mundo(T, R)
    o = PT[i["upperarm_l"]]
    ab = PT[i["hand_l"]] - o
    lado = 1.0 if ab[0] >= 0.0 else -1.0
    mano = o + np.array([lado * 0.5, -0.5, 0.1])  # a 45 grados de la vertical, hacia afuera
    pelvis = PT[i["pelvis"]]
    d = dict(esq=esq, PT=PT, pel=np.zeros(3), suelo=0.0, k=1.0, centro=np.zeros(3), f=np.array([[0, 1, 2]]),
             v0=np.array([mano, pelvis, mano]),
             juntas=np.array([[i["hand_l"], 0, 0, 0], [i["pelvis"], 0, 0, 0], [i["hand_l"], i["pelvis"], 0, 0]]),
             pesos=np.array([[1.0, 0, 0, 0], [1.0, 0, 0, 0], [0.5, 0.5, 0, 0]]))
    PT2 = PT.copy()
    PT2[i["hand_l"]] = o + np.array([lado * 0.3, -0.3, 0.0])  # la mano de la malla, tambien a 45 grados
    d["PT"] = PT2
    v = P.brazos(d, {"l": 30.0, "r": 0.0})
    q = v[0] - o
    ang = np.degrees(np.arctan2(lado * q[0], -q[1]))
    assert abs(ang - 15.0) < 1e-6, ang
    assert abs(np.linalg.norm(q[:2]) - np.linalg.norm((mano - o)[:2])) < 1e-9 and abs(v[0][2] - mano[2]) < 1e-12
    assert np.allclose(v[1], pelvis) and np.allclose(v[2], 0.5 * (v[0] + mano)), (v[1], v[2])
    assert np.allclose(P.brazos(d, {"l": 0.0, "r": 0.0}), d["v0"])
    cortadas = {n: [dict(v=np.full((3, 3), float(k)), f=np.array([[0, 1, 2]]), origen=n) for k in range(len(P.PIEZAS))]
                for n in ("cuero", "desnudo")}
    piezas, texs = P.juntar("cuero", cortadas, {"cuero": "tex_cuero", "desnudo": "tex_desnudo"})
    assert texs == ["tex_cuero", "tex_desnudo"], texs
    assert [(p["origen"], p["mat"]) for p in piezas] == [("desnudo", 1), ("cuero", 0), ("cuero", 0), ("cuero", 0)]
    piezas, texs = P.juntar("desnudo", cortadas, {"cuero": "tex_cuero", "desnudo": "tex_desnudo"})
    assert texs == ["tex_desnudo"] and [p["mat"] for p in piezas] == [0] * len(P.PIEZAS)


def test_protagonista_estilo(tmp):
    """protagonista.estilo_juego: la textura de una muda, al estilo del juego. En un atlas de prueba (dos cartas con
    ruido y la luz de un render que cae de un lado al otro: piel con una franja de pelo negro, y cuero): opaca, cada
    bloque de ESTILO_BLOQUE dentro de una carta de un color, a lo sumo ESTILO_COLORES colores, la luz del render casi
    toda afuera y el pelo negro, negro. Con la piel de la base, la de la muda va a ella y el cuero no cambia. Y las
    texturas de las ocho mudas, asi: de a bloques y con su paleta corta."""
    import io
    import patron
    import personajes as PJ
    import protagonista as P
    from PIL import Image
    T, B = 64, P.ESTILO_BLOQUE

    def cuadrado(x0, y0, x1, y1, k):
        return [[x0, y0], [x1, y0], [x1, y1], [x0, y1]], [[k, k + 1, k + 2], [k, k + 2, k + 3]]
    v1, f1 = cuadrado(2, 2, 30, 62, 0)
    v2, f2 = cuadrado(34, 2, 62, 62, 4)
    uv, f = np.array(v1 + v2, float) / T, np.array(f1 + f2)
    rng = np.random.default_rng(3)
    xs = (np.arange(T) + 0.5)[None, :].repeat(T, 0)
    luz = 0.4 + np.clip((xs - 2) / 28.0, 0, 1)  # de 0,4 a 1,4, de izquierda a derecha en la carta de la piel
    rgba = np.zeros((T, T, 4))
    rgba[..., :3] = np.array([200.0, 140.0, 100.0]) * luz[..., None]
    rgba[..., 3] = 254 - PJ.CAPAS.index("piel")
    pelo = np.zeros((T, T), bool)
    pelo[40:48, :32] = True
    rgba[pelo, :3] = (30.0, 25.0, 22.0)
    rgba[pelo, 3] = 254 - PJ.CAPAS.index("pelo")
    cuero = xs > 32
    ys = (np.arange(T) + 0.5)[:, None].repeat(T, 1)
    rgba[cuero, :3] = np.array([110.0, 70.0, 45.0]) * (0.7 + 0.6 * ys[cuero] / T)[:, None]  # su luz, de arriba abajo
    rgba[cuero, 3] = 254 - PJ.CAPAS.index("cuero")
    rgba[..., :3] = np.clip(rgba[..., :3] + rng.normal(0, 8, (T, T, 3)), 0, 255)
    rgba = rgba.round().astype(np.uint8)
    img, media = P.estilo_juego(rgba, f, uv, log=lambda *a: None)
    out = np.asarray(img)
    assert out.shape == (T, T, 4) and (out[..., 3] == 255).all()
    hay, carta, n = P.cartas_del_atlas(uv, f, T)
    assert n == 2 and media is not None, (n, media)

    def bloques(im, hay, carta):  # los bloques de B x B enteros dentro de una carta: de un color
        cuenta = 0
        for y in range(0, im.shape[0] - B + 1, B):
            for x in range(0, im.shape[1] - B + 1, B):
                c = carta[y:y + B, x:x + B]
                if hay[y:y + B, x:x + B].all() and (c == c[0, 0]).all():
                    assert (im[y:y + B, x:x + B, :3] == im[y, x, :3]).all(), (y, x)
                    cuenta += 1
        return cuenta
    assert bloques(out, hay, carta) >= 80
    assert len(np.unique(out[hay, :3], axis=0)) <= P.ESTILO_COLORES
    gris = out[..., :3].astype(float) @ PJ.GRIS
    piel = hay & (carta == carta[30, 10]) & ~pelo
    izq, der = piel & (xs < 10), piel & (xs > 22)
    antes = (rgba[..., :3].astype(float) @ PJ.GRIS)
    r0, r1 = antes[der].mean() / antes[izq].mean(), gris[der].mean() / gris[izq].mean()
    assert r0 > 2.0 and r1 - 1.0 < 0.5 * (r0 - 1.0), (r0, r1)  # la luz del render: de la mitad para abajo
    franja = np.zeros_like(pelo)
    franja[41:47, 8:28] = True  # lo de adentro de la franja de pelo
    assert gris[franja].mean() < 0.4 * gris[piel].mean(), (gris[franja].mean(), gris[piel].mean())
    objetivo = np.array(media) + np.array([10.0, 4.0, -4.0])
    img2, media2 = P.estilo_juego(rgba, f, uv, objetivo.tolist(), log=lambda *a: None)
    out2 = np.asarray(img2)
    assert np.allclose(media2, objetivo)
    va = PJ.lab_de(out2[piel, :3].astype(float)).mean(0) - PJ.lab_de(out[piel, :3].astype(float)).mean(0)
    pide = objetivo - np.array(media)  # 10 mas clara (L*), algo mas roja y menos amarilla
    assert va[0] > 6.0 and va @ pide > 0.7 * np.linalg.norm(va) * np.linalg.norm(pide), va
    assert (out2[cuero & hay] == out[cuero & hay]).all()
    # Las ocho mudas: cada textura, de a bloques dentro de sus cartas y con su paleta corta (mas el color de afuera).
    for m in P.MUDAS:
        doc, b = patron.leer(P.ruta_muda(m))
        for k, im in enumerate(doc["images"]):
            bv = doc["bufferViews"][im["bufferView"]]
            o = bv.get("byteOffset", 0)
            tex = np.asarray(Image.open(io.BytesIO(b[o:o + bv["byteLength"]])).convert("RGB"))
            caras = [patron.acc(doc, b, p["attributes"]["TEXCOORD_0"]).astype(float)[
                patron.acc(doc, b, p["indices"]).reshape(-1, 3).astype(np.int64)]
                for p in doc["meshes"][0]["primitives"] if p.get("material", 0) == k]
            tri = np.concatenate(caras)
            uvm = tri.reshape(-1, 2)
            hay, carta, _ = P.cartas_del_atlas(uvm, np.arange(len(uvm)).reshape(-1, 3), tex.shape[0])
            assert bloques(tex, hay, carta) > 100, (m, k)
            assert len(np.unique(tex.reshape(-1, 3), axis=0)) <= P.ESTILO_COLORES + 1, (m, k)


def _dibujar_sin_torch(A):
    """hunyuan_albedo.dibujar con numpy (el suyo usa torch, que el CI no tiene): por pixel, 1 + la cara de mas cerca y sus
    baricentricas (la camara es ortografica)."""
    import personajes as PJ

    def dibujar(p, f, azimut, altura, lado):
        xy, z = A.en_pantalla(p, azimut, altura)
        cara, bar, zb = np.zeros((lado, lado), np.int64), np.zeros((lado, lado, 3)), np.full((lado, lado), -np.inf)
        for t, fil, col, l1, l2, l3 in PJ.triangulos((xy[f] * 0.5 + 0.5) * lado, lado, lado):
            zt = l1 * z[f[t, 0]] + l2 * z[f[t, 1]] + l3 * z[f[t, 2]]
            g = zt > zb[fil, col]
            zb[fil[g], col[g]], cara[fil[g], col[g]] = zt[g], t + 1
            bar[fil[g], col[g]] = np.stack([l1, l2, l3], -1)[g]
        return cara, bar
    return dibujar


def test_albedo_hornear(tmp):
    """hunyuan_albedo.py, sin la red: las camaras y el horneado. Una caja distinta en cada eje, con cada lado de un color
    "pintado" en las seis vistas fijas: de frente (azimut 0) se ve el lado de +Z, y a la derecha y a la izquierda los de
    X; horneada, cada lado queda entero de su color (de la vista que lo mira de frente, con las normales para afuera); un
    lado que ninguna vista ve (sin su camara) toma el de lo visto mas cercano. Y las vistas que se eligen: las fijas y,
    despues, solo las que dejan ver algo mas. cuadrada: la figura recortada, centrada y entera sobre blanco."""
    import hunyuan_albedo as A
    caja = trimesh.creation.box((0.6, 1.7, 0.3))
    v, f = np.asarray(caja.vertices, float), np.asarray(caja.faces, np.int64)
    lados = {"+x": (200, 40, 40), "-x": (40, 200, 40), "+y": (40, 40, 200), "-y": (200, 200, 40), "+z": (200, 40, 200),
             "-z": (40, 200, 200)}
    nf = np.cross(v[f][:, 1] - v[f][:, 0], v[f][:, 2] - v[f][:, 0])
    eje = np.abs(nf).argmax(1)
    lado = [("+" if nf[k, e] > 0 else "-") + "xyz"[e] for k, e in enumerate(eje)]
    col = np.array([lados[x] for x in lado], float)
    antes, A.dibujar = A.dibujar, _dibujar_sin_torch(A)
    try:
        p, fp = A.soldar(A.al_cubo(v), f)
        assert np.abs(np.linalg.norm(p, axis=1).max() - 0.5 * A.ESCALA) < 1e-5
        vistas = []
        for a, e, _ in A.FIJAS:
            cara, _ = A.dibujar(p, fp, a, e, 128)
            im = np.full((128, 128, 3), 127.0)
            im[cara > 0] = col[cara[cara > 0] - 1]
            vistas.append(Image.fromarray(im.astype(np.uint8)))
        medio = [tuple(np.asarray(im)[64, 64]) for im in vistas]
        assert medio[0] == lados["+z"] and medio[2] == lados["-z"] and medio[4] == lados["+y"], medio
        assert {medio[1], medio[3]} == {lados["+x"], lados["-x"]} and medio[5] == lados["-y"], medio
        partes = []
        for camaras, ims, menos in ((A.FIJAS, vistas, None), (A.FIJAS[:5], vistas[:5], "-y")):
            vn, fn, uv, tex, visto = A.hornear(v, f, camaras, ims, tam=128)
            assert np.allclose(np.sort(vn[fn].reshape(-1, 3), 0), np.sort(v[f].reshape(-1, 3), 0)), "la malla, tal cual"
            c = uv[fn].mean(1)
            sale = tex[(c[:, 1] * 128).astype(int), (c[:, 0] * 128).astype(int)].astype(float)
            n2 = np.cross(vn[fn][:, 1] - vn[fn][:, 0], vn[fn][:, 2] - vn[fn][:, 0])
            for k, e in enumerate(np.abs(n2).argmax(1)):
                x = ("+" if n2[k, e] > 0 else "-") + "xyz"[e]
                if x != menos:
                    assert np.abs(sale[k] - lados[x]).max() <= 2, (menos, x, sale[k])
            partes.append(visto)
        assert 0.6 < partes[1] < partes[0] < 1.0, partes  # sin los bordes de cada vista (BORDE), y sin el lado de abajo
        A.guardar(os.path.join(tmp, "caja_albedo.glb"), vn, fn, uv, tex)
        v2, f2 = A.leer_malla(os.path.join(tmp, "caja_albedo.glb"))
        assert len(v2) == 8 and len(f2) == 12, (len(v2), len(f2))
        assert A.elegir_vistas(p, fp, 9, 128) == list(A.FIJAS), "a una caja las seis fijas la ven entera"
        paredes = trimesh.util.concatenate([trimesh.creation.box((0.05, 1.0, 1.0), trimesh.transformations.translation_matrix(
            (x, 0.0, 0.0))) for x in (-0.4, 0.4)])  # las caras de adentro: tapadas de costado y de canto de frente
        q, fq = A.soldar(A.al_cubo(np.asarray(paredes.vertices, float)), np.asarray(paredes.faces, np.int64))
        mas = A.elegir_vistas(q, fq, 9, 128)
        assert mas[:6] == list(A.FIJAS) and 7 <= len(mas) <= 9 and all(c in A.CANDIDATAS for c in mas[6:]), mas
        assert A.elegir_vistas(q, fq, 6, 128) == list(A.FIJAS)
    finally:
        A.dibujar = antes
    figura = Image.new("RGBA", (300, 200), (0, 0, 0, 0))
    figura.paste((10, 200, 30, 255), (200, 20, 240, 180))
    q = np.asarray(A.cuadrada(figura, 100)).astype(int)
    verde = np.abs(q - (10, 200, 30)).max(-1) < 30
    ys, xs = np.nonzero(verde)
    assert q.shape == (100, 100, 3) and (q[0] == 255).all(), q.shape
    assert abs((ys.max() + ys.min()) / 2 - 49.5) <= 1 and abs((xs.max() + xs.min()) / 2 - 49.5) <= 1, (ys.min(), xs.min())
    assert abs(np.ptp(ys) / np.ptp(xs) - 4.0) < 0.4 and np.ptp(ys) >= 85, (np.ptp(ys), np.ptp(xs))


def test_albedo_grises(tmp):
    """hunyuan_albedo.grises: el metal, a la luz que tiene en la imagen. Una figura de prueba (un casco gris, el cuerpo de
    piel con un brazo a cada lado, uno hacia adelante, y dos grebas grises, del mismo albedo claro) y su imagen, girada 30
    grados, con el casco algo mas oscuro y las grebas mucho mas. La malla se gira sola hasta calzar; el casco y las grebas
    toman cada uno su luz, tambien por atras, donde la imagen no llega; la piel queda como estaba, aunque en la imagen sea
    mas clara; la cabeza sola (entera) sale igual que con el cuerpo; y sin grises no se toca nada."""
    import hunyuan_albedo as A
    import personajes as PJ
    mover = trimesh.transformations.translation_matrix
    partes = [("casco", (0.24, 0.3, 0.26), (0.0, 0.85, 0.0)), ("piel", (0.5, 0.8, 0.26), (0.0, 0.3, 0.0)),
              ("piel", (0.3, 0.1, 0.1), (0.4, 0.55, 0.0)), ("piel", (0.3, 0.1, 0.5), (-0.4, 0.55, 0.2)),
              ("piel", (0.4, 0.4, 0.2), (0.0, -0.3, 0.0)),
              ("greba", (0.16, 0.5, 0.18), (0.13, -0.75, 0.0)), ("greba", (0.16, 0.5, 0.18), (-0.13, -0.75, 0.0))]
    mallas = [trimesh.creation.box(m, mover(o)) for _, m, o in partes]
    figura = trimesh.util.concatenate(mallas)
    v, f = np.asarray(figura.vertices, float), np.asarray(figura.faces, np.int64)
    de = np.repeat([n for n, _, _ in partes], [len(m.faces) for m in mallas])
    albedo = {"casco": (150, 150, 148), "greba": (150, 150, 148), "piel": (196, 134, 98)}
    luz = {"casco": 0.8, "greba": 0.5, "piel": 1.2}  # la de la imagen contra la del albedo (en L*)
    celda = 8  # px de cada cara en la textura
    lado = int(np.ceil(np.sqrt(len(f)))) * celda
    esq = np.stack([np.arange(len(f)) % (lado // celda), np.arange(len(f)) // (lado // celda)], 1) * celda
    uv = (esq[:, None] + np.array([[1.0, 1.0], [7.0, 1.0], [1.0, 7.0]])).reshape(-1, 2) / lado
    tex = np.zeros((lado, lado, 3), np.uint8)
    for (x, y), n in zip(esq, de):
        tex[y:y + celda, x:x + celda] = albedo[n]
    v3, f3 = v[f].reshape(-1, 3), np.arange(3 * len(f)).reshape(-1, 3)
    en_imagen = {n: PJ.rgb_de_lab(PJ.lab_de(np.array(c, float)) * [luz[n], 1.0, 1.0]) for n, c in albedo.items()}

    def luces(t):  # L* de cada cara (en el medio de la suya), sobre la de su albedo
        c = np.clip((uv[f3].mean(1) * lado).astype(int), 0, lado - 1)
        return PJ.lab_de(t[c[:, 1], c[:, 0]].astype(float))[:, 0] / np.array([PJ.lab_de(np.array(albedo[n], float))[0] for n in de])
    antes, A.dibujar = A.dibujar, _dibujar_sin_torch(A)
    try:
        p = A.al_cubo(v)
        cara, _ = A.dibujar(p, f, 30, 0, 400)
        im = np.zeros((400, 400, 4), np.uint8)
        im[cara > 0] = np.column_stack([np.array([en_imagen[n] for n in de])[cara[cara > 0] - 1],
                                        np.full((cara > 0).sum(), 255)]).astype(np.uint8)
        ys, xs = np.nonzero(cara)
        im = Image.fromarray(im[ys.min():ys.max() + 1, xs.min():xs.max() + 1]).resize((600, 1100))
        im = im.resize((round(1100 * (np.ptp(xs) + 1) / (np.ptp(ys) + 1)), 1100))
        a, calce = A.girada(*A.soldar(p, f), np.asarray(im)[..., 3] > 127)
        assert abs(a - 30) <= 4 and calce > 0.95, (a, calce)
        sale = luces(A.grises(v3, f3, uv, tex, im, log=lambda *x: None))
        for n in luz:
            quiere = min(luz[n], 1.0) ** A.GRIS_PARTE if n != "piel" else 1.0
            assert np.abs(sale[de == n] - quiere).max() < 0.03, (n, quiere, sale[de == n])
        k = np.repeat(de == "casco", 3)
        solo = A.grises(v3[k], np.arange(k.sum()).reshape(-1, 3), uv[k], tex, im, (v, f), log=lambda *x: None)
        assert np.abs(luces(solo)[de == "casco"] - luz["casco"] ** A.GRIS_PARTE).max() < 0.03, luces(solo)[de == "casco"]
        de_piel = np.full_like(tex, albedo["piel"])
        assert A.grises(v3, f3, uv, de_piel, im, log=lambda *x: None) is de_piel
    finally:
        A.dibujar = antes


def test_protagonista_bloques(tmp):
    """protagonista.color_de_bloques, llevar_piel y caras_de_cabeza: el color de cada bloque. En el borde de dos materiales
    (la piel y el cuero), el que mas lo llena, y no una mezcla; entre las laminas de una coraza (el mismo tono, con sus
    rendijas oscuras), la media; en la cabeza, siempre el que mas lo llena. Y que caras van con la cabeza."""
    import personajes as PJ
    import protagonista as P
    laminas, rendija, medio = (48.0, 3.0, 9.0), (22.0, 4.0, 10.0), (38.0, 3.0, 9.0)
    piel, cuero, entre = (55.0, 22.0, 30.0), (24.0, 8.0, 12.0), (42.0, 16.0, 22.0)
    pal = np.array([laminas, rendija, medio] + [(90.0, 0.0, 0.0)] * (P.CABEZA_COLORES - 3) + [laminas, rendija, medio, piel, cuero, entre])
    k = P.CABEZA_COLORES
    bloques = [([laminas] * 6 + [rendija] * 3, (k, k + 1), k + 2),  # una hilera con su rendija: la media de las dos
               ([laminas] * 9, (k, k + 1), k), ([rendija] * 9, (k + 1, k + 1), k + 1),
               ([piel] * 5 + [cuero] * 4, (k + 3, k + 4), k + 3),  # el borde de un cinturon
               ([cuero] * 5 + [piel] * 4, (k + 4, k + 3), k + 4),
               ([laminas] * 6 + [rendija] * 3, (0, 1), 0)]  # lo mismo que el primero, en la cabeza
    bloque = np.repeat(np.arange(len(bloques)), 9)
    lab = np.array([c for m, _, _ in bloques for c in m])
    color = np.concatenate([np.where((np.array(m) == np.array(m[0])).all(1), *de) for m, de, _ in bloques])
    sale = P.color_de_bloques(bloque, color, lab, pal)
    assert sale.tolist() == [q for _, _, q in bloques], sale.tolist()
    # Y la piel de una muda, llevada a la de otra: se corre la piel, clara y en sombra, y el resto no. Un tono que no es de
    # piel (el de un casco) no mueve nada.
    colores = np.array([piel, (40.0, 24.0, 28.0), laminas, (17.0, 0.0, 5.0)])
    otra = P.llevar_piel(colores, np.array(piel), (50.0, 25.0, 29.0))
    assert np.allclose(otra - colores, [[-5.0, 3.0, -1.0]] * 2 + [[0.0, 0.0, 0.0]] * 2), otra
    for tono, a in ((np.array((56.0, 10.0, 17.0)), piel), (None, piel), (np.array(piel), None)):
        assert P.llevar_piel(colores, tono, a) is colores, tono
    # Las caras que van con la cabeza: las suyas y, de las del tronco, las que quedan sobre el corte del cuello (la solapa
    # de un gorro salia con el color del cuerpo entero), menos la piel de los hombros. El cuello, en el origen; la cabeza,
    # a 20 cm: el corte, a 11.
    casos = [("la cabeza, bajo el corte", (0.0, 0.05, 0.1), "z", 0, True), ("la solapa del gorro", (0.12, 0.13, 0.0), "x", 1, True),
             ("la nuca", (0.0, 0.13, -0.05), "y", 1, True), ("la piel de un hombro", (-0.12, 0.13, 0.0), "y", 1, False),
             ("un gorro alto, mirando arriba", (0.12, 0.30, 0.0), "y", 1, True), ("el pecho", (0.0, 0.05, 0.1), "z", 1, False),
             ("un brazo en alto", (0.3, 0.3, 0.0), "x", 2, False)]
    tri = {"x": [(0, 0, 0), (0, 1, 0), (0, 0, 1)], "y": [(0, 0, 0), (0, 0, 1), (1, 0, 0)], "z": [(0, 0, 0), (1, 0, 0), (0, 1, 0)]}
    v0 = np.array([np.array(c) + 0.01 * (np.array(tri[eje], float) - 1.0 / 3.0) for _, c, eje, _, _ in casos]).reshape(-1, 3)
    d = dict(v0=v0 / 1.6, f=np.arange(len(v0)).reshape(-1, 3), s=2.0, k=0.8)  # la malla, a otra escala: s * k metros por unidad
    antes, PJ.articulacion = PJ.articulacion, lambda _, nm: np.array([0.0, {"neck_01": 0.0, "head": 0.2}[nm], 0.0]) / 1.6
    try:
        van = P.caras_de_cabeza(d, np.array([r for _, _, _, r, _ in casos]))
    finally:
        PJ.articulacion = antes
    assert van.tolist() == [q for *_, q in casos], [n for (n, *_, q), x in zip(casos, van) if x != q]


def test_protagonista_albedo(tmp):
    """protagonista.textura_de_albedo: del albedo de una muda a su textura en el juego. La malla de la base, con una
    pintada de prueba (cada triangulo de un color liso, segun su lugar: el pelo atras, la piel, la faja, el pantalon y
    el reves del paño que cuelga): la malla sale tal cual, cada bloque de un color y con la paleta corta, y cada cara, del
    color de su lugar y de su lado (el paño tiene un par de centimetros de grueso), tambien las que el atlas deja de
    canto o tapadas por otra: esas van de un solo color. El tono de la piel sale de la cara; con el de otra muda, la
    piel va a el y lo demas no cambia. Y con que se pinta cada muda (para_pintar): su malla, su imagen y, las que tienen
    hoja de vistas, la espalda."""
    import patron
    import personajes as PJ
    import protagonista as P
    me = trimesh.load(os.path.join(P.ORIGEN["base"], "modelos", "base.glb"), force="mesh", process=False)
    v, f = np.asarray(me.vertices, float), np.asarray(me.faces, np.int64)
    colores = {"piel": (196, 134, 98), "pelo": (22, 20, 20), "faja": (170, 156, 124), "pantalon": (44, 52, 46),
               "reves": (40, 90, 190)}

    def normales(t):
        n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
        return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)

    def prenda(p, n):  # la de cada cara (su centro y su normal), en las unidades de la malla (de -1 a 1 de alto, a +Z)
        y, z = p[:, 1], p[:, 2]
        out = np.full(len(p), "piel", dtype=object)
        out[(y > 0.70) & (z < 0.0)] = "pelo"
        out[(np.abs(p[:, 0]) < 0.24) & (y > 0.0) & (y <= 0.10)] = "faja"
        out[(np.abs(p[:, 0]) < 0.24) & (y > -0.25) & (y <= 0.0)] = "pantalon"
        cuelga = (np.abs(p[:, 0]) < 0.10) & (y > -0.25) & (y <= 0.0) & (z > 0.08)
        out[cuelga] = np.where(n[cuelga, 2] > 0.0, "faja", "reves")
        return out
    de = prenda(v[f].mean(1), normales(v[f]))
    lado, celda = int(np.ceil(np.sqrt(len(f)))), 4  # una celda de texeles por triangulo
    tex = np.zeros((lado * celda, lado * celda, 3), np.uint8)
    k = np.arange(len(f))
    for a in range(celda):
        for b in range(celda):
            tex[(k // lado) * celda + a, (k % lado) * celda + b] = np.array([colores[x] for x in de])
    esq = np.array([[0.25, 0.25], [0.75, 0.25], [0.25, 0.75]])
    uv = np.stack([(k % lado)[:, None] + esq[None, :, 0], (k // lado)[:, None] + esq[None, :, 1]], -1).reshape(-1, 2) / lado
    ruta = os.path.join(tmp, "base_albedo.glb")
    trimesh.Trimesh(v[f].reshape(-1, 3), np.arange(3 * len(f)).reshape(-1, 3), process=False, visual=trimesh.visual.TextureVisuals(
        uv=np.column_stack([uv[:, 0], 1.0 - uv[:, 1]]), image=Image.fromarray(tex))).export(ruta)
    os.makedirs(os.path.join(tmp, "modelos"), exist_ok=True)
    with open(os.path.join(tmp, "modelos", "p%02d.glb" % P.NUM["base"]), "wb") as fh:
        fh.write(patron.glb_mallas([("base", *P.decimar(v, f, P.TRIS_MUDA))], "prueba"))
    antes = PJ.FUENTES, P.MUESTRAS
    PJ.FUENTES, P.MUESTRAS = tmp, 2
    try:
        d = PJ.armar_persona(P.NUM["base"], lambda *a: None, pose_a=True, plantilla=P.plantilla(), estatura_m=P.ESTATURA,
                             hombro_malla=P.SUELO + PJ.HOMBRO_ESTATURA * (P.CORONILLA - P.SUELO))
        im, v1, f1, j1, w1, uv1, tono = P.textura_de_albedo(d, ruta, log=lambda *a: None)
        otra = np.array(tono) + np.array([9.0, 4.0, -5.0])
        im2, _, f2, _, _, uv2, tono2 = P.textura_de_albedo(d, ruta, otra.tolist(), log=lambda *a: None)
    finally:
        PJ.FUENTES, P.MUESTRAS = antes
    assert np.allclose(v1[f1], d["v"][d["f"]]) and len(j1) == len(w1) == len(uv1) == len(v1), "la malla, tal cual"
    t1, t2 = np.asarray(im), np.asarray(im2)
    assert t1.shape == (PJ.TEX, PJ.TEX, 4) and (t1[..., 3] == 255).all()
    assert len(np.unique(t1.reshape(-1, 4), axis=0)) <= P.ESTILO_COLORES + 1
    hay, carta, _ = P.cartas_del_atlas(uv1, f1, PJ.TEX)
    B, enteros = P.ESTILO_BLOQUE, 0
    for y in range(0, PJ.TEX - B + 1, B):
        for x in range(0, PJ.TEX - B + 1, B):
            c = carta[y:y + B, x:x + B]
            if hay[y:y + B, x:x + B].all() and (c == c[0, 0]).all():
                assert (t1[y:y + B, x:x + B] == t1[y, x]).all(), (y, x)
                enteros += 1
    assert enteros > 1000, enteros
    # Cada cara, del color de su lugar: el de su centro en la malla de la muda (salvo justo en el borde de una prenda).
    tri = d["v0"][d["f"]]
    area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
    nt = normales(tri)
    quiere = prenda(tri.mean(1), nt)
    junto = (np.abs(nt[:, 2]) < 0.3) & np.isin(quiere, ("faja", "reves"))  # el canto del paño, y lo que esta a menos de
    for q in 0.03 * np.vstack([np.eye(3), -np.eye(3)]):  # 3 cm de otra prenda
        junto |= prenda(tri.mean(1) + q, nt) != quiere

    def sale(t, uv_, f_):
        c = np.clip((uv_[f_].mean(1) * PJ.TEX).astype(int), 0, PJ.TEX - 1)
        return t[c[:, 1], c[:, 0], :3].astype(float)
    s1 = sale(t1, uv1, f1)
    bien = np.abs(s1 - np.array([colores[x] for x in quiere], float)).max(1) <= 3.0
    assert area[bien & ~junto].sum() >= 0.999 * area[~junto].sum(), area[bien & ~junto].sum() / area[~junto].sum()
    reves = (quiere == "reves") & ~junto
    assert reves.sum() >= 5 and bien[reves].all(), (reves.sum(), bien[reves].mean())
    # Y entera, no solo su centro: en quince puntos (una cara que el atlas tapa con otra salia con un pedazo de su color).
    b15 = np.array([[i + 1, j + 1, 7 - i - j] for i in range(5) for j in range(5 - i)], float) / 9.0
    u15 = np.clip((np.einsum("bk,nkc->nbc", b15, uv1[f1]) * PJ.TEX).astype(int), 0, PJ.TEX - 1)
    s15 = t1[u15[..., 1], u15[..., 0], :3].astype(float)
    parte = (np.abs(s15 - np.array([colores[x] for x in quiere], float)[:, None]).max(-1) <= 3.0).mean(1)
    lejos = ~junto & (area > 1e-9)
    assert parte[lejos].min() >= 0.6, (int((parte[lejos] < 0.6).sum()), parte[lejos].min())
    # De un solo color, solo las que lo necesitan; en la cabeza, casi ninguna: ahi mandan los bloques.
    planas, cabeza = (uv1[f1] == uv1[f1][:, :1]).all((1, 2)), PJ.despliegue(d)[1] == 0
    assert 20 <= planas.sum() <= 0.1 * len(f1) and planas[cabeza].mean() < 0.02, (planas.sum(), planas[cabeza].sum())
    assert np.linalg.norm(np.array(tono) - PJ.lab_de(np.array(colores["piel"], float))) < 1.5, tono
    assert np.allclose(tono2, tono), "el tono que mide es el suyo, no el de la otra"
    dif = PJ.lab_de(sale(t2, uv2, f2)) - PJ.lab_de(s1)
    piel = (quiere == "piel") & bien & ~junto
    assert np.abs(np.median(dif[piel], axis=0) - (9.0, 4.0, -5.0)).max() < 1.0, np.median(dif[piel], axis=0)
    assert np.abs(dif[(quiere != "piel") & bien & ~junto]).max() < 0.5
    for n in P.MUDAS:
        t = P.para_pintar(n)
        ims = t["imagenes"]
        assert os.path.exists(t["malla"]) and t["salida"] == P.pintada(n) and len(ims) == 1 + (P.ESPALDA[n] == n), (n, len(ims))
        assert min(ims[0].size) >= 1700 and all(im_.height >= 1000 for im_ in ims), (n, [i.size for i in ims])
    # Las cabezas que el juego elige, pintadas ademas de cerca: la malla, del cuello para arriba y sin los hombros.
    elige = {P.PIEZAS_DE.get(n, {}).get(P.CABEZA, n) for n in P.MUDAS[:P.ELEGIBLES[P.CABEZA]]}
    assert set(P.CABEZAS) == elige, (sorted(P.CABEZAS), sorted(elige))
    for n in P.CABEZAS:
        t = P.para_pintar_cabeza(n)
        vc, fc = t["malla"]
        ve, fe = t["entera"]
        assert vc[:, 1].max() == ve[:, 1].max() and vc[:, 1].min() < P.menton(ve, fe) - 0.01, (n, "con el menton", vc[:, 1].min())
        assert np.ptp(vc[:, 1]) < 0.6 and np.ptp(vc[:, 0]) < 2.0 * P.CABEZA_LADO + 0.1 and len(fc) > 400, (n, np.ptp(vc, axis=0))
        assert fc.max() == len(vc) - 1 and t["salida"] == P.pintada_cabeza(n) and 0.15 < t["alto"] < 0.3, n


def test_protagonista_menton(tmp):
    """protagonista.menton y el corte del cuello: las ocho mudas, a la misma escala por su cara, y cada cabeza con la suya
    entera. En una figura de prueba, el menton es donde la cara sale del cuello, tambien con hombreras y un gorro alto. En
    los GLB del juego, los ocho mentones a la altura del de la base (con la escala por el borde de los hombros, el de la
    de hierro quedaba 10 cm mas abajo: su corte caia en los ojos, y con otra cabeza se le veian dos caras), y con la
    cabeza no se va la piel de los hombros, que mira arriba (la de hierro se llevaba 333 cm2; las orejeras de un gorro, que
    cuelgan ahi, miran a los lados)."""
    import patron
    import protagonista as P
    mover = trimesh.transformations.translation_matrix
    cuerpo = [trimesh.creation.box(m, mover(o)) for m, o in (
        ((0.8, 1.5, 0.3), (0.0, -0.25, 0.0)), ((0.12, 0.3, 0.12), (0.0, 0.55, 0.0)),  # el tronco (hasta 0.5) y el cuello
        ((0.18, 0.3, 0.2), (0.0, 0.78, 0.04)))]  # la cabeza: de 0.63 a 0.93, y la cara sale 8 cm del cuello
    ropa = [trimesh.creation.box(m, mover(o)) for m, o in (
        ((0.3, 0.14, 0.4), (0.45, 0.55, 0.0)), ((0.3, 0.14, 0.4), (-0.45, 0.55, 0.0)), ((0.24, 0.3, 0.26), (0.0, 1.0, 0.0)))]
    for partes in (cuerpo, cuerpo + ropa):
        t = trimesh.util.concatenate(partes)
        assert abs(P.menton(np.asarray(t.vertices, float), np.asarray(t.faces)) - 0.63) <= 0.011
    altos = {}
    for n in P.MUDAS:
        doc, bb = patron.leer(P.ruta_muda(n))
        ps = []
        for pr in doc["meshes"][0]["primitives"][:2]:
            v = patron.acc(doc, bb, pr["attributes"]["POSITION"]).astype(float)
            ps.append((np.column_stack([-v[:, 2], v[:, 1], v[:, 0]]), patron.acc(doc, bb, pr["indices"]).reshape(-1, 3).astype(int)))
        (vc, fc), (vt, ft) = ps  # la cabeza y el torso
        altos[n] = P.menton(np.vstack([vc, vt]), np.vstack([fc, ft + len(vc)]), (1.30, 1.70))
        t = vc[fc]
        c, m = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), t.mean(1)
        doble = np.linalg.norm(c, axis=1)
        hombro = (np.abs(m[:, 0]) > 0.12) & (m[:, 1] < altos[n] + 0.06) & (c[:, 1] > 0.5 * doble)
        assert 0.5e4 * doble[hombro].sum() < 60.0, (n, 0.5e4 * doble[hombro].sum())  # cm2
    assert max(abs(h - altos["base"]) for h in altos.values()) <= 0.02, altos


def test_hornear_cascara(tmp):
    """lowres --cascara: en una malla con grosor, lo diezmado queda entre la cara de afuera y la de adentro (oscura,
    porque ninguna vista de la pintada la ve: la pared de fieltro de una yurta). Sin cascara, cada texel toma lo mas
    cercano (la cara de adentro); con cascara, lo que mira para su lado (la de afuera), aunque quede mas lejos; si nada
    mira para su lado, lo mas cercano, como sin cascara. convertir la usa con textura."""
    v = np.array([[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [1.0, 1.0, 0.0], [0.0, 1.0, 0.0]])  # un cuadrado que mira a +z
    f = np.array([[0, 1, 2], [0, 2, 3]])
    uv = v[:, :2] * 0.9 + 0.05
    g = np.stack(np.meshgrid(np.linspace(0.0, 1.0, 60), np.linspace(0.0, 1.0, 60)), -1).reshape(-1, 2)
    p = np.vstack([np.column_stack([g, np.full(len(g), 0.03)]),    # la cara de afuera, 3 cm adelante
                   np.column_stack([g, np.full(len(g), -0.01)])])  # la de adentro, 1 cm atras
    claro, oscuro = [220.0, 205.0, 180.0], [40.0, 30.0, 20.0]
    c = np.vstack([np.tile(claro, (len(g), 1)), np.tile(oscuro, (len(g), 1))])
    n = np.vstack([np.tile([0.0, 0.0, 1.0], (len(g), 1)), np.tile([0.0, 0.0, -1.0], (len(g), 1))])
    centro = (slice(8, 24), slice(8, 24))
    sin = np.asarray(lowres._hornear(v, f, uv, p, c, 32), float)[centro]
    con = np.asarray(lowres._hornear(v, f, uv, p, c, 32, n), float)[centro]
    assert np.abs(sin - oscuro).max() < 1.0, sin.mean(axis=(0, 1))
    assert np.abs(con - claro).max() < 1.0, con.mean(axis=(0, 1))
    nadie = np.asarray(lowres._hornear(v, f, uv, p, c, 32, np.tile([0.0, 0.0, -1.0], (len(p), 1))), float)[centro]
    assert np.allclose(nadie, sin), "si nada mira para su lado, lo mas cercano"
    src = os.path.join(tmp, "vasija_cascara.glb")
    fuente_trellis(src)
    data, inf = lowres.convertir(src, (0.35, 0.5, 0.35), 400, girar=90, nombre="prueba", textura=64, cascara=True)
    gl, _, _ = faces_of(data)
    assert inf["textura"] == 64 and gl.triangulos() == inf["tris"] and len(gl.imagenes()) == 1, inf


def test_campamento(tmp):
    """campamento.py: la ganancia lleva el percentil PERCENTIL de cada canal de la pintada al de la cosa en su imagen (el
    fondo liso no cuenta), entre GANANCIA; cada modelo de MODELOS tiene su malla, su imagen y su pintada en
    arte/fuentes/campamento, su id en el inventario y, en el manifiesto, las opciones con que entro (su giro, su alisado,
    la textura de 256 px y la cascara)."""
    import campamento as C
    rng = np.random.default_rng(7)
    crema = np.array([214.0, 199.0, 172.0])
    img = np.full((120, 120, 3), 255, np.uint8)  # el fondo blanco, como en las imagenes de Gemini
    img[20:100, 20:100] = np.clip(crema + rng.normal(0.0, 6.0, (80, 80, 3)), 0, 255).astype(np.uint8)
    ruta = os.path.join(tmp, "crema.png")
    Image.fromarray(img).save(ruta)
    obj = C.objeto(ruta)
    assert len(obj) == 80 * 80 and np.abs(obj.mean(axis=0) - crema).max() < 2.0, (len(obj), obj.mean(axis=0))
    pardo = np.clip(0.7 * crema + rng.normal(0.0, 6.0, (5000, 3)), 0.0, 255.0)
    g = C.ganancia(pardo, obj)
    assert np.abs(np.percentile(pardo * g, C.PERCENTIL, axis=0) - np.percentile(obj, C.PERCENTIL, axis=0)).max() < 0.5, g
    assert (C.ganancia(pardo * 0.1, obj) == C.GANANCIA[1]).all(), "a lo sumo GANANCIA[1]"
    items, _ = inventario.load()
    ids = {it["id"] for it in items}
    man = json.load(open(os.path.join(HERE, "..", "..", "arte", "modelos", "models_manifest.json"), encoding="utf-8"))["models"]
    for nombre, (mid, girar, alisar) in C.MODELOS.items():
        for sub, ext in (("modelos", ".glb"), ("imagenes", ".jpg"), ("pintadas", ".glb")):
            assert os.path.isfile(os.path.join(C.FUENTE, sub, nombre + ext)), (nombre, sub)
        assert mid in ids, mid
        par = man[mid]["params"]
        assert par["girar"] == girar and par.get("alisar", 0.0) == alisar, (mid, par)
        assert par.get("textura") == C.TEXTURA and par.get("cascara") is True, (mid, par)


def test_titulo(tmp):
    """La pantalla de inicio (src/game/title_scene.c): el video (assets/ui/fondo_titulo.gif) es de 320 x 180, con a lo
    sumo 256 colores en todos sus cuadros (el juego los guarda como indices de esa paleta), y vuelve sin saltar: del
    ultimo cuadro al primero cambia lo que de un cuadro al siguiente. El logo (assets/ui/logo.glb, de titulo.py) mide 2 m
    de ancho, con a lo sumo titulo.TRIS triangulos y su textura de a lo sumo 256 px, y sin la luz horneada (los
    vertices, blancos: en la pantalla mira a la camara)."""
    import titulo
    gif = Image.open(os.path.join(HERE, "..", "..", "assets", "ui", "fondo_titulo.gif"))
    assert gif.size == (320, 180) and gif.n_frames >= 60, (gif.size, gif.n_frames)
    cuadros = []
    for k in range(gif.n_frames):
        gif.seek(k)
        cuadros.append(np.asarray(gif.convert("RGB")).astype(np.int32))
    todos = np.concatenate([(f[..., 0] << 16 | f[..., 1] << 8 | f[..., 2]).ravel() for f in cuadros])
    assert len(np.unique(todos)) <= 256, len(np.unique(todos))
    pasos = [np.abs(cuadros[k + 1] - cuadros[k]).mean() for k in range(len(cuadros) - 1)]
    vuelta = np.abs(cuadros[0] - cuadros[-1]).mean()
    assert vuelta <= 1.25 * max(pasos), (vuelta, max(pasos))
    with open(titulo.SALIDA, "rb") as f:
        g, pos, col = faces_of(f.read())
    lo, hi = pos.reshape(-1, 3).min(axis=0), pos.reshape(-1, 3).max(axis=0)
    assert g.triangulos() <= titulo.TRIS and abs((hi[2] - lo[2]) - titulo.MEDIDAS[0]) < 0.02, (g.triangulos(), hi - lo)
    assert all(w <= 256 and h <= 256 for _, w, h in g.imagenes()) and col.min() >= 254, (g.imagenes(), col.min())


def test_optimizar(tmp):
    """optimizar.py: soldar no cambia nada de lo que se ve (cada esquina queda con todos sus atributos, byte a byte);
    simplificar baja lo plano y deja la punta, con el desvio medido (la superficie de antes a la nueva) dentro de
    DESVIO_MAX veces el error, aunque meshoptimizer se coma la punta (lo que paso con el pico del muro de piedra: la
    vuelta siguiente la deja fija); y un GLB de lowres sale con menos o los mismos triangulos, anotado, sin volver a
    simplificarse (el error se sumaria). Los cuerpos de clase y el protagonista no se tocan."""
    import optimizar as O
    # desvio: distancias conocidas a un triangulo
    v = np.array([[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 0.0, 1.0]])
    p = np.array([[0.2, 0.5, 0.2], [2.0, 0.0, 0.0], [0.5, 0.0, 0.5], [-1.0, 0.0, -1.0]])
    assert np.allclose(O.desvio(p, v, np.array([[0, 1, 2]])), [0.5, 1.0, 0.0, np.sqrt(2.0)]), O.desvio(p, v, np.array([[0, 1, 2]]))
    # una grilla plana de 1,2 m con una punta de 30 cm en el medio
    n, h = 24, 0.05
    xs = np.arange(n + 1) * h
    pos = np.array([[x, 0.0, z] for z in xs for x in xs], np.float32)
    punta = (n // 2) * (n + 1) + n // 2
    pos[punta, 1] = 0.3
    caras = []
    for i in range(n):
        for j in range(n):
            a, b = i * (n + 1) + j, i * (n + 1) + j + 1
            caras += [[a, a + n + 1, b], [b, a + n + 1, b + n + 1]]
    idx = np.array(caras, np.int64).reshape(-1)
    nada = np.zeros((len(pos), 1), np.float32)
    error = 0.004
    hecho, medido = O.simplificar(idx, pos, nada, [0.0], error, 4)
    assert len(hecho) < len(idx) // 4 and punta in hecho, (len(hecho) // 3, len(idx) // 3)
    assert medido <= O.DESVIO_MAX * error, medido
    # meshoptimizer se come la punta en la primera vuelta: la siguiente la deja fija y queda
    real, vueltas = O._simplificar_una, []

    def come_la_punta(idx_, pos_, attrs, pesos, error_m, min_tris, fijos):
        out, err = real(idx_, pos_, attrs, pesos, error_m, min_tris, fijos)
        vueltas.append(int(fijos.sum()))
        if not fijos.any():
            otros = np.setdiff1d(np.unique(out), [punta])
            cerca = otros[np.argmin(np.linalg.norm(pos_[otros] - pos_[punta] * [1, 0, 1], axis=1))]
            out = np.where(out == punta, cerca, out).reshape(-1, 3)
            out = out[(out[:, 0] != out[:, 1]) & (out[:, 1] != out[:, 2]) & (out[:, 0] != out[:, 2])].reshape(-1)
        return out.astype(np.uint32), err

    O._simplificar_una = come_la_punta
    try:
        hecho, medido = O.simplificar(idx, pos, nada, [0.0], error, 4)
    finally:
        O._simplificar_una = real
    assert len(vueltas) >= 2 and vueltas[0] == 0 and vueltas[-1] > 0, vueltas
    assert len(hecho) < len(idx) // 4 and punta in hecho and medido <= O.DESVIO_MAX * error, (len(hecho) // 3, medido)
    # soldar: cada esquina con todos sus atributos, igual
    src = os.path.join(tmp, "vasija_optimizar.glb")
    fuente_trellis(src)
    data, _ = lowres.convertir(src, (0.35, 0.5, 0.35), 400, girar=90, nombre="prueba", textura=64)
    js, bn = O.leer_bytes(data)
    _, at, idx0 = O.primitiva(js, bn)
    assert idx0 is None, "lowres escribe tres vertices por cara"
    at2, idx2 = O.soldar(at, idx0)
    assert len(at2["POSITION"]) < len(at["POSITION"]), (len(at2["POSITION"]), len(at["POSITION"]))
    for k in at:
        assert np.array_equal(at2[k][idx2], at[k]), k
    at3, idx3 = O.compactar(at2, idx2)

    def esquinas(a, ix):
        return sorted(b"".join(a[k][c].tobytes() for c in cara for k in sorted(a)) for cara in ix.reshape(-1, 3).tolist())

    assert esquinas(at3, idx3) == esquinas(at, np.arange(len(at["POSITION"]))), "compactar cambia lo que se ve"
    # el GLB: menos o los mismos triangulos, anotado y sin volver a simplificarse
    ruta = os.path.join(tmp, "vasija_lowres.glb")
    with open(ruta, "wb") as fh:
        fh.write(data)
    hecho, inf = O.optimizar_glb("utileria.prueba.vasija", ruta)
    js2, bn2 = O.leer_bytes(hecho)
    _, at4, idx4 = O.primitiva(js2, bn2)
    assert inf["tris"] <= inf["tris_antes"] and len(idx4) // 3 == inf["tris"], inf
    assert len(at4["POSITION"]) == inf["vertices"] < inf["vertices_antes"], inf
    assert js2["asset"]["extras"]["optimizado"]["tris_antes"] == inf["tris_antes"], js2["asset"]
    with open(ruta, "wb") as fh:
        fh.write(hecho)
    # con piel y la luz horneada cara por cara, sin indices (los brutos): el juego la saca por cara, y queda como esta
    js3 = json.loads(json.dumps(js))
    js3["skins"] = [{"joints": [0]}]
    texto = json.dumps(js3).encode("utf-8")
    texto += b" " * (-len(texto) % 4)
    piel = os.path.join(tmp, "vasija_piel.glb")
    with open(piel, "wb") as fh:
        fh.write(struct.pack("<4sII", b"glTF", 2, 28 + len(texto) + len(bn)) + struct.pack("<I4s", len(texto), b"JSON") + texto
                 + struct.pack("<I4s", len(bn), b"BIN\x00") + bn)
    for mid, r, por in (("utileria.prueba.vasija", ruta, "ya optimizada"), ("personaje.base.cuerpo_comun", ruta, "como esta"),
                        ("personaje.narrativo.protagonista", ruta, "como esta"), ("personaje.prueba.piel", piel, "cara por cara")):
        try:
            O.optimizar_glb(mid, r)
            raise AssertionError(mid + ": se optimizo")
        except O.OptimizarError as e:
            assert por in str(e), (mid, str(e))


def main():
    tests = [test_convertir, test_convertir_textura, test_rotar_y_escala, test_check_model, test_cline, test_traer, test_suave, test_refs_anigen,
             test_refs_anigen_registro, test_adaptar_oga, test_animales, test_animales_fantasma, test_capa_de_afuera,
             test_tapar_rendijas, test_sanear, test_girar_casco, test_cabeza_signo, test_abertura, test_forro, test_penetran,
             test_asoman, test_contacto, test_regla_casco, test_glb_mallas, test_medir_paso, test_rigs_cuaterniones,
             test_rigs_hombros_y_asiento, test_rigs_cabeza_al_suelo, test_rigs_suavizar_pesos, test_jinete,
             test_personajes_mascara, test_personajes_uno_a_uno, test_personajes_atlas, test_personajes_membranas,
             test_personajes_espaldas, test_personajes_pintada, test_personajes_visto_pintada,
             test_personajes_colores_pintados, test_personajes_calibrar_pintada, test_hunyuan_sin_verde,
             test_hunyuan_lado_de, test_hunyuan_imagen_propia, test_animales_calibrar, test_hunyuan_rasterizar,
             test_remar_remo_de_pie, test_puentes, test_puentes_cimiento, test_murallas, test_murallas_vano,
             test_alisar_aristas, test_personajes_tela_delgada, test_personajes_gemelas, test_personajes_piel_de_manos,
             test_rigs_escribir_textura, test_brutos_quitar_humo, test_brutos_hornear, test_posturas,
             test_protagonista_partir, test_protagonista_tapar, test_protagonista_mudas, test_jinete_holgura,
             test_humanoide_no_pisa_al_protagonista, test_protagonista_faldon, test_protagonista_hoja,
             test_hornear_cascara, test_campamento, test_titulo, test_optimizar, test_protagonista_brazos,
             test_protagonista_estilo, test_albedo_hornear, test_protagonista_albedo, test_albedo_grises,
             test_protagonista_bloques, test_protagonista_menton]
    failed = 0
    tmp = tempfile.mkdtemp(prefix="modelos-")
    try:
        for t in tests:
            try:
                t(tmp)
                print(f"ok   {t.__name__}")
            except Exception:
                failed += 1
                print(f"FAIL {t.__name__}")
                traceback.print_exc()
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print(f"{len(tests) - failed}/{len(tests)} pruebas de la tuberia de modelos")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
