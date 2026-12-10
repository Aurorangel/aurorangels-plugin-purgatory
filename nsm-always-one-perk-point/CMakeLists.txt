# nsm always one perk point (skse): new skill menu addon that keeps the player at 1 perk point or more.
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(nsmalwaysoneperkpoint VERSION 2.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/nsm.cpp
)
