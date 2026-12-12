#include "pch.h"

#include "date.h"
#include "moons.h"
#include "settings.h"

// windows.h after commonlib: GetModuleHandleW.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

#include <fstream>

namespace cwm::moons
{
    namespace
    {
        struct Cycle
        {
            double             speed;
            std::uint32_t      phase_length;
            double             offset;
            std::vector<Phase> phases;
        };

        // moon mod's defaults (same as its po3_MoonMod.ini), used if the ini can't be read.
        Cycle g_masser{ 0.23958333333, 3, 0.3125,
            { Phase::kFull, Phase::kWaningGibbous, Phase::kThirdQuarter, Phase::kWaningCrescent, Phase::kNew,
                Phase::kWaxingCrescent, Phase::kFirstQuarter, Phase::kWaxingGibbous } };
        Cycle g_secunda{ 0.2375, 1, 0.325,
            { Phase::kFull, Phase::kFull, Phase::kFull, Phase::kWaningGibbous, Phase::kWaningGibbous,
                Phase::kThirdQuarter, Phase::kThirdQuarter, Phase::kThirdQuarter, Phase::kWaningCrescent,
                Phase::kWaningCrescent, Phase::kNew, Phase::kNew, Phase::kNew, Phase::kWaxingCrescent,
                Phase::kWaxingCrescent, Phase::kFirstQuarter, Phase::kFirstQuarter, Phase::kFirstQuarter,
                Phase::kWaxingGibbous, Phase::kWaxingGibbous } };

        bool g_loaded = false;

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

        // the phase a texture path stands for (masser_half_wax.dds -> half moon, waxing).
        std::optional<Phase> phase_from_path(const std::string& a_path)
        {
            const auto path = lower(a_path);
            if (path.find("three_wan") != std::string::npos) return Phase::kWaningGibbous;
            if (path.find("half_wan") != std::string::npos) return Phase::kThirdQuarter;
            if (path.find("one_wan") != std::string::npos) return Phase::kWaningCrescent;
            if (path.find("three_wax") != std::string::npos) return Phase::kWaxingGibbous;
            if (path.find("half_wax") != std::string::npos) return Phase::kFirstQuarter;
            if (path.find("one_wax") != std::string::npos) return Phase::kWaxingCrescent;
            if (path.find("_new") != std::string::npos) return Phase::kNew;
            if (path.find("_full") != std::string::npos) return Phase::kFull;
            return std::nullopt;
        }

