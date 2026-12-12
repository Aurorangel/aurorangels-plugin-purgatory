#pragma once

// settings stored in Data/SKSE/Plugins/calendarwaitmenu.ini.

namespace cwm::settings
{
    inline constexpr float speed_min = 0.25f;
    inline constexpr float speed_max = 10.0f;

    void load();
    void save();

    bool  replace_wait();
    void  set_replace_wait(bool a_on);
    bool  replace_sleep();
    void  set_replace_sleep(bool a_on);
    float wait_speed();
    void  set_wait_speed(float a_speed);
    bool  notifications();
    void  set_notifications(bool a_on);

    bool  window_pinned();  // window locked in the middle of the screen
    void  set_window_pinned(bool a_on);
    float moon_horizon();  // degrees, shifts which half of the moon's turn counts as "up"
    void  set_moon_horizon(float a_degrees);
    int   night_start();  // hour the night begins (12 to 23). moons are checked from here...
    void  set_night_start(int a_hour);
    int   night_end();  // ...to this hour of the next morning (1 to 12)
    void  set_night_end(int a_hour);

    bool missives_calendar();
    void set_missives_calendar(bool a_on);
    bool missives_map_box();
    void set_missives_map_box(bool a_on);
}
