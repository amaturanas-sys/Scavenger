#!/usr/bin/env bash
# Capturas de todas las pantallas del juego (para docs/CAPTURAS.md).
# Uso: tools/capturas.sh [carpeta_build]   (por defecto build/; necesita xvfb-run en Linux)
# Escribe docs/capturas/*.png a 640x360, la resolucion real del juego.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-$ROOT/build}"
OUT="$ROOT/docs/capturas"
mkdir -p "$OUT"
cd "$BUILD"
export LIBGL_ALWAYS_SOFTWARE=1
shot() { # nombre cuadros [opciones...] (con la camara lejana, la de siempre; --vista cerca en las opciones la cambia)
  local name="$1" frames="$2"
  shift 2
  xvfb-run -a -s "-screen 0 1280x720x24" ./estepa --vista lejos --screenshot "$OUT/$name.png" --frames "$frames" "$@" >/dev/null 2>&1
  test -s "$OUT/$name.png" && echo "  $name.png"
}
echo "Capturas en $OUT:"
# Una partida guardada en el hueco 1 (con su minifoto) para la pantalla de cargar.
xvfb-run -a -s "-screen 0 1280x720x24" ./estepa --screenshot /tmp/estepa_guardado.png --frames 40 --autoguardar 1 >/dev/null 2>&1 || true
shot 01_titulo 20 --menu
shot 02_cargar 20 --huecos
shot 03_instructivo 20 --instructivo
shot 04_juego 60 --vista cerca
shot 05_controles 30 --controles
shot 06_pausa 30 --pausa
shot 07_guardar 30 --guardar
shot 08_acciones 30 --pestana 0
shot 09_obras 30 --pestana 1
shot 10_fabricar 30 --pestana 2
shot 11_reparar 30 --pestana 3
shot 12_inventario 30 --inventario
shot 13_equipo 30 --equipo --heridas
shot 14_jinetes 40 --enemigos jinetes
shot 15_botin 30 --botin
shot 16_galeria 40 --galeria
# A caballo (v0.17.3): el jugador en la silla de su caballo, quieto y de lado.
shot jinete 40 --montado quieto --giro-camara 90 --vista cerca
# Al galope tendido (v0.17.5): la montura anda con el clip de su velocidad, de lado.
shot jinete_galope 70 --montado galope --giro-camara 90 --vista media
# El rebaño de ovejas, cada una con su pelaje (v0.17.5: src/sim/coats.h), y la liebre, que cruza de lado delante de la
# camara (--liebre: fg_test_hare): de verano, sentada, salta y se vuelve a sentar; de invierno, blanca, huye. Las tiras,
# ocho cuadros seguidos recortados en la franja por donde pasa.
shot rebano_ovejas 60 --pos -12 17 --rumbo 319 --dron 7 --camara 0.55 --dia 10 --minuto 7
liebre() { # nombre marcha cada [opciones...]
  local name="$1" how="$2" step="$3"
  shift 3
  xvfb-run -a -s "-screen 0 1280x720x24" ./estepa --vista media --liebre "$how" --frames 150 --secuencia 8 "$step" "$@" \
      --screenshot "/tmp/estepa_liebre_$name.png" >/dev/null 2>&1 || true
  montage "/tmp/estepa_liebre_${name}_0[0-7].png[640x110+0+195]" -tile 2x4 -geometry +0+0 -depth 8 "$OUT/liebre_$name.png" \
      2>/dev/null && echo "  liebre_$name.png"
}
liebre saltos paso 6 --dia 10
liebre huida galope 2
# Las personas de la gente (v0.18.0: tools/modelos/personajes.py y src/sim/gente.c): una banda de bandidos, cada uno con
# su persona y sus colores, y una persona sola, animada con los clips de su clase, de frente y de espaldas.
shot gente_banda 110 --enemigos bandidos --vista cerca
shot gente_persona 60 --ver personaje.gente.p24 --patron empunado
# Las manos (docs/PLAN_TACTICO_Y_CUEVAS.md, A1): los cuatro botones con el escudo solo (la espada al cinto),
# la espada sola (el escudo a la espalda), todo guardado y con un rehen.
shot manos_escudo 40 --enemigos bandidos --manos escudo
shot manos_espada 40 --enemigos bandidos --manos espada
shot manos_nada 40 --enemigos bandidos --manos nada
shot manos_rehen 60 --enemigos bandidos --rehen
montage "$OUT"/manos_{escudo,espada,nada,rehen}.png -tile 2x2 -geometry +0+0 -depth 8 "$OUT/las_manos.png" 2>/dev/null &&
    echo "  las_manos.png"
# Los arreglos del combate (v0.17.4): la guardia en alto (K mantenida) y la que cae sin aguante; la lanza ligera, que
# golpea de punta (H) y se levanta sobre el hombro para arrojarla (J); el ultimo aliento, de rodillas con su cuenta, y
# en pie con la vista en tunel. La guardia rota dura 1,8 s (hasta recobrar un 30 % de aguante) y el juego avanza con el
# tiempo de cada cuadro: con 0,01 de aguante y K desde el cuadro 21, el cuadro 60 cae en esa ventana de 20 a 60 fps.
shot combate_guardia 60 --tecla k 30 200 --giro-camara 225 --vista cerca
shot combate_guardia_rota 60 --aguante 0.01 --tecla k 21 400 --giro-camara 225 --vista cerca
shot combate_estocada 68 --usar-casilla 5 20 --tecla h 60 2 --giro-camara 270 --vista cerca
shot combate_apuntar 80 --usar-casilla 5 20 --tecla j 40 60 --giro-camara 270 --vista cerca
shot combate_rodillas 150 --ultimo-aliento rodillas --giro-camara 225 --vista media
shot combate_en_pie 150 --ultimo-aliento en_pie --vista media
montage "$OUT"/combate_{guardia,guardia_rota,estocada,apuntar,rodillas,en_pie}.png -tile 2x3 -geometry +0+0 -depth 8 \
    "$OUT/el_combate.png" 2>/dev/null && echo "  el_combate.png"
