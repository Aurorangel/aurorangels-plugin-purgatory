#pragma once

// masser and secunda, read from moon mod (powerofthree, nexus se 73336). moon mod sets the
// moons' real phase cycle and path in the sky; we use its own numbers (po3_MoonMod.ini) so
// the calendar shows the same moons you see in the sky.
//
// phase: moon mod changes phase every iPhaseLengthInDays, going through its sPhasePath list:
//        phase = floor(GameDaysPassed) % (phase count * length) / length
// sky:   moon mod turns each moon around the sky with
//        angle = fraction((GameDaysPassed + fDaysOffset) * fSpeed * 4) * 360

namespace cwm::moons
{
    enum class Phase : std::uint8_t
    {
        kNew,
        kWaxingCrescent,
        kFirstQuarter,
        kWaxingGibbous,
        kFull,
        kWaningGibbous,
        kThirdQuarter,
        kWaningCrescent
    };

    struct Moon
    {
        Phase phase{ Phase::kFull };
        bool  visible{ true };  // above the horizon at some point of the night
        std::string sky;          // when it is up that night, e.g. "20:10 - 04:30", "up all night"
    };

    struct Night
    {
        bool valid{ false };  // false before the game's first day or without moon mod
        Moon masser;
        Moon secunda;
        bool alignment{ false };  // both moons in the same phase
    };

    void load();             // reads po3_MoonMod.ini. call on kDataLoaded
    bool moon_mod_loaded();  // po3_MoonMod.dll is running

    // the moons on the night of a calendar day (date::to_index): from the "night starts" hour of
    // that day to the "night ends" hour of the next morning (settings, default 18:00 to 06:00).
    Night night(int a_day);

    const char* phase_name(Phase a_phase);  // "first quarter" (a quarter lit)
    const char* phase_hint(Phase a_phase);  // "half lit, growing"
    float       lit_fraction(Phase a_phase);  // 0 new, 0.25 first / last quarter, 0.5 half moon, 0.75 three quarters, 1 full
    bool        waxing(Phase a_phase);        // growing (lit on the right)
}
