// copyright (c) 2026 aurorangel
//
// this program is free software: you can redistribute it and/or modify it under the terms of
// the gnu general public license as published by the free software foundation, either
// version 3 of the license, or (at your option) any later version.
//
// this program is distributed in the hope that it will be useful, but without any warranty;
// without even the implied warranty of merchantability or fitness for a particular purpose.
// see the gnu general public license for more details.
//
// you should have received a copy of the gnu general public license along with this
// program (LICENSE). if not, see <https://www.gnu.org/licenses/>.
//
// source: https://github.com/Aurorangel/aurorangels-plugin-purgatory

#include "pch.h"

#include "dismiss.h"
#include "settings.h"
#include "spell.h"

namespace dismisssummons::spell
{
    namespace
    {
        constexpr auto k_unique_id = 'DSMS';
        constexpr auto k_record = 'FAVS';
        constexpr std::uint32_t k_version = 1;

        RE::SpellItem*      g_spell{ nullptr };
        RE::EffectSetting*  g_effect{ nullptr };

        // what the cosave remembers about the spell.
        struct saved_state
        {
            std::uint8_t favorite{ 0 };
            std::int8_t  hotkey{ -1 };  // 0-7, or -1 for none
        };
        saved_state g_loaded;  // read from the cosave, applied by sync_player()

        // --- cast listener ---
        class cast_listener : public RE::BSTEventSink<RE::TESSpellCastEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::TESSpellCastEvent* a_event,
                RE::BSTEventSource<RE::TESSpellCastEvent>*) override
            {
                if (a_event && g_spell && a_event->spell == g_spell->GetFormID() &&
                    a_event->object && a_event->object->IsPlayerRef()) {
                    dismiss::request(true);
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };
        cast_listener g_listener;

        // --- favorite / hotkey helpers ---
        saved_state read_current()
        {
            saved_state s;
            auto* favorites = RE::MagicFavorites::GetSingleton();
            if (!favorites || !g_spell) {
                return s;
            }
            for (auto* form : favorites->spells) {
                if (form == g_spell) {
                    s.favorite = 1;
                }
            }
            for (std::uint32_t i = 0; i < favorites->hotkeys.size(); ++i) {
                if (favorites->hotkeys[i] == g_spell) {
                    s.hotkey = static_cast<std::int8_t>(i);
                }
            }
            return s;
        }

        void apply_saved(const saved_state& a_state)
        {
            auto* favorites = RE::MagicFavorites::GetSingleton();
            if (!favorites || !g_spell) {
                return;
            }
            if (a_state.favorite) {
                favorites->SetFavorite(g_spell);
            }
            if (a_state.hotkey >= 0 && static_cast<std::uint32_t>(a_state.hotkey) < favorites->hotkeys.size()) {
                favorites->hotkeys[a_state.hotkey] = g_spell;
            }
        }

        // --- cosave ---
        void on_save(SKSE::SerializationInterface* a_intfc)
        {
            const auto state = read_current();
            if (!a_intfc->WriteRecord(k_record, k_version, state)) {
                SKSE::log::error("could not write the cosave record.");
            }
        }

        void on_load(SKSE::SerializationInterface* a_intfc)
        {
            g_loaded = {};
            std::uint32_t type, version, length;
            while (a_intfc->GetNextRecordInfo(type, version, length)) {
                if (type == k_record && version == k_version && length == sizeof(saved_state)) {
                    a_intfc->ReadRecordData(g_loaded);
                }
            }
        }

        void on_revert(SKSE::SerializationInterface*)
        {
            g_loaded = {};
        }
    }

    void create()
    {
        if (g_spell) {
            return;
        }

        using flag = RE::EffectSetting::EffectSettingData::Flag;

        // the magic effect: does nothing by itself (script archetype, no script). the mod
        // listens for the cast and does the work. conjuration school, so the spell shows up
        // with the other conjuration spells.
        g_effect = RE::IFormFactory::Create<RE::EffectSetting>();
        if (!g_effect) {
            SKSE::log::error("could not create the magic effect.");
            return;
        }
        g_effect->SetFullName("dismiss summons");
        g_effect->magicItemDescription = "dismisses every summon and reanimated body you made, no target needed.";
        auto& e = g_effect->data;
        e.flags = flag::kNoDuration;
        e.flags.set(flag::kNoMagnitude, flag::kNoArea);
        e.baseCost = 0.0f;
        e.associatedSkill = RE::ActorValue::kConjuration;
        e.resistVariable = RE::ActorValue::kNone;
        e.primaryAV = RE::ActorValue::kNone;
        e.secondaryAV = RE::ActorValue::kNone;
        e.archetype = RE::EffectArchetypes::ArchetypeID::kScript;
        e.castingType = RE::MagicSystem::CastingType::kFireAndForget;
        e.delivery = RE::MagicSystem::Delivery::kSelf;
        e.minimumSkill = 0;

        // the spell: fire and forget, cast on self.
        g_spell = RE::IFormFactory::Create<RE::SpellItem>();
        if (!g_spell) {
            SKSE::log::error("could not create the spell.");
            return;
        }
        g_spell->SetFullName("dismiss summons");

        auto* effect = new RE::Effect();
        effect->baseEffect = g_effect;
        effect->effectItem.magnitude = 0.0f;
        effect->effectItem.area = 0;
        effect->effectItem.duration = 0;
        effect->cost = 0.0f;
        g_spell->effects.push_back(effect);
        g_spell->avEffectSetting = g_effect;

        using spell_flag = RE::SpellItem::SpellFlag;
        g_spell->data.spellType = RE::MagicSystem::SpellType::kSpell;
        g_spell->data.castingType = RE::MagicSystem::CastingType::kFireAndForget;
        g_spell->data.delivery = RE::MagicSystem::Delivery::kSelf;
        g_spell->data.chargeTime = 0.0f;
        g_spell->data.castDuration = 0.0f;
        g_spell->data.range = 0.0f;
        g_spell->data.castingPerk = nullptr;
        g_spell->data.flags = spell_flag::kCostOverride;
        apply_cost();

        SKSE::log::info("spell created (form id {:08X}).", g_spell->GetFormID());
    }

    void apply_cost()
    {
        if (g_spell) {
            g_spell->data.costOverride = settings::magicka_cost();
        }
    }

    void listen()
    {
        if (auto* source = RE::ScriptEventSourceHolder::GetSingleton()) {
            source->AddEventSink(&g_listener);
        }
    }

    void register_cosave()
    {
        const auto* intfc = SKSE::GetSerializationInterface();
        intfc->SetUniqueID(k_unique_id);
        intfc->SetSaveCallback(on_save);
        intfc->SetLoadCallback(on_load);
        intfc->SetRevertCallback(on_revert);
    }

    void sync_player()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !g_spell) {
            return;
        }

        if (settings::give_spell()) {
            if (!player->HasSpell(g_spell)) {
                player->AddSpell(g_spell);
                SKSE::log::info("spell given to the player.");
            }
            apply_saved(g_loaded);
        } else if (player->HasSpell(g_spell)) {
            player->RemoveSpell(g_spell);
            SKSE::log::info("spell taken away (givespell=0).");
        }
        g_loaded = {};
    }
}
