// copyright (c) 2026 aurorangel
// gpl-3.0-or-later. see LICENSE in the repo root.
//
#include "pch.h"

#include "magnitude.h"
#include "patch.h"
#include "perks.h"
#include "tree.h"

#include <algorithm>
#include <format>
#include <string>
#include <unordered_map>
#include <vector>

namespace am::patch
{
    namespace
    {
        // originals, so the values can be put back exactly.
        std::unordered_map<RE::Effect*, std::uint32_t>        g_area;
        std::unordered_map<RE::SpellItem*, float>             g_charge;
        std::unordered_map<RE::TESObjectWEAP*, RE::SOUND_LEVEL> g_weap_sound;
        std::unordered_map<RE::BGSProjectile*, RE::SOUND_LEVEL> g_proj_sound;
        std::unordered_map<RE::BGSExplosion*, RE::SOUND_LEVEL>  g_expl_sound;
        bool  g_noise_active = false;
        float g_noise_mod = 0.0f;   // temporary modifier added to movement noise while silent
        std::unordered_map<RE::EffectSetting*, RE::SOUND_LEVEL> g_fx_sound;

        std::unordered_map<RE::Effect*, std::uint32_t>        g_bound_duration;

        std::unordered_map<RE::Effect*, float>                g_magnitude;
        std::unordered_map<RE::TESObjectWEAP*, std::uint16_t> g_bound_damage;
        std::vector<std::uint8_t>                             g_signature;

        int  g_area_rank = 0;
        bool g_perm = false;
        bool g_fast = false;
        bool g_silent = false;
        bool g_first = true;

        constexpr float area_mult[] = { 1.0f, 2.0f, 3.0f, 5.0f };

        void apply_area(int a_rank)
        {
            const auto handler = RE::TESDataHandler::GetSingleton();
            for (const auto spell : handler->GetFormArray<RE::SpellItem>()) {
                if (!spell) {
                    continue;
                }
                for (const auto effect : spell->effects) {
                    if (!effect || !effect->baseEffect ||
                        effect->baseEffect->GetMagickSkill() != RE::ActorValue::kIllusion) {
                        continue;
                    }
                    const auto it = g_area.try_emplace(effect, effect->effectItem.area).first;
                    effect->effectItem.area = static_cast<std::uint32_t>(
                        std::lround(static_cast<float>(it->second) * area_mult[a_rank]));
                }
            }
        }

        // unbroken summons: bound weapon spells get a huge duration while the perk is owned, so the
        // spell and the active effects menu show it as practically endless. the effect is held and
        // dispelled on sheath in effects.cpp.
        void apply_bound_duration(bool a_perm)
        {
            const auto handler = RE::TESDataHandler::GetSingleton();
            for (const auto spell : handler->GetFormArray<RE::SpellItem>()) {
                if (!spell) {
                    continue;
                }
                for (const auto effect : spell->effects) {
                    if (!effect || !effect->baseEffect ||
                        effect->baseEffect->GetArchetype() != RE::EffectArchetypes::ArchetypeID::kBoundWeapon) {
                        continue;
                    }
                    const auto it = g_bound_duration.try_emplace(effect, effect->effectItem.duration).first;
                    effect->effectItem.duration = a_perm ? 86400u : it->second;
                }
            }
        }

        // magnitude of every spell and enchantment effect, from the perks. patching the data (instead of
        // scaling while casting) is what makes the spell card show the new numbers.
        void apply_magnitudes()
        {
            const auto handler = RE::TESDataHandler::GetSingleton();
            const auto patch_item = [](RE::MagicItem* a_item) {
                for (const auto effect : a_item->effects) {
                    if (!effect || !effect->baseEffect) {
                        continue;
                    }
                    const auto it = g_magnitude.try_emplace(effect, effect->effectItem.magnitude).first;
                    effect->effectItem.magnitude = it->second * magnitude::factor(a_item, effect->baseEffect);

                }
            };
            for (const auto spell : handler->GetFormArray<RE::SpellItem>()) {
                if (spell) patch_item(spell);
            }
            for (const auto ench : handler->GetFormArray<RE::EnchantmentItem>()) {
                if (ench) patch_item(ench);
            }
        }

        // bound weapons: damage of the weapon form (root + 1% per tree level).
        void apply_bound_weapon_damage()
        {
            const auto  handler = RE::TESDataHandler::GetSingleton();
            const float mult = 1.0f + magnitude::bound_weapon_bonus();
            for (const auto weap : handler->GetFormArray<RE::TESObjectWEAP>()) {
                if (!weap || !weap->IsBound()) {
                    continue;
                }
                const auto it = g_bound_damage.try_emplace(weap, weap->attackDamage).first;
                weap->attackDamage = static_cast<std::uint16_t>(
                    std::min(65535.0f, std::round(static_cast<float>(it->second) * mult)));
            }
        }

