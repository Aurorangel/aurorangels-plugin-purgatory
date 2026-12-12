#include "pch.h"

#include "gold.h"
#include "menu.h"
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

namespace infinitemerchantgold::menu
{
    namespace
    {
        // draws the page. the framework calls this every frame while the menu is open.
        void __stdcall render()
        {
            bool enabled = settings::enabled();
            if (ImGuiMCP::Checkbox("enabled", &enabled)) {
                settings::set_enabled(enabled);
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("merchants you invested in always have gold when you trade.");

            int gold = settings::gold();
            if (ImGuiMCP::SliderInt("gold", &gold, settings::gold_min, settings::gold_max)) {
                settings::set_gold(gold);
            }
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                settings::save();  // saves once, when the slider is let go
            }
            ImGuiMCP::SetItemTooltip("how much gold the merchant has when you trade: topped up after you sell, trimmed after you buy. the game stops paying you above ~30000, so that is the max.");

            bool show = settings::show_infinite();
            if (ImGuiMCP::Checkbox("show infinite", &show)) {
                settings::set_show_infinite(show);
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("the barter menu shows \"infinite\" instead of the merchant's gold. the real gold is still counted behind it. takes effect the next time you open the barter menu.");

            bool all = settings::all_merchants();
            if (ImGuiMCP::Checkbox("every merchant", &all)) {
                settings::set_all_merchants(all);
                settings::save();
            }
            ImGuiMCP::SetItemTooltip("every merchant gets the gold, invested or not.");

            ImGuiMCP::SeparatorText("last merchant");
            const auto last = gold::last();
            if (last.name.empty()) {
                ImGuiMCP::TextDisabled("talk to a merchant to see it here.");
            } else {
                ImGuiMCP::Text("%s", last.name.c_str());
                ImGuiMCP::BulletText("invested: %s", last.invested ? "yes" : "no");
                if (last.gold_added > 0) {
                    ImGuiMCP::BulletText("gold: %d -> %d", last.gold_before, last.gold_before + last.gold_added);
                } else if (last.invested || settings::all_merchants()) {
                    ImGuiMCP::BulletText("gold: %d (already full)", last.gold_before);
                }
            }
        }
    }

    void register_menu()
    {
        // checks whether the framework is loaded in memory (IsInstalled() looks for the file
        // through a relative path and can be wrong under mo2).
        if (!GetMenuFrameworkModule()) {
            SKSE::log::warn("skse menu framework is not loaded. the menu will not be shown; the ini still works.");
            return;
        }
        SKSEMenuFramework::SetSection("infinite merchant gold");
        SKSEMenuFramework::AddSectionItem("settings", render);
        SKSE::log::info("menu registered in skse menu framework.");
    }
}
