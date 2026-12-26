# Adding your mod to the Mod Menu

The Mod Menu is one settings window for every Assassin's Creed Odyssey mod that has an ini file. Players open it
with **End** key at any time once a save is loaded (during play or in a game menu), or from the **Esc** menu (the **MODS** button,
in top right corner). During play the game keeps running behind it, so a setting that changes what the player sees (the
camera, a HUD) can be watched live; the editing view's buttons (Bottom, Top, Left, Right) change the menu's layout to not obscure the view.

Your mod gets its own entry in the list on the left, with your pages under it. When the player changes a value,
the Mod Menu writes it into **your** ini file, the same way a player would make an edit with Notepad. Your mod keeps reading its
ini as it always did. The Mod Menu never needs to be installed for your mod to work: without it, players edit the
ini by hand as before.

There are two ways to add your mod. Start with the first; add the second if your mod has its own plugin (.asi or
.dll) and you want changes to take effect while the game runs.

---

## Way 1: a menu file (no programming)

A *menu file* is a small text file that tells the Mod Menu which settings to show, on which pages, and what to call
them. Ship it with your mod at:

```
<game folder>\plugins\ModMenu\<Your Mod Name>.ini
```

The smallest useful menu file:

```ini
[Mod]
Name=My Mod
Ini=MyMod.ini

[Page: General]

[Setting: General/Enabled]
Type=Bool
Default=1
Label=Turn the mod on
Help=Off = the mod does nothing.
```

- `[Mod]` names your mod and says which ini it saves to. `Ini=` starts in the `plugins` folder, so
  `Ini=MyMod.ini` means `plugins\MyMod.ini`. A full path (`C:\...`) or `..\MyMod.ini` (the game folder) also works.
- `[Page: General]` starts a page. Everything below it, up to the next page, shows on that page, in file order.
- `[Setting: General/Enabled]` shows the `Enabled=` line of your ini's `[General]` section.
  `Type` says what kind of value it is (see the table below), `Default` is what "Restore defaults" sets it to,
  `Label` is its name in the menu, `Help` is the text shown when the player points at it.

| Type | Your ini holds | The menu shows |
|---|---|---|
| `Bool` | `1` or `0` | a checkbox |
| `Number` | a decimal number (`0.5`) | a box you drag left/right (double-click to type a number); give `Min` and `Max` |
| `Whole` | a whole number (`12`) | the same, in whole steps; with `Choices=` in the menu file, a drop-down list of names instead, with previous / next arrows, a search box when long and optional `#` headings (`Menu file reference.md`) |
| `Color` | `RRGGBB` in hex (`C9A55A`) | a colour picker |
| `Key` | a key name (`F8`, `End`, `Num4`, `NumMinus`, `Mouse4`...) | a button: click it, then press the new key |
| `Pad` | a gamepad button: `A`, `B`, `X`, `Y`, `LB`, `RB`, `LT`, `RT`, `Back`, `Start`, `LS`, `RS`, `DpadUp`, `DpadDown`, `DpadLeft`, `DpadRight`, or `None` (PlayStation names such as `Cross` or `L1` are read too) | a button: click it, then press the button on the gamepad (Delete sets None). Names and bits: `PadButtons.h` (next to `ModMenuAPI.h`). Your plugin reads the pad itself (XInput) |
| `Text` | a line of text (`Low shoulder`) | a box the player clicks and types into; saved on Enter, without `=`, `[`, `]`, `;` (`MaxLength=`, default 60) |

A `[Button: Section/Key]` in the menu file (not a setting) shows a button that calls your plugin's
`ModMenu_ButtonPressed` export: see `Menu file reference.md` and `include\ModMenuAPI.h`.

**Changes take effect at once, or after a restart?** If your mod only reads its ini when the game starts, the
menu says so under the page ("take effect when the game is restarted"). If your mod notices changes to its ini by
itself while the game runs, put `Live=1` in `[Mod]`. If only some settings need a restart, give those `Restart=1`;
they get a `*` and with a note saying the game needs a restart to apply the change.

Two more things a page can hold:

- `[Heading]` with `Text=...`: a small gold title between settings.
- `[Note]` with `Text=...`: a line of grey text (it wraps).

And **tables**, for ini sections where each line is one item with several values, like
`Bread=12, 5` or `Wine=40, 2, rare`. See `Menu file reference.md`; the example below has one.