        void apply_charge(bool a_fast)
        {
            const auto handler = RE::TESDataHandler::GetSingleton();
            for (const auto spell : handler->GetFormArray<RE::SpellItem>()) {
                if (!spell) {
                    continue;
                }
                const auto it = g_charge.try_emplace(spell, spell->data.chargeTime).first;
                spell->data.chargeTime = a_fast ? it->second * 0.5f : it->second;
            }
        }

        void apply_silence(bool a_silent)
        {
            const auto handler = RE::TESDataHandler::GetSingleton();
            for (const auto weap : handler->GetFormArray<RE::TESObjectWEAP>()) {
                if (weap) {
                    const auto it = g_weap_sound.try_emplace(weap, weap->soundLevel.get()).first;
                    weap->soundLevel = a_silent ? RE::SOUND_LEVEL::kSilent : it->second;
                }
            }
            for (const auto proj : handler->GetFormArray<RE::BGSProjectile>()) {
                if (proj) {
                    const auto it = g_proj_sound.try_emplace(proj, proj->soundLevel).first;
                    proj->soundLevel = a_silent ? RE::SOUND_LEVEL::kSilent : it->second;
                }
            }
            for (const auto fx : handler->GetFormArray<RE::EffectSetting>()) {
                if (fx) {
                    const auto it = g_fx_sound.try_emplace(fx, fx->data.castingSoundLevel).first;
                    fx->data.castingSoundLevel = a_silent ? RE::SOUND_LEVEL::kSilent : it->second;
                }
            }
            for (const auto expl : handler->GetFormArray<RE::BGSExplosion>()) {
                if (expl) {
                    const auto it = g_expl_sound.try_emplace(expl, expl->data.eSoundLevel.get()).first;
                    expl->data.eSoundLevel = a_silent ? RE::SOUND_LEVEL::kSilent : it->second;
                }
            }
        }

        // footsteps and other movement noise: the player's own multiplier. the engine and other mods can
        // change it, so this runs every tick while the perk is owned, and takes back its own modifier after.
        void enforce_movement_noise(bool a_silent)
        {
            const auto player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            const auto owner = player->AsActorValueOwner();
            constexpr auto av = RE::ActorValue::kMovementNoiseMult;
            if (a_silent) {
                if (!g_noise_active) {
                    g_noise_active = true;
                    owner->SetBaseActorValue(av, 0.0f);
                }
                // keep the total at exactly 0, in both directions. the other modifiers (sneak, armor, other
                // mods) change over time, so a fixed correction would drift to a negative value.
                const float current = owner->GetActorValue(av);
                if (std::abs(current) > 0.001f) {
                    owner->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, av, -current);
                    g_noise_mod -= current;
                }
            } else if (g_noise_active) {
                if (g_noise_mod != 0.0f) {
                    owner->ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, av, -g_noise_mod);
                    g_noise_mod = 0.0f;
                }
                owner->SetBaseActorValue(av, 1.0f);
                g_noise_active = false;
            }
        }
    }

    void update()
    {
        using namespace am::id;
        tree::refresh_perks();
        const int  area = tree::rank3(ill_area_1, ill_area_2, ill_area_3);
        const bool fast = tree::has_perk(capstone);
        const bool silent = tree::has_perk(ill_silent);

        // owned perks (and the tree level) as a signature: magnitudes are rebuilt only when it changes.
        std::vector<std::uint8_t> sig;
        sig.reserve(std::size(am::id::all_perks) + 1);
        std::string owned;
        for (const auto perk_id : am::id::all_perks) {
            const bool has = tree::has_perk(perk_id);
            sig.push_back(has ? 1 : 0);
            if (has) owned += std::format(" {:X}", perk_id);
        }
        sig.push_back(static_cast<std::uint8_t>(tree::level() & 0xFF));
        sig.push_back(static_cast<std::uint8_t>((tree::level() >> 8) & 0xFF));
        if (g_first || sig != g_signature) {
            g_signature = sig;
            apply_magnitudes();
            apply_bound_weapon_damage();
            SKSE::log::info("perks owned:{} | tree level {} | movement noise {:.2f}", owned.empty() ? " none" : owned, tree::level(),
                RE::PlayerCharacter::GetSingleton()->AsActorValueOwner()->GetActorValue(RE::ActorValue::kMovementNoiseMult));
        }

        // only touch forms when something changed (or on the first run, to reset a bad state).
        if (g_first || area != g_area_rank) {
            apply_area(area);
            g_area_rank = area;
        }
        const bool perm = tree::has_perk(conj_perm);
        if (g_first || perm != g_perm) {
            apply_bound_duration(perm);
            g_perm = perm;
            SKSE::log::info("unbroken summons {}", perm ? "on" : "off");
        }
        if (g_first || fast != g_fast) {
            apply_charge(fast);
            g_fast = fast;
        }
        if (g_first || silent != g_silent) {
            apply_silence(silent);
            g_silent = silent;
            SKSE::log::info("silence {}", silent ? "on" : "off");
        }
        enforce_movement_noise(g_silent);
        g_first = false;
    }

    void on_load() { g_first = true; }
}
