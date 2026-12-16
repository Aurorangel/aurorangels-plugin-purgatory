# eclipse sky

real solar eclipses for skyrim. masser and secunda are put in front of the sun when their paths cross, the daylight dims with the part of the sun that is covered, and every eclipse is forecast ahead so the calendar can show it. when the paths never meet, there is no eclipse.

skse plugin only: no .esp, no papyrus, no .swf. menu with skse menu framework.

## status

version 0.1.0, first test build. what works and what still needs checking in the game:

- [x] drawing order sun, masser, secunda (written to the log, check it)
- [x] live coverage of the sun and daylight dimming
- [x] forecast from moon mod's formulas, exported to a file and to other plugins
- [ ] dark disc over the sun for the moon's own shadow (next step, after the order test)
- [ ] bright atmosphere ring around each moon (masser thicker, secunda very thin)
- [ ] community shaders brightness / albedo

## requirements

- skyrim se / ae with skse64 and address library
- moon mod (powerofthree, nexus se 73336). required: without it the plugin stays off.
- skse menu framework (for the menu)
- community shaders: optional

## how it works

- moon mod moves each moon with a simple formula in days. the same formula is used here to forecast: `angle = fraction((daysPassed + fDaysOffset) * fSpeed * 4) * 360`.
- the sun's arc comes from the sunrise and sunset hours of the game. when the moon and the sun are at the same point of their arcs, the distance between their paths decides everything: smaller than the two sizes added = eclipse.
- sizes, best source first: community shaders' physical sky (`sunDiskRad`, `masserDiskRad`, `secundaDiskRad`) when it is on; else the size measured from the sky; else the game's own settings (`fSunBaseSize`, `iMasserSize`, `iSecundaSize`), and the real size is measured from the sky meshes when it can be read.
- the paths, measured in the sky with moon mod's default settings: masser turns on a circle about 10 degrees south of the overhead line and secunda about 25 degrees south. the vanilla sun is a few degrees north, so the moons never reach it. community shaders' sky sync can move the sun on a tilted great circle (southern, northern, vanilla or custom angle): a sun path that leans south crosses the moons' circles and eclipses become possible, a north one does not. the forecast uses the same formulas as sky sync (3D positions, angle between the sun and each moon every 5 minutes of daytime).
- pick the same sun path in the menu as in sky sync (`iSunPathMode`). the sky sync file only changes when you save the preset in the community shaders menu.
- the moons' angle comes from moon mod's formula, matched to the real sky with a few samples (offset and direction), shown in the menu.
- the dimming is the area of the sun's disc hidden by the moon (circle overlap), nothing is set by hand.
- cost: the forecast is computed once (on load and when a setting changes). every frame only a few additions and one angle per moon are done.

## for other mods (the calendar)

- file: `Data/SKSE/Plugins/eclipsesky/eclipses.txt`, one line per eclipse: `day;minute;moon;kind;cover`. `day` is `floor(game days passed)`. a day with no line has no eclipse.
- function: `bool EclipseSky_GetRange(double fromDays, double toDays, EclipseSkyEntry* out)` exported by `eclipsesky.dll`. it gives the strongest eclipse whose deepest point is between the two game days passed. get it with `GetProcAddress`.
- the calendar wait menu does exactly this (a gold dot and a tooltip on the day). each mod works alone: without the calendar the eclipses still happen, you just are not told when.

## credits

- powerofthree: moon mod
- thiago099: skse menu framework

licensed under gpl3.
