# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# SuperTux 0.1.3 as an ESP-IDF component. sources.cmake lists what is built
# of the unchanged upstream (supertux-0.1.3/).

include(${CMAKE_CURRENT_LIST_DIR}/sources.cmake)
set(changed ${CMAKE_CURRENT_BINARY_DIR}/changed)
if(CMAKE_BUILD_EARLY_EXPANSION)
    # ESP-IDF reads this file twice; the first pass must make nothing.
    set(SX_CHANGED_SRCS)
else()
    sx_make_changed_sources(${changed})
endif()

idf_component_register(
    SRCS ${SX_SRCS} ${SX_CHANGED_SRCS} ${SX_ENGINE_PORT_SRCS} ${SX_PORT_SRCS} ${SX_VORBIS}
         port/sx_input.c port/sx_tanmatsu.c
    INCLUDE_DIRS port
    PRIV_INCLUDE_DIRS ${SX_INCS}
    PRIV_REQUIRES esp_timer esp_pm badge-bsp libxmp
                  tpk_display tpk_audio tpk_sdlog tpk_crashlog tpk_badge_hid tpk_profiler tpk_heartbeat
    LDFRAGMENTS linker.lf
)
if(CMAKE_BUILD_EARLY_EXPANSION)
    return()
endif()

set_property(SOURCE ${SX_SRCS} ${SX_CHANGED_SRCS} ${SX_ENGINE_PORT_SRCS} APPEND PROPERTY COMPILE_OPTIONS ${SX_ENGINE_OPTIONS})
set_property(SOURCE ${SX_VORBIS} APPEND PROPERTY COMPILE_OPTIONS -w)
set_property(SOURCE ${SX_VORBIS} APPEND PROPERTY COMPILE_DEFINITIONS STB_VORBIS_NO_STDIO STB_VORBIS_NO_PUSHDATA_API)
set_property(SOURCE ${SX_BASE}/port/sx_image.c APPEND PROPERTY COMPILE_OPTIONS -Wno-unused-function)

if(SX_RELEASE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE SX_RELEASE=1)
endif()
if(SX_SILENT)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE SX_SILENT=1)
endif()
