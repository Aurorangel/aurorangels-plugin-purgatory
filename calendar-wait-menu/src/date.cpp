#include "pch.h"

#include "date.h"

namespace cwm::date
{
    namespace
    {
        constexpr int month_days[months_per_year] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

        constexpr const char* month_names[months_per_year] = {
            "morning star", "sun's dawn", "first seed", "rain's hand", "second seed", "midyear",
            "sun's height", "last seed", "hearthfire", "frostfall", "sun's dusk", "evening star"
        };

        constexpr const char* weekday_names[days_per_week] = {
            "sundas", "morndas", "tirdas", "middas", "turdas", "fredas", "loredas"
        };

        constexpr const char* weekday_shorts[days_per_week] = {
            "sun", "mor", "tir", "mid", "tur", "fre", "lor"
        };

        int month_start(int a_month)
        {
            int total = 0;
            for (int m = 0; m < a_month; ++m) {
                total += month_days[m];
            }
            return total;
        }

        int positive_mod(int a_value, int a_mod) { return ((a_value % a_mod) + a_mod) % a_mod; }
    }

    int days_in_month(int a_month) { return month_days[std::clamp(a_month, 0, months_per_year - 1)]; }

    int to_index(const Date& a_date)
    {
        return a_date.year * days_per_year + month_start(a_date.month) + (a_date.day - 1);
    }

    Date from_index(int a_index)
    {
        Date out;
        out.year = a_index / days_per_year;
        int rest = a_index % days_per_year;
        out.month = 0;
        while (out.month < months_per_year - 1 && rest >= month_days[out.month]) {
            rest -= month_days[out.month];
            ++out.month;
        }
        out.day = rest + 1;
        return out;
    }

    bool read_now(Now& a_out)
    {
        auto* calendar = RE::Calendar::GetSingleton();
        if (!calendar || !calendar->gameYear || !calendar->gameMonth || !calendar->gameDay || !calendar->gameHour) {
            return false;
        }
        a_out.date.year = static_cast<int>(calendar->GetYear());
        a_out.date.month = std::clamp(static_cast<int>(calendar->GetMonth()), 0, months_per_year - 1);
        a_out.date.day = std::clamp(static_cast<int>(calendar->GetDay()), 1, days_in_month(a_out.date.month));
        a_out.hour = calendar->GetHour();
        a_out.weekday = static_cast<int>(calendar->GetDayOfWeek()) % days_per_week;
        return true;
    }

    double now_minutes()
    {
        Now now;
        if (!read_now(now)) {
            return 0.0;
        }
        return static_cast<double>(to_index(now.date)) * minutes_per_day + now.hour * 60.0;
    }

    double to_minutes(const Date& a_date, int a_minute_of_day)
    {
        return static_cast<double>(to_index(a_date)) * minutes_per_day + a_minute_of_day;
    }

    int weekday(const Date& a_date, const Now& a_now)
    {
        return positive_mod(a_now.weekday + (to_index(a_date) - to_index(a_now.date)), days_per_week);
    }

    const char* month_name(int a_month) { return month_names[std::clamp(a_month, 0, months_per_year - 1)]; }
    const char* weekday_name(int a_weekday) { return weekday_names[positive_mod(a_weekday, days_per_week)]; }
    const char* weekday_short(int a_weekday) { return weekday_shorts[positive_mod(a_weekday, days_per_week)]; }

    std::string ordinal(int a_day)
    {
        const char* suffix = "th";
        if (a_day % 100 < 11 || a_day % 100 > 13) {
            switch (a_day % 10) {
            case 1:
                suffix = "st";
                break;
            case 2:
                suffix = "nd";
                break;
            case 3:
                suffix = "rd";
                break;
            default:
                break;
            }
        }
        return std::format("{}{}", a_day, suffix);
    }

    std::string format_date(const Date& a_date, const Now& a_now)
    {
        return std::format("{}, {} of {}, 4e {}", weekday_name(weekday(a_date, a_now)), ordinal(a_date.day),
            month_name(a_date.month), a_date.year);
    }

    std::string format_clock(int a_minute_of_day)
    {
        a_minute_of_day = positive_mod(a_minute_of_day, minutes_per_day);
        return std::format("{:02}:{:02}", a_minute_of_day / 60, a_minute_of_day % 60);
    }

    std::string format_span(double a_minutes)
    {
        auto total = static_cast<long long>(std::llround((std::max)(a_minutes, 0.0)));
        const auto days = total / minutes_per_day;
        const auto hours = (total % minutes_per_day) / 60;
        const auto minutes = total % 60;

        std::string out;
        auto add = [&](long long a_value, const char* a_one, const char* a_many) {
            if (a_value == 0) {
                return;
            }
            if (!out.empty()) {
                out += ", ";
            }
            out += std::format("{} {}", a_value, a_value == 1 ? a_one : a_many);
        };
        add(days, "day", "days");
        add(hours, "hour", "hours");
        add(minutes, "minute", "minutes");
        return out.empty() ? "less than a minute"s : out;
    }
}
