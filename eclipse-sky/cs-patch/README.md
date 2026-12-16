# physical sky eclipse patch (community shaders, dev branch)

adds "solar eclipses" to the physical sky feature: the sun's light is multiplied by
1 - (area of the sun's disc covered by masser/secunda) using the same directions and disc sizes
physical sky draws with. it dims the sun disc, the sky scattering and the directional light.
it is on by default and has a checkbox in the sun section.

apply it from the root of a community shaders checkout (dev):

    git apply --ignore-whitespace physical-sky-eclipses.patch

the two full files (PhysicalSky.h / PhysicalSky.cpp, from dev on 2026-12-16) are next to the patch
if the patch does not apply because dev moved.
