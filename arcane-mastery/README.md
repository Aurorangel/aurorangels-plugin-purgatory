# arcane mastery (skse)

a custom perk tree for [new skill menu - nsm](https://www.nexusmods.com/skyrimspecialedition/mods/174085) about the five magic schools. status: **first draft, not compiled, not tested in game.**

## how it is split

- `arcanemastery.esp` (esl): only the perks listed in `perks.csv`, with no effects and no scripts. **does not exist yet**, see "next steps".
- `data/PrismaUI/views/SkillMenu/Skill Trees/arcanemastery.json`: the tree (generated, 18 nodes, 45 perks counting ranks).
- the dll: reads which perks the player owns and applies every effect.

## the tree

- root: arcane mastery, 4 ranks (+25/50/75/100%). ranks 2-4 need tree level 50/75/100.
- five branches, one per school. the perks inside a branch are chained. ranks of a perk need tree level 25/50/75 (first perk), 40/60/80 (second), 50/70/90 (third). conjuration has 4 perks (bound fury, soul tithe, edge beyond armor, unbroken summons).
- capstone: quickened casting (half cast and channel time). needs every other perk at max rank and tree level 100.
- tree level = whole part of the average of the 5 school skills. the fraction is the xp bar. there is no xp of its own.

## effect status in the dll

everything is written. nothing is compiled or tested in game. how each one works:

| perk | how |
|---|---|
| tree level and xp bar | average of the 5 school base skills, whole part is the level. the bar fraction uses an assumed xp formula (check in game) |
| root +%, charged edge, elemental ruin, raw ruin, radiant wrath, deep mending, far senses, living ward, level multipliers | hook on `MagicTarget::AddTarget` (slot 1 of `VTABLE_Character[4]` and `VTABLE_PlayerCharacter[4]`). only effects cast by the player, the magnitude is scaled before the effect is applied |
| bound fury, root on bound weapons, edge beyond armor | hook on `Actor::HandleHealthDamage` (slot 0x104, confirmed in commonlib). armor penetration assumes the damage already went through armor |
| soul tithe | hit event, restores 2% of max health, magicka and stamina |
| unbroken summons | update loop keeps the bound effect timer at 0 while the weapon is drawn |
| fire halts regen | sets the target heal rate multiplier to 0 for 3 to 9 seconds, then puts it back |
| widening veil, quickened casting, hushed soul | data patch of the forms (spell area, spell charge time, sound level of weapons, projectiles and spell effects, plus the player movement noise multiplier). originals are stored and restored when the perk is gone. **these also affect npcs that use the same forms** |

## things to know

- vanilla paralysis has no level cap, so the alteration level perk multiplies its duration by 2/3/5 instead (approved). other alteration effects with a level cap get the level multiplier.
- the level multipliers replace the root bonus on level capped effects (their magnitude is the cap, not strength).
- hushed soul is the sound level mechanism of the game (what enemies hear), not the audio. footsteps and voices still play.
- living ward scales alteration protection effects (the vanilla mage armor perk is not read).
- the unverified guesses are listed in the log on first run, and the hooks need a check in game: armor penetration formula, xp bar, whether `AddTargetData.magnitude` is used by level capped effects.

## install

1. build all (visual studio). `dist/arcane-mastery/SKSE/Plugins/arcanemastery.dll`.
2. copy `data/arcanemastery.esp` and `data/PrismaUI/...` into the same mo2 mod. the esp was written by a script (esl flag, one master, 45 perks and one global) and read back for structure, but never opened in the creation kit. open it once in xedit and tell me if it complains.
