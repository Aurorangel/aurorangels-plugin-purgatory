#include "pch.h"

#include "menu.h"
#include "settings.h"
#include "unlocker.h"

// SKSE Menu Framework header (by Thiago099), from shared/include. it includes windows.h,
// so it comes after commonlib.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include "SKSEMenuFramework.h"

namespace learnallenchants::menu
{
    namespace
    {
        std::atomic_bool g_game_loaded{ false };

        // the sliders edit these copies; they are saved when the player lets go of the slider,
        // so the ini is not written on every frame while dragging.
        int g_batch_size = 0;
        int g_interval_ms = 0;

        const char* state_label(unlocker::state a_state)
        {
            switch (a_state) {
            case unlocker::state::running:
                return "running";
            case unlocker::state::done:
                return "done";
            case unlocker::state::stopped:
                return "stopped";
            default:
                return "idle";
            }
        }

        // draws the page. the framework calls this every frame while the menu is open.
        void __stdcall render()
        {
            ImGuiMCP::TextWrapped("learns one enchantment per type (the strongest version), in small steps.");
            ImGuiMCP::TextWrapped("only enchantments carried by real, playable items are used.");

            // --- settings ---
            ImGuiMCP::SeparatorText("settings");

            g_batch_size = settings::get_batch_size();
            if (ImGuiMCP::SliderInt("enchantments per step", &g_batch_size, settings::min_batch_size, settings::max_batch_size)) {
                settings::set_batch_size(g_batch_size);
            }
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                settings::save();  // auto save
            }
            ImGuiMCP::SetItemTooltip("how many enchantments are learned at once. lower = smoother, but slower.");

            g_interval_ms = settings::get_interval_ms();
            if (ImGuiMCP::SliderInt("delay between steps (ms)", &g_interval_ms, settings::min_interval_ms, settings::max_interval_ms)) {
                settings::set_interval_ms(g_interval_ms);
            }
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                settings::save();  // auto save
            }
            ImGuiMCP::SetItemTooltip("pause between steps. higher = less load on the game.");

            bool strict = settings::get_strict();
            if (ImGuiMCP::Checkbox("strict mode (require a leveled-list carrier)", &strict)) {
                settings::set_strict(strict);
                settings::save();  // auto save
            }
            ImGuiMCP::SetItemTooltip("only learn enchantments found on items that can drop or be sold (in a leveled list).");

            ImGuiMCP::TextDisabled("changes are saved automatically. they apply on the next run.");

            // --- run ---
            ImGuiMCP::SeparatorText("run");

            const auto state = unlocker::get_state();
            const bool analyzing = unlocker::is_analyzing();
            const bool loaded = g_game_loaded.load();

            if (state == unlocker::state::running) {
                if (ImGuiMCP::Button("stop")) {
                    unlocker::stop();
                }
            } else {
                ImGuiMCP::BeginDisabled(!loaded || analyzing);
                if (ImGuiMCP::Button("execute")) {
                    unlocker::start();
                }
                ImGuiMCP::EndDisabled();
                ImGuiMCP::SetItemTooltip("learns the enchantments now.");

                ImGuiMCP::SameLine();
                ImGuiMCP::BeginDisabled(analyzing);
                if (ImGuiMCP::Button("analyze (report to log)")) {
                    unlocker::analyze();
                }
                ImGuiMCP::EndDisabled();
                ImGuiMCP::SetItemTooltip("writes what would be learned (and why the rest is skipped) to learnallenchants.log. changes nothing.");
            }

            if (!loaded) {
                ImGuiMCP::TextDisabled("load a save to use execute.");
            }
            if (analyzing) {
                ImGuiMCP::Text("analyzing...");
            }

            const auto done = unlocker::get_done();
            const auto total = unlocker::get_total();
            ImGuiMCP::Text("status: %s", state_label(state));
            const float fraction = total > 0 ? static_cast<float>(done) / static_cast<float>(total) : 0.0f;
            const auto overlay = std::format("{} / {}", done, total);
            ImGuiMCP::ProgressBar(fraction, ImGuiMCP::ImVec2{ -FLT_MIN, 0.0f }, overlay.c_str());
        }
    }

    void register_menu()
    {
        // checks whether the framework is loaded in memory (IsInstalled() looks for the file
        // through a relative path and can be wrong under mo2).
        if (!GetMenuFrameworkModule()) {
            SKSE::log::warn("skse menu framework is not loaded. the learn all enchants menu will not be shown.");
            return;
        }
        SKSEMenuFramework::SetSection("learn all enchants");
        SKSEMenuFramework::AddSectionItem("settings", render);
        SKSE::log::info("menu registered in skse menu framework.");
    }

    void set_game_loaded(bool a_loaded)
    {
        g_game_loaded = a_loaded;
    }
}
