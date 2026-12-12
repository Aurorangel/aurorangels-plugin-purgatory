# calendar wait menu (skse)

the wait menu (T) and the sleep menu (bed) become a tamrielic calendar with a clock. no .esp, no papyrus, no .swf.

- **calendar**: months and weekdays of tamriel (morning star to evening star, sundas to loredas), with the season of each month. browse back and forth freely, past months too, to read old notes. you just can't wait into the past.
- **wait until**: pick a day on the calendar and type the time (hh : mm). an hour above 23 counts as hours from now (48 at 21:00 on the 13th = 21:00 on the 15th), and the calendar jumps to that day. waiting more than a day asks you first, and lists the missives deadlines you would miss. the clock shows now (white) and when the wait ends (yellow).
- **notes, reminders, alarms**: write on any day. reminders show a message at their time; alarms also pause waiting / sleeping right there (with a message in the corner) and ask if you want to keep going.
- **moons**: masser and secunda on every day, in their phase, read from moon mod so they match the sky. the whole night is checked (18:00 to 06:00 by default): a grey square = that moon stays below the horizon all night, and resting the mouse on a day shows when each moon rises and sets. pink days = lunar alignment (both moons in the same phase), listed in the info (i) button.
- **lore events**: tamriel's holidays and events (new life festival, merchants' festival, the burning of king olaf...) from an editable file.
- **missives**: courier deadlines get a red dot on the last day you can still deliver, and a small box over the world map shows what's due, to whom and how much time is left.
- **pin and info**: the pin in the top right corner locks the window in the middle of the screen, or lets you drag it. the (i) next to it explains the colors, dots and moons when you rest the mouse on it.
- **any ui theme**: drawn with skse menu framework, so vanilla, skyui, edge ui and others look the same. no interface files are replaced.
- uses the game's own wait, so npcs, shops, crimes, vampirism etc. work as usual. waiting doesn't give rested bonuses, sleeping in a bed does (like vanilla).

## credits
- moon phases and paths: [Moon Mod](https://www.nexusmods.com/skyrimspecialedition/mods/73336) by powerofthree. its settings are only read.
- lore events: the elder scrolls wiki (fandom), [calendar](https://elderscrolls.fandom.com/wiki/Calendar).
- missives compatibility: [Missives](https://www.nexusmods.com/skyrimspecialedition/mods/17576) by [IronDusk33](https://www.nexusmods.com/skyrimspecialedition/users/5182604). read only, nothing from it is changed or included.
- menu and calendar window: [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by Thiago099.
- library: [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG) v20.0.0.

## license
gpl-3.0.

## requirements
skse, address library for skse plugins, skse menu framework (without it the vanilla wait menu stays), moon mod (for the moons).
missives is optional: picked up on its own.

## incompatible
other mods that replace the wait menu with an skse plugin, like modern wait menu. a warning shows in game if both are on. mods that only restyle the menu (.swf) are fine: their menu is just hidden.

## how it works
- the vanilla wait / sleep menu still opens, so the game's own checks run (no waiting in combat, with enemies near, etc.). it is made invisible and the calendar shows on top. that also keeps you in bed while you pick a time.
- minutes: the game only waits whole hours, so the leftover minutes (less than an hour) are added to the clock first. then the game waits the whole hours, 24 at a time at most (the vanilla limit).
- long waits speed up by themselves, so waiting a month doesn't take forever.
- the game's wait sends "sleep started / stopped" events, and the vanilla rest script gives rested on them. while you wait (not sleep), the calendar stops those events before any script sees them, like the vanilla wait menu.

## files
- `calendarwaitmenu.ini`: settings.
- `calendarwaitmenu_events.ini`: the lore events. read every time the calendar opens, so you can edit it while playing.
- `calendarwaitmenu/<character id>.txt`: your notes, reminders and alarms, one file per character (the id is the one in your save names). kept out of the save so saves stay small. written right away when you change something and read again on every load and every time the calendar opens.
  heads up: since it's not in the save, loading an older save keeps the notes you wrote later. reminders and alarms that are still ahead of the game clock go back to "not done" so they ring again.

## menu (skse menu framework > calendar wait menu)
| option | what it does |
|---|---|
| wait menu (T) | the wait menu opens the calendar (off = vanilla) |
| sleep menu (bed) | sleeping opens the calendar (off = vanilla) |
| wait speed | how fast time runs while waiting (0.25x to 10x) |
| reminder messages | reminders and alarms show a message when their time comes |
| lock window in the middle | same as the pin: off = drag the window |
| horizon (moons) | shifts which half of each moon's turn counts as "up at night", if it doesn't match your sky |
| night starts / night ends | the hours the night of a day begins and ends (default 18:00 and 06:00). the moons are checked all through it |
| deadlines on the calendar | missives deadlines get a red dot on their day |
| deadlines on the world map | a box with missives deadlines over the world map |

everything is saved to the ini right away.

## settings (`Data/SKSE/Plugins/calendarwaitmenu.ini`)
```ini
[general]
replacewait=1
replacesleep=1
waitspeed=1.0
notifications=1
pinned=1

[moons]
horizon=0.0
nightstart=18
nightend=6

[missives]
calendar=1
mapbox=1
```

## building
built from the repository root: visual studio 2022 > open a local folder > build > build all.
the ready-to-install files are in `dist/calendar-wait-menu/SKSE/Plugins/`.
