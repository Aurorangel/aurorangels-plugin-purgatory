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
// infinite stars - skse plugin
//
// what it does:
//  - azura's star and the black star keep their soul after you use them to recharge a weapon
//    or enchant an item. normal soul gems are not touched.
//  - works with yastm's star forms (found automatically through their "linked to" field).
//  - skse menu framework page: turn each star on/off, notification and verbose log
//    (saved automatically in infinitestars.ini, and they work right away).
//
// no .esp, no papyrus, no engine hooks.

#include "pch.h"

#include "menu.h"
#include "settings.h"
#include "stars.h"

namespace
{
    // skse calls this function at key moments of the game.
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            // every skse plugin is loaded: skse menu framework can be found now.
            infinitestars::menu::register_menu();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            // the game finished loading the plugins (.esp/.esm). forms can be looked up now.
            infinitestars::stars::find_stars();
            infinitestars::stars::register_events();
            break;

        case SKSE::MessagingInterface::kPreLoadGame:
            infinitestars::stars::on_pre_load_game();
            break;

        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            infinitestars::stars::on_game_loaded();
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);  // sets up skse and the log (infinitestars.log)
    SKSE::log::info("infinite stars (skse) started");

    infinitestars::settings::load();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
