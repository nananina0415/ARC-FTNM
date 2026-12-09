cmake_minimum_required(VERSION 3.15)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(falling_blocks_desktop C)
    if(NOT WIN32)
        message(FATAL_ERROR "The desktop build requires Windows")
    endif()
    set(TETRIS_DESKTOP ON)
endif()

get_filename_component(ARC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(NNIX_DIR "${ARC_DIR}/nnix-os")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
option(TETRIS_BGM_LOOP_AFTER_LAST_NOTE "Repeat Tetris BGM at the last note release" ON)

set(DISPLAY_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/display.c")
set(FONT_HEADER "${CMAKE_CURRENT_BINARY_DIR}/unifont.h")
set(FONT_GENERATOR "${NNIX_DIR}/tools/gen_font.py")
add_custom_command(
    OUTPUT "${FONT_HEADER}"
    COMMAND Python3::Interpreter "${FONT_GENERATOR}" "${FONT_HEADER}" --text-source "${DISPLAY_SOURCE}" --hangul
    DEPENDS "${FONT_GENERATOR}" "${NNIX_DIR}/res/unifont-17.0.05.bdf" "${DISPLAY_SOURCE}"
    VERBATIM
)

set(BGM_PACKER "${CMAKE_CURRENT_SOURCE_DIR}/tools/pack_bgm.py")
set(BGM_MIDI "${CMAKE_CURRENT_SOURCE_DIR}/res/bgm.mid")
set(BGM_HEADER "${CMAKE_CURRENT_BINARY_DIR}/bgm_events.h")
add_custom_command(
    OUTPUT "${BGM_HEADER}"
    COMMAND Python3::Interpreter "${BGM_PACKER}" "${BGM_MIDI}" "${BGM_HEADER}"
    DEPENDS "${BGM_PACKER}" "${BGM_MIDI}"
    VERBATIM
)

add_executable(tetris src/main.c src/game.c src/block.c src/map.c src/records.c src/name_entry.c src/bgm.c
    src/controls.c src/sound_settings.c
    "${DISPLAY_SOURCE}" "${FONT_HEADER}" "${BGM_HEADER}")
set_target_properties(tetris PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES)
target_include_directories(tetris PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_options(tetris PRIVATE -Wall -Wextra)
target_compile_definitions(tetris PRIVATE TETRIS_BGM_LOOP_AFTER_LAST_NOTE=$<BOOL:${TETRIS_BGM_LOOP_AFTER_LAST_NOTE}>)

if(TETRIS_DESKTOP)
    set(SDL_DIR "${ARC_DIR}/apps/doom/PureDOOM/thirdparty/SDL")
    set(SDL_SHARED OFF CACHE BOOL "")
    set(SDL_STATIC ON CACHE BOOL "")
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "")
    set(SDL_TESTS OFF CACHE BOOL "")
    add_subdirectory("${SDL_DIR}" SDL EXCLUDE_FROM_ALL)
    target_sources(tetris PRIVATE src/platform_windows.c)
    target_link_libraries(tetris PRIVATE SDL3::SDL3-static winmm)
    configure_file("${SDL_DIR}/LICENSE.txt" "SDL-LICENSE.txt" COPYONLY)
else()
    set(FREEDOOM_DIR "${ARC_DIR}/apps/doom/freedoom-0.13.0")
    set(OPL_BANK_HEADER "${CMAKE_CURRENT_BINARY_DIR}/bgm_opl_bank.h")
    add_custom_command(
        OUTPUT "${OPL_BANK_HEADER}"
        COMMAND Python3::Interpreter "${BGM_PACKER}" --opl-bank "${FREEDOOM_DIR}/freedoom1.wad" "${OPL_BANK_HEADER}"
        DEPENDS "${BGM_PACKER}" "${FREEDOOM_DIR}/freedoom1.wad"
        VERBATIM
    )
    target_sources(tetris PRIVATE src/platform_nnix.c "${OPL_BANK_HEADER}")
endif()

if(NNIX_PI)
    # 라즈베리 파이 네이티브(nnix-on-pi): 같은 nnix 플랫폼 코드를 파이의 musl과 nnix-on-pi 런타임으로 빌드한다.
    # MMIX 시작 코드·nnix libc·링크 스크립트·실행 파일 변환은 쓰지 않는다
    set_target_properties(tetris PROPERTIES SUFFIX .app)
    target_link_libraries(tetris PRIVATE nnix_pi)
elseif(NOT TETRIS_DESKTOP)
    set(LIBC_DIR "${NNIX_DIR}/libc")
    target_sources(tetris PRIVATE
        "${LIBC_DIR}/crt0.s" "${LIBC_DIR}/crtn.s" "${LIBC_DIR}/args.c"
        "${LIBC_DIR}/stdlib.c" "${LIBC_DIR}/string.c")
    set_target_properties(tetris PROPERTIES SUFFIX .elf)
    set_property(TARGET tetris APPEND PROPERTY LINK_DEPENDS "${NNIX_DIR}/link.ld")
    target_include_directories(tetris PRIVATE "${LIBC_DIR}")
    target_compile_options(tetris PRIVATE -ffreestanding -fomit-frame-pointer -fno-jump-tables)
    target_link_options(tetris PRIVATE -nostdlib -T "${NNIX_DIR}/link.ld")
    target_link_libraries(tetris PRIVATE nnix_kernel)

    set(APP_FILE "${CMAKE_CURRENT_BINARY_DIR}/tetris.app")
    add_custom_command(TARGET tetris POST_BUILD
        BYPRODUCTS "${APP_FILE}"
        COMMAND Python3::Interpreter "${ARC_DIR}/tools/mkexe.py" $<TARGET_FILE:tetris> "${APP_FILE}"
        VERBATIM
    )
endif()

set(NOTICE "${CMAKE_CURRENT_BINARY_DIR}/tetris.NOTICE")
add_custom_command(
    OUTPUT "${NOTICE}"
    COMMAND Python3::Interpreter "${ARC_DIR}/tools/gen_license_notice.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/notice-map.json" "${NOTICE}"
    DEPENDS "${ARC_DIR}/tools/gen_license_notice.py" notice-map.json
        "${ARC_DIR}/apps/doom/PureDOOM/licenses/Unifont-OFL.txt"
        "${ARC_DIR}/apps/doom/freedoom-0.13.0/COPYING.txt"
    VERBATIM
)
add_custom_target(tetris_notice DEPENDS "${NOTICE}")
add_dependencies(tetris tetris_notice)
