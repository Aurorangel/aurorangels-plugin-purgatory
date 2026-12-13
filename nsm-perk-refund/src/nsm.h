#pragma once

#include "SkillMenuAPI.h"

// connection to new skill menu (nsm) through its own dll api.
namespace nsmperkrefund::nsm
{
    // finds the nsm dll and its api. call once, after every skse plugin is loaded.
    // returns false (and logs why) if nsm is missing or too old.
    bool connect();

    // the api, or nullptr if connect() failed.
    SkillMenuAPI::Interface* api();
}
