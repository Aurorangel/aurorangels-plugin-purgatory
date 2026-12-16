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
// eclipse sky - skse plugin
//
// what it does:
//  - masser and secunda can really pass in front of the sun (drawing order kept sun, masser, secunda).
//  - the sky is read live: the covered part of the sun dims the daylight.
//  - eclipses are forecast ahead from moon mod's own formulas and the paths set in the sky.
//    if the paths never meet, there is no eclipse.
//  - the forecast is exported (file + EclipseSky_GetDay) for the calendar wait menu.
//
// needs moon mod. community shaders is optional. no .esp, no papyrus. menu: skse menu framework.

#include "pch.h"

#include "menu.h"
#include "predict.h"
#include "settings.h"
#include "sky.h"

namespace
{
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostLoad:
            es::menu::register_menu();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            es::sky::install();
            break;

        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            es::predict::request_rebuild();  // done on the next sky update
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);  // sets up skse and the log (eclipsesky.log)
    SKSE::log::info("eclipse sky (skse) started");

    es::settings::load();

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
