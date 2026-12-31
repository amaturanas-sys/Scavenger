#!/usr/bin/env python3
"""El pintor de albedo: Hunyuan3D-2.1 Paint (https://github.com/Tencent-Hunyuan/Hunyuan3D-2.1, con la Tencent Hunyuan 3D
2.1 Community License: no vale en la Union Europea, el Reino Unido ni Corea del Sur), en la CPU de este entorno, sin
servicios de afuera. Es el mismo con el que el usuario hizo la base texturizada del protagonista en Hugging Face
(arte/fuentes/protagonista_4).

En que se diferencia de hunyuan_pintar.py (Hunyuan3D-2 Paint): aquel pinta el color como se ve en la imagen, con la luz
del estudio; este, el albedo (el color del material, sin luz ni sombras), que es lo que pide el juego: la luz la pone el
juego. Y todo sale del mismo pintor, de una vez: el frente, los lados y la espalda casan sin costuras.

De cada malla y su imagen (una vista cualquiera: el fondo se lo quita recortar; o varias, la principal primero: la de
espaldas de una hoja de vistas ademas de la de frente) quedan:
  - las vistas: el albedo de la malla desde VISTAS camaras ortograficas (de frente, derecha, espalda, izquierda, arriba y
    abajo, y, si se piden mas, las que mas dejen ver de lo que falta), a RES pixeles;
  - pintadas/<nombre>.glb: la malla tal cual (sus triangulos no cambian), con su UV (xatlas) y el albedo horneado de las
    vistas en un JPEG de TAM x TAM (hornear), con el metal a la luz que tiene en la imagen (grises).

El entorno es el de hunyuan_pintar.py (.venv-pintar, requirements-pintar.txt); los pesos, de Hugging Face (unos 9 GB:
la UNet, el VAE y DINOv2-giant). Uso:

  .venv-pintar/bin/python tools/modelos/hunyuan_albedo.py --protagonista [--repintar | --solo hierro cuero]
  .venv-pintar/bin/python tools/modelos/hunyuan_albedo.py --malla M.glb --imagen I.png [I2.png ..] --salida S.glb

Lo que se adapta del codigo de Tencent (CPU), que se baja de GitHub en su commit (HY3D) a build/:
  - sin CUDA: la UNet en bfloat16 (las AMX del procesador), los latentes y el VAE en float32 (con 8 bits de mantisa, el
    color final perdia medio nivel), y su rasterizador en PyTorch (hunyuan_pintar.rasterizar, con sus mismas cuentas);
  - solo el albedo (MATERIALES): la UNet hace a la par el mapa metalico y rugoso, que el juego no usa. Ningun material
    mira lo que se va pintando del otro, asi que sin el el albedo es el mismo (ver Pintor), en la mitad del tiempo;
  - la imagen, centrada en un cuadrado blanco (cuadrada): el original la estira a 512 x 512;
  - las normales de las vistas, suaves (por vertice): se entreno con mallas densas, y las de aca tienen 10 000 triangulos.
"""
import argparse
import io
import json
import os
import subprocess
import sys
import time
import types

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
HY3D_URL = "https://github.com/Tencent-Hunyuan/Hunyuan3D-2.1"
HY3D = "cb8965df64dd1b462fd77cbe86d7728e6b2e23ef"
CODIGO = os.path.join(ROOT, "build", "hunyuan3d-2.1")
PINTOR = os.path.join(CODIGO, "hy3dpaint")
CPU = [  # (archivo de hy3dpaint, de, a): todas las veces
    ("hunyuanpaintpbr/pipeline.py", '.contiguous().half().to("cuda")', ".contiguous().float()"),
    ("hunyuanpaintpbr/pipeline.py", '        latents = rearrange(latents, "(b n) c h w -> b n c h w", b=B)\n        return latents\n',
     '        latents = rearrange(latents, "(b n) c h w -> b n c h w", b=B)\n        return latents.to(self.unet.dtype)\n'),
    ("hunyuanpaintpbr/pipeline.py", "            width,\n            prompt_embeds.dtype,\n            device,\n            generator,\n",
     "            width,\n            torch.float32,\n            device,\n            generator,\n"),
    ("hunyuanpaintpbr/pipeline.py", "                noise_pred = self.unet(\n                    latent_model_input,\n",
     "                noise_pred = self.unet(\n                    latent_model_input.to(self.unet.dtype),\n"),
    ("hunyuanpaintpbr/pipeline.py", "                    **kwargs,\n                )[0]\n                latents = rearrange(",
     "                    **kwargs,\n                )[0].float()\n                latents = rearrange("),
    ("hunyuanpaintpbr/unet/modules.py", "position = position.half()", "position = position.float()"),
    ("hunyuanpaintpbr/unet/attn_processor.py", '"b n_pbrs n l c -> (b n_pbrs n) l c").to("cuda:0")',
     '"b n_pbrs n l c -> (b n_pbrs n) l c")'),
    # Solo el albedo: la atencion a la imagen junta los valores de todos los materiales y los reparte entre las cabezas;
    # de cada cabeza, solo lo que es de los materiales pedidos (salen). Con todos, ademas, no entraba en la memoria.
    ("hunyuanpaintpbr/unet/attn_processor.py", "            value = torch.cat(value_list, dim=-1)\n",
     "            value = torch.cat(value_list, dim=-1)\n"
     '            if getattr(self, "salen", None):\n'
     "                de = value.shape[-1] // attn.heads // len(value_list)\n"
     "                value = value.unflatten(-1, (attn.heads, -1))[..., :self.salen * de].flatten(-2)\n"),
    # La guia, en dos pasadas y no en tres: la del medio (solo la imagen, sin DINO) se suma y se resta, asi que no cambia
    # nada: sin + g * (medio - sin) + g * (todo - medio) = sin + g * (todo - sin).
    ("hunyuanpaintpbr/pipeline.py", "                    3, *([1] *", "                    2, *([1] *"),
    ("hunyuanpaintpbr/pipeline.py", "torch.as_tensor([0.0, 1.0, 1.0])", "torch.as_tensor([0.0, 1.0])"),
    ("hunyuanpaintpbr/pipeline.py", "[zero_states, zero_states, ", "[zero_states, "),
    ("hunyuanpaintpbr/pipeline.py", "torch.cat([negative_prompt_embeds, prompt_embeds, prompt_embeds])",
     "torch.cat([negative_prompt_embeds, prompt_embeds])"),
    ("hunyuanpaintpbr/pipeline.py", "latents.repeat(3, 1, 1, 1, 1, 1)", "latents.repeat(2, 1, 1, 1, 1, 1)"),
    ("hunyuanpaintpbr/pipeline.py", "noise_pred_uncond, noise_pred_ref, noise_pred_full = noise_pred.chunk(3)",
     "noise_pred_uncond, noise_pred_full = noise_pred.chunk(2)\n                    noise_pred_ref = noise_pred_full"),
]
REPO_HF = "tencent/Hunyuan3D-2.1"
SUBCARPETA = "hunyuan3d-paintpbr-v2-1"
REPO_DINO = "facebook/dinov2-giant"
REPO_FONDO = ("onnx-community/BiRefNet-ONNX", "534d3c82d3bb8b2f0867db6dfbc3a525b8e42f67")  # licencia MIT
MATERIALES = ["albedo"]  # el original: ["albedo", "mr"]
RES = 512  # px: el lado de cada vista pintada (las mallas del juego llevan unos 150 texeles por metro; esto, unos 260)
RENDER = 1024  # px: el de las normales y las posiciones con las que se guia, antes de bajarlas a RES
PASOS = 15  # los del original (UniPC)
GUIA = 3.0
SEMILLA = 0
ESCALA = 1.15  # la malla, en un cubo de 1,15 (como el original), y la camara ortografica abarca 1,2
ORTO = 1.2
FIJAS = [(0, 0, 1.0), (90, 0, 0.1), (180, 0, 0.5), (270, 0, 0.1), (0, 90, 0.05), (180, -90, 0.05)]  # azimut, altura, peso
CANDIDATAS = [(a, e, 0.01) for a in range(0, 360, 30) for e in (20, -20)]
VISTAS = 6  # con las fijas: en el protagonista, cada una mas deja ver solo un 1 % mas (los pliegues de abajo de un faldon)
VISTA_GANA = 0.01  # una candidata entra si deja ver al menos esta parte mas de la superficie
TAM = 1024  # el lado de la textura horneada
ANGULO = 75.0  # grados: un texel toma el color de una vista que lo ve a lo sumo de tan costado
EXPONENTE = 4  # del coseno en el peso de cada vista
BORDE = 2  # px de la vista pegados a un borde de la silueta o a un salto de profundidad: no se usan (mezclan colores)
CERCA = 6e-3  # en unidades del cubo: un texel se ve si su profundidad es la de la vista, a menos de esto


