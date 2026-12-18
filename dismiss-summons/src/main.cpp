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

//
// dismiss summons - skse plugin
//
// what it does:
//  - gives the player a self-cast conjuration spell, "dismiss summons". when cast, it ends every
//    summon and reanimated body the player made, with no target needed. it also works on
//    summons that got left behind in another cell, because it reads the player's own active
//    effects instead of aiming at the creature.
//  - the power works like banish daedra: it dismisses summons up to a level, and that level is
//    baselevel (200) + the player's level. everything is in dismisssummons.ini and in the menu.
//
// no .esp, no papyrus. the spell is created in memory every time the game starts.

#include "pch.h"

#include "dismiss.h"
#include "menu.h"
#include "settings.h"
#include "spell.h"

namespace
{
    // skse calls this function at key moments of the game.
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            // every skse plugin is loaded: skse menu framework can be found now.
            dismisssummons::menu::register_menu();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            // forms can be created now.
            dismisssummons::spell::create();
            dismisssummons::spell::listen();
            break;

        case SKSE::MessagingInterface::kNewGame:
        case SKSE::MessagingInterface::kPostLoadGame:
            dismisssummons::spell::sync_player();
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);  // sets up skse and the log (dismisssummons.log)
    SKSE::log::info("dismiss summons (skse) started");

    dismisssummons::settings::load();
    dismisssummons::spell::register_cosave();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
