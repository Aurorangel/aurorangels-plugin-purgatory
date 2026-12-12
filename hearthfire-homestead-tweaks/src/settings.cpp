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

namespace hht::settings
{
    namespace
    {
        std::atomic<int> g_grow_hours{ 24 };
        std::atomic<int> g_regrow_hours{ 72 };
        std::atomic_bool g_notifications{ true };
        std::atomic_bool g_close_inventory{ true };

        std::atomic_bool g_hatchery{ true };
        std::atomic<int> g_breed_hours{ 24 };
        std::atomic<int> g_max_fish{ 10 };
        std::atomic_bool g_roe{ true };
        std::atomic<int> g_roe_chance{ 25 };

        // the windows ini functions need a full path, otherwise they look in the windows folder.
        const std::wstring& ini_path()
        {
            static const std::wstring path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/hearthfirehomesteadtweaks.ini").wstring();
            return path;
        }

        int clamp_hours(int a_hours) { return (std::clamp)(a_hours, hours_min, hours_max); }

        int read_int(const wchar_t* a_section, const wchar_t* a_key, int a_default)
        {
            return static_cast<int>(GetPrivateProfileIntW(a_section, a_key, a_default, ini_path().c_str()));
        }

        // the windows ini functions have no float reader: read the text and convert it.
        // returns a_default when the key is not there.
        float read_float(const wchar_t* a_section, const wchar_t* a_key, float a_default)
        {
            wchar_t buffer[64]{};
            GetPrivateProfileStringW(a_section, a_key, L"", buffer, 64, ini_path().c_str());
            try {
                return buffer[0] ? std::stof(buffer) : a_default;
            } catch (...) {
                return a_default;
            }
        }

        // a time in hours. ini files from the first version have days (growdays=1.0): when
        // the hours key is not there, the days key is read and turned into whole hours.
        int read_hours(const wchar_t* a_section, const wchar_t* a_hours_key, const wchar_t* a_days_key,
            int a_default)
        {
            constexpr int missing = -1;
            const int hours = read_int(a_section, a_hours_key, missing);
            if (hours != missing) {
                return clamp_hours(hours);
            }
            const float days = read_float(a_section, a_days_key, -1.0f);
            if (days > 0.0f) {
                return clamp_hours(static_cast<int>(std::lround(days * 24.0f)));
            }
            return a_default;
        }

        void write(const wchar_t* a_section, const wchar_t* a_key, const wchar_t* a_value)
        {
            if (!WritePrivateProfileStringW(a_section, a_key, a_value, ini_path().c_str())) {
                SKSE::log::error("could not write hearthfirehomesteadtweaks.ini (error {}).", GetLastError());
            }
        }

        void write(const wchar_t* a_section, const wchar_t* a_key, int a_value)
        {
            write(a_section, a_key, std::to_wstring(a_value).c_str());
        }

        void write(const wchar_t* a_section, const wchar_t* a_key, bool a_value)
        {
            write(a_section, a_key, a_value ? L"1" : L"0");
        }
    }

    void load()
    {
        g_grow_hours = read_hours(L"planters", L"growhours", L"growdays", 24);
        g_regrow_hours = read_hours(L"planters", L"regrowhours", L"regrowdays", 72);
        g_notifications = read_int(L"planters", L"notifications", 1) != 0;
        g_close_inventory = read_int(L"planters", L"closeinventory", 1) != 0;

        g_hatchery = read_int(L"hatchery", L"enabled", 1) != 0;
        g_breed_hours = read_hours(L"hatchery", L"breedhours", L"breeddays", 24);
        set_max_fish(read_int(L"hatchery", L"maxfish", 10));
        g_roe = read_int(L"hatchery", L"roe", 1) != 0;
        set_roe_chance(read_int(L"hatchery", L"roechance", 25));

        SKSE::log::info(
            "settings read: grow {} h, regrow {} h, hatchery {}, breed {} h, max {} fish, roe {} ({}%).",
            g_grow_hours.load(), g_regrow_hours.load(), g_hatchery.load(), g_breed_hours.load(), g_max_fish.load(),
            g_roe.load(), g_roe_chance.load());
    }

    void save()
    {
        write(L"planters", L"growhours", g_grow_hours.load());
        write(L"planters", L"regrowhours", g_regrow_hours.load());
        write(L"planters", L"notifications", g_notifications.load());
        write(L"planters", L"closeinventory", g_close_inventory.load());

        write(L"hatchery", L"enabled", g_hatchery.load());
        write(L"hatchery", L"breedhours", g_breed_hours.load());
        write(L"hatchery", L"maxfish", g_max_fish.load());
        write(L"hatchery", L"roe", g_roe.load());
        write(L"hatchery", L"roechance", g_roe_chance.load());

        // the old days keys (first version) would be read again if the hours keys were
        // ever removed: take them out so there is only one value for each setting.
        write(L"planters", L"growdays", nullptr);
        write(L"planters", L"regrowdays", nullptr);
        write(L"hatchery", L"breeddays", nullptr);
        SKSE::log::info("settings saved.");
    }

    int  grow_hours() { return g_grow_hours.load(); }
    void set_grow_hours(int a_hours) { g_grow_hours = clamp_hours(a_hours); }
    int  regrow_hours() { return g_regrow_hours.load(); }
    void set_regrow_hours(int a_hours) { g_regrow_hours = clamp_hours(a_hours); }
    bool notifications() { return g_notifications.load(); }
    void set_notifications(bool a_on) { g_notifications = a_on; }
    bool close_inventory() { return g_close_inventory.load(); }
    void set_close_inventory(bool a_on) { g_close_inventory = a_on; }

    bool hatchery_enabled() { return g_hatchery.load(); }
    void set_hatchery_enabled(bool a_on) { g_hatchery = a_on; }
    int  breed_hours() { return g_breed_hours.load(); }
    void set_breed_hours(int a_hours) { g_breed_hours = clamp_hours(a_hours); }
    int  max_fish() { return g_max_fish.load(); }
    void set_max_fish(int a_count) { g_max_fish = (std::clamp)(a_count, maxfish_min, maxfish_max); }
    bool roe() { return g_roe.load(); }
    void set_roe(bool a_on) { g_roe = a_on; }
    int  roe_chance() { return g_roe_chance.load(); }
    void set_roe_chance(int a_percent) { g_roe_chance = (std::clamp)(a_percent, 0, 100); }
}
