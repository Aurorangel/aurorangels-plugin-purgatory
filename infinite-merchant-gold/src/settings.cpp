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

namespace infinitemerchantgold::settings
{
    namespace
    {
        std::atomic_bool         g_enabled{ true };
        std::atomic<std::int32_t> g_gold{ gold_max };
        std::atomic_bool         g_all_merchants{ false };
        std::atomic_bool         g_show_infinite{ true };

        // full path of the ini. the windows ini functions need a full path,
        // otherwise they look for the file in the windows folder.
        const std::wstring& ini_path()
        {
            static const std::wstring path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/infinitemerchantgold.ini").wstring();
            return path;
        }

        std::int32_t clamp_gold(std::int32_t a_gold)
        {
            return (std::clamp)(a_gold, gold_min, gold_max);
        }

        void write(const wchar_t* a_key, std::int32_t a_value)
        {
            const auto text = std::to_wstring(a_value);
            if (!WritePrivateProfileStringW(L"general", a_key, text.c_str(), ini_path().c_str())) {
                SKSE::log::error("could not write infinitemerchantgold.ini (error {}).", GetLastError());
            }
        }
    }

    void load()
    {
        const auto& path = ini_path();
        g_enabled = GetPrivateProfileIntW(L"general", L"enabled", 1, path.c_str()) != 0;
        g_gold = clamp_gold(static_cast<std::int32_t>(GetPrivateProfileIntW(L"general", L"gold", gold_max, path.c_str())));
        g_all_merchants = GetPrivateProfileIntW(L"general", L"allmerchants", 0, path.c_str()) != 0;
        g_show_infinite = GetPrivateProfileIntW(L"general", L"showinfinite", 1, path.c_str()) != 0;
        SKSE::log::info("settings read: enabled {}, gold {}, every merchant {}.",
            g_enabled.load(), g_gold.load(), g_all_merchants.load());
    }

    void save()
    {
        write(L"enabled", g_enabled ? 1 : 0);
        write(L"gold", g_gold);
        write(L"allmerchants", g_all_merchants ? 1 : 0);
        write(L"showinfinite", g_show_infinite ? 1 : 0);
        SKSE::log::info("settings saved: enabled {}, gold {}, every merchant {}.",
            g_enabled.load(), g_gold.load(), g_all_merchants.load());
    }

    bool enabled() { return g_enabled.load(); }
    void set_enabled(bool a_on) { g_enabled = a_on; }

    std::int32_t gold() { return g_gold.load(); }
    void         set_gold(std::int32_t a_gold) { g_gold = clamp_gold(a_gold); }

    bool show_infinite() { return g_show_infinite.load(); }
    void set_show_infinite(bool a_on) { g_show_infinite = a_on; }

    bool all_merchants() { return g_all_merchants.load(); }
    void set_all_merchants(bool a_on) { g_all_merchants = a_on; }
}
