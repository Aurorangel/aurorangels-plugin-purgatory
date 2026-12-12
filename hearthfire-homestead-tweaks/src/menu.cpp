#include "pch.h"

#include "hatchery.h"
#include "menu.h"
#include "planters.h"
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

namespace hht::menu
{
    namespace
    {
        // saves the ini and sends the new values to the planters / hatcheries loaded now.
        void commit()
        {
            settings::save();
            planters::apply_all();
        }

        bool checkbox(const char* a_label, bool a_value, void (*a_set)(bool))
        {
            if (ImGuiMCP::Checkbox(a_label, &a_value)) {
                a_set(a_value);
                commit();
                return true;
            }
            return false;
        }

        // whole in-game hours, from 1 (ctrl + click on the slider to type a number).
        void slider_hours(const char* a_label, int a_value, void (*a_set)(int))
        {
            if (ImGuiMCP::SliderInt(a_label, &a_value, settings::hours_min, settings::hours_max, "%d h")) {
                a_set(a_value);
            }
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                commit();  // saves once, when the slider is let go
            }
        }

        void slider_int(const char* a_label, int a_value, int a_min, int a_max, const char* a_format, void (*a_set)(int))
        {
            if (ImGuiMCP::SliderInt(a_label, &a_value, a_min, a_max, a_format)) {
                a_set(a_value);
            }
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                commit();
            }
        }

        void __stdcall render_planters()
        {
            slider_hours("grow time", settings::grow_hours(), settings::set_grow_hours);
            ImGuiMCP::SetItemTooltip("in-game hours a seed takes to grow after you plant it. vanilla: 24 h (1 day).");

            slider_hours("regrow time", settings::regrow_hours(), settings::set_regrow_hours);
            ImGuiMCP::SetItemTooltip("in-game hours for a plant to come back after you harvest it. vanilla: 72 h (3 days).");

            checkbox("notifications", settings::notifications(), settings::set_notifications);
            ImGuiMCP::SetItemTooltip("planter and hatchery messages show in the corner of the screen instead of a box to click.");

            checkbox("close inventory", settings::close_inventory(), settings::set_close_inventory);
            ImGuiMCP::SetItemTooltip("the planter (or hatchery) screen closes by itself after you put something in it.");

            ImGuiMCP::TextDisabled("works on hearthfire planters and creation club farm planters.");
            ImGuiMCP::TextDisabled("plants grow in front of you: checked every 10 game minutes and after you wait or sleep.");
        }

        void __stdcall render_hatchery()
        {
            checkbox("breeding", settings::hatchery_enabled(), settings::set_hatchery_enabled);
            ImGuiMCP::SetItemTooltip("fish in the hatchery breed over time. you get the young fish when you use the hatchery.");

            ImGuiMCP::BeginDisabled(!settings::hatchery_enabled());

            slider_hours("breed time", settings::breed_hours(), settings::set_breed_hours);
            ImGuiMCP::SetItemTooltip("in-game hours for each fish in the hatchery to breed one more. vanilla spawn time: 24 h (1 day).");

            slider_int("max fish", settings::max_fish(), settings::maxfish_min, settings::maxfish_max, "%d",
                settings::set_max_fish);
            ImGuiMCP::SetItemTooltip("most fish (and roe) of each kind waiting in the hatchery. stops them from piling up while you are away.");

            checkbox("roe", settings::roe(), settings::set_roe);
            ImGuiMCP::SetItemTooltip("breeding fish can also leave roe: their own if the game has one, otherwise salmon roe.");

            ImGuiMCP::BeginDisabled(!settings::roe());
            slider_int("roe chance", settings::roe_chance(), 0, 100, "%d%%", settings::set_roe_chance);
            ImGuiMCP::SetItemTooltip("chance of roe each time a fish breeds.");
            ImGuiMCP::EndDisabled();

            ImGuiMCP::EndDisabled();

            ImGuiMCP::SeparatorText("waiting");
            const auto info = hatchery::waiting();
            if (info.hatcheries == 0) {
                ImGuiMCP::TextDisabled("visit a hatchery to see it here.");
            } else {
                ImGuiMCP::BulletText("hatcheries: %d", info.hatcheries);
                ImGuiMCP::BulletText("fish and roe to collect: %d", info.items);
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
        SKSEMenuFramework::SetSection("hearthfire homestead tweaks");
        SKSEMenuFramework::AddSectionItem("planters", render_planters);
        SKSEMenuFramework::AddSectionItem("fish hatchery", render_hatchery);
        SKSE::log::info("menu registered in skse menu framework.");
    }
}
