# hearthfire homestead tweaks (skse)

your hearthfire garden and fish hatchery, your rules. no .esp, no script replacers.

- **planters**: choose how many in-game hours seeds take to grow and plants take to come back (whole hours, at least 1). works on hearthfire planters and creation club farm (farming) planters.
- **messages**: planter and hatchery messages show in the corner of the screen instead of a box you have to click.
- **close inventory**: the planter screen closes by itself after you plant.
- **live growing**: plants grow in front of you, no need to leave the house and come back.
- **fish hatchery that actually breeds**: fish breed over time, can leave roe, up to a max per kind, and you get them when you use the hatchery.
- one dll and one ini. no .esp, no papyrus file. the vanilla scripts stay, the plugin only changes their values.

## credits
- planter features based on [HearthFires - Customizable Fertile Soil](https://www.nexusmods.com/skyrimspecialedition/mods/69559) by [AndrealletiusVIII](https://www.nexusmods.com/skyrimspecialedition/users/5646623). this is a remake in skse, no files from it are used.
- menu: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by Thiago099.
- library: CommonLibSSE-NG v20.0.0.

## license
gpl-3.0.

## requirements
skse, address library for skse plugins, hearthfire. skse menu framework is needed for the menu (without it the mod still works, set in the ini).
creation club farming and fishing are optional: they are picked up on their own.

## menu (skse menu framework > hearthfire homestead tweaks)
### planters
| option | what it does |
|---|---|
| grow time | in-game hours a seed takes to grow after you plant it (1 to 720, vanilla 24) |
| regrow time | in-game hours for a plant to come back after you harvest it (1 to 720, vanilla 72) |
| notifications | messages in the corner of the screen instead of a box |
| close inventory | the planter (or hatchery) screen closes after you put something in it |

### fish hatchery
| option | what it does |
|---|---|
| breeding | turns the breeding on and off (off = vanilla hatchery) |
| breed time | in-game hours for each fish to breed one more (1 to 720, vanilla 24) |
| max fish | most fish (and roe) of each kind waiting in the hatchery (1 to 100). stops them from piling up while you're away |
| roe | breeding fish can also leave roe |
| roe chance | chance of roe each time a fish breeds (0 to 100) |
| waiting | how many hatcheries were seen and how much is waiting to be collected |

times are whole in-game hours, never less than 1. ctrl + click a slider to type a number.
everything is saved to the ini right away and works without restarting the game.

## settings (`Data/SKSE/Plugins/hearthfirehomesteadtweaks.ini`)
```ini
[planters]
growhours=24
regrowhours=72
notifications=1
closeinventory=1

[hatchery]
enabled=1
breedhours=24
maxfish=10
roe=1
roechance=25
```

## how it works
### planters
1. a planter is two things: the soil you see, and an invisible "container" linked to it that holds the seed and runs the planter script (hearthfire `BYOHPlanterContainerScript`, farming `ccVSVSSE004_PlanterContainerScript`). hearthfire keeps every container in a storage cell that never loads (`BYOHHouseUtilityCell`), so the plugin always reaches it through the soil.
2. the planter script has two values, `growDays` and `resetDays`. every time the soil loads, the plugin writes the ini times (hours / 24) into them, right before the soil asks its container to check them.
3. the planter messages are message boxes because of one flag in the message form. the plugin turns that flag off at runtime (and back on if you turn notifications off), so the same messages show in the corner.
4. when you put something in a planter, the plugin closes the planter screen.
5. vanilla only checks if a seed has grown when the planter loads, so you had to leave and come back to see it. the plugin keeps a list of the soils around you and, every 10 in-game minutes (and right after you wait or sleep), asks their container's own script to do that check (`GrowPlantedItem()`). plants show up in front of you. the hatchery's water fish too (`SpawnFish()`).

### fish hatchery
the vanilla hatchery doesn't really breed: it takes one fish of each kind and shows one of them swimming in the water. this mod keeps that and adds:
1. every "breed time", each fish in the hatchery breeds one more of its kind.
2. each time a fish breeds there's a chance it also leaves roe: its own roe if the game has one named "<fish> roe" or "<fish> egg(s)" (from any mod), otherwise salmon roe. roe, eggs and clams don't leave roe.
3. the young fish and roe wait in the hatchery, up to "max fish" of each kind.
4. use the hatchery and you get everything waiting, with a message in the corner. then the vanilla hatchery screen opens as usual.
5. the count is kept in the skse co-save, per hatchery. the water fish follow the breed time too.

## compatibility
| mod | status | notes |
|---|---|---|
| HearthFires - Customizable Fertile Soil | **don't use both** | this mod replaces it. disable it (and its mcm), or its script reads globals that no longer exist |
| creation club farming | compatible | its planters are picked up on their own |
| creation club fishing | compatible | its fish are added to the hatchery by the game and breed like the others |
| unofficial skyrim special edition patch, vsmo / uosc script fixes | compatible | they keep the same values the plugin changes |

load order doesn't matter (it's a dll with no plugin file).

## building
built from the repository root: visual studio 2022 > open a local folder > build > build all.
the ready-to-install files are in `dist/hearthfire-homestead-tweaks/SKSE/Plugins/`.

## test in game
1. menu > planters: set grow time to 1 h. plant something and wait 1 hour: it grows in front of you.
2. plant something: the message shows in the corner and the planter screen closes.
3. put a fish in the hatchery. menu > fish hatchery: breed time 1 h, roe chance 100. wait a few hours and use the hatchery: you get fish and roe.
4. log: `Documents\My Games\Skyrim Special Edition\SKSE\hearthfirehomesteadtweaks.log`. near your planters it shows "refresh: watching ..." for each one and "refresh: ... checked" when they are checked.

## known limits
- plants are checked every 10 in-game minutes, so they can show up to 10 minutes after their time.
- ini files from the first version (`growdays`, `regrowdays`, `breeddays`) are read once and turned into hours; the next save writes the hours keys.
- if a mod replaces the planter or hatchery scripts with ones that don't have these values, that part just stays vanilla.
