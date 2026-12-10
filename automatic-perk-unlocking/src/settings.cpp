#include "pch.h"

#include "settings.h"
#include "perk_table.h"

// windows.h after commonlib: we use the windows ini functions
// (GetPrivateProfileString / WritePrivateProfileString).
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

namespace apu::settings
{
    namespace
    {
        // current values. std::atomic because the menu runs on another thread (the render thread).
        std::array<std::atomic_bool, skill_trees.size()> g_enabled{};
        std::atomic_int                                   g_perk_points{ 1 };

        constexpr auto skills_section = L"skills";
        constexpr auto points_section = L"perkpoints";
        constexpr auto points_key = L"perkpoints";

        // full path of the ini. the game's working directory is the skyrim folder;
        // under mo2 a newly created file ends up in overwrite.
        // the windows ini functions need a full path,
        // otherwise they look for the file in the windows folder.
        const std::wstring& ini_path()
        {
            static const std::wstring path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/automaticperkunlocking.ini").wstring();
            return path;
        }

        std::wstring widen(std::string_view a_name)
        {
            return std::wstring(a_name.begin(), a_name.end());  // names are plain ascii
        }

        // reads a number from the ini. uses GetPrivateProfileString because
        // GetPrivateProfileInt returns 0 for negative numbers (and -1 is valid here).
        int read_number(const wchar_t* a_section, const std::wstring& a_key, int a_default)
        {
            wchar_t text[32]{};
            GetPrivateProfileStringW(a_section, a_key.c_str(), L"", text, 32, ini_path().c_str());
            if (text[0] == L'\0') {
                return a_default;  // key does not exist
            }
            wchar_t* end = nullptr;
            const long value = std::wcstol(text, &end, 10);
            return end == text ? a_default : static_cast<int>(value);
        }

        void write(const wchar_t* a_section, const std::wstring& a_key, int a_value)
        {
            const auto text = std::to_wstring(a_value);
            if (!WritePrivateProfileStringW(a_section, a_key.c_str(), text.c_str(), ini_path().c_str())) {
                SKSE::log::error("could not write automaticperkunlocking.ini (error {}).", GetLastError());
            }
        }
    }

    void load()
    {
        for (std::size_t i = 0; i < skill_trees.size(); ++i) {
            g_enabled[i] = read_number(skills_section, widen(skill_trees[i].name), 1) != 0;
        }

        // the original slider goes from -1 to 1.
        g_perk_points = std::clamp(read_number(points_section, points_key, 1), -1, 1);

        SKSE::log::info("settings read from automaticperkunlocking.ini. perk points = {}.", g_perk_points.load());
    }

    bool is_skill_enabled(std::size_t a_index)
    {
        return a_index < g_enabled.size() && g_enabled[a_index].load();
    }

    void set_skill_enabled(std::size_t a_index, bool a_enabled)
    {
        if (a_index >= g_enabled.size()) {
            return;
        }
        g_enabled[a_index] = a_enabled;
        write(skills_section, widen(skill_trees[a_index].name), a_enabled ? 1 : 0);
    }

    int get_perk_points()
    {
        return g_perk_points.load();
    }

    void set_perk_points(int a_value)
    {
        g_perk_points = std::clamp(a_value, -1, 1);
        write(points_section, points_key, g_perk_points.load());
    }
}
