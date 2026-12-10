#include "pch.h"

#include "save_data.h"
#include "settings.h"

namespace mrt::save_data
{
    namespace
    {
        // these ids are binary data, not text: keep them as they are,
        // otherwise saves made with earlier builds lose their chance.
        constexpr std::uint32_t mod_id = 'MRTS';  // this mod's id inside the co-save
        constexpr std::uint32_t record_type = 'CHNC';
        constexpr std::uint32_t record_version = 1;

        // the original mod: its chance global, to import the progress once.
        constexpr auto          original_plugin = "MehrunesRewardThee.esp"sv;
        constexpr RE::FormID    original_chance_global = 0x800;  // SGMehrunesProcChanceGlob

        // atomic: the menu (render thread) and the razor logic (main thread) both use them.
        std::atomic<float> g_chance{ 1.0f };
        std::atomic_bool   g_has_data{ false };  // did this save already have (or get) a chance?
        std::atomic_bool   g_game_loaded{ false };

        // new game, or before another save is loaded: back to the initial state.
        void on_revert(SKSE::SerializationInterface*)
        {
            g_chance = settings::get_starting_chance();
            g_has_data = false;
        }

        void on_save(SKSE::SerializationInterface* a_intfc)
        {
            if (!a_intfc->OpenRecord(record_type, record_version)) {
                SKSE::log::error("could not open the co-save record.");
                return;
            }
            const float chance = g_chance.load();
            a_intfc->WriteRecordData(chance);
        }

        void on_load(SKSE::SerializationInterface* a_intfc)
        {
            std::uint32_t type = 0;
            std::uint32_t version = 0;
            std::uint32_t length = 0;
            while (a_intfc->GetNextRecordInfo(type, version, length)) {
                if (type != record_type || version != record_version) {
                    SKSE::log::warn("unknown co-save record, skipped.");
                    continue;
                }

                float chance = 0.0f;
                if (a_intfc->ReadRecordData(chance) != sizeof(chance)) {
                    SKSE::log::error("incomplete co-save data. the chance will be set again after loading.");
                    return;
                }
                g_chance = settings::clamp_percent(chance);
                g_has_data = true;
            }
        }
    }

    void register_callbacks()
    {
        const auto serialization = SKSE::GetSerializationInterface();
        serialization->SetUniqueID(mod_id);
        serialization->SetRevertCallback(on_revert);
        serialization->SetSaveCallback(on_save);
        serialization->SetLoadCallback(on_load);
    }

    float get_chance() { return g_chance.load(); }
    void  set_chance(float a_value) { g_chance = settings::clamp_percent(a_value); }

    void on_new_game()
    {
        g_chance = settings::get_starting_chance();
        g_has_data = true;
        SKSE::log::info("new game. chance set to {}%.", g_chance.load());
    }

    void on_game_loaded()
    {
        if (g_has_data) {
            SKSE::log::info("save loaded. current chance {}%.", g_chance.load());
            return;
        }

        // first load of this save with the mod.
        float chance = settings::get_starting_chance();
        const auto data_handler = RE::TESDataHandler::GetSingleton();
        const auto global = data_handler ?
                                data_handler->LookupForm<RE::TESGlobal>(original_chance_global, original_plugin) :
                                nullptr;
        if (global) {
            // the global's value comes from this save, so the progress carries over.
            chance = settings::clamp_percent(global->value);
            SKSE::log::info("first load with this mod: chance {}% imported from {}.", chance, original_plugin);
        } else {
            SKSE::log::info("first load with this mod: chance set to the starting chance, {}%.", chance);
        }
        g_chance = chance;
        g_has_data = true;
    }

    void reset()
    {
        SKSE::GetTaskInterface()->AddTask([]() {
            SKSE::log::info("debug reset requested.");
            settings::load();
            g_has_data = false;
            on_game_loaded();
        });
    }

    bool is_game_loaded() { return g_game_loaded.load(); }
    void set_game_loaded(bool a_value) { g_game_loaded = a_value; }
}
