#pragma once

// settings stored in Data/SKSE/Plugins/dismisssummons.ini.

namespace dismisssummons::settings
{
    // reads the ini. missing values keep their defaults.
    void load();

    // writes every value to the ini.
    void save();

    float base_level();
    float per_level();
    bool  ignore_level();
    bool  only_conjuration();
    bool  give_spell();
    int   magicka_cost();

    void set_base_level(float a_value);
    void set_per_level(float a_value);
    void set_ignore_level(bool a_on);
    void set_only_conjuration(bool a_on);
    void set_give_spell(bool a_on);
    void set_magicka_cost(int a_value);
}