def preparar():
    """El codigo de Hunyuan3D-2.1 en su commit, adaptado a la CPU (CPU), en build/ (fuera de git)."""
    if not os.path.isdir(os.path.join(CODIGO, ".git")):
        subprocess.run(["git", "init", "-q", CODIGO], check=True)
        subprocess.run(["git", "-C", CODIGO, "fetch", "-q", "--depth", "1", HY3D_URL, HY3D], check=True)
    subprocess.run(["git", "-C", CODIGO, "checkout", "-q", "-f", HY3D], check=True)
    for ruta, de, a in CPU:
        p = os.path.join(PINTOR, ruta)
        with open(p, encoding="utf-8") as f:
            txt = f.read()
        if de not in txt:
            raise RuntimeError("%s: no esta %r" % (ruta, de))
        with open(p, "w", encoding="utf-8") as f:
            f.write(txt.replace(de, a))
    m = types.ModuleType("hunyuanpaintpbr")  # el paquete, sin su __init__: trae el entrenamiento (pytorch_lightning)
    m.__path__ = [os.path.join(PINTOR, "hunyuanpaintpbr")]
    sys.modules["hunyuanpaintpbr"] = m


# ------------------------------------------------------------------ las camaras
def matriz_vista(azimut, altura, distancia=1.45):
    """La matriz del mundo a la camara de Hunyuan3D-2.1 (camera_utils.get_mv_matrix): la camara gira alrededor de Z."""
    import numpy as np
    e, a = np.radians(-altura), np.radians(azimut + 90.0)
    pos = distancia * np.array([np.cos(e) * np.cos(a), np.cos(e) * np.sin(a), np.sin(e)])
    mira = -pos / np.linalg.norm(pos)
    der = np.cross(mira, [0.0, 0.0, 1.0])
    der /= np.linalg.norm(der)
    arriba = np.cross(der, mira)
    R = np.stack([der, arriba / np.linalg.norm(arriba), -mira])
    M = np.eye(4)
    M[:3, :3], M[:3, 3] = R, -R @ pos
    return M


