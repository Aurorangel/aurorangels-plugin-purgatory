#pragma once

// removes perks for real (like the console's removeperk) and gives back what they cost.
namespace nsmperkrefund::refund
{
    // called by the script inside the nsm page. the text is:
    //   line 1: actor form id in hex (the actor selected in nsm; empty = player)
    //   next lines, one per perk rank to remove, in order:
    //     <perk id as nsm writes it, e.g. Skyrim.esm|0xBABE4> TAB <perk points> TAB <res=amount,res=amount>
    // runs on the game thread (prisma ui queues it as an skse task).
    void handle_request(const char* a_text);
}
