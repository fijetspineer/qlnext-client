cmake_minimum_required(VERSION 3.24)
project(qlnext VERSION 0.16.0 LANGUAGES CXX RC)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# AVX2/FMA are on every CPU this renderer targets. FMA contraction stays off so that player
# movement rounds the same way as the server's; one fused multiply is enough to mispredict.
add_compile_options(-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-cast-function-type -Wno-misleading-indentation
                    -march=x86-64-v3 -ffp-contract=off -fno-math-errno)
# GCC emits aligned 32-byte stack stores that the Win64 ABI does not guarantee (GCC bug 54412).
add_compile_options(-Wa,-muse-unaligned-vector-move)
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g1")
add_link_options(-static)
# Debug information names source files relative to the project, not to the folder on this computer.
add_compile_options(-ffile-prefix-map=${CMAKE_SOURCE_DIR}/= -ffile-prefix-map=${CMAKE_BINARY_DIR}=build)
add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00 NTDDI_VERSION=0x0A000007)
include_directories(src)

add_library(core STATIC src/core/base.cpp src/core/fs.cpp src/core/cvar.cpp src/core/settings.cpp src/net/protocol.cpp src/map/bsp.cpp src/render/material.cpp)
target_link_libraries(core PUBLIC winmm ole32 oleaut32 windowscodecs uuid ws2_32 advapi32)

add_executable(test_net tests/test_net.cpp)
target_link_libraries(test_net core)
add_executable(test_assets tests/test_assets.cpp)
target_link_libraries(test_assets core)

# Shaders are compiled at build time; the client never ships or needs a shader compiler.
add_executable(hlslc tools/hlslc.cpp)
target_link_libraries(hlslc d3dcompiler)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/gen/shaders.gen.h
  COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/gen
  COMMAND hlslc ${CMAKE_SOURCE_DIR}/src/render/shaders.hlsl ${CMAKE_BINARY_DIR}/gen/shaders.gen.h
  DEPENDS hlslc src/render/shaders.hlsl)
add_library(render STATIC src/render/renderer.cpp src/render/texture_work.cpp src/render/edges.cpp ${CMAKE_BINARY_DIR}/gen/shaders.gen.h)
target_include_directories(render PRIVATE ${CMAKE_BINARY_DIR}/gen)
target_link_libraries(render PUBLIC core d3d11 dxgi dxguid gdi32 user32)
add_executable(test_render tests/test_render.cpp)
target_link_libraries(test_render render)
add_library(uikit STATIC src/ui/ui.cpp)
target_link_libraries(uikit PUBLIC render)
add_library(game STATIC src/game/pmove.cpp src/game/cgame.cpp src/game/hud.cpp src/game/announcer.cpp src/game/vitals.cpp src/game/fights.cpp src/game/looks.cpp src/game/effects.cpp src/game/crosshair.cpp src/game/aim.cpp)
target_link_libraries(game PUBLIC uikit render audio core)
add_executable(test_move tests/test_move.cpp)
target_link_libraries(test_move game)

add_library(audio STATIC src/audio/vorbis.cpp src/audio/audio.cpp src/audio/extra.cpp)
target_link_libraries(audio PUBLIC core avrt mfuuid)
add_executable(test_audio tests/test_audio.cpp)
target_link_libraries(test_audio audio)
add_executable(test_demo tests/test_demo.cpp)
target_link_libraries(test_demo game)
add_library(live STATIC src/net/live.cpp src/net/steam.cpp)
target_link_libraries(live PUBLIC core ws2_32 avrt)
add_executable(test_live tests/test_live.cpp src/app/practice.cpp)
target_link_libraries(test_live game live)
add_executable(test_steam tests/test_steam.cpp)
target_link_libraries(test_steam live)
add_library(ui STATIC src/ui/menu.cpp src/ui/settings.cpp src/ui/stats.cpp src/ui/configs.cpp src/ui/presets.cpp)
target_link_libraries(ui PUBLIC game live)
add_executable(test_ui tests/test_ui.cpp)
target_link_libraries(test_ui ui)
add_executable(qlnext WIN32 src/app/main.cpp src/app/home.cpp src/app/practice.cpp src/app/input.cpp src/app/qlnext.rc)
target_link_options(qlnext PRIVATE -municode -s)
target_link_libraries(qlnext ui game live shell32 comdlg32)
add_executable(test_view tests/test_view.cpp)
target_link_libraries(test_view game)
