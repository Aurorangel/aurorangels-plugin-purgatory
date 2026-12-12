# infinite merchant gold (skse): merchants you invested in never run out of gold.
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(infinitemerchantgold VERSION 1.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/gold.cpp
    src/barter_ui.cpp
    src/settings.cpp
    src/menu.cpp
)
