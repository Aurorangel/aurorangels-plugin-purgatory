# infinite stars (skse)

azura's star and the black star keep their soul after you use them to recharge a weapon or enchant an item. normal soul gems are not touched.

- fill the star once (soul trap, as usual). from then on, every time its soul is spent, the same soul is put back.
- one dll and one ini. no .esp, no papyrus, no engine hooks.
- se 1.5.97, ae 1.6.x and gog (one dll for all).

## credits
- menu: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by Thiago099.
- library: CommonLibSSE-NG v20.0.0. the game's ExtraDataList constructor id (se 11437 / ae 11583) comes from alandtse/CommonLibSSE-NG pr #424.

## license
gpl-3.0.

## requirements
skse, address library for skse plugins. skse menu framework is needed for the menu (without it the mod still works, set in the ini).

## menu (skse menu framework > infinite stars > settings)
| option | what it does |
|---|---|
| azura's star | azura's star keeps its soul |
| the black star | the black star keeps its soul |
| rescue destroyed stars | if another mod destroys a star, it is given back with its soul |
| notification | shows "<star> keeps its soul." after a refill |
| verbose log | writes every soul change to the log |

every change is saved to the ini right away and works without restarting the game.

## settings (`Data/SKSE/Plugins/infinitestars.ini`)
```ini
[stars]
azurasstar=1
blackstar=1

[general]
notify=0
verboselog=0
rescue=1
```
1 = on, 0 = off.

## how it works
1. when the game loads its data, the plugin finds azura's star (`Skyrim.esm` `0x063B27`) and the black star (`Skyrim.esm` `0x063B29`), plus any soul gem whose "linked to" field points at them. that last part picks up the extra star forms that yastm adds (one form per soul size).
2. it remembers which soul each star holds. it looks again when an item menu opens or closes and whenever a star enters or leaves your inventory.
3. if a star is still in your inventory but is now empty, the soul was spent, so the plugin puts the same soul back.
4. it only touches a star after it has stayed in the same state for a short while (0.4 s, or 1.5 s with asgm). other mods move stars out of the inventory for a moment while they trap a soul.
5. rescue: if a star leaves your inventory and goes to nowhere (not to a container, not to the ground), it was destroyed. the plugin gives it back with the soul it held.
6. it only refills when no item menu is open (inventory, enchanting, container, barter, gift, favorites). that keeps it from changing an item list the game is showing, a common cause of crashes.

## compatibility
| mod | status | notes |
|---|---|---|
| [Acquisitive Soul Gems Multithreaded](https://www.nexusmods.com/skyrimspecialedition/mods/1469) (asgm) | compatible | asgm takes your gems and stars out of the inventory into a hidden chest while it traps a soul, then returns them. the plugin waits for that to finish. **the asgm `.esp` must not be flagged esl** (see below). detected at runtime, shown in the menu and in the log. |
| [YASTM](https://www.nexusmods.com/skyrimspecialedition/mods/56144) (Yet Another Soul Trap Manager) | compatible | yastm stores star souls as separate forms (one per soul size). the plugin finds them through their "linked to" field and swaps the empty star back to the matching filled form, the same way yastm does. no toml or patch needed. detected at runtime. |
| asgm **and** yastm together | avoid | both replace how soul trapping works. use one of them. |
| ussep, scrambled bugs, retextures | compatible | no records or scripts are overridden. |

load order does not matter (it's a dll with no plugin file).

## stars disappear with asgm? (esl)
asgm's scripts look for their hidden chest by the original form id. if the asgm `.esp` is flagged esl (light), or was compacted, that chest can't be found. then every soul gem and star asgm takes out of your inventory is destroyed. symptoms: `Cannot call RemoveAllItems() on a None object` in `Papyrus.0.log`, stars that vanish after trapping a soul.

fix: use the original `AcquisitiveSoulGemMultithreaded.esp` from the mod page (a normal plugin, not esl). infinite stars shows a warning in the menu and writes an error to the log when it detects an esl asgm. while it is broken, **rescue** gives destroyed stars back with their soul.

## building
built from the repository root: visual studio 2022 > open a local folder > build > build all.
the ready-to-install files are in `dist/infinite-stars/SKSE/Plugins/`.

## test in game
1. console: `player.additem 00063B27 1` (azura's star) or `player.additem 00063B29 1` (black star).
2. soul trap a creature (black star: an npc) so the star fills.
3. recharge a weapon with the star, close the inventory, open it again: the star is full again.
4. enchant something at an arcane enchanter, leave the enchanter: the star is full again.

log: `Documents\My Games\Skyrim Special Edition\SKSE\infinitestars.log`. on start it lists every star form it found, the quickest way to confirm yastm's forms were detected.

## known limits
- **one use per menu visit.** the refill happens when you close the inventory or enchanting menu, not while it's open. to recharge two weapons: recharge one, close the inventory, reopen it, recharge the other.
- **the star must be filled once.** an empty star stays empty until you trap a soul in it.
- **changing the kept soul:** in the menu, turn the star off, spend the soul, trap the new one, turn it back on.
- built for one copy of each star (they're unique items). duplicates are treated as one.
- a star that is already empty when you load a save is left alone until you fill it.
