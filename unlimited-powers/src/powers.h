#pragma once

// changes the spell type of powers: "power" (once a day) -> "lesser power" (no limit).
// nothing is saved in the save file: the change is made again every time the game starts,
// and turning it off puts the original type back.

namespace unlimitedpowers::powers
{
    // status of one line of the ini list, shown in the menu.
    enum class status
    {
        changed,          // was once a day, now has no limit
        already_lesser,   // already had no limit
        not_a_power,      // the form is a spell, but not a power
        plugin_missing,   // the plugin is not in the load order
        not_found,        // the plugin is loaded, but the form is not a spell
    };

    struct listed
    {
        std::string name;
        std::string plugin;
        std::string game_name;  // the spell's in-game name, if found
        std::uint32_t local_id{ 0 };
        status        state{ status::not_found };
    };

    // looks up the listed powers and applies the settings. call on kDataLoaded.
    void apply();

    // same as apply(), but runs it on the game's main thread (safe to call from the menu).
    void request_apply();

    // copy of the list for the menu.
    std::vector<listed> snapshot();

    // how many powers have no limit right now because of this mod.
    std::size_t changed_count();
}
