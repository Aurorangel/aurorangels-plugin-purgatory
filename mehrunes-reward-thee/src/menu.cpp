#include "pch.h"

#include "menu.h"
#include "daedric_voices.h"
#include "razor.h"
#include "save_data.h"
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

namespace mrt::menu
{
    namespace
    {
        constexpr auto percent_format = "%.2f%%";
        constexpr auto slider_flags = ImGuiMCP::ImGuiSliderFlags_AlwaysClamp;

        // a 0-100 slider for an ini setting. ctrl + click lets the player type an exact value.
        // the value changes in memory while the slider moves; the ini is written once, when it is released.
        void ini_slider(const char* a_label, const char* a_tooltip, float (*a_get)(), void (*a_set)(float))
        {
            float value = a_get();
            if (ImGuiMCP::SliderFloat(a_label, &value, 0.0f, 100.0f, percent_format, slider_flags)) {
                a_set(value);
            }
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("%s", a_tooltip);
        }

        // every option starts locked, so nothing changes by accident.
        // only the render thread touches this, so it needs no atomic.
        bool g_unlocked = false;

        // draws the page. the framework calls this every frame while the menu is open.
        void __stdcall render()
        {
            if (!razor::is_hook_installed()) {
                ImGuiMCP::TextColored(ImGuiMCP::ImVec4{ 1.0f, 0.4f, 0.4f, 1.0f },
                    "the papyrus hook failed. the razor uses its papyrus script. see mehrunesrewardthee.log.");
                ImGuiMCP::Separator();
            }

            ImGuiMCP::Checkbox("unlock editing", &g_unlocked);
            ImGuiMCP::SetItemTooltip("the options below are locked until this is checked.");
            ImGuiMCP::Separator();

            ImGuiMCP::BeginDisabled(!g_unlocked);

            // --- current chance (this save) ---
            if (save_data::is_game_loaded()) {
                float chance = save_data::get_chance();
                if (ImGuiMCP::SliderFloat("current chance", &chance, 0.0f, 100.0f, percent_format, slider_flags)) {
                    save_data::set_chance(chance);
                }
                ImGuiMCP::SetItemTooltip("chance of an instant kill on each hit with mehrunes' razor, in this save. "
                                         "it rises after each instant kill while you carry the razor.");

            } else {
                ImGuiMCP::TextDisabled("load a save to see the current chance.");
            }

            ImGuiMCP::Separator();

            // --- global settings (ini) ---
            ini_slider("ceiling", "the current chance stops rising at this value.",
                settings::get_ceiling, settings::set_ceiling);
            ini_slider("increase per kill", "added to the current chance after each instant kill, while you carry the razor.",
                settings::get_increase, settings::set_increase);
            ini_slider("starting chance", "chance of a new game, and the value used by the debug reset. "
                                          "it does not change the current chance of a loaded save: use \"current chance\" for that.",
                settings::get_starting_chance, settings::set_starting_chance);

            ImGuiMCP::Separator();

            // --- daedric voices ---
            if (daedric_voices::is_detected()) {
                ImGuiMCP::Text("daedric voices: detected");
                bool voice = settings::is_dagon_voice_enabled();
                if (ImGuiMCP::Checkbox("dagon speaks after an instant kill", &voice)) {
                    settings::set_dagon_voice_enabled(voice);
                    settings::save();
                }
                ImGuiMCP::SetItemTooltip("plays one of dagon's kill lines from daedric voices after each instant kill.");
            } else {
                ImGuiMCP::TextDisabled("daedric voices: not detected");
            }

            ImGuiMCP::EndDisabled();

            // footnote
            ImGuiMCP::Separator();
            ImGuiMCP::TextDisabled("note: the original value of the chance is 1%%.");
        }
    }

    namespace
    {
        // debug page: the reset button only works after its checkbox is checked.
        bool g_reset_enabled = false;

        void __stdcall render_debug()
        {
            if (!save_data::is_game_loaded()) {
                ImGuiMCP::TextDisabled("load a save to use the debug options.");
                return;
            }

            ImGuiMCP::Checkbox("enable reset", &g_reset_enabled);
            ImGuiMCP::SetItemTooltip("unlocks the reset button below.");

            ImGuiMCP::BeginDisabled(!g_reset_enabled);
            if (ImGuiMCP::Button("reset mod state")) {
                save_data::reset();
                g_reset_enabled = false;  // locks the button again after one use
            }
            ImGuiMCP::SetItemTooltip("makes this save behave as if the mod had just been installed: "
                                     "reads the ini again and sets the current chance again "
                                     "(imported from MehrunesRewardThee.esp if it is active, otherwise the starting chance).");
            ImGuiMCP::EndDisabled();
        }
    }

    void register_menu()
    {
        // checks whether the framework is loaded in memory (IsInstalled() looks for the file
        // through a relative path and can be wrong under mo2).
        if (!GetMenuFrameworkModule()) {
            SKSE::log::warn("skse menu framework is not loaded. the mehrunes reward thee menu will not be shown.");
            return;
        }
        SKSEMenuFramework::SetSection("mehrunes reward thee");
        SKSEMenuFramework::AddSectionItem("settings", render);
        SKSEMenuFramework::AddSectionItem("debug", render_debug);
        SKSE::log::info("menu registered in skse menu framework.");
    }
}
