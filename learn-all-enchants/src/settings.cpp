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

namespace learnallenchants::settings
{
    namespace
    {
        constexpr int default_batch_size = 20;
        constexpr int default_interval_ms = 500;
        constexpr bool default_strict = false;

        // std::atomic because the menu (render thread) and the worker thread both read them.
        std::atomic<int>  g_batch_size{ default_batch_size };
        std::atomic<int>  g_interval_ms{ default_interval_ms };
        std::atomic<bool> g_strict{ default_strict };

        constexpr auto section = L"general";
        constexpr auto batch_size_name = L"batchsize";
        constexpr auto interval_ms_name = L"intervalms";
        constexpr auto strict_name = L"strict";

        // full path of the ini. the windows ini functions need a full path,
        // otherwise they look for the file in the windows folder.
        // the game's working folder is the skyrim folder; under mo2 the file inside the mod is used.
        const std::wstring& ini_path()
        {
            static const std::wstring path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/learnallenchants.ini").wstring();
            return path;
        }

        int read_int(const wchar_t* a_name, int a_default)
        {
            return static_cast<int>(GetPrivateProfileIntW(section, a_name, a_default, ini_path().c_str()));
        }

        void write_int(const wchar_t* a_name, int a_value)
        {
            const auto text = std::to_wstring(a_value);
            if (!WritePrivateProfileStringW(section, a_name, text.c_str(), ini_path().c_str())) {
                SKSE::log::error("could not write learnallenchants.ini (error {}).", GetLastError());
            }
        }

        // values outside the allowed range fall back to the default.
        int in_range(int a_value, int a_min, int a_max, int a_default)
        {
            return a_value >= a_min && a_value <= a_max ? a_value : a_default;
        }
    }

    void load()
    {
        g_batch_size = in_range(read_int(batch_size_name, default_batch_size),
            min_batch_size, max_batch_size, default_batch_size);
        g_interval_ms = in_range(read_int(interval_ms_name, default_interval_ms),
            min_interval_ms, max_interval_ms, default_interval_ms);
        g_strict = read_int(strict_name, default_strict ? 1 : 0) != 0;

        SKSE::log::info("settings read from learnallenchants.ini. batch size {}, interval {} ms, strict {}.",
            g_batch_size.load(), g_interval_ms.load(), g_strict.load());
    }

    int  get_batch_size() { return g_batch_size.load(); }
    int  get_interval_ms() { return g_interval_ms.load(); }
    bool get_strict() { return g_strict.load(); }

    void set_batch_size(int a_value) { g_batch_size = std::clamp(a_value, min_batch_size, max_batch_size); }
    void set_interval_ms(int a_value) { g_interval_ms = std::clamp(a_value, min_interval_ms, max_interval_ms); }
    void set_strict(bool a_value) { g_strict = a_value; }

    void save()
    {
        write_int(batch_size_name, g_batch_size.load());
        write_int(interval_ms_name, g_interval_ms.load());
        write_int(strict_name, g_strict.load() ? 1 : 0);
        SKSE::log::info("settings saved. batch size {}, interval {} ms, strict {}.",
            g_batch_size.load(), g_interval_ms.load(), g_strict.load());
    }
}
