#pragma once

// settings menu in skse menu framework.

namespace infinitepoison::menu
{
    // registers the menu. call on kPostLoad (every skse plugin is loaded by then).
    void register_menu();

    // tells the menu whether a game is loaded (the clean button only works in game).
    void set_game_loaded(bool a_loaded);
}
