# arcane mastery (skse): custom nsm perk tree for the magic schools. perks live in a tiny esl, every effect is in the dll.
cmake_minimum_required(VERSION 3.24)
project(arcanemastery VERSION 0.1.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/nsm.cpp
    src/tree.cpp
    src/effects.cpp
    src/magnitude.cpp
    src/patch.cpp
)