        // reads one moon's section. keys can repeat (sPhasePath), so this is a small reader
        // instead of the windows ini functions.
        void read_ini()
        {
            std::ifstream file(std::filesystem::path(L"Data/SKSE/Plugins/po3_MoonMod.ini"));
            if (!file) {
                SKSE::log::warn("po3_MoonMod.ini not found, using moon mod's default cycles.");
                return;
            }
            Cycle masser{ g_masser.speed, g_masser.phase_length, g_masser.offset, {} };
            Cycle secunda{ g_secunda.speed, g_secunda.phase_length, g_secunda.offset, {} };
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
                    } else if (key == "iphaselengthindays") {
                        current->phase_length = static_cast<std::uint32_t>(std::stoul(value));
                    } else if (key == "fdaysoffset") {
                        current->offset = std::stod(value);
                    } else if (key == "sphasepath") {
                        if (auto phase = phase_from_path(value)) {
                            current->phases.push_back(*phase);
                        }
                    }
                } catch (...) {
                    SKSE::log::warn("po3_MoonMod.ini: could not read '{}'.", line);
                }
            }

            if (masser.phases.empty()) {
                masser.phases = g_masser.phases;
            }
            if (secunda.phases.empty()) {
                secunda.phases = g_secunda.phases;
            }
            g_masser = std::move(masser);
            g_secunda = std::move(secunda);
            SKSE::log::info("moon mod cycles read: masser {} phases x {} days, secunda {} phases x {} days.",
                g_masser.phases.size(), g_masser.phase_length, g_secunda.phases.size(), g_secunda.phase_length);
        }

        Phase phase_at(const Cycle& a_cycle, double a_days_passed)
        {
            if (a_cycle.phases.empty() || a_cycle.phase_length == 0) {
                return Phase::kFull;
            }
            const auto days = static_cast<std::uint64_t>(std::floor(a_days_passed));
            const auto index = days % (a_cycle.phases.size() * a_cycle.phase_length) / a_cycle.phase_length;
            return a_cycle.phases[static_cast<std::size_t>(index)];
        }

        // moon mod's sky angle, in degrees (0 to 360).
        double angle_at(const Cycle& a_cycle, double a_days_passed)
        {
            const double turns = (a_days_passed + a_cycle.offset) * a_cycle.speed * 4.0;
            return (turns - std::floor(turns)) * 360.0;
        }

        // above the horizon: the half of the turn set by the "moonhorizon" setting.
        bool up_at(const Cycle& a_cycle, double a_days_passed)
        {
            double angle = angle_at(a_cycle, a_days_passed) - settings::moon_horizon();
            angle = std::fmod(std::fmod(angle, 360.0) + 360.0, 360.0);
            return angle > 0.0 && angle < 180.0;
        }

        std::string clock(int a_minute)
        {
            a_minute %= date::minutes_per_day;
            return std::format("{:02}:{:02}", a_minute / 60, a_minute % 60);
        }

        // the whole night, checked every 10 minutes: the moon counts as seen if it is up at any
        // of them, and the times it rises and sets go to the day's tooltip.
        // a_days_at: game days passed at a minute counted from the start of the calendar day.
        template <class F>
        Moon moon_on(const Cycle& a_cycle, double a_after_midnight, int a_from, int a_to, F&& a_days_at)
        {
            constexpr int step = 10;

            Moon moon;
            moon.phase = phase_at(a_cycle, a_after_midnight);

            std::vector<std::pair<int, int>> spans;  // [rise, set) in minutes of the calendar day
            bool                             up_before = false;
            for (int minute = a_from; minute <= a_to; minute += step) {
                const bool up = up_at(a_cycle, a_days_at(minute));
                if (up && !up_before) {
                    spans.emplace_back(minute, a_to);
                } else if (!up && up_before) {
                    spans.back().second = minute;
                }
                up_before = up;
            }

            moon.visible = !spans.empty();
            if (spans.empty()) {
                moon.sky = "below the horizon tonight";
            } else if (spans.size() == 1 && spans[0].first == a_from && spans[0].second == a_to) {
                moon.sky = "up all night";
            } else {
                for (const auto& [rise, set] : spans) {
                    const std::string from = rise == a_from ? "dusk" : clock(rise);
                    const std::string to = set == a_to ? "dawn" : clock(set);
                    moon.sky += std::format("{}{} - {}", moon.sky.empty() ? "" : ", ", from, to);
                }
            }
            return moon;
        }
    }

    void load()
    {
        g_loaded = GetModuleHandleW(L"po3_MoonMod.dll") != nullptr;
        if (!g_loaded) {
            SKSE::log::warn("moon mod (po3_MoonMod.dll) is not loaded. moon phases are hidden.");
        }
        read_ini();
    }

    bool moon_mod_loaded() { return g_loaded; }

    Night night(int a_day)
    {
        Night out;
        auto* calendar = RE::Calendar::GetSingleton();
        if (!g_loaded || !calendar) {
            return out;
        }
        const double now = date::now_minutes();
        const double days_passed = calendar->GetDaysPassed();
        auto         days_at = [&](int a_minute) {
            return days_passed + (date::to_minutes(date::from_index(a_day), 0) + a_minute - now) / date::minutes_per_day;
        };
        const double after_midnight = days_at(26 * 60);  // 02:00 of the next day: the phase of the night
        if (after_midnight < 0.0) {
            return out;  // before the game's first day
        }
        const int from = settings::night_start() * 60;
        const int to = (24 + settings::night_end()) * 60;
        out.valid = true;
        out.masser = moon_on(g_masser, after_midnight, from, to, days_at);
        out.secunda = moon_on(g_secunda, after_midnight, from, to, days_at);
        out.alignment = out.masser.phase == out.secunda.phase;
        return out;
    }

    const char* phase_name(Phase a_phase)
    {
        switch (a_phase) {
        case Phase::kNew:
            return "new";
        case Phase::kWaxingCrescent:
            return "first quarter";
        case Phase::kFirstQuarter:
            return "half moon, waxing";
        case Phase::kWaxingGibbous:
            return "three quarters, waxing";
        case Phase::kFull:
            return "full";
        case Phase::kWaningGibbous:
            return "three quarters, waning";
        case Phase::kThirdQuarter:
            return "half moon, waning";
        default:
            return "last quarter";
        }
    }

    const char* phase_hint(Phase a_phase)
    {
        switch (a_phase) {
        case Phase::kNew:
            return "dark";
        case Phase::kWaxingCrescent:
            return "a quarter lit, growing";
        case Phase::kFirstQuarter:
            return "half lit, growing";
        case Phase::kWaxingGibbous:
            return "three quarters lit, growing";
        case Phase::kFull:
            return "all lit";
        case Phase::kWaningGibbous:
            return "three quarters lit, shrinking";
        case Phase::kThirdQuarter:
            return "half lit, shrinking";
        default:
            return "a quarter lit, shrinking";
        }
    }

    // same steps as moon mod's textures: one / half / three quarters lit.
    float lit_fraction(Phase a_phase)
    {
        switch (a_phase) {
        case Phase::kNew:
            return 0.0f;
        case Phase::kWaxingCrescent:
        case Phase::kWaningCrescent:
            return 0.25f;
        case Phase::kFirstQuarter:
        case Phase::kThirdQuarter:
            return 0.5f;
        case Phase::kWaxingGibbous:
        case Phase::kWaningGibbous:
            return 0.75f;
        default:
            return 1.0f;
        }
    }

    bool waxing(Phase a_phase)
    {
        return a_phase == Phase::kWaxingCrescent || a_phase == Phase::kFirstQuarter || a_phase == Phase::kWaxingGibbous;
    }
}
