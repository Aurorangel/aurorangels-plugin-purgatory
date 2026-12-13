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
// learn all enchants - skse plugin
//
// what it does:
//  - the player learns every weapon and armor enchantment that real, playable items carry,
//    one per type (the strongest version), as if they had disenchanted it.
//  - runs in small steps with a pause between them, so the game does not freeze.
//  - filters out effects, fx, summons, bound weapons, unique artifacts, editor-only entries and
//    anything in the optional blocklist (learnallenchants_blocklist.txt).
//  - "analyze" writes a full report to the log without changing anything.
//  - skse menu framework page: settings (saved automatically in learnallenchants.ini),
//    execute / stop / analyze and a progress bar.
//
// no .esp, no papyrus.

#include "pch.h"

#include "menu.h"
#include "settings.h"

namespace
{
    // skse calls this function at key moments of the game.
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            // every skse plugin is loaded: skse menu framework can be found now.
            learnallenchants::menu::register_menu();
            break;

        case SKSE::MessagingInterface::kPreLoadGame:
            learnallenchants::menu::set_game_loaded(false);
            break;

        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            learnallenchants::menu::set_game_loaded(true);
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll. also sets up learnallenchants.log.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);
    SKSE::log::info("learn all enchants (skse) started");

    learnallenchants::settings::load();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
