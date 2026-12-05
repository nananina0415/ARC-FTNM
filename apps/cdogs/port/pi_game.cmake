# 라즈베리 파이 네이티브(nnix-on-pi) 빌드. build_pi.py가 CMAKE_PROJECT_cdogs-sdl_INCLUDE로 넣는다.
# MMIX 빌드와 같은 SDL 구성(nnix_sdl_deps.cmake)을 쓰고, C 라이브러리는 파이의 musl, 장치는 nnix-on-pi 런타임(nnix_pi)이다.
# MMIX 시작 코드·nnix libc·Newlib 시스템 호출(nnix_posix.c)·링크 스크립트·실행 파일 변환은 쓰지 않는다.
set(CDOGS_PORT_DIR "${CMAKE_CURRENT_LIST_DIR}")
include("${CDOGS_PORT_DIR}/controls.cmake")
get_filename_component(CDOGS_ARC_DIR "${CDOGS_PORT_DIR}/../../.." ABSOLUTE)
include("${CDOGS_ARC_DIR}/nnix-on-pi/cmake/nnix_pi.cmake")

# aarch64는 원자 연산이 있어 SDL이 쓰게 한다. 끄면 SDL이 원자 연산을 뮤텍스로 흉내 내는데, 스레드가 꺼진 구성에서는
# SDL_calloc → 할당 수 원자 증가 → 잠금용 뮤텍스 생성 → SDL_calloc으로 끝없이 돈다
set(SDL_ATOMIC ON CACHE BOOL "" FORCE)
set(SDL_GCC_ATOMICS ON CACHE BOOL "" FORCE)
# 값은 SDL_config.h에 그대로 들어가 #if로 읽히므로 1이다
set(HAVE_GCC_ATOMICS 1 CACHE INTERNAL "")
set(HAVE_GCC_SYNC_LOCK_TEST_AND_SET 1 CACHE INTERNAL "")
include("${CDOGS_PORT_DIR}/nnix_sdl_deps.cmake")
# 설정 파일이 없을 때의 언어를 한국어로 둔다(설정 → 언어에서 바꾼다)
add_compile_definitions(CDOGS_DEFAULT_LANGUAGE=TEXT_KOREAN)

function(cdogs_add_app)
    target_sources(cdogs-sdl PRIVATE "${CDOGS_PORT_DIR}/pi_main.c")
    set_target_properties(cdogs-sdl PROPERTIES OUTPUT_NAME cdogs SUFFIX .app)
    target_link_options(cdogs-sdl PRIVATE -Wl,--wrap=main)
    target_link_libraries(cdogs-sdl cdogs_nnix)
    add_custom_target(cdogs_app DEPENDS cdogs-sdl)
endfunction()

cmake_language(DEFER CALL cdogs_add_app)
