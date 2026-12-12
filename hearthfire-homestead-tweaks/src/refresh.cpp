#include "pch.h"

#include "refresh.h"
#include "scripts.h"

#include <chrono>
#include <thread>

namespace hht::refresh
{
    namespace
    {
        // how often the planters are checked, in game days: every 10 in-game minutes, so a
        // plant shows up at most 10 minutes after its time (the shortest grow time is 1 hour).
        constexpr float check_step = 1.0f / (24.0f * 6.0f);
        constexpr auto  poll_every = std::chrono::seconds(2);  // real time

        struct entry
        {
            RE::FormID  target{ 0 };
            std::string script;
            std::string function;
        };

        std::mutex                            g_lock;
        std::unordered_map<RE::FormID, entry> g_refs;  // by anchor
        float                                 g_last_check{ -1.0f };
        int                                   g_last_logged{ -1 };

        float days_passed()
        {
            auto* calendar = RE::Calendar::GetSingleton();
            return calendar ? calendar->GetDaysPassed() : 0.0f;
        }

        bool is_loaded(RE::TESObjectREFR* a_ref)
        {
            auto* cell = a_ref ? a_ref->GetParentCell() : nullptr;
            return cell && cell->IsAttached();
        }

        // runs on the game's main thread.
        void update(bool a_force)
        {
            const float now = days_passed();
            std::vector<std::pair<RE::FormID, entry>> refs;
            {
                std::scoped_lock guard(g_lock);
                if (g_refs.empty()) {
                    g_last_check = now;
                    return;
                }
                // also runs when the clock went back (a save from the past was loaded).
                if (!a_force && g_last_check >= 0.0f && now >= g_last_check && now - g_last_check < check_step) {
                    return;
                }
                g_last_check = now;
                refs.assign(g_refs.begin(), g_refs.end());
            }

            int called = 0;
            int failed = 0;
            for (const auto& [anchor_id, info] : refs) {
                auto* anchor = RE::TESForm::LookupByID<RE::TESObjectREFR>(anchor_id);
                if (!is_loaded(anchor)) {
                    continue;  // you are not near it: vanilla checks it when it loads again
                }
                auto* target = RE::TESForm::LookupByID<RE::TESObjectREFR>(info.target);
                if (target && scripts::call(target, info.script, info.function)) {
                    ++called;
                } else {
                    ++failed;
                    SKSE::log::warn("refresh: could not call {}.{}() on {:08X} (anchor {:08X}).", info.script,
                        info.function, info.target, anchor_id);
                }
            }

            // logs when something changes, not every 10 minutes.
            const int total = called + failed;
            if (a_force || total != g_last_logged) {
                g_last_logged = total;
                SKSE::log::info("refresh: day {:.3f}, {} checked ({} failed){}.", now, called, failed,
                    a_force ? ", after waiting" : "");
            }
        }

        class menu_sink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            static menu_sink* get()
            {
                static menu_sink singleton;
                return std::addressof(singleton);
            }

            // waited or slept: check right away, without waiting for the timer.
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event,
                RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (a_event && !a_event->opening &&
                    std::string_view{ a_event->menuName.c_str() } == RE::SleepWaitMenu::MENU_NAME) {
                    SKSE::GetTaskInterface()->AddTask([] { update(true); });
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            menu_sink() = default;
        };
    }

    void track(RE::TESObjectREFR* a_anchor, RE::TESObjectREFR* a_target, std::string_view a_script,
        std::string_view a_function)
    {
        if (!a_anchor || !a_target) {
            return;
        }
        std::scoped_lock guard(g_lock);
        const auto [it, added] = g_refs.insert_or_assign(a_anchor->GetFormID(),
            entry{ a_target->GetFormID(), std::string(a_script), std::string(a_function) });
        if (added) {
            SKSE::log::info("refresh: watching {:08X} -> {:08X} ({}), {} in total.", a_anchor->GetFormID(),
                a_target->GetFormID(), a_script, g_refs.size());
        }
    }

    void untrack(RE::FormID a_anchor)
    {
        std::scoped_lock guard(g_lock);
        g_refs.erase(a_anchor);
    }

    void clear()
    {
        std::scoped_lock guard(g_lock);
        g_refs.clear();
        g_last_check = -1.0f;
        g_last_logged = -1;
    }

    void start()
    {
        if (auto* ui = RE::UI::GetSingleton()) {
            ui->AddEventSink<RE::MenuOpenCloseEvent>(menu_sink::get());
        }
        // a small timer: every few real seconds it asks the main thread to look at the
        // clock. the scripts are only called when 10 in-game minutes have passed.
        std::thread([] {
            for (;;) {
                std::this_thread::sleep_for(poll_every);
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([] { update(false); });
                }
            }
        }).detach();
        SKSE::log::info("refresh: planters update every 10 game minutes and after waiting / sleeping.");
    }
}
