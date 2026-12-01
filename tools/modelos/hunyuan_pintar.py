#!/usr/bin/env python3
"""Las personas de la estepa pintadas con Hunyuan3D-2 Paint (https://github.com/Tencent-Hunyuan/Hunyuan3D-2, con la
Tencent Hunyuan 3D 2.0 Community License, como sus mallas), en un cuaderno de Kaggle con la GPU gratis (T4).

Cada malla de arte/fuentes/personajes/modelos (la de Hunyuan3D, tal cual: sus triangulos no cambian) se pinta desde su
imagen de frente (imagenes/pNN.jpg con su mascara). Hunyuan3D-2 Paint genera seis vistas sobre la geometria de la misma
malla (frente, costados, espalda, arriba y abajo) y las hornea en una textura. De cada persona queda pintadas/pNN.glb:
la malla con su UV y la textura en JPEG de TAM x TAM. personajes.py toma de ahi lo que no se ve de frente (textura, 2c).

Sin token ni computador: en un cuaderno de Kaggle (la cuenta, con el telefono verificado; en Settings, GPU T4 e
Internet), una sola celda

  !wget -q https://raw.githubusercontent.com/amaturanas-sys/Scavenger/<rama>/tools/modelos/hunyuan_pintar.py \\
      -O pintar.py && python pintar.py --aviso <tema> [numeros]

y Save Version (Save & Run All) la corre en segundo plano. Baja las mallas y las imagenes de la rama main del repo,
avisa al tema de ntfy.sh (el comienzo, los errores) y sube lo pintado cada LOTE personas a litterbox, con su enlace en
el tema. Despues, cada zip abierto en una carpeta:

  python3 tools/modelos/hunyuan_pintar.py traer <carpeta>   # a arte/fuentes/personajes/pintadas
"""
import io
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
CRUDO = "https://raw.githubusercontent.com/amaturanas-sys/Scavenger/main/arte/fuentes/personajes/"
HUNYUAN = "https://github.com/Tencent-Hunyuan/Hunyuan3D-2"
PINTADAS = os.path.join(ROOT, "arte", "fuentes", "personajes", "pintadas")
TAM = 1024  # el lado de la textura que se guarda (Hunyuan3D-2 Paint la hornea de 2048)


NTFY = "https://ntfy.sh/"
LITTERBOX = "https://litterbox.catbox.moe/resources/internals/api.php"
LOTE = 10  # cada cuantas personas se sube lo pintado


def sh(c):
    print("+", c, flush=True)
    r = subprocess.run(c, shell=True, capture_output=True, text=True)
    print(r.stdout[-3000:], r.stderr[-3000:], flush=True)
    if r.returncode:
        raise RuntimeError("%s -> %d: %s" % (c, r.returncode, (r.stdout + r.stderr)[-1500:]))
    return r.stdout.strip()


def avisar(tema, texto):
    """Un aviso al tema de ntfy.sh, si hay: Claude lo lee desde su sesion, sin cuenta ni token."""
    print("aviso:", texto, flush=True)
    if tema:
        subprocess.run(["curl", "-sS", "-m", "60", "--data-binary", texto[:3900], NTFY + tema], check=False)


def entregar(tema, nombre, archivos):
    """Los archivos en un zip, a litterbox (catbox.moe: se borra a las 72 horas), y su enlace, al tema."""
    import zipfile
    ruta = os.path.join("/tmp", nombre)
    with zipfile.ZipFile(ruta, "w") as z:
        for a in archivos:
            z.write(a, os.path.basename(a))
    r = subprocess.run(["curl", "-sS", "-m", "900", "-F", "reqtype=fileupload", "-F", "time=72h",
                        "-F", "fileToUpload=@" + ruta, LITTERBOX], capture_output=True, text=True)
    avisar(tema, "%s %s" % (nombre, (r.stdout or r.stderr).strip()))


def bajar(url):
    import urllib.request
    with urllib.request.urlopen(url, timeout=120) as r:
        return r.read()


