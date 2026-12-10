#pragma once

// decides which enchantments the player should learn. runs on the game's main thread only.

namespace learnallenchants::scanner
{
    // scans every enchantment, weapon, armor (and leveled list, in strict mode) and returns the
    // form ids to learn: one per group, the strongest version, skipping groups already known.
    //
    // a_report = true: writes one [report] line per enchantment to the log and returns an empty
    // list (nothing is learned).
    std::vector<RE::FormID> scan(bool a_report, bool a_strict);
}
