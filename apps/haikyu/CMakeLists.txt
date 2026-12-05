cmake_minimum_required(VERSION 3.15)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(haikyu C)
endif()
option(HAIKYU_WINDOWS "SDL3 Windows 앱 빌드" OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

get_filename_component(ARC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(NNIX_DIR "${ARC_DIR}/nnix-os")
set(AUDIO_HEADER "${NNIX_DIR}/kernel/device/audio.h")
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(NNIX_FONT_BDF "${NNIX_DIR}/res/unifont-17.0.05.bdf")
set(CANVAS_FONT_TOOL "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_canvas_font.py")
set(CANVAS_FONT "${CMAKE_CURRENT_BINARY_DIR}/haikyu_font.h")
add_custom_command(
    OUTPUT "${CANVAS_FONT}"
    COMMAND Python3::Interpreter "${CANVAS_FONT_TOOL}" "${NNIX_FONT_BDF}" "${CANVAS_FONT}"
    DEPENDS "${CANVAS_FONT_TOOL}" "${NNIX_FONT_BDF}"
    VERBATIM
)

add_library(haikyu_engine STATIC
    src/engine/engine.c src/engine/physics.c src/engine/input.c
    src/engine/presentation.c src/engine/assets.c
)
target_include_directories(haikyu_engine PUBLIC src/engine port)

add_executable(haikyu
    src/main.c src/controls.c
    src/game/match.c src/game/bot.c
    port/runtime.c port/canvas.c port/assets.c port/audio.c port/settings.c "${CANVAS_FONT}"
)
target_include_directories(haikyu PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(haikyu PRIVATE haikyu_engine)

if(HAIKYU_WINDOWS)
    if(NOT WIN32)
        message(FATAL_ERROR "HAIKYU_WINDOWS는 Windows용 C 툴체인이 필요합니다.")
    endif()
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory("${ARC_DIR}/apps/doom/PureDOOM/thirdparty/SDL" "${CMAKE_CURRENT_BINARY_DIR}/SDL" EXCLUDE_FROM_ALL)
    target_sources(haikyu PRIVATE port/windows_backend.c)
    target_compile_definitions(haikyu PRIVATE HAIKYU_WINDOWS)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${AUDIO_HEADER}")
    file(STRINGS "${AUDIO_HEADER}" PCM_DEFINITIONS REGEX "^#define AUDIO_(SAMPLE_RATE|CHANNELS|BITS|BUF_SAMPLES) +[0-9]+")
    foreach(DEFINITION IN LISTS PCM_DEFINITIONS)
        string(REGEX REPLACE "^#define (AUDIO_[A-Z_]+) +([0-9]+).*" "\\1=\\2" DEFINITION "${DEFINITION}")
        target_compile_definitions(haikyu PRIVATE "${DEFINITION}")
    endforeach()
    target_link_libraries(haikyu PRIVATE SDL3::SDL3-static)
    set(APP_FILE haikyu)
elseif(NNIX_PI)
    # 라즈베리 파이 네이티브(nnix-on-pi): 같은 nnix 백엔드를 파이의 musl과 nnix-on-pi 런타임으로 빌드한다.
    # MMIX 시작 코드·nnix libc·링크 스크립트·실행 파일 변환은 쓰지 않는다
    target_link_libraries(haikyu_engine PRIVATE nnix_pi)
    target_sources(haikyu PRIVATE port/nnix_backend.c)
    set_target_properties(haikyu PROPERTIES SUFFIX .app)
    target_link_libraries(haikyu PRIVATE nnix_pi)
else()
    if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
        enable_language(ASM)
    endif()
    set(LIBC_DIR "${NNIX_DIR}/libc")
    include("${NNIX_DIR}/kernel/kernel.cmake")
    set(HAIKYU_COMPILE_OPTIONS -ffreestanding -fomit-frame-pointer -fno-jump-tables)
    target_include_directories(haikyu_engine PRIVATE "${LIBC_DIR}")
    target_compile_options(haikyu_engine PRIVATE ${HAIKYU_COMPILE_OPTIONS})
    target_sources(haikyu PRIVATE port/nnix_backend.c
        ${LIBC_DIR}/crt0.s ${LIBC_DIR}/crtn.s ${LIBC_DIR}/args.c
        ${LIBC_DIR}/stdlib.c ${LIBC_DIR}/string.c ${LIBC_DIR}/stdio.c ${LIBC_DIR}/_print.c
    )
    set_target_properties(haikyu PROPERTIES SUFFIX .elf LINK_DEPENDS "${NNIX_DIR}/link.ld")
    target_include_directories(haikyu PRIVATE "${LIBC_DIR}")
    target_compile_options(haikyu PRIVATE ${HAIKYU_COMPILE_OPTIONS})
    target_link_options(haikyu PRIVATE -nostdlib -T "${NNIX_DIR}/link.ld")
    target_link_libraries(haikyu PRIVATE nnix_kernel gcc)
    set(APP_FILE "${CMAKE_CURRENT_BINARY_DIR}/haikyu.app")
    add_custom_command(
        OUTPUT "${APP_FILE}"
        COMMAND Python3::Interpreter "${ARC_DIR}/tools/mkexe.py" "$<TARGET_FILE:haikyu>" "${APP_FILE}"
        DEPENDS haikyu "${ARC_DIR}/tools/mkexe.py"
        VERBATIM
    )
endif()
if(NNIX_PI)
    # 에셋 묶음은 대상과 무관하다(PCM은 big-endian으로 담고 assets.c가 바꿔 읽는다). 파이에는 MMIX 빌드가 만든 haikyu.pak을 같이 둔다
    return()
endif()
find_program(HAIKYU_FFMPEG NAMES ffmpeg)
if(NOT HAIKYU_FFMPEG)
    set(HAIKYU_FFMPEG ffmpeg)
endif()
set(ASSET_DIR "${CMAKE_CURRENT_SOURCE_DIR}/asset")
set(ASSET_TOOL "${CMAKE_CURRENT_SOURCE_DIR}/tools/pack_assets.py")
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
