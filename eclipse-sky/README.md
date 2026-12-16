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
- the sizes are read from the sky meshes on the first frame. `fMasserLateral` and `fSecundaLateral` in the ini say how far each moon passes from the sun. change them if you use another sun path (community shaders sky sync).
- cost: the forecast is computed once (on load and when a setting changes). every frame only a few additions and one angle per moon are done.

## for other mods (the calendar)

- file: `Data/SKSE/Plugins/eclipsesky/eclipses.txt`, one line per eclipse: `day;minute;moon;kind;cover`. `day` is `floor(game days passed)`. a day with no line has no eclipse.
- function: `bool EclipseSky_GetDay(int32_t daysPassed, EclipseSkyEntry* out)` exported by `eclipsesky.dll`. get it with `GetProcAddress`.

## credits

- powerofthree: moon mod
- thiago099: skse menu framework

licensed under gpl3.
