#!/usr/bin/env python3
"""Los sonidos del juego: los que sirven de los paquetes subidos a IMPORTED/Sound/SFX, convertidos para el juego.

  python3 tools/sonido/sonidos.py [<carpeta de los paquetes>] [--salida <carpeta>] [--solo <id>,<id>...]

(Los paquetes, en arte/fuentes/sonidos: solo los archivos que se usan, arte/fuentes/README.md. La salida, de serie,
assets/sonidos. Hace falta ffmpeg con libvorbis. --solo rehace esos y nada mas: los otros quedan como estaban.)

Lo que no esta en los paquetes y se puede hacer, se hace aqui (SINTETICOS): las gotas que caen en el agua de una cueva, con
su eco, y el aleteo de los murcielagos (docs/PLAN_CUEVAS_GRANDES.md, D11); y el choque de dos aceros, cuando dos golpean a
la vez (src/game/combat_game.c).

El juego no lleva musica: el ambiente natural (el viento, el bosque de dia y de noche, la lluvia, la tormenta, el rio,
la cascada, el mar, la cueva y el fuego, en bucle) y los sonidos de lo que pasa (los pasos segun el suelo, las aves, el
agua, los golpes, el arco, los quejidos, beber y comer). SONIDOS dice de donde sale cada uno.

Cada uno, a assets/sonidos/<id>.ogg: mono, 22 050 Hz, Vorbis, y nivelado (los bucles, a un volumen medio parecido; los
golpes, con el pico a -3 dB), para que el juego los mezcle con sus propios volumenes (src/sim/sonido.c). Los bucles,
ademas, sin costura: el final se funde con el principio (un segundo), asi no chasquean al dar la vuelta. Los creditos,
en assets/sonidos/CREDITOS.md.
"""
import os
import re
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
SALIDA = os.path.join(ROOT, "assets", "sonidos")

TOM = "Free Fantasy SFX Pack By TomMusic/Free Fantasy SFX Pack By TomMusic/OGG Files"
CI = "400 Sounds Pack"
EXTRA = "96 Extra SFX"
PAQUETES = {
    TOM: ("Free Fantasy 200 SFX Pack, de TomMusic", "https://tommusic.itch.io/free-fantasy-200-sfx-pack",
          "libre de regalías, también en proyectos comerciales; el crédito se agradece"),
    CI: ("400 Sounds Pack, de Chequered Ink", "https://ci.itch.io/400-sounds-pack", "libre para uso comercial"),
    EXTRA: ("96 Extra SFX", "", "subido por el usuario a IMPORTED/Sound/SFX"),
}

