// mehrunes reward thee - skse version
// skse port of Mehrunes Reward Thee by hotrods20 (nexus se 123903), with no .esp and no papyrus.
//
// what it does (same as the original):
//  - every hit with mehrunes' razor has a chance to kill the target instantly
//    (targets in the razor's immune faction are never killed).
//  - after each instant kill, while the player carries the razor, the chance rises
//    by the "increase" value, up to the "ceiling".
//  - with daedric voices installed, dagon speaks after each instant kill
//    (what the author's mrt + daedric voices patch did), found automatically.

#include "pch.h"

#include "daedric_voices.h"
#include "menu.h"
#include "razor.h"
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
            mrt::menu::register_menu();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            // the game finished loading the plugins (.esp/.esm).
            mrt::razor::load_forms();
            mrt::daedric_voices::detect();
            break;

        case SKSE::MessagingInterface::kPreLoadGame:
            mrt::save_data::set_game_loaded(false);
            break;

        case SKSE::MessagingInterface::kPostLoadGame:
            mrt::save_data::on_game_loaded();
            mrt::save_data::set_game_loaded(true);
            break;

        case SKSE::MessagingInterface::kNewGame:
            mrt::save_data::on_new_game();
            mrt::save_data::set_game_loaded(true);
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
    SKSE::log::info("mehrunes reward thee (skse) started");

    mrt::settings::load();
    mrt::save_data::register_callbacks();
    mrt::razor::install_hook();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
