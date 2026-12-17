cmake_minimum_required(VERSION 3.18)
project(wa1 C)

set(THIRD "${CMAKE_CURRENT_LIST_DIR}/../../../../third_party")

# SDL2 is used as a shared library: SDLActivity loads libSDL2.so before libmain.so.
set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_CCACHE OFF CACHE BOOL "" FORCE)
add_subdirectory("${THIRD}/SDL2-2.32.10" SDL)

# SDL2_ttf vendors its matching FreeType sources; reuse that build.
set(SDL2TTF_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDL2TTF_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL2TTF_VENDORED ON CACHE BOOL "" FORCE)
set(SDL2TTF_HARFBUZZ OFF CACHE BOOL "" FORCE)
add_subdirectory("${THIRD}/SDL2_ttf-2.24.0" SDL2_ttf)

set(PC_ROOT "/root/workspace/pcrecomp" CACHE PATH "pcrecomp checkout")
set(WA1_ROOT "/root/workspace/wa1-1998" CACHE PATH "White Album 1 host/game directory")

file(GLOB HLE_SOURCES "${PC_ROOT}/runtime/win32hle/*.c")
list(FILTER HLE_SOURCES EXCLUDE REGEX "_selftest\\.c$")
file(GLOB RECOMP_SOURCES "${WA1_ROOT}/recomp/recomp_*.c")

add_library(main SHARED
    main_host_android.c
    "${WA1_ROOT}/wa1_shims.c"
    "${WA1_ROOT}/wa1_audio.c"
    ${HLE_SOURCES}
    ${RECOMP_SOURCES}
)
target_include_directories(main PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${PC_ROOT}/runtime/win32hle"
    "${PC_ROOT}/runtime/recomp32"
    "${WA1_ROOT}"
    "${WA1_ROOT}/recomp"
)
target_compile_options(main PRIVATE
    -include "${WA1_ROOT}/recomp/recomp_funcs.h"
)
target_link_libraries(main PRIVATE
    SDL2::SDL2
    SDL2_ttf
    Freetype::Freetype
    vulkan
    android
    log
    m
    dl
)