# id: (paquete, archivo dentro del paquete, bucle). Los ids son los de src/game/audio_game.c (SND_*).
SONIDOS = {
    # El ambiente, en bucle.
    "viento": (CI, "Environment/ambient_wind.wav", True),
    "bosque_dia": (TOM, "BGS Loops/Forest Day/Forest Day.ogg", True),
    "bosque_noche": (TOM, "BGS Loops/Forest Night/Forest Night.ogg", True),
    "lluvia": (TOM, "BGS Loops/Forest Day/Forest Day Rain.ogg", True),
    "tormenta": (TOM, "BGS Loops/Forest Day/Forest Day Storm.ogg", True),
    "rio": (TOM, "SFX/Waterfalls Rivers and Streams/River Stream Loop.ogg", True),
    "cascada": (TOM, "SFX/Waterfalls Rivers and Streams/Waterfall Loop.ogg", True),
    "mar": (TOM, "BGS Loops/Sea/Sea.ogg", True),
    "cueva": (TOM, "BGS Loops/Cave/Cave.ogg", True),
    "fuego": (TOM, "SFX/Torch/Torch Loop.ogg", True),
    # Los pasos, segun el suelo (cuatro de cada uno, para no repetir).
    **{f"paso_{suelo}_{k}": (TOM, f"SFX/Footsteps/{carpeta}/{carpeta} Walk {k}.ogg", False)
       for suelo, carpeta in (("tierra", "Dirt"), ("piedra", "Stone"), ("agua", "Water"), ("madera", "Wood"))
       for k in range(1, 5)},
    # Las aves, de vez en cuando (en el bosque de dia y en la estepa).
    "ave": (EXTRA, "bird_tweet.wav", False),
    "cuervo_1": (EXTRA, "crow_1.wav", False),
    "cuervo_2": (EXTRA, "crow_2.wav", False),
    "cuervos": (EXTRA, "crows_multiple.wav", False),
    "grajilla": (EXTRA, "jackdaw.wav", False),
    # El agua y el cuerpo.
    "chapoteo": (EXTRA, "splash_quick.wav", False),
    "beber": (EXTRA, "human_gulp.wav", False),
    "comer": (CI, "Other/munching_food.wav", False),
    **{f"quejido_{k}": (CI, f"Human/man_{k}.wav", False) for k in range(1, 4)},
    # El combate.
    **{f"espada_tajo_{k}": (TOM, f"SFX/Attacks/Sword Attacks Hits and Blocks/Sword Attack {k}.ogg", False) for k in range(1, 4)},
    **{f"espada_impacto_{k}": (TOM, f"SFX/Attacks/Sword Attacks Hits and Blocks/Sword Impact Hit {k}.ogg", False) for k in range(1, 4)},
    **{f"espada_bloqueo_{k}": (TOM, f"SFX/Attacks/Sword Attacks Hits and Blocks/Sword Blocked {k}.ogg", False) for k in range(1, 4)},
    "espada_parry": (TOM, "SFX/Attacks/Sword Attacks Hits and Blocks/Sword Parry 1.ogg", False),
    **{f"arco_disparo_{k}": (TOM, f"SFX/Attacks/Bow Attacks Hits and Blocks/Bow Attack {k}.ogg", False) for k in range(1, 3)},
    **{f"flecha_impacto_{k}": (TOM, f"SFX/Attacks/Bow Attacks Hits and Blocks/Bow Impact Hit {k}.ogg", False) for k in range(1, 3)},
    "golpe_puno": (CI, "Combat and Gore/punch.wav", False),
    "patada": (CI, "Combat and Gore/kick.wav", False),
    # El trabajo: martillar o forjar.
    **{f"martillo_{k}": (TOM, f"SFX/Chopping and Mining/mine {k}.ogg", False) for k in range(1, 3)},
}


def volumen_medio(ruta):
    """El volumen medio y el pico (dB), de ffmpeg volumedetect."""
    r = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-i", ruta, "-af", "volumedetect", "-f", "null", "-"],
                       capture_output=True, text=True)
    media = float(re.search(r"mean_volume: (-?[\d.]+) dB", r.stderr).group(1))
    pico = float(re.search(r"max_volume: (-?[\d.]+) dB", r.stderr).group(1))
    return media, pico


HZ = 22050
FUNDIDO = 1.0  # los segundos en que el final de un bucle se funde con su principio


def sin_costura(x):
    """El bucle con su final fundido en el principio (a potencia constante): el ultimo trozo de x pasa a sonar debajo
    del primero, asi el sonido sigue sin salto al volver a empezar. Queda mas corto por lo que dura el fundido."""
    c = min(int(FUNDIDO * HZ), len(x) // 4)
    t = np.linspace(0.0, 1.0, c, endpoint=False, dtype=np.float32)
    y = x[:len(x) - c].copy()
    y[:c] = x[:c] * np.sqrt(t) + x[len(x) - c:] * np.sqrt(1.0 - t)
    return y


def convertir(origen, destino, bucle):
    media, pico = volumen_medio(origen)
    # Los bucles, a -24 dB de media (sin pasar de -1 de pico); los golpes, con el pico a -3 dB.
    gan = min(-24.0 - media, -1.0 - pico) if bucle else -3.0 - pico
    cod = ["-c:a", "libvorbis", "-q:a", "0" if bucle else "2", destino]
    if not bucle:
        subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", origen, "-ac", "1", "-ar", str(HZ),
                        "-af", f"volume={gan:.2f}dB"] + cod, check=True)
        return
    crudo = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-i", origen, "-ac", "1", "-ar", str(HZ),
                            "-af", f"volume={gan:.2f}dB", "-f", "f32le", "-"], capture_output=True, check=True).stdout
    y = sin_costura(np.frombuffer(crudo, np.float32))
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "f32le", "-ar", str(HZ), "-ac", "1",
                    "-i", "-"] + cod, input=np.clip(y, -1.0, 1.0).astype(np.float32).tobytes(), check=True)


# ------------------------------------------------------------------ los que se hacen aqui (D11)
def banda(x, lo, hi):
    """x con solo las frecuencias de lo a hi Hz (los bordes, suaves: media octava)."""
    f = np.fft.rfftfreq(x.size, 1.0 / HZ)
    m = np.clip((f - lo * 0.7) / (lo * 0.3), 0.0, 1.0) * np.clip((hi * 1.4 - f) / (hi * 0.4), 0.0, 1.0)
    return np.fft.irfft(np.fft.rfft(x) * m, x.size)


