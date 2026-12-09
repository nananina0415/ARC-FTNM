cmake_minimum_required(VERSION 3.15)
project(mmix_doom C ASM)

option(MMIX_SIM "mmixware 시뮬레이터용 빌드" OFF)
set(DOOM_LANGUAGES "korean,english" CACHE STRING "쉼표로 나눈 둠 언어 목록 또는 all (첫 언어가 기본)")

add_custom_target(notice_doom ALL
    COMMAND python3
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/gen_license_notice.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/notice-map.json"
        "${CMAKE_CURRENT_BINARY_DIR}/NOTICE"
    COMMENT "Generating NOTICE for doom"
)

set(LIBC_DIR   ${CMAKE_CURRENT_SOURCE_DIR}/../../nnix-os/libc)
set(KERNEL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../nnix-os/kernel)
set(DRIVER_DIR      ${CMAKE_CURRENT_SOURCE_DIR}/../../drivers/PA100T-EDU)

# 커스텀 libc 소스 목록. args.c는 crt0.s가 호출하는 _args_init을 정의한다.
set(LIBC_SOURCES
    ${LIBC_DIR}/stdio.c
    ${LIBC_DIR}/_print.c
    ${LIBC_DIR}/stdlib.c
    ${LIBC_DIR}/string.c
    ${LIBC_DIR}/args.c
    ${LIBC_DIR}/crt0.s
    ${LIBC_DIR}/crtn.s  # 전역 레지스터 예약. link.ld가 레지스터 영역 맨 위에 둔다
)

# 시뮬레이터 빌드는 test_on_sim.c, FPGA 빌드는 main.c 사용
# FPGA 빌드는 커널 라이브러리(파일 시스템, 드라이버, 메모리)를 정적 링크한다.
# 시뮬레이터 빌드는 mmixware TRAP을 쓰므로 커널 대신 video.c(PPM 출력)와 mem.c만 넣는다.
# 라즈베리 파이 네이티브 빌드(nnix-on-pi, NNIX_PI)는 같은 main.c를 파이의 musl과 nnix-on-pi 런타임으로 빌드한다.
# 파일은 platform_pi.c가 nnix 경로로 연다. 리틀 엔디언이고, 렌더 가속기 없이 CPU가 그린다(sys_render_open 실패).
# 레터박스는 platform_pi.c가 런타임의 프레임 변환에 알린다.
if(MMIX_SIM)
    set(DOOM_SOURCES src/test_on_sim.c ${DRIVER_DIR}/video.c ${KERNEL_DIR}/mem.c)
elseif(NNIX_PI)
    set(DOOM_SOURCES src/main.c src/platform_pi.c)
    set(LIBC_SOURCES)
else()
    set(DOOM_SOURCES src/main.c)
    include(${KERNEL_DIR}/kernel.cmake)
endif()

add_executable(doom ${DOOM_SOURCES} ${LIBC_SOURCES})
if(NNIX_PI)
    target_link_libraries(doom PRIVATE nnix_pi)
elseif(NOT MMIX_SIM)
    target_link_libraries(doom PRIVATE nnix_kernel)
endif()

# MMIX 엔디언 패치와 FPGA 패널 패치가 적용된 단일 헤더를 생성한다.
# 출력은 빌드 디렉토리에 생성 — 서브모듈 안에 쓰지 않음
set(PUREDOOM_H_OUT ${CMAKE_CURRENT_BINARY_DIR}/PureDOOM.h)
if(NOT MMIX_SIM)
    set(DOOM_PANEL_ARG --panel)
endif()
add_custom_target(puredoom_header
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/gen_puredoom_h.py ${PUREDOOM_H_OUT} ${DOOM_PANEL_ARG} --languages "${DOOM_LANGUAGES}"
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    BYPRODUCTS ${PUREDOOM_H_OUT}
    COMMENT "PureDOOM.h 재생성 (MMIX 엔디언 패치 포함)"
)
add_dependencies(doom puredoom_header)

