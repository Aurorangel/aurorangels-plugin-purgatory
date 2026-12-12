#include "pch.h"

#include "menu.h"
#include "missives.h"
#include "moons.h"
#include "settings.h"

// SKSE Menu Framework header (by Thiago099), from shared/include. it includes windows.h,
// so it comes after commonlib.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include "SKSEMenuFramework.h"

namespace cwm::menu
{
    namespace
    {
        void checkbox(const char* a_label, bool a_value, void (*a_set)(bool))
        {
            if (ImGuiMCP::Checkbox(a_label, &a_value)) {
                a_set(a_value);
                settings::save();
            }
        }

        void __stdcall render_settings()
        {
            ImGuiMCP::SeparatorText("calendar");
            checkbox("wait menu (T)", settings::replace_wait(), settings::set_replace_wait);
            ImGuiMCP::SetItemTooltip("the wait menu opens the calendar. off = vanilla wait menu.");
            checkbox("sleep menu (bed)", settings::replace_sleep(), settings::set_replace_sleep);
            ImGuiMCP::SetItemTooltip("sleeping in a bed opens the calendar. off = vanilla sleep menu.");

            float speed = settings::wait_speed();
            if (ImGuiMCP::SliderFloat("wait speed", &speed, settings::speed_min, settings::speed_max, "%.2fx")) {
                settings::set_wait_speed(speed);
            }
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("how fast time runs while you wait. 1x = like vanilla for one day; long waits speed up by themselves.");

            checkbox("reminder messages", settings::notifications(), settings::set_notifications);
            ImGuiMCP::SetItemTooltip("reminders and alarms show a message in the corner of the screen when their time comes.");

            checkbox("lock window in the middle", settings::window_pinned(), settings::set_window_pinned);
            ImGuiMCP::SetItemTooltip("same as the pin in the calendar's top right corner. off = you can drag the window.");

            ImGuiMCP::SeparatorText("moons");
            if (!moons::moon_mod_loaded()) {
                ImGuiMCP::TextColored(ImGuiMCP::ImVec4{ 0.95f, 0.38f, 0.32f, 1.0f }, "%s", "moon mod is not installed: it is needed for the moon phases.");
            }
            float horizon = settings::moon_horizon();
            if (ImGuiMCP::SliderFloat("horizon", &horizon, -180.0f, 180.0f, "%.0f degrees")) {
                settings::set_moon_horizon(horizon);
            }
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("if the calendar says a moon is up at night when it is not in the sky (or the other way around), move this. 0 = default.");

            int night_start = settings::night_start();
            if (ImGuiMCP::SliderInt("night starts", &night_start, 12, 23, "%d:00")) {
                settings::set_night_start(night_start);
            }
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("the hour the night begins. the moons of a day are checked from this hour to the end of the night. default 18:00.");

            int night_end = settings::night_end();
            if (ImGuiMCP::SliderInt("night ends", &night_end, 1, 12, "%d:00")) {
                settings::set_night_end(night_end);
            }
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("the hour the night ends, the next morning. default 6:00.");

            ImGuiMCP::SeparatorText("missives");
            if (!missives::installed()) {
                ImGuiMCP::TextDisabled("%s", "missives is not installed. these do nothing.");
            }
            checkbox("deadlines on the calendar", settings::missives_calendar(), settings::set_missives_calendar);
            ImGuiMCP::SetItemTooltip("missives delivery deadlines get a red dot on their day.");
            checkbox("deadlines on the world map", settings::missives_map_box(), settings::set_missives_map_box);
            ImGuiMCP::SetItemTooltip("a small box with the deadlines shows over the world map.");
        }
    }

    void register_menu()
    {
        if (!GetMenuFrameworkModule()) {
            return;
        }
        SKSEMenuFramework::SetSection("calendar wait menu");
        SKSEMenuFramework::AddSectionItem("settings", render_settings);
        SKSE::log::info("menu registered in skse menu framework.");
    }
}
