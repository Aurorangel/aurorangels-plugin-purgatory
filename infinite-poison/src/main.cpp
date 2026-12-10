// infinite poison - skse plugin
//
// what it does:
//  - poison the player applies to a weapon is never used up (melee weapons, bows and crossbows).
//    npc poisons work as usual.
//  - a hotkey (optional modifier + key, both can be left empty) cleans the poison off the
//    equipped weapon(s), so a different one can be applied. the cleaned poison is lost.
//  - skse menu framework page: set or unbind the hotkey and the modifier (saved automatically
//    in infinitepoison.ini) and a "clean poison" button.
//
// no .esp, no papyrus.

#include "pch.h"

#include "hotkey.h"
#include "menu.h"
#include "poison.h"
#include "settings.h"

namespace
{
    // skse calls this function at key moments of the game.
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            // every skse plugin is loaded: skse menu framework can be found now.
            infinitepoison::menu::register_menu();
            break;

        case SKSE::MessagingInterface::kInputLoaded:
            // the game's input system exists now: start listening to the keyboard.
            infinitepoison::hotkey::register_listener();
            break;

        case SKSE::MessagingInterface::kPreLoadGame:
            infinitepoison::menu::set_game_loaded(false);
            break;

        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            infinitepoison::menu::set_game_loaded(true);
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    // sets up skse and the log (infinitepoison.log), and reserves a little memory near the game's
    // code for the two hooks.
    SKSE::Init(a_skse, { .trampoline = true, .trampolineSize = 128 });
    SKSE::log::info("infinite poison (skse) started");

    infinitepoison::settings::load();
    infinitepoison::poison::install_hooks();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