target_include_directories(doom PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}  # 생성된 PureDOOM.h 우선 탐색
    PureDOOM                     # 원본 서브모듈 (나머지 헤더들)
)
if(NOT NNIX_PI)
    target_include_directories(doom PRIVATE ${LIBC_DIR} ${KERNEL_DIR})
endif()

target_compile_definitions(doom PRIVATE
    $<$<BOOL:${MMIX_SIM}>:MMIX_SIM>
    $<$<NOT:$<BOOL:${NNIX_PI}>>:__BIG_ENDIAN__>  # MMIX는 빅엔디언; patch_puredoom.h의 #ifdef 가드에 사용
    # PureDOOM 선택 기능 (PureDOOM/src/DOOM/doom_config.h 설명). 정의하지 않으면 원본 동작.
    DOOM_AUTOMAP_NO_FOLLOW  # 자동 지도 따라가기를 쓰지 않고 직접 이동만
    DOOM_WEAPON_CYCLE       # 이전/다음 무기 전환 키 ([ / ])
    DOOM_SCOREBOARD
    DOOM_AUTOMAP_PAUSE      # 자동 지도가 열린 동안 게임 진행 멈춤
    DOOM_USE_VGA_SIZE       # 640×480 프레임버퍼 (HDMI 출력 크기)
    DOOM_DOUBLE_BUFFER      # HDMI가 직전 프레임을 읽는 동안 다른 버퍼에 그림
)

# 모니터 보정: 모니터 스펙의 레터박스 네 값만큼 가장자리를 검게 두고 그 안에 게임 화면을 그린다.
# 파이 빌드는 nnix_pi가 파이 모니터 스펙(nnix-on-pi/include/nnix_pi_monitor.h)을 강제 포함한다
include(${CMAKE_CURRENT_SOURCE_DIR}/../../drivers/monitor.cmake)
if(MONITOR_SPEC AND NOT NNIX_PI)
    target_compile_options(doom PRIVATE $<$<COMPILE_LANGUAGE:C>:-include ${MONITOR_SPEC}>)
endif()
if(MONITOR_SPEC OR NNIX_PI)
    target_compile_definitions(doom PRIVATE
        $<$<COMPILE_LANGUAGE:C>:DOOM_LETTERBOX_LEFT=MONITOR_LETTERBOX_LEFT>
        $<$<COMPILE_LANGUAGE:C>:DOOM_LETTERBOX_TOP=MONITOR_LETTERBOX_TOP>
        $<$<COMPILE_LANGUAGE:C>:DOOM_LETTERBOX_RIGHT=MONITOR_LETTERBOX_RIGHT>
        $<$<COMPILE_LANGUAGE:C>:DOOM_LETTERBOX_BOTTOM=MONITOR_LETTERBOX_BOTTOM>
    )
endif()

if(NNIX_PI)
    # nnix 메뉴가 링크파일(/doom/doom.engine -iwad ...)로 실행하는 엔진
    set_target_properties(doom PROPERTIES SUFFIX ".engine")
    return()
endif()

# 표준 라이브러리 없이 빌드 (커스텀 libc 사용)
target_compile_options(doom PRIVATE -ffreestanding -nostdlib -fomit-frame-pointer -fno-jump-tables)
target_link_options(doom PRIVATE -nostdlib)

if(NOT MMIX_SIM)
    # FPGA 빌드: 링커 스크립트로 메모리 레이아웃 지정
    target_link_options(doom PRIVATE
        -T ${CMAKE_CURRENT_SOURCE_DIR}/link.ld
    )
    # 링크 결과는 ELF(doom.elf). SD 카드에 둘 실행파일 doom은 mkexe.py가 만든다.
    set_target_properties(doom PROPERTIES SUFFIX ".elf")
    add_custom_command(TARGET doom POST_BUILD
        COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/mkexe.py"
            "$<TARGET_FILE:doom>" "${CMAKE_CURRENT_BINARY_DIR}/doom"
        COMMENT "Generating doom executable"
    )
endif()
