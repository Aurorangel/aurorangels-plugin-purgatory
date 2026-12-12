// infinite merchant gold - skse plugin
//
// what it does:
//  - merchants you invested in (speech perk "investor") never run out of gold. every time
//    you talk to them, open the barter menu or gold changes hands, their gold is set to the
//    amount in the ini (30000 by default): topped up after you sell, trimmed after you buy,
//    so it never goes over the vanilla ~30000 bug.
//  - invested merchants are found on their own: no keyword, faction or patch needed.
//  - the barter menu shows "infinite" instead of the merchant's gold (can be turned off).
//  - optional: every merchant, invested or not (menu or ini).
//
// no .esp, no papyrus, no engine hooks. the only thing saved is the gold in the chest.

#include "pch.h"

#include "gold.h"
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
            infinitemerchantgold::menu::register_menu();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            // the game finished loading the plugins. menus and events exist now.
            infinitemerchantgold::gold::register_events();
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);  // sets up skse and the log (infinitemerchantgold.log)
    SKSE::log::info("infinite merchant gold (skse) started");

    infinitemerchantgold::settings::load();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
