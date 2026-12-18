#pragma once

// the star logic: remembers the soul inside azura's star / the black star and puts it back
// after it is spent.

namespace infinitestars::stars
{
    // finds both stars and every soul gem linked to them (yastm forms). call on kDataLoaded.
    void find_stars();

    // starts listening to inventory and menu events. call on kDataLoaded, after find_stars().
    void register_events();

    // game loading / loaded. a star that is empty when a save loads is left alone.
    void on_pre_load_game();
    void on_game_loaded();

    // asks for a check on the next frame (used after a setting changes in the menu).
    void request_check();

    // same, after a delay (ms). used to wait for another mod to finish moving a star.
    void request_check_in(int a_ms);
}
