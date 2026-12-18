#include "pch.h"

#include "dismiss.h"
#include "menu.h"
#include "settings.h"
#include "spell.h"

// SKSE Menu Framework header (by Thiago099), from shared/include. it includes windows.h,
// so it comes after commonlib.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include "SKSEMenuFramework.h"

namespace dismisssummons::menu
{
    namespace
    {
        bool g_dirty = false;

        // draws the page. the framework calls this every frame while the menu is open.
        void __stdcall render()
        {
            bool changed = false;

            ImGuiMCP::SeparatorText("power");
            int base = static_cast<int>(settings::base_level());
            if (ImGuiMCP::SliderInt("base level", &base, 0, 500)) {
                settings::set_base_level(static_cast<float>(base));
                changed = true;
            }
            ImGuiMCP::SetItemTooltip("the spell starts at this level, no matter the player level.");

            float per_level = settings::per_level();
            if (ImGuiMCP::SliderFloat("per player level", &per_level, 0.0f, 5.0f, "%.2f")) {
                settings::set_per_level(per_level);
                changed = true;
            }
            ImGuiMCP::SetItemTooltip("added to the power for every player level.");

            ImGuiMCP::Text("current power: %.0f (dismisses summons up to this level)", dismiss::power());

            bool ignore = settings::ignore_level();
            if (ImGuiMCP::Checkbox("ignore level (dismiss everything)", &ignore)) {
                settings::set_ignore_level(ignore);
                changed = true;
            }

            ImGuiMCP::SeparatorText("what it dismisses");
            bool conjuration = settings::only_conjuration();
            if (ImGuiMCP::Checkbox("only conjuration summons", &conjuration)) {
                settings::set_only_conjuration(conjuration);
                changed = true;
            }
            ImGuiMCP::SetItemTooltip("off = also summons and reanimated bodies from rings, staves, powers, etc.");

            ImGuiMCP::SeparatorText("spell");
            bool give = settings::give_spell();
            if (ImGuiMCP::Checkbox("give the spell to the player", &give)) {
                settings::set_give_spell(give);
                changed = true;
            }

            int cost = settings::magicka_cost();
            if (ImGuiMCP::SliderInt("magicka cost", &cost, 0, 1000)) {
                settings::set_magicka_cost(cost);
                spell::apply_cost();  // works right away
                changed = true;
            }
            ImGuiMCP::SetItemTooltip("the \"give the spell\" option is applied on the next load.");

            ImGuiMCP::SeparatorText("now");
            if (ImGuiMCP::Button("dismiss now")) {
                dismiss::request(true);
            }
            ImGuiMCP::SetItemTooltip("does the same as casting the spell, without spending magicka.");

            // saves the ini once the value stops changing (sliders change every frame).
            if (changed) {
                g_dirty = true;
            } else if (g_dirty) {
                settings::save();
                g_dirty = false;
            }
        }
    }

    void register_menu()
    {
        // checks whether the framework is loaded in memory (IsInstalled() looks for the file
        // through a relative path and can be wrong under mo2).
        if (!GetMenuFrameworkModule()) {
            SKSE::log::warn("skse menu framework is not loaded. the dismiss summons menu will not be shown; the ini still works.");
            return;
        }
        SKSEMenuFramework::SetSection("dismiss summons");
        SKSEMenuFramework::AddSectionItem("settings", render);
        SKSE::log::info("menu registered in skse menu framework.");
    }
}
