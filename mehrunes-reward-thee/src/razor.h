#pragma once

// mehrunes' razor: the instant kill logic of mehrunes reward thee, in c++.
//
// the razor's enchantment runs the vanilla script DA07MehrunesRazorMagicEffectScript
// (or a copy of it from another mod: the original mrt, the mrt + daedric voices patch,
// or daedric voices itself) on every hit. this plugin silences that script's
// OnEffectStart event and runs the same logic here instead.

namespace mrt::razor
{
    // hooks the papyrus vm's SendEvent. call once when the plugin loads.
    // if the hook cannot be installed, the error goes to the log and the game
    // keeps the papyrus script (vanilla behaviour).
    void install_hook();

    // was the hook installed?
    bool is_hook_installed();

    // looks up the razor and the immune faction. call on kDataLoaded.
    void load_forms();
}
