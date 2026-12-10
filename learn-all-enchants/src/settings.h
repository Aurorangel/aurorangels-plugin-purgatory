#pragma once

// settings stored in Data/SKSE/Plugins/learnallenchants.ini, section [general].

namespace learnallenchants::settings
{
    inline constexpr int min_batch_size = 1;
    inline constexpr int max_batch_size = 100;
    inline constexpr int min_interval_ms = 100;
    inline constexpr int max_interval_ms = 2000;

    // reads the ini. missing or out-of-range values use the defaults (20 per step, 500 ms, strict off).
    void load();

    // enchantments learned per step.
    int  get_batch_size();
    void set_batch_size(int a_value);

    // pause between steps, in milliseconds.
    int  get_interval_ms();
    void set_interval_ms(int a_value);

    // strict mode: only learn enchantments whose carrier item is in a leveled list.
    bool get_strict();
    void set_strict(bool a_value);

    // writes every setting to the ini. the menu calls it after each change (auto save).
    void save();
}
