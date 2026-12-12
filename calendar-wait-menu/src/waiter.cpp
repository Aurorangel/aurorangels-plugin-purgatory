#include "pch.h"

#include "date.h"
#include "notes.h"
#include "settings.h"
#include "waiter.h"

namespace cwm::waiter
{
    namespace
    {
        constexpr int    max_hours_per_wait = 24;  // vanilla limit for one wait
        constexpr double minute_epsilon = 0.5;     // under half a minute counts as "there"
        constexpr int    stuck_limit = 600;        // frames without the clock moving before giving up

        std::atomic<State> g_state{ State::kIdle };
        std::atomic_bool   g_task_pending{ false };
        std::atomic_bool   g_sleeping{ false };
        std::atomic_bool   g_cancel{ false };
        std::atomic_bool   g_ran{ false };
        std::atomic<double> g_target{ 0.0 };

        std::mutex  g_alarm_lock;
        std::string g_alarm_text;

        // main thread only
        double g_last_time = 0.0;
        int    g_stuck_frames = 0;

        // the game's wait sends "sleep started / stopped" events. the vanilla rest script
        // (PlayerSleepQuestScript) gives rested / well rested on "sleep stopped", so a plain wait
        // would give the bonus too. while we wait (not sleep), these events are stopped before
        // any script sees them, like the vanilla wait menu does.
        std::atomic_bool g_block_sleep_events{ false };

        // sleeping: the rest script and other mods react to "sleep stopped". if the game didn't
        // send it for our sleep (it did not, in testing), we send it ourselves once the sleep is
        // over, so rested / well rested / lover's comfort and the rest work like vanilla.
        std::atomic_bool g_sleep_ran{ false };      // the game slept at least one hour for us
        std::atomic_bool g_stop_seen{ false };      // the game sent "sleep stopped" by itself
        std::atomic_bool g_sleep_cancelled{ false };

        template <class T>
        class SleepEventBlocker final : public RE::BSTEventSink<T>
        {
        public:
            static SleepEventBlocker* get()
            {
                static SleepEventBlocker instance;
                return &instance;
            }

            RE::BSEventNotifyControl ProcessEvent(const T*, RE::BSTEventSource<T>*) override
            {
                if (g_block_sleep_events) {
                    return RE::BSEventNotifyControl::kStop;
                }
                if constexpr (std::is_same_v<T, RE::TESSleepStopEvent>) {
                    if (g_sleep_ran) {
                        g_stop_seen = true;
                        SKSE::log::info("the game sent \"sleep stopped\".");
                    }
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            // our sink must be the first one, otherwise papyrus gets the event before we stop it.
            static void put_first()
            {
                auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
                if (!holder) {
                    return;
                }
                auto* source = holder->GetEventSource<T>();
                if (!source) {
                    return;
                }
                source->AddEventSink(get());
                RE::BSSpinLockGuard locker(source->lock);
                auto&               sinks = source->sinks;
                const auto          it = std::find(sinks.begin(), sinks.end(), get());
                if (it != sinks.end() && it != sinks.begin()) {
                    std::rotate(sinks.begin(), it, it + 1);
                }
            }
        };

        void block_sleep_events(bool a_block)
        {
            // always in place: while sleeping it only watches for "sleep stopped".
            SleepEventBlocker<RE::TESSleepStartEvent>::put_first();
            SleepEventBlocker<RE::TESSleepStopEvent>::put_first();
            g_block_sleep_events = a_block;
        }

        // the sleep is over: if the game didn't say so, tell the scripts ourselves.
        void send_sleep_stop_if_missing()
        {
            if (!g_sleep_ran.exchange(false)) {
                return;
            }
            if (g_stop_seen.exchange(false)) {
                return;
            }
            auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
            auto* source = holder ? holder->GetEventSource<RE::TESSleepStopEvent>() : nullptr;
            if (!source) {
                return;
            }
            const bool interrupted = g_sleep_cancelled.exchange(false);
            SKSE::GetTaskInterface()->AddTask([source, interrupted]() {
                RE::TESSleepStopEvent event{ interrupted };
                source->SendEvent(std::addressof(event));
                SKSE::log::info("sent \"sleep stopped\" (interrupted: {}).", interrupted);
            });
        }

        RE::PlayerCharacter::INFO_RUNTIME_DATA* player_info()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            return player ? &player->GetInfoRuntimeData() : nullptr;
        }

        bool engine_busy()
        {
            const auto* info = player_info();
            return info && info->sleepSeconds > 0;
        }

        // adds minutes straight to the clock (less than an hour, always forward).
        void add_minutes(double a_minutes)
        {
            auto* calendar = RE::Calendar::GetSingleton();
            if (!calendar || !calendar->gameHour || !calendar->gameDaysPassed || a_minutes <= 0.0) {
                return;
            }
            calendar->gameHour->value += static_cast<float>(a_minutes / 60.0);
            calendar->gameDaysPassed->value += static_cast<float>(a_minutes / date::minutes_per_day);
        }

        void start_engine(int a_hours)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* info = player_info();
            if (!player || !info) {
                return;
            }
            if (g_sleeping) {
                g_sleep_ran = true;
            }
            player->StartSleeping(a_hours);
            if (info->sleepSeconds == 0) {
                // safety net: make sure the countdown is set.
                info->hoursToSleep = a_hours;
                info->sleepSeconds = static_cast<std::uint32_t>(a_hours) * 3600u;
            }
        }

