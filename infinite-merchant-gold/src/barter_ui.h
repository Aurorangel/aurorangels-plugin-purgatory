#pragma once

// shows "infinite" in the barter menu instead of the merchant's gold number.
// the real gold is still counted behind it (the game needs it to pay you).
//
// how: the barter menu is a flash movie. its bottom bar has a function that writes the
// gold numbers (bottomBar.updateBarterPriceInfo). the plugin wraps that function and
// hands it the text "infinite" in place of the merchant's gold.
// works with skyui and edge ui (edge ui's barter menu is built on skyui's and keeps the
// same names: bottomBar, updateBarterPriceInfo, playerInfoCard.VendorGoldValue).

namespace infinitemerchantgold::barter_ui
{
    // call on the game's main thread when the barter menu is open.
    // a_show = true for a merchant handled by the mod (and the option on).
    void apply(bool a_show);
}
