#include "pch.h"

#include "scanner.h"
#include "blocklist.h"
#include "text.h"

namespace learnallenchants::scanner
{
    namespace
    {
        constexpr auto known_flag = RE::TESForm::RecordFlags::kKnown;            // "Known" in xEdit
        constexpr auto non_playable_flag = RE::TESForm::RecordFlags::kNonPlayable;

        // ------------------------------------------------------------ filters

        // true if the enchantment can be put on weapons or armor.
        bool is_usable_on_items(const RE::EnchantmentItem* a_ench)
        {
            if (!a_ench || a_ench->IsDeleted()) {
                return false;
            }
            if (a_ench->GetFormID() >= 0xFF000000) {
                return false;  // player-created (dynamic) forms
            }
            if (a_ench->effects.empty()) {
                return false;
            }
            for (const auto* effect : a_ench->effects) {
                if (!effect || !effect->baseEffect) {
                    return false;
                }
            }

            using cast_type = RE::MagicSystem::CastingType;
            using delivery = RE::MagicSystem::Delivery;
            const auto cast = a_ench->GetCastingType();
            const auto deliv = a_ench->GetDelivery();

            const bool armor = cast == cast_type::kConstantEffect && deliv == delivery::kSelf;
            const bool weapon = cast == cast_type::kFireAndForget && deliv == delivery::kTouch;
            return armor || weapon;  // staves and other delivery types are left out
        }

        // true if any effect is hidden from the ui, not allowed for enchanting,
        // or makes no sense on an item (summons, bound weapons, reanimate...).
        bool has_bad_effect(const RE::EnchantmentItem* a_ench)
        {
            using flag = RE::EffectSetting::EffectSettingData::Flag;
            using archetype = RE::EffectArchetypes::ArchetypeID;

            for (const auto* effect : a_ench->effects) {
                const auto* mgef = effect->baseEffect;
                if (mgef->data.flags.any(flag::kHideInUI)) {
                    return true;
                }
                if (mgef->HasKeywordString("MagicDisallowEnchanting")) {
                    return true;
                }
                const auto arch = mgef->GetArchetype();
                if (arch == archetype::kBoundWeapon || arch == archetype::kSummonCreature ||
                    arch == archetype::kReanimate || arch == archetype::kCommandSummoned) {
                    return true;
                }
            }
            return false;
        }

        // cast type + sorted list of base effects: same effects = same enchantment, whatever its name.
        std::string make_signature(const RE::EnchantmentItem* a_ench)
        {
            std::vector<RE::FormID> ids;
            for (const auto* effect : a_ench->effects) {
                ids.push_back(effect->baseEffect->GetFormID());
            }
            std::ranges::sort(ids);
            std::string out = std::to_string(static_cast<int>(a_ench->GetCastingType()));
            for (const auto id : ids) {
                out += std::format("|{:08X}", id);
            }
            return out;
        }

        // total magnitude of all effects, used to pick the strongest entry of a group.
        float strength(const RE::EnchantmentItem* a_ench)
        {
            float total = 0.0f;
            for (const auto* effect : a_ench->effects) {
                total += effect->effectItem.magnitude;
            }
            return total;
        }

        // ------------------------------------------------- carrier items

        // which items carry an enchantment, and could a player really own them?
        struct evidence
        {
            int total{ 0 };         // items that carry this enchantment
            int valid{ 0 };         // ... that a player could actually own
            int non_playable{ 0 };
            int bound{ 0 };
            int unnamed{ 0 };
            int artifact{ 0 };      // keyword MagicDisallowEnchanting (unique artifacts)
            int in_leveled{ 0 };    // valid items found in a leveled list
            std::vector<std::string> samples;  // a few carriers, for the report
        };

        // every item that appears in any leveled item list.
        std::unordered_set<RE::FormID> collect_leveled_items(RE::TESDataHandler* a_data)
        {
            std::unordered_set<RE::FormID> out;
            for (const auto* list : a_data->GetFormArray<RE::TESLevItem>()) {
                if (!list) {
                    continue;
                }
                // numEntries is the real count; entries[i] only reads the array itself.
                for (std::uint32_t i = 0; i < list->numEntries; ++i) {
                    if (const auto* form = list->entries[i].form) {
                        out.insert(form->GetFormID());
                    }
                }
            }
            return out;
        }

