#include "pch.h"

#include "settings.h"

// windows.h after commonlib: we use the windows ini functions
// (GetPrivateProfileString / WritePrivateProfileString).
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

namespace mrt::settings
{
    namespace
    {
        // default values, the same as the original .esp.
        constexpr float default_starting_chance = 1.0f;
        constexpr float default_ceiling = 10.0f;
        constexpr float default_increase = 0.1f;

        // current values. std::atomic because the menu runs on another thread (the render thread).
        std::atomic<float> g_starting_chance{ default_starting_chance };
        std::atomic<float> g_ceiling{ default_ceiling };
        std::atomic<float> g_increase{ default_increase };
        std::atomic_bool   g_dagon_voice{ true };

        constexpr auto section = L"settings";
        constexpr auto starting_chance_key = L"startingchance";
        constexpr auto ceiling_key = L"ceiling";
        constexpr auto increase_key = L"increase";
        constexpr auto dagon_voice_key = L"dagonvoice";

        // full path of the ini. the game's working directory is the skyrim folder;
        // under mo2 a newly created file ends up in overwrite.
        // the windows ini functions need a full path,
        // otherwise they look for the file in the windows folder.
        const std::wstring& ini_path()
        {
            static const std::wstring path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/mehrunesrewardthee.ini").wstring();
            return path;
        }

        // reads a decimal number. a missing or invalid key gives a_default.
        float read_float(const wchar_t* a_key, float a_default)
        {
            wchar_t text[64]{};
            GetPrivateProfileStringW(section, a_key, L"", text, 64, ini_path().c_str());
            if (text[0] == L'\0') {
                return a_default;  // key does not exist
            }
            wchar_t*     end = nullptr;
            const double value = std::wcstod(text, &end);
            return end == text ? a_default : static_cast<float>(value);
        }

        void write_text(const wchar_t* a_key, const std::wstring& a_text)
        {
            if (!WritePrivateProfileStringW(section, a_key, a_text.c_str(), ini_path().c_str())) {
                SKSE::log::error("could not write mehrunesrewardthee.ini (error {}).", GetLastError());
            }
        }

        // std::format writes the shortest text that reads back as the same float (0.1 -> "0.1").
        void write_float(const wchar_t* a_key, float a_value)
        {
            write_text(a_key, std::format(L"{}", a_value));
        }
    }

    float clamp_percent(float a_value)
    {
        if (std::isnan(a_value)) {
            return 0.0f;
        }
        return std::clamp(a_value, 0.0f, 100.0f);
    }

    void load()
    {
        g_starting_chance = clamp_percent(read_float(starting_chance_key, default_starting_chance));
        g_ceiling = clamp_percent(read_float(ceiling_key, default_ceiling));
        g_increase = clamp_percent(read_float(increase_key, default_increase));
        g_dagon_voice = read_float(dagon_voice_key, 1.0f) != 0.0f;

        SKSE::log::info("settings read from mehrunesrewardthee.ini. starting chance {}, ceiling {}, increase {}, dagon voice {}.",
            g_starting_chance.load(), g_ceiling.load(), g_increase.load(), g_dagon_voice.load());
    }

    float get_starting_chance() { return g_starting_chance.load(); }
    float get_ceiling() { return g_ceiling.load(); }
    float get_increase() { return g_increase.load(); }
    bool  is_dagon_voice_enabled() { return g_dagon_voice.load(); }

    void set_starting_chance(float a_value) { g_starting_chance = clamp_percent(a_value); }
    void set_ceiling(float a_value) { g_ceiling = clamp_percent(a_value); }
    void set_increase(float a_value) { g_increase = clamp_percent(a_value); }
    void set_dagon_voice_enabled(bool a_value) { g_dagon_voice = a_value; }

    void save()
    {
        write_float(starting_chance_key, g_starting_chance.load());
        write_float(ceiling_key, g_ceiling.load());
        write_float(increase_key, g_increase.load());
        write_text(dagon_voice_key, g_dagon_voice ? L"1" : L"0");
    }
}
