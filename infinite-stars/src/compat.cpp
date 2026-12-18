#include "pch.h"

#include "compat.h"

namespace infinitestars::compat
{
    namespace
    {
        constexpr std::string_view asg_plugin = "AcquisitiveSoulGemMultithreaded.esp"sv;
        constexpr std::string_view yastm_plugin = "YASTM.esp"sv;

        bool g_asg_present{ false };
        bool g_asg_broken{ false };
        bool g_yastm_present{ false };

        // regular plugins and light (esl) plugins are kept in different lists by the game.
        const RE::TESFile* find_plugin(RE::TESDataHandler& a_data, std::string_view a_name)
        {
            if (auto file = a_data.LookupModByName(a_name)) {
                return file;
            }
            return a_data.LookupLoadedLightModByName(a_name);
        }
    }

    void detect()
    {
        g_asg_present = g_asg_broken = g_yastm_present = false;

        auto data_handler = RE::TESDataHandler::GetSingleton();
        if (!data_handler) {
            return;
        }

        if (auto asg = find_plugin(*data_handler, asg_plugin)) {
            g_asg_present = true;
            g_asg_broken = asg->IsLight();
        }
        if (find_plugin(*data_handler, yastm_plugin)) {
            g_yastm_present = true;
        }

        SKSE::log::info("acquisitive soul gems: {}. yastm: {}.",
            g_asg_present ? (g_asg_broken ? "found, but its esp is flagged esl (broken, see readme)" : "found") : "not found",
            g_yastm_present ? "found" : "not found");

        if (g_asg_broken) {
            SKSE::log::error("{} is flagged as light (esl). the original is a normal .esp. its scripts use the "
                             "original form ids, so the holder chest is missing and every soul gem and star that "
                             "asgm takes out of your inventory is destroyed.", asg_plugin);
        }
    }

    bool asg_present() { return g_asg_present; }
    bool asg_broken() { return g_asg_broken; }
    bool yastm_present() { return g_yastm_present; }

    int settle_ms() { return g_asg_present ? 1500 : 400; }
}
