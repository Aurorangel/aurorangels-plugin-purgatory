#include "pch.h"

#include "save_data.h"
#include "perk_table.h"

namespace apu::save_data
{
    namespace
    {
        constexpr std::uint32_t mod_id = 'apus';  // this mod's id inside the co-save
        constexpr std::uint32_t record_type = 'data';
        constexpr std::uint32_t record_version = 1;

        // atomic: the menu (another thread) checks whether the save is initialized.
        std::atomic_bool                      g_initialized{ false };
        std::array<float, skill_trees.size()> g_last_level{};  // all 0 at start, like the original

        void clear()
        {
            g_initialized = false;
            g_last_level.fill(0.0f);
        }

        // new game, or before another save is loaded: back to the initial state.
        void on_revert(SKSE::SerializationInterface*)
        {
            clear();
        }

        void on_save(SKSE::SerializationInterface* a_intfc)
        {
            if (!a_intfc->OpenRecord(record_type, record_version)) {
                SKSE::log::error("could not open the co-save record.");
                return;
            }
            const std::uint8_t initialized = g_initialized ? 1 : 0;
            a_intfc->WriteRecordData(initialized);
            a_intfc->WriteRecordData(g_last_level);
        }

        void on_load(SKSE::SerializationInterface* a_intfc)
        {
            clear();

            std::uint32_t type = 0;
            std::uint32_t version = 0;
            std::uint32_t length = 0;
            while (a_intfc->GetNextRecordInfo(type, version, length)) {
                if (type != record_type || version != record_version) {
                    SKSE::log::warn("unknown co-save record, skipped.");
                    continue;
                }

                std::uint8_t initialized = 0;
                std::array<float, skill_trees.size()> levels{};
                if (a_intfc->ReadRecordData(initialized) != sizeof(initialized) ||
                    a_intfc->ReadRecordData(levels) != sizeof(levels)) {
                    SKSE::log::error("incomplete co-save data. the save is treated as not initialized.");
                    clear();
                    return;
                }
                g_initialized = initialized != 0;
                g_last_level = levels;
            }

            SKSE::log::info("save loaded. initialized: {}.", g_initialized.load());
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

    bool is_initialized() { return g_initialized.load(); }
    void set_initialized(bool a_value) { g_initialized = a_value; }

    float get_last_level(std::size_t a_index)
    {
        return a_index < g_last_level.size() ? g_last_level[a_index] : 0.0f;
    }

    void set_last_level(std::size_t a_index, float a_level)
    {
        if (a_index < g_last_level.size()) {
            g_last_level[a_index] = a_level;
        }
    }
}
