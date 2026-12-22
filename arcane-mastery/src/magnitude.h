#pragma once

namespace am::magnitude
{
    // root perk: +25% per rank, up to +100%.
    float root_bonus();
    // bonus for bound weapon damage: root + 1% per tree level (no cap).
    float bound_weapon_bonus();
    // multiplier of the magnitude of one spell/enchantment effect, from the perks the player owns.
    // 1.0 = untouched. level capped effects (calm, fear, frenzy, command, turn undead) scale their cap.
    float factor(const RE::MagicItem* a_item, const RE::EffectSetting* a_base);
    // duration multiplier of alteration paralysis (alteration level perk).
    float paralysis_duration_mult();
    // true for a fire damage effect while the elemental perk is owned (halts regen), with the seconds.
    float fire_halt_seconds(const RE::EffectSetting* a_base);
}
