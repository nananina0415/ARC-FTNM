cmake_minimum_required(VERSION 3.15)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(catjump_desktop C)
    if(NOT WIN32)
        message(FATAL_ERROR "Catjump desktop requires Windows")
    endif()
    set(CATJUMP_DESKTOP ON)
endif()

get_filename_component(ARC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(NNIX_DIR ${ARC_DIR}/nnix-os)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(FONT_GENERATOR ${NNIX_DIR}/tools/gen_font.py)
set(DISPLAY_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/src/display.c)
set(FONT_HEADER ${CMAKE_CURRENT_BINARY_DIR}/unifont.h)
add_custom_command(
    OUTPUT ${FONT_HEADER}
    COMMAND Python3::Interpreter ${FONT_GENERATOR} ${FONT_HEADER} --text-source ${DISPLAY_SOURCE}
    DEPENDS ${FONT_GENERATOR} ${NNIX_DIR}/res/unifont-17.0.05.bdf ${DISPLAY_SOURCE}
    VERBATIM
)

add_executable(catjump
    src/main.c src/game.c src/assets.c src/audio.c src/records.c ${DISPLAY_SOURCE} ${FONT_HEADER}
)
set_target_properties(catjump PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED YES)
target_include_directories(catjump PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

file(GLOB RUNNER_ATLAS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/res/city.png")
if(NOT RUNNER_ATLAS)
    file(GLOB RUNNER_ATLAS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/res/assets.png")
endif()
if(RUNNER_ATLAS)
    set(ATLAS_GENERATOR ${CMAKE_CURRENT_SOURCE_DIR}/gen_atlas.py)
    set(ATLAS_HEADER ${CMAKE_CURRENT_BINARY_DIR}/sprite_atlas.h)
    add_custom_command(
        OUTPUT ${ATLAS_HEADER}
        COMMAND Python3::Interpreter ${ATLAS_GENERATOR} ${RUNNER_ATLAS} ${ATLAS_HEADER}
        DEPENDS ${ATLAS_GENERATOR} ${RUNNER_ATLAS}
        VERBATIM
    )
    target_sources(catjump PRIVATE ${ATLAS_HEADER})
    target_compile_definitions(catjump PRIVATE CATJUMP_USE_ATLAS)
endif()

if(CATJUMP_DESKTOP)
    set(SDL_DIR "${ARC_DIR}/apps/doom/PureDOOM/thirdparty/SDL")
    if(NOT EXISTS "${SDL_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "Initialize the SDL submodule with git submodule update --init apps/doom/PureDOOM/thirdparty/SDL")
    endif()
    set(SDL_SHARED OFF CACHE BOOL "SDL 공유 라이브러리 빌드")
    set(SDL_STATIC ON CACHE BOOL "SDL 정적 라이브러리 빌드")
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "SDL 테스트 라이브러리 빌드")
    set(SDL_TESTS OFF CACHE BOOL "SDL 테스트 빌드")
    add_subdirectory("${SDL_DIR}" SDL EXCLUDE_FROM_ALL)
    target_sources(catjump PRIVATE src/platform_windows.c)
    target_link_libraries(catjump PRIVATE SDL3::SDL3-static)
    configure_file("${SDL_DIR}/LICENSE.txt" "SDL-LICENSE.txt" COPYONLY)
elseif(NNIX_PI)
    # 라즈베리 파이 네이티브(nnix-on-pi): 같은 nnix 플랫폼 코드를 파이의 musl과 nnix-on-pi 런타임으로 빌드한다.
    # MMIX 시작 코드·nnix libc·링크 스크립트·실행 파일 변환은 쓰지 않는다
    target_sources(catjump PRIVATE src/platform_nnix.c)
    set_target_properties(catjump PROPERTIES SUFFIX .app)
    target_link_libraries(catjump PRIVATE nnix_pi)
else()
    set(LIBC_DIR ${NNIX_DIR}/libc)
    set(REGISTER_STARTUP ${LIBC_DIR}/crtn.s)
    if(NOT EXISTS "${REGISTER_STARTUP}")
        set(REGISTER_STARTUP ${ARC_DIR}/apps/2048/src/crtn.s)
    endif()
    target_sources(catjump PRIVATE
        src/platform_nnix.c
        ${LIBC_DIR}/crt0.s ${REGISTER_STARTUP} ${LIBC_DIR}/args.c
        ${LIBC_DIR}/stdlib.c ${LIBC_DIR}/string.c ${LIBC_DIR}/stdio.c ${LIBC_DIR}/_print.c
    )
    set_target_properties(catjump PROPERTIES SUFFIX .elf)
    set_property(TARGET catjump APPEND PROPERTY LINK_DEPENDS ${NNIX_DIR}/link.ld)
    target_include_directories(catjump PRIVATE ${LIBC_DIR})
    target_compile_definitions(catjump PRIVATE CATJUMP_NNIX)
    target_compile_options(catjump PRIVATE -ffreestanding -fomit-frame-pointer -fno-jump-tables)
    target_link_options(catjump PRIVATE -nostdlib -T ${NNIX_DIR}/link.ld)
    target_link_libraries(catjump PRIVATE nnix_kernel)

    set(APP_FILE ${CMAKE_CURRENT_BINARY_DIR}/catjump.app)
    add_custom_command(TARGET catjump POST_BUILD
        BYPRODUCTS ${APP_FILE}
        COMMAND Python3::Interpreter ${ARC_DIR}/tools/mkexe.py $<TARGET_FILE:catjump> ${APP_FILE}
        VERBATIM
    )
endif()

set(NOTICE ${CMAKE_CURRENT_BINARY_DIR}/catjump.NOTICE)
add_custom_command(
    OUTPUT ${NOTICE}
    COMMAND Python3::Interpreter ${ARC_DIR}/tools/gen_license_notice.py ${CMAKE_CURRENT_SOURCE_DIR}/notice-map.json ${NOTICE}
    DEPENDS ${ARC_DIR}/tools/gen_license_notice.py notice-map.json Chromium-LICENSE.txt
        ${ARC_DIR}/apps/doom/PureDOOM/licenses/Unifont-OFL.txt
    VERBATIM
)
add_custom_target(catjump_notice DEPENDS ${NOTICE})
add_dependencies(catjump catjump_notice)
