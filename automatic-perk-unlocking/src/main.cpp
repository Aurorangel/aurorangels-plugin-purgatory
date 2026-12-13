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
// automatic perk unlocking - skse version
// c++ port by aurorangel of the papyrus mod by Xander9009 (APU, nexus skyrim le 51231),
// which aurorangel also ported to se (nexus se 88485).
//
// what it does (same as the original):
//  - on every skill increase, for each enabled tree, adds the perks whose level was
//    reached and removes the perks above the current level.
//  - while the skills menu is open, keeps the perk point count fixed (0 or 1; -1 disables).
//  - only starts after the "initialize" button, once per save.

#include "pch.h"

#include "menu.h"
#include "perk_unlocker.h"
#include "save_data.h"
#include "settings.h"

namespace
{
    // skse calls this function at key moments of the game.
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            // every skse plugin is loaded: skse menu framework can be found now.
            apu::menu::register_menu();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            // the game finished loading the plugins (.esp/.esm).
            apu::perk_unlocker::register_events();
            break;

        case SKSE::MessagingInterface::kPreLoadGame:
            apu::perk_unlocker::set_game_loaded(false);
            break;

        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            apu::perk_unlocker::set_game_loaded(true);
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);  // sets up skse and the log
    SKSE::log::info("automatic perk unlocking (skse) started");

    apu::settings::load();
    apu::save_data::register_callbacks();
    apu::perk_unlocker::install_stats_menu_hook();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
