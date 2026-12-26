# Mod Menu for Assassin's Creed Odyssey

One in-game settings window for Assassin's Creed Odyssey mods (Steam, version 1.5.6). An `.asi` plugin for the
Ultimate ASI Loader. Once a save is loaded, press **End** (during play or in a game menu), or click **MODS** in the
Esc menu. Every mod that supports it gets an entry with its own pages; changes are written into that mod's own ini
file, the same file a player would edit by hand.

For players: download the [Mod Menu](https://www.nexusmods.com/assassinscreedodyssey/mods/520) from Nexusmods; `release/README.txt` is the player guide that ships with it.

# For Mod Authors

## Adding your mod

Ship a small *menu file* at `plugins\ModMenu\<Your Mod Name>.ini` that lists your pages,
settings and texts. Mods with their own plugin can also export a few functions to apply changes at once, hand over
types, ranges and defaults, and react to buttons. Your mod never depends on the Mod Menu: without it, players edit
the ini as before.

- [Adding your mod](docs/Adding%20your%20mod.md): the guide, start here.
- [Menu file reference](docs/Menu%20file%20reference.md): every section and field.
- [Changing the texts](docs/Changing%20the%20texts.md): for players who want to reword labels.
- [docs/example](docs/example): a menu file with every kind of setting, and the ini it edits.
- [include/ModMenuAPI.h](include/ModMenuAPI.h) and [include/PadButtons.h](include/PadButtons.h): the plugin
  interface (copy them into your project; nothing to link).

Setting types: on/off, numbers (drag or type), whole numbers or drop-down lists (with headings, step arrows and a
search box for long ones), colours (also as rows of colour squares), keys, gamepad buttons, text, and tables for
list-style ini sections; plus buttons that call your plugin. A page can gather its settings in groups that fold,
and put two settings on one line. Other plugins can ask which page the menu shows (`ModMenu_ShownPage`), for
example to bring the camera close while a look page is open.

## Building

Windows, Visual Studio 2022 (C++ desktop workload), CMake 3.20 or later.

```powershell
.\scripts\fetch-deps.ps1
cmake -B build -A x64
cmake --build build --config Release
```

`build\Release\ModMenu.asi` is the plugin; `build\Release\MenuFileTest.exe <folder>` checks the menu-file reader
and the ini writer without the game. `<folder>\ModMenu\` holds Survival Mode's menu file and
`docs\example\Example Mod.ini`; `<folder>` holds their inis: Survival Mode's `Survival.ini` with its default values
(as Survival Mode writes it on its first start) and `docs\example\ExampleMod.ini`. The test writes into the folder,
so give it a copy. `scripts\make-release.ps1` builds the release zip in `dist\`.

`kit\` is a copy of the ACO Mod Kit, the code shared by the author's ACO mods (game window, overlay, input, game
events). `fetch-deps.ps1` downloads the two libraries it uses into `kit\external\`.

## Licence

MIT, see [LICENSE](LICENSE). The plugin is built with
[Dear ImGui](https://github.com/ocornut/imgui) (MIT) and [MinHook](https://github.com/TsudaKageyu/minhook)
(BSD 2-clause); their licence texts ship in the release zip as `THIRD-PARTY-LICENSES.txt`.
