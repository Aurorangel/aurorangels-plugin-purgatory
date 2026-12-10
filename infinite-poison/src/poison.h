#pragma once

// the two jobs of the mod: keeping the player's poison forever, and cleaning it off on request.

namespace infinitepoison::poison
{
    // patches the two places where the game spends a poison charge (melee hits and arrow hits).
    // call once, while the plugin loads.
    void install_hooks();

    // true when both patches were written. false means this game version has different code
    // at those places, so poison runs out as usual for the attack type that failed (see the log).
    bool are_hooks_installed();

    // removes the poison from every weapon the player has equipped (both hands) and shows a
    // notification. must run on the game's main thread: use request_clean() from other threads.
    void clean_equipped();

    // queues clean_equipped() to run on the main thread. safe to call from any thread.
    void request_clean();

    // text of the last clean ("poison removed from ...", "no poison to remove."), shown in the menu.
    std::string last_result();
}