# El sistema tactico (A2 a A4): la fila de la barra rapida en el inventario (1-0), el objetivo elegido (O) y la cobertura
# junto a una roca del mundo (C).
shot tactico_barra 30 --inventario
shot tactico_objetivo 50 --enemigos bandidos --objetivo
shot tactico_cobertura 60 --cubierto --enemigos bandidos
# Las cuevas (B1 a B3): las bocas (con los guardias de una habitada), adentro con la antorcha (la guarida de fieras, la
# Cisterna de los forajidos), el prisionero y lo que pasa al liberarlo (se une, o traiciona), y la misma recamara a
# oscuras y con la antorcha.
shot cueva_boca_forajidos 45 --ir boca-forajidos --dron 7 --camara 0.3
shot cueva_boca_fieras 45 --ir boca-animal --dron 6 --camara 0.3
shot cueva_boca_imperio 45 --ir boca-imperio --dron 7 --camara 0.3
shot cueva_boca_tribu 45 --ir boca-tribu --dron 7 --camara 0.3
shot cueva_boca_abandonada 45 --ir boca-abandonada --dron 7 --camara 0.3
shot cueva_explorar 30 --ir boca-abandonada --caminar adelante
shot cueva_pasillo 40 --cueva tribu:pasillo3 --antorcha
shot cueva_fieras 40 --cueva animal:nido --antorcha
shot cueva_habitada 40 --cueva forajidos:0 --antorcha
shot cueva_prisionero 40 --cueva forajidos:dialogo --antorcha
shot cueva_rescate 40 --cueva imperio:dialogo --antorcha --cueva-f
shot cueva_traicion 40 --cueva forajidos:dialogo --antorcha --cueva-f
shot cueva_oscura 40 --cueva abandonada:1
shot cueva_antorcha 40 --cueva abandonada:1 --antorcha
montage "$OUT"/cueva_{boca_forajidos,habitada,prisionero,oscura}.png -tile 2x2 -geometry +0+0 -depth 8 "$OUT/las_cuevas.png" 2>/dev/null &&
    echo "  las_cuevas.png"
# Cada tipo por dentro (docs/PLAN_CUEVAS_GRANDES.md, «El plan de cada tipo»): el lago y los hongos de la guarida, la luz
# del agujero de la abandonada, los jergones de los forajidos, las alfombras de la tribu y las salas labradas del imperio.
shot cueva_tipo_fieras 40 --cueva animal:poza --antorcha
shot cueva_tipo_fieras_racimo 40 --cueva animal:estalagmitas --antorcha
shot cueva_tipo_abandonada 40 --cueva abandonada:claraboya --antorcha
shot cueva_tipo_forajidos 40 --cueva forajidos:jergon --antorcha
shot cueva_tipo_tribu 40 --cueva tribu:alfombra --antorcha
shot cueva_tipo_tribu_pintura 40 --cueva tribu:pintura --antorcha
shot cueva_tipo_imperio 40 --cueva imperio:0 --antorcha --dron 9 --camara 0.35
shot cueva_tipo_imperio_tunel 40 --cueva imperio:pasillo2 --antorcha
montage "$OUT"/cueva_tipo_{fieras,abandonada,forajidos,tribu,imperio,imperio_tunel}.png -tile 2x3 -geometry +0+0 -depth 8 \
    "$OUT/cuevas_por_tipo.png" 2>/dev/null && echo "  cuevas_por_tipo.png"
# Los detalles de adentro (docs/PLAN_CUEVAS_GRANDES.md, C3 a C14): el cofre, una estalagmita, el derrumbe, la fuente, el
# lago con la luz encima, el osario, la antorcha de la pared, la celda, la puerta del calabozo, la escalera del imperio y
# su arco, y la boca vista desde adentro, de dia y de noche.
shot cueva_cofre 40 --cueva forajidos:cofre --antorcha --dron 3 --camara 0.35
shot cueva_estalagmita 40 --cueva animal:estalagmita --antorcha --dron 3 --camara 0.25
shot cueva_derrumbe 40 --cueva abandonada:derrumbe --antorcha --dron 5 --camara 0.3
shot cueva_fuente 40 --cueva animal:fuente --antorcha --dron 3 --camara 0.3
shot cueva_lago 40 --cueva animal:lago --antorcha --dron 9 --camara 0.25
shot cueva_osario 40 --cueva animal:osamenta --antorcha --dron 3 --camara 0.3
shot cueva_antorcha_pared 40 --cueva forajidos:antorcha_pared --antorcha --dron 2.5 --camara 0.15
shot cueva_celda 40 --cueva forajidos:celda --antorcha --dron 3 --camara 0.25
shot cueva_puerta 40 --cueva forajidos:puerta --antorcha --dron 7 --camara 0.15
shot cueva_escalera 40 --cueva imperio:pasillo5 --antorcha
shot cueva_arco 40 --cueva imperio:arco --antorcha --dron 3 --camara 0.2
shot cueva_boca_adentro 40 --cueva abandonada:boca --dron 6 --camara 0.45
shot cueva_boca_adentro_noche 40 --cueva abandonada:boca --minuto 18
montage "$OUT"/cueva_{cofre,fuente,lago,celda,puerta,escalera,arco,boca_adentro}.png -tile 2x4 -geometry +0+0 -depth 8 \
    "$OUT/cuevas_detalles.png" 2>/dev/null && echo "  cuevas_detalles.png"
