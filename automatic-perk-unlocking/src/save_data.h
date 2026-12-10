#pragma once

// per-save data, stored in the skse co-save (the .skse file next to the save).
// in the original mod these were papyrus script variables, also stored in the save.

namespace apu::save_data
{
    // registers the co-save callbacks with skse. call once when the plugin loads.
    void register_callbacks();

    // has "initialize" already been clicked in this save?
    bool is_initialized();
    void set_initialized(bool a_value);

    // last seen level of each skill (skill_trees order).
    // a tree is only processed when its skill rose above this value.
    float get_last_level(std::size_t a_index);
    void  set_last_level(std::size_t a_index, float a_level);
}
