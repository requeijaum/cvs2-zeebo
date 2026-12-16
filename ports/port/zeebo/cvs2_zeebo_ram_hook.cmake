# Queue Zeebo-only runtime RAM rebasing after the upstream targets exist.
function(cvs2_zeebo_attach_ram_arena)
    if(NOT TARGET dc_game)
        message(FATAL_ERROR "CVS2_DC must define dc_game before the Zeebo RAM hook runs")
    endif()

    set(zeebo_port "${CMAKE_SOURCE_DIR}/port/zeebo")
    target_include_directories(dc_game BEFORE PRIVATE "${zeebo_port}")
    target_compile_options(dc_game PRIVATE
        "SHELL:-include ${zeebo_port}/cvs2_zeebo_ram_brew_prefix.h")

    foreach(platform_target cvs2_lib cvs2_port)
        if(TARGET ${platform_target})
            target_include_directories(${platform_target} BEFORE PRIVATE "${zeebo_port}")
            target_compile_options(${platform_target} PRIVATE
                "SHELL:-include ${zeebo_port}/cvs2_zeebo_ram_brew_prefix.h")
        endif()
    endforeach()

    # gen_host.py sees the arena symbol as unresolved and emits a zero-return
    # function stub. Rename only that generated stub; the final applet provides
    # the real data symbol in its relocatable BSS arena.
    set_source_files_properties("${CMAKE_BINARY_DIR}/gen/dc/host_stubs.c"
        PROPERTIES COMPILE_DEFINITIONS "cvs2z_game_ram=cvs2z_game_ram_stub")
endfunction()

cmake_language(DEFER CALL cvs2_zeebo_attach_ram_arena)
