#pragma once

// link to the new skill menu page, which is drawn by prisma ui (a web page inside the game).
//
// nsm does not share its page with other mods, so this mod watches prisma ui's CreateView:
// when nsm creates its page, the page id is kept and, once the page is ready, a small script is
// added to it. the script listens for the right click on perks and calls back into this dll.
namespace nsmperkrefund::prisma
{
    // finds prisma ui and starts watching for the nsm page. call on kPostLoad.
    // returns false (and logs why) if prisma ui is missing.
    bool install();

    // asks nsm to redraw its page with fresh data (perks and points).
    void refresh_nsm();
}
