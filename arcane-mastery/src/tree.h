#pragma once

namespace am::tree
{
    constexpr auto esp_name = "arcanemastery.esp"sv;
    constexpr auto skill_id = "arcanemastery";

    // true if the player owns the perk (local form id inside arcanemastery.esp).
    bool has_perk(std::uint32_t a_local_id);

    // highest owned rank of a 3 rank perk: 0 (none) to 3. ids are the three rank perks.
    int rank3(std::uint32_t a_1, std::uint32_t a_2, std::uint32_t a_3);

    // tree level = whole part of the average of the 5 vanilla magic school skills.
    // the fraction becomes the xp bar. runs from the update loop, not every frame.
    void sync_level();

    // forget the last level sent, so the next sync sets it again (call on every game load).
    void reset();

    // current tree level (whole), used by the 1%-per-level perk.
    int level();
}
