#pragma once

// settings stored in Data/SKSE/Plugins/unlimitedpowers.ini.

namespace unlimitedpowers::settings
{
    // one line of the [powers] section: "name = plugin|form id".
    struct entry
    {
        std::string   name;
        std::string   plugin;
        std::uint32_t local_id{ 0 };  // form id without the load order part
    };

    // reads the ini. bad lines are written to the log and skipped.
    void load();

    bool all_powers();
    void set_all_powers(bool a_on);

    const std::vector<entry>& entries();

    // writes "allpowers" to the ini (the list is only edited by hand).
    void save();
}
