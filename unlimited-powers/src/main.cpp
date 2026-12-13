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
// unlimited powers - skse plugin
//
// what it does:
//  - powers that can only be used once a day (greater powers) become powers with no limit
//    (lesser powers), the same change you would make in xedit, but without a plugin file.
//  - the list of powers is in unlimitedpowers.ini (plugin + form id). powers from plugins
//    you don't have are skipped. comes with legacy of the dragonborn's "locate relic".
//  - optional: every power in the game (menu or ini).
//
// no .esp, no papyrus, no engine hooks. nothing is written to the save.

#include "pch.h"

#include "menu.h"
#include "powers.h"
#include "settings.h"

namespace
{
    // skse calls this function at key moments of the game.
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            // every skse plugin is loaded: skse menu framework can be found now.
            unlimitedpowers::menu::register_menu();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            // the game finished loading the plugins (.esp/.esm). forms can be looked up now.
            unlimitedpowers::powers::apply();
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);  // sets up skse and the log (unlimitedpowers.log)
    SKSE::log::info("unlimited powers (skse) started");

    unlimitedpowers::settings::load();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
