#pragma once

// runs the learning in small steps, so the game never freezes.
// a background thread only handles the timing; every game change happens on the main thread.

namespace learnallenchants::unlocker
{
    enum class state
    {
        idle,
        running,
        done,
        stopped
    };

    // starts learning with the current settings. does nothing if already running or analyzing.
    void start();

    // asks a running job to stop after the current step.
    void stop();

    // writes a full report to the log without changing anything in the game.
    void analyze();

    state       get_state();
    bool        is_analyzing();
    std::size_t get_done();
    std::size_t get_total();
}
