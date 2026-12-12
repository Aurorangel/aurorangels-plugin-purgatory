#pragma once

// waits (or sleeps) until a target time, using the game's own wait: the same code the
// vanilla menu runs, so npcs, shops, crimes, vampirism, well rested etc. all work as usual.
//
// how it goes:
//  1. minutes first: the game only waits whole hours, so the leftover minutes are added to
//     the clock directly (always forward, less than an hour).
//  2. whole hours: the game's wait, at most 24 hours at a time (the vanilla limit).
//  3. alarms: the wait stops at an alarm's time and asks if you want to keep going.
//
// never goes back in time: a target in the past is refused.

namespace cwm::waiter
{
    enum class State
    {
        kIdle,
        kRunning,
        kStoppedByAlarm,
        kFinished
    };

    // starts waiting until a_target (absolute minutes). false if the target is not in the future.
    bool begin(double a_target, bool a_sleeping);

    // call every frame while the calendar is open: moves the wait forward on the main thread.
    void frame();

    State       state();
    bool        sleeping();
    double      target();
    std::string alarm_text();  // when stopped by an alarm

    void resume();  // after an alarm: keep going to the same target
    void cancel();  // stop the wait now (back to the calendar). time already passed stays passed.
    void reset();   // back to idle (window closed)

    // a wait ran since the calendar opened. the game closes its own (hidden) wait menu when its
    // wait ends, so after that the calendar no longer follows that menu.
    bool ran();
}
