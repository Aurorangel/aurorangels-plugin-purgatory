#pragma once

namespace am::patch
{
    // data patches: values that live in game forms and are not tied to one caster.
    // applied from the perks the player owns, and restored when the perk is gone.
    //  - illusion spell area x2/3/5 (widening veil)
    //  - cast time of every spell halved (quickened casting)
    //  - sound level of weapons, projectiles and spell effects set to silent (hushed soul)
    // these also affect npcs that use the same forms. see README.
    void update();
    // call when a save is loaded: everything is applied again on the next update.
    void on_load();
}