        template <class T>
        void collect_carriers(RE::TESDataHandler* a_data, const std::unordered_set<RE::FormID>& a_leveled,
            std::unordered_map<RE::FormID, evidence>& a_out)
        {
            for (auto* item : a_data->GetFormArray<T>()) {
                if (!item || item->IsDeleted()) {
                    continue;
                }
                const auto* ench = item->formEnchanting;
                if (!ench) {
                    continue;
                }

                auto& ev = a_out[ench->GetFormID()];
                ++ev.total;

                const char* raw_name = item->GetName();
                const bool has_name = raw_name && *raw_name;
                const char* reason = nullptr;

                if (item->formFlags & non_playable_flag) {
                    reason = "non-playable";
                    ++ev.non_playable;
                } else if constexpr (std::is_same_v<T, RE::TESObjectWEAP>) {
                    if (item->IsBound()) {
                        reason = "bound weapon";
                        ++ev.bound;
                    }
                }
                if (!reason && !has_name) {
                    reason = "unnamed";
                    ++ev.unnamed;
                }
                if (!reason && item->HasKeywordString("MagicDisallowEnchanting")) {
                    reason = "unique artifact";
                    ++ev.artifact;
                }

                if (!reason) {
                    ++ev.valid;
                    if (a_leveled.contains(item->GetFormID())) {
                        ++ev.in_leveled;
                    }
                }

                if (ev.samples.size() < 4) {
                    const auto* file = item->GetFile(0);
                    ev.samples.push_back(std::format("{} ({}) [{}]", has_name ? raw_name : "<unnamed>",
                        file ? file->GetFilename() : "?"sv, reason ? reason : "ok"));
                }
            }
        }

        // one enchantment and the decision about it.
        struct entry
        {
            RE::EnchantmentItem* ench{ nullptr };
            std::string name, file, status, detail;
            std::size_t group{ 0 };
            evidence ev;
            bool passed{ false };
        };

        struct group
        {
            RE::EnchantmentItem* best{ nullptr };
            float best_strength{ 0.0f };
            bool already_known{ false };
        };
    }

    std::vector<RE::FormID> scan(bool a_report, bool a_strict)
    {
        std::vector<RE::FormID> queue;

        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            return queue;
        }

        blocklist::load();

        std::unordered_set<RE::FormID> leveled;
        if (a_strict) {
            leveled = collect_leveled_items(data);
        }

        std::unordered_map<RE::FormID, evidence> carriers;
        collect_carriers<RE::TESObjectWEAP>(data, leveled, carriers);
        collect_carriers<RE::TESObjectARMO>(data, leveled, carriers);

        std::vector<entry> entries;
        std::size_t total = 0, not_for_items = 0, no_name = 0, blocked = 0, bad_effect = 0,
                    no_carrier = 0, only_bad_carriers = 0, not_in_leveled = 0, usable = 0;

        // --- step 1: filter every enchantment ---
        for (auto* ench : data->GetFormArray<RE::EnchantmentItem>()) {
            ++total;
            if (!is_usable_on_items(ench)) {
                ++not_for_items;
                continue;
            }

            entry e;
            e.ench = ench;
            e.name = ench->GetName() ? ench->GetName() : "";
            const auto* file = ench->GetFile(0);
            e.file = file ? std::string(file->GetFilename()) : std::string{};
            if (const auto it = carriers.find(ench->GetFormID()); it != carriers.end()) {
                e.ev = it->second;
            }

            const auto lower_name = text::to_lower(e.name);
            const auto lower_file = text::to_lower(e.file);
            const bool light = file && file->IsLight();
            const std::uint32_t local_id = ench->GetFormID() & (light ? 0xFFFu : 0xFFFFFFu);

            if (e.name.empty()) {
                ++no_name;
                e.status = "SKIP";
                e.detail = "no name";
            } else if (blocklist::blocks_form(lower_file, local_id)) {
                ++blocked;
                e.status = "SKIP";
                e.detail = "blocklist (plugin/form)";
            } else if (blocklist::blocks_name(lower_name)) {
                ++blocked;
                e.status = "SKIP";
                e.detail = "blocklist (name rule)";
            } else if (e.name.find('_') != std::string::npos) {
                ++blocked;
                e.status = "SKIP";
                e.detail = "editor-style name (contains '_')";
            } else if (has_bad_effect(ench)) {
                ++bad_effect;
                e.status = "SKIP";
                e.detail = "hidden/disallowed effect";
            } else if (e.ev.total == 0) {
                ++no_carrier;
                e.status = "SKIP";
                e.detail = "no weapon/armor carries it";
            } else if (e.ev.valid == 0) {
                ++only_bad_carriers;
                e.status = "SKIP";
                e.detail = std::format("only unusable carriers (non-playable {}, bound {}, unnamed {}, artifact {})",
                    e.ev.non_playable, e.ev.bound, e.ev.unnamed, e.ev.artifact);
            } else if (a_strict && e.ev.in_leveled == 0) {
                ++not_in_leveled;
                e.status = "SKIP";
                e.detail = "strict: no carrier in a leveled list";
            } else {
                e.passed = true;
                ++usable;
            }

            entries.push_back(std::move(e));
        }

