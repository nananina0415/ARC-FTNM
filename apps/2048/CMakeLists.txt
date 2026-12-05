cmake_minimum_required(VERSION 3.15)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(game2048_desktop C)
    if(NOT WIN32)
        message(FATAL_ERROR "2048 desktop requires Windows")
    endif()
    set(GAME2048_DESKTOP ON)
endif()

get_filename_component(ARC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(NNIX_DIR "${ARC_DIR}/nnix-os")
set(FONT_GENERATOR ${NNIX_DIR}/tools/gen_font.py)
set(DISPLAY_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/src/display.c)
set(FONT_HEADER ${CMAKE_CURRENT_BINARY_DIR}/unifont.h)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_custom_command(
    OUTPUT ${FONT_HEADER}
    COMMAND Python3::Interpreter ${FONT_GENERATOR} ${FONT_HEADER} --text-source ${DISPLAY_SOURCE}
    DEPENDS ${FONT_GENERATOR} ${NNIX_DIR}/res/unifont-17.0.05.bdf ${DISPLAY_SOURCE}
    VERBATIM
)

add_executable(game2048
    src/main.c src/game.c src/records.c ${DISPLAY_SOURCE} ${FONT_HEADER}
)
set_target_properties(game2048 PROPERTIES OUTPUT_NAME 2048 C_STANDARD 11 C_STANDARD_REQUIRED YES)
target_include_directories(game2048 PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

if(GAME2048_DESKTOP)
    set(SDL_DIR "${ARC_DIR}/apps/doom/PureDOOM/thirdparty/SDL")
    set(SDL_SHARED OFF CACHE BOOL "SDL 공유 라이브러리 빌드")
    set(SDL_STATIC ON CACHE BOOL "SDL 정적 라이브러리 빌드")
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "SDL 테스트 라이브러리 빌드")
    set(SDL_TESTS OFF CACHE BOOL "SDL 테스트 빌드")
    add_subdirectory("${SDL_DIR}" SDL EXCLUDE_FROM_ALL)
    target_sources(game2048 PRIVATE src/platform_windows.c)
    target_link_libraries(game2048 PRIVATE SDL3::SDL3-static)
    configure_file("${SDL_DIR}/LICENSE.txt" "SDL-LICENSE.txt" COPYONLY)
elseif(NNIX_PI)
    # 라즈베리 파이 네이티브(nnix-on-pi): 같은 nnix 플랫폼 코드를 파이의 musl과 nnix-on-pi 런타임으로 빌드한다.
    # MMIX 시작 코드·nnix libc·링크 스크립트·실행 파일 변환은 쓰지 않는다
    target_sources(game2048 PRIVATE src/platform_nnix.c)
    set_target_properties(game2048 PROPERTIES SUFFIX .app)
    target_link_libraries(game2048 PRIVATE nnix_pi)
else()
    set(LIBC_DIR ${NNIX_DIR}/libc)
    set(REGISTER_STARTUP ${LIBC_DIR}/crtn.s)
    if(NOT EXISTS "${REGISTER_STARTUP}")
        set(REGISTER_STARTUP src/crtn.s)
    endif()
    target_sources(game2048 PRIVATE
        src/platform_nnix.c
        ${LIBC_DIR}/crt0.s ${REGISTER_STARTUP} ${LIBC_DIR}/args.c
        ${LIBC_DIR}/stdlib.c ${LIBC_DIR}/string.c ${LIBC_DIR}/stdio.c ${LIBC_DIR}/_print.c
    )
    set_target_properties(game2048 PROPERTIES SUFFIX .elf)
    set_property(TARGET game2048 APPEND PROPERTY LINK_DEPENDS ${NNIX_DIR}/link.ld)
    target_include_directories(game2048 PRIVATE ${LIBC_DIR})
    target_compile_options(game2048 PRIVATE -ffreestanding -fomit-frame-pointer -fno-jump-tables)
    target_link_options(game2048 PRIVATE -nostdlib -T ${NNIX_DIR}/link.ld)
    target_link_libraries(game2048 PRIVATE nnix_kernel)

    set(APP_FILE ${CMAKE_CURRENT_BINARY_DIR}/2048.app)
    add_custom_command(TARGET game2048 POST_BUILD
        BYPRODUCTS ${APP_FILE}
        COMMAND Python3::Interpreter ${ARC_DIR}/tools/mkexe.py $<TARGET_FILE:game2048> ${APP_FILE}
        VERBATIM
    )
endif()

set(NOTICE ${CMAKE_CURRENT_BINARY_DIR}/2048.NOTICE)
add_custom_command(
    OUTPUT ${NOTICE}
    COMMAND Python3::Interpreter ${ARC_DIR}/tools/gen_license_notice.py
        ${CMAKE_CURRENT_SOURCE_DIR}/notice-map.json ${NOTICE}
    DEPENDS ${ARC_DIR}/tools/gen_license_notice.py notice-map.json LICENSE-2048
        ${ARC_DIR}/apps/doom/PureDOOM/licenses/Unifont-OFL.txt
    VERBATIM
)
add_custom_target(game2048_notice DEPENDS ${NOTICE})
add_dependencies(game2048 game2048_notice)
