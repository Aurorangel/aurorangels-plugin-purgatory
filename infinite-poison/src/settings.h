#pragma once

// settings stored in Data/SKSE/Plugins/infinitepoison.ini.
// keys are directx scan codes; 0 means empty (unbound).

namespace infinitepoison::settings
{
    // reads the ini. missing keys use the defaults (left ctrl + up arrow, as in version 1).
    void load();

    // key that cleans the poison. 0 = no hotkey: cleaning only from the menu button.
    std::uint32_t get_clear_key();
    void          set_clear_key(std::uint32_t a_key);

    // key held together with the clear key. 0 = no modifier: the clear key works alone.
    std::uint32_t get_modifier_key();
    void          set_modifier_key(std::uint32_t a_key);

    // writes every setting to the ini. the menu calls it after each change (auto save).
    void save();
}
