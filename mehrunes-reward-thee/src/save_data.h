#pragma once

// per-save data, stored in the skse co-save (the .skse file next to the save).
// in the original mod the current chance was the SGMehrunesProcChanceGlob global,
// which the game also stored in the save.

namespace mrt::save_data
{
    // registers the co-save callbacks with skse. call once when the plugin loads.
    void register_callbacks();

    // current instant kill chance of this save, in % (0 to 100).
    float get_chance();
    void  set_chance(float a_value);

    // new game: starts with the starting chance from the ini.
    void on_new_game();

    // a save finished loading. if it has no data from this mod yet (first load with it),
    // the chance comes from the original MehrunesRewardThee.esp when it is still loaded,
    // otherwise from the starting chance in the ini.
    void on_game_loaded();

    // debug: makes this save behave as if the mod had just been installed.
    // the chance is set again (imported from MehrunesRewardThee.esp if it is active,
    // otherwise the starting chance), and the ini is read again. runs on the main thread.
    void reset();

    // is a save (or a new game) loaded? the menu only edits the chance when it is.
    bool is_game_loaded();
    void set_game_loaded(bool a_value);
}