# Las cuevas vivas (docs/PLAN_CUEVAS_GRANDES.md, D1 a D8): las gotas del racimo, un murcielago espantado, la pelea con los
# forajidos junto al fuego, la niebla verde, lo verde de la boca, la veta que destella, el odre en la fuente, el abrigo de
# la roca en invierno y la fiera de la guarida: despierta y te busca, huye malherida (con renombre) o deja su botin.
shot cueva_gotas 40 --cueva animal:racimo --antorcha --dron 4 --camara 0.2
shot cueva_murcielagos 120 --cueva animal:murcielagos --antorcha
shot cueva_pelea 150 --cueva forajidos:fogata --antorcha --dron 6 --camara 0.35
shot cueva_niebla 40 --cueva abandonada:claraboya
shot cueva_verde 40 --cueva animal:boca
shot cueva_veta 40 --cueva abandonada:veta --antorcha --dron 2.5 --camara 0.2
shot cueva_odre 60 --cueva animal:fuente --antorcha --usar-casilla 3 20
shot cueva_abrigo 40 --dia 24 --cueva animal:1 --antorcha
shot cueva_fiera 25 --cueva animal:fiera --antorcha
shot cueva_huye 280 --cueva animal:fiera --antorcha --renombre 10 --tecla h 60 --tecla h 90 --tecla h 120 --tecla h 150 \
    --tecla h 180 --tecla h 210
shot cueva_botin 700 --cueva animal:nido --antorcha --tecla h 60 --tecla h 120 --tecla h 180 --tecla h 240 --tecla h 300 \
    --tecla h 360
montage "$OUT"/cueva_{gotas,murcielagos,pelea,veta,odre,abrigo,fiera,botin}.png -tile 2x4 -geometry +0+0 -depth 8 \
    "$OUT/cuevas_vivas.png" 2>/dev/null && echo "  cuevas_vivas.png"
# Las trampas (D9): la losa que se hunde, con la antorcha (y a oscuras, nada) y pisada: los dardos en la otra pared.
shot cueva_trampa 25 --cueva imperio:trampa --antorcha --camara 0.75 --dron 2.4
shot cueva_trampa_oscura 25 --cueva imperio:trampa --camara 0.75 --dron 2.4
shot cueva_trampa_pisada 30 --cueva imperio:trampa_encima --antorcha --camara 0.8 --dron 3
# Los escondites (D10): la grieta de la pared falsa, con el polvo y la llama que tira hacia ella, y el nicho ya abierto.
shot cueva_escondite 30 --cueva abandonada:escondite --antorcha --camara 0.3 --dron 3
shot cueva_escondite_abierto 90 --cueva abandonada:escondite --antorcha --camara 0.3 --dron 3 --tecla f 20 --tecla f 50
montage "$OUT"/cueva_{trampa,trampa_pisada,escondite,escondite_abierto}.png -tile 2x2 -geometry +0+0 -depth 8 \
    "$OUT/cuevas_juego.png" 2>/dev/null && echo "  cuevas_juego.png"
# El mundo (docs/MUNDO.md): a pie en cada sitio (verano, mediodia) y la vista orbital.
for p in estepa meandro arroyo bosque altiplano trenzado hielo cumbre mar desierto muro canal capital aldea guarida tribu rival kurgan caravasar ovoo ciudad \
         asentamiento lago desborde cascada lengua; do
    shot "mundo_$p" 90 --dia 11 --minuto 7 --ir "$p" --camara 0.12
done
# Los muros del borde enteros, de lejos (v0.14.2), y las formaciones del paisaje.
for p in panorama-hielo panorama-muro; do
    shot "mundo_$p" 90 --dia 11 --minuto 7 --ir "$p" --camara 0.06
done
# La v0.17.0 (docs/MUNDO.md): el arrecife con su pasto marino y sus algas y el mar hondo, las transiciones de la estepa al
# bosque (en manchas) y al desierto (seca), y la frontera del bosque con el desierto (los arboles secos y muertos).
shot mundo_arrecife 90 --dia 11 --minuto 7 --ir arrecife --dron 10 --camara 0.65
shot mundo_linde-bosque 90 --dia 11 --minuto 7 --ir linde-bosque --dron 60 --camara 0.6
shot mundo_linde-desierto 90 --dia 11 --minuto 7 --ir linde-desierto --dron 24 --camara 0.4
shot mundo_bosque-seco 90 --dia 11 --minuto 7 --ir bosque-seco --dron 18 --camara 0.4
montage "$OUT"/mundo_{arrecife,linde-bosque,linde-desierto,bosque-seco}.png -tile 2x2 -geometry +0+0 -depth 8 \
    "$ROOT/docs/mundo/v0.17.png" 2>/dev/null && echo "  docs/mundo/v0.17.png"
# La v0.17.1 (assets/models/README.md, «El equipo de los humanoides: el patron»): el equipo del patron puesto en el cuerpo
# comun, guardado y empunado, y cada casco en la cabeza del maniqui, de tres cuartos.
shot equipo_guardado 40 --ver personaje.base.cuerpo_comun --patron guardado
shot equipo_empunado 40 --ver personaje.base.cuerpo_comun --patron empunado
for c in oro_padre fieltro culto mascara_culto laminar_cuero bronce escamas_hierro malla; do
    shot "casco_$c" 40 --ver "armadura.casco.$c" --desde tres_cuartos
done
montage "$OUT"/casco_{oro_padre,fieltro,culto,mascara_culto,laminar_cuero,bronce,escamas_hierro,malla}.png -tile 4x2 -geometry +0+0 \
    -depth 8 "$OUT/los_cascos.png" 2>/dev/null && echo "  los_cascos.png"
