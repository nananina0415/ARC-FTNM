# BIOS ROM 이미지 rom.bin(rom.ld로 2^48에 링크한 순수 바이너리, 64KB 이하).
# nnix-os 빌드에 포함되고, nnix-os/rom/build.sh가 이 디렉토리만 따로 빌드할 수도 있다.
# as/ld는 toolchain/mmix.cmake가 찾은 MMIX_TOOLCHAIN_PREFIX로 부른다.
cmake_minimum_required(VERSION 3.15)
project(nnix_rom ASM)

set(NNIX_BOARD PA100T-EDU CACHE STRING "ROM을 링크할 보드 (drivers/<보드>/board.ld)")

set(ROM_DIR   ${CMAKE_CURRENT_SOURCE_DIR})
set(BOARD_DIR ${ROM_DIR}/../../drivers/${NNIX_BOARD})
if(NOT EXISTS ${BOARD_DIR}/board.ld)
    message(FATAL_ERROR "drivers/${NNIX_BOARD}/board.ld 가 없습니다")
endif()

file(GLOB ROM_SOURCES  CONFIGURE_DEPENDS ${ROM_DIR}/*.s)
file(GLOB ROM_INCLUDES CONFIGURE_DEPENDS ${ROM_DIR}/*.inc)

set(ROM_OBJECTS)
foreach(src ${ROM_SOURCES})
    get_filename_component(name ${src} NAME_WE)
    set(obj ${CMAKE_CURRENT_BINARY_DIR}/${name}.o)
    add_custom_command(
        OUTPUT  ${obj}
        COMMAND ${MMIX_TOOLCHAIN_PREFIX}as -I ${ROM_DIR} -o ${obj} ${src}
        DEPENDS ${src} ${ROM_INCLUDES}
        COMMENT "Assembling rom/${name}.s"
    )
    list(APPEND ROM_OBJECTS ${obj})
endforeach()

set(ROM_BIN ${CMAKE_CURRENT_BINARY_DIR}/rom.bin)
# -L가 -T보다 앞이어야 rom.ld의 INCLUDE board.ld가 보드 디렉토리에서 찾아진다
add_custom_command(
    OUTPUT  ${ROM_BIN}
    COMMAND ${MMIX_TOOLCHAIN_PREFIX}ld -L ${BOARD_DIR} -T ${ROM_DIR}/rom.ld -o ${ROM_BIN} ${ROM_OBJECTS}
    DEPENDS ${ROM_OBJECTS} ${ROM_DIR}/rom.ld ${BOARD_DIR}/board.ld
    COMMENT "Linking rom.bin"
)
add_custom_target(nnix_rom ALL DEPENDS ${ROM_BIN})
