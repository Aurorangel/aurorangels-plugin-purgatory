#pragma once

// planters (hearthfire and creation club farming) and the hatchery's own messages.
//
// how a planter is built in the game: the soil you see (an activator with
// BYOHPlanterSoilScript / ccVSVSSE004_PlanterSoilScript) is linked to an invisible actor,
// the "container", that holds the seed and runs the planter script (growDays, resetDays,
// GrowPlantedItem). hearthfire keeps every container in a storage cell that never loads,
// so the plugin always reaches the container through the soil's linked reference.
//
// what it changes, without replacing any script:
//  - grow / regrow time: the container script has the properties growDays and resetDays
//    (vanilla 1 and 3 days). the plugin writes the ini values (in hours) into them every
//    time the soil loads, right before the soil asks its container to check them.
//  - notifications: the planter messages are message boxes because of one flag in the
//    message form. the plugin turns that flag off (and back on) at runtime, so the same
//    messages show in the corner of the screen.
//  - close inventory: when you put an item in a planter, the planter screen is closed.

namespace hht::planters
{
    // checks one reference: a planter soil, a planter / hatchery container or a hatchery.
    // called when a cell loads (for each of its references) and after loading a save.
    void apply(RE::TESObjectREFR* a_ref);

    // a planter or hatchery container (an actor). a_anchor is the reference that loads
    // with the house (the soil) and is used to update the planter while you are near it;
    // nullptr = nothing to update (the hatchery container: the hatchery does that).
    void apply_container(RE::TESObjectREFR* a_container, RE::TESObjectREFR* a_anchor);

    // applies the settings again to everything loaded (after a change in the menu).
    void apply_all();

    // after loading a save: forgets the old list of loaded planters and checks again.
    void reload_all();

    // starts listening to cell load and inventory events. call on kDataLoaded.
    void register_events();
}
