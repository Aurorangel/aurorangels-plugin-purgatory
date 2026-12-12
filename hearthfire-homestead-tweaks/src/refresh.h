#pragma once

// makes planters (and the hatchery water fish) update while you are around.
//
// vanilla only checks if a seed has grown when the planter loads (OnCellAttach), so you
// had to leave and come back to see it. the plugin remembers the planters near you and,
// every 10 in-game minutes (and right after you wait or sleep), asks their own script to
// do the same check: GrowPlantedItem() for planters, SpawnFish() for the hatchery. those
// functions only change something when the time has really come.
//
// the planter "containers" (the invisible actors that hold the seed and run the planter
// script) are not in the house: hearthfire keeps all of them in a storage cell that never
// loads (BYOHHouseUtilityCell). only the soil you see loads with the house, and it is
// linked to its container. so each entry has:
//  - anchor: the reference that loads with the house (the soil, or the hatchery itself).
//  - target: the reference whose script function is called (the planter container, or
//    the hatchery itself).

namespace hht::refresh
{
    // watch a_target's a_script.a_function() while a_anchor is loaded.
    void track(RE::TESObjectREFR* a_anchor, RE::TESObjectREFR* a_target, std::string_view a_script,
        std::string_view a_function);

    // the anchor was unloaded.
    void untrack(RE::FormID a_anchor);

    // forget everything (a save is being loaded).
    void clear();

    // starts the timer and listens to the wait / sleep menu. call on kDataLoaded.
    void start();
}
