#pragma once

// global settings (shared by every save).
// stored in Data/SKSE/Plugins/mehrunesrewardthee.ini.
// these replace the three globals of the original .esp (chance, ceiling, increase).
// every value is a percentage from 0 to 100, with no extra limit.

namespace mrt::settings
{
    // reads the ini. missing keys use the original mod's defaults
    // (starting chance 1, ceiling 10, increase 0.1, dagon voice on).
    void load();

    // chance (in %) given to a new game, and the value used by the debug reset.
    // the original SGMehrunesProcChanceGlob started at 1.0.
    float get_starting_chance();
    void  set_starting_chance(float a_value);

    // the current chance stops rising at this value (SGMehrunesProcCeilingGlob).
    float get_ceiling();
    void  set_ceiling(float a_value);

    // added to the current chance after each instant kill (SGMehrunesProcAddGlob).
    float get_increase();
    void  set_increase(float a_value);

    // daedric voices only: does dagon speak after an instant kill?
    bool is_dagon_voice_enabled();
    void set_dagon_voice_enabled(bool a_value);

    // writes every setting to the ini. the setters above only change the value in memory,
    // so the menu calls this once the player lets go of a slider (not on every frame).
    void save();

    // keeps a percentage inside 0-100 (also turns nan into 0).
    float clamp_percent(float a_value);
}
