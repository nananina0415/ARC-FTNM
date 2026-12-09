# nnix-on-pi 런타임 타깃(nnix_pi)과 NNIX_PI 플래그. nnix-on-pi/CMakeLists.txt와 따로 빌드하는 앱(cdogs)이 함께 쓴다.
#   NNIX_PI_RUNTIME: 런타임 정적 라이브러리(libnnix_pi.a), NNIX_PI_SYSROOT: alsa-lib이 있는 Alpine aarch64 sysroot
# 헤더는 파이용(include/)을 nnix 커널 헤더보다 먼저 찾는다. 소리 때문에 musl과 alsa-lib을 동적 링크하고,
# Rust 표준 라이브러리가 쓰는 unwind는 zig의 libunwind로 채운다
set(NNIX_PI ON)
get_filename_component(NNIX_PI_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
get_filename_component(NNIX_PI_ARC_DIR "${NNIX_PI_DIR}/.." ABSOLUTE)
set(NNIX_PI_RUNTIME "" CACHE FILEPATH "런타임 정적 라이브러리(libnnix_pi.a)")
set(NNIX_PI_SYSROOT "" CACHE PATH "alsa-lib이 있는 Alpine aarch64 sysroot")

add_library(nnix_pi STATIC IMPORTED GLOBAL)
set_target_properties(nnix_pi PROPERTIES
    IMPORTED_LOCATION "${NNIX_PI_RUNTIME}"
    INTERFACE_INCLUDE_DIRECTORIES "${NNIX_PI_DIR}/include;${NNIX_PI_ARC_DIR}/nnix-os/kernel"
    INTERFACE_LINK_LIBRARIES "-L${NNIX_PI_SYSROOT}/usr/lib;asound;unwind;pthread;dl;m"
)
# 모니터: 파이에 연결한 모니터 스펙(include/nnix_pi_monitor.h)을 모든 C 소스에 강제 포함한다
target_compile_options(nnix_pi INTERFACE $<$<COMPILE_LANGUAGE:C>:-include ${NNIX_PI_DIR}/include/nnix_pi_monitor.h>)
