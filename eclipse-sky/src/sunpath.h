#pragma once

// how far the sun's path leans from the equator path (the vanilla one: straight overhead).
// community shaders' sky sync can change it (alternate sun path). when it is on, its settings
// are read; when it is off or not installed, the sun passes overhead (tilt 0).

namespace es::sunpath
{
    // what community shaders' sky sync file says (the saved preset: the in-game toggles are not
    // in this file until they are saved).
    // alternate = sky sync moves the sun on its own great circle. angle = its sun angle (degrees):
    // the sun direction is (cos p, -sin p * cos(angle), sin p * sin(angle)), p = 0 at sunrise,
    // 180 at sunset. 55 = southern path (leans 35 south), 125 = northern (35 north), 95 = vanilla (5 north),
    // custom = 90 + CustomAngle.
    struct Result
    {
        bool        alternate{ false };
        double      angle{ 95.0 };
        std::string text{ "not on (vanilla sun)" };
    };

    Result read();

    // the sizes of the sun and the moons set by community shaders' physical sky (sunDiskRad,
    // masserDiskRad, secundaDiskRad, in radians in its file). 0 = not set: use the game's settings.
    struct Sizes
    {
        double      sun{ 0.0 };  // radius, degrees
        double      masser{ 0.0 };
        double      secunda{ 0.0 };
        std::string text{ "game settings" };
    };
    Sizes read_sizes();
}
