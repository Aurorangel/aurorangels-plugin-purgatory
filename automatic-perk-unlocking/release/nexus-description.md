[center][b][u][size=6][color=#ff00ff]automatic perk unlocking[/color][/size][/u][/b]
[i][size=5]because clicking the same perk tree 18 times is not gameplay, its paperwork.[/size][/i][/center]
[line]
[size=4][b][u][color=#ff0000]ai disclaimer[/color][/u][/b][/size]
[size=3]i vibecoded this with my french hubby claude. i only idealized it, compiled it and tested it in my own game (1.6.1170, ~3k plugins). it may have bugs, so if something borks, send me the log pls.[/size]
[line]
[size=4][b][u]description[/u][/b][/size]
[size=3]skse port of the papyrus mod [url=https://www.nexusmods.com/skyrim/mods/51231]Automatic Perk Unlocking[/url] by Xander9009. same functions, but no .esp, no scripts and no mcm, so it saves a plugin slot and doesnt touch your load order.

- every time a skill goes up, every perk of that tree with a required level at or below your skill is added. perks above your level that are on the list are removed.
- "gained perk" / "lost perk" notifications.
- optional: controls your perk points while the vanilla skills menu is open: [b]disabled[/b] (no perk points), [b]normal perk points[/b] (the mod does not touch them) or [b]infinite perk points[/b] (always 1 available).
- nothing happens until you click [b]initialize[/b] in the menu, once per save. after that the button goes away.[/size]
[line]
[size=4][b][u]menu[/u][/b][/size]
[size=3]skse menu framework > automatic perk unlocking > settings

- one checkbox per skill tree (18): turn off the trees you dont want unlocked automatically.
- perk points list: disabled / normal perk points / infinite perk points.
- initialize button.

options are saved in [i]Data/SKSE/Plugins/automaticperkunlocking.ini[/i] and apply to every save. the "already initialized" state lives in the skse co-save, so its per save.[/size]
[line]
[size=4][b][u]requirements[/u][/b][/size]
[size=3]- [url=https://skse.silverlock.org/]SKSE[/url]
- [url=https://www.nexusmods.com/skyrimspecialedition/mods/32444]Address Library for SKSE Plugins[/url]
- [url=https://www.nexusmods.com/skyrimspecialedition/mods/120352]SKSE Menu Framework[/url][/size]
[line]
[size=4][b][u]installation / how to start[/u][/b][/size]
[size=3]1. install with your mod manager.
2. if you used the papyrus version, disable it.
3. load a save, open the skse menu framework, turn off any trees you dont want, then click [b]initialize[/b].
4. go level stuff.[/size]
[line]
[size=4][b][u]compatibility[/u][/b][/size]
[size=3]- only vanilla perks (Skyrim.esm) are in the table, same as the original. perk overhauls that replace the vanilla trees wont be handled.
- the perk point feature only works in the vanilla skills menu. with [url=https://www.nexusmods.com/skyrimspecialedition/mods/174085]New Skill Menu - NSM[/url] it does nothing (check my nsm perk points addon for that).
- se/ae, one dll.[/size]
[line]
[size=4][b][u]credits[/u][/b][/size]
[size=3]- [url=https://www.nexusmods.com/profile/Xander9009]Xander9009[/url], author of the original [url=https://www.nexusmods.com/skyrim/mods/51231]Automatic Perk Unlocking[/url].
- [url=https://www.nexusmods.com/skyrimspecialedition/mods/120352]SKSE Menu Framework[/url] by Thiago099, fellow brazilian.
- [url=https://github.com/alandtse/CommonLibSSE-NG]CommonLibSSE-NG[/url] by alandtse and contributors.
- the [url=https://skse.silverlock.org/]SKSE[/url] team and [url=https://www.nexusmods.com/skyrimspecialedition/users/2964753]meh321[/url] (Address Library).
