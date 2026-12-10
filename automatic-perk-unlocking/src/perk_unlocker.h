#pragma once

// core logic of automatic perk unlocking (formerly APU_ManagerScript).

namespace apu::perk_unlocker
{
    // installs the hook on the skills menu (StatsMenu) that locks the perk point count.
    void install_stats_menu_hook();

    // starts listening to the "skill increased" event. call on kDataLoaded.
    void register_events();

    // skse notifications about loading a save / starting a new game.
    void set_game_loaded(bool a_loaded);
    bool is_game_loaded();

    // the menu's "initialize" button. can be called from any thread:
    // the work itself runs on the game's main thread.
    void request_initialize();
    bool is_initialize_pending();
}