shot formaciones_desierto 40 --formaciones desierto
shot formaciones_hielo 40 --formaciones hielo
montage "$OUT"/{mundo_muro,mundo_panorama-muro,mundo_hielo,formaciones_desierto}.png -tile 2x2 -geometry +0+0 -depth 8 \
    "$ROOT/docs/mundo/muros.png" 2>/dev/null && echo "  docs/mundo/muros.png"
mkdir -p "$ROOT/docs/mundo"
montage "$OUT"/mundo_{lago,desborde,cascada,meandro,trenzado,arroyo}.png -tile 3x2 -geometry +0+0 -depth 8 "$ROOT/docs/mundo/agua.png" 2>/dev/null &&
    echo "  docs/mundo/agua.png"
# Las estaciones del agua (docs/AGUA.md, fase 2): el mismo lugar en dos momentos del año. El rio del glaciar
# antes y despues de secarse; el lago antes y despues de helarse; el mar al romperse su hielo y helado; la lengua
# del glaciar en la primavera y retirada en el verano.
shot estacion_meandro_otono 90 --dia 17 --minuto 7 --ir meandro --camara 0.3
shot estacion_meandro_invierno 90 --dia 20 --minuto 7 --ir meandro --camara 0.3
shot estacion_lago_otono 90 --dia 21 --minuto 7 --ir lago --dron 30 --camara 0.45
shot estacion_lago_invierno 90 --dia 25 --minuto 7 --ir lago --dron 30 --camara 0.45
shot estacion_mar_deshielo 90 --dia 5 --minuto 7 --ir mar --camara 0.2
shot estacion_mar_invierno 90 --dia 26 --minuto 7 --ir mar --camara 0.2
shot estacion_lengua_primavera 90 --dia 6 --minuto 7 --ir lengua --camara 0.25
shot estacion_lengua_verano 90 --dia 9 --minuto 7 --ir lengua --camara 0.25
mkdir -p "$ROOT/docs/mundo"
montage "$OUT"/estacion_{meandro_otono,meandro_invierno,lago_otono,lago_invierno,mar_deshielo,mar_invierno,lengua_primavera,lengua_verano}.png \
    -tile 2x4 -geometry +0+0 -depth 8 "$ROOT/docs/mundo/estaciones.png" 2>/dev/null && echo "  docs/mundo/estaciones.png"
# Hielo, nado y pesca (docs/AGUA.md, fase 3): la escolta cruza un rio a nado y sale a la orilla; un companero que
# rompio el hielo espera a que lo saquen; el agujero para pescar en el lago helado.
shot agua_nado 50 --dia 11 --minuto 7 --ir meandro --trampa nado --camara 0.2
shot agua_orilla 160 --dia 11 --minuto 7 --ir meandro --trampa nado --camara 0.2
shot agua_hundido 40 --dia 25 --minuto 7 --ir lago --trampa hundido --camara 0.3
shot agua_pesca 60 --dia 25 --minuto 7 --ir lago --trampa agujero --camara 0.4
montage "$OUT"/agua_{nado,orilla,hundido,pesca}.png -tile 2x2 -geometry +0+0 -depth 8 "$ROOT/docs/mundo/hielo_nado_pesca.png" 2>/dev/null &&
    echo "  docs/mundo/hielo_nado_pesca.png"
# Como se ve el agua (docs/AGUA.md, fase 4): la corriente del rio con la espuma de quien nada, las olas del mar en
# las rocas, un lago glaciar por su desborde, los rapidos de un arroyo, la cascada de cerca (la cortina y la bruma)
# y el agua sin su shader (--sin-shader: lo que queda si no compila).
shot agua_corriente 60 --dia 11 --minuto 7 --ir meandro --trampa nado --camara 0.35
shot agua_olas 60 --dia 11 --minuto 7 --ir mar --dron 6 --camara 0.45
shot agua_lago 60 --dia 11 --minuto 7 --ir desborde --camara 0.3
shot agua_rapidos 60 --dia 11 --minuto 7 --ir rapidos --camara 0.3
shot agua_cascada 60 --dia 11 --minuto 7 --ir cascada-pie --camara 0.12
shot agua_respaldo 60 --dia 11 --minuto 7 --ir mar --dron 6 --camara 0.45 --sin-shader
montage "$OUT"/agua_{corriente,olas,lago,rapidos,cascada,respaldo}.png -tile 2x3 -geometry +0+0 -depth 8 "$ROOT/docs/mundo/como_se_ve_el_agua.png" \
    2>/dev/null && echo "  docs/mundo/como_se_ve_el_agua.png"