def pintar(numeros, tema=None, salida="/kaggle/working"):
    """En Kaggle: instala Hunyuan3D-2 Paint y pinta cada persona a salida/pNN.glb. salida/pintar.json dice cuanto tardo
    cada una o su error: una que falla no para las demas. La primera (para mirarla pronto) y despues cada LOTE, lo nuevo
    y pintar.json van en un zip a litterbox, con su enlace en el tema de ntfy.sh."""
    try:
        os.chdir("/tmp")
        gpu = sh("nvidia-smi --query-gpu=name --format=csv,noheader")
        avisar(tema, "inicio: %d personas en %s" % (len(numeros), gpu))
        sh("rm -rf hy3d && git clone --depth 1 %s hy3d" % HUNYUAN)
        # diffusers de cuando salio Hunyuan3D-2 (enero de 2025): su pipeline de vistas es codigo propio sobre diffusers.
        sh("pip install -q diffusers==0.32.2 xatlas pygltflib pybind11 ninja omegaconf einops trimesh")
        os.environ.setdefault("TORCH_CUDA_ARCH_LIST", "6.0;7.5")
        sh("cd hy3d/hy3dgen/texgen/custom_rasterizer && pip install -q --no-build-isolation .")
        sh("cd hy3d/hy3dgen/texgen/differentiable_renderer && pip install -q --no-build-isolation .")
        sys.path.insert(0, "/tmp/hy3d")
        import trimesh
        from PIL import Image
        from hy3dgen.texgen import Hunyuan3DPaintPipeline
        pipe = Hunyuan3DPaintPipeline.from_pretrained("tencent/Hunyuan3D-2")
        if hasattr(pipe, "enable_model_cpu_offload"):  # la T4 tiene 15 GB
            pipe.enable_model_cpu_offload()
    except Exception as e:
        avisar(tema, "error al preparar: %s: %s" % (type(e).__name__, e))
        raise
    log, nuevas, desde = {}, [], numeros[0]
    for i, n in enumerate(numeros):
        t0 = time.time()
        try:
            malla = trimesh.load(io.BytesIO(bajar(CRUDO + "modelos/p%02d.glb" % n)), file_type="glb", force="mesh")
            im = Image.open(io.BytesIO(bajar(CRUDO + "imagenes/p%02d.jpg" % n))).convert("RGB")
            im.putalpha(Image.open(io.BytesIO(bajar(CRUDO + "imagenes/p%02d_mascara.png" % n))).convert("L"))
            p = pipe(malla, image=im)
            mat = p.visual.material
            campo = "baseColorTexture" if getattr(mat, "baseColorTexture", None) is not None else "image"
            b = io.BytesIO()
            getattr(mat, campo).convert("RGB").resize((TAM, TAM), Image.LANCZOS).save(b, "JPEG", quality=90)
            setattr(mat, campo, Image.open(io.BytesIO(b.getvalue())))  # en JPEG tambien dentro del GLB
            ruta = os.path.join(salida, "p%02d.glb" % n)
            p.export(ruta)
            log[n] = round(time.time() - t0, 1)
            nuevas.append(ruta)
        except Exception as e:
            log[n] = "%s: %s" % (type(e).__name__, e)
        print("p%02d" % n, log[n], flush=True)
        with open(os.path.join(salida, "pintar.json"), "w", encoding="utf-8") as a:
            json.dump(log, a, indent=1)
        if i == 0 or (i + 1) % LOTE == 0 or i == len(numeros) - 1:
            entregar(tema, "pintadas_p%02d-p%02d.zip" % (desde, n), nuevas + [os.path.join(salida, "pintar.json")])
            nuevas, desde = [], numeros[min(i + 1, len(numeros) - 1)]
    avisar(tema, "fin: %d de %d pintadas" % (sum(isinstance(r, float) for r in log.values()), len(numeros)))


def traer(salida, destino=PINTADAS):
    """Las personas pintadas (salida: la carpeta con los zips abiertos; su pintar.json, el del ultimo), a destino."""
    os.makedirs(destino, exist_ok=True)
    with open(os.path.join(salida, "pintar.json"), encoding="utf-8") as a:
        log = json.load(a)
    for n, r in sorted(log.items(), key=lambda x: int(x[0])):
        ruta = os.path.join(salida, "p%02d.glb" % int(n))
        if isinstance(r, (int, float)) and os.path.exists(ruta):
            shutil.copyfile(ruta, os.path.join(destino, "p%02d.glb" % int(n)))
        print("p%02d" % int(n), r)


def main():
    args = sys.argv[1:]
    if os.environ.get("KAGGLE_KERNEL_RUN_TYPE"):  # corriendo en Kaggle
        i = args.index("--aviso") + 1 if "--aviso" in args else len(args)
        pintar([int(x) for x in args if x.isdigit()] or list(range(1, 68)), args[i] if i < len(args) else None)
        return 0
    if len(args) == 2 and args[0] == "traer":
        traer(args[1])
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    codigo = main()
    if codigo:  # en un cuaderno, sys.exit(0) se ve como un error
        sys.exit(codigo)
