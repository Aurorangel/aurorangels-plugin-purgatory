#include "pch.h"

#include "menu.h"
#include "predict.h"
#include "settings.h"
#include "sky.h"

// SKSE Menu Framework header (by Thiago099), from shared/include. it includes windows.h,
// so it comes after commonlib.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include "SKSEMenuFramework.h"

namespace es::menu
{
    namespace
    {
        // a slider that saves when you let go, and asks for a new forecast if it changes the sky maths.
        bool slider(const char* a_label, float& a_value, float a_min, float a_max, const char* a_format, bool a_forecast)
        {
            ImGuiMCP::SliderFloat(a_label, &a_value, a_min, a_max, a_format);
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                settings::save();
                if (a_forecast) {
                    predict::request_rebuild();
                }
                return true;
            }
            return false;
        }

        void __stdcall render_settings()
        {
            auto& s = settings::get();

            if (!sky::moon_mod_loaded()) {
                ImGuiMCP::TextColored(ImGuiMCP::ImVec4{ 0.95f, 0.38f, 0.32f, 1.0f }, "%s", "moon mod is not installed: eclipse sky is off.");
            }
            ImGuiMCP::TextDisabled("community shaders: %s", sky::community_shaders_loaded() ? "found" : "not found");

            ImGuiMCP::SeparatorText("eclipse");
            if (ImGuiMCP::Checkbox("force drawing order", &s.force_order)) {
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("keeps the sun first, then masser, then secunda, so the moons can pass in front of the sun.");
            if (ImGuiMCP::Checkbox("dim the daylight", &s.dim)) {
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("the light of the sun goes down with the part of the sun that is covered.");
            slider("dimming strength", s.dim_strength, 0.0f, 1.0f, "%.2f", false);
            if (ImGuiMCP::Checkbox("log when a moon is close to the sun", &s.log_live)) {
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("one line per second in the log, to check the numbers.");

            ImGuiMCP::SeparatorText("right now");
            const auto live = sky::live();
            if (live.valid) {
                ImGuiMCP::Text("sun covered: %.0f%%", live.cover * 100.0f);
                ImGuiMCP::Text("masser: %.1f degrees from the sun", live.masser_distance);
                ImGuiMCP::Text("secunda: %.1f degrees from the sun", live.secunda_distance);
            } else {
                ImGuiMCP::TextDisabled("%s", "the sky has not been read yet (exterior needed).");
            }

            ImGuiMCP::SeparatorText("sky (for the forecast)");
            slider("sun size", s.sun_radius, 0.5f, 6.0f, "%.1f degrees", true);
            slider("masser size", s.masser_radius, 0.5f, 6.0f, "%.1f degrees", true);
            slider("secunda size", s.secunda_radius, 0.5f, 6.0f, "%.1f degrees", true);
            ImGuiMCP::SetItemTooltip("radius. only used until the real sizes are read from the sky.");
            slider("masser path distance", s.masser_lateral, 0.0f, 30.0f, "%.1f degrees", true);
            slider("secunda path distance", s.secunda_lateral, 0.0f, 30.0f, "%.1f degrees", true);
            ImGuiMCP::SetItemTooltip("how far the moon passes from the sun when they line up. 0 = straight through the sun. change it if you use another sun path (community shaders sky sync).");
            slider("moon horizon", s.moon_horizon, -180.0f, 180.0f, "%.0f degrees", true);
            ImGuiMCP::SetItemTooltip("same as the horizon setting of the calendar wait menu.");
            if (ImGuiMCP::Button("recalculate forecast")) {
                predict::request_rebuild();
            }

            ImGuiMCP::SeparatorText("next eclipses");
            const auto list = predict::list();
            if (list.empty()) {
                ImGuiMCP::TextDisabled("%s", "none in the days checked. with these paths the moons never reach the sun.");
            }
            int shown = 0;
            for (const auto& e : list) {
                if (++shown > 8) {
                    break;
                }
                const char* kind = e.kind == predict::Kind::kTotal ? "total" : e.kind == predict::Kind::kAnnular ? "annular" : "partial";
                ImGuiMCP::Text("day %d, %02d:%02d - %s, %s, %.0f%%", e.day, e.minute / 60, e.minute % 60, e.masser ? "masser" : "secunda", kind, e.cover * 100.0f);
            }
        }
    }

    void register_menu()
    {
        if (!GetMenuFrameworkModule()) {
            return;
        }
        SKSEMenuFramework::SetSection("eclipse sky");
        SKSEMenuFramework::AddSectionItem("settings", render_settings);
        SKSE::log::info("menu registered in skse menu framework.");
    }
}
