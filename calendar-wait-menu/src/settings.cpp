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

namespace cwm::settings
{
    namespace
    {
        std::atomic_bool   g_replace_wait{ true };
        std::atomic_bool   g_replace_sleep{ true };
        std::atomic<float> g_wait_speed{ 1.0f };
        std::atomic_bool   g_notifications{ true };
        std::atomic_bool   g_pinned{ true };
        std::atomic<float> g_moon_horizon{ 0.0f };
        std::atomic_int    g_night_start{ 18 };
        std::atomic_int    g_night_end{ 6 };
        std::atomic_bool   g_missives_calendar{ true };
        std::atomic_bool   g_missives_map_box{ true };

        // the windows ini functions need a full path, otherwise they look in the windows folder.
        const std::wstring& ini_path()
        {
            static const std::wstring path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/calendarwaitmenu.ini").wstring();
            return path;
        }

        bool read_bool(const wchar_t* a_section, const wchar_t* a_key, bool a_default)
        {
            return GetPrivateProfileIntW(a_section, a_key, a_default ? 1 : 0, ini_path().c_str()) != 0;
        }

        // the windows ini functions have no float reader: read the text and convert it.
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

        void write(const wchar_t* a_section, const wchar_t* a_key, const std::wstring& a_value)
        {
            if (!WritePrivateProfileStringW(a_section, a_key, a_value.c_str(), ini_path().c_str())) {
                SKSE::log::error("could not write calendarwaitmenu.ini (error {}).", GetLastError());
            }
        }

        std::wstring text(float a_value) { return std::format(L"{:.2f}", a_value); }
        std::wstring text(bool a_value) { return a_value ? L"1" : L"0"; }
    }

    void load()
    {
        g_replace_wait = read_bool(L"general", L"replacewait", true);
        g_replace_sleep = read_bool(L"general", L"replacesleep", true);
        set_wait_speed(read_float(L"general", L"waitspeed", 1.0f));
        g_notifications = read_bool(L"general", L"notifications", true);
        g_pinned = read_bool(L"general", L"pinned", true);
        set_moon_horizon(read_float(L"moons", L"horizon", 0.0f));
        set_night_start(static_cast<int>(GetPrivateProfileIntW(L"moons", L"nightstart", 18, ini_path().c_str())));
        set_night_end(static_cast<int>(GetPrivateProfileIntW(L"moons", L"nightend", 6, ini_path().c_str())));
        g_missives_calendar = read_bool(L"missives", L"calendar", true);
        g_missives_map_box = read_bool(L"missives", L"mapbox", true);

        SKSE::log::info("settings read: wait {}, sleep {}, speed {}, notifications {}, missives calendar {}, map box {}.",
            g_replace_wait.load(), g_replace_sleep.load(), g_wait_speed.load(), g_notifications.load(),
            g_missives_calendar.load(), g_missives_map_box.load());
    }

    void save()
    {
        write(L"general", L"replacewait", text(g_replace_wait.load()));
        write(L"general", L"replacesleep", text(g_replace_sleep.load()));
        write(L"general", L"waitspeed", text(g_wait_speed.load()));
        write(L"general", L"notifications", text(g_notifications.load()));
        write(L"general", L"pinned", text(g_pinned.load()));
        write(L"moons", L"horizon", text(g_moon_horizon.load()));
        write(L"moons", L"nightstart", std::to_wstring(g_night_start.load()));
        write(L"moons", L"nightend", std::to_wstring(g_night_end.load()));
        write(L"missives", L"calendar", text(g_missives_calendar.load()));
        write(L"missives", L"mapbox", text(g_missives_map_box.load()));
        SKSE::log::info("settings saved.");
    }

    bool  replace_wait() { return g_replace_wait.load(); }
    void  set_replace_wait(bool a_on) { g_replace_wait = a_on; }
    bool  replace_sleep() { return g_replace_sleep.load(); }
    void  set_replace_sleep(bool a_on) { g_replace_sleep = a_on; }
    float wait_speed() { return g_wait_speed.load(); }
    void  set_wait_speed(float a_speed) { g_wait_speed = (std::clamp)(a_speed, speed_min, speed_max); }
    bool  notifications() { return g_notifications.load(); }
    void  set_notifications(bool a_on) { g_notifications = a_on; }

    bool  window_pinned() { return g_pinned.load(); }
    void  set_window_pinned(bool a_on) { g_pinned = a_on; }
    float moon_horizon() { return g_moon_horizon.load(); }
    void  set_moon_horizon(float a_degrees) { g_moon_horizon = (std::clamp)(a_degrees, -180.0f, 180.0f); }
    int   night_start() { return g_night_start.load(); }
    void  set_night_start(int a_hour) { g_night_start = (std::clamp)(a_hour, 12, 23); }
    int   night_end() { return g_night_end.load(); }
    void  set_night_end(int a_hour) { g_night_end = (std::clamp)(a_hour, 1, 12); }

    bool missives_calendar() { return g_missives_calendar.load(); }
    void set_missives_calendar(bool a_on) { g_missives_calendar = a_on; }
    bool missives_map_box() { return g_missives_map_box.load(); }
    void set_missives_map_box(bool a_on) { g_missives_map_box = a_on; }
}
