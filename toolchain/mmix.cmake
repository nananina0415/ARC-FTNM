# MMIX 크로스 컴파일 툴체인 (mmix-knuth-mmixware-*).
#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=toolchain/mmix.cmake
#
# 툴체인 찾는 순서:
#   1. 환경 변수 MMIX_TOOLCHAIN: 도구 이름 앞부분까지의 접두어 (예: /opt/mmix-gcc/bin/mmix-knuth-mmixware-)
#   2. PATH의 mmix-knuth-mmixware-gcc
#   3. 저장소와 같은 디렉토리의 mmix-gcc/bin
# 찾은 접두어는 MMIX_TOOLCHAIN_PREFIX로 남아 as/ld를 직접 부르는 타깃(nnix-os/rom)이 쓴다.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(MMIX_TOOL_NAME mmix-knuth-mmixware-)

if(DEFINED ENV{MMIX_TOOLCHAIN})
    set(MMIX_TOOLCHAIN_PREFIX $ENV{MMIX_TOOLCHAIN})
else()
    # PATHS는 PATH 다음에 찾는다
    find_program(MMIX_GCC ${MMIX_TOOL_NAME}gcc
        PATHS ${CMAKE_CURRENT_LIST_DIR}/../../mmix-gcc/bin)
    if(NOT MMIX_GCC)
        message(FATAL_ERROR "MMIX 툴체인(${MMIX_TOOL_NAME}gcc)을 찾을 수 없습니다. MMIX_TOOLCHAIN을 지정하세요")
    endif()
    get_filename_component(MMIX_GCC_DIR ${MMIX_GCC} DIRECTORY)
    set(MMIX_TOOLCHAIN_PREFIX ${MMIX_GCC_DIR}/${MMIX_TOOL_NAME})
endif()

# 기본 C 옵션은 -O2다(빌드 디렉토리를 처음 구성할 때 정해진다). CMAKE_C_FLAGS로 바꿀 수 있다.
set(CMAKE_C_FLAGS_INIT "-O2")

set(MMIX_COMPILER "${MMIX_TOOLCHAIN_PREFIX}gcc")
if(CMAKE_HOST_WIN32 AND EXISTS "${MMIX_COMPILER}.exe")
    string(APPEND MMIX_COMPILER ".exe")
endif()
set(CMAKE_C_COMPILER "${MMIX_COMPILER}")
set(CMAKE_ASM_COMPILER "${MMIX_COMPILER}")
