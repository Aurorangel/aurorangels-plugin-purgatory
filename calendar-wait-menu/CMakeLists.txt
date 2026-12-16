# calendar wait menu (skse): the wait (T) and sleep (bed) menus become a calendar with a
# clock. wait some hours or until a date and time, keep notes, reminders and alarms per day,
# see the moons (moon mod), lore events and missives delivery deadlines. built from the repo root together with the other mods.

cmake_minimum_required(VERSION 3.24)
project(calendarwaitmenu VERSION 1.0.0 LANGUAGES CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/skse_mod.cmake")

add_skse_mod(${PROJECT_NAME} SOURCES
    src/main.cpp
    src/date.cpp
    src/notes.cpp
    src/events.cpp
    src/eclipse.cpp
    src/moons.cpp
    src/missives.cpp
    src/waiter.cpp
    src/window.cpp
    src/hook.cpp
    src/settings.cpp
    src/menu.cpp
)