def al_cubo(v, entera=None):
    """Los vertices de un GLB (+Y arriba, de frente a +Z) como los pone Hunyuan3D-2.1 (MeshRender.set_mesh): X e Y con el
    signo cambiado, Y y Z canjeados, y el modelo en un cubo de lado ESCALA. entera: los de la malla entera, si v es un
    pedazo de ella que tiene que quedar en su lugar."""
    import numpy as np
    p, todo = (np.stack([-w[:, 0], w[:, 2], -w[:, 1]], 1) for w in (v, v if entera is None else entera))
    centro = 0.5 * (todo.max(0) + todo.min(0))
    return (p - centro) * (ESCALA / (2.0 * np.linalg.norm(todo - centro, axis=1).max()))


def en_pantalla(p, azimut, altura):
    """Los puntos del cubo (n, 3) en una vista: x e y de recorte (-1 a 1) y la profundidad de la camara (mas grande, mas
    cerca). La y crece hacia abajo en la imagen, como en su rasterizador."""
    import numpy as np
    q = np.column_stack([p, np.ones(len(p))]) @ matriz_vista(azimut, altura).T
    return q[:, :2] / (0.5 * ORTO), q[:, 2]


def dibujar(p, f, azimut, altura, lado):
    """La vista, rasterizada (hunyuan_pintar.rasterizar): por pixel, 1 + la cara (0: ninguna) y sus baricentricas."""
    import numpy as np
    import torch
    import hunyuan_pintar as HP
    xy, z = en_pantalla(p, azimut, altura)
    clip = np.column_stack([xy, -2.0 / (100.0 - 0.1) * z - (100.0 + 0.1) / (100.0 - 0.1), np.ones(len(p))])
    cara, bar = HP.rasterizar(torch.from_numpy(clip.astype(np.float32))[None], torch.from_numpy(f.astype(np.int32)),
                              (lado, lado))
    return cara.numpy().astype(np.int64), bar.numpy().astype(np.float64)


def normales_vertice(p, f):
    import numpy as np
    n = np.zeros_like(p)
    t = p[f]
    c = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    for k in range(3):
        np.add.at(n, f[:, k], c)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def soldar(v, f):
    """Los indices de las caras con los vertices del mismo lugar juntos (las costuras de la UV los repiten): (v, f)."""
    import numpy as np
    u, inv = np.unique(np.round(v, 6), axis=0, return_inverse=True)
    f = np.asarray(inv).ravel()[f]
    return u, f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 2] != f[:, 0])]


def elegir_vistas(p, f, maximo=VISTAS, lado=RENDER):
    """Las camaras: las seis fijas y, de las CANDIDATAS, la que mas superficie nueva deja ver, de a una, hasta maximo o
    hasta que ninguna gane VISTA_GANA (como bake_view_selection). Devuelve [(azimut, altura, peso)]."""
    import numpy as np
    t = p[f]
    area = 0.5 * np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1)
    area = area / area.sum()

    def ve(a, e):
        c = np.unique(dibujar(p, f, a, e, lado)[0])
        return c[c > 0] - 1
    elegidas = list(FIJAS)
    visto = np.zeros(len(f), bool)
    for a, e, _ in FIJAS:
        visto[ve(a, e)] = True
    quedan = {c: ve(c[0], c[1]) for c in CANDIDATAS} if maximo > len(FIJAS) else {}
    while len(elegidas) < maximo and quedan:
        gana = {c: area[i[~visto[i]]].sum() for c, i in quedan.items()}
        c = max(gana, key=gana.get)
        if gana[c] <= VISTA_GANA:
            break
        elegidas.append(c)
        visto[quedan.pop(c)] = True
    return elegidas


def guias(p, f, vistas, lado=RENDER):
    """De cada vista, sus normales y sus posiciones como imagenes RGB sobre blanco (render_normal con use_abs_coor y
    render_position)."""
    import numpy as np
    from PIL import Image
    n = normales_vertice(p, f)
    pos = 0.5 - p / ESCALA
    N, P = [], []
    for a, e, _ in vistas:
        cara, bar = dibujar(p, f, a, e, lado)
        hay = cara > 0
        esq = f[cara[hay] - 1]
        im = np.ones((lado, lado, 3))
        nn = np.einsum("nk,nkc->nc", bar[hay], n[esq])
        im[hay] = 0.5 * (nn / np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-12) + 1.0)
        N.append(Image.fromarray((im * 255).astype(np.uint8)))
        im = np.ones((lado, lado, 3))
        im[hay] = np.einsum("nk,nkc->nc", bar[hay], pos[esq])
        P.append(Image.fromarray((im * 255).astype(np.uint8)))
    return N, P


