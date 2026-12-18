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

namespace infinitestars::settings
{
    namespace
    {
        std::atomic_bool g_azuras_star{ true };
        std::atomic_bool g_black_star{ true };
        std::atomic_bool g_notify{ false };
        std::atomic_bool g_verbose_log{ false };
        std::atomic_bool g_rescue{ true };

        // one ini key: where it lives and which value it feeds.
        struct key
        {
            const wchar_t*    section;
            const wchar_t*    name;
            std::atomic_bool& value;
        };

        std::array<key, 5> keys()
        {
            return { {
                { L"stars", L"azurasstar", g_azuras_star },
                { L"stars", L"blackstar", g_black_star },
                { L"general", L"notify", g_notify },
                { L"general", L"verboselog", g_verbose_log },
                { L"general", L"rescue", g_rescue },
            } };
        }

        // full path of the ini. the windows ini functions need a full path,
        // otherwise they look for the file in the windows folder.
        // the game's working folder is the skyrim folder; under mo2 the file inside the mod is used.
        const std::wstring& ini_path()
        {
            static const std::wstring path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/infinitestars.ini").wstring();
            return path;
        }

        void log_values(std::string_view a_what)
        {
            SKSE::log::info("{}. azura's star {}, black star {}, notify {}, verbose log {}, rescue {}.", a_what,
                g_azuras_star.load(), g_black_star.load(), g_notify.load(), g_verbose_log.load(), g_rescue.load());
        }
    }

    void load()
    {
        for (auto& k : keys()) {
            const auto fallback = k.value.load() ? 1 : 0;
            k.value = GetPrivateProfileIntW(k.section, k.name, fallback, ini_path().c_str()) != 0;
        }
        log_values("settings read from infinitestars.ini");
    }

    bool azuras_star() { return g_azuras_star.load(); }
    bool black_star() { return g_black_star.load(); }
    bool notify() { return g_notify.load(); }
    bool verbose_log() { return g_verbose_log.load(); }
    bool rescue() { return g_rescue.load(); }

    void set_azuras_star(bool a_on) { g_azuras_star = a_on; }
    void set_black_star(bool a_on) { g_black_star = a_on; }
    void set_notify(bool a_on) { g_notify = a_on; }
    void set_verbose_log(bool a_on) { g_verbose_log = a_on; }
    void set_rescue(bool a_on) { g_rescue = a_on; }

    void save()
    {
        for (auto& k : keys()) {
            const auto text = k.value.load() ? L"1" : L"0";
            if (!WritePrivateProfileStringW(k.section, k.name, text, ini_path().c_str())) {
                SKSE::log::error("could not write infinitestars.ini (error {}).", GetLastError());
                return;
            }
        }
        log_values("settings saved");
    }
}
