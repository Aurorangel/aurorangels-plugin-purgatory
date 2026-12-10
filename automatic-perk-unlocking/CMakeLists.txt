# automatic perk unlocking (skse).
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(automaticperkunlocking VERSION 2.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/settings.cpp
    src/save_data.cpp
    src/perk_unlocker.cpp
    src/menu.cpp
)