# Las naves (docs/AGUA.md, «Las naves»): la de escudos de un puerto, saliendo a remo (de atras); de costado, de camino
# (el jugador nada a su lado); y pescando, con los remos quietos en el agua y la cana del pescador en la popa.
shot naves_remando 60 --dia 11 --minuto 1.2 --ir bote --vista media
shot naves_costado 60 --dia 11 --minuto 2.2 --ir bote-lado --vista media
shot naves_pesca 60 --dia 11 --minuto 8 --ir bote-lado --vista media
# En invierno (v0.18.10), con el mar helado: la nave varada en su amarre, ladeada y sin nadie.
shot naves_varada 90 --dia 26 --minuto 7 --ir bote --vista media
shot naves_varada_lado 90 --dia 26 --minuto 7 --ir bote-lado --vista media
# Las naves mercantes (v0.18.11): la del primer puerto llega el dia 8 y amarra; el comercio y los marineros; la del muelle.
shot mercante_llega 60 --dia 8 --minuto 0.75 --ir mercante --vista media
shot mercante_amarrada 90 --dia 8 --minuto 7 --ir mercante --vista media
shot mercante_dialogo 40 --dia 8 --minuto 7 --comerciar puerto --vista media
shot mercante_marineros 40 --dia 8 --minuto 7 --comerciar contratar --vista media
shot mercante_muelle 40 --dia 13 --minuto 7 --comerciar muelle --vista media
# Los puentes largos y el agua mas ancha (v0.18.10, docs/AGUA.md): el puente entero de lado, la escolta cruzandolo, el
# jinete, el del canal y su cruce hasta el pie del muro.
shot puentes_lado 60 --dia 11 --minuto 7 --ir puente-arco --camara 0.05
# Las pilas sin apilar (docs/AGUA.md): desde el rio, frente a la junta mas honda, la pila alta sobre sus cimientos.
shot puentes_pila 60 --dia 11 --minuto 7 --ir puente-pila --camara 0.05
# Las murallas de piezas (docs/MUNDO.md, «Las murallas»): la puerta y el antemuro de cada capital, el adarve con su
# escalera y su guardia, la puerta de las torres de adobe, de madera y de piedra, un fuerte con su guarnicion y una
# fortaleza derruida.
for r in estepa bosque altiplano fiordos desierto; do
    shot "murallas_$r" 90 --dia 11 --minuto 7 --ir "muralla-$r" --dron 18 --camara 0.3
done
shot murallas_adarve 90 --dia 11 --minuto 7 --ir adarve-bosque --dron 6 --camara 0.3
shot murallas_torre 90 --dia 11 --minuto 7 --ir torre-desierto --dron 9 --camara 0.25
shot murallas_torre_madera 90 --dia 11 --minuto 7 --ir torre-estepa --dron 9 --camara 0.25
shot murallas_torre_piedra 90 --dia 11 --minuto 7 --ir torre-altiplano --dron 9 --camara 0.25
shot murallas_torre_redonda 90 --dia 11 --minuto 7 --ir torre-fiordos --dron 16 --camara 0.7
shot murallas_fuerte 90 --dia 11 --minuto 7 --ir fuerte --dron 26 --camara 0.5
shot murallas_ruina 90 --dia 11 --minuto 7 --ir fortaleza --dron 42 --camara 0.85
# Las murallas en las laderas (docs/MUNDO.md, «Las murallas»): de frente, desde afuera, la escalonada de piedra de los
# fiordos (en el mundo 31337: en el de siempre, el suelo no sube como ella) y la empalizada de ladera de la estepa.
shot murallas_escalonada 90 --semilla 31337 --dia 11 --minuto 7 --ir escalonada-fiordos --dron 6 --camara 0.12
shot murallas_ladera 90 --dia 11 --minuto 7 --ir ladera-estepa --dron 6 --camara 0.12
# Las tierras quemadas (docs/MUNDO.md, «Las tierras quemadas»): la mancha de la estepa desde arriba (la fortaleza que arde,
# las grietas y las ruinas), su borde a manchones desde mas alto, de noche (las grietas brillan), el pueblo quemado, el
# torreon, un campo de caidos, un bruto que sale al cruce (en el bosque) y, de noche en el bosque, las brasas de la ceniza.
shot quemadas_mancha 120 --dia 11 --minuto 7 --ir quemada-estepa --dron 90 --camara 1.0
shot quemadas_borde 120 --dia 11 --minuto 7 --ir quemada-estepa --dron 170 --camara 1.4
shot quemadas_noche 120 --dia 11 --minuto 25 --ir quemada-estepa-cerca --dron 30 --camara 0.45
shot quemadas_pueblo 90 --dia 11 --minuto 7 --ir quemada-estepa-ruina-7 --dron 30 --camara 0.5
shot quemadas_torreon 90 --dia 11 --minuto 7 --ir quemada-estepa-ruina-6 --dron 26 --camara 0.35
shot quemadas_campo 90 --dia 11 --minuto 7 --ir quemada-estepa-ruina-16 --dron 14 --camara 0.6
shot quemadas_bruto 90 --dia 11 --minuto 7 --ir quemada-bosque-bruto --vista media
shot quemadas_brasas 400 --dia 11 --minuto 25 --ir quemada-bosque-cerca --vista media
# Los naufragios y los restos (docs/MUNDO.md, «Los naufragios»): el casco en la orilla del canal con su pila de anforas y
# sus esqueletos, el pecio en la costa de los fiordos, F que lo registra (y lo que trae), y los esqueletos del kurgan y de
# la ciudad enterrada.
shot naufragio_canal 60 --dia 11 --minuto 7 --ir naufragio-10-cerca --giro-camara 180 --vista media
shot naufragio_mar 60 --dia 11 --minuto 7 --ir naufragio-2 --giro-camara 30 --vista media
shot naufragio_registrar 60 --dia 11 --minuto 7 --ir naufragio-6-cerca --giro-camara 30 --vista media --tecla f 30
shot restos_kurgan 60 --dia 11 --minuto 7 --ir restos-kurgan --giro-camara 30
shot restos_ciudad 60 --dia 11 --minuto 7 --ir restos-ciudad --giro-camara 30
# Los esqueletos de las cuevas (v0.27.1, docs/PLAN_CUEVAS_GRANDES.md, seccion 7): el del suelo de una abandonada, junto a
# lo que cayo del agujero, el preso que murio en su celda y el sentado contra la pared de una sala.
shot restos_cueva 40 --cueva abandonada:esqueleto --antorcha --vista media
shot restos_celda 40 --cueva abandonada:esqueleto_celda --antorcha --camara 0.7 --giro-camara -25 --vista cerca
shot restos_sentado 40 --cueva abandonada:esqueleto_sentado --antorcha --camara 0.5 --giro-camara -40 --vista cerca
# Las posturas de los caidos (v0.27.1, de las referencias de arte/fuentes/restos): los soldados de una refriega de la
# mancha de la estepa, tendidos como en ellas.
shot quemadas_caidos 90 --dia 11 --minuto 7 --ir quemada-estepa-caidos --vista media --giro-camara 25
# Las ciudadelas (docs/PLAN_CIUDADELAS.md): cada capital desde arriba, para compararla con su vista
# (arte/fuentes/mundo/ciudadelas); un fuerte de la estepa seca y las escaleras derechas del bosque.
for r in estepa bosque altiplano fiordos desierto; do
    shot "ciudadela_$r" 150 --dia 11 --minuto 7 --ir "ciudadela-$r" --dron 95 --camara 1.4
