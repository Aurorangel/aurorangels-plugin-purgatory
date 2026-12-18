# dismiss summons (skse): a spell that dismisses every summon and reanimated body, no target needed.
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(dismisssummons VERSION 1.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/dismiss.cpp
    src/spell.cpp
    src/settings.cpp
    src/menu.cpp
)
