# automatic perk unlocking (skse)

c++ (skse) port of the papyrus mod **APU - Automatic Perk Unlocking**.

## credits
- original mod: [Automatic Perk Unlocking](https://www.nexusmods.com/skyrim/mods/51231) by [Xander9009](https://www.nexusmods.com/profile/Xander9009) (skyrim le). open permissions with credit.
- menu: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by Thiago099 (its header lives in `shared/include/SKSEMenuFramework.h`, shared by every mod and kept as is).
- library: CommonLibSSE-NG v20.0.0.

## license
gpl-3.0.

## what it does (same as the original)
1. on every skill increase, for each enabled tree whose skill rose: adds the perks with level <= skill and removes the listed perks with a higher level. shows "gained perk" / "lost perk" notifications.
2. while the vanilla skills menu is open, perk points follow the option chosen in the menu (a list with three options):
   - disabled: no perk points (0 in the ini)
   - normal perk points: the mod does not touch perk points (-1 in the ini)
   - infinite perk points: always 1 perk point available (1 in the ini)
3. nothing happens until **initialize** is clicked in the menu. this happens once per save. after that the button disappears and a note says the mod is already initialized.

## differences from the papyrus version
- no .esp and no scripts. the perk table is in `src/perk_table.h` (copied from the original .esp).
- the menu uses skse menu framework (no mcm).
- options are stored in `Data/SKSE/Plugins/automaticperkunlocking.ini` and apply to every save.
- "already initialized" and the last seen skill levels are stored in the skse co-save (per save).
- no `APU_Active` global (it was only usable from the console).

## building
built together with the other mods from the repository root:
visual studio 2022 > open a local folder > the repository root > build > build all.
the ready-to-install files (`automaticperkunlocking.dll`) are in `dist/automatic-perk-unlocking/SKSE/Plugins/`.

in-game requirements: skse, address library, skse menu framework.