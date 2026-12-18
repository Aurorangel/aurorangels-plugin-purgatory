# infinite stars (skse): azura's star and the black star never lose their soul.
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(infinitestars VERSION 2.1.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/compat.cpp
    src/stars.cpp
    src/settings.cpp
    src/menu.cpp
)
