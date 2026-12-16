#include "pch.h"

#include "predict.h"
#include "settings.h"

#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

namespace es::predict
{
    namespace
    {
        constexpr double pi = 3.14159265358979323846;
        constexpr int    step_minutes = 5;

        struct Cycle
        {
            double speed;
            double offset;
        };

        // moon mod's defaults (same as its po3_MoonMod.ini), used if the ini can't be read.
        Cycle g_masser{ 0.23958333333, 0.3125 };
        Cycle g_secunda{ 0.2375, 0.325 };

        std::atomic<float> g_live_sun{ 0.0f };
        std::atomic<float> g_live_masser{ 0.0f };
        std::atomic<float> g_live_secunda{ 0.0f };
        std::atomic<bool>  g_dirty{ true };

        std::mutex           g_mutex;
        std::vector<Eclipse> g_list;

        std::string lower(std::string a_text)
        {
            std::ranges::transform(a_text, a_text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return a_text;
        }

        std::string trim(std::string a_text)
        {
            // files saved as "utf-8 with bom" start with 3 extra bytes: drop them.
            if (a_text.starts_with("\xEF\xBB\xBF")) {
                a_text.erase(0, 3);
            }
            const auto first = a_text.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) {
                return {};
            }
            const auto last = a_text.find_last_not_of(" \t\r\n");
            return a_text.substr(first, last - first + 1);
        }

        // moon mod's ini has repeated keys and sometimes a bom, so it is read by hand.
        void read_moon_mod_ini()
        {
            std::ifstream file(std::filesystem::path(L"Data/SKSE/Plugins/po3_MoonMod.ini"));
            if (!file) {
                SKSE::log::warn("po3_MoonMod.ini not found, using moon mod's default cycles.");
                return;
            }
            Cycle  masser = g_masser;
            Cycle  secunda = g_secunda;
            Cycle* current = nullptr;
            std::string line;
            while (std::getline(file, line)) {
                line = trim(line);
                if (line.empty() || line[0] == ';' || line[0] == '#') {
                    continue;
                }
                if (line.front() == '[') {
                    const auto name = lower(line);
                    current = name == "[masser]" ? &masser : name == "[secunda]" ? &secunda : nullptr;
                    continue;
                }
                const auto equals = line.find('=');
                if (!current || equals == std::string::npos) {
                    continue;
                }
                const auto key = lower(trim(line.substr(0, equals)));
                const auto value = trim(line.substr(equals + 1));
                try {
                    if (key == "fspeed") {
                        current->speed = std::stod(value);
                    } else if (key == "fdaysoffset") {
                        current->offset = std::stod(value);
                    }
                } catch (...) {
                    SKSE::log::warn("po3_MoonMod.ini: could not read '{}'.", line);
                }
            }
            g_masser = masser;
            g_secunda = secunda;
        }

        // moon mod's sky angle, in degrees (0 to 360).
        double angle_at(const Cycle& a_cycle, double a_days_passed)
        {
            const double turns = (a_days_passed + a_cycle.offset) * a_cycle.speed * 4.0;
            return (turns - std::floor(turns)) * 360.0;
        }

        // where the moon is on its arc (0 to 180 = above the horizon), or -1 when it is down.
        double moon_arc(const Cycle& a_cycle, double a_days_passed, double a_horizon)
        {
            double angle = angle_at(a_cycle, a_days_passed) - a_horizon;
            angle = std::fmod(std::fmod(angle, 360.0) + 360.0, 360.0);
            return angle < 180.0 ? angle : -1.0;
        }

        struct Track
        {
            bool   active{ false };
            double best{ 1e9 };
            int    minute{ 0 };
        };

        const char* kind_name(Kind a_kind)
        {
            switch (a_kind) {
            case Kind::kTotal:
                return "total";
            case Kind::kAnnular:
                return "annular";
            default:
                return "partial";
            }
        }

        void write_file(const std::vector<Eclipse>& a_list)
        {
            try {
                const std::filesystem::path folder(L"Data/SKSE/Plugins/eclipsesky");
                std::filesystem::create_directories(folder);
                std::ofstream file(folder / L"eclipses.txt", std::ios::trunc);
                file << "# eclipse sky forecast. one line per eclipse: day;minute;moon;kind;cover\n";
                file << "# day = floor(game days passed), minute = minute of that day at the deepest point,\n";
                file << "# cover = part of the sun's disc hidden (0 to 1). a day with no line has no eclipse.\n";
                for (const auto& e : a_list) {
                    file << std::format("{};{};{};{};{:.2f}\n", e.day, e.minute, e.masser ? "masser" : "secunda", kind_name(e.kind), e.cover);
                }
            } catch (const std::exception& e) {
                SKSE::log::warn("could not write the forecast file: {}", e.what());
            }
        }
    }

    double overlap_fraction(double a_sun_radius, double a_moon_radius, double a_distance)
    {
        const double rs = a_sun_radius;
        const double rm = a_moon_radius;
        const double d = a_distance;
        if (rs <= 0.0 || rm <= 0.0 || d >= rs + rm) {
            return 0.0;
        }
        if (d <= std::abs(rs - rm)) {
            return rm >= rs ? 1.0 : (rm * rm) / (rs * rs);
        }
        const double a = rs * rs * std::acos(std::clamp((d * d + rs * rs - rm * rm) / (2.0 * d * rs), -1.0, 1.0));
        const double b = rm * rm * std::acos(std::clamp((d * d + rm * rm - rs * rs) / (2.0 * d * rm), -1.0, 1.0));
        const double c = 0.5 * std::sqrt((std::max)(0.0, (-d + rs + rm) * (d + rs - rm) * (d - rs + rm) * (d + rs + rm)));
        return std::clamp((a + b - c) / (pi * rs * rs), 0.0, 1.0);
    }

