#include "pch.h"

#include "date.h"
#include "eclipse.h"

// windows.h after commonlib: GetProcAddress.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

namespace cwm::eclipse
{
    namespace
    {
        // must match EclipseSkyEntry in eclipse sky's predict.h.
        struct Entry
        {
            std::int32_t moon;
            std::int32_t kind;
            float        cover;
            std::int32_t reserved;
            double       peak_days;
        };
        using GetRange = bool (*)(double, double, Entry*);

        GetRange find()
        {
            static GetRange function = nullptr;
            static bool     looked = false;
            if (!looked || (!function && GetModuleHandleW(L"eclipsesky.dll"))) {
                looked = true;
                if (const auto module = GetModuleHandleW(L"eclipsesky.dll")) {
                    function = reinterpret_cast<GetRange>(GetProcAddress(module, "EclipseSky_GetRange"));
                }
            }
            return function;
        }
    }

    bool installed() { return find() != nullptr; }

    std::optional<Info> on_day(int a_index)
    {
        const auto function = find();
        auto*      calendar = RE::Calendar::GetSingleton();
        const double now = date::now_minutes();
        if (!function || !calendar || now <= 0.0) {
            return std::nullopt;
        }
        // the calendar day as a range of game days passed: its start is "days passed now" plus the
        // minutes between now and the start of that day.
        const double start_minute = date::to_minutes(date::from_index(a_index), 0);
        const double days_now = calendar->GetDaysPassed();
        const double from = days_now + (start_minute - now) / date::minutes_per_day;

        Entry entry{};
        if (!function(from, from + 1.0, &entry)) {
            return std::nullopt;
        }
        Info info;
        info.masser = (entry.moon & 1) != 0;
        info.secunda = (entry.moon & 2) != 0;
        info.kind = entry.kind;
        info.cover = entry.cover;
        info.minute = std::clamp(static_cast<int>((entry.peak_days - from) * date::minutes_per_day), 0, date::minutes_per_day - 1);
        return info;
    }

    std::string describe(const Info& a_info)
    {
        const char* kind = a_info.kind >= 3 ? "total" : a_info.kind == 2 ? "annular" : "partial";
        const char* moon = a_info.masser && a_info.secunda ? "masser and secunda" : a_info.masser ? "masser" : "secunda";
        return std::format("{} solar eclipse by {} at {} ({:.0f}% of the sun)", kind, moon, date::format_clock(a_info.minute), a_info.cover * 100.0f);
    }
}
