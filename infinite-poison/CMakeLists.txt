# infinite poison (skse): poison on the player's weapon is never used up; hotkey and menu button to clean it.
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(infinitepoison VERSION 2.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/poison.cpp
    src/settings.cpp
    src/hotkey.cpp
    src/menu.cpp
)