done
shot ciudadela_fuerte_estepa 120 --dia 11 --minuto 7 --ir fuerte-estepa --dron 45 --camara 1.25
shot ciudadela_escaleras_bosque 120 --dia 11 --minuto 7 --ir fuerte-bosque --dron 24 --camara 0.7
# La capital de los fiordos en lo más llano de su costa, desde afuera, y su calzada de piedra desde arriba.
shot ciudadela_fiordos_costa 120 --dia 11 --minuto 7 --ir capital-fiordos
shot ciudadela_fiordos_calzada 150 --dia 11 --minuto 7 --ir muralla-fiordos --dron 30 --camara 1.1
# Los edificios de las ciudades, modelos (docs/MODELOS_CIUDADES.md, «Lo que ya llegó»): la plaza de cada capital con su
# palacio y sus casas, una aldea de cada región, el torreón de los fiordos y las terrazas de un fuerte de la estepa seca.
for r in estepa bosque altiplano fiordos desierto; do
    shot "aldea_$r" 120 --dia 11 --minuto 7 --ir "casas-$r" --dron 14 --camara 0.5
done
for r in estepa bosque altiplano desierto; do
    shot "ciudad_$r" 120 --dia 11 --minuto 7 --ir "palacio-$r" --dron 14 --camara 0.5
done
# El salón del jarl es largo y alto: de más lejos, para que entren las casas largas y las torres.
shot ciudad_fiordos 120 --dia 11 --minuto 7 --ir palacio-fiordos --dron 24 --camara 0.55
shot ciudadela_fiordos_torreon 90 --dia 11 --minuto 7 --ir torreon-fiordos --dron 14 --camara 0.55
shot ciudadela_fuerte_terrazas 90 --dia 11 --minuto 7 --ir terrazas-estepa --dron 14 --camara 0.8
# La gente de las ciudades con los modelos de personajes (docs/MUNDO.md, «Las ciudadelas»): la plaza del kanato y la
# guardia de una puerta del bosque.
shot gente_plaza 120 --dia 11 --minuto 7 --ir kanato --dron 4 --camara 0.25
shot gente_puerta 120 --dia 11 --minuto 7 --ir muralla-bosque --dron 3 --camara 0.2
# Los campos (docs/MUNDO.md, «Los campos»): el de cada region en verano, con su linde; el trigo maduro, el rastrojo con
# sus tresnales y uno arrasado.
for r in estepa bosque altiplano fiordos desierto; do
    shot "campos_$r" 120 --dia 12 --minuto 7 --ir "campos-$r" --dron 9 --camara 0.45
done
shot campos_maduro 120 --dia 16 --minuto 7 --ir campos --dron 3 --camara 0.3
shot campos_rastrojo 120 --dia 19 --minuto 7 --ir campos --dron 4 --camara 0.35
shot campos_arrasado 150 --dia 12 --minuto 7 --ir campos --comerciar campos --dron 9 --camara 0.45
# Las monturas y los corrales (v0.22.0, docs/GDD.md): el corral de una capital de la estepa y el de la del desierto, la
# caravana, las monturas en venta en una tribu, la comprada y los animales encerrados en el corral del campamento.
shot monturas_corral 90 --dia 11 --minuto 7 --ir corral --dron 7 --camara 0.45
shot monturas_corral_desierto 90 --dia 11 --minuto 7 --ir corral-desierto --dron 7 --camara 0.45
shot monturas_caravana 120 --dia 11 --minuto 7 --comerciar caravana
shot monturas_mercado 40 --dia 11 --minuto 7 --comerciar monturas
shot monturas_comprada 90 --dia 11 --minuto 7 --comerciar montura-comprada
shot corral_encerrados 600 --dia 11 --minuto 7 --corral --pos -250 120 --rumbo 0 --tecla f 30 --camara 0.9
# Las armas de la gente (v0.23.0, docs/GDD.md): tres enemigos en guardia con sus armas y escudos, el bruto con su alabarda,
# las armas tendidas en el suelo, la parada perfecta que desarma, el arma que se le cae al jugador, la escolta peleando con
# las suyas y con ellas guardadas en paz.
shot armas_pelea 40 --dia 11 --minuto 7 --pos 400 400 --rumbo 0 --armas pelea --vista media
shot armas_bruto 40 --dia 11 --minuto 7 --pos 400 400 --rumbo 0 --armas bruto --giro-camara 60 --vista media
shot armas_suelo 40 --dia 11 --minuto 7 --pos 400 400 --rumbo 0 --armas suelo --vista cerca --camara 1.0
shot armas_perfecta 12 --dia 11 --minuto 7 --pos 400 400 --rumbo 0 --armas perfecta --vista media
shot armas_desarmado 30 --dia 11 --minuto 7 --pos 400 400 --rumbo 0 --armas desarmado --vista media
shot armas_escolta 120 --dia 11 --minuto 7 --pos 400 400 --rumbo 0 --escolta atacar --armas pelea --vista media
shot armas_guardadas 60 --dia 11 --minuto 7 --pos 400 400 --rumbo 0 --escolta seguir --giro-camara 180 --vista cerca
# Las texturas de la gente y los brutos (v0.25.0): la espalda de un manto, de su propio triangulo de la pintada, y un
# bruto con su textura de 256 px.
shot texturas_espalda 40 --ver personaje.gente.p24 --desde atras --vista cerca
shot texturas_bruto 40 --ver personaje.bruto.puas --desde tres_cuartos --vista cerca
# Lo de Freebuff, revisado (v0.26.0): la escena de la entrada a la cueva con su aviso para saltarla, las llamas en gota
# de la fogata y de la antorcha, y el lobo que se agarra al jugador (el pasillo del caminante, cueva_pasillo, arriba).
shot cueva_escena 60 --ir boca-abandonada --explorar
shot llamas_fogata 40 --cueva tribu:fogata --antorcha --dron 5 --camara 0.3
shot llamas_antorcha 40 --cueva abandonada:1 --antorcha
shot fauna_agarre 100 --enemigos lobos --vista media
# El protagonista por piezas (v0.28.0, assets/models/README.md): de frente, la base, la muda de cuero (la ropa, sin
# armadura), la muda de hierro entera, una mezcla de piezas y un casco rígido sobre la cabeza de la base, sin el moño.
shot protagonista_base 70 --vista cerca --giro-camara 160 --desnudo
shot protagonista_cuero 70 --vista cerca --giro-camara 160 --desnudo --puesto vestimenta.cabeza.gorro_piel \
  --puesto vestimenta.torso.tunica_lana --puesto vestimenta.pies.botas_piel
