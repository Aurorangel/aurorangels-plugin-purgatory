#pragma once

// finds the soul gem mods this plugin has to live with (at runtime, by plugin name).

namespace infinitestars::compat
{
    // looks for the plugins. call on kDataLoaded and write the result to the log.
    void detect();

    // acquisitive soul gems multithreaded (asgm) is installed.
    bool asg_present();

    // asgm is installed but its .esp is flagged as light (esl). its scripts look up the "holder chest"
    // by the original form ids, which do not exist in an esl copy. the lookup returns none and asgm
    // then removes your soul gems / stars into nothing, which destroys them.
    bool asg_broken();

    // yastm is installed.
    bool yastm_present();

    // how long (ms) a star has to stay in the same state before this plugin touches it.
    // asgm moves stars out of the inventory for a moment while it traps a soul, so it needs more time.
    int settle_ms();
}
