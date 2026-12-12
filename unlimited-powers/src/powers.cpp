#include "pch.h"

#include "powers.h"
#include "settings.h"

namespace unlimitedpowers::powers
{
    namespace
    {
        using spell_type = RE::MagicSystem::SpellType;

        std::mutex                                     g_lock;
        std::vector<listed>                            g_listed;
        std::unordered_map<RE::SpellItem*, spell_type> g_original;  // every spell we changed

        void make_unlimited(RE::SpellItem* a_spell)
        {
            if (a_spell->data.spellType == spell_type::kPower) {
                g_original.emplace(a_spell, spell_type::kPower);
                a_spell->data.spellType = spell_type::kLesserPower;
            }
        }

        // puts back every spell we changed, so apply() always starts clean.
        void restore_all()
        {
            for (auto& [spell, type] : g_original) {
                spell->data.spellType = type;
            }
            g_original.clear();
        }
    }

    void apply()
    {
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            return;
        }

        std::scoped_lock guard(g_lock);
        restore_all();
        g_listed.clear();

        // 1. the list from the ini.
        for (const auto& e : settings::entries()) {
            listed l{ e.name, e.plugin, {}, e.local_id, status::not_found };

            if (!data->LookupModByName(e.plugin)) {
                l.state = status::plugin_missing;
            } else if (auto* spell = data->LookupForm<RE::SpellItem>(e.local_id, e.plugin)) {
                l.game_name = spell->GetName();
                switch (spell->data.spellType) {
                case spell_type::kPower:
                    make_unlimited(spell);
                    l.state = status::changed;
                    break;
                case spell_type::kLesserPower:
                    l.state = g_original.contains(spell) ? status::changed : status::already_lesser;
                    break;
                default:
                    l.state = status::not_a_power;
                    break;
                }
            }

            SKSE::log::info("[{}] {}|{:06X} \"{}\": {}", l.name, l.plugin, l.local_id, l.game_name,
                l.state == status::changed        ? "no limit now"sv :
                l.state == status::already_lesser ? "already had no limit"sv :
                l.state == status::not_a_power    ? "not a power, skipped"sv :
                l.state == status::plugin_missing ? "plugin not loaded, skipped"sv :
                                                    "spell not found, skipped"sv);
            g_listed.push_back(std::move(l));
        }

        // 2. every power in the game, when turned on.
        if (settings::all_powers()) {
            for (auto* spell : data->GetFormArray<RE::SpellItem>()) {
                if (spell) {
                    make_unlimited(spell);
                }
            }
        }

        SKSE::log::info("{} power(s) have no limit now.", g_original.size());
    }

    void request_apply()
    {
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask([] { apply(); });
        }
    }

    std::vector<listed> snapshot()
    {
        std::scoped_lock guard(g_lock);
        return g_listed;
    }

    std::size_t changed_count()
    {
        std::scoped_lock guard(g_lock);
        return g_original.size();
    }
}
