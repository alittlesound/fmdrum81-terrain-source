# Copyright (c) 2026 alittlesound studios LLC.
# Released in this repository under the GNU GPL, version 3 or later (see LICENSE). SPDX-License-Identifier: GPL-3.0-or-later
# The shared licence code (Polar keys + demo mode) as a small library a plug-in links:
#   include(${CMAKE_CURRENT_SOURCE_DIR}/../tools/licence/als_licence.cmake)
#   iplug_add_plugin(... LINK ... alslicence)
# and in the plug-in: #include "als_licence.h" (processing) / "als_licence_ui.h" (BuildUI).
if(NOT TARGET alslicence)
  set(_ALS_LICENCE_DIR ${CMAKE_CURRENT_LIST_DIR})
  if(APPLE)
    add_library(alslicence STATIC ${_ALS_LICENCE_DIR}/als_licence.cpp ${_ALS_LICENCE_DIR}/als_licence_http_mac.mm)
    set_source_files_properties(${_ALS_LICENCE_DIR}/als_licence_http_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(alslicence PUBLIC "-framework Foundation" "-framework IOKit")
  elseif(WIN32)
    add_library(alslicence STATIC ${_ALS_LICENCE_DIR}/als_licence.cpp ${_ALS_LICENCE_DIR}/als_licence_http_win.cpp)
    target_link_libraries(alslicence PUBLIC winhttp shell32 ole32 advapi32)
  else()
    message(FATAL_ERROR "tools/licence: no network code for this platform")
  endif()
  target_include_directories(alslicence PUBLIC ${_ALS_LICENCE_DIR})
  set_target_properties(alslicence PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
  if(MSVC)
    target_compile_options(alslicence PRIVATE /utf-8)
  endif()
endif()
