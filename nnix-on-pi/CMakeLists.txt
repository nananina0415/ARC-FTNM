# nnix-on-pi: 메뉴(nnix.os)와 앱을 라즈베리 파이(aarch64 Linux, musl)용으로 빌드한다. build.sh가 런타임을 먼저 빌드하고 부른다.
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-pi.cmake -DNNIX_PI_RUNTIME=<libnnix_pi.a> -DNNIX_PI_SYSROOT=<Alpine sysroot>
# 결과는 build/out/에 앱 폴더(nnix SD 루트)에 둘 이름으로 모인다.
cmake_minimum_required(VERSION 3.15)
project(nnix_on_pi C)

set(NNIX_PI ON)
get_filename_component(ARC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(NNIX_DIR "${ARC_DIR}/nnix-os")
set(NNIX_PI_RUNTIME "" CACHE FILEPATH "런타임 정적 라이브러리(libnnix_pi.a)")
set(NNIX_PI_SYSROOT "" CACHE PATH "alsa-lib이 있는 Alpine aarch64 sysroot")
set(OUT_DIR "${CMAKE_BINARY_DIR}/out")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}")
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# 런타임: 헤더는 파이용(include/)을 nnix 커널 헤더보다 먼저 찾는다. 소리 때문에 musl과 alsa-lib을 동적 링크하고,
# Rust 표준 라이브러리가 쓰는 unwind는 zig의 libunwind로 채운다
add_library(nnix_pi STATIC IMPORTED GLOBAL)
set_target_properties(nnix_pi PROPERTIES
    IMPORTED_LOCATION "${NNIX_PI_RUNTIME}"
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include;${NNIX_DIR}/kernel"
    INTERFACE_LINK_LIBRARIES "-L${NNIX_PI_SYSROOT}/usr/lib;asound;unwind;pthread;dl;m"
)
include("${ARC_DIR}/drivers/monitor.cmake")
if(MONITOR_SPEC)
    target_compile_options(nnix_pi INTERFACE $<$<COMPILE_LANGUAGE:C>:-include ${MONITOR_SPEC}>)
endif()

# 메뉴: nnix-os/src/main.c를 그대로 빌드한다(FatFs·proc_execve·드라이버 함수는 런타임이 제공한다)
set(MENU_FONT "${CMAKE_CURRENT_BINARY_DIR}/menu/unifont.h")
add_custom_command(
    OUTPUT "${MENU_FONT}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/menu"
    COMMAND Python3::Interpreter "${NNIX_DIR}/tools/gen_font.py" "${MENU_FONT}"
    WORKING_DIRECTORY "${NNIX_DIR}"
    DEPENDS "${NNIX_DIR}/tools/gen_font.py" "${NNIX_DIR}/res/unifont-17.0.05.bdf"
    VERBATIM
)
add_executable(nnix_menu "${NNIX_DIR}/src/main.c" "${MENU_FONT}")
set_target_properties(nnix_menu PROPERTIES OUTPUT_NAME nnix SUFFIX .os C_STANDARD 11)
target_include_directories(nnix_menu PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/menu" "${NNIX_DIR}/src")
target_link_libraries(nnix_menu PRIVATE nnix_pi)

# 앱: 각 앱 CMakeLists의 NNIX_PI 갈래
add_subdirectory("${ARC_DIR}/apps/2048" apps/2048)
