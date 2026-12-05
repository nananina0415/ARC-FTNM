function(cdogs_port_controls)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(port_dir "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    get_target_property(source_dir cdogs-sdl SOURCE_DIR)
    get_target_property(binary_dir cdogs-sdl BINARY_DIR)
    set(patched_dir "${binary_dir}/port-controls")
    set(game_files
        ammo_menu.c briefing_screens.c game.c game_loop.c hiscores.c menu.c
        pause_menu.c player_select_menus.c prep.c prep_equip.c util_menu.c
        weapon_menu.c)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${port_dir}/prepare_controls.py" "${port_dir}/controls.patch"
        "${source_dir}/cdogs/camera.c")
    foreach(file IN LISTS game_files)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source_dir}/${file}")
    endforeach()

    execute_process(
        COMMAND "${Python3_EXECUTABLE}" "${port_dir}/prepare_controls.py"
            "${source_dir}" "${patched_dir}" ${game_files} cdogs/camera.c
        COMMAND_ERROR_IS_FATAL ANY)

    get_target_property(sources cdogs-sdl SOURCES)
    foreach(file IN LISTS game_files)
        if(NOT file IN_LIST sources)
            message(FATAL_ERROR "Cannot find ${file} in the C-Dogs game target")
        endif()
        list(REMOVE_ITEM sources "${file}")
        list(APPEND sources "${patched_dir}/${file}")
    endforeach()
    set_property(TARGET cdogs-sdl PROPERTY SOURCES "${sources}")
    target_sources(cdogs-sdl PRIVATE "${port_dir}/controls.c")
    target_compile_definitions(cdogs-sdl PRIVATE CDOGS_SINGLE_LOCAL_PLAYER)
    target_include_directories(cdogs-sdl PRIVATE "${port_dir}")

    get_target_property(library_sources cdogs SOURCES)
    if(NOT "camera.c" IN_LIST library_sources)
        message(FATAL_ERROR "Cannot find camera.c in the C-Dogs library target")
    endif()
    list(REMOVE_ITEM library_sources camera.c)
    list(APPEND library_sources "${patched_dir}/cdogs/camera.c")
    set_property(TARGET cdogs PROPERTY SOURCES "${library_sources}")
    target_include_directories(cdogs PRIVATE "${source_dir}/cdogs")
endfunction()

cmake_language(DEFER CALL cdogs_port_controls)
