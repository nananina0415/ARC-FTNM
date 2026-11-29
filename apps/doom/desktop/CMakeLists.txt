cmake_minimum_required(VERSION 3.15)
project(doom_port_desktop C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
option(DOOM_LANGUAGE_KOREAN "둠을 한국어로 표시" OFF)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(DOOM_PORT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(PUREDOOM_DIR "${DOOM_PORT_DIR}/PureDOOM")
set(PUREDOOM_BUILD_SDL_EXAMPLE ON CACHE BOOL "SDL 예제 빌드" FORCE)
set(DOOM_USE_SINGLE_HEADER ON CACHE BOOL "포트 패치를 포함한 단일 헤더 사용" FORCE)
add_subdirectory("${PUREDOOM_DIR}" PureDOOM)

file(GLOB PUREDOOM_SOURCES CONFIGURE_DEPENDS "${PUREDOOM_DIR}/src/DOOM/*.[ch]")
set(PORT_HEADER "${CMAKE_CURRENT_BINARY_DIR}/PureDOOM.h")
add_custom_command(
    OUTPUT "${PORT_HEADER}"
    COMMAND "${Python3_EXECUTABLE}" "${DOOM_PORT_DIR}/gen_puredoom_h.py" "${PORT_HEADER}" --panel
    WORKING_DIRECTORY "${DOOM_PORT_DIR}"
    DEPENDS ${PUREDOOM_SOURCES} "${DOOM_PORT_DIR}/gen_puredoom_h.py"
        "${DOOM_PORT_DIR}/src/l_controls.h" "${DOOM_PORT_DIR}/src/patch_panel_menu.h"
        "${DOOM_PORT_DIR}/src/patch_puredoom.h"
    VERBATIM
)
add_custom_target(doom_port_header DEPENDS "${PORT_HEADER}")
add_dependencies(pd_sdl_example doom_port_header)
target_include_directories(pd_sdl_example BEFORE PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}" "${DOOM_PORT_DIR}/src"
)
target_compile_definitions(pd_sdl_example PRIVATE
    DOOM_SDL_INPUT_HEADER="sdl_panel_input.h"
    DOOM_USE_VGA_SIZE DOOM_WEAPON_CYCLE DOOM_AUTOMAP_NO_FOLLOW DOOM_AUTOMAP_PAUSE
    $<$<BOOL:${DOOM_LANGUAGE_KOREAN}>:DOOM_LANGUAGE_KOREAN>
)
