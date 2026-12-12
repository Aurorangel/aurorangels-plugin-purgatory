// hearthfire homestead tweaks - skse plugin
//
// what it does:
//  - planters (hearthfire and creation club farming): choose how many in-game hours seeds
//    take to grow and plants take to come back (whole hours, at least 1). planter messages can show in the corner of the
//    screen instead of message boxes, and the planter screen can close by itself after
//    you plant. (same features as "hearthfires - customizable fertile soil", without
//    its .esp and without replacing any script.)
//  - planters update while you are around (every 10 game minutes and after waiting / sleeping),
//    no need to leave and come back.
//  - fish hatchery: the fish breed over time, can leave roe (chance 0-100), up to a max
//    per kind, and you get them when you use the hatchery.
//
// no .esp, no papyrus file. the vanilla scripts stay; the plugin only changes their values.

#include "pch.h"

#include "hatchery.h"
#include "menu.h"
#include "planters.h"
#include "refresh.h"
#include "save_data.h"
#include "settings.h"

namespace
{
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            // every skse plugin is loaded: skse menu framework can be found now.
            hht::menu::register_menu();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            // the game finished loading the plugins: forms and events exist now.
            hht::hatchery::init();
            hht::planters::register_events();
            hht::hatchery::register_events();
            hht::refresh::start();
            break;

        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            // things already loaded around the player do not send a "cell loaded" event.
            hht::planters::reload_all();
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);  // sets up skse and the log (hearthfirehomesteadtweaks.log)
    SKSE::log::info("hearthfire homestead tweaks (skse) started");

    hht::settings::load();
    hht::save_data::register_callbacks();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
