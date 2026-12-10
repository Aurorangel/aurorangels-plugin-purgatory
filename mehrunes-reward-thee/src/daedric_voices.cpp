#include "pch.h"

#include "daedric_voices.h"
#include "settings.h"

namespace mrt::daedric_voices
{
    namespace
    {
        constexpr auto       plugin_name = "Daedric Voice.esp"sv;
        constexpr auto       controller_editor_id = "_hxDaedricVoiceController"sv;  // quest that holds the player alias
        constexpr RE::FormID controller_quest_id = 0x12D1;  // its id in the original (not eslified) plugin
        constexpr auto       controller_script = "_hxDVPlayerScript";

        std::atomic_bool g_detected{ false };
        RE::TESQuest*    g_controller_quest = nullptr;  // set once on kDataLoaded, read-only after that

        // finds the controller quest. eslified copies of the plugin (for example from nmi)
        // renumber the forms, so the quest is looked up by its editor id first.
        RE::TESQuest* find_controller_quest(RE::TESDataHandler* a_data_handler, const RE::TESFile* a_file)
        {
            if (const auto quest = RE::TESForm::LookupByEditorID<RE::TESQuest>(controller_editor_id)) {
                return quest;
            }
            for (const auto quest : a_data_handler->GetFormArray<RE::TESQuest>()) {
                if (quest && a_file->IsFormInMod(quest->GetFormID())) {
                    const auto editor_id = quest->GetFormEditorID();
                    if (editor_id && std::string_view(editor_id) == controller_editor_id) {
                        return quest;
                    }
                }
            }
            return a_data_handler->LookupForm<RE::TESQuest>(controller_quest_id, plugin_name);
        }

        // the papyrus object of _hxDVPlayerScript on one of the quest's reference aliases
        // (alias 0 in the original plugin; every alias is checked in case another version moved it).
        RE::BSTSmartPointer<RE::BSScript::Object> find_controller_script(RE::BSScript::Internal::VirtualMachine* a_vm)
        {
            RE::BSTSmartPointer<RE::BSScript::Object> object;
            const auto policy = a_vm->GetObjectHandlePolicy();
            if (!policy) {
                return object;
            }
            for (const auto alias : g_controller_quest->aliases) {
                if (!alias || alias->GetVMTypeID() != RE::BGSRefAlias::VMTYPEID) {
                    continue;
                }
                const auto handle = policy->GetHandleForObject(RE::BGSRefAlias::VMTYPEID, alias);
                if (handle != policy->EmptyHandle() && a_vm->FindBoundObject(handle, controller_script, object) && object) {
                    return object;
                }
            }
            object.reset();
            return object;
        }
    }

    void detect()
    {
        const auto data_handler = RE::TESDataHandler::GetSingleton();
        const auto file = data_handler ? data_handler->LookupModByName(plugin_name) : nullptr;
        if (!file) {
            SKSE::log::info("daedric voices not found. dagon's kill line will not be played.");
            return;
        }

        g_controller_quest = find_controller_quest(data_handler, file);
        if (!g_controller_quest) {
            SKSE::log::warn("daedric voices found, but its controller quest ({}) is missing. dagon's line is off.", controller_editor_id);
            return;
        }

        g_detected = true;
        SKSE::log::info("daedric voices found (controller quest {:08X}). dagon will speak after instant kills.", g_controller_quest->GetFormID());
    }

    bool is_detected()
    {
        return g_detected.load();
    }

    void talk_dagon()
    {
        if (!g_detected || !settings::is_dagon_voice_enabled()) {
            return;
        }

        const auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!vm) {
            return;
        }

        auto object = find_controller_script(vm);
        if (!object) {
            SKSE::log::warn("_hxDVPlayerScript is not attached to the daedric voices controller yet.");
            return;
        }

        // TalkDagon(1) = kill lines. the vm takes ownership of the arguments.
        // cooldown and chance are handled by daedric voices itself.
        const auto args = RE::MakeFunctionArguments(static_cast<std::int32_t>(1));
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
        vm->DispatchMethodCall(object, RE::BSFixedString("TalkDagon"), args, callback);
    }
}
