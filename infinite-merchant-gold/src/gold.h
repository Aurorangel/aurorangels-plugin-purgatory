#pragma once

// keeps the gold of invested merchants at the target while you trade with them:
// topped up when it is low, trimmed back when buying from them pushes it over.
//
// how the game marks an investment: there is no keyword or faction. each store has a
// global variable named "PerkInvestor<store>" (100 = not invested, 0 = invested). that
// global is the "chance none" of a leveled list in the merchant's chest, the one that
// gives the +500 gold. so a merchant is invested when its chest has a leveled list whose
// chance-none global starts with "PerkInvestor" and is below 100.

namespace infinitemerchantgold::gold
{
    // what happened with the last merchant you talked to, shown in the menu.
    struct last_merchant
    {
        std::string  name;
        bool         invested{ false };
        std::int32_t gold_before{ 0 };
        std::int32_t gold_added{ 0 };  // negative = gold taken out
    };

    // starts listening to dialogue, barter and inventory events. call on kDataLoaded.
    void register_events();

    // copy of the last merchant info for the menu.
    last_merchant last();
}
