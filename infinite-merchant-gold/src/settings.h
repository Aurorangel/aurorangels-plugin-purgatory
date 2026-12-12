#pragma once

// settings stored in Data/SKSE/Plugins/infinitemerchantgold.ini.

namespace infinitemerchantgold::settings
{
    // the game stops paying the player when a merchant has more than ~30000 gold
    // (vanilla bug), so the target never goes above this.
    inline constexpr std::int32_t gold_min = 1000;
    inline constexpr std::int32_t gold_max = 30000;

    void load();
    void save();

    bool enabled();
    void set_enabled(bool a_on);

    std::int32_t gold();
    void         set_gold(std::int32_t a_gold);  // clamped to gold_min..gold_max

    bool show_infinite();
    void set_show_infinite(bool a_on);

    bool all_merchants();
    void set_all_merchants(bool a_on);
}
