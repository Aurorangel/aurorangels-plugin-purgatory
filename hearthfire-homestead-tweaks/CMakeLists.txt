# hearthfire homestead tweaks (skse): planter grow times, planter messages and a fish
# hatchery that breeds. built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(hearthfirehomesteadtweaks VERSION 1.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/scripts.cpp
    src/planters.cpp
    src/hatchery.cpp
    src/refresh.cpp
    src/save_data.cpp
    src/settings.cpp
    src/menu.cpp
)