A complete example with every type of setting, a list with headings, a button and a table: `docs\example\Example Mod.ini` (the menu file) and
`docs\example\ExampleMod.ini` (the mod's ini it edits). Copy them into `plugins\ModMenu\` and `plugins\` to try it.

### Things your ini should be

- A normal Windows ini file: `[Section]` lines and `Key=Value` lines. Comments (`;`) are kept; the Mod Menu only
  ever rewrites the value after the `=` of the line it changes (or adds the line if it is missing).
- Saved as UTF-16 (Unicode) or plain ASCII. Values are written as plain ASCII.
- The first time a player changes something in a game session, the Mod Menu keeps a copy of your ini as
  `<YourIni>.ini.menu-backup`.

### Checking your menu file

Open the Mod Menu in the game, then look at `plugins\ModMenu.log`. Each menu file gets a line saying how many pages
and rows it has, followed by any problem found, with its line number:

```
menu: My Mod 1.2: 2 page(s), 7 row(s), saved to F:\...\plugins\MyMod.ini
menu:   F:\...\plugins\ModMenu\My Mod.ini line 14: 'Lable' is not a field here
```

The menu files are read again every time the menu opens, so you can edit one with the game running: close the menu,
save the file, open the menu.

---

## Way 2: your plugin talks to the Mod Menu (C or C++)

If your mod is an .asi or .dll, it can export up to four functions. The Mod Menu finds them by name, so there is
nothing to link against and your plugin still loads fine without the Mod Menu. The declarations are in
`include\ModMenuAPI.h`; copy that header into your project. Then name your plugin in the menu file:

```ini
[Mod]
Name=My Mod
Ini=MyMod.ini
Plugin=MyMod.asi
```

### 1. Changes take effect at once: `ModMenu_SettingChanged`

```cpp
#include "ModMenuAPI.h"

extern "C" __declspec(dllexport) void ModMenu_SettingChanged(const char* section, const char* key) {
    // Called right after the Mod Menu wrote [section] key= to your ini.
    // It runs on the game's render thread: just remember it, and re-read the value on your own thread.
    g_iniChanged = true;
}
```

Exporting this makes the menu say "Changes take effect at once". It is called a few times a second while the
player drags a slider, so the game follows along. For a table row, `key` is the row's name.

### 2. Types, ranges and defaults from your code: `ModMenu_GetSettings`

Your plugin already knows each setting's type, range and default. Hand them over, and your menu file only needs
pages and texts (`Label`, `Help`, `Format`, `Step`) — the menu can then never disagree with your code:

```cpp
static const ModMenuSetting kSettings[] = {
    {"General", "Enabled", MODMENU_BOOL, 0, 0, "1"},
    {"General", "Strength", MODMENU_NUMBER, 0.0, 2.0, "1"},
    {"Keys", "Toggle", MODMENU_KEY, 0, 0, "F9"},
};
extern "C" __declspec(dllexport) int ModMenu_GetSettings(const ModMenuSetting** out) {
    *out = kSettings;
    return sizeof kSettings / sizeof kSettings[0];
}
```

For a setting listed here, these values win over `Type`, `Min`, `Max` and `Default` in the menu file. The array
must stay valid while the game runs (a static array is right).

Tables can have defaults too, so "Restore defaults on this page" puts their lines back. List each default line
as a `MODMENU_ROW` entry: the section, the row's name, and the text after the `=`:

```cpp
    {"Spoilage", "Bread", MODMENU_ROW, 0, 0, "60"},
    {"Spoilage", "Raw Meat", MODMENU_ROW, 0, 0, "20, rots"},
```

Rows that are not listed are set to their column's `Empty` value (their line is removed) when the table has
such a column; otherwise they are left alone. If you renamed a row in an update, list the old name too, with the
same line, so players with an older ini also get their defaults back.

### 3. Your version in the title: `ModMenu_ModVersion`

```cpp
extern "C" __declspec(dllexport) const char* ModMenu_ModVersion() { return "1.2.0"; }
```

Without it, the title uses `Version=` from the menu file.

### 4. Buttons: `ModMenu_ButtonPressed`

```cpp
extern "C" __declspec(dllexport) int ModMenu_ButtonPressed(const char* section, const char* key, char* message,
                                                           int messageSize) {
    // The player clicked [Button: section/key] (after "Yes" if it has Confirm=). Runs on the render thread:
    // keep it short. Write a short answer for the player, and return 1 if it worked, 0 if not.
    if (strcmp(key, "Restock") == 0) { Restock(); snprintf(message, messageSize, "Restocked"); return 1; }
    return 0;
}
```

The answer shows next to the button for a few seconds (gold if it worked). Before the call the menu saves the
player's changes; after it, it reads your ini again, so lines the button added or removed show at once.

### Knowing when the menu is open

While the menu is open the player may be pressing keys in it (binding a new key, for example). If your mod has
hotkeys, ignore them while the menu is open:

```cpp
if (!ModMenu_IsOpenNow() && KeyPressed(g_toggleKey)) ...
```

`ModMenu_IsOpenNow()` is a small helper in `ModMenuAPI.h`. It returns 0 when the Mod Menu isn't installed.

If your plugin changes its own ini while the menu may be open (it imported a preset, say), call ModMenu.asi's
`ModMenu_Refresh("Your Mod Name")` export (look it up with `GetProcAddress`): the menu saves the player's pending
changes and shows the new values on its next frame. A `[Button]`'s plugin call needs no refresh: the menu does it.

To know which page the player is looking at (Mod Menu 1.2.0, API version 2), ask ModMenu.asi's
`ModMenu_ShownPage(mod, modSize, page, pageSize)` export from any thread: it returns 0 while the menu is closed (or
no page is chosen yet), 1 while it is open over a game menu and 2 while it is open during play, and writes the mod's
`[Mod] Name=` and the page's name. Character Editor uses it to bring the camera close to the hero's face while its Look
page is shown.

The Mod Menu already keeps key presses, mouse clicks and the mouse wheel away from the game while it is open
(during play also mouse movement and the gamepad), so the game itself doesn't react. Your plugin reads keys its own
way, so it needs the check above. A mod that applies settings live keeps doing so while the menu is open during
play: that is the point of it.

### A real example

Survival Mode uses all of this: its settings table in `src\config.cpp` is the one place each setting's type, range
and default live; `ModMenu_GetSettings` hands that table over; `ModMenu_SettingChanged` queues the change and the
mod re-reads that one value on its next frame; and `plugins\ModMenu\Survival Mode.ini` holds only pages and texts.

---

## Releasing

- Put your menu file in your mod's download at `plugins\ModMenu\<Your Mod Name>.ini`.
- Say on your mod page that the Mod Menu is optional ("install it for in-game settings").
- Players can reword your labels and help texts in that file (see `Changing the texts.md`); an update of your mod
  overwrites their edits, so tell them to keep a copy if they do.
