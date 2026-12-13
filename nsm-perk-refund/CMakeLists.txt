# nsm perk refund (skse): right-click a perk in new skill menu to remove it and get the points back.
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(nsmperkrefund VERSION 0.1.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/nsm.cpp
    src/prisma.cpp
    src/refund.cpp
)
