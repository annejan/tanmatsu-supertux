# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The port on a PC, without a window: the same engine, renderer and SDL
# stand-in as on the badge, with a script for the input (host_platform.c).
#   cmake -S host -B build-host && make -C build-host
#   build-host/sxhost <pack> <folder for saves and pictures> <seconds> [script]
# -DSANITIZE=ON: address and undefined behaviour checks. -DM32=ON: 32 bit, as
# the badge.

cmake_minimum_required(VERSION 3.24)
project(sxhost C CXX)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
option(SANITIZE "Address and undefined behaviour sanitizers" OFF)
option(M32 "A 32 bit program" OFF)

include(${CMAKE_CURRENT_LIST_DIR}/../components/supertux/sources.cmake)
sx_make_changed_sources(${CMAKE_BINARY_DIR}/changed)
set(XMP_ONLY_SOURCES ON)
include(${CMAKE_CURRENT_LIST_DIR}/../components/libxmp/CMakeLists.txt)

find_package(Threads REQUIRED)
if(SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined)
    add_link_options(-fsanitize=address,undefined)
endif()
if(M32)
    add_compile_options(-m32)
    add_link_options(-m32)
endif()

add_library(xmp STATIC ${xmp_srcs})
target_include_directories(xmp PUBLIC ${X}/include)
target_compile_definitions(xmp PUBLIC LIBXMP_STATIC PRIVATE LIBXMP_CORE_PLAYER HAVE_POWF)
target_compile_options(xmp PRIVATE -w -O2 -fno-sanitize=all)

add_executable(sxhost ${SX_SRCS} ${SX_CHANGED_SRCS} ${SX_ENGINE_PORT_SRCS} ${SX_PORT_SRCS} ${SX_VORBIS} host_platform.c)
target_include_directories(sxhost PRIVATE ${SX_INCS})
set_property(SOURCE ${SX_SRCS} ${SX_CHANGED_SRCS} ${SX_ENGINE_PORT_SRCS} APPEND PROPERTY COMPILE_OPTIONS ${SX_ENGINE_OPTIONS})
set_property(SOURCE ${SX_PORT_SRCS} host_platform.c APPEND PROPERTY COMPILE_OPTIONS -std=gnu17 -Wall -Wextra)
set_property(SOURCE ${SX_BASE}/port/sx_image.c APPEND PROPERTY COMPILE_OPTIONS -Wno-unused-function)
set_property(SOURCE ${SX_VORBIS} APPEND PROPERTY COMPILE_OPTIONS -w)
set_property(SOURCE ${SX_VORBIS} APPEND PROPERTY COMPILE_DEFINITIONS STB_VORBIS_NO_STDIO STB_VORBIS_NO_PUSHDATA_API)
target_link_libraries(sxhost PRIVATE xmp Threads::Threads m)
