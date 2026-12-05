function(cdogs_mingw_options)
	# MinGW 헤더와 cwolfmap은 PATH_MAX를 각각 정의한다.
	set_source_files_properties(
		"${CMAKE_SOURCE_DIR}/src/cdogs/cwolfmap/audio.c"
		"${CMAKE_SOURCE_DIR}/src/cdogs/cwolfmap/cwolfmap.c"
		"${CMAKE_SOURCE_DIR}/src/cdogs/cwolfmap/vswap.c"
		TARGET_DIRECTORY cwolfmap
		PROPERTIES COMPILE_OPTIONS -Wno-error
	)
	set_source_files_properties(
		"${CMAKE_SOURCE_DIR}/src/cdogs/XGetopt.c"
		TARGET_DIRECTORY cdogs
		PROPERTIES COMPILE_OPTIONS -Wno-error=discarded-qualifiers
	)
endfunction()

include("${CMAKE_CURRENT_LIST_DIR}/port/controls.cmake")

if(MINGW AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
	cmake_language(DEFER CALL cdogs_mingw_options)
endif()
