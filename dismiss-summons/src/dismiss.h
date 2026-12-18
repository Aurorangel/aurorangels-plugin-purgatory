#pragma once

// the dismissing itself: finds every summon / reanimated body the player made and ends it.
// no target needed, and it also works on summons that stayed behind in another cell.

namespace dismisssummons::dismiss
{
    struct result
    {
        int dismissed{ 0 };       // summons ended
        int too_strong{ 0 };      // skipped: level above the current power
    };

    // the current power: base level + player level * per level.
    float power();

    // dismisses everything. call on the game's main thread.
    result run();

    // same as run(), but runs it on the game's main thread and shows the result on the hud.
    // safe to call from the menu or from an event.
    void request(bool a_show_message);
}
