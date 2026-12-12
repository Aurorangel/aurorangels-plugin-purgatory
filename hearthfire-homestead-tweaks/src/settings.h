#pragma once

// settings stored in Data/SKSE/Plugins/hearthfirehomesteadtweaks.ini.
//
// times are whole in-game hours, at least 1 (the planter and hatchery scripts count in
// days: hours_to_days() converts).

namespace hht::settings
{
    inline constexpr int hours_min = 1;
    inline constexpr int hours_max = 720;  // 30 days
    inline constexpr int maxfish_min = 1;
    inline constexpr int maxfish_max = 100;

    constexpr float hours_to_days(int a_hours) { return static_cast<float>(a_hours) / 24.0f; }

    void load();
    void save();

    // planters
    int  grow_hours();
    void set_grow_hours(int a_hours);
    int  regrow_hours();
    void set_regrow_hours(int a_hours);
    bool notifications();
    void set_notifications(bool a_on);
    bool close_inventory();
    void set_close_inventory(bool a_on);

    // fish hatchery
    bool hatchery_enabled();
    void set_hatchery_enabled(bool a_on);
    int  breed_hours();
    void set_breed_hours(int a_hours);
    int  max_fish();
    void set_max_fish(int a_count);
    bool roe();
    void set_roe(bool a_on);
    int  roe_chance();  // 0 to 100
    void set_roe_chance(int a_percent);
}
