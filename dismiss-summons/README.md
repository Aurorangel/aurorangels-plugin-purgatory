# dismiss summons (skse)

a spell that dismisses every summon and reanimated body you made, **with no target needed**. for when an atronach, a daedra or a thrall gets lost, or stays behind in another cell after a cell change.

- self-cast conjuration spell, given to you automatically (new game and every load).
- works like banish daedra: it dismisses summons up to a level. the level is `base level (200) + your level`, so it starts strong and grows with you.
- one dll and one ini. no .esp, no papyrus. the spell is created in memory every time the game starts.
- se 1.5.97, ae 1.6.x and gog (one dll for all). not tested on vr.

## credits
- menu: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by Thiago099.
- library: CommonLibSSE-NG v20.0.0.

## license
gpl-3.0.

## requirements
skse, address library for skse plugins. skse menu framework is needed for the menu (without it the mod still works, set in the ini).

## menu (skse menu framework > dismiss summons > settings)
| option | what it does |
|---|---|
| base level | the power the spell starts with (default 200) |
| per player level | power added for each player level (default 1.0) |
| ignore level | dismisses every summon, no matter how strong |
| only conjuration summons | on = only conjuration spells. off = also rings, staves, powers, etc. |
| give the spell to the player | on = the spell is given on new game / load. off = it is taken away |
| magicka cost | cost of the spell (default 100, 0 = free) |
| dismiss now | same as casting the spell, without the cost. good for testing |

changes are saved to the ini and work right away (except "give the spell", which applies on the next load).

## settings (`Data/SKSE/Plugins/dismisssummons.ini`)
```ini
[general]
baselevel=200
perlevel=1.0
ignorelevel=0
onlyconjuration=1
givespell=1
magickacost=100
```

## how it works
1. the game keeps an "active effect" on you for every summon and reanimated body you made. it stays there even when the creature is in another cell, so the spell does not need to aim at anything: it reads your own effects.
2. for each one whose creature is at or below the power, it ends the effect and makes sure the creature is gone.
3. then it looks for leftover summons of yours in the loaded cells (the ones that lost their effect) and removes them too. this last step cannot tell which school made them, so it ignores "only conjuration".
4. a message on screen says how many were dismissed (and how many were too strong).

power = `baselevel + player level * perlevel`. a summon is only dismissed if its level is at or below the power. with the defaults a level 1 player already dismisses up to level 201.

## favorites and hotkeys
because the spell is created in memory, the game gets a new form id for it each session and cannot remember favorites and hotkeys by itself. the mod saves them in its own skse cosave (`.skse` file next to your save) and puts them back when you load. if you remove the mod, nothing stays in your save.

## compatibility
| mod | status | notes |
|---|---|---|
| mods that add summons (conjuration overhauls, necromancy mods) | compatible | anything that uses the vanilla summon or reanimate effect is dismissed. mods with their own scripted summons may not be. |

load order does not matter (it's a dll with no plugin file).

## building
built from the repository root: visual studio 2022 > open a local folder > build > build all.
the ready-to-install files are in `dist/dismiss-summons/SKSE/Plugins/`.

## test in game
1. summon an atronach, then cast "dismiss summons" (conjuration spells, or favorites): it disappears and a message shows.
2. summon something, change cell (fast travel) and cast it: it still works.
3. raise a dead body, cast it: the body falls.

log: `Documents\My Games\Skyrim Special Edition\SKSE\dismisssummons.log`.

## known limits
- the dismiss effect is checked by the spell cast, so the spell has a normal cast animation but no visual effect.
- summons made by scripts without the vanilla summon effect are not found by step 1 (step 3 may still catch them).
