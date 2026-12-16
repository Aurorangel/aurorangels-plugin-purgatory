#pragma once

// eclipsesky.ini, read at start and written back when the menu changes something.

namespace es::settings
{
    struct Values
    {
        bool  force_order{ true };
        bool  dim{ true };
        float dim_strength{ 0.9f };
        bool  log_live{ false };

        float sun_radius{ 2.2f };  // degrees, fallback until the real size is read
        float masser_radius{ 3.0f };
        float secunda_radius{ 1.8f };
        float sun_disc{ 1.0f };
        float moon_disc{ 1.0f };
        float masser_lateral{ 4.5f };
        float secunda_lateral{ 5.5f };
        float moon_horizon{ 0.0f };

        int days{ 365 };
    };

    Values& get();
    void    load();
    void    save();
}
