// copyright (c) 2026 aurorangel
// gpl-3.0-or-later. see LICENSE in the repo root.
//
#include "pch.h"

#include "patch.h"
#include "perks.h"
#include "tree.h"

#include <unordered_map>

namespace am::patch
{
    namespace
    {
        // originals, so the values can be put back exactly.
        std::unordered_map<RE::Effect*, std::uint32_t>        g_area;
        std::unordered_map<RE::SpellItem*, float>             g_charge;
        std::unordered_map<RE::TESObjectWEAP*, RE::SOUND_LEVEL> g_weap_sound;
        std::unordered_map<RE::BGSProjectile*, RE::SOUND_LEVEL> g_proj_sound;
        std::unordered_map<RE::EffectSetting*, RE::SOUND_LEVEL> g_fx_sound;

        std::unordered_map<RE::Effect*, std::uint32_t>        g_bound_duration;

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
            // footsteps and other movement noise: the player's own multiplier.
            if (const auto player = RE::PlayerCharacter::GetSingleton()) {
                player->AsActorValueOwner()->SetBaseActorValue(RE::ActorValue::kMovementNoiseMult, a_silent ? 0.0f : 1.0f);
            }
        }
    }

    void update()
    {
        using namespace am::id;
        const int  area = tree::rank3(ill_area_1, ill_area_2, ill_area_3);
        const bool fast = tree::has_perk(capstone);
        const bool silent = tree::has_perk(ill_silent);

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
        g_first = false;
    }
}
