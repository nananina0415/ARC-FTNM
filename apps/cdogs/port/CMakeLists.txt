cmake_minimum_required(VERSION 3.15)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(cdogs_nnix C ASM)
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(NNIX_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../nnix-os")
include("${NNIX_DIR}/kernel/kernel.cmake")

add_library(cdogs_nnix STATIC nnix_backend.c nnix_input.c)
target_include_directories(cdogs_nnix PUBLIC "${CMAKE_CURRENT_LIST_DIR}" PRIVATE
    "${NNIX_DIR}/libc"
    "${CMAKE_CURRENT_LIST_DIR}/../cdogs-sdl-kr/src/cdogs"
)
target_compile_options(cdogs_nnix PRIVATE -ffreestanding -fomit-frame-pointer -fno-jump-tables)
target_link_libraries(cdogs_nnix PUBLIC nnix_kernel)