        // game ticks per frame: vanilla speed for one day, faster for long waits.
        int ticks_per_frame(double a_remaining_minutes)
        {
            const double days = a_remaining_minutes / date::minutes_per_day;
            const double ticks = (std::max)(1.0, std::ceil(days)) * settings::wait_speed();
            return std::clamp(static_cast<int>(std::lround(ticks)), 1, 200);
        }

        void finish(State a_state)
        {
            g_state = a_state;
            g_stuck_frames = 0;
            // sleep events stay blocked until the window closes (reset), in case the game
            // sends the last one a little late.
        }

        // one step of the wait. runs on the main thread.
        void step()
        {
            if (g_state != State::kRunning) {
                return;
            }

            // the player changed their mind: end the game's wait where it is.
            if (g_cancel.exchange(false)) {
                if (engine_busy()) {
                    auto* info = player_info();
                    info->sleepSeconds = 1;  // the next tick uses it up and ends the wait normally
                    RE::PlayerCharacter::GetSingleton()->AdvanceSleepWaitTick();
                }
                if (g_sleeping) {
                    g_sleep_cancelled = true;
                }
                SKSE::log::info("wait cancelled.");
                g_stuck_frames = 0;
                g_state = State::kIdle;  // sleep events stay blocked until the window closes
                return;
            }
            const double now = date::now_minutes();
            const double target = g_target.load();

            // the clock must keep moving; if something blocks the wait, stop instead of hanging.
            if (std::abs(now - g_last_time) < 0.001) {
                if (++g_stuck_frames > stuck_limit) {
                    SKSE::log::warn("the wait stopped moving, giving up.");
                    finish(State::kFinished);
                    return;
                }
            } else {
                g_stuck_frames = 0;
                g_last_time = now;
            }

            // the game is in the middle of a wait: move it forward.
            if (engine_busy()) {
                auto*     player = RE::PlayerCharacter::GetSingleton();
                const int ticks = ticks_per_frame(target - now);
                for (int i = 0; i < ticks && engine_busy(); ++i) {
                    player->AdvanceSleepWaitTick();
                }
                return;
            }

            // between two waits: alarms first.
            notes::check_due(now, true);
            if (auto fired = notes::take_fired_alarms(); !fired.empty()) {
                std::string text;
                for (const auto& line : fired) {
                    text += text.empty() ? line : ", " + line;
                }
                // corner message, so it's clear the wait stopped because of an alarm.
                const auto message = std::format("{} paused by an alarm: {}", g_sleeping ? "sleep" : "wait", text);
                RE::SendHUDMessage::ShowHUDMessage(message.c_str());
                {
                    std::scoped_lock lock(g_alarm_lock);
                    g_alarm_text = std::move(text);
                }
                finish(State::kStoppedByAlarm);
                return;
            }

            const double remaining = target - now;
            if (remaining < minute_epsilon) {
                finish(State::kFinished);
                return;
            }

            // this part ends at the target or at the next alarm, whichever comes first.
            const double part_end = notes::next_alarm(now, target).value_or(target);
            const double part = part_end - now;

            const double whole_hours = std::floor(part / 60.0);
            const double minutes = part - whole_hours * 60.0;
            if (minutes >= minute_epsilon) {
                add_minutes(minutes);
                return;
            }
            if (whole_hours >= 1.0) {
                start_engine(static_cast<int>((std::min)(whole_hours, static_cast<double>(max_hours_per_wait))));
                return;
            }
            // less than half a minute left in this part: nudge the clock and go on.
            add_minutes(part);
        }
    }

    bool begin(double a_target, bool a_sleeping)
    {
        const double now = date::now_minutes();
        if (now <= 0.0 || a_target < now + minute_epsilon) {
            return false;  // never back in time
        }
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || engine_busy()) {
            return false;
        }
        g_target = a_target;
        g_sleeping = a_sleeping;
        g_cancel = false;
        g_ran = true;
        if (a_sleeping) {
            g_sleep_ran = false;
            g_stop_seen = false;
            g_sleep_cancelled = false;
        }
        block_sleep_events(!a_sleeping);
        g_last_time = now;
        g_stuck_frames = 0;
        g_state = State::kRunning;
        SKSE::log::info("{} for {}.", a_sleeping ? "sleeping" : "waiting", date::format_span(a_target - now));
        return true;
    }

    void frame()
    {
        if (g_state != State::kRunning || g_task_pending.exchange(true)) {
            return;
        }
        SKSE::GetTaskInterface()->AddTask([]() {
            step();
            g_task_pending = false;
        });
    }

    State  state() { return g_state.load(); }
    bool   sleeping() { return g_sleeping.load(); }
    double target() { return g_target.load(); }

    std::string alarm_text()
    {
        std::scoped_lock lock(g_alarm_lock);
        return g_alarm_text;
    }

    void resume()
    {
        if (g_state == State::kStoppedByAlarm) {
            g_stuck_frames = 0;
            block_sleep_events(!g_sleeping);
            g_state = State::kRunning;
        }
    }

    void cancel()
    {
        if (g_state == State::kRunning) {
            g_cancel = true;  // done on the main thread, in the next step
        }
    }

    void reset()
    {
        if (g_state != State::kRunning) {
            if (g_sleeping) {
                send_sleep_stop_if_missing();  // calendar closed (or "stop here"): the sleep is over
            }
            g_state = State::kIdle;
            g_block_sleep_events = false;
            g_ran = false;
        }
    }

    bool ran() { return g_ran.load(); }
}
