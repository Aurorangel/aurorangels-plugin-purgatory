#include "pch.h"

#include "menu.h"
#include "powers.h"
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

namespace unlimitedpowers::menu
{
    namespace
    {
        const char* status_text(powers::status a_state)
        {
            switch (a_state) {
            case powers::status::changed:        return "no limit";
            case powers::status::already_lesser: return "already had no limit";
            case powers::status::not_a_power:    return "not a power (skipped)";
            case powers::status::plugin_missing: return "plugin not loaded (skipped)";
            default:                             return "not found (check the id)";
            }
        }

        // draws the page. the framework calls this every frame while the menu is open.
        void __stdcall render()
        {
            bool all = settings::all_powers();
            if (ImGuiMCP::Checkbox("every power", &all)) {
                settings::set_all_powers(all);
                settings::save();
                powers::request_apply();  // works right away
            }
            ImGuiMCP::SetItemTooltip("every once-a-day power in the game has no limit (racial powers, word walls, etc.).");

            ImGuiMCP::SeparatorText("powers in the ini");
            const auto list = powers::snapshot();
            if (list.empty()) {
                ImGuiMCP::TextDisabled("no powers listed in unlimitedpowers.ini.");
            }
            for (const auto& l : list) {
                const auto& shown = l.game_name.empty() ? l.name : l.game_name;
                ImGuiMCP::BulletText("%s  -  %s", shown.c_str(), status_text(l.state));
                ImGuiMCP::SetItemTooltip("%s | 0x%06X", l.plugin.c_str(), l.local_id);
            }

            ImGuiMCP::Spacing();
            ImGuiMCP::Text("powers with no limit right now: %zu", powers::changed_count());
            ImGuiMCP::TextDisabled("to add a power, edit the [powers] list in unlimitedpowers.ini and restart the game.");
        }
    }

    void register_menu()
    {
        // checks whether the framework is loaded in memory (IsInstalled() looks for the file
        // through a relative path and can be wrong under mo2).
        if (!GetMenuFrameworkModule()) {
            SKSE::log::warn("skse menu framework is not loaded. the unlimited powers menu will not be shown; the ini still works.");
            return;
        }
        SKSEMenuFramework::SetSection("unlimited powers");
        SKSEMenuFramework::AddSectionItem("settings", render);
        SKSE::log::info("menu registered in skse menu framework.");
    }
}
