#pragma once

// lore holidays and events of the tamrielic calendar, and the seasons.
// the events live in Data/SKSE/Plugins/calendarwaitmenu_events.ini (editable), read again
// every time the calendar opens.

namespace cwm::events
{
    struct Event
    {
        int         month{ 0 };  // 0 = morning star
        int         day{ 1 };
        std::string name;
        std::string about;
        int         year{ 0 };  // only on this year (0 = every year)
    };

    void load();  // reads the events file

    // events on a day of a given year.
    std::vector<Event> on_day(int a_year, int a_month, int a_day);

    const char* season(int a_month);  // "winter", "spring", "summer", "autumn"
}
