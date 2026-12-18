# shared build setup for every skse mod in this folder.
#
# - commonlibsse-ng is downloaded and compiled once (one static library).
# - add_skse_mod() makes one dll per mod. commonlib is linked statically into each dll,
#   so every mod works on its own: no mod depends on another one.
#
# this file is included by the root CMakeLists.txt and by each mod's CMakeLists.txt.
# include_guard makes sure it only runs once.

include_guard(GLOBAL)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- commonlibsse-ng (downloaded once, built once) ---
if(NOT TARGET CommonLibSSE::CommonLibSSE)
    include(FetchContent)
    set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        CommonLibSSE
        GIT_REPOSITORY https://github.com/alandtse/CommonLibSSE-NG.git
        GIT_TAG v20.0.0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(CommonLibSSE)
endif()
include("${commonlibsse_SOURCE_DIR}/cmake/CommonLibSSE.cmake")

# add_skse_mod(<dll name> SOURCES <files...>)
#
# creates the dll and, after each build, copies it (plus any .ini next to the mod's
# CMakeLists.txt) to dist/<mod folder>/SKSE/Plugins/, ready to zip or install in mo2.
function(add_skse_mod TARGET)
    cmake_parse_arguments(PARSE_ARGV 1 MOD "" "" "SOURCES")

    add_commonlibsse_plugin(${TARGET} AUTHOR "aurorangel" SOURCES ${MOD_SOURCES})

    target_precompile_headers(${TARGET} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/pch.h")
    target_compile_options(${TARGET} PRIVATE /utf-8 /permissive-)
    # the skse menu framework header uses <codecvt>, which is deprecated since c++17.
    target_compile_definitions(${TARGET} PRIVATE _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS)

    # windows.h defines min() and max() macros that break std::min, std::max and
    # std::numeric_limits<...>::max(). NOMINMAX turns them off for every mod.
    target_compile_definitions(${TARGET} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)

    # shared headers (skse menu framework). a copy inside the mod's own src/ wins if it exists.
    target_include_directories(${TARGET} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../shared/include")

    # --- ready-to-install copy in dist/ ---
    get_filename_component(mod_folder "${CMAKE_CURRENT_SOURCE_DIR}" NAME)
    set(plugins_dir "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../dist/${mod_folder}/SKSE/Plugins")
    file(GLOB mod_inis "${CMAKE_CURRENT_SOURCE_DIR}/*.ini")

    add_custom_command(TARGET ${TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${plugins_dir}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${TARGET}>" ${mod_inis} "${plugins_dir}"
        COMMENT "copying ${TARGET} to dist/${mod_folder}"
        VERBATIM)
endfunction()
