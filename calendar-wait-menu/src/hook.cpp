#include "pch.h"

#include "hook.h"
#include "missives.h"
#include "settings.h"
#include "waiter.h"
#include "window.h"

// windows.h after commonlib: GetModuleHandleW.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

namespace cwm::hook
{
    namespace
    {
        bool g_conflict = false;

        bool is_sleeping(RE::SleepWaitMenu* a_menu)
        {
            if (a_menu && a_menu->GetRuntimeData().isSleeping) {
                return true;
            }
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return false;
            }
            const auto state = player->AsActorState()->GetSitSleepState();
            return state == RE::SIT_SLEEP_STATE::kIsSleeping || state == RE::SIT_SLEEP_STATE::kWaitingForSleepAnim ||
                   state == RE::SIT_SLEEP_STATE::kWantToSleep;
        }

        class MenuWatcher final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            static MenuWatcher* get()
            {
                static MenuWatcher instance;
                return &instance;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }

                if (a_event->menuName == RE::MapMenu::MENU_NAME && a_event->opening) {
                    if (settings::missives_map_box()) {
                        missives::refresh();
                    }
                } else if (a_event->menuName == RE::SleepWaitMenu::MENU_NAME) {
                    if (a_event->opening) {
                        on_wait_menu_opened();
                    } else if (window::is_open() && waiter::state() != waiter::State::kRunning && !waiter::ran()) {
                        // the vanilla menu was closed (escape, tab...): close the calendar too.
                        // once a wait ran, the game closes that menu by itself: keep the calendar.
                        window::close();
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            static void on_wait_menu_opened()
            {
                if (!window::available()) {
                    return;
                }
                auto* ui = RE::UI::GetSingleton();
                RE::GPtr<RE::SleepWaitMenu> menu;
                if (ui) {
                    menu = ui->GetMenu<RE::SleepWaitMenu>();
                }
                const bool sleeping = is_sleeping(menu.get());
                if (sleeping ? !settings::replace_sleep() : !settings::replace_wait()) {
                    return;  // vanilla menu for this one
                }
                if (menu && menu->uiMovie) {
                    menu->uiMovie->SetVisible(false);  // hidden, not closed
                }
                window::open(sleeping);
            }
        };
    }

    void register_events()
    {
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(MenuWatcher::get());
            SKSE::log::info("watching the wait / sleep menu.");
        }
    }

    void check_conflicts()
    {
        if (g_conflict || !GetModuleHandleW(L"Modern-Wait-Menu.dll")) {
            return;
        }
        g_conflict = true;
        SKSE::log::warn("modern wait menu is loaded too. both change the wait menu: turn one of them off.");
        RE::SendHUDMessage::ShowHUDMessage("calendar wait menu: modern wait menu is also installed. turn one of them off.");
    }
}
