// copyright (c) 2026 aurorangel
// gpl-3.0-or-later. see LICENSE in the repo root.
//
// arcane mastery - skse plugin
// custom perk tree for new skill menu (nsm). the esl only holds the perks, the dll applies the effects.

#include "pch.h"

#include "effects.h"
#include "nsm.h"
#include "patch.h"
#include "tree.h"

namespace
{
    std::atomic_bool g_ready{ false };

    // a small loop on the game thread, about 4 times per second.
    void tick()
    {
        if (const auto tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask([] {
                if (g_ready) {
                    am::tree::sync_level();
                    am::effects::update();
                    am::patch::update();
                }
            });
        }
    }

    void on_message(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kDataLoaded:
            if (am::nsm::connect()) {
                am::effects::install();
                std::thread([] {
                    while (true) {
                        std::this_thread::sleep_for(250ms);
                        tick();
                    }
                }).detach();
            }
            break;
        case SKSE::MessagingInterface::kPreLoadGame:
            g_ready = false;
            am::tree::reset();
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            g_ready = true;
            am::patch::on_load();
            break;
        default:
            break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);
    SKSE::log::info("arcane mastery (skse) started");
    return SKSE::GetMessagingInterface()->RegisterListener(on_message);
}
