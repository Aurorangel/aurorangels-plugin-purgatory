# eclipse sky (skse): real solar eclipses. masser and secunda are put in front of the sun when
# their paths cross (checked live in the sky and predicted ahead), the daylight dims with the
# coverage, and a forecast file is exported for the calendar wait menu to read.
# built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(eclipsesky VERSION 0.1.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/settings.cpp
    src/predict.cpp
    src/sunpath.cpp
    src/sky.cpp
    src/menu.cpp
)
