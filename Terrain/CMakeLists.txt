cmake_minimum_required(VERSION 3.18)
project(Terrain VERSION 1.1.1 LANGUAGES C CXX)

if(NOT DEFINED IPLUG2_DIR)
  set(IPLUG2_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../iPlug2" CACHE PATH "iPlug2 root directory")
endif()

include(${IPLUG2_DIR}/iPlug2.cmake)
find_package(iPlug2 REQUIRED)

if(MSVC)
  add_compile_options(/utf-8)   # sources are UTF-8
endif()
if(WIN32)
  add_compile_definitions(_USE_MATH_DEFINES NOMINMAX)   # M_PI; keep std::min/max usable next to windows.h
endif()

include(${CMAKE_CURRENT_SOURCE_DIR}/../tools/cmake/als_variant.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/../tools/licence/als_licence.cmake)   # alslicence: Polar keys, demo mode
als_variant(Terrain TrRT)   # PLUG_TARGET, PLUG_FORMATS, PLUG_DEFINES: release or side-by-side test build

# ---- the pattern engine (Emilie Gillet's grids + avrlib, the module's main loop, LFOs and MIDI notes; no plug-in
# framework code: tests/run_tests.sh tests it on its own)
add_library(terrainengine STATIC
  engine/grids/pattern_generator.cc engine/grids/clock.cc engine/grids/resources.cc engine/terrain_engine.cc)
target_include_directories(terrainengine PUBLIC engine)
if(MSVC)
  # MSVC: /fp:precise never fuses multiply-adds; msvc_compat.h drops GCC's __attribute__.
  target_compile_options(terrainengine PRIVATE /O2 /fp:precise /w /FI${CMAKE_CURRENT_SOURCE_DIR}/engine/msvc_compat.h)
else()
  target_compile_options(terrainengine PRIVATE -O2 -w)
endif()
set_target_properties(terrainengine PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_STANDARD 14)

iplug_add_plugin(${PLUG_TARGET}
  SOURCES
    src/Terrain.cpp
    src/Terrain.h
    src/TerrainParams.h
    src/ui/BuildUI.cpp
    src/ui/BuildUI.h
    src/ui/Controls.h
    src/ui/Theme.h
    config.h
  RESOURCES
    resources/fonts/TitilliumWeb-Regular.ttf
    resources/fonts/TitilliumWeb-SemiBold.ttf
    resources/fonts/TitilliumWeb-Bold.ttf
  FORMATS ${PLUG_FORMATS}
  DEFINES ${PLUG_DEFINES}
  LINK terrainengine alslicence
)
als_variant_plists()   # macOS test build: its own Info.plists
