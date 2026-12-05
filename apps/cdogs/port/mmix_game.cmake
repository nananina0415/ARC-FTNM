set(CDOGS_PORT_DIR "${CMAKE_CURRENT_LIST_DIR}")
include("${CDOGS_PORT_DIR}/controls.cmake")
get_filename_component(CDOGS_ARC_DIR "${CDOGS_PORT_DIR}/../../.." ABSOLUTE)
set(CDOGS_NNIX_DIR "${CDOGS_ARC_DIR}/nnix-os")
enable_language(ASM)
add_compile_options($<$<COMPILE_LANGUAGE:C>:-mno-base-addresses> $<$<COMPILE_LANGUAGE:C>:-fno-jump-tables>)
set(CMAKE_POSITION_INDEPENDENT_CODE OFF)
# Newlib에 없는 dirent.h(nnix_posix.c가 구현한다)
include_directories("${CDOGS_PORT_DIR}/posix")

set(SDL_ATOMIC OFF CACHE BOOL "" FORCE)
set(SDL_GCC_ATOMICS OFF CACHE BOOL "" FORCE)
set(HAVE_GCC_ATOMICS FALSE CACHE INTERNAL "")
set(HAVE_GCC_SYNC_LOCK_TEST_AND_SET FALSE CACHE INTERNAL "")
include("${CDOGS_PORT_DIR}/nnix_sdl_deps.cmake")
target_link_libraries(xmp_lite_static INTERFACE "-Wl,--start-group,-lc,-lm,-lgcc,-lnosys,--end-group")

function(cdogs_add_app)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(libc "${CDOGS_NNIX_DIR}/libc")
    set(linker_script "${CDOGS_NNIX_DIR}/link.ld")
    add_library(cdogs_startup OBJECT "${libc}/crt0.s" "${libc}/crtn.s" "${libc}/args.c")
    target_include_directories(cdogs_startup PRIVATE "${libc}" "${CDOGS_NNIX_DIR}/kernel")
    target_compile_options(cdogs_startup PRIVATE -ffreestanding -fomit-frame-pointer -fno-jump-tables)
    target_sources(cdogs-sdl PRIVATE "${CDOGS_PORT_DIR}/nnix_posix.c" $<TARGET_OBJECTS:cdogs_startup>)
    set_target_properties(cdogs-sdl PROPERTIES SUFFIX .elf LINK_DEPENDS "${linker_script}")
    target_link_options(cdogs-sdl PRIVATE -nostdlib -T "${linker_script}" -Wl,--wrap=main
        "-Wl,-Map,${CMAKE_BINARY_DIR}/cdogs.map")
    target_link_libraries(cdogs-sdl cdogs_nnix)

    set(app "${CMAKE_BINARY_DIR}/cdogs.app")
    set(mkexe "${CDOGS_ARC_DIR}/tools/mkexe.py")
    add_custom_command(OUTPUT "${app}"
        COMMAND Python3::Interpreter "${mkexe}" "$<TARGET_FILE:cdogs-sdl>" "${app}"
        DEPENDS cdogs-sdl "${mkexe}" VERBATIM)
    add_custom_target(cdogs_app DEPENDS "${app}")
endfunction()

cmake_language(DEFER CALL cdogs_add_app)
