# infinite merchant gold (skse)

merchants you invested in never run out of gold. sell them all your dragon bones, they'll pay.

- works with the speech perk **investor**: invest 500 gold in a store, and from then on that merchant always has gold to trade.
- invested merchants are found on their own. no keyword, faction or patch needed, and stores from other mods that use the vanilla investor system work too.
- one dll and one ini. no .esp, no papyrus, no engine hooks.
- se 1.5.97, ae 1.6.x and gog (one dll for all).

## credits
- menu: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by Thiago099.
- library: CommonLibSSE-NG v20.0.0.

## license
gpl-3.0.

## requirements
skse, address library for skse plugins. skse menu framework is needed for the menu (without it the mod still works, set in the ini).

## menu (skse menu framework > infinite merchant gold > settings)
| option | what it does |
|---|---|
| enabled | turns the mod on and off |
| gold | how much gold the merchant has when you trade (1000 to 30000). it's topped up when low and trimmed when over |
| show infinite | the barter menu shows "infinite" instead of the merchant's gold. the real gold is still counted behind it |
| every merchant | every merchant gets the gold, invested or not |
| last merchant | the last merchant you talked to, if it's invested and how much gold it got |

everything is saved to the ini right away and works without restarting the game.

## settings (`Data/SKSE/Plugins/infinitemerchantgold.ini`)
```ini
[general]
enabled=1
gold=30000
allmerchants=0
showinfinite=1
```

## how it works
1. the game has no keyword or faction for investing. each store has a global named `PerkInvestor<store>` (100 = not invested, 0 = invested), used by a leveled list in the merchant's chest that gives the +500 gold.
2. when you talk to a merchant, the plugin looks in its chest for that list. if the global is 0, the merchant is invested.
3. if it is, the merchant's gold is set to the amount in the ini. it happens again when the barter menu opens and every time gold changes hands.
4. sold something? the merchant paid you, so the gold is topped up again.
5. bought something? the merchant got your gold, so anything over the target is taken out of its chest. this keeps it under the ~30000 bug below, even if you buy a lot.

## the "infinite" text
the barter menu is a flash movie. its bottom bar has a function that writes the gold numbers (`bottomBar.updateBarterPriceInfo`). the plugin wraps that function and hands it the text "infinite" in place of the merchant's gold, so the menu lays it out like a normal number. only the text changes; the real gold keeps working behind it, so the game still knows how much it can pay you.

## why 30000 and not more
vanilla bug: when a merchant has more than ~30000 gold (the number seems to be 32767), it stops paying you when you sell. you lose the item and get nothing. there is no known fix, so the plugin never goes above 30000. since it tops up after every sale, it never runs out anyway. and since it trims the extra after every purchase, buying from the merchant can't push it over the limit either.

## compatibility
| mod | status | notes |
|---|---|---|
| [SkyUI](https://www.nexusmods.com/skyrimspecialedition/mods/12604) | compatible | "infinite" text is made for its barter menu |
| [Edge UI](https://www.nexusmods.com/skyrimspecialedition/mods/130983) (and its explorer addon) | compatible | its barter menu is built on skyui's and keeps the same names, so "infinite" works with no patch (checked in the swf files) |
| unofficial skyrim special edition patch | compatible | its investor fixes use the same globals |
| mods that add gold to merchants (trade and barter, etc.) | compatible | for invested merchants the target wins: the gold is set to it, up or down |
| mods that add stores with the vanilla investor system | compatible | found on their own |

load order does not matter (it's a dll with no plugin file).

## building
built from the repository root: visual studio 2022 > open a local folder > build > build all.
the ready-to-install files are in `dist/infinite-merchant-gold/SKSE/Plugins/`.

## test in game
1. invest in a store (needs the investor perk), or turn on "every merchant" in the menu.
2. talk to the merchant and open the barter menu: its gold shows "infinite" (or 30000 with "show infinite" off).
3. sell something expensive, then look again: the gold is back to 30000.
4. buy something: the gold stays at 30000 (the extra is taken out). the log shows it.
5. skse menu framework > infinite merchant gold: "last merchant" shows the name and "invested: yes".

log: `Documents\My Games\Skyrim Special Edition\SKSE\infinitemerchantgold.log`. every top-up is written there.

## known limits
- "infinite" is made for skyui and edge ui. other barter menu replacers may use other names inside the flash file: then the number just stays visible (the log says "bottom bar not found"), nothing breaks.
- with "show infinite" off, the number may only catch up after the next sale or when you reopen the menu. the real gold is already there.
- merchants without a chest (rare, some mods) are skipped.
