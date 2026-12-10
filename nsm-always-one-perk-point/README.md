# nsm always one perk point (skse)

addon for [New Skill Menu - NSM](https://www.nexusmods.com/skyrimspecialedition/mods/174085): the player always has at least 1 perk point to spend.

- if your balance drops below 1, it goes back to exactly 1. if you have 1 or more, nothing changes.
- only affects the player.
- one dll. no .esp, no papyrus, no settings.

## requirements
skse, address library for skse plugins, new skill menu (api v4 or newer).

## credits
- [New Skill Menu - NSM](https://www.nexusmods.com/skyrimspecialedition/mods/174085) by [RetiredViny](https://www.nexusmods.com/skyrimspecialedition/users/8993985), for its api header (`src/SkillMenuAPI.h`).
- library: CommonLibSSE-NG v20.0.0.

## license
gpl-3.0.

## how it works
the plugin finds the nsm dll at runtime and uses its api to read and change the player's nsm perk points. it checks:
1. when a save is loaded or a new game starts.
2. whenever a menu opens (this covers the nsm menu).
3. right after a perk is bought (nsm event `NSM_PerkAquired`), and again on the next frame in case nsm takes the point a moment later.

if nsm is missing or too old, the plugin does nothing and writes the reason to `nsmalwaysoneperkpoint.log`.
