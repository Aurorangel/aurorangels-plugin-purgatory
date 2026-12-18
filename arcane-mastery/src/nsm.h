#pragma once
#include "SkillMenuAPI.h"

namespace am::nsm
{
    // finds the nsm dll and its api. false if nsm is missing or too old (needs api v5).
    bool connect();
    SkillMenuAPI::Interface* api();
}
