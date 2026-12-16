#pragma once

// eclipsesky.ini, read at start and written back when the menu changes something.

namespace es::settings
{
    struct Values
    {
        bool  force_order{ true };
        bool  dim{ true };
        bool  log_live{ false };
        bool  show_moons{ true };

        // apparent radius (degrees) at the game's default sizes (fSunBaseSize 425, iMasserSize 90,
        // iSecundaSize 40). the game's own size settings scale these automatically.
        float sun_radius{ 2.2f };
        float masser_radius{ 3.0f };
        float secunda_radius{ 1.35f };
        float sun_disc{ 1.0f };
        float moon_disc{ 1.0f };

        // height of each moon's circle above (+, north) or below (-, south) the overhead line, in degrees.
        // used until it is measured in the sky.
        float masser_tilt{ -10.2f };
        float secunda_tilt{ -25.0f };
        // the sun's path in the forecast. 0 = what the community shaders sky sync file says (the saved
        // preset), 1 = vanilla sun, 2 = southern, 3 = northern, 4 = custom (sun_custom_angle).
        // pick the same one you use in sky sync: the file only changes when you save the preset.
        int   sun_mode{ 0 };
        float sun_custom_angle{ -35.0f };  // sky sync's CustomAngle: + north, - south
        float moon_horizon{ 0.0f };
        bool  cs_sizes{ true };  // use the sizes set in community shaders (physical sky) when on

        int days{ 365 };

        float test_cover{ 0.0f };  // menu test only (not saved): pretend this much of the sun is covered
    };

    Values& get();
    void    load();
    void    save();
}
