#pragma once

// fish hatchery that breeds.
//
// the vanilla hatchery does not breed anything: it takes one fish of each kind and, once
// a day, shows one fish of that kind swimming in the water. this mod keeps that and adds:
//  - every "breed time" (whole in-game hours), each fish in the hatchery breeds one more of its kind.
//  - each time a fish breeds there is a chance it also leaves roe (its own roe if the
//    game has one with its name, like "<fish> roe"; otherwise salmon roe).
//  - the young fish and roe wait in the hatchery, up to "max fish" of each kind, and
//    are given to you when you use the hatchery.
// the count is kept in the skse co-save, per hatchery.

namespace hht::hatchery
{
    // a hatchery reference was loaded: sets its vanilla spawn time to the breed time.
    void apply(RE::TESObjectREFR* a_ref);

    // finds the roe items. call on kDataLoaded.
    void init();

    // starts listening to activations (using the hatchery). call on kDataLoaded.
    void register_events();

    // what is waiting in every hatchery, for the menu.
    struct summary
    {
        int hatcheries{ 0 };
        int items{ 0 };  // fish and roe waiting to be collected
    };
    summary waiting();

    // co-save.
    void save(SKSE::SerializationInterface* a_intfc);
    void load(SKSE::SerializationInterface* a_intfc, std::uint32_t a_version, std::uint32_t a_length);
    void revert();
}
