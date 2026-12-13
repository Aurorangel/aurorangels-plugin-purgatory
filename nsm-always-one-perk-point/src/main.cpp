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
// nsm always one perk point - skse plugin
//
// what it does:
//  - the player always has at least 1 perk point in new skill menu (nsm).
//  - if the balance is below 1, it is set to exactly 1. if it is 1 or more, nothing changes.
//
// when it checks:
//  1. when a save is loaded or a new game starts.
//  2. whenever a menu opens (covers the nsm menu, whatever its name is).
//  3. right after a perk is bought (nsm event "NSM_PerkAquired"), and again on the next frame.
//
// no .esp, no papyrus, no settings.

#include "pch.h"

#include "nsm.h"

namespace
{
    std::atomic_bool g_game_ready{ false };

    void ensure_one_perk_point(std::string_view a_reason)
    {
        const auto api = nsmaopp::nsm::api();
        if (!api || !g_game_ready) {
            return;
        }

        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return;
        }

        const auto player_id = player->GetFormID();
        const int  points = api->GetActorPerkPoints(player_id);
        if (points >= 1) {
            return;
        }

        const int result = api->ModActorPerkPoints(player_id, 1 - points);
        SKSE::log::info("[{}] perk points: {} -> {}", a_reason, points, result);
    }

    // menus that open outside gameplay or all the time: no need to check.
    bool is_ignored_menu(std::string_view a_name)
    {
        return a_name == RE::LoadingMenu::MENU_NAME ||
               a_name == RE::MainMenu::MENU_NAME ||
               a_name == RE::FaderMenu::MENU_NAME ||
               a_name == RE::CursorMenu::MENU_NAME ||
               a_name == RE::HUDMenu::MENU_NAME;
    }

    class menu_sink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
    {
    public:
        static menu_sink* get()
        {
            static menu_sink singleton;
            return &singleton;
        }

        RE::BSEventNotifyControl ProcessEvent(
            const RE::MenuOpenCloseEvent* a_event,
            RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
        {
            if (a_event && a_event->opening) {
                const std::string_view name = a_event->menuName.c_str();
                if (!is_ignored_menu(name)) {
                    ensure_one_perk_point(name);
                }
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    class mod_event_sink final : public RE::BSTEventSink<SKSE::ModCallbackEvent>
    {
    public:
        static mod_event_sink* get()
        {
            static mod_event_sink singleton;
            return &singleton;
        }

        RE::BSEventNotifyControl ProcessEvent(
            const SKSE::ModCallbackEvent* a_event,
            RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
        {
            // the event name is spelled exactly like this in the nsm api ("Aquired").
            if (!a_event || std::string_view(a_event->eventName.c_str()) != "NSM_PerkAquired"sv) {
                return RE::BSEventNotifyControl::kContinue;
            }

            // player only. if nsm does not send the actor, assume the player.
            const auto player = RE::PlayerCharacter::GetSingleton();
            if (a_event->sender && player && a_event->sender->GetFormID() != player->GetFormID()) {
                return RE::BSEventNotifyControl::kContinue;
            }

            ensure_one_perk_point("perk bought"sv);

            // extra safety: if nsm takes the point after sending the event,
            // the check on the next frame gives it back.
            if (const auto tasks = SKSE::GetTaskInterface()) {
                tasks->AddTask([] { ensure_one_perk_point("perk bought, next frame"sv); });
            }

            return RE::BSEventNotifyControl::kContinue;
        }
    };

    // skse calls this function at key moments of the game.
    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kDataLoaded:
            if (nsmaopp::nsm::connect()) {
                if (const auto ui = RE::UI::GetSingleton()) {
                    ui->AddEventSink<RE::MenuOpenCloseEvent>(menu_sink::get());
                }
                if (const auto mod_events = SKSE::GetModCallbackEventSource()) {
                    mod_events->AddEventSink(mod_event_sink::get());
                }
                SKSE::log::info("events registered");
            }
            break;

        case SKSE::MessagingInterface::kPreLoadGame:
            g_game_ready = false;
            break;

        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            g_game_ready = true;
            ensure_one_perk_point("game loaded"sv);
            break;

        default:
            break;
        }
    }
}

// entry point: skse runs this when it loads the dll.
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    // sets up skse and the log (nsmalwaysoneperkpoint.log).
    SKSE::Init(a_skse);
    SKSE::log::info("nsm always one perk point (skse) started");

    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
