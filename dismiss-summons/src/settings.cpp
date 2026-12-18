#include "pch.h"

#include "settings.h"

// windows.h after commonlib: we use the windows ini functions.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

namespace dismisssummons::settings
{
    namespace
    {
        std::atomic<float> g_base_level{ 200.0f };
        std::atomic<float> g_per_level{ 1.0f };
        std::atomic_bool   g_ignore_level{ false };
        std::atomic_bool   g_only_conjuration{ true };
        std::atomic_bool   g_give_spell{ true };
        std::atomic_int    g_magicka_cost{ 100 };

        // full path of the ini. the windows ini functions need a full path,
        // otherwise they look for the file in the windows folder.
        const std::wstring& ini_path()
        {
            static const std::wstring path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/dismisssummons.ini").wstring();
            return path;
        }

        float read_float(const wchar_t* a_key, float a_default)
        {
            wchar_t buffer[64]{};
            GetPrivateProfileStringW(L"general", a_key, L"", buffer, 64, ini_path().c_str());
            if (!buffer[0]) {
                return a_default;
            }
            try {
                return std::stof(buffer);
            } catch (...) {
                return a_default;
            }
        }

        bool write(const wchar_t* a_key, const std::wstring& a_value)
        {
            return WritePrivateProfileStringW(L"general", a_key, a_value.c_str(), ini_path().c_str()) != 0;
        }
    }

    void load()
    {
        const auto* path = ini_path().c_str();
        g_base_level = (std::max)(0.0f, read_float(L"baselevel", 200.0f));
        g_per_level = (std::max)(0.0f, read_float(L"perlevel", 1.0f));
        g_ignore_level = GetPrivateProfileIntW(L"general", L"ignorelevel", 0, path) != 0;
        g_only_conjuration = GetPrivateProfileIntW(L"general", L"onlyconjuration", 1, path) != 0;
        g_give_spell = GetPrivateProfileIntW(L"general", L"givespell", 1, path) != 0;
        g_magicka_cost = (std::max)(0, static_cast<int>(GetPrivateProfileIntW(L"general", L"magickacost", 100, path)));

        SKSE::log::info("settings read: power = {} + player level * {}, ignore level {}, only conjuration {}, give spell {}, cost {}.",
            g_base_level.load(), g_per_level.load(), g_ignore_level.load(), g_only_conjuration.load(),
            g_give_spell.load(), g_magicka_cost.load());
    }

    void save()
    {
        bool ok = true;
        ok &= write(L"baselevel", std::format(L"{:g}", g_base_level.load()));
        ok &= write(L"perlevel", std::format(L"{:g}", g_per_level.load()));
        ok &= write(L"ignorelevel", g_ignore_level.load() ? L"1" : L"0");
        ok &= write(L"onlyconjuration", g_only_conjuration.load() ? L"1" : L"0");
        ok &= write(L"givespell", g_give_spell.load() ? L"1" : L"0");
        ok &= write(L"magickacost", std::format(L"{}", g_magicka_cost.load()));
        if (!ok) {
            SKSE::log::error("could not write dismisssummons.ini (error {}).", GetLastError());
        }
    }

    float base_level() { return g_base_level.load(); }
    float per_level() { return g_per_level.load(); }
    bool  ignore_level() { return g_ignore_level.load(); }
    bool  only_conjuration() { return g_only_conjuration.load(); }
    bool  give_spell() { return g_give_spell.load(); }
    int   magicka_cost() { return g_magicka_cost.load(); }

    void set_base_level(float a_value) { g_base_level = a_value; }
    void set_per_level(float a_value) { g_per_level = a_value; }
    void set_ignore_level(bool a_on) { g_ignore_level = a_on; }
    void set_only_conjuration(bool a_on) { g_only_conjuration = a_on; }
    void set_give_spell(bool a_on) { g_give_spell = a_on; }
    void set_magicka_cost(int a_value) { g_magicka_cost = a_value; }
}
