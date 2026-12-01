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

add_executable(rogue
    mmix/main.c
    ${LIBC_DIR}/crt0.s ${REGISTER_STARTUP} ${LIBC_DIR}/args.c
    ${LIBC_DIR}/stdlib.c ${LIBC_DIR}/string.c ${LIBC_DIR}/stdio.c ${LIBC_DIR}/_print.c
)
add_dependencies(rogue rogue_map_check)
set_target_properties(rogue PROPERTIES SUFFIX .elf LINK_DEPENDS "${NNIX_DIR}/link.ld")
target_compile_options(rogue PRIVATE -ffreestanding -fomit-frame-pointer -fno-jump-tables)
target_link_options(rogue PRIVATE -nostdlib -T "${NNIX_DIR}/link.ld")
target_include_directories(rogue PRIVATE "${LIBC_DIR}")
target_link_libraries(rogue PRIVATE nnix_kernel)

set(APP_FILE "${CMAKE_CURRENT_BINARY_DIR}/rogue.app")
add_custom_command(OUTPUT "${APP_FILE}"
    COMMAND Python3::Interpreter "${ARC_DIR}/tools/mkexe.py" "$<TARGET_FILE:rogue>" "${APP_FILE}"
    DEPENDS rogue "${ARC_DIR}/tools/mkexe.py"
    VERBATIM
)
add_custom_target(rogue_app ALL DEPENDS "${APP_FILE}")