def eco_de_cueva(x, cola=0.6):
    """El eco de la roca: el sonido que vuelve de las paredes, cada vez mas tarde, mas bajo y mas apagado."""
    y = np.concatenate([x, np.zeros(int(cola * HZ))])
    for k, (retardo, gan) in enumerate(((0.083, 0.34), (0.171, 0.22), (0.263, 0.14), (0.372, 0.09), (0.49, 0.05))):
        d = int(retardo * HZ)
        golpe = banda(x, 200.0, 4000.0 - 600.0 * k)  # la roca se come los agudos
        y[d:d + x.size] += golpe * gan
    return y


def gota(semilla, tono):
    """Una gota que cae en el agua quieta de una cueva: el chasquido del golpe y la burbuja, un tono que sube de golpe y se
    apaga en unas centesimas; despues, su eco en la roca."""
    rng = np.random.default_rng(semilla)
    t = np.arange(int(0.25 * HZ)) / HZ
    f = tono * (1.0 + 1.3 * (1.0 - np.exp(-t / 0.018)))
    burbuja = np.sin(2.0 * np.pi * np.cumsum(f) / HZ) * np.exp(-t / 0.045)
    golpe = banda(rng.standard_normal(t.size) * np.exp(-t / 0.003), 1500.0, 7000.0) * 0.35
    return eco_de_cueva(burbuja + golpe)


def aleteo(semilla):
    """Los murcielagos que se echan a volar: cinco pares de alas, cada uno a su ritmo, cada golpe un soplo de ruido
    (entre 500 y 3500 Hz) que sube y baja; entran juntos y se alejan."""
    rng = np.random.default_rng(semilla)
    dur = 1.8
    n = int(dur * HZ)
    y = np.zeros(n)
    m = int(0.035 * HZ)
    env = np.sin(np.linspace(0.0, np.pi, m)) ** 2
    for _ in range(5):
        ritmo = 10.0 + 4.0 * rng.random()
        t = rng.random() * 0.25
        fin = dur - rng.random() * 0.5
        while t < fin:
            k = int(t * HZ)
            if k + m > n:
                break
            y[k:k + m] += rng.standard_normal(m) * env * (0.5 + 0.5 * rng.random())
            t += 1.0 / ritmo
    y = banda(y, 500.0, 3500.0)
    tt = np.arange(n) / HZ
    return y * np.minimum(1.0, np.minimum(tt / 0.12, (dur - tt) / 0.5))


def choque(semilla, tono):
    """Dos aceros que chocan de filo (los dos golpean a la vez y ninguno pasa): el golpe seco, un chasquido de ruido agudo;
    el tañido de las dos hojas, cada una con los modos de una barra libre (1 : 2,76 : 5,40 : 8,93) a su tono, que baten
    entre si; y el roce de una hoja que resbala por la otra. Mas largo y mas brillante que el bloqueo y el parry de los
    paquetes: se reconoce."""
    rng = np.random.default_rng(semilla)
    n = int(1.1 * HZ)
    t = np.arange(n) / HZ
    golpe = banda(rng.standard_normal(n) * np.exp(-t / 0.004), 2000.0, 9000.0) * 0.6
    tanido = np.zeros(n)
    for hoja, f0 in enumerate((tono, tono * 1.037)):
        for r, a, tau in ((1.0, 1.0, 0.55), (2.76, 0.6, 0.32), (5.40, 0.35, 0.18), (8.93, 0.2, 0.09)):
            tanido += a * (1.0 - 0.1 * hoja) * np.sin(2.0 * np.pi * f0 * r * t + rng.random() * 2.0 * np.pi) * np.exp(-t / tau)
    roce = banda(rng.standard_normal(n), 2500.0, 7000.0) * np.clip(t / 0.01, 0.0, 1.0) * np.exp(-np.maximum(t - 0.02, 0.0) / 0.07)
    y = golpe + 0.35 * tanido + 0.25 * roce
    a = int(0.0015 * HZ)
    y[:a] *= np.linspace(0.0, 1.0, a)  # sin chasquido al empezar
    return y


