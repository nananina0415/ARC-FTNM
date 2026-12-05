# nnix-on-pi: 메뉴(nnix.os)와 앱을 라즈베리 파이(aarch64 Linux, musl)용으로 빌드한다. build.sh가 런타임을 먼저 빌드하고 부른다.
# 저장소의 build/nnix-on-pi/cmake/out/에 SD 카드에 둘 NNIX와 앱을 모은다.
cmake_minimum_required(VERSION 3.15)
project(nnix_on_pi C)

get_filename_component(ARC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(NNIX_DIR "${ARC_DIR}/nnix-os")
set(OUT_DIR "${CMAKE_BINARY_DIR}/out")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${OUT_DIR}")
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# 런타임 타깃 nnix_pi
include(cmake/nnix_pi.cmake)

# 메뉴: nnix-os/src/main.c를 그대로 빌드한다(FatFs·kernel_exec_app·드라이버 함수는 런타임이 제공한다). 타이틀만 파이용으로 바꾼다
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
target_compile_definitions(nnix_menu PRIVATE "TITLE_STR=\"NNIX on PI\"" "TITLE_COLOR=0xB3,0x88,0xFF")
target_link_libraries(nnix_menu PRIVATE nnix_pi)

# 둠 언어: 한국어를 기본으로 영어를 함께 넣는다(설정 → 언어에서 바꾼다). 바꾸려면 NNIX_PI_DOOM_LANGUAGES를 지정한다
set(NNIX_PI_DOOM_LANGUAGES "korean,english" CACHE STRING "파이 빌드 둠 언어 목록(첫 언어가 기본)")
set(DOOM_LANGUAGES "${NNIX_PI_DOOM_LANGUAGES}" CACHE STRING "쉼표로 나눈 둠 언어 목록 또는 all" FORCE)

# 앱: 각 앱 CMakeLists의 NNIX_PI 갈래
foreach(app 2048 catjump tetris rogue haikyu doom)
    add_subdirectory("${ARC_DIR}/apps/${app}" apps/${app})
endforeach()
