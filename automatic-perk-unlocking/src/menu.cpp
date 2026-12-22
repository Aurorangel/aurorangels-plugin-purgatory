#include "pch.h"

#include "menu.h"
#include "perk_table.h"
#include "perk_unlocker.h"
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

namespace apu::menu
{
    namespace
    {
        // draws the page. the framework calls this every frame while the menu is open.
        // same options and help texts as the original mcm.
        void __stdcall render()
        {
            // --- one toggle per tree ---
            for (std::size_t i = 0; i < skill_trees.size(); ++i) {
                const auto name = skill_trees[i].name.data();  // literal text, null-terminated
                bool enabled = settings::is_skill_enabled(i);
                if (ImGuiMCP::Checkbox(name, &enabled)) {
                    settings::set_skill_enabled(i, enabled);
                }
                ImGuiMCP::SetItemTooltip("toggles whether perks in the %s perk tree will be automatically unlocked", name);
            }

            ImGuiMCP::Separator();

            // --- perk points mode ---
            // internal values stay the same as before (so existing inis keep working):
            // 0 = disabled (always 0 points), -1 = normal perk points (feature off), 1 = infinite perk points.
            struct option { int value; const char* label; };
            static constexpr option options[] = {
                { 0, "disabled" }, { -1, "normal perk points" }, { 1, "infinite perk points" },
            };
            const int perk_points = settings::get_perk_points();
            const char* preview = options[1].label;
            for (const auto& o : options) {
                if (o.value == perk_points) {
                    preview = o.label;
                }
            }
            if (ImGuiMCP::BeginCombo("perk points", preview)) {
                for (const auto& o : options) {
                    if (ImGuiMCP::Selectable(o.label, o.value == perk_points)) {
                        settings::set_perk_points(o.value);
                    }
                }
                ImGuiMCP::EndCombo();
            }
            ImGuiMCP::SetItemTooltip("disabled: no perk points at all. normal perk points: the mod does not touch "
                                     "perk points. infinite perk points: always 1 perk point available.");

            ImGuiMCP::Separator();

            // --- initialization (once per save) ---
            if (!perk_unlocker::is_game_loaded()) {
                ImGuiMCP::TextDisabled("load a save to initialize apu.");
            } else if (save_data::is_initialized()) {
                // the button disappears after initializing, like in the original mcm. only this note stays.
                ImGuiMCP::TextDisabled("apu has already been initialized in this save.");
            } else if (perk_unlocker::is_initialize_pending()) {
                ImGuiMCP::TextDisabled("initializing.");
                ImGuiMCP::SetItemTooltip("you'll be informed when apu has finished initializing.");
            } else {
                if (ImGuiMCP::Button("initialize")) {
                    perk_unlocker::request_initialize();
                }
                ImGuiMCP::SetItemTooltip("click this when you've disabled any necessary perk trees to start the mod.");
            }
        }
    }

    void register_menu()
    {
        // checks whether the framework is loaded in memory (IsInstalled() looks for the file
        // through a relative path and can be wrong under mo2).
        if (!GetMenuFrameworkModule()) {
            SKSE::log::warn("skse menu framework is not loaded. the apu menu will not be shown.");
            return;
        }
        SKSEMenuFramework::SetSection("automatic perk unlocking");
        SKSEMenuFramework::AddSectionItem("settings", render);
        SKSE::log::info("menu registered in skse menu framework.");
    }
}