# id: (como se hace, de donde sale). Los ids son los de src/game/audio_game.c (SND_*).
SINTETICOS = {
    "gota_1": (lambda: gota(11, 1150.0), "una gota en el agua, con el eco de la roca"),
    "gota_2": (lambda: gota(12, 1420.0), "otra, mas aguda"),
    "gota_3": (lambda: gota(13, 960.0), "otra, mas grave"),
    "aleteo": (lambda: aleteo(7), "cinco murcielagos que se echan a volar"),
    "choque_1": (lambda: choque(21, 960.0), "dos aceros que chocan de filo: el golpe, el tañido de las hojas y el roce"),
    "choque_2": (lambda: choque(22, 1080.0), "otro, mas agudo"),
    "choque_3": (lambda: choque(23, 820.0), "otro, mas grave"),
}


def sintetizar(sid, destino):
    """Con el pico a -3 dB, como los golpes de los paquetes."""
    y = np.asarray(SINTETICOS[sid][0](), np.float64)
    y *= 10.0 ** (-3.0 / 20.0) / max(1e-9, float(np.max(np.abs(y))))
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "f32le", "-ar", str(HZ), "-ac", "1", "-i", "-",
                    "-c:a", "libvorbis", "-q:a", "2", destino], input=y.astype(np.float32).tobytes(), check=True)


def main():
    global SALIDA
    args = sys.argv[1:]
    if "--salida" in args:  # otra carpeta (para comprobar sin tocar assets/sonidos)
        k = args.index("--salida")
        SALIDA = os.path.abspath(args[k + 1])
        del args[k:k + 2]
    solo = None
    if "--solo" in args:  # rehacer solo esos (los otros quedan como estan)
        k = args.index("--solo")
        solo = set(args[k + 1].split(","))
        del args[k:k + 2]
        malos = solo - set(SONIDOS) - set(SINTETICOS)
        if malos:
            raise SystemExit(f"--solo: no hay {', '.join(sorted(malos))}")
    if len(args) > 1 or (args and args[0].startswith("-")):
        raise SystemExit(__doc__)
    base = args[0] if args else os.path.join(ROOT, "arte", "fuentes", "sonidos")
    os.makedirs(SALIDA, exist_ok=True)
    usados = {}
    for sid, (paquete, archivo, bucle) in SONIDOS.items():
        usados.setdefault(paquete, []).append((sid, archivo))
        if solo is not None and sid not in solo:
            continue
        origen = os.path.join(base, paquete, archivo)
        if not os.path.isfile(origen):
            raise SystemExit(f"{sid}: no esta {origen}")
        destino = os.path.join(SALIDA, sid + ".ogg")
        convertir(origen, destino, bucle)
        print(f"{sid}: {archivo} ({os.path.getsize(destino) // 1024} KB)")
    for sid, (_, que) in SINTETICOS.items():
        if solo is not None and sid not in solo:
            continue
        destino = os.path.join(SALIDA, sid + ".ogg")
        sintetizar(sid, destino)
        print(f"{sid}: {que} ({os.path.getsize(destino) // 1024} KB)")
    if solo is None:
        for viejo in os.listdir(SALIDA):  # sin los que ya no estan en SONIDOS ni en SINTETICOS
            if viejo.endswith(".ogg") and viejo[:-4] not in SONIDOS and viejo[:-4] not in SINTETICOS:
                os.remove(os.path.join(SALIDA, viejo))
    lineas = ["# Créditos de los sonidos", "",
              "Generado por `tools/sonido/sonidos.py` (no editar a mano). Cada sonido del juego, de dónde sale.", ""]
    for paquete, lista in usados.items():
        nombre, url, licencia = PAQUETES[paquete]
        lineas += [f"## {nombre}", "", f"{url + ' · ' if url else ''}{licencia}.", ""]
        lineas += [f"- `{sid}.ogg`: {archivo}" for sid, archivo in lista] + [""]
    lineas += ["## Hechos aquí", "", "Sintetizados por `tools/sonido/sonidos.py` (ruido y tonos, con numpy): son del juego, "
               "con su misma licencia.", ""]
    lineas += [f"- `{sid}.ogg`: {que}" for sid, (_, que) in SINTETICOS.items()] + [""]
    open(os.path.join(SALIDA, "CREDITOS.md"), "w", encoding="utf-8").write("\n".join(lineas))
    total = sum(os.path.getsize(os.path.join(SALIDA, f)) for f in os.listdir(SALIDA))
    print(f"{len(SONIDOS) + len(SINTETICOS)} sonidos, {total / 1048576:.1f} MB en {os.path.relpath(SALIDA, ROOT)}")


if __name__ == "__main__":
    main()
