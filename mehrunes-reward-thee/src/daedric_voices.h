#pragma once

// optional support for Daedric Voices ("Daedric Voice.esp").
// replaces the author's MRT + Daedric Voices patch: after an instant kill,
// dagon speaks one of his kill lines. without daedric voices this does nothing.

namespace mrt::daedric_voices
{
    // looks for Daedric Voice.esp and its controller alias. call on kDataLoaded.
    void detect();

    // was Daedric Voice.esp found (with its controller alias)?
    bool is_detected();

    // calls TalkDagon(1) on the daedric voices controller, the same call as the patch.
    // does nothing when daedric voices is missing or the voice is turned off in the menu.
    // call on the main thread.
    void talk_dagon();
}
