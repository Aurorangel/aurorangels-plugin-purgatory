#include "pch.h"

#include "predict.h"
#include "settings.h"
#include "sunpath.h"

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
        std::atomic<float> g_scale_sun{ 1.0f };
        std::atomic<float> g_scale_masser{ 1.0f };
        std::atomic<float> g_scale_secunda{ 1.0f };
        std::atomic<double> g_cs_radius[3]{ 0.0, 0.0, 0.0 };
        std::string         g_size_text{ "game settings" };
        // measured heights (declinations) of the sun's, masser's and secunda's circles. 999 = not measured yet.
        std::atomic<double> g_dec_sun{ 999.0 };
        std::atomic<double> g_dec_masser{ 999.0 };
        std::atomic<double> g_dec_secunda{ 999.0 };
        std::chrono::steady_clock::time_point g_last_rebuild{};
        std::atomic<bool>   g_dirty{ true };
        std::string        g_sun_path_text;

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

        // --- moon calibration: live angle = sign * formula + offset ---
        struct Calibration
        {
            double sum_cos[2]{};  // [0] sign +1, [1] sign -1
            double sum_sin[2]{};
            int    count{ 0 };
            double first_days{ 0.0 };
            double last_days{ 0.0 };
        };
        Calibration g_calibration[2];  // masser, secunda

        // the best fit, or nothing when there are too few samples or they do not agree.
        struct Fit
        {
            bool   valid{ false };
            double sign{ 1.0 };
            double offset{ 0.0 };
            double agreement{ 0.0 };  // 0 to 1
        };

        Fit fit_of(int a_index)
        {
            const auto& c = g_calibration[a_index];
            Fit         best;
            if (c.count < 6 || c.last_days - c.first_days < 0.15) {
                return best;
            }
            for (int h = 0; h < 2; ++h) {
                const double r = std::sqrt(c.sum_cos[h] * c.sum_cos[h] + c.sum_sin[h] * c.sum_sin[h]) / c.count;
                if (r > best.agreement) {
                    best.agreement = r;
                    best.sign = h == 0 ? 1.0 : -1.0;
                    best.offset = std::atan2(c.sum_sin[h], c.sum_cos[h]) * 180.0 / pi;
                }
            }
            best.valid = best.agreement > 0.9;
            return best;
        }

        struct Vec
        {
            double x, y, z;
        };

        // a point on a circle around the north-south line: dec = height (+ north), phi = 0 east horizon,
        // 90 overhead, 180 west horizon.
        Vec on_circle(double a_dec_deg, double a_phi_deg)
        {
            const double d = a_dec_deg * pi / 180.0;
            const double p = a_phi_deg * pi / 180.0;
            return { std::cos(d) * std::cos(p), std::sin(d), std::cos(d) * std::sin(p) };
        }

        // the sun on sky sync's alternate path (see sunpath.h).
        Vec on_alternate_path(double a_angle_deg, double a_phi_deg)
        {
            const double t = a_angle_deg * pi / 180.0;
            const double p = a_phi_deg * pi / 180.0;
            return { std::cos(p), -std::sin(p) * std::cos(t), std::sin(p) * std::sin(t) };
        }

        double separation_deg(const Vec& a, const Vec& b)
        {
            return std::acos(std::clamp(a.x * b.x + a.y * b.y + a.z * b.z, -1.0, 1.0)) * 180.0 / pi;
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

    void set_measured_declinations(double a_sun, double a_masser, double a_secunda)
    {
        // each value is kept when it changes by less than a degree, so the forecast is not redone all the time.
        const auto update = [](std::atomic<double>& a_stored, double a_new, const char* a_name) {
            if (a_new > 900.0 || !std::isfinite(a_new)) {
                return;
            }
            const double old = a_stored.load();
            if (old > 900.0 || std::abs(old - a_new) > 1.0) {
                a_stored = a_new;
                SKSE::log::info("path height measured in the sky: {} {:.1f} degrees (+ north, - south).", a_name, a_new);
                request_rebuild();
            }
        };
        update(g_dec_sun, a_sun, "sun");
        update(g_dec_masser, a_masser, "masser");
        update(g_dec_secunda, a_secunda, "secunda");
    }

    double moon_angle_deg(int a_which, double a_days_passed)
    {
        return angle_at(a_which == 1 ? g_masser : g_secunda, a_days_passed);
    }

    void add_moon_sample(int a_which, double a_live_angle, double a_days_passed)
    {
        auto& c = g_calibration[a_which == 1 ? 0 : 1];
        const double f = moon_angle_deg(a_which, a_days_passed);
        if (c.count == 0) {
            c.first_days = a_days_passed;
        }
        c.last_days = a_days_passed;
        ++c.count;
        const double plus = (a_live_angle - f) * pi / 180.0;
        const double minus = (a_live_angle + f) * pi / 180.0;
        c.sum_cos[0] += std::cos(plus);
        c.sum_sin[0] += std::sin(plus);
        c.sum_cos[1] += std::cos(minus);
        c.sum_sin[1] += std::sin(minus);

        static bool announced[2]{ false, false };
        const auto  fit = fit_of(a_which == 1 ? 0 : 1);
        if (fit.valid && !announced[a_which == 1 ? 0 : 1]) {
            announced[a_which == 1 ? 0 : 1] = true;
            SKSE::log::info("moon calibration {}: live angle = {}formula + {:.1f} degrees (agreement {:.2f}, {} samples).", a_which == 1 ? "masser" : "secunda",
                fit.sign > 0 ? "" : "-", fit.offset, fit.agreement, c.count);
            request_rebuild();
        }
    }

    std::string moon_calibration_text()
    {
        std::string text;
        for (int i = 0; i < 2; ++i) {
            const auto fit = fit_of(i);
            text += std::format("{}{}: {}", i ? ", " : "", i == 0 ? "masser" : "secunda",
                fit.valid ? std::format("matched (offset {:.0f}, agreement {:.2f})", fit.offset, fit.agreement) : std::format("waiting for samples ({})", g_calibration[i].count));
        }
        return text;
    }

    void set_size_scale(float a_sun, float a_masser, float a_secunda)
    {
        const auto differs = [](float a_old, float a_new) { return a_new > 0.0f && std::abs(a_new - a_old) > 0.001f; };
        if (differs(g_scale_sun, a_sun) || differs(g_scale_masser, a_masser) || differs(g_scale_secunda, a_secunda)) {
            g_scale_sun = a_sun;
            g_scale_masser = a_masser;
            g_scale_secunda = a_secunda;
            SKSE::log::info("game size settings: sun x{:.2f}, masser x{:.2f}, secunda x{:.2f} of the defaults.", a_sun, a_masser, a_secunda);
            request_rebuild();
        }
    }

    double configured_radius(int a_which)
    {
        const auto& s = settings::get();
        const double cs = g_cs_radius[a_which].load();
        if (cs > 0.0) {
            return cs;
        }
        const double base = a_which == 0 ? s.sun_radius : a_which == 1 ? s.masser_radius : s.secunda_radius;
        return base * size_scale(a_which);
    }

    bool has_cs_radius(int a_which) { return g_cs_radius[a_which].load() > 0.0; }

    std::string size_text()
    {
        std::scoped_lock lock(g_mutex);
        return g_size_text;
    }

    float size_scale(int a_which)
    {
        return a_which == 0 ? g_scale_sun.load() : a_which == 1 ? g_scale_masser.load() : g_scale_secunda.load();
    }

    std::string sun_path_text()
    {
        std::scoped_lock lock(g_mutex);
        return g_sun_path_text;
    }

    void request_rebuild() { g_dirty = true; }
    bool rebuild_pending()
    {
        // rate limit: at most one forecast every 3 seconds, whatever asks for it.
        return g_dirty && std::chrono::steady_clock::now() - g_last_rebuild > 3s;
    }

    void rebuild(RE::Sky* a_sky)
    {
        g_dirty = false;
        g_last_rebuild = std::chrono::steady_clock::now();
        auto* calendar = RE::Calendar::GetSingleton();
        if (!calendar) {
            return;
        }
        read_moon_mod_ini();

        const auto&  s = settings::get();
        // sizes, best source first: community shaders (physical sky) if it is on, then what is
        // measured in the sky, then the game's own size settings (ini radius scaled by them).
        const auto sizes = s.cs_sizes ? sunpath::read_sizes() : sunpath::Sizes{};
        g_cs_radius[0] = sizes.sun;
        g_cs_radius[1] = sizes.masser;
        g_cs_radius[2] = sizes.secunda;
        SKSE::log::info("sizes for the forecast: {}.", sizes.text);
        const auto pick = [&](int a_which, double a_cs, float a_live) {
            if (a_cs > 0.0) {
                return a_cs;
            }
            return a_live > 0.0f ? static_cast<double>(a_live) : configured_radius(a_which);
        };
        const double rs = pick(0, sizes.sun, 0.0f);
        const double rma = pick(1, sizes.masser, 0.0f);
        const double rse = pick(2, sizes.secunda, 0.0f);

        // the sun's path: pick by setting, or what the sky sync file says.
        const auto sync = sunpath::read();
        bool         alt = false;
        double       alt_angle = 95.0;
        std::string  sun_path_text;
        switch (s.sun_mode) {
        case 1:
            sun_path_text = "vanilla sun (set by hand)";
            break;
        case 2:
        case 3:
        case 4:
            alt = true;
            alt_angle = s.sun_mode == 2 ? 55.0 : s.sun_mode == 3 ? 125.0 : 90.0 + s.sun_custom_angle;
            sun_path_text = std::format("{} (set by hand, leans {:.0f} degrees {})", s.sun_mode == 2 ? "southern" : s.sun_mode == 3 ? "northern" : "custom",
                std::abs(90.0 - alt_angle), 90.0 - alt_angle >= 0.0 ? "south" : "north");
            break;
        default:
            alt = sync.alternate;
            alt_angle = sync.angle;
            sun_path_text = sync.text;
            break;
        }
        // vanilla sun: a circle around the north-south line, at the height measured in the sky (default 5 north).
        const double sun_dec = g_dec_sun.load() < 900.0 ? g_dec_sun.load() : 5.0;
        const double masser_dec = g_dec_masser.load() < 900.0 ? g_dec_masser.load() : s.masser_tilt;
        const double secunda_dec = g_dec_secunda.load() < 900.0 ? g_dec_secunda.load() : s.secunda_tilt;
        SKSE::log::info("sun path for the forecast: {}.", sun_path_text);
        SKSE::log::info("circle heights: sun {:.1f} (used when vanilla), masser {:.1f}, secunda {:.1f} degrees.", sun_dec, masser_dec, secunda_dec);

        // moons: live angle = sign * moon mod's formula + offset. measured when enough samples, else the ini horizon.
        const Fit fit_masser = fit_of(0);
        const Fit fit_secunda = fit_of(1);
        SKSE::log::info("moon calibration: {}.", moon_calibration_text());
        const auto moon_phi = [&](const Cycle& a_cycle, const Fit& a_fit, double a_days) {
            const double f = angle_at(a_cycle, a_days);
            return a_fit.valid ? a_fit.sign * f + a_fit.offset : f - s.moon_horizon;
        };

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
                const double sun_phi = 180.0 * (hour - rise) / (set - rise);
                const Vec    sun = alt ? on_alternate_path(alt_angle, sun_phi) : on_circle(sun_dec, sun_phi);
                const double days = day + minute / 1440.0;

                const auto check = [&](const Cycle& a_cycle, const Fit& a_fit, double a_dec, double a_radius, Track& a_track) {
                    const Vec    moon = on_circle(a_dec, moon_phi(a_cycle, a_fit, days));
                    const double d = separation_deg(sun, moon);
                    if (d < rs + a_radius) {
                        a_track.active = true;
                        if (d < a_track.best) {
                            a_track.best = d;
                            a_track.minute = minute;
                        }
                    }
                };
                check(g_masser, fit_masser, masser_dec, rma, masser);
                check(g_secunda, fit_secunda, secunda_dec, rse, secunda);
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
        g_sun_path_text = sun_path_text;
        g_size_text = sizes.text;
    }

    std::vector<Eclipse> list()
    {
        std::scoped_lock lock(g_mutex);
        return g_list;
    }

    void for_each(const std::function<void(const Eclipse&)>& a_visit)
    {
        std::scoped_lock lock(g_mutex);
        for (const auto& e : g_list) {
            a_visit(e);
        }
    }
}

extern "C" __declspec(dllexport) bool EclipseSky_GetRange(double a_from_days, double a_to_days, EclipseSkyEntry* a_out)
{
    if (!a_out) {
        return false;
    }
    EclipseSkyEntry out{ 0, 0, 0.0f, 0, 0.0 };
    es::predict::for_each([&](const es::predict::Eclipse& e) {
        const double peak = e.day + e.minute / 1440.0;
        if (peak < a_from_days || peak >= a_to_days) {
            return;
        }
        out.moon |= e.masser ? 1 : 2;
        if (static_cast<std::int32_t>(e.kind) > out.kind || (static_cast<std::int32_t>(e.kind) == out.kind && e.cover > out.cover)) {
            out.kind = static_cast<std::int32_t>(e.kind);
            out.cover = e.cover;
            out.peak_days = peak;
        }
    });
    if (out.moon == 0) {
        return false;
    }
    *a_out = out;
    return true;
}
