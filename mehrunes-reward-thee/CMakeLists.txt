# mehrunes reward thee (skse).
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(mehrunesrewardthee VERSION 1.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/settings.cpp
    src/save_data.cpp
    src/daedric_voices.cpp
    src/razor.cpp
    src/menu.cpp
)
