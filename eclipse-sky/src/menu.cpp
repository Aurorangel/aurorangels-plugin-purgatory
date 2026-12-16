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
            ImGuiMCP::SetItemTooltip("the light of the sun goes down with the part of its disc that is covered (calculated from the area, no manual strength).");
            if (ImGuiMCP::Checkbox("show the moons by day when eclipsing", &s.show_moons)) {
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("the game fades the moons out in daylight: this keeps a moon fully visible while it is on the sun.");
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

            ImGuiMCP::SeparatorText("test the dimming");
            ImGuiMCP::SliderFloat("pretend the sun is covered", &s.test_cover, 0.0f, 1.0f, "%.2f");
            ImGuiMCP::SetItemTooltip("only to see if the daylight really goes down in your setup. put it back to 0 after the test.");

            ImGuiMCP::SeparatorText("sky (for the forecast)");
            ImGuiMCP::TextDisabled("sun path: %s", predict::sun_path_text().c_str());
            {
                static const char* names[] = { "from the community shaders file", "vanilla sun", "southern", "northern", "custom" };
                if (ImGuiMCP::SliderInt("sun path", &s.sun_mode, 0, 4, names[std::clamp(s.sun_mode, 0, 4)])) {
                    settings::save();
                    predict::request_rebuild();
                }
                ImGuiMCP::SetItemTooltip("pick the same one you use in community shaders' sky sync. 0 reads its saved file (the file only changes when you save the preset there). the eclipses need a sun path that leans south.");
                if (s.sun_mode == 4) {
                    slider("custom angle", s.sun_custom_angle, -90.0f, 90.0f, "%.0f degrees", true);
                    ImGuiMCP::SetItemTooltip("sky sync's CustomAngle: positive leans north, negative leans south.");
                }
            }
            ImGuiMCP::TextDisabled("moon angles: %s", predict::moon_calibration_text().c_str());
            ImGuiMCP::TextDisabled("sizes: %s", predict::size_text().c_str());
            if (ImGuiMCP::Checkbox("sizes from community shaders", &s.cs_sizes)) {
                settings::save();
                predict::request_rebuild();
            }
            ImGuiMCP::SetItemTooltip("on: when physical sky is on, its sizes for the sun and the moons are used. off, or without community shaders: the game's settings (fSunBaseSize, iMasserSize, iSecundaSize).");
            slider("sun size", s.sun_radius, 0.5f, 6.0f, "%.1f degrees", true);
            slider("masser size", s.masser_radius, 0.5f, 6.0f, "%.1f degrees", true);
            slider("secunda size", s.secunda_radius, 0.5f, 6.0f, "%.1f degrees", true);
            ImGuiMCP::SetItemTooltip("radius at the game's default sizes. the game's own size settings (fSunBaseSize, iMasserSize, iSecundaSize) scale it. the measured size from the sky wins when it can be read.");
            slider("masser path height", s.masser_tilt, -60.0f, 60.0f, "%.1f degrees", true);
            slider("secunda path height", s.secunda_tilt, -60.0f, 60.0f, "%.1f degrees", true);
            ImGuiMCP::SetItemTooltip("height of the moon's circle in the sky (+ north, - south). used until it is measured. the moon and the sun are always this far apart (path height difference): if it is bigger than their sizes added, there is no eclipse.");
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
