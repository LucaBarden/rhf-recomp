set(RHF_GENERATED "${CMAKE_SOURCE_DIR}/build/rhf/generated")

file(GLOB RHF_DSP_SOURCES CONFIGURE_DEPENDS "${RHF_GENERATED}/dsp/*.cpp")
if(RHF_DSP_SOURCES)
    target_sources(wp_engine PRIVATE ${RHF_DSP_SOURCES})
    set_source_files_properties(${RHF_DSP_SOURCES} PROPERTIES COMPILE_OPTIONS -O2)
else()
    target_sources(wp_engine PRIVATE "${CMAKE_SOURCE_DIR}/engine/src/audio/no_dsp_code.cpp")
endif()

file(GLOB RHF_DOL_SOURCES CONFIGURE_DEPENDS "${RHF_GENERATED}/dol/*.cpp")
if(NOT RHF_DOL_SOURCES)
    message(STATUS "No generated code in ${RHF_GENERATED}/dol: run recompiler/recomp.py with WP_GAME=rhf to build the game")
    return()
endif()

# Rhythm Heaven Fever has no REL modules.
add_library(rhf_code STATIC game.cpp ${RHF_DOL_SOURCES} "${CMAKE_SOURCE_DIR}/engine/src/core/no_modules.cpp")
target_compile_definitions(rhf_code PRIVATE WP_DISCORD_APP_ID="${WP_DISCORD_APP_ID}")
set_source_files_properties(${RHF_DOL_SOURCES} PROPERTIES COMPILE_OPTIONS "${WP_CODE_OPT}")
target_include_directories(rhf_code PUBLIC "${RHF_GENERATED}/dol")
target_link_libraries(rhf_code PUBLIC wp_engine)
target_compile_options(rhf_code PRIVATE -Wall -Wextra -Wno-unused-label -Wno-unused-parameter -Wno-clobbered ${WP_FP_FLAGS})

add_executable(rhf)
if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/res/rhf.ico")
    set(RHF_RC_OBJECT "${CMAKE_CURRENT_BINARY_DIR}/rhf_rc.o")
    add_custom_command(OUTPUT "${RHF_RC_OBJECT}"
        COMMAND "${CMAKE_RC_COMPILER}" -O coff -i rhf.rc -o "${RHF_RC_OBJECT}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/res"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/res/rhf.rc" "${CMAKE_CURRENT_SOURCE_DIR}/res/rhf.ico"
        VERBATIM)
    target_sources(rhf PRIVATE "${RHF_RC_OBJECT}")
endif()
target_link_libraries(rhf PRIVATE wp_app "$<LINK_GROUP:RESCAN,rhf_code,wp_engine>")
target_compile_options(rhf PRIVATE -Wall -Wextra)
if(WIN32 AND NOT WP_CONSOLE)
    set_target_properties(rhf PROPERTIES WIN32_EXECUTABLE ON)
endif()
if(TARGET SDL3::SDL3)
    add_custom_command(TARGET rhf POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> $<TARGET_FILE_DIR:rhf>)
endif()