        // --- step 2: group entries that share the same effects OR the same normalized name ---
        // (resist fire 10/20/30%, two "soul trap" from different mods, etc.)
        std::vector<std::size_t> parent(entries.size());
        for (std::size_t i = 0; i < parent.size(); ++i) {
            parent[i] = i;
        }
        const auto root = [&](std::size_t a_x) {
            while (parent[a_x] != a_x) {
                parent[a_x] = parent[parent[a_x]];
                a_x = parent[a_x];
            }
            return a_x;
        };
        std::unordered_map<std::string, std::size_t> seen;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const auto& e = entries[i];
            if (!e.passed) {
                continue;
            }
            const auto cast = std::to_string(static_cast<int>(e.ench->GetCastingType()));
            for (const auto& key : { "S" + make_signature(e.ench), "N" + cast + "|" + text::normalize_name(e.name) }) {
                if (const auto [it, added] = seen.emplace(key, i); !added) {
                    parent[root(i)] = root(it->second);
                }
            }
        }

        // --- step 3: pick the strongest entry of each group ---
        std::unordered_map<std::size_t, group> groups;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            auto& e = entries[i];
            if (!e.passed) {
                continue;
            }
            e.group = root(i);
            auto& g = groups[e.group];
            if (e.ench->formFlags & known_flag) {
                g.already_known = true;
            }
            const float st = strength(e.ench);
            const bool better = !g.best || st > g.best_strength ||
                                (st == g.best_strength && e.ench->GetFormID() < g.best->GetFormID());
            if (better) {
                g.best = e.ench;
                g.best_strength = st;
            }
        }

        for (const auto& [id, g] : groups) {
            if (!g.already_known && g.best) {
                queue.push_back(g.best->GetFormID());
            }
        }
        std::ranges::sort(queue);
        const auto to_learn = queue.size();

        // --- report (analyze button): one line per enchantment, nothing is learned ---
        if (a_report) {
            for (auto& e : entries) {
                if (e.passed) {
                    const auto& g = groups[e.group];
                    if (g.already_known) {
                        e.status = "KNOWN";
                        e.detail = "group already known";
                    } else if (g.best == e.ench) {
                        e.status = "LEARN";
                        e.detail = "strongest of its group";
                    } else {
                        e.status = "DUPLICATE";
                        e.detail = "weaker/later duplicate of another entry";
                    }
                }
                SKSE::log::info("[report] {} {:08X} '{}' ({}) carriers {}/{} valid, in leveled lists: {} | {}",
                    e.status, e.ench->GetFormID(), e.name, e.file, e.ev.valid, e.ev.total, e.ev.in_leveled, e.detail);
                for (const auto& sample : e.ev.samples) {
                    SKSE::log::info("[report]      carrier: {}", sample);
                }
            }
            queue.clear();
        }

        SKSE::log::info("scan{}: {} total | skipped: {} not for items, {} no name, {} blocklist, "
                        "{} bad effect, {} no carrier, {} only unusable carriers, {} not in leveled lists "
                        "| {} usable, {} groups, {} to learn",
            a_strict ? " (strict)" : "", total, not_for_items, no_name, blocked, bad_effect, no_carrier,
            only_bad_carriers, not_in_leveled, usable, groups.size(), to_learn);

        return queue;
    }
}
