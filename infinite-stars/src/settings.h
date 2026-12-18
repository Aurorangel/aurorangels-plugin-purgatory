#pragma once

// settings stored in Data/SKSE/Plugins/infinitestars.ini.
// every value is read and written from more than one thread (menu and game), so they are atomic.

namespace infinitestars::settings
{
    // reads the ini. missing keys use the defaults (both stars on, rescue on, no notification, short log).
    void load();

    bool azuras_star();
    bool black_star();
    bool notify();
    bool verbose_log();
    bool rescue();

    void set_azuras_star(bool a_on);
    void set_black_star(bool a_on);
    void set_notify(bool a_on);
    void set_verbose_log(bool a_on);
    void set_rescue(bool a_on);

    // writes every setting to the ini. the menu calls it after each change (auto save).
    void save();
}
