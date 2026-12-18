#pragma once

namespace am::effects
{
    // installs the event sinks and the hooks. call once after data loaded.
    void install();
    // runs on the game thread, about 4 times per second.
    void update();
}
