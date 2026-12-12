// calendar wait menu - skse plugin
//
// what it does:
//  - the wait menu (T) and the sleep menu (bed) become a calendar with a clock.
//  - wait (or sleep) some hours, or until any date and time ahead. never back in time.
//  - notes, reminders and alarms on any day. alarms pause waiting / sleeping at their time.
//  - masser and secunda phases on every day, read from moon mod, with lunar alignments.
//  - lore holidays (editable file) and the season of each month.
//  - missives: delivery deadlines show on the calendar and in a box over the world map.
//
// no .esp, no papyrus, no .swf. drawn with skse menu framework, so it works with any ui theme
// (vanilla, skyui, edge ui...). notes are kept in their own file per character, not in the save.

#include "pch.h"

#include "events.h"
#include "hook.h"
#include "menu.h"
#include "moons.h"
#include "notes.h"
#include "settings.h"
#include "window.h"

namespace
{
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            // every skse plugin is loaded: skse menu framework can be found now.
            cwm::menu::register_menu();
            cwm::window::init();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            // the game finished loading the plugins: menus and forms exist now.
            cwm::hook::register_events();
            cwm::moons::load();
            cwm::events::load();
            break;

        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            cwm::window::set_game_loaded(true);
            cwm::notes::load_file();
            cwm::hook::check_conflicts();
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);  // sets up skse and the log (calendarwaitmenu.log)
    SKSE::log::info("calendar wait menu (skse) started");

    cwm::settings::load();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
