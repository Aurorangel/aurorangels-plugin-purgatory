#include "pch.h"

#include "hatchery.h"
#include "save_data.h"

namespace hht::save_data
{
    namespace
    {
        // these ids are binary data, not text: keep them as they are,
        // otherwise saves made with earlier builds lose their data.
        constexpr std::uint32_t mod_id = 'HHTW';
        constexpr std::uint32_t stock_record = 'STCK';

        void on_revert(SKSE::SerializationInterface*) { hatchery::revert(); }

        void on_save(SKSE::SerializationInterface* a_intfc) { hatchery::save(a_intfc); }

        void on_load(SKSE::SerializationInterface* a_intfc)
        {
            std::uint32_t type = 0;
            std::uint32_t version = 0;
            std::uint32_t length = 0;
            while (a_intfc->GetNextRecordInfo(type, version, length)) {
                if (type == stock_record) {
                    hatchery::load(a_intfc, version, length);
                } else {
                    SKSE::log::warn("unknown co-save record, skipped.");
                }
            }
        }
    }

    void register_callbacks()
    {
        auto* serialization = SKSE::GetSerializationInterface();
        serialization->SetUniqueID(mod_id);
        serialization->SetRevertCallback(on_revert);
        serialization->SetSaveCallback(on_save);
        serialization->SetLoadCallback(on_load);
    }
}