shot protagonista_hierro 70 --vista cerca --giro-camara 160 --desnudo --puesto armadura.casco.escamas_hierro \
  --puesto armadura.torso.escamas_hierro --puesto armadura.faldar.escamas_hierro --puesto armadura.grebas.escamas_hierro
shot protagonista_mezcla 70 --vista cerca --giro-camara 160 --desnudo --puesto vestimenta.cabeza.gorro_punta \
  --puesto armadura.torso.escamas_hierro --puesto armadura.grebas.escamas_hierro
shot protagonista_rigido 70 --vista cerca --giro-camara 160 --desnudo --puesto armadura.casco.oro_padre
# De espaldas (la espalda de las hojas de vistas del usuario, arte/fuentes/protagonista_3): la base y la de hierro.
shot protagonista_espalda 70 --vista cerca --giro-camara -20 --desnudo
shot protagonista_espalda_hierro 70 --vista cerca --giro-camara -20 --desnudo --puesto armadura.casco.escamas_hierro \
  --puesto armadura.torso.escamas_hierro --puesto armadura.faldar.escamas_hierro --puesto armadura.grebas.escamas_hierro
# Las mudas por combinacion (v0.31.0, src/sim/mudas.c): la coraza de cuero sola con el gorro de piel, los brazales sin nada
# en el torso, el peto de fieltro solo y las escamas de hierro sobre el deel de invierno, con el gorro puntiagudo. Sin
# nada en las manos: el escudo tapa el torso.
shot protagonista_coraza 70 --vista cerca --giro-camara 160 --manos nada --desnudo --puesto armadura.torso.laminar_cuero \
  --puesto vestimenta.cabeza.gorro_piel
shot protagonista_brazales 70 --vista cerca --giro-camara 160 --manos nada --desnudo --puesto armadura.brazales.laminar_cuero \
  --puesto vestimenta.cabeza.gorro_piel
shot protagonista_bronce 70 --vista cerca --giro-camara 160 --manos nada --desnudo --puesto armadura.torso.fieltro
shot protagonista_laminas 70 --vista cerca --giro-camara 160 --manos nada --desnudo --puesto armadura.torso.escamas_hierro \
  --puesto vestimenta.torso.deel_invierno --puesto vestimenta.cabeza.gorro_punta
