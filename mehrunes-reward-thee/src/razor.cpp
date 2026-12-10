#include "pch.h"

#include "razor.h"
#include "daedric_voices.h"
#include "save_data.h"
#include "settings.h"

namespace mrt::razor
{
    namespace
    {
        using VM = RE::BSScript::Internal::VirtualMachine;
        using send_event_t = void(VM*, RE::VMHandle, const RE::BSFixedString&, RE::BSScript::IFunctionArguments*);

        constexpr auto script_name = "DA07MehrunesRazorMagicEffectScript";

        // fallback forms (Skyrim.esm), used when the script has no value in its properties.
        constexpr RE::FormID razor_id = 0x000240D2;           // DA07MehrunesRazor
        constexpr RE::FormID immune_faction_id = 0x00091AE6;  // DA07MehrunesRazorImmuneFaction

        send_event_t*    g_original_send_event = nullptr;  // the function we replaced in the vtable
        std::atomic_bool g_hook_installed{ false };

        RE::TESObjectWEAP* g_default_razor = nullptr;
        RE::TESFaction*    g_default_immune_faction = nullptr;

        // names used by the hook. created once (BSFixedString compares by pointer, which is fast).
        const RE::BSFixedString& on_effect_start_name()
        {
            static const RE::BSFixedString name{ "OnEffectStart" };
            return name;
        }

        // an event name that no script defines. sending the event under this name lets the vm
        // do its normal work (and free the arguments) without running the script.
        const RE::BSFixedString& silenced_name()
        {
            static const RE::BSFixedString name{ "mehrunesrewardthee_silenced" };
            return name;
        }

        // reads a form from a script property (the value set in the magic effect's record).
        // gives a_fallback when the property is missing or empty.
        template <class T>
        T* read_property(RE::BSScript::Object& a_object, std::string_view a_property, T* a_fallback)
        {
            const auto variable = a_object.GetProperty(RE::BSFixedString(a_property));
            if (variable && variable->IsObject()) {
                if (const auto form = variable->Unpack<T*>()) {
                    return form;
                }
            }
            return a_fallback;
        }

        // RandomFloat(0, 100) of the original. only used on the main thread.
        float roll()
        {
            static std::mt19937                          generator{ std::random_device{}() };
            static std::uniform_real_distribution<float> distribution{ 0.0f, 100.0f };
            return distribution(generator);
        }

        bool player_has_razor(RE::PlayerCharacter* a_player, RE::TESObjectWEAP* a_razor)
        {
            if (!a_razor) {
                return false;
            }
            const auto counts = a_player->GetInventoryCounts([a_razor](RE::TESBoundObject& a_object) {
                return &a_object == a_razor;
            });
            const auto it = counts.find(a_razor);
            return it != counts.end() && it->second > 0;
        }

        // same logic as OnEffectStart of the original mrt script. runs on the main thread.
        void resolve_hit(RE::ActorHandle a_target, RE::TESObjectWEAP* a_razor, RE::TESFaction* a_immune_faction)
        {
            const auto target_ptr = a_target.get();
            const auto target = target_ptr.get();
            if (!target || target->IsDead()) {
                return;  // already dead (for example, from the hit's own damage): nothing to kill
            }

            // targets in the razor's immune faction are never killed.
            if (a_immune_faction && target->IsInFaction(a_immune_faction)) {
                return;
            }

            // roll < chance: chance 0 never kills, chance 100 always kills.
            const float chance = save_data::get_chance();
            const float rolled = roll();
            SKSE::log::info("razor hit on {:08X}: rolled {:.2f}, chance {:.2f}%.", target->GetFormID(), rolled, chance);
            if (!(rolled < chance)) {
                return;  // no instant kill. like the original, a normal kill does not raise the chance.
            }

            const auto player = RE::PlayerCharacter::GetSingleton();
            if (player && player_has_razor(player, a_razor)) {
                // the player carries the razor: the kill counts as the player's, and the chance rises.
                target->KillImpl(player, 0.0f, true, false);

                const float ceiling = settings::get_ceiling();
                if (chance < ceiling) {
                    // never above the ceiling. a chance already above it is kept as it is.
                    // (std::min) in parentheses: windows.h defines a min macro that breaks std::min(.
                    save_data::set_chance((std::min)(chance + settings::get_increase(), ceiling));
                }
                SKSE::log::info("instant kill on {:08X}. chance {}% -> {}%.", target->GetFormID(), chance, save_data::get_chance());
            } else {
                // somebody else holds the razor: a kill with no killer and no increase.
                target->KillImpl(nullptr, 0.0f, true, false);
                SKSE::log::info("instant kill on {:08X} (player does not carry the razor, chance unchanged).", target->GetFormID());
            }

            // the author's mrt + daedric voices patch did this on every instant kill.
            daedric_voices::talk_dagon();
        }

