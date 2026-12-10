#include "pch.h"

#include "unlocker.h"
#include "scanner.h"
#include "settings.h"

namespace learnallenchants::unlocker
{
    namespace
    {
        std::atomic<state>       g_state{ state::idle };
        std::atomic_bool         g_stop{ false };
        std::atomic_bool         g_analyzing{ false };
        std::atomic<std::size_t> g_total{ 0 };
        std::atomic<std::size_t> g_done{ 0 };

        // only touched on the game's main thread.
        std::vector<RE::FormID> g_queue;
        std::size_t             g_next{ 0 };

        // runs a function on the game's main thread and waits (up to 30 s) for it to finish.
        bool run_on_main(std::function<void()> a_fn)
        {
            auto promise = std::make_shared<std::promise<void>>();
            auto future = promise->get_future();
            SKSE::GetTaskInterface()->AddTask([fn = std::move(a_fn), promise]() {
                fn();
                promise->set_value();
            });
            return future.wait_for(30s) == std::future_status::ready;
        }

        // main thread: learns the next a_count enchantments of the queue.
        void process_batch(int a_count)
        {
            for (int i = 0; i < a_count && g_next < g_queue.size(); ++i) {
                const auto id = g_queue[g_next++];
                ++g_done;

                auto* ench = RE::TESForm::LookupByID<RE::EnchantmentItem>(id);
                if (!ench) {
                    continue;
                }

                // same as disenchanting: set the "known" flag and mark the form as changed,
                // so the save game stores it.
                ench->formFlags |= RE::TESForm::RecordFlags::kKnown;
                ench->AddChange(RE::TESForm::ChangeFlags::kFlags);

                const auto* file = ench->GetFile(0);
                SKSE::log::info("learned: {:08X} '{}' ({})", id, ench->GetName(), file ? file->GetFilename() : "?"sv);
            }
        }

        // background thread.
        void worker(int a_batch, int a_interval_ms, bool a_strict)
        {
            const bool scanned = run_on_main([a_strict] {
                g_queue = scanner::scan(false, a_strict);
                g_next = 0;
                g_total = g_queue.size();
            });
            if (!scanned) {
                SKSE::log::error("the scan did not finish in time, aborting.");
                g_state = state::idle;
                return;
            }

            while (!g_stop && g_done < g_total) {
                if (!run_on_main([a_batch] { process_batch(a_batch); })) {
                    SKSE::log::error("a step did not finish in time, aborting.");
                    g_state = state::stopped;
                    return;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(a_interval_ms));
            }

            SKSE::log::info("{}: {} of {} processed.", g_stop ? "stopped" : "finished", g_done.load(), g_total.load());
            g_state = g_stop ? state::stopped : state::done;
        }
    }

    void start()
    {
        if (g_analyzing) {
            return;
        }
        auto expected = g_state.load();
        if (expected == state::running || !g_state.compare_exchange_strong(expected, state::running)) {
            return;
        }

        g_stop = false;
        g_done = 0;
        g_total = 0;
        std::thread(worker, settings::get_batch_size(), settings::get_interval_ms(), settings::get_strict()).detach();
    }

    void stop()
    {
        g_stop = true;
    }

    void analyze()
    {
        if (g_state == state::running) {
            return;
        }
        bool expected = false;
        if (!g_analyzing.compare_exchange_strong(expected, true)) {
            return;
        }

        std::thread([strict = settings::get_strict()] {
            if (!run_on_main([strict] { scanner::scan(true, strict); })) {
                SKSE::log::error("analyze did not finish in time.");
            } else {
                SKSE::log::info("analyze finished, see the [report] lines above.");
            }
            g_analyzing = false;
        }).detach();
    }

    state       get_state() { return g_state.load(); }
    bool        is_analyzing() { return g_analyzing.load(); }
    std::size_t get_done() { return g_done.load(); }
    std::size_t get_total() { return g_total.load(); }
}
