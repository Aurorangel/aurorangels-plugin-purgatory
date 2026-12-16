#pragma once

// the live part: hooks the moons' update, keeps the sun / masser / secunda in the right drawing
// order, measures how much of the sun a moon covers right now and dims the daylight with it.

namespace es::sky
{
    struct Live
    {
        float sun_radius{ 0.0f };  // degrees
        float masser_distance{ 0.0f };  // degrees between the centres
        float secunda_distance{ 0.0f };
        float cover{ 0.0f };  // 0 to 1 of the sun hidden right now
        bool  valid{ false };
    };

    void install();  // call on kDataLoaded
    bool moon_mod_loaded();
    bool community_shaders_loaded();
    Live live();
}
