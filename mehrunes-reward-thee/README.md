# mehrunes reward thee (skse)

skse (c++) version of **Mehrunes Reward Thee**. no .esp/.esl, no papyrus scripts, no mcm.

## credits
- original mod: [Mehrunes Reward Thee](https://www.nexusmods.com/skyrimspecialedition/mods/123903) by [hotrods20](https://www.nexusmods.com/skyrimspecialedition/users/2454422), including the mrt + daedric voices patch.
- [Daedric Voices](https://www.nexusmods.com/skyrimspecialedition/mods/32090) by hxhunter15 (this plugin only calls its `TalkDagon` function when it is installed).
- menu: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by Thiago099 (its header lives in `shared/include/SKSEMenuFramework.h`, shared by every mod and kept as is).
- library: CommonLibSSE-NG v20.0.0.

## license
gpl-3.0.

## what it does (same as the original)
1. every hit with mehrunes' razor rolls a number from 0 to 100. below the **current chance**, the target dies instantly.
2. targets in the razor's immune faction (`DA07MehrunesRazorImmuneFaction`) are never killed.
3. if the player carries the razor, the kill counts as the player's and the current chance rises by **increase**, up to **ceiling**.
   if not (an npc holds it), the target dies with no killer and the chance does not change.
4. with **daedric voices** installed, dagon speaks one of his kill lines after each instant kill (what the author's patch did).
   it is found automatically (by plugin name and the controller quest's editor id, so eslified copies work too); without it, this step is skipped.

## settings
| setting | where | default | range |
|---|---|---|---|
| current chance | co-save (per save) | 1 | 0-100 |
| ceiling | ini | 10 | 0-100 |
| increase | ini | 0.1 | 0-100 |
| starting chance | ini | 1 | 0-100 |
| dagon voice | ini, shown only with daedric voices | on | on/off |

the ini is `Data/SKSE/Plugins/mehrunesrewardthee.ini`. everything can be changed in game, in the skse menu framework menu
("mehrunes reward thee"). the options start locked: check **unlock editing** to change them. the menu also shows whether daedric voices was found, and a note that the original value of the chance is 1%.

## debug page
the menu has a **debug** page. checking **enable reset** unlocks **reset mod state**, which makes the loaded save behave
as if the mod had just been installed: the ini is read again and the current chance is set again
(imported from `MehrunesRewardThee.esp` if it is active, otherwise the starting chance). save afterwards to keep it.

## how it works
- the razor's enchantment runs the papyrus script `DA07MehrunesRazorMagicEffectScript` on every hit. this plugin hooks the
  papyrus vm (`SendEvent`) and silences that script's `OnEffectStart`, then runs the same logic in c++.
  any copy of that script is silenced: vanilla, the original mrt, the mrt + daedric voices patch, and the copy inside daedric voices.
- the kill is done on the main thread (skse task).
- daedric voices' own effect on the razor (dagon speaking on any kill) is a different script and is not touched.
- if the hook fails, the log says so, the menu shows a warning, and the razor keeps its papyrus script.

## coming from the original mod
- on the first load of a save with this plugin, if `MehrunesRewardThee.esp` is still active, its current chance is imported.
  after that save is loaded once (and saved), the original mod can be turned off.
- with daedric voices installed, its `InstakillChance` global is no longer used: the chance here is the only one.

## limits
- a target already dead when the effect starts (for example, killed by the hit itself) is not counted as an instant kill.
- if another mod attaches more scripts to the razor's magic effect (`DA07MehrunesRazorMagicEffect`),
  their `OnEffectStart` is silenced too.

## building
built together with the other mods from the repository root:
visual studio 2022 > open a local folder > the repository root > build > build all.
the ready-to-install files (`mehrunesrewardthee.dll` and `mehrunesrewardthee.ini`) are in `dist/mehrunes-reward-thee/SKSE/Plugins/`.

in-game requirements: skse, address library, skse menu framework. daedric voices is optional.
