# custom perk tree template (nsm)

starting point and step by step for making a new custom perk tree that shows up in [New Skill Menu - NSM](https://www.nexusmods.com/skyrimspecialedition/mods/174085). not built, not a mod yet. it is a template, like the other folders in this repo.

## how the trees in kmne are put together (checked in the modlist)

| tree | origin | where it lives |
|---|---|---|
| fishing (line and lure) | custom skills framework json | `SKSE/Plugins/CustomSkills/fishingskill.json` + `LLFP.esp`. nsm converts it into `Skill Trees/fishing.json` in overwrite. the csf json is `.mohidden` |
| mining (deepborn) | nsm native json shipped by the mod | `PrismaUI/views/SkillMenu/Skill Trees/mining.json` + `deepborn.esp`. the csf json is `.mohidden` |
| hand to hand | legacy netscriptframework config | `NetScriptFramework/Plugins/CustomSkill.VicHand2Hand.config.txt` + `Perk-HandToHand.esp`. converted by nsm |
| lotd academia, excavation, expedition | legacy netscriptframework config | `NetScriptFramework/Plugins/CustomSkill.LOTDSkillTrees*.config.txt`. converted by nsm |

so there are three ways in, and nsm eats all of them. the native nsm json is the cleanest one, and it is what this template uses.

the pieces of one tree:

1. **perks** (in an .esp). each node of the tree points to a perk form. the perk holds the real effect (entry points, abilities).
2. **a global** for the skill level (`oldLevel` in the json, `D63` in deepborn). nsm keeps the real level itself, the global is only there for the import and for other mods that read it.
3. **the tree json** in `PrismaUI/views/SkillMenu/Skill Trees/<name>.json`. nodes, positions, links, requirements.
4. **a way to give xp.** nothing levels a custom skill by itself. an skse plugin calls the nsm api (`AddCustomSkillXP("mytree", amount)`), see `nsm-perk-refund/src/SkillMenuAPI.h` for the header and `nsm-always-one-perk-point` for a plugin that already finds the nsm dll at runtime.
5. **optional:** the in-game editor of nsm can change icons, backgrounds, colors and requirements while you play. nsm writes the result to overwrite. i did not check which file fields hold the icon and the background, so make them in the editor first and then read what it wrote.

nsm also writes `SKSE/Plugin/ActorValueData/NewSkillMenu_AVG.toml` (in overwrite) with one entry per custom skill, named `NSM_<name>`. that one is generated. dont edit it by hand.

## the json, field by field

top level:

- `name`: the skill id. lowercase, no spaces. this is the id you pass to the api.
- `displayName`: what the player sees.
- `category`: `"Custom"`.
- `color`: hex.
- `isVanilla`: `false`.
- `oldLevel`: `"plugin.esp|formid"` of the level global (optional, mining has it, hand to hand has it).
- `initialLevel`: starting skill level (mining uses 10).
- `experienceFormula`: `useMult`, `useOffset`, `improveMult`, `improveOffset`, `enableXPPerRank`. same meaning as in csf.

each node:

- `id` and `perk`: `"plugin.esp|formid"`. the formid is the local id in hex, no leading zeros (`0x000801` becomes `801`). the same string is used for `id` of the node.
- `name`, `description`: texts the player sees. keep them lowercase like the rest of the mods.
- `perkCost`: perk points.
- `x`, `y`: position on a grid of roughly 0 to 100. the root sits low (y near 81) and the tree grows up (y smaller). deepborn uses x from 37 to 57.
- `links`: ids of the nodes this one draws a line to.
- `requirements`: list of `{ "isOr": false, "type": "perk", "value": "plugin.esp|formid" }` or `{ "type": "level", "value": 15 }`. nsm also supports skill, known spell and vampire/werewolf gates. i only saw `perk` and `level` in the files, so for the others build one in the in-game editor and copy what it writes.
- `nextRanks`: extra ranks of the same node, each with its own perk, cost and requirements. rank 2 needs rank 1 as a `perk` requirement (see "right branch" in the template).

## step by step

1. pick a name. the id is lowercase (`mytree`). the plugin gets the same name (`mytree.esp`).
2. make the .esp. **it is the one unavoidable plugin**: perks are forms and skse cannot add them from a json. keep it to the minimum:
   - one perk per node (and one per extra rank), with their entry points or ability spells.
   - one global for the level (optional, only for `oldLevel`).
   - no quest, no scripts, no papyrus. flag it as esl so it does not use a normal slot.
   - the `skyrim-esp` skill can generate it once you have the list of perks. say what each perk does and i write it.
3. copy `mytree.json` from this folder, rename it, and replace every `mytree.esp|XXX` with the real form ids of your perks.
4. set the positions. start from the template layout, then move nodes in the in-game editor and read the result from overwrite.
5. make the xp source. in the dll that already reacts to your gameplay (a hit, a craft, an item), call `AddCustomSkillXP("mytree", amount)`. use the same pattern of `nsm-always-one-perk-point` to find the nsm api at runtime and write a log. no source for it yet in this folder, tell me what should give xp and i write it.
6. test: put the json (and the esp) in a new mo2 mod, enable it, start the game, open the nsm menu. check the nsm log and `NewSkillMenu_AVG.toml` for an `NSM_mytree` entry.

## what is not done

- the .esp does not exist yet. it needs the perk list first.
- the xp plugin does not exist yet.
- nothing was installed in the modlist and nothing was compiled.
