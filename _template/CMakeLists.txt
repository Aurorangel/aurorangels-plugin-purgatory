# template for a new skse mod.
# 1. copy this folder and rename the copy (lowercase, words joined by "-", like my-new-mod).
# 2. replace "newmod" below with the dll name (lowercase, no spaces) and list every .cpp file.
# 3. add add_subdirectory(my-new-mod) to the root CMakeLists.txt, then build all.

cmake_minimum_required(VERSION 3.24)
project(newmod VERSION 1.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/menu.cpp
)
