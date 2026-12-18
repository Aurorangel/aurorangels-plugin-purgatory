#pragma once

// the spell. there is no .esp: the spell and its magic effect are created in memory every
// time the game starts, and given to the player on new game / every load.
//
// a created spell gets a new form id each session, so the game cannot remember favorites and
// hotkeys by itself. the mod saves them in its own skse cosave and puts them back on load.

namespace dismisssummons::spell
{
    // creates the spell and its effect. call on kDataLoaded.
    void create();

    // starts listening for the player casting the spell. call on kDataLoaded.
    void listen();

    // registers the cosave callbacks (favorite / hotkey). call right after SKSE::Init.
    void register_cosave();

    // gives (or takes away) the spell according to the settings and restores favorite/hotkey.
    // call on kNewGame and kPostLoadGame.
    void sync_player();

    // applies the magicka cost from the settings to the spell (works right away).
    void apply_cost();
}
