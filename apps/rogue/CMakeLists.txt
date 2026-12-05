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
if(NOT NNIX_PI)
    include("${NNIX_DIR}/kernel/kernel.cmake")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_custom_target(rogue_map_check
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/build.py" --map-tests
    USES_TERMINAL
    VERBATIM
)

option(ROGUE_COLOR "Rogue dungeon colors" ON)
set(ROGUE_UPSTREAM "${CMAKE_CURRENT_SOURCE_DIR}/modern-rogue-kr")
set(ROGUE_PORT "${CMAKE_CURRENT_SOURCE_DIR}/port")
set(ROGUE_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/source")
file(GLOB_RECURSE ROGUE_UPSTREAM_FILES CONFIGURE_DEPENDS
    RELATIVE "${ROGUE_UPSTREAM}" "${ROGUE_UPSTREAM}/src/*"
    "${ROGUE_UPSTREAM}/res/*" "${ROGUE_UPSTREAM}/tools/*.py")
foreach(path IN LISTS ROGUE_UPSTREAM_FILES)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ROGUE_UPSTREAM}/${path}")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${ROGUE_PORT}/prepare_source.py" "${ROGUE_PORT}/rogue.patch"
    "${ROGUE_PORT}/joystick.h" "${ROGUE_PORT}/desktop_input.h")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${ROGUE_PORT}/prepare_source.py" "${ROGUE_SOURCE}"
    RESULT_VARIABLE source_result)
if(NOT source_result STREQUAL "0")
    message(FATAL_ERROR "Rogue 포트 소스를 생성하지 못했습니다.")
endif()
set(ROGUE_FONT "${CMAKE_CURRENT_BINARY_DIR}/rogue_font.inc")
set(ROGUE_FONT_TOOL "${ROGUE_SOURCE}/tools/font_subset.py")
set(DUNGEON_TILE_MAPPING "${ROGUE_SOURCE}/src/game/ui/dungeon_tiles.def")
set(UNIFONT_UPPER "${ROGUE_SOURCE}/res/unifont_upper-17.0.05.hex")
set(UNIFONT_BDF "${ROGUE_SOURCE}/res/unifont-17.0.05.bdf")
add_custom_command(
    OUTPUT "${ROGUE_FONT}"
    COMMAND Python3::Interpreter "${ROGUE_FONT_TOOL}" "${UNIFONT_BDF}"
            "${UNIFONT_UPPER}" "${DUNGEON_TILE_MAPPING}" "${ROGUE_FONT}"
    DEPENDS "${ROGUE_FONT_TOOL}" "${UNIFONT_BDF}" "${UNIFONT_UPPER}" "${DUNGEON_TILE_MAPPING}"
    VERBATIM
)
set(ROGUE_CORE)
foreach(path IN LISTS ROGUE_UPSTREAM_FILES)
    if(path MATCHES "^src/(core|game|lang|supporting)/.*[.]c$")
        list(APPEND ROGUE_CORE "${ROGUE_SOURCE}/${path}")
    endif()
endforeach()

add_executable(rogue
    ${ROGUE_CORE} "${ROGUE_FONT}"
    mmix/pixel_display.c mmix/platform.c mmix/terminal.c
)
target_compile_definitions(rogue PRIVATE ROGUE_NNIX ALLSCORES ROGUE_COLOR=$<BOOL:${ROGUE_COLOR}>)
target_include_directories(rogue PRIVATE "${ROGUE_SOURCE}/src" "${ROGUE_PORT}" "${CMAKE_CURRENT_BINARY_DIR}")

if(NNIX_PI)
    # 라즈베리 파이 네이티브(nnix-on-pi): 같은 nnix 플랫폼 코드를 파이의 musl과 nnix-on-pi 런타임으로 빌드한다.
    # C 라이브러리는 musl이므로 mmix/compat 대신 pi/(curses.h와 compat.c의 달력 함수)를 쓴다
    target_sources(rogue PRIVATE pi/compat.c)
    target_include_directories(rogue PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/pi")
    set_target_properties(rogue PROPERTIES SUFFIX .app)
    target_link_libraries(rogue PRIVATE nnix_pi)
    return()
endif()

# nnix libc에는 setjmp가 없어 컴파일러 내장 함수로 게임 루프에서 빠져나온다(port/rogue.patch)
target_compile_definitions(rogue PRIVATE ROGUE_BUILTIN_JMP)
target_sources(rogue PRIVATE
    mmix/compat.c
    ${LIBC_DIR}/crt0.s ${REGISTER_STARTUP} ${LIBC_DIR}/args.c
    ${LIBC_DIR}/stdlib.c ${LIBC_DIR}/string.c ${LIBC_DIR}/stdio.c ${LIBC_DIR}/_print.c
)
set_target_properties(rogue PROPERTIES SUFFIX .elf LINK_DEPENDS "${NNIX_DIR}/link.ld")
target_compile_options(rogue PRIVATE -ffreestanding -fomit-frame-pointer -fno-jump-tables)
target_link_options(rogue PRIVATE -nostdlib -T "${NNIX_DIR}/link.ld")
target_include_directories(rogue BEFORE PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/mmix/compat" "${LIBC_DIR}")
target_link_libraries(rogue PRIVATE nnix_kernel gcc)

set(APP_FILE "${CMAKE_CURRENT_BINARY_DIR}/rogue.app")
add_custom_command(OUTPUT "${APP_FILE}"
    COMMAND Python3::Interpreter "${ARC_DIR}/tools/mkexe.py" "$<TARGET_FILE:rogue>" "${APP_FILE}"
    DEPENDS rogue "${ARC_DIR}/tools/mkexe.py"
    VERBATIM
)
add_custom_target(rogue_app ALL DEPENDS "${APP_FILE}")