def cuadrada(imagen, lado=RES, margen=0.05):
    """La figura de la imagen (RGBA) centrada en un cuadrado blanco, sin deformarla."""
    from PIL import Image
    im = imagen.convert("RGBA")
    im = im.crop(im.getchannel("A").point(lambda x: 255 if x > 8 else 0).getbbox())
    m = int(round(max(im.size) * (1.0 + 2.0 * margen)))
    out = Image.new("RGB", (m, m), (255, 255, 255))
    out.paste(im, ((m - im.width) // 2, (m - im.height) // 2), im.getchannel("A"))
    return out.resize((lado, lado), Image.LANCZOS)


def recortar(imagenes):
    """La persona de cada imagen, sin su fondo (RGBA): BiRefNet (https://github.com/ZhengPeng7/BiRefNet, licencia MIT), en
    la CPU, unos segundos cada una. Un umbral sobre el fondo negro se come las sombras (la entrepierna, el adentro de un
    abrigo), y el pintor copia esos huecos blancos. Si una imagen ya trae su recorte (RGBA con algo transparente), queda
    como esta."""
    import numpy as np
    import onnxruntime
    from huggingface_hub import hf_hub_download
    from PIL import Image
    red, out = None, []
    for im in imagenes:
        if im.mode == "RGBA" and im.getchannel("A").getextrema()[0] == 0:
            out.append(im)
            continue
        if red is None:
            op = onnxruntime.SessionOptions()
            op.enable_cpu_mem_arena = op.enable_mem_pattern = False  # con su reserva, cada imagen sumaba memoria
            red = onnxruntime.InferenceSession(hf_hub_download(REPO_FONDO[0], "onnx/model.onnx", revision=REPO_FONDO[1]),
                                               op, providers=["CPUExecutionProvider"])
        x = np.asarray(im.convert("RGB").resize((1024, 1024), Image.BILINEAR), np.float32) / 255.0
        x = (x - np.array([0.485, 0.456, 0.406], np.float32)) / np.array([0.229, 0.224, 0.225], np.float32)
        y = red.run(None, {red.get_inputs()[0].name: x.transpose(2, 0, 1)[None]})[0][0, 0]
        m = Image.fromarray(np.round(255.0 / (1.0 + np.exp(-np.clip(y, -30.0, 30.0)))).astype(np.uint8))
        r = im.convert("RGB").copy()
        r.putalpha(m.resize(im.size, Image.BILINEAR))
        out.append(r)
    return out


# ------------------------------------------------------------------ el modelo
class Pintor:
    """La UNet de vistas de Hunyuan3D-2.1 Paint con su VAE y DINOv2, en la CPU."""

    def __init__(self, log=print, tipo="bfloat16"):
        preparar()
        import torch
        tipo = getattr(torch, tipo)
        from diffusers import AutoencoderKL, DDIMScheduler, UNet2DConditionModel, UniPCMultistepScheduler
        from huggingface_hub import snapshot_download
        import hunyuanpaintpbr.pipeline as HP21
        from hunyuanpaintpbr.unet.modules import Basic2p5DTransformerBlock, UNet2p5DConditionModel
        torch.set_num_threads(os.cpu_count() or 4)
        t0 = time.time()
        base = os.path.join(snapshot_download(REPO_HF, allow_patterns=[SUBCARPETA + "/" + s for s in (
            "unet/*", "vae/*", "scheduler/*", "*.json")]), SUBCARPETA)
        with open(os.path.join(base, "unet", "config.json"), encoding="utf-8") as fh:
            cfg = json.load(fh)
        # Armada ya en bfloat16 y con el checkpoint leido del disco (mmap): en fp32 no entra en 15 GB.
        antes = torch.get_default_dtype()
        torch.set_default_dtype(tipo)
        u = UNet2p5DConditionModel(UNet2DConditionModel(**cfg))
        c = u.unet.conv_in
        u.unet.conv_in = torch.nn.Conv2d(12, c.out_channels, kernel_size=c.kernel_size, stride=c.stride, padding=c.padding)
        torch.set_default_dtype(antes)
        u.load_state_dict(torch.load(os.path.join(base, "unet", "diffusion_pytorch_model.bin"), map_location="cpu",
                                     weights_only=True, mmap=True), strict=True)
        # Solo los materiales pedidos. En la atencion a la imagen (attn_refview) no alcanza con sacar el otro: sus
        # valores van concatenados y se reparten entre las cabezas mezclados (la mitad de las cabezas del albedo lleva
        # los de to_v_mr), y la red se entreno asi. Sin ellos, el albedo casi no copiaba los colores de la imagen.
        u.pbr_setting = list(MATERIALES)
        for m in u.unet.modules():
            if isinstance(m, Basic2p5DTransformerBlock):
                m.pbr_setting = m.attn1.processor.pbr_setting = list(MATERIALES)
                m.attn_refview.processor.salen = len(MATERIALES)
        vae = AutoencoderKL.from_pretrained(os.path.join(base, "vae"), torch_dtype=torch.float32)
        ddim = DDIMScheduler.from_pretrained(os.path.join(base, "scheduler"))
        pipe = HP21.HunyuanPaintPipeline(vae=vae, text_encoder=None, tokenizer=None, unet=u.eval(), scheduler=ddim,
                                         feature_extractor=None)
        pipe.scheduler = UniPCMultistepScheduler.from_config(ddim.config, timestep_spacing="trailing")
        pipe.set_progress_bar_config(disable=True)
        vae.enable_slicing()  # de a una vista: las seis juntas, en float32, eran el pico de memoria
        pipe.eval()
        self.pipe, self.torch = pipe, torch
        self.dino = None
        log("Hunyuan3D-2.1 Paint, cargado en %.0f s" % (time.time() - t0))

    def rasgos(self, imagen):
        """Los rasgos de DINOv2-giant de la imagen (257 fichas)."""
        torch = self.torch
        if self.dino is None:
            from huggingface_hub import snapshot_download
            from transformers import AutoImageProcessor, AutoModel
            ruta = snapshot_download(REPO_DINO, allow_patterns=["*.json", "model.safetensors"])
            self.dino = (AutoImageProcessor.from_pretrained(ruta),
                         AutoModel.from_pretrained(ruta, torch_dtype=torch.bfloat16, low_cpu_mem_usage=True).eval())
        proc, red = self.dino
        with torch.no_grad():
            x = proc(images=imagen, return_tensors="pt").pixel_values.to(torch.bfloat16)
            return red(x)[0].to(self.pipe.unet.dtype)

    def vistas(self, imagenes, normales, posiciones, res=RES, pasos=PASOS, semilla=SEMILLA, log=print):
        """El albedo de cada vista (imagenes RGB de res x res), desde una o varias imagenes de la persona (cuadradas, la
        principal primero: DINOv2 ve solo esa, como en el original; la atencion de referencia, todas)."""
        torch = self.torch
        t = [time.time()]
        torch.manual_seed(semilla)  # el VAE sortea al codificar las imagenes

        def paso(pipe, i, ts, kw):
            t.append(time.time())
            if i in (0, pasos - 1):
                log("    paso %d de %d: %.0f s" % (i + 1, pasos, t[-1] - t[-2]))
            return kw
        a = [im.resize((res, res)) for im in normales]
        b = [im.resize((res, res)) for im in posiciones]
        out = self.pipe([im.resize((res, res)) for im in imagenes], num_inference_steps=pasos, guidance_scale=GUIA,
                        width=res, height=res, num_in_batch=len(a), images_normal=[a], images_position=[b],
                        dino_hidden_states=self.rasgos(imagenes[0]), callback_on_step_end=paso,
                        generator=torch.Generator().manual_seed(semilla)).images
        return out[:len(a)]


# ------------------------------------------------------------------ el horneado
def bordes(cara, prof, ancho=BORDE):
    """Los pixeles de una vista a menos de ancho de un borde: del fondo o de un salto de profundidad."""
    import numpy as np
    from scipy import ndimage
    hay = cara > 0
    d = np.where(hay, prof, prof[hay].min() - 1.0 if hay.any() else 0.0)
    salto = np.zeros_like(hay)
    for eje in (0, 1):
        s = np.abs(np.diff(d, axis=eje)) > 0.02
        a, b = [slice(None)] * 2, [slice(None)] * 2
        a[eje], b[eje] = slice(None, -1), slice(1, None)
        salto[tuple(a)] |= s
        salto[tuple(b)] |= s
    return ~hay | ndimage.binary_dilation(salto | ~hay, np.ones((3, 3), bool), iterations=ancho)


def color_de_vistas(q, n, p, f, vistas, imagenes):
    """El color de los puntos q del cubo (con sus normales n) en las vistas pintadas: de cada vista que los ve (la
    profundidad es la suya, a menos de ANGULO y lejos de los bordes), su color, pesado por el peso de la vista y el coseno
    a la EXPONENTE. Devuelve (color, peso); el peso 0, sin ver."""
    import numpy as np
    from scipy import ndimage
    color, peso = np.zeros((len(q), 3)), np.zeros(len(q))
    for (a, e, w), im in zip(vistas, imagenes):
        img = np.asarray(im.convert("RGB"), float)
        lado = img.shape[0]
        cara, bar = dibujar(p, f, a, e, lado)
        _, z = en_pantalla(p, a, e)
        prof = np.zeros((lado, lado))
        hay = cara > 0
        prof[hay] = (bar[hay] * z[f[cara[hay] - 1]]).sum(1)
        malo = bordes(cara, prof)
        xy, zq = en_pantalla(q, a, e)
        cose = n @ matriz_vista(a, e)[2, :3]
        px = (xy * 0.5 + 0.5) * lado - 0.5
        ix, iy = np.clip(np.round(px[:, 0]).astype(int), 0, lado - 1), np.clip(np.round(px[:, 1]).astype(int), 0, lado - 1)
        ok = (cose > np.cos(np.radians(ANGULO))) & ~malo[iy, ix] & (np.abs(prof[iy, ix] - zq) < CERCA)
        if not ok.any():
            continue
        c = np.stack([ndimage.map_coordinates(img[..., k], [px[ok, 1], px[ok, 0]], order=1, mode="nearest")
                      for k in range(3)], 1)
        ww = w * cose[ok] ** EXPONENTE
        color[ok] += c * ww[:, None]
        peso[ok] += ww
    color[peso > 0] /= peso[peso > 0][:, None]
    return color, peso


def rellenar(q, n, color, peso, k=12):
    """El color de los puntos que ninguna vista ve (bajo un faldon, entre los dedos): el de los k vistos mas cercanos,
    pesados por la distancia y por lo que miran para el mismo lado."""
    import numpy as np
    from scipy.spatial import cKDTree
    vistos, faltan = np.flatnonzero(peso > 0), np.flatnonzero(peso <= 0)
    if not len(faltan) or not len(vistos):
        return color
    d, i = cKDTree(q[vistos]).query(q[faltan], k=min(k, len(vistos)))
    d, i = d.reshape(len(faltan), -1), i.reshape(len(faltan), -1)
    w = np.maximum(np.einsum("nc,nkc->nk", n[faltan], n[vistos][i]), 0.05) / np.maximum(d, 1e-4) ** 2
    color[faltan] = np.einsum("nk,nkc->nc", w, color[vistos][i]) / w.sum(1, keepdims=True)
    return color


def hornear(v, f, vistas, imagenes, tam=TAM):
    """El albedo de las vistas en una textura de tam x tam, con la UV de xatlas. Devuelve (v, f, uv, textura uint8, la
    parte de la superficie que alguna vista ve): v y f, los de la malla con las costuras de la UV repetidas."""
    import numpy as np
    import xatlas
    from scipy import ndimage
    import personajes
    de, fn, uv = xatlas.parametrize(v.astype(np.float32), f.astype(np.uint32))
    de, fn = de.astype(np.int64), fn.astype(np.int64)
    p = al_cubo(v)
    pw, fw = soldar(p, f)
    _, donde = np.unique(np.round(p, 6), axis=0, return_inverse=True)
    n = -normales_vertice(pw, fw)[np.asarray(donde).ravel()]  # al_cubo espeja la malla: le salen para adentro
    # Los texeles: su lugar y su normal. Fila = uv[1] * tam (la fila 0, arriba: asi va en el GLB).
    cara, bar = np.full((tam, tam), -1, np.int64), np.zeros((tam, tam, 3))
    for t, fil, col, l1, l2, l3 in personajes.triangulos(uv[fn].astype(float) * tam, tam, tam):
        cara[fil, col], bar[fil, col] = t, np.stack([l1, l2, l3], -1)
    hay = cara >= 0
    esq = de[fn[cara[hay]]]
    q = np.einsum("nk,nkc->nc", bar[hay], p[esq])
    nq = np.einsum("nk,nkc->nc", bar[hay], n[esq])
    nq /= np.maximum(np.linalg.norm(nq, axis=1, keepdims=True), 1e-12)
    color, peso = color_de_vistas(q, nq, pw, fw, vistas, imagenes)
    color = rellenar(q, nq, color, peso)
    tex = np.zeros((tam, tam, 3))
    tex[hay] = color
    _, (iy, ix) = ndimage.distance_transform_edt(~hay, return_indices=True)  # afuera de las cartas, su borde
    tex = tex[iy, ix]
    return v[de], fn, uv, np.clip(np.round(tex), 0, 255).astype(np.uint8), float((peso > 0).mean())


# ------------------------------------------------------------------ los grises: el metal
# El albedo de un metal es claro: es el color de sus reflejos. El juego no los tiene, y con su albedo un casco de hierro
# se ve de yeso; en la imagen es oscuro, con algun brillo. Por eso los grises claros del albedo (GRIS) toman, en parte
# (GRIS_PARTE), la luz que tienen en la imagen. La malla se gira hasta que su silueta es la de la figura (girada), y cada
# gris se compara con la imagen ahi mismo. La luz va por zonas (GRIS_RADIO), por lo alto y lo que se aparta del eje: el
# casco, las hombreras y las grebas, cada uno la suya, y la espalda, la del frente. El tono no cambia, ni el resto de los
# colores: su albedo ya es el de la imagen.
GRIS = (12.0, 35.0)  # CIELAB: hasta este croma y desde esta luz
GRIS_PARTE = 0.75
GRIS_RADIO = 0.04  # en el cubo: unos 6 cm
GRIS_LADO = 512  # px de la vista con que se compara


def rejilla(m, filas):
    """La silueta m (bool) en una grilla de filas de alto y el doble de ancho, a su altura y centrada en ella: que pixel
    de m va en cada celda (sus filas y sus columnas) y cuales caen dentro de m. Dos figuras del mismo cuerpo casan."""
    import numpy as np
    ys, xs = np.nonzero(m)
    alto = ys.max() + 1 - ys.min()
    fil = np.floor(ys.min() + (np.arange(filas) + 0.5) * alto / filas).astype(int)
    col = np.floor(0.5 * (xs.min() + xs.max() + 1) + (np.arange(2 * filas) + 0.5 - filas) * alto / filas).astype(int)
    fil, col = np.meshgrid(fil, col, indexing="ij")
    hay = (col >= 0) & (col < m.shape[1])
    col = np.clip(col, 0, m.shape[1] - 1)
    return fil, col, hay & m[fil, col]


def girada(p, f, silueta, filas=128):
    """El azimut desde el que la malla (p, f: en el cubo) tiene la silueta de la figura de una imagen (bool), y su calce
    (la interseccion sobre la union): de a 10 grados hasta 60 a cada lado, y despues de a 2."""
    import numpy as np
    suya = rejilla(silueta, filas)[2]

    def calce(a):
        esta = rejilla(dibujar(p, f, a % 360, 0, filas)[0] > 0, filas)[2]
        return (suya & esta).sum() / (suya | esta).sum()
    c = {a: calce(a) for a in range(-60, 61, 10)}
    medio = max(c, key=c.get)
    c.update({a: calce(a) for a in range(medio - 8, medio + 9, 2) if a not in c})
    a = max(c, key=c.get)
    return a, float(c[a])


def grises(v, f, uv, tex, imagen, entera=None, log=print):
    """La textura tex de la malla horneada (v, f, uv) con la luz de sus grises claros como en la imagen (RGBA, la figura
    recortada). entera: la malla entera (v, f), si esta es un pedazo de ella (una cabeza)."""
    import numpy as np
    import personajes as PJ
    from PIL import Image
    from scipy import ndimage
    ve, fe = (v, f) if entera is None else entera
    pe, fe = soldar(al_cubo(ve), fe)
    p = al_cubo(v, ve)
    k = GRIS_LADO / imagen.height  # la imagen, a la escala de la vista: sin el ruido ni los brillos finos
    im = np.asarray(imagen.resize((max(1, round(imagen.width * k)), GRIS_LADO), Image.BOX))
    a, calce = girada(pe, fe, im[..., 3] > 127)
    y, x, en_im = rejilla(im[..., 3] > 127, GRIS_LADO)
    r, c, _ = rejilla(dibujar(pe, fe, a % 360, 0, GRIS_LADO)[0] > 0, GRIS_LADO)
    cara, bar = dibujar(p, f, a % 360, 0, GRIS_LADO)
    ok = en_im & (cara[r, c] > 0)
    t, b = f[cara[r[ok], c[ok]] - 1], bar[r[ok], c[ok]]
    q = np.einsum("nk,nkc->nc", b, p[t])
    alto, ancho = tex.shape[:2]
    st = np.einsum("nk,nkc->nc", b, uv[t])
    color = PJ.lab_de(tex[np.clip((st[:, 1] * alto).astype(int), 0, alto - 1),
                          np.clip((st[:, 0] * ancho).astype(int), 0, ancho - 1)].astype(float))
    es = (np.hypot(color[:, 1], color[:, 2]) < GRIS[0]) & (color[:, 0] > GRIS[1])
    if es.sum() < 50:
        return tex
    luz = PJ.lab_de(im[y[ok], x[ok], :3].astype(float))[es, 0]
    # La razon entre la luz de la imagen y la del albedo, por zonas (lo que se aparta del eje y lo alto).
    paso, lados = GRIS_RADIO / 4.0, (0.7, 1.4)
    n = (int(lados[0] / paso), int(lados[1] / paso))

    def celda(w):
        return (np.clip((np.abs(w[:, 0]) / paso).astype(int), 0, n[0] - 1),
                np.clip(((w[:, 2] + 0.5 * lados[1]) / paso).astype(int), 0, n[1] - 1))
    suma = np.zeros((2,) + n)
    for m, w in zip(suma, (luz, color[es, 0])):
        np.add.at(m, celda(q[es]), w)
    total = suma[0].sum() / suma[1].sum()
    S = np.stack([ndimage.gaussian_filter(m, (4.0, 4.0), mode=("reflect", "constant")) for m in suma])
    piso = 0.02 * S[1].max()  # donde no hay grises a la vista, la de todos
    razon = np.minimum((S[0] + total * piso) / (S[1] + piso), 1.0) ** GRIS_PARTE
    # A cada texel gris, la de su zona; en el borde del gris, de a poco.
    donde = np.zeros((alto, ancho, 3))
    hay = np.zeros((alto, ancho), bool)
    for t, fil, col, l1, l2, l3 in PJ.triangulos(uv[f] * [ancho, alto], ancho, alto):
        donde[fil, col] = np.stack([l1, l2, l3], -1) @ p[f[t]]
        hay[fil, col] = True
    _, (iy, ix) = ndimage.distance_transform_edt(~hay, return_indices=True)
    lab = PJ.lab_de(tex.astype(float)).reshape(-1, 3)
    peso = np.clip((GRIS[0] + 2.0 - np.hypot(lab[:, 1], lab[:, 2])) / 4.0, 0.0, 1.0) * \
        np.clip((lab[:, 0] - GRIS[1] + 5.0) / 10.0, 0.0, 1.0)
    lab *= (1.0 + peso * (razon[celda(donde[iy, ix].reshape(-1, 3))] - 1.0))[:, None]
    log("  los grises: la imagen, a %d grados (calce %.2f); %.0f %% de lo que se ve, a %.2f de su luz (de %.2f a %.2f)" % (
        a, calce, 100 * es.mean(), total ** GRIS_PARTE, *np.percentile(razon[celda(q[es])], [5, 95])))
    return np.round(PJ.rgb_de_lab(lab)).astype(np.uint8).reshape(tex.shape)


def leer_malla(ruta):
    """Los vertices y las caras de un GLB, con los vertices repetidos soldados."""
    import numpy as np
    import trimesh
    m = trimesh.load(ruta, force="mesh", process=False)
    return soldar(np.asarray(m.vertices, float), np.asarray(m.faces, np.int64))


def guardar(ruta, v, f, uv, tex):
    """La malla pintada: un GLB con su UV y el albedo en JPEG."""
    import numpy as np
    import trimesh
    from PIL import Image
    b = io.BytesIO()
    Image.fromarray(tex).save(b, "JPEG", quality=92)
    mat = trimesh.visual.material.PBRMaterial(baseColorTexture=Image.open(io.BytesIO(b.getvalue())), metallicFactor=0.0,
                                              roughnessFactor=1.0)
    uv = np.column_stack([uv[:, 0], 1.0 - uv[:, 1]])  # trimesh guarda la v al reves que el GLB
    m = trimesh.Trimesh(v, f, visual=trimesh.visual.TextureVisuals(uv=uv, material=mat), process=False)
    os.makedirs(os.path.dirname(os.path.abspath(ruta)), exist_ok=True)
    m.export(ruta + ".tmp.glb")
    os.replace(ruta + ".tmp.glb", ruta)


def de_cerca(imagen, alto):
    """La cabeza de la figura de la imagen (RGBA): de lo mas alto a la parte alto de su altura; a los costados, lo que
    ocupa ahi (sin mirar el ultimo quinto, donde asoman los hombros)."""
    import numpy as np
    a = np.asarray(imagen.getchannel("A")) > 40
    ys = np.flatnonzero(a.any(1))
    y0, y1 = ys[0], int(round(ys[0] + alto * (ys[-1] - ys[0])))
    xs = np.flatnonzero(a[y0:int(y0 + 0.8 * (y1 - y0))].any(0))
    m = 0.1 * (y1 - y0)
    return imagen.crop((int(max(xs[0] - m, 0)), int(y0), int(min(xs[-1] + m, imagen.width)), y1))


def trabajos_protagonista(repintar=False, solo=()):
    """Las mallas del protagonista (protagonista.para_pintar) y sus cabezas de cerca (para_pintar_cabeza), a pintadas/ de
    su carpeta. Las que ya estan, no, salvo repintar o solo (las mudas pedidas, con su cabeza)."""
    import protagonista as P
    out = []
    for n in P.MUDAS:
        if solo and n not in solo:
            continue
        for t in [P.para_pintar(n)] + ([P.para_pintar_cabeza(n)] if n in P.CABEZAS else []):
            if repintar or solo or not os.path.exists(t["salida"]):
                out.append(t)
    return out


def pintar(trabajos, res=RES, maximo=VISTAS, semilla=SEMILLA, otra_vez=False, carpeta=None, log=print):
    """Cada trabajo, pintado: dict(malla: su GLB, o (v, f); imagenes: la principal primero; salida: su GLB pintado; alto:
    de cada imagen, solo la cabeza (de_cerca), y entera: la malla entera (v, f) de la que es; sin ellos, todo). Las vistas
    quedan en carpeta (build/albedo/<nombre>): con otra_vez no se pinta, y se hornean las que ya estan. Uno que falla no
    para a los demas: devuelve los nombres de esos."""
    from concurrent.futures import ProcessPoolExecutor
    from multiprocessing import get_context
    from PIL import Image
    with ProcessPoolExecutor(1, mp_context=get_context("spawn")) as otro:  # en otro proceso: al terminar devuelve toda su
        recortes = iter(otro.submit(recortar, [im for t in trabajos for im in t["imagenes"]]).result())  # memoria
    recortes = [[next(recortes) for _ in t["imagenes"]] for t in trabajos]
    pintor, mal = None if otra_vez else Pintor(log), []
    for t, imagenes in zip(trabajos, recortes):
        t0, salida = time.time(), t["salida"]
        nombre = os.path.splitext(os.path.basename(salida))[0]
        sitio = os.path.join(carpeta or os.path.join(ROOT, "build", "albedo"), nombre)
        os.makedirs(sitio, exist_ok=True)
        try:
            v, f = leer_malla(t["malla"]) if isinstance(t["malla"], str) else t["malla"]
            if otra_vez:
                with open(os.path.join(sitio, "vistas.json"), encoding="utf-8") as fh:
                    camaras = [tuple(c) for c in json.load(fh)]
                V = [Image.open(os.path.join(sitio, "albedo_%d.png" % k)) for k in range(len(camaras))]
            else:
                p = al_cubo(v)
                camaras = elegir_vistas(p, f, maximo)
                N, P = guias(p, f, camaras)
                refs = [cuadrada(de_cerca(im, t["alto"]) if t.get("alto") else im, res) for im in imagenes]
                for k, x in enumerate(refs):
                    x.save(os.path.join(sitio, "imagen_%d.png" % k))
                log("%s: %d triangulos, %d imagen%s, %d vistas" % (nombre, len(f), len(refs),
                                                                  "es" if len(refs) > 1 else "", len(camaras)))
                V = pintor.vistas(refs, N, P, res, semilla=semilla, log=log)
                for k, x in enumerate(V):
                    x.save(os.path.join(sitio, "albedo_%d.png" % k))
                    N[k].save(os.path.join(sitio, "normal_%d.png" % k))
                with open(os.path.join(sitio, "vistas.json"), "w", encoding="utf-8") as fh:
                    json.dump(camaras, fh)
            vn, fn, uv, tex, visto = hornear(v, f, camaras, V)
            guardar(salida, vn, fn, uv, grises(vn, fn, uv, tex, imagenes[0], t.get("entera"), log))
            log("%s: %.0f s, %.0f %% de la superficie vista" % (nombre, time.time() - t0, 100 * visto))
        except Exception as e:
            log("%s: %s: %s" % (nombre, type(e).__name__, e))
            mal.append(nombre)
    return mal


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--protagonista", action="store_true", help="las mallas del protagonista que aun no tienen su pintada")
    ap.add_argument("--repintar", action="store_true", help="tambien las que ya la tienen")
    ap.add_argument("--solo", nargs="+", default=[], help="solo estas mudas, con su cabeza, aunque ya esten")
    ap.add_argument("--res", type=int, default=RES, help="el lado de cada vista (multiplo de 64)")
    ap.add_argument("--vistas", type=int, default=VISTAS, help="a lo sumo, cuantas vistas (6 o mas)")
    ap.add_argument("--semilla", type=int, default=SEMILLA, help="otra, si una pintada salio con una mancha")
    ap.add_argument("--otra-vez", action="store_true", help="sin pintar: hornea las vistas que ya estan en build/albedo")
    ap.add_argument("--malla")
    ap.add_argument("--imagen", nargs="+", help="una o varias de la misma cosa (la principal primero), recortadas o no")
    ap.add_argument("--salida")
    a = ap.parse_args()
    sys.path.insert(0, HERE)
    if a.malla:
        from PIL import Image
        trabajos = [dict(malla=a.malla, imagenes=[Image.open(x) for x in a.imagen], salida=a.salida)]
    elif a.protagonista:
        trabajos = trabajos_protagonista(a.repintar or a.otra_vez, a.solo)
    else:
        ap.error("falta --protagonista o --malla")
    return 1 if trabajos and pintar(trabajos, a.res, a.vistas, a.semilla, a.otra_vez) else 0


if __name__ == "__main__":
    sys.exit(main())