# La gente con su cuerpo y los legendarios (v0.29.0, docs/PLAN_BIBLIOTECAS_Y_MONTURA.md, fase 3): la tribu alrededor de su
# fogon (dos que conversan, el guardia y dos niños), los niños de una plaza, el preso de rodillas en su celda, los dos del
# carro de guerra; y los legendarios: el amigo junto a su fuego, hablandole, el hostil que pelea, el neutral que ronda su
# fuego, el vencido (abatido) y el que se sumo, junto al jugador.
shot gente_tribu 60 --dia 11 --minuto 7 --ir tribu-cerca --dron 9 --camara 0.55
shot gente_plaza_ninos 60 --dia 11 --minuto 7 --ir plaza-estepa --dron 14 --camara 0.6
shot gente_preso 40 --cueva forajidos:celda --antorcha --vista cerca
shot gente_carro 30 --asedio carro --vista cerca
shot leyenda_amigo 60 --dia 11 --minuto 7 --ir leyenda-amigo-cerca --dron 6 --camara 0.5
shot leyenda_hablar 40 --dia 11 --minuto 7 --ir leyenda-amigo --hablar leyenda --vista cerca
shot leyenda_hostil 60 --dia 11 --minuto 7 --ir leyenda-hostil-cerca --dron 6 --camara 0.5
shot leyenda_neutral 60 --dia 11 --minuto 7 --ir leyenda-neutral-cerca --dron 6 --camara 0.5
shot leyenda_vencido 40 --dia 11 --minuto 7 --ir leyenda-11-cerca --leyenda-vencida 20 --dron 6 --camara 0.5
shot leyenda_sumado 150 --dia 11 --minuto 7 --ir leyenda-amigo --hablar leyenda-sumar --dron 7 --camara 0.6
# El bosque desde arriba (docs/MUNDO.md): los rodales y los claros, un sendero, el lago del bosque en verano y en
# invierno y la playa de cantos de una curva.
shot bosque_arriba 150 --dia 11 --minuto 7 --ir bosque --dron 300 --camara 1.3
shot bosque_claro 120 --dia 11 --minuto 7 --ir claro --dron 70 --camara 1.15
shot bosque_sendero 120 --dia 11 --minuto 7 --ir sendero --dron 60 --camara 1.2
shot bosque_lago 150 --dia 11 --minuto 7 --ir lago-bosque --dron 150 --camara 1.25
shot bosque_lago_invierno 150 --dia 25 --minuto 7 --ir lago-bosque --dron 150 --camara 1.25
shot bosque_curva 120 --dia 11 --minuto 7 --ir curva --dron 70 --camara 1.2
shot puentes_escolta 200 --dia 11 --minuto 7 --ir puente-tablero --escolta seguir --caminar adelante
shot puentes_jinete 260 --dia 11 --minuto 7 --ir puente-tablero --montado trote --vista media
shot puentes_canal 90 --dia 11 --minuto 7 --ir puente-canal --camara 0.1
shot puentes_canal_cruce 1300 --dia 11 --minuto 7 --ir puente-canal-tablero --caminar adelante --vista media
# El puente de los arroyos (v0.18.10): el completo del usuario en lugar del de OpenGameArt, desde la orilla y cruzandolo.
shot puentes_arroyo 60 --dia 11 --minuto 7 --ir puente-arroyo --vista media
shot puentes_arroyo_cruce 75 --dia 11 --minuto 7 --ir puente-arroyo-tablero --caminar adelante --vista media
# Los bordes (docs/AGUA.md, fase 5): el muro de roca del otro lado del canal del bosque, la aleta del tiburon
# alrededor de quien nada mar adentro y el despertar en la playa, herido y con secuelas.
shot borde_muro_canal 90 --dia 11 --minuto 7 --ir muro-canal --camara 0.06
shot borde_muro_lejos 90 --dia 11 --minuto 7 --ir canal --dron 45 --camara 0.2
shot borde_tiburon 60 --dia 11 --minuto 7 --ir mar --trampa tiburon --camara 0.3
shot borde_playa 60 --dia 11 --minuto 7 --ir mar --trampa mordida --camara 0.2
montage "$OUT"/borde_{muro_canal,muro_lejos,tiburon,playa}.png -tile 2x2 -geometry +0+0 -depth 8 "$ROOT/docs/mundo/los_bordes.png" 2>/dev/null &&
    echo "  docs/mundo/los_bordes.png"
# El kit de edificios (docs/ARQUITECTURA_EDAD_DEL_HIERRO.md): las variantes de cada tipo en cada region
# (la muralla, las ruinas y las obras de la tribu tambien) y las plazas de las cinco capitales, desde arriba.
for k in casa palacio fundicion cuartel carpinteria granero templo carreta muralla torre puerta fortaleza enterrada \
         refugio empalizada muro horno horno_fundicion atalaya corral taller tienda escombros cenizas asentamiento; do
    shot "kit_$k" 60 --edificios "$k"
done
shot kit_enterrada_cerca 60 --edificios enterrada --dron 24
# La puerta acodada en el asedio: desde el patio del antemuro, y la guarnicion que sale.
shot asedio_puerta 60 --asedio puerta
shot asedio_salida 200 --asedio salida
for r in estepa bosque altiplano fiordos desierto; do
    shot "kit_plaza_$r" 90 --dia 11 --minuto 7 --ir "plaza-$r" --dron 40 --camara 0.85
done
# El cielo: el ocaso al oeste, la luna al este y las estrellas.
shot cielo_ocaso 60 --dia 5 --minuto 15.5 --ir estepa --camara 0.06 --rumbo 270
shot fogatas_dia 90 --dia 11 --minuto 7 --ir hoguera --camara 0.15
shot fogatas_noche 90 --dia 5 --minuto 18 --ir hoguera --camara 0.15
shot cielo_luna 60 --dia 5 --minuto 18 --ir estepa --camara 0.06 --rumbo 90
shot orbital_1206_30 40 --dia 11 --minuto 7 --orbital 30 0.5
shot orbital_1206_150 40 --dia 11 --minuto 7 --orbital 150 0.3
shot orbital_1206_250 40 --dia 11 --minuto 7 --orbital 250 0.9
shot orbital_2024_300 40 --semilla 2024 --dia 11 --minuto 7 --orbital 300 0.5
shot orbital_42_90 40 --semilla 42 --dia 11 --minuto 7 --orbital 90 0.65
mkdir -p "$ROOT/docs/mundo"
montage "$OUT"/{orbital_1206_30,orbital_1206_150,orbital_1206_250,orbital_2024_300,orbital_42_90,mundo_cumbre}.png -tile 2x3 \
    -geometry +0+0 -depth 8 "$ROOT/docs/mundo/orbitales.png" 2>/dev/null && echo "  docs/mundo/orbitales.png"
# Mapas generales de varias semillas.
mkdir -p "$ROOT/docs/mundo"
for s in 1206 7 42 1984 2024 31337; do
    xvfb-run -a -s "-screen 0 1280x720x24" ./estepa --semilla "$s" --mapa-mundo "$ROOT/docs/mundo/mapa_$s.png" >/dev/null 2>&1 || true
done
montage "$ROOT"/docs/mundo/mapa_{1206,7,42,1984,2024,31337}.png -resize 600x600 -tile 3x2 -geometry +0+0 -depth 8 \
    "$ROOT/docs/mundo/semillas.png" 2>/dev/null && echo "  docs/mundo/semillas.png"
