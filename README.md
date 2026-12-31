# aurorangel's plugin purgatory

this is where all my skyrim plugins live. small mods, mostly things i wanted in my own game and couldn't find done in the way i like.

welcome to the lower-case paradise, a place where i do my best to not use those pesky ugly upper-case letters. will still use when its absolute necessary tho.

they all follow the same pillars:

- **pure skse.** well like, my mo2 tells me more than 3000 active mods, so i wanna save slots. that said, no .esp, no .esl, as little papyrus as possible. nothing to sort in the load order.
- **menus in [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352), i dont like mcms that much, so never mcm.**
- **other mods are detected at runtime.** if something needs compatibility, the dll finds it on its own. no patches to download.
- **i made so everything writes a log.** if something borks, share them with me pls.
- **gpl-3.0.** since i made everything with alandtse/CommonLibSSE-NG as base, and they changed to gpl-3.0, im just following :).

every mod here is independent. install one, install all, be free and be happy, friend. the shared build only exists to make my life easier and save me some pc space (im kinda broke and one of my drives decided to off itself, so saving all space i can).

ah yeah, right, be sure to check my mods on nexus: [imAurorangel](https://www.nexusmods.com/profile/imAurorangel)

## bug reports

every mod writes its own log here:

```
documents\my games\skyrim special edition\skse\<mod>.log
```

(i think that on gog the folder is `skyrim special edition gog`.) the file is named after the dll, like `infinitepoison.log`. attach it when you report a problem, it saves a lot of guessing work for me and my french hubby claude.

## building

if you wanna build yourself youll need **visual studio (i use 2022)** with the *desktop development with c++* workload. it already brings cmake, ninja and vcpkg. if you use your own vcpkg, remember to point `VCPKG_ROOT` to it.

1. visual studio > **open a local folder** > this folder.
2. wait for cmake to finish. the first time it downloads and compiles CommonLibSSE-NG, so go make tea.
3. **build > build all**.
4. the ready files show up in `dist/<mod>/skse/Plugins/` (dll + ini). zip that, or drop it into mo2.

after the first build, only what changed gets compiled again. `build/` and `dist/` are disposable: delete them whenever you want.

### how it's put together (so me and my fked up brain won't forget it in case i put myself into a car accident or something)

| | |
|---|---|
| `cmake/skse_mod.cmake` | shared setup. fetches CommonLibSSE-NG once and defines `add_skse_mod()` |
| `shared/include/` | headers every mod uses (SKSE Menu Framework) |
| `_template/` | starting point for a new mod (not built) |
| one folder per mod | its source, ini and readme |

CommonLibSSE-NG is compiled once but linked into each dll, which is why the mods don't depend on each other.

## credits (growing list from the people i patch the mods to fit my necessities. i will ask my french hubby to keep updating this as i do my stuff)

### skyrim mods
- [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG) by [alandtse](https://github.com/alandtse) and contributors. the foundation of everything here.
- [SKSE Menu Framework](https://www.nexusmods.com/skyrimspecialedition/mods/120352) by [Thiago099](https://github.com/Thiago099), for being a fellow brazilian and setting up this life saving mod.
- [Xander9009](https://www.nexusmods.com/profile/Xander9009), author of the original [APU - Automatic Perk Unlocking](https://www.nexusmods.com/skyrim/mods/51231) for legendary edition that i ported.
- [hotrods20](https://www.nexusmods.com/skyrimspecialedition/users/2454422), author of the original [Mehrunes Reward Thee](https://www.nexusmods.com/skyrimspecialedition/mods/123903) and its [Daedric Voices](https://www.nexusmods.com/skyrimspecialedition/mods/32090) patch.
- [hxhunter15](https://www.nexusmods.com/skyrimspecialedition/mods/32090), author of [Daedric Voices](https://www.nexusmods.com/skyrimspecialedition/mods/32090), whose `TalkDagon` function is called when the mod is installed.
- [NoahBoddie](https://www.nexusmods.com/skyrimspecialedition/users/13069030), whose [Poisoner's Aid](https://www.nexusmods.com/skyrimspecialedition/mods/93750) ([source](https://github.com/NoahBoddie/poison-aid)) showed the poison functions i needed and helped me save time.
- [RetiredViny](https://www.nexusmods.com/skyrimspecialedition/users/8993985), for being another fellow brazilian and creating [NSM](https://www.nexusmods.com/skyrimspecialedition/mods/174085) its api header for me.
- [StarkMP](https://github.com/StarkMP), author of [Prisma UI](https://www.nexusmods.com/skyrimspecialedition/mods/148718), the web ui framework that powers nsm and lets nsm perk refund hook into its page.
- [powerofthree](https://www.nexusmods.com/profile/powerofthree), whose [Moons and Stars - Sky Overhaul SKSE](https://www.nexusmods.com/skyrimspecialedition/mods/73336) source showed me how the moon phases and paths work, so calendar wait menu matches the sky.
- [IronDusk33](https://www.nexusmods.com/skyrimspecialedition/users/5182604), author of [Missives](https://www.nexusmods.com/skyrimspecialedition/mods/17576), whose courier deadlines the calendar wait menu reads and shows.
- [AndrealletiusVIII](https://www.nexusmods.com/skyrimspecialedition/users/5646623), author of [HearthFires - Customizable Fertile Soil](https://www.nexusmods.com/skyrimspecialedition/mods/69559), the planter part of hearthfire homestead tweaks is my skse remake of it.
- [IcecreamAssassin](https://www.nexusmods.com/skyrimspecialedition/users/337155), author of [Legacy of the Dragonborn](https://www.nexusmods.com/skyrimspecialedition/mods/11802), whose "locate relic" power is the default entry in unlimited powers.
- [EnaiSiaion](https://www.nexusmods.com/skyrimspecialedition/users/1004148), author of [Ordinator - Perks of Skyrim](https://www.nexusmods.com/skyrimspecialedition/mods/68425), whose perk entry point implementation was referenced for arcane mastery's native spell scaling.
- the [SKSE](https://skse.silverlock.org/) team and [meh321](https://www.nexusmods.com/skyrimspecialedition/users/2964753) ([Address Library](https://www.nexusmods.com/skyrimspecialedition/mods/32444)), without whom none of this runs.

### rimworld mods
- [Harmony](https://github.com/pardeike/Harmony) by [pardeike](https://github.com/pardeike) / [brrainz](https://github.com/brrainz) (RimWorld fork), the foundation for all rimworld modding here.
- [Hospital](https://steamcommunity.com/sharedfiles/filedetails/?id=2992224079) by Adamas, which alta-hospital patches for patient discharge.
- [Life Lessons](https://steamcommunity.com/sharedfiles/filedetails/?id=2920678419) by GhostData, providing the proficiency system that escola-automatica, pioneering-rapido and simulador-pratica build on.
- [Progression: Education](https://steamcommunity.com/sharedfiles/filedetails/?id=3590863552) by ferny, whose classroom system escola-automatica automates.
- [Vanilla Psycasts Expanded](https://steamcommunity.com/sharedfiles/filedetails/?id=2842502659) by the Vanilla Expanded team, the psycast framework that psycast-custo-zero, psycast-socorro and psycasts-em-area extend.
- [Better Autocasting for VPE](https://steamcommunity.com/sharedfiles/filedetails/?id=3199585285) by tobot, which psycast-socorro and psycasts-em-area hook into for right-click autocast.
- [Vanilla Factions Expanded Core](https://steamcommunity.com/sharedfiles/filedetails/?id=2417878030) by OskarPotocki, required by VPE and better autocasting.
- [Vanilla Furniture Expanded](https://steamcommunity.com/sharedfiles/filedetails/?id=1718190143) by the Vanilla Expanded team, whose computer simulador-pratica uses for practical training.
- [Underground Vault](https://steamcommunity.com/sharedfiles/filedetails/?id=2939819491) by MrHydralisk, whose terminals vault-espacos expands with max module slots.
- [Transmog](https://steamcommunity.com/sharedfiles/filedetails/?id=3271763359) by [Effe](https://steamcommunity.com/profiles/76561198097473116), whose Gene Looks feature correcoes-menus moves to the Transmog tab.
- [Enchant Quality Plus](https://steamcommunity.com/sharedfiles/filedetails/?id=3163341378) by [technomancer](https://steamcommunity.com/profiles/76561198022839877), whose BookContentHelper API psycasts-em-area uses to preserve book titles when upgrading quality.
- [Teleport Door](https://steamcommunity.com/sharedfiles/filedetails/?id=2992224079) by akreedz, which portas-rapidas integrates with for door-to-door teleportation when its research is complete.

## license

[gpl-3.0](LICENSE). if you build on this, keep it ffs.
