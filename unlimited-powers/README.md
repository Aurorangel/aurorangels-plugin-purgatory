# unlimited powers (skse)

powers that can only be used once a day get no limit. comes ready for legacy of the dragonborn's **locate relic**, and any other power can be added to the ini.

- same as changing the power's type from "power" to "lesser power" in xedit, but with no plugin file.
- one dll and one ini. no .esp, no papyrus, no engine hooks. nothing is written to your save.
- se 1.5.97, ae 1.6.x and gog (one dll for all).

## credits
- menu: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by Thiago099.
- library: CommonLibSSE-NG v20.0.0.

## license
gpl-3.0.

## requirements
skse, address library for skse plugins. skse menu framework is needed for the menu (without it the mod still works, set in the ini).

## menu (skse menu framework > unlimited powers > settings)
| option | what it does |
|---|---|
| every power | every once-a-day power in the game has no limit (racial powers, word walls, etc.) |
| powers in the ini | shows each listed power and whether it was found and changed |

"every power" is saved to the ini right away and works without restarting the game.

## settings (`Data/SKSE/Plugins/unlimitedpowers.ini`)
```ini
[general]
allpowers=0

[powers]
locate relic=LegacyoftheDragonborn.esm|0x1C6620
```
- `allpowers`: 1 = every power in the game, 0 = only the list.
- `[powers]`: one power per line, `any name = plugin file|form id`. the form id is the one xedit shows, without the first two digits (the load order). a power from a plugin you don't have is skipped.

## how it works
1. when the game loads its data, the plugin reads the list and finds each power.
2. if the power's type is "power" (once a day), it changes it to "lesser power" (no limit).
3. the change lives only in memory: it is made again every time the game starts, and removing the mod puts everything back.

## compatibility
| mod | status | notes |
|---|---|---|
| [Legacy of the Dragonborn](https://www.nexusmods.com/skyrimspecialedition/mods/11802) | compatible | locate relic (`LegacyoftheDragonborn.esm` `0x1C6620`) is in the list by default. |
| mods that change a power's type or cost | compatible | the plugin reads the power after every plugin is loaded, so it works on top of any override. |

load order does not matter (it's a dll with no plugin file).

## building
built from the repository root: visual studio 2022 > open a local folder > build > build all.
the ready-to-install files are in `dist/unlimited-powers/SKSE/Plugins/`.

## test in game
1. use locate relic, then use it again right away: it works both times.
2. skse menu framework > unlimited powers: locate relic shows "no limit".

log: `Documents\My Games\Skyrim Special Edition\SKSE\unlimitedpowers.log`. on start it lists every power from the ini and what happened to it.

## known limits
- the power's description still says "once per day" (only the limit changes, not the text).
- shouts are not powers: their cooldown is not touched.
