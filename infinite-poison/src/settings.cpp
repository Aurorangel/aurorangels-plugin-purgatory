#include "pch.h"

#include "settings.h"

// windows.h after commonlib: we use the windows ini functions
// (GetPrivateProfileInt / WritePrivateProfileString).
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

namespace infinitepoison::settings
{
    namespace
    {
        constexpr std::uint32_t default_clear_key = 200;    // up arrow
        constexpr std::uint32_t default_modifier_key = 29;  // left ctrl

        // highest scan code accepted. keyboard codes go up to 0xFF.
        constexpr std::uint32_t max_key = 0xFF;

        // std::atomic because the menu (render thread) and the input code (main thread) both use them.
        std::atomic<std::uint32_t> g_clear_key{ default_clear_key };
        std::atomic<std::uint32_t> g_modifier_key{ default_modifier_key };

        constexpr auto section = L"hotkey";
        constexpr auto clear_key_name = L"clearkey";
        constexpr auto modifier_key_name = L"modifierkey";

        // full path of the ini. the windows ini functions need a full path,
        // otherwise they look for the file in the windows folder.
        // the game's working folder is the skyrim folder; under mo2 the file inside the mod is used.
        const std::wstring& ini_path()
        {
            static const std::wstring path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/infinitepoison.ini").wstring();
            return path;
        }

        // anything outside the keyboard range counts as empty.
        std::uint32_t valid_key(std::uint32_t a_key)
        {
            return a_key <= max_key ? a_key : 0;
        }

        std::uint32_t read_key(const wchar_t* a_name, std::uint32_t a_default)
        {
            const auto value = GetPrivateProfileIntW(section, a_name, static_cast<INT>(a_default), ini_path().c_str());
            return valid_key(value);
        }

        void write_key(const wchar_t* a_name, std::uint32_t a_key)
        {
            const auto text = std::to_wstring(a_key);
            if (!WritePrivateProfileStringW(section, a_name, text.c_str(), ini_path().c_str())) {
                SKSE::log::error("could not write infinitepoison.ini (error {}).", GetLastError());
            }
        }
    }

    void load()
    {
        g_clear_key = read_key(clear_key_name, default_clear_key);
        g_modifier_key = read_key(modifier_key_name, default_modifier_key);

        SKSE::log::info("settings read from infinitepoison.ini. clear key {}, modifier key {}.",
            g_clear_key.load(), g_modifier_key.load());
    }

    std::uint32_t get_clear_key() { return g_clear_key.load(); }
    std::uint32_t get_modifier_key() { return g_modifier_key.load(); }

    void set_clear_key(std::uint32_t a_key) { g_clear_key = valid_key(a_key); }
    void set_modifier_key(std::uint32_t a_key) { g_modifier_key = valid_key(a_key); }

    void save()
    {
        write_key(clear_key_name, g_clear_key.load());
        write_key(modifier_key_name, g_modifier_key.load());
        SKSE::log::info("settings saved. clear key {}, modifier key {}.", g_clear_key.load(), g_modifier_key.load());
    }
}
