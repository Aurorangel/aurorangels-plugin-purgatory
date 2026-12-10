#include "pch.h"

#include "menu.h"

// SKSE Menu Framework header (by Thiago099), from shared/include. it includes windows.h,
// so it comes after commonlib.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include "SKSEMenuFramework.h"

namespace newmod::menu
{
    namespace
    {
        bool example_toggle = true;

        // draws the page. the framework calls this every frame while the menu is open.
        void __stdcall render()
        {
            ImGuiMCP::Checkbox("example option", &example_toggle);
            ImGuiMCP::SetItemTooltip("explain the option here.");
        }
    }

    void register_menu()
    {
        // checks whether the framework is loaded in memory (IsInstalled() looks for the file
        // through a relative path and can be wrong under mo2).
        if (!GetMenuFrameworkModule()) {
            SKSE::log::warn("skse menu framework is not loaded. the menu will not be shown.");
            return;
        }
        SKSEMenuFramework::SetSection("new mod");
        SKSEMenuFramework::AddSectionItem("settings", render);
        SKSE::log::info("menu registered in skse menu framework.");
    }
}
