cmake_minimum_required(VERSION 3.15)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(haikyu_nnix C ASM)
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

get_filename_component(ARC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(NNIX_DIR "${ARC_DIR}/nnix-os")
set(LIBC_DIR "${NNIX_DIR}/libc")
include("${NNIX_DIR}/kernel/kernel.cmake")
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(NNIX_FONT_TOOL "${NNIX_DIR}/tools/gen_font.py")
set(NNIX_FONT_BDF "${NNIX_DIR}/res/unifont-17.0.05.bdf")
set(CANVAS_FONT_TOOL "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_canvas_font.py")
set(CANVAS_FONT "${CMAKE_CURRENT_BINARY_DIR}/haikyu_font.h")
add_custom_command(
    OUTPUT "${CANVAS_FONT}"
    COMMAND Python3::Interpreter "${CANVAS_FONT_TOOL}" "${NNIX_FONT_TOOL}" "${NNIX_FONT_BDF}" "${CANVAS_FONT}"
    DEPENDS "${CANVAS_FONT_TOOL}" "${NNIX_FONT_TOOL}" "${NNIX_FONT_BDF}"
    VERBATIM
)

set(HAIKYU_COMPILE_OPTIONS -ffreestanding -fomit-frame-pointer -fno-jump-tables)
add_library(haikyu_engine STATIC
    src/engine/engine.c src/engine/physics.c src/engine/input.c
    src/engine/presentation.c src/engine/assets.c
)
target_include_directories(haikyu_engine PUBLIC src/engine port PRIVATE "${LIBC_DIR}")
target_compile_options(haikyu_engine PRIVATE ${HAIKYU_COMPILE_OPTIONS})

add_executable(haikyu
    src/main.c
    src/game/match.c src/game/bot.c
    port/nnix_runtime.c port/nnix_canvas.c port/nnix_assets.c port/nnix_audio.c port/nnix_settings.c "${CANVAS_FONT}"
    ${LIBC_DIR}/crt0.s ${LIBC_DIR}/crtn.s ${LIBC_DIR}/args.c
    ${LIBC_DIR}/stdlib.c ${LIBC_DIR}/string.c ${LIBC_DIR}/stdio.c ${LIBC_DIR}/_print.c
)
set_target_properties(haikyu PROPERTIES SUFFIX .elf LINK_DEPENDS "${NNIX_DIR}/link.ld")
target_include_directories(haikyu PRIVATE "${LIBC_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_options(haikyu PRIVATE ${HAIKYU_COMPILE_OPTIONS})
target_link_options(haikyu PRIVATE -nostdlib -T "${NNIX_DIR}/link.ld")
target_link_libraries(haikyu PRIVATE haikyu_engine nnix_kernel gcc)

set(APP_FILE "${CMAKE_CURRENT_BINARY_DIR}/haikyu.app")
add_custom_command(
    OUTPUT "${APP_FILE}"
    COMMAND Python3::Interpreter "${ARC_DIR}/tools/mkexe.py" "$<TARGET_FILE:haikyu>" "${APP_FILE}"
    DEPENDS haikyu "${ARC_DIR}/tools/mkexe.py"
    VERBATIM
)
find_program(HAIKYU_FFMPEG NAMES ffmpeg)
if(NOT HAIKYU_FFMPEG)
    set(HAIKYU_FFMPEG ffmpeg)
endif()
set(ASSET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/asset")
set(ASSET_TOOL "${CMAKE_CURRENT_SOURCE_DIR}/tools/pack_assets.py")
set(AUDIO_HEADER "${NNIX_DIR}/kernel/device/audio.h")
set(ENGINE_HEADER "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/engine.h")
set(PACK_FILE "${CMAKE_CURRENT_BINARY_DIR}/haikyu.pak")
file(GLOB_RECURSE ASSETS LIST_DIRECTORIES false CONFIGURE_DEPENDS "${ASSET_DIR}/*")
add_custom_command(
    OUTPUT "${PACK_FILE}"
    COMMAND Python3::Interpreter "${ASSET_TOOL}" "${ASSET_DIR}" "${PACK_FILE}"
            "${AUDIO_HEADER}" "${ENGINE_HEADER}" --ffmpeg "${HAIKYU_FFMPEG}"
    DEPENDS "${ASSET_TOOL}" "${AUDIO_HEADER}" "${ENGINE_HEADER}" ${ASSETS}
    VERBATIM
)
add_custom_target(haikyu_app ALL DEPENDS "${APP_FILE}" "${PACK_FILE}")
