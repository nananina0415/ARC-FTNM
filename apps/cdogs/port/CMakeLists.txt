cmake_minimum_required(VERSION 3.15)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(cdogs_nnix C ASM)
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(NNIX_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../nnix-os")
# 라즈베리 파이 네이티브(nnix-on-pi, NNIX_PI): 장치는 nnix-on-pi 런타임, C 라이브러리는 파이의 musl이다
if(NNIX_PI)
    set(CDOGS_NNIX_LIBC)
else()
    include("${NNIX_DIR}/kernel/kernel.cmake")
    set(CDOGS_NNIX_LIBC "${NNIX_DIR}/libc")
endif()

add_library(cdogs_nnix STATIC nnix_backend.c nnix_input.c)
target_include_directories(cdogs_nnix PUBLIC "${CMAKE_CURRENT_LIST_DIR}" PRIVATE
    ${CDOGS_NNIX_LIBC}
    "${CMAKE_CURRENT_LIST_DIR}/../cdogs-sdl-kr/src"
)
if(NNIX_PI)
    target_link_libraries(cdogs_nnix PUBLIC nnix_pi)
else()
    target_compile_options(cdogs_nnix PRIVATE -ffreestanding -fomit-frame-pointer -fno-jump-tables)
    target_link_libraries(cdogs_nnix PUBLIC nnix_kernel)
endif()
