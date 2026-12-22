#pragma once

// global settings (shared by every save).
// stored in Data/SKSE/Plugins/automaticperkunlocking.ini.
// same options as the original mcm: 18 toggles and the perk points slider.

namespace apu::settings
{
    // reads the ini. missing keys use the original mod's defaults
    // (every tree enabled, perk points = 1).
    void load();

    // is tree number a_index (skill_trees order) enabled?
    bool is_skill_enabled(std::size_t a_index);
    void set_skill_enabled(std::size_t a_index, bool a_enabled);  // also writes the ini

    // -1 = normal perk points (feature off). 0 = disabled (always 0 points). 1 = infinite perk points (always 1).
    int  get_perk_points();
    void set_perk_points(int a_value);  // also writes the ini
}
