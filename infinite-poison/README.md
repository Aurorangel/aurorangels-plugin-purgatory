# infinite poison (skse)

poison you apply to your weapon is never used up. clean it off with a hotkey or a menu button when you want to apply a different one (the cleaned poison is lost).

- only affects the player. npc poisons work as usual.
- melee weapons, bows and crossbows.
- one dll and one ini. no .esp, no papyrus.

## credits
- hook ids, offsets and registers: [Poisoner's Aid](https://www.nexusmods.com/skyrimspecialedition/mods/93750) by [NoahBoddie](https://www.nexusmods.com/skyrimspecialedition/users/13069030) ([source](https://github.com/NoahBoddie/poison-aid), `Hooks.h`, `DecrementPoison_Hook`).
- menu: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by Thiago099.
- library: CommonLibSSE-NG v20.0.0.

## license
gpl-3.0.

## requirements
skse, address library for skse plugins. skse menu framework is needed for the menu (without it the hotkey still works, set in the ini).

## menu (skse menu framework > infinite poison > settings)
| option | what it does |
|---|---|
| hotkey: set / unbind | **set**: click, then press the key you want (esc cancels). **unbind**: leaves it empty: no hotkey, clean only with the button. |
| modifier: set / unbind | optional key held together with the hotkey. empty = the hotkey works alone. |
| clean poison | cleans the poison off your equipped weapon(s) now (needs a loaded save). |

every change is saved to the ini right away. hotkey and modifier must be different keys.

## settings (`Data/SKSE/Plugins/infinitepoison.ini`)
```ini
[hotkey]
clearkey=200     ; up arrow. 0 = empty
modifierkey=29   ; left ctrl. 0 = empty
```
values are directx scan codes: <https://ck.uesp.net/wiki/Input_Script#DXScanCodes>

## how it works
on every hit, the game calls one function that takes your weapon, lowers its poison count by one and returns the poison to put on the target. that call happens in two places: melee hits and arrow hits.

the plugin redirects both calls. if the attacker is the player and the weapon has poison, it returns that poison without calling the original function, so the count never drops. for everyone else the original function runs as usual.

| attack | address library id (se / ae) | offset (se / ae / vr) | attacker register |
|---|---|---|---|
| melee | 37799 / 38748 | 0x148 / 0x153 / 0x148 | rbx |
| arrows | 41778 / 42859 | 0x11A / 0x11F / 0x11A | rbp on ae, rsi on se/vr |

**safety check:** before patching, the plugin checks that each place really holds a `call` instruction. if a game update moved it, that hook is skipped and logged instead of crashing the game, and the menu shows a warning.

**cleaning:** removes the poison data from every weapon you have equipped (both hands). the hotkey only works while the game is not paused, so it never fires while you type in the console or browse menus.

## building
built from the repository root: visual studio 2022 > open a local folder > build > build all.
the ready-to-install files are in `dist/infinite-poison/SKSE/Plugins/`.

## test in game
1. open `Documents\My Games\Skyrim Special Edition\SKSE\infinitepoison.log`. you want `melee hits: hooked`, `arrow hits: hooked` and `both hook places call the same function`.
2. apply a poison and hit something several times: the weapon stays poisoned.
3. press the shortcut (default left ctrl + up arrow) or use **clean poison** in the menu: "poison removed from <weapon>."

## compatibility
- **Poisoner's Aid** and other mods that hook the same two calls: the hooks chain, so the game does not crash, but the result depends on load order. Poisoner's Aid's "out of poison" features never trigger, because the poison never runs out.
- **Simple Poison Stacker** and similar: the stacked count is kept forever.
- mods that only change poison or potion records: no conflict.

## known limits
- the ae offsets (`0x153` / `0x11F`) come from Poisoner's Aid; the safety check and the log tell you if they do not match your game version.
- if the poison still applies right after cleaning, re-equip the weapon once.

## changes
- 2.0.0: rewritten for CommonLibSSE-NG v20 in the shared build. new skse menu framework page (set/unbind hotkey and modifier with auto save, clean poison button). hotkey and modifier can be left empty. no more xbyak dependency.
- 1.0.0: first version.
