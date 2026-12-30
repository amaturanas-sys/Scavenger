cmake_minimum_required(VERSION 3.20)
project(estepa C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Version: VERSION (semver, para humanos) + codigo de build (entero que siempre
# crece: minutos desde 1970). Android exige que el codigo aumente en cada
# actualizacion; asi ocurre solo, en CI y en local, sin tocar nada a mano.
file(STRINGS "${CMAKE_SOURCE_DIR}/VERSION" ESTEPA_VERSION LIMIT_COUNT 1)
if(NOT DEFINED ESTEPA_BUILD_CODE)
  string(TIMESTAMP _estepa_now "%s" UTC)
  math(EXPR ESTEPA_BUILD_CODE "${_estepa_now} / 60")
endif()
message(STATUS "Estepa ${ESTEPA_VERSION} (build ${ESTEPA_BUILD_CODE})")

option(ESTEPA_BUILD_GAME "Compilar el juego (requiere raylib)" ON)
option(ESTEPA_BUILD_TESTS "Compilar los tests del nucleo" ON)

if(MSVC)
  set(ESTEPA_WARNINGS /W4 /utf-8) # textos del juego en UTF-8 (acentos, ñ)
else()
  set(ESTEPA_WARNINGS -Wall -Wextra -Wpedantic)
endif()

# Nucleo de simulacion: C puro, sin raylib. Se testea sin pantalla.
add_library(estepa_sim STATIC
  src/sim/voxel.c
  src/sim/voxfile.c
  src/sim/noise.c
  src/sim/troop.c
  src/sim/loadout.c
  src/sim/clock.c
  src/sim/climate.c
  src/sim/hazards.c
  src/sim/health.c
  src/sim/combat.c
  src/sim/body.c
  src/sim/armor.c
  src/sim/ballistics.c
  src/sim/memory_map.c
  src/sim/champion.c
  src/sim/inventory.c
  src/sim/actions.c
  src/sim/economy.c
  src/sim/animals.c
  src/sim/coats.c
  src/sim/gente.c
  src/sim/swarms.c
  src/sim/fire.c
  src/sim/melee.c
  src/sim/storage.c
  src/sim/lang.c
  src/sim/talents.c
  src/sim/jewelry.c
  src/sim/camps.c
  src/sim/travel.c
  src/sim/navega.c
  src/sim/apparel.c
  src/sim/mudas.c
  src/sim/water.c
  src/sim/world.c
  src/sim/hydro.c
  src/sim/corriente.c
  src/sim/flotacion.c
  src/sim/anim_index.c
  src/sim/save_format.c
  src/sim/keymap.c
  src/sim/camview.c
  src/sim/targeting.c
  src/sim/stealth.c
  src/sim/squad.c
  src/sim/placement.c
  src/sim/trade.c
  src/sim/riding.c
  src/sim/forge.c
  src/sim/caves.c
  src/sim/cave_cine.c
  src/sim/city.c
  src/sim/army.c
  src/sim/flora.c
  src/sim/decor.c
  src/sim/ancient.c
  src/sim/buildkit.c
  src/sim/murallas.c
  src/sim/quemadas.c
  src/sim/naufragios.c
  src/sim/sonido.c
  src/sim/pose.c
  src/sim/skin.c
  src/sim/sweep.c
  src/sim/particles.c
  src/sim/nav.c
  src/sim/ik.c
  src/sim/recinto.c)
target_include_directories(estepa_sim PUBLIC src)
target_compile_options(estepa_sim PRIVATE ${ESTEPA_WARNINGS})
if(NOT MSVC)
  target_link_libraries(estepa_sim PUBLIC m)
endif()

if(ESTEPA_BUILD_TESTS)
  enable_testing()
  add_executable(sim_tests tests/test_main.c)
  target_link_libraries(sim_tests PRIVATE estepa_sim)
  target_compile_options(sim_tests PRIVATE ${ESTEPA_WARNINGS})
  target_compile_definitions(sim_tests PRIVATE ESTEPA_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME sim_tests COMMAND sim_tests)
  add_executable(navega_tests tests/test_navega.c)
  target_link_libraries(navega_tests PRIVATE estepa_sim)
  target_compile_options(navega_tests PRIVATE ${ESTEPA_WARNINGS})
  add_test(NAME navega_tests COMMAND navega_tests)
endif()

if(ESTEPA_BUILD_GAME)
  include(FetchContent)
  if(ANDROID)
    # Con la toolchain del NDK: raylib para Android (OpenGL ES 2).
    set(PLATFORM "Android" CACHE STRING "" FORCE)
  endif()
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(raylib)
  # El shader por defecto de raylib para OpenGL ES 2 declara «precision mediump float» tambien en el vertice. En muchos
  # moviles (Mali, PowerVR) y en Mesa, mediump es de 16 bits: lo que raylib dibuja en coordenadas del mundo (las
  # personas, el decorado, las llamas, el terreno) se deforma o desaparece lejos del origen (a 2 000 m, el paso de un
  # float de 16 bits es de 2 m). En el vertice de GLSL ES 1.00, highp siempre esta (es su precision por defecto): al
  # configurar se cambia esa linea, y solo esa. Si raylib la cambia, esto falla en vez de dejar el juego roto en Android.
  set(ESTEPA_RLGL "${raylib_SOURCE_DIR}/src/rlgl.h")
  file(READ "${ESTEPA_RLGL}" ESTEPA_RLGL_SRC)
  set(ESTEPA_VS_MEDIUMP "\"precision mediump float;           \\n\"     // Precision required for OpenGL ES2 (WebGL) (on some browsers)")
  set(ESTEPA_VS_HIGHP "\"precision highp float;             \\n\"     // estepa: highp en el vertice (CMakeLists.txt)")
  string(FIND "${ESTEPA_RLGL_SRC}" "${ESTEPA_VS_MEDIUMP}" ESTEPA_AT)
  if(ESTEPA_AT GREATER -1)
    string(REPLACE "${ESTEPA_VS_MEDIUMP}" "${ESTEPA_VS_HIGHP}" ESTEPA_RLGL_SRC "${ESTEPA_RLGL_SRC}")
    file(WRITE "${ESTEPA_RLGL}" "${ESTEPA_RLGL_SRC}")
  else()
    string(FIND "${ESTEPA_RLGL_SRC}" "${ESTEPA_VS_HIGHP}" ESTEPA_AT)
    if(ESTEPA_AT EQUAL -1)
      message(FATAL_ERROR "raylib: no esta la precision del vertice del shader de OpenGL ES 2 en ${ESTEPA_RLGL}. "
                          "Sin highp, lo lejano se deforma en Android: revisar el bloque de CMakeLists.txt.")
    endif()
  endif()

  set(ESTEPA_GAME_SOURCES
    src/main.c
    src/platform.c
    src/game/player.c
    src/game/actions_game.c
    src/game/hazards_game.c
    src/game/combat_game.c
    src/game/audio_game.c
    src/game/fauna_game.c
    src/game/disasters_game.c
    src/game/save_game.c
    src/game/save_check.c
    src/game/settings.c
    src/game/dialog.c
    src/game/talents_game.c
    src/game/gems_game.c
    src/game/camp_game.c
    src/game/place_game.c
    src/game/travel_game.c
    src/game/trade_game.c
    src/game/forge_game.c
    src/game/city_game.c
    src/game/apparel_game.c
    src/game/water_game.c
    src/game/death_game.c
    src/game/hud_game.c
    src/game/world_game.c
    src/game/cave_game.c
    src/game/cave_scene.c
    src/game/cave_look.c
    src/game/cave_props.c
    src/game/title_menu.c
    src/game/title_scene.c
    src/game/input.c
    src/game/inventory_game.c
    src/game/fx_game.c
    src/game/nav_game.c
    src/game/botes_game.c
    src/game/quemadas_game.c
    src/game/naufragios_game.c
    src/game/leyendas_game.c
    src/world/props.c
    src/world/perf.c
    src/world/model_light.c
    src/ui/theme.c
    src/ui/minimap.c
    src/ui/icons.c
    src/world/terrain.c
    src/world/decor_draw.c
    src/world/worldview.c
    src/world/camp.c
    src/world/hearth.c
    src/world/shapes.c
    src/world/gallery.c
    src/world/sky.c
    src/world/clouds.c
    src/world/voxstruct.c
    src/world/voxcave.c
    src/world/voxmodel.c
    src/world/weather.c
    src/world/body_draw.c
    src/world/vegetation.c
    src/world/trees.c
    src/world/fastnoise.c
    src/entities/character.c
    src/entities/equipment.c)

  if(ANDROID)
    # Android: biblioteca compartida que carga NativeActivity (libestepa.so).
    # tools/android/build_apk.sh la empaqueta con los assets en el APK.
    add_library(estepa SHARED ${ESTEPA_GAME_SOURCES})
    target_include_directories(estepa PRIVATE ${ANDROID_NDK}/sources/android/native_app_glue)
    # Mantiene el punto de entrada que busca NativeActivity.
    target_link_options(estepa PRIVATE -u ANativeActivity_onCreate)
  else()
    if(WIN32)
      # El logo como icono del .exe (tools/windows/estepa.ico, de tools/assets/logo.py).
      list(APPEND ESTEPA_GAME_SOURCES tools/windows/estepa.rc)
    endif()
    add_executable(estepa ${ESTEPA_GAME_SOURCES})
    # Copia los assets junto al ejecutable.
    add_custom_command(TARGET estepa POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:estepa>/assets)
  endif()
  target_link_libraries(estepa PRIVATE estepa_sim raylib)
  # El codigo de terceros (third_party/<nombre>, con su licencia; docs/FUENTES_ASSETS.md), como de sistema: sus avisos
  # no son nuestros. FastNoise Lite: el ruido de lo que se ve (src/world/fastnoise.h).
  target_include_directories(estepa SYSTEM PRIVATE third_party/fastnoise)
  target_compile_options(estepa PRIVATE ${ESTEPA_WARNINGS})
  target_compile_definitions(estepa PRIVATE
    ESTEPA_VERSION="${ESTEPA_VERSION}" ESTEPA_BUILD_CODE=${ESTEPA_BUILD_CODE})
endif()
