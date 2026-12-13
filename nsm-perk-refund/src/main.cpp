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
// nsm perk refund - skse plugin (prototype)
//
// what it does:
//  - in new skill menu (nsm), right click a perk you own to remove it and get its perk points
//    (and nsm custom resources) back.
//  - the perk is really removed from the character (same as the console's removeperk), and nsm
//    forgets the purchase, so it does not come back when a save is loaded.
//  - perks below it that need it are removed (and refunded) too.
//  - a perk with 2 or more tiers owned shows a small box: remove one tier or the whole perk.
//
// needs: new skill menu (api v4 or newer) and prisma ui.
// no .esp, no papyrus.

#include "pch.h"

#include "nsm.h"
#include "prisma.h"

namespace
{
    // skse calls this function at key moments of the game.
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            // every skse plugin is loaded: prisma ui can be found now. nsm creates its page later,
            // the first time the menu opens.
            nsmperkrefund::prisma::install();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            nsmperkrefund::nsm::connect();
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);  // sets up skse and the log (nsmperkrefund.log)
    SKSE::log::info("nsm perk refund (skse) started");

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
