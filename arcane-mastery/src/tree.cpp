// copyright (c) 2026 aurorangel
// gpl-3.0-or-later. see LICENSE in the repo root.
//
#include "pch.h"

#include <algorithm>
#include <unordered_map>

#include "nsm.h"
#include "perks.h"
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

    // owned perks are read once per refresh() and reused by every has_perk() call. the game is only
    // asked from refresh(), and the perk forms are looked up once and kept.
    namespace
    {
        std::unordered_map<std::uint32_t, RE::BGSPerk*> g_forms;
        std::unordered_map<std::uint32_t, bool>         g_owned;

        RE::BGSPerk* find_perk(std::uint32_t a_local_id)
        {
            if (const auto it = g_forms.find(a_local_id); it != g_forms.end()) {
                return it->second;
            }
            const auto handler = RE::TESDataHandler::GetSingleton();
            const auto perk = handler ? handler->LookupForm<RE::BGSPerk>(a_local_id, esp_name) : nullptr;
            if (perk) {
                g_forms[a_local_id] = perk;   // cache only when found
            }
            return perk;
        }
    }

    void refresh_perks()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        for (const auto id : am::id::all_perks) {
            const auto perk = player ? find_perk(id) : nullptr;
            g_owned[id] = perk && player->HasPerk(perk);
        }
    }

    bool has_perk(std::uint32_t a_local_id)
    {
        const auto it = g_owned.find(a_local_id);
        return it != g_owned.end() && it->second;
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
