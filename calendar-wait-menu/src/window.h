#pragma once

// the calendar window (drawn with skse menu framework, so it looks the same with any ui
// theme: vanilla, skyui, edge ui...) and the missives box over the world map.

namespace cwm::window
{
    // creates the window and the hud box. call on kPostLoad. false if skse menu framework is missing.
    bool init();
    bool available();

    void open(bool a_sleeping);  // main thread
    void close();
    bool is_open();

    void set_game_loaded(bool a_loaded);
}