    Kind kind_of(double a_sun_radius, double a_moon_radius, double a_distance)
    {
        if (a_distance >= a_sun_radius + a_moon_radius) {
            return Kind::kNone;
        }
        if (a_distance <= std::abs(a_sun_radius - a_moon_radius)) {
            return a_moon_radius >= a_sun_radius ? Kind::kTotal : Kind::kAnnular;
        }
        return Kind::kPartial;
    }

    void set_live_radius(float a_sun, float a_masser, float a_secunda)
    {
        const auto changed = [](float a_old, float a_new) {
            return a_new > 0.0f && std::abs(a_new - a_old) > 0.05f * (std::max)(a_old, 0.1f);
        };
        const bool differs = changed(g_live_sun, a_sun) || changed(g_live_masser, a_masser) || changed(g_live_secunda, a_secunda);
        if (differs) {
            g_live_sun = a_sun;
            g_live_masser = a_masser;
            g_live_secunda = a_secunda;
            SKSE::log::info("sky sizes read: sun {:.2f}, masser {:.2f}, secunda {:.2f} degrees (radius).", a_sun, a_masser, a_secunda);
            request_rebuild();
        }
    }

    void request_rebuild() { g_dirty = true; }
    bool rebuild_pending() { return g_dirty; }

    void rebuild(RE::Sky* a_sky)
    {
        g_dirty = false;
        auto* calendar = RE::Calendar::GetSingleton();
        if (!calendar) {
            return;
        }
        read_moon_mod_ini();

        const auto&  s = settings::get();
        const double rs = g_live_sun > 0.0f ? g_live_sun.load() : s.sun_radius;
        const double rma = g_live_masser > 0.0f ? g_live_masser.load() : s.masser_radius;
        const double rse = g_live_secunda > 0.0f ? g_live_secunda.load() : s.secunda_radius;

        // the sun's arc: sunrise and sunset hours of the current weather / climate.
        double rise = 6.0;
        double set = 20.0;
        if (a_sky) {
            rise = 0.5 * (a_sky->GetSunriseBegin() + a_sky->GetSunriseEnd());
            set = 0.5 * (a_sky->GetSunsetBegin() + a_sky->GetSunsetEnd());
        }
        if (!(set > rise + 1.0) || rise < 0.0 || set > 24.0) {
            rise = 6.0;
            set = 20.0;
        }

        const int first_day = static_cast<int>(std::floor(calendar->GetDaysPassed()));
        std::vector<Eclipse> found;

        for (int day = first_day; day < first_day + s.days; ++day) {
            Track masser;
            Track secunda;
            for (int minute = 0; minute < 24 * 60; minute += step_minutes) {
                const double hour = minute / 60.0;
                if (hour < rise || hour > set) {
                    continue;
                }
                const double sun_arc = 180.0 * (hour - rise) / (set - rise);
                const double days = day + minute / 1440.0;

                const auto check = [&](const Cycle& a_cycle, double a_lateral, double a_radius, Track& a_track) {
                    const double arc = moon_arc(a_cycle, days, s.moon_horizon);
                    if (arc < 0.0) {
                        return;
                    }
                    const double along = arc - sun_arc;
                    const double d = std::sqrt(along * along + a_lateral * a_lateral);
                    if (d < rs + a_radius) {
                        a_track.active = true;
                        if (d < a_track.best) {
                            a_track.best = d;
                            a_track.minute = minute;
                        }
                    }
                };
                check(g_masser, s.masser_lateral, rma, masser);
                check(g_secunda, s.secunda_lateral, rse, secunda);
            }
            const auto emit = [&](const Track& a_track, double a_radius, bool a_masser) {
                if (!a_track.active) {
                    return;
                }
                found.push_back(Eclipse{ day, a_track.minute, a_masser, kind_of(rs, a_radius, a_track.best),
                    static_cast<float>(overlap_fraction(rs, a_radius, a_track.best)) });
            };
            emit(masser, rma, true);
            emit(secunda, rse, false);
        }

        write_file(found);
        SKSE::log::info("forecast: {} eclipses in the next {} days.", found.size(), s.days);
        std::scoped_lock lock(g_mutex);
        g_list = std::move(found);
    }

    std::vector<Eclipse> list()
    {
        std::scoped_lock lock(g_mutex);
        return g_list;
    }
}

extern "C" __declspec(dllexport) bool EclipseSky_GetDay(std::int32_t a_days_passed, EclipseSkyEntry* a_out)
{
    if (!a_out) {
        return false;
    }
    const auto list = es::predict::list();
    EclipseSkyEntry out{ 0, 0, 0.0f, 0 };
    for (const auto& e : list) {
        if (e.day != a_days_passed) {
            continue;
        }
        out.moon |= e.masser ? 1 : 2;
        if (static_cast<std::int32_t>(e.kind) > out.kind || (static_cast<std::int32_t>(e.kind) == out.kind && e.cover > out.cover)) {
            out.kind = static_cast<std::int32_t>(e.kind);
            out.cover = e.cover;
            out.minute = e.minute;
        }
    }
    if (out.moon == 0) {
        return false;
    }
    *a_out = out;
    return true;
}
