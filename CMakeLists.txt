# all of aurorangel's skse mods in one build.
#
# open this folder in visual studio 2022 (open a local folder) and use build > build all.
# commonlibsse-ng is compiled once and shared by the build; each mod still gets its own
# independent dll (commonlib is linked inside each one).
#
# to add a new mod: copy _template/ to a new folder, rename it, and add one
# add_subdirectory() line below. see _template/CMakeLists.txt.

cmake_minimum_required(VERSION 3.24)
project(aurorangel_skse_mods LANGUAGES CXX)

include(cmake/skse_mod.cmake)

# --- mods (one line per mod) ---
add_subdirectory(automatic-perk-unlocking)
add_subdirectory(mehrunes-reward-thee)
add_subdirectory(infinite-poison)
add_subdirectory(infinite-stars)
add_subdirectory(learn-all-enchants)
add_subdirectory(nsm-always-one-perk-point)
add_subdirectory(unlimited-powers)
add_subdirectory(infinite-merchant-gold)
add_subdirectory(hearthfire-homestead-tweaks)
add_subdirectory(calendar-wait-menu)
add_subdirectory(nsm-perk-refund)
add_subdirectory(eclipse-sky)
add_subdirectory(dismiss-summons)
add_subdirectory(arcane-mastery)
