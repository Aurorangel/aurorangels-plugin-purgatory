# learn all enchants (skse): the player learns every weapon/armor enchantment that real items carry,
# one per type (the strongest version), in small steps started from the menu.
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(learnallenchants VERSION 2.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/settings.cpp
    src/blocklist.cpp
    src/scanner.cpp
    src/unlocker.cpp
    src/menu.cpp
)
