#include "pch.h"

#include "menu.h"
#include "hotkey.h"
#include "poison.h"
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

namespace infinitepoison::menu
{
    namespace
    {
        std::atomic_bool g_game_loaded{ false };

        // one row of the bind table: name, current key, "set" and "unbind" buttons.
        // a_id keeps the buttons of each row apart (imgui needs unique labels).
        void bind_row(const char* a_label, const char* a_id, const char* a_tooltip, hotkey::capture_target a_target,
            std::uint32_t (*a_get)(), void (*a_set)(std::uint32_t))
        {
            const auto key = a_get();
            const bool waiting = hotkey::get_capture() == a_target;

            ImGuiMCP::Text("%s:", a_label);
            ImGuiMCP::SetItemTooltip("%s", a_tooltip);
            ImGuiMCP::SameLine(140.0f);

            if (waiting) {
                ImGuiMCP::TextColored(ImGuiMCP::ImVec4{ 1.0f, 0.85f, 0.3f, 1.0f }, "press a key... (esc cancels)");
            } else if (key == 0) {
                ImGuiMCP::TextDisabled("empty");
            } else {
                ImGuiMCP::Text("%s (%u)", hotkey::key_name(key).c_str(), key);
            }

            ImGuiMCP::SameLine(360.0f);
            if (waiting) {
                if (ImGuiMCP::Button(std::format("cancel##{}", a_id).c_str())) {
                    hotkey::cancel_capture();
                }
            } else if (ImGuiMCP::Button(std::format("set##{}", a_id).c_str())) {
                hotkey::start_capture(a_target);
            }
            ImGuiMCP::SetItemTooltip("click, then press the key you want (directx scan code).");

            ImGuiMCP::SameLine();
            ImGuiMCP::BeginDisabled(key == 0);
            if (ImGuiMCP::Button(std::format("unbind##{}", a_id).c_str())) {
                hotkey::cancel_capture();
                a_set(0);
                settings::save();  // auto save
            }
            ImGuiMCP::EndDisabled();
            ImGuiMCP::SetItemTooltip("leaves this bind empty.");
        }

        // draws the page. the framework calls this every frame while the menu is open.
        void __stdcall render()
        {
            if (!poison::are_hooks_installed()) {
                ImGuiMCP::TextColored(ImGuiMCP::ImVec4{ 1.0f, 0.4f, 0.4f, 1.0f },
                    "a hook failed on this game version: poison may run out. see infinitepoison.log.");
                ImGuiMCP::Separator();
            }

            // --- binds ---
            ImGuiMCP::Text("clean poison hotkey");
            bind_row("hotkey", "clear", "the key that cleans the poison off your equipped weapon(s). empty = no hotkey.",
                hotkey::capture_target::clear_key, settings::get_clear_key, settings::set_clear_key);
            bind_row("modifier", "modifier", "optional key held together with the hotkey. empty = the hotkey works alone.",
                hotkey::capture_target::modifier_key, settings::get_modifier_key, settings::set_modifier_key);

            if (const auto message = hotkey::last_capture_message(); !message.empty()) {
                ImGuiMCP::TextColored(ImGuiMCP::ImVec4{ 1.0f, 0.4f, 0.4f, 1.0f }, "%s", message.c_str());
            }

            // summary of what the player has to press now.
            const auto clear_key = settings::get_clear_key();
            const auto modifier_key = settings::get_modifier_key();
            if (clear_key == 0) {
                ImGuiMCP::TextDisabled("no hotkey: clean the poison with the button below.");
            } else if (modifier_key == 0) {
                ImGuiMCP::TextDisabled("shortcut: %s", hotkey::key_name(clear_key).c_str());
            } else {
                ImGuiMCP::TextDisabled("shortcut: %s + %s", hotkey::key_name(modifier_key).c_str(), hotkey::key_name(clear_key).c_str());
            }
            ImGuiMCP::TextDisabled("changes are saved automatically.");

            ImGuiMCP::Separator();

            // --- clean now ---
            const bool loaded = g_game_loaded.load();
            ImGuiMCP::BeginDisabled(!loaded);
            if (ImGuiMCP::Button("clean poison")) {
                poison::request_clean();
            }
            ImGuiMCP::EndDisabled();
            ImGuiMCP::SetItemTooltip("removes the poison from your equipped weapon(s), so you can apply a different one. the removed poison is lost.");

            if (!loaded) {
                ImGuiMCP::TextDisabled("load a save to use this button.");
            } else if (const auto result = poison::last_result(); !result.empty()) {
                ImGuiMCP::TextDisabled("%s", result.c_str());
            }
        }

        // input while the menu is open: used to capture a new key.
        bool __stdcall on_input(RE::InputEvent* a_event)
        {
            return hotkey::on_menu_input(a_event);
        }

        // closing the menu in the middle of a capture cancels it.
        void __stdcall on_event(SKSEMenuFramework::Model::EventType a_type)
        {
            if (a_type == SKSEMenuFramework::Model::kCloseMenu) {
                hotkey::cancel_capture();
            }
        }
    }

    void register_menu()
    {
        // checks whether the framework is loaded in memory (IsInstalled() looks for the file
        // through a relative path and can be wrong under mo2).
        if (!GetMenuFrameworkModule()) {
            SKSE::log::warn("skse menu framework is not loaded. the infinite poison menu will not be shown; the hotkey still works.");
            return;
        }
        SKSEMenuFramework::SetSection("infinite poison");
        SKSEMenuFramework::AddSectionItem("settings", render);
        SKSEMenuFramework::AddInputEvent(on_input);
        SKSEMenuFramework::AddEvent(on_event, 0.0f);
        SKSE::log::info("menu registered in skse menu framework.");
    }

    void set_game_loaded(bool a_loaded)
    {
        g_game_loaded = a_loaded;
    }
}
