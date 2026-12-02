cmake_minimum_required(VERSION 3.15)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(rogue_nnix C ASM)
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

get_filename_component(ARC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(NNIX_DIR "${ARC_DIR}/nnix-os")
set(LIBC_DIR "${NNIX_DIR}/libc")
set(REGISTER_STARTUP "${LIBC_DIR}/crtn.s")
if(NOT EXISTS "${REGISTER_STARTUP}")
    set(REGISTER_STARTUP "${ARC_DIR}/apps/2048/src/crtn.s")
endif()
include("${NNIX_DIR}/kernel/kernel.cmake")
find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_custom_target(rogue_map_check
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/build.py" --map-tests
    USES_TERMINAL
    VERBATIM
)

option(ROGUE_COLOR "Rogue dungeon colors" ON)
set(ROGUE_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/modern-rogue-kr")
set(ROGUE_FONT "${CMAKE_CURRENT_BINARY_DIR}/rogue_font.inc")
set(ROGUE_FONT_TOOL "${ROGUE_SOURCE}/tools/font_subset.py")
set(DUNGEON_TILE_MAPPING "${ROGUE_SOURCE}/src/game/ui/dungeon_tiles.def")
set(UNIFONT_UPPER "${ROGUE_SOURCE}/res/unifont_upper-17.0.05.hex")
set(UNIFONT_BDF "${NNIX_DIR}/res/unifont-17.0.05.bdf")
add_custom_command(
    OUTPUT "${ROGUE_FONT}"
    COMMAND Python3::Interpreter "${ROGUE_FONT_TOOL}" "${UNIFONT_BDF}"
            "${UNIFONT_UPPER}" "${DUNGEON_TILE_MAPPING}" "${ROGUE_FONT}"
    DEPENDS "${ROGUE_FONT_TOOL}" "${UNIFONT_BDF}" "${UNIFONT_UPPER}" "${DUNGEON_TILE_MAPPING}"
    VERBATIM
)
file(GLOB_RECURSE ROGUE_CORE CONFIGURE_DEPENDS
    "${ROGUE_SOURCE}/src/core/*.c" "${ROGUE_SOURCE}/src/game/*.c"
    "${ROGUE_SOURCE}/src/lang/*.c" "${ROGUE_SOURCE}/src/supporting/*.c"
)

add_executable(rogue
    ${ROGUE_CORE} "${ROGUE_FONT}"
    mmix/pixel_display.c mmix/platform.c mmix/terminal.c mmix/compat.c
    ${LIBC_DIR}/crt0.s ${REGISTER_STARTUP} ${LIBC_DIR}/args.c
    ${LIBC_DIR}/stdlib.c ${LIBC_DIR}/string.c ${LIBC_DIR}/stdio.c ${LIBC_DIR}/_print.c
)
target_compile_definitions(rogue PRIVATE ROGUE_NNIX ALLSCORES ROGUE_COLOR=$<BOOL:${ROGUE_COLOR}>)
set_target_properties(rogue PROPERTIES SUFFIX .elf LINK_DEPENDS "${NNIX_DIR}/link.ld")
target_compile_options(rogue PRIVATE -ffreestanding -fomit-frame-pointer -fno-jump-tables)
target_link_options(rogue PRIVATE -nostdlib -T "${NNIX_DIR}/link.ld")
target_include_directories(rogue PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/mmix/compat" "${LIBC_DIR}"
    "${ROGUE_SOURCE}/src" "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(rogue PRIVATE nnix_kernel gcc)

set(APP_FILE "${CMAKE_CURRENT_BINARY_DIR}/rogue.app")
add_custom_command(OUTPUT "${APP_FILE}"
    COMMAND Python3::Interpreter "${ARC_DIR}/tools/mkexe.py" "$<TARGET_FILE:rogue>" "${APP_FILE}"
    DEPENDS rogue "${ARC_DIR}/tools/mkexe.py"
    VERBATIM
)
add_custom_target(rogue_app ALL DEPENDS "${APP_FILE}")