        // the razor script got OnEffectStart: queue our own logic for the main thread.
        void on_razor_hit(RE::BSScript::Object& a_object, RE::BSScript::IFunctionArguments* a_args)
        {
            // the event's first argument is akTarget.
            RE::BSScrapArray<RE::BSScript::Variable> arguments;
            if (!a_args || !(*a_args)(arguments) || arguments.empty()) {
                SKSE::log::warn("razor hit without event arguments, skipped.");
                return;
            }
            const auto target = arguments[0].Unpack<RE::Actor*>();
            if (!target) {
                SKSE::log::warn("razor hit without a target actor, skipped.");
                return;
            }

            const auto razor = read_property(a_object, "DA07MehrunesRazor"sv, g_default_razor);
            const auto faction = read_property(a_object, "pDA07MehrunesRazorImmuneFaction"sv, g_default_immune_faction);
            const auto handle = target->GetHandle();

            SKSE::GetTaskInterface()->AddTask([handle, razor, faction]() {
                resolve_hit(handle, razor, faction);
            });
        }

        // replaces VirtualMachine::SendEvent. called for every papyrus event of the game,
        // so it must stay cheap: only OnEffectStart events are looked at.
        void send_event_hook(VM* a_vm, RE::VMHandle a_handle, const RE::BSFixedString& a_event, RE::BSScript::IFunctionArguments* a_args)
        {
            if (a_event == on_effect_start_name()) {
                RE::BSTSmartPointer<RE::BSScript::Object> object;
                if (a_vm->FindBoundObject(a_handle, script_name, object) && object) {
                    on_razor_hit(*object, a_args);
                    g_original_send_event(a_vm, a_handle, silenced_name(), a_args);
                    return;
                }
            }
            g_original_send_event(a_vm, a_handle, a_event, a_args);
        }
    }

    void install_hook()
    {
        // VirtualMachine::SendEvent: vtable slot 0x24 on se/ae, 0x26 on vr.
        const std::size_t index = REL::Relocate<std::size_t>(0x24, 0x24, 0x26);
        REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_BSScript__Internal__VirtualMachine[0] };

        // check the slot before writing to it.
        const auto current = *reinterpret_cast<const std::uintptr_t*>(vtable.address() + index * sizeof(std::uintptr_t));
        if (current == 0) {
            SKSE::log::critical("hook skipped: the vm SendEvent slot is empty. the razor keeps the papyrus script.");
            return;
        }

        const auto code = REL::Module::get().segment(REL::Segment::textx);
        if (current < code.address() || current >= code.address() + code.size()) {
            // another plugin already hooked this slot. we call it after our check, so both keep working.
            SKSE::log::info("the vm SendEvent slot was already hooked by another plugin ({:X}). chaining to it.", current);
        }

        g_original_send_event = reinterpret_cast<send_event_t*>(vtable.write_vfunc(index, &send_event_hook));
        if (!g_original_send_event) {
            SKSE::log::critical("hook failed: could not write the vm SendEvent slot. the razor keeps the papyrus script.");
            return;
        }

        g_hook_installed = true;
        SKSE::log::info("vm SendEvent hooked. {} will be handled by this plugin.", script_name);
    }

    bool is_hook_installed()
    {
        return g_hook_installed.load();
    }

    void load_forms()
    {
        g_default_razor = RE::TESForm::LookupByID<RE::TESObjectWEAP>(razor_id);
        g_default_immune_faction = RE::TESForm::LookupByID<RE::TESFaction>(immune_faction_id);
        if (!g_default_razor || !g_default_immune_faction) {
            SKSE::log::warn("mehrunes' razor ({}) or its immune faction ({}) was not found in Skyrim.esm.",
                g_default_razor != nullptr, g_default_immune_faction != nullptr);
        }
    }
}
