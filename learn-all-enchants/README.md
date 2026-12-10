# learn all enchants (skse)

learn every weapon and armor enchantment in your load order with one click, as if you had disenchanted an item carrying it. only one version per type is learned (the strongest), and only enchantments that real, playable items carry.

- works with every mod: enchantments are found at runtime, no patches needed.
- runs in small steps with a pause between them, so the game does not freeze.
- learned enchantments are stored in your save, like normal disenchanting.
- one dll and one ini. no .esp, no papyrus.

## credits
- menu: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by Thiago099.
- library: CommonLibSSE-NG v20.0.0.

## license
gpl-3.0.

## requirements
skse, address library for skse plugins, skse menu framework (the menu is the only way to start it).

## menu (skse menu framework > learn all enchants > settings)
| option | what it does |
|---|---|
| enchantments per step | how many are learned at once (1-100). lower = smoother, slower. |
| delay between steps (ms) | pause between steps (100-2000). |
| strict mode | only learn enchantments found on items that are in a leveled list (can drop or be sold). |
| execute / stop | starts learning (needs a loaded save) / stops after the current step. |
| analyze (report to log) | writes what would be learned, and why the rest is skipped, to the log. changes nothing. |

every change is saved to the ini right away and applies on the next run.

## settings (`Data/SKSE/Plugins/learnallenchants.ini`)
```ini
[general]
batchsize=20
intervalms=500
strict=0
```

## blocklist (optional)
create `Data/SKSE/Plugins/learnallenchants_blocklist.txt` to skip enchantments. it is read again on every run, so no restart is needed.
```
# "#" starts a comment
plugin: SomeMod.esp              # skip every enchantment from this plugin
name: shock                      # skip enchantments whose name contains this text
exclude: SomeMod.esp|00123456    # skip one enchantment (plugin + form id without load order, hex)
```
built-in name rules (always on): `fx`, `not user facing`, `wings`.

## how it decides
an enchantment is learned only if all of these are true:
1. it goes on weapons (fire and forget, touch) or armor (constant effect, self). staves and spells are left out.
2. it has a name, it is not in the blocklist and its name has no `_` (editor-only entries).
3. no effect is hidden from the ui, flagged `MagicDisallowEnchanting`, or a summon / bound weapon / reanimate / command effect.
4. at least one weapon or armor carries it that a player could own: playable, named, not bound, not a unique artifact.
5. strict mode only: one of those items is in a leveled list.

enchantments with the same effects or the same name (ignoring numbers, e.g. resist fire 10% / 20% / 30%) form one group. the strongest of each group (highest total magnitude) is learned. groups you already know are skipped.

## building
built from the repository root: visual studio 2022 > open a local folder > build > build all.
the ready-to-install files are in `dist/learn-all-enchants/SKSE/Plugins/`.

## test in game
1. load a save, open the menu, press **analyze**. open `Documents\My Games\Skyrim Special Edition\SKSE\learnallenchants.log`: one `[report]` line per enchantment and a `scan:` summary.
2. press **execute** and wait for `status: done`.
3. go to an enchanting table: the enchantments are there. save, load the save again: they are still there.

## changes
- 2.0.0: renamed from "enchant auto unlocker" (dll `EnchantAutoUnlocker.dll` → `learnallenchants.dll`, blocklist file renamed to `learnallenchants_blocklist.txt`). rewritten for CommonLibSSE-NG v20 in the shared build. settings saved in an ini (auto save). strict mode is now available. learned enchantments are marked as changed so the save keeps them. execute needs a loaded save. no more simpleini, nlohmann-json or commonlib fork.
- 1.0.0: first version.
