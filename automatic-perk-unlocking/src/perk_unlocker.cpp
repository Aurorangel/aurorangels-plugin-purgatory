#include "pch.h"

#include "perk_unlocker.h"
#include "perk_table.h"
#include "save_data.h"
#include "settings.h"

namespace apu::perk_unlocker
{
    namespace
    {
        std::atomic_bool g_game_loaded{ false };
        std::atomic_bool g_initialize_pending{ false };

        float current_level(RE::PlayerCharacter* a_player, RE::ActorValue a_av)
        {
            // same as papyrus GetAV: the skill's current value.
            return a_player->AsActorValueOwner()->GetActorValue(a_av);
        }

        // equivalent of ProcessSkill in the original script.
        // perk level <= skill: add it (if the player doesn't have it yet).
        // perk level  > skill: remove it (if the player has it).
        void process_tree(RE::PlayerCharacter* a_player, const skill_tree& a_tree, bool a_notify)
        {
            for (const auto& entry : a_tree.perks) {
                const auto perk = RE::TESForm::LookupByID<RE::BGSPerk>(entry.form_id);
                if (!perk) {
                    SKSE::log::warn("perk {:08x} ({}) not found.", entry.form_id, a_tree.name);
                    continue;
                }

                if (current_level(a_player, a_tree.actor_value) >= static_cast<float>(entry.level)) {
                    if (!a_player->HasPerk(perk)) {
                        a_player->AddPerk(perk);
                        SKSE::log::info("gained perk {} ({:08x}) - {}", perk->GetName(), entry.form_id, entry.level);
                        if (a_notify) {
                            const auto text = std::format("gained perk: {} - {}", perk->GetName(), entry.level);
                            RE::SendHUDMessage::ShowHUDMessage(text.c_str());
                        }
                    }
                } else if (a_player->HasPerk(perk)) {
                    a_player->RemovePerk(perk);
                    SKSE::log::info("lost perk {} ({:08x}) - {}", perk->GetName(), entry.form_id, entry.level);
                    if (a_notify) {
                        const auto text = std::format("lost perk: {} - {}", perk->GetName(), entry.level);
                        RE::SendHUDMessage::ShowHUDMessage(text.c_str());
                    }
                }
            }
        }

        // equivalent of OnUpdate in the original script. runs on the main thread.
        // a_first_run: the "initialize" pass, with no on-screen notifications.
        void process(bool a_first_run)
        {
            const auto player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }

            // 1) enabled trees whose skill rose since the last check.
            for (std::size_t i = 0; i < skill_trees.size(); ++i) {
                const auto& tree = skill_trees[i];
                if (settings::is_skill_enabled(i) &&
                    save_data::get_last_level(i) < current_level(player, tree.actor_value)) {
                    process_tree(player, tree, !a_first_run);
                }
            }

            // 2) store the level of every skill (disabled ones too), like the original.
            for (std::size_t i = 0; i < skill_trees.size(); ++i) {
                save_data::set_last_level(i, current_level(player, skill_trees[i].actor_value));
            }
        }

        // "initialize" clicked: silent first pass, then the message box.
        // runs only once per save: after this, is_initialized() stays true in the co-save.
        void initialize()
        {
            g_initialize_pending = false;
            if (!g_game_loaded || save_data::is_initialized()) {
                return;
            }

            save_data::set_initialized(true);
            process(true);
            RE::DebugMessageBox("apu has initialized.");
            SKSE::log::info("apu initialized in this save.");
        }

        // replaces APU_EventRecieverScript (story manager IncreaseSkill event).
        class skill_increase_sink final : public RE::BSTEventSink<RE::SkillIncrease::Event>
        {
        public:
            static skill_increase_sink* get_singleton()
            {
                static skill_increase_sink singleton;
                return &singleton;
            }

            // name required by commonlib (overrides BSTEventSink::ProcessEvent).
            RE::BSEventNotifyControl ProcessEvent(const RE::SkillIncrease::Event*,
                RE::BSTEventSource<RE::SkillIncrease::Event>*) override
            {
                // before "initialize" the mod does nothing (the original event waited).
                if (save_data::is_initialized()) {
                    // process right after, once the game has finished raising the skill.
                    // (the original waited 0.1 s through papyrus.)
                    SKSE::GetTaskInterface()->AddTask([] { process(false); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // replaces OnMenuOpen("StatsMenu"): while the skills menu is open,
        // keeps the perk point count at the slider value.
        void lock_perk_points()
        {
            if (!save_data::is_initialized()) {
                return;  // in the original this only started after "initialize"
            }
            const int value = settings::get_perk_points();
            if (value < 0) {
                return;  // -1 = feature disabled
            }
            const auto player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return;
            }
            auto& data = player->GetGameStatsData();
            if (data.perkCount != static_cast<std::uint8_t>(value)) {
                data.perkCount = static_cast<std::uint8_t>(value);
            }
        }

        // hook on StatsMenu::AdvanceMovie (runs every frame while the menu is open).
        struct stats_menu_hook
        {
            static void advance_movie(RE::StatsMenu* a_this, float a_interval, std::uint32_t a_current_time)
            {
                lock_perk_points();
                original(a_this, a_interval, a_current_time);
            }

            static inline REL::Relocation<decltype(advance_movie)> original;
        };
    }

    void install_stats_menu_hook()
    {
        constexpr std::size_t advance_movie_index = 0x5;  // checked in RE/S/StatsMenu.h

        REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_StatsMenu[0] };
        const auto slot = vtable.address() + advance_movie_index * sizeof(std::uintptr_t);
        const auto current = *reinterpret_cast<const std::uintptr_t*>(slot);

        // check before applying: the vtable entry must point to code.
        if (current == 0) {
            SKSE::log::error("StatsMenu::AdvanceMovie vtable entry is empty. hook not applied: "
                             "the perk points feature is disabled.");
            return;
        }
        const auto text = REL::Module::get().segment(REL::Segment::textx);
        if (current < text.address() || current >= text.address() + text.size()) {
            // another plugin already replaced this function. we chain to it (call theirs after ours).
            SKSE::log::warn("StatsMenu::AdvanceMovie was already changed by another plugin ({:x}). chaining.", current);
        }

        stats_menu_hook::original = vtable.write_vfunc(advance_movie_index, stats_menu_hook::advance_movie);
        SKSE::log::info("StatsMenu::AdvanceMovie hook applied.");
    }

    void register_events()
    {
        if (const auto source = RE::SkillIncrease::GetEventSource()) {
            source->AddEventSink(skill_increase_sink::get_singleton());
            SKSE::log::info("listening to skill increases.");
        } else {
            SKSE::log::error("SkillIncrease event source not found. the mod will not work.");
        }
    }

    void set_game_loaded(bool a_loaded) { g_game_loaded = a_loaded; }
    bool is_game_loaded() { return g_game_loaded.load(); }

    void request_initialize()
    {
        if (g_initialize_pending.exchange(true)) {
            return;  // already requested
        }
        SKSE::GetTaskInterface()->AddTask([] { initialize(); });
    }

    bool is_initialize_pending() { return g_initialize_pending.load(); }
}
