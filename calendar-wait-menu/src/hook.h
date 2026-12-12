#pragma once

// swaps the vanilla wait / sleep menu for the calendar.
//
// the vanilla menu still opens (so the game's own checks run: no waiting in combat, with
// enemies near, while falling, etc.), but it is made invisible and the calendar shows on top.
// keeping it open also keeps you lying in bed while you pick a time. no .swf is changed,
// so any ui theme works.

namespace cwm::hook
{
    void register_events();  // call on kDataLoaded

    // warns once if another mod that replaces the wait menu (modern wait menu) is loaded.
    void check_conflicts();
}
