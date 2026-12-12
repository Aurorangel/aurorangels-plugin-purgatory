#pragma once

// tamrielic calendar math. skyrim has 12 months, 365 days a year, no leap years, and a
// 7 day week (sundas to loredas).
//
// times are kept as "absolute minutes": minutes since the 1st of morning star of year 0.
// that makes "is this before or after now" a simple number compare.

namespace cwm::date
{
    inline constexpr int months_per_year = 12;
    inline constexpr int days_per_year = 365;
    inline constexpr int days_per_week = 7;
    inline constexpr int minutes_per_day = 24 * 60;

    struct Date
    {
        int year{ 201 };
        int month{ 0 };  // 0 = morning star ... 11 = evening star
        int day{ 1 };    // 1 based

        bool operator==(const Date&) const = default;
    };

    int days_in_month(int a_month);

    // days since the 1st of morning star of year 0, and back.
    int  to_index(const Date& a_date);
    Date from_index(int a_index);

    // the current game date and time. false while no game is loaded.
    struct Now
    {
        Date   date;
        double hour{ 0.0 };  // 0 to 24 (can go a bit over 24 for a frame, it still adds up right)
        int    weekday{ 0 };  // 0 = sundas
    };
    bool read_now(Now& a_out);

    double now_minutes();  // absolute minutes of the current game time, 0 if no game
    double to_minutes(const Date& a_date, int a_minute_of_day);

    int weekday(const Date& a_date, const Now& a_now);  // 0 = sundas

    const char* month_name(int a_month);      // "morning star"
    const char* weekday_name(int a_weekday);  // "sundas"
    const char* weekday_short(int a_weekday); // "sun"

    std::string ordinal(int a_day);                                 // "17th"
    std::string format_date(const Date& a_date, const Now& a_now);  // "loredas, 17th of last seed, 4e 201"
    std::string format_clock(int a_minute_of_day);                  // "08:30"
    std::string format_span(double a_minutes);                      // "2 days, 3 hours, 5 minutes"
}
