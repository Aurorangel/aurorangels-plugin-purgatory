#pragma once

#include "date.h"

// missives (nexus se 17576) compatibility, found at runtime: no patch needed.
//
// only the missives courier quests have a deadline. their script (_M_QuestCourierScript)
// keeps it in the "DeliveryDate" property: a GameDaysPassed value. the quest fails once
// GameDaysPassed goes past it. we read that property through the papyrus vm (read only,
// nothing is changed in missives).

namespace cwm::missives
{
    struct Deadline
    {
        std::string quest;      // quest name shown in the journal
        std::string recipient;  // who gets the delivery
        std::string place;      // where the recipient is now (can be empty)
        double      time{ 0 };  // absolute minutes (see date.h): the moment it fails (midnight)

        // the last day you can still deliver: the day before the one the deadline falls on.
        // missives stores a whole day number and fails the quest once GameDaysPassed goes past
        // it, so the quest is already late from 00:00 of that day.
        int last_day() const { return static_cast<int>(std::floor((time - 1.0) / date::minutes_per_day)); }
    };

    bool installed();  // missives.esp is loaded

    // reads the running courier quests again. call on the main thread.
    void refresh();

    std::vector<Deadline> deadlines();               // from the last refresh
    std::vector<Deadline> deadlines_on_day(int a_day);  // date::to_index
}
