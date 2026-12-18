// copyright (c) 2026 aurorangel
// gpl-3.0-or-later. see LICENSE in the repo root.
//
#include "pch.h"

#include <algorithm>

#include "nsm.h"
#include "tree.h"

namespace am::tree
{
    namespace
    {
        constexpr RE::ActorValue schools[] = {
            RE::ActorValue::kConjuration, RE::ActorValue::kDestruction, RE::ActorValue::kIllusion,
            RE::ActorValue::kAlteration, RE::ActorValue::kRestoration
        };
        std::atomic_int g_level{ 1 };
    }

    bool has_perk(std::uint32_t a_local_id)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto handler = RE::TESDataHandler::GetSingleton();
        if (!player || !handler) {
            return false;
        }
        const auto perk = handler->LookupForm<RE::BGSPerk>(a_local_id, esp_name);
        return perk && player->HasPerk(perk);
    }

    int rank3(std::uint32_t a_1, std::uint32_t a_2, std::uint32_t a_3)
    {
        return has_perk(a_3) ? 3 : has_perk(a_2) ? 2 : has_perk(a_1) ? 1 : 0;
    }

    int level() { return g_level.load(); }

    void sync_level()
    {
        const auto api = nsm::api();
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!api || !player) {
            return;
        }

        // uses the base level of each school (not the fortified one).
        float sum = 0.0f;
        for (const auto av : schools) {
            sum += player->AsActorValueOwner()->GetBaseActorValue(av);
        }
        const float avg = sum / 5.0f;
        const int   whole = static_cast<int>(std::floor(avg));
        const float frac = avg - static_cast<float>(whole);

        const auto id = player->GetFormID();
        if (api->GetCustomSkillLevelForActor(id, skill_id) != whole) {
            api->SetCustomSkillLevelForActor(id, skill_id, whole);
            SKSE::log::info("tree level -> {} (average {:.2f})", whole, avg);
        }
        g_level = whole;

        // fraction as xp bar. needs the xp needed for the next level, taken from the same
        // formula as the json. NOT verified against nsm: check the bar in game and the log.
        const float use_mult = api->GetSkillFormulaValue(skill_id, 2);   // improveMult
        const float use_off = api->GetSkillFormulaValue(skill_id, 3);    // improveOffset
        const float needed = use_off + use_mult * std::pow(static_cast<float>(std::max(whole, 1)), 1.95f);
        const float want = frac * needed;
        const float have = api->GetCustomSkillXP(skill_id);
        if (std::abs(want - have) > 0.01f) {
            api->AddCustomSkillXP(skill_id, want - have);
        }
    }
}
