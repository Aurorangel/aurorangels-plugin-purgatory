#include "pch.h"

#include "menu.h"
#include "settings.h"
#include "stars.h"

// SKSE Menu Framework header (by Thiago099), from shared/include. it includes windows.h,
// so it comes after commonlib.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include "SKSEMenuFramework.h"

namespace infinitestars::menu
{
    namespace
    {
        // one checkbox tied to one setting. any change is saved right away (auto save).
        void toggle(const char* a_label, const char* a_tooltip, bool (*a_get)(), void (*a_set)(bool))
        {
            bool value = a_get();
            if (ImGuiMCP::Checkbox(a_label, &value)) {
                a_set(value);
                settings::save();
                stars::request_check();  // star on/off takes effect right away
            }
            ImGuiMCP::SetItemTooltip("%s", a_tooltip);
        }

        // draws the page. the framework calls this every frame while the menu is open.
        void __stdcall render()
        {
            ImGuiMCP::SeparatorText("stars");
            toggle("azura's star", "azura's star keeps its soul after recharging or enchanting.",
                settings::azuras_star, settings::set_azuras_star);
            toggle("the black star", "the black star keeps its soul after recharging or enchanting.",
                settings::black_star, settings::set_black_star);
            ImGuiMCP::TextDisabled("to change the kept soul: turn the star off, spend the soul, trap the new one, turn it on.");

            ImGuiMCP::SeparatorText("other");
            toggle("notification", "shows \"<star> keeps its soul.\" in the top-left corner after a refill.",
                settings::notify, settings::set_notify);
            toggle("verbose log", "writes every soul change to infinitestars.log (for troubleshooting).",
                settings::verbose_log, settings::set_verbose_log);

            ImGuiMCP::Spacing();
            ImGuiMCP::TextDisabled("changes are saved automatically.");
        }
    }

    void register_menu()
    {
        // checks whether the framework is loaded in memory (IsInstalled() looks for the file
        // through a relative path and can be wrong under mo2).
        if (!GetMenuFrameworkModule()) {
            SKSE::log::warn("skse menu framework is not loaded. the infinite stars menu will not be shown; the ini still works.");
            return;
        }
        SKSEMenuFramework::SetSection("infinite stars");
        SKSEMenuFramework::AddSectionItem("settings", render);
        SKSE::log::info("menu registered in skse menu framework.");
    }
}
