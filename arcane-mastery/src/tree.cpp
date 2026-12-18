// copyright (c) 2026 aurorangel
// gpl-3.0-or-later. see LICENSE in the repo root.
//
#include "pch.h"

#include <algorithm>
#include <format>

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
        int             g_last_whole = -1;   // last level sent to nsm; reset on load
    }

    bool has_perk(std::uint32_t a_local_id)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto handler = RE::TESDataHandler::GetSingleton();
        if (!player || !handler) {
            return false;
        }
        const auto perk = handler->LookupForm<RE::BGSPerk>(a_local_id, esp_name);
        if (perk && player->HasPerk(perk)) {
            return true;
        }
        // fallback: nsm keeps its own list of bought perks. the id format is the node id of the json
        // ("arcanemastery.esp|801"), same as in the other nsm trees. unverified.
        if (const auto api = nsm::api(); api && api->HasCustomPerkForActor) {
            const auto id = std::format("{}|{:X}", esp_name, a_local_id);
            return api->HasCustomPerkForActor(player->GetFormID(), id.c_str());
        }
        return false;
    }

    int rank3(std::uint32_t a_1, std::uint32_t a_2, std::uint32_t a_3)
    {
        return has_perk(a_3) ? 3 : has_perk(a_2) ? 2 : has_perk(a_1) ? 1 : 0;
    }

    void reset() { g_last_whole = -1; }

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

        // set the level only when the average changed, and only once per value. setting it again
        // (or adding xp) every cycle makes nsm show the level up message over and over.
        if (whole == g_last_whole) {
            return;
        }
        g_last_whole = whole;
        g_level = whole;
        if (api->GetCustomSkillLevelForActor(id, skill_id) != whole) {
            api->SetCustomSkillLevelForActor(id, skill_id, whole);
            SKSE::log::info("tree level -> {} (average {:.2f})", whole, avg);
        }

        // the xp bar (fraction of the average) is NOT touched: adding xp with a guessed formula
        // can overflow the bar and trigger level ups. the bar stays where nsm keeps it.
        (void)frac;
    }
}
