# unlimited powers (skse): turns once-a-day powers into powers with no limit.
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(unlimitedpowers VERSION 1.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/powers.cpp
    src/settings.cpp
    src/menu.cpp
)
