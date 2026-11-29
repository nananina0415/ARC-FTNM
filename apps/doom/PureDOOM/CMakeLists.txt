cmake_minimum_required(VERSION 3.15)

project(PureDOOM)

option(PUREDOOM_BUILD_SDL_EXAMPLE "" OFF)
option(PUREDOOM_BUILD_TESTS "" OFF)
option(DOOM_USE_VGA_SIZE "SDL 예제에서 VGA 출력과 Unifont 사용" ON)
option(DOOM_SCOREBOARD "SDL 예제에서 스코어보드 사용" OFF)
set(DOOM_LANGUAGES "english" CACHE STRING "쉼표로 나눈 둠 언어 목록 또는 all")

if (PUREDOOM_BUILD_SDL_EXAMPLE)
    add_subdirectory(examples/SDL)
endif()
if (PUREDOOM_BUILD_TESTS)
    enable_testing()
    add_subdirectory(examples/Tests)
endif()

if(TARGET pd_sdl_example AND NOT PUREDOOM_EXTERNAL_HEADER)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(language_build_dir "${CMAKE_CURRENT_BINARY_DIR}/languages")
    set(language_selection "${language_build_dir}/selection.txt")
    file(GENERATE OUTPUT "${language_selection}" CONTENT "${DOOM_LANGUAGES}\n")
    file(GLOB engine_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/DOOM/*.[ch]")
    set(language_generator "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_languages.py")
    if(DOOM_USE_SINGLE_HEADER)
        set(language_header "${language_build_dir}/PureDOOM.h")
        set(header_generator "${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_single_header.py")
        set(header_args --output "${language_header}")
    else()
        set(language_header "${language_build_dir}/doom_language_data.h")
        set(header_generator "${language_generator}")
        set(header_args "${language_header}")
        target_compile_definitions(pd_sdl_example PRIVATE DOOM_CONFIGURED_LANGUAGES)
    endif()
    add_custom_command(
        OUTPUT "${language_header}"
        COMMAND "${Python3_EXECUTABLE}" "${header_generator}" ${header_args} --languages "${DOOM_LANGUAGES}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/tools"
        DEPENDS "${header_generator}" "${language_generator}" "${language_selection}" ${engine_sources}
        VERBATIM
    )
    add_custom_target(puredoom_language_header DEPENDS "${language_header}")
    add_dependencies(pd_sdl_example puredoom_language_header)
    target_include_directories(pd_sdl_example BEFORE PRIVATE "${language_build_dir}")
    if(DOOM_SCOREBOARD)
        target_compile_definitions(pd_sdl_example PRIVATE DOOM_SCOREBOARD)
    endif()
    if(DOOM_USE_VGA_SIZE OR NOT DOOM_LANGUAGES STREQUAL "english")
        target_compile_definitions(pd_sdl_example PRIVATE DOOM_USE_VGA_SIZE)
    endif()
endif()
