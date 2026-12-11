# Menu file reference

A menu file is a UTF-8 text file in `plugins\ModMenu\`, one per mod. It is made of blocks: a line in square
brackets starts a block, and the `Name=Value` lines below it belong to that block. Lines starting with `;` or `#`
are comments. Field names are not case-sensitive. In `Label`, `Help` and `Text`, write `\n` for a new line.

Blocks show in the menu in the order they are written.

## `[Mod]` — once, at the top

| Field | Meaning |
|---|---|
| `Name` | The mod's name in the list and the title. Default: the file name. |
| `Ini` | The ini file the settings are saved to, from the `plugins` folder (`MyMod.ini`), from the game folder (`..\MyMod.ini`), or a full path. **Required.** |
| `Version` | Shown in the title. A plugin's `ModMenu_ModVersion` wins. |
| `Plugin` | Your plugin's file name (`MyMod.asi`), if it exports Mod Menu functions (see `Adding your mod.md`, Way 2). |
| `Live` | `1` = your mod notices ini changes while the game runs. A plugin that exports `ModMenu_SettingChanged` counts as live without this. |
| `Order` | Where the mod sits in the list: lower first (default 100; the Mod Menu's own entry is 1000). Same order: by name. |

## `[Page: <name>]`

Starts a page. Everything until the next `[Page]` goes on it. Settings before the first page go on a page called
"Settings".

| Field | Meaning |
|---|---|
| `Switch` | `Section/Key` of a `Bool` setting on this page that turns the page's feature on and off. It is drawn first, at the top of the page, set apart; while it is off, the page's other settings are greyed out (they can't be changed) and the page's name is dimmed in the list. |
| `Requires` | `Section/Key` of a `Bool` setting (on any page of the same mod) that this page's feature needs; several with commas. While one is off, the page says so at the top and the whole page is greyed out. |

`Switch` and `Requires` need Mod Menu 1.0.1 or newer (1.0.0 shows the switch as an ordinary setting). Both must name a `Bool` setting the menu file has (the type may come from your plugin). A wrong one is ignored, and
listed in ModMenu.log.

```ini
[Page: Torches]
Switch=Torches/Enabled
Requires=Drain/Enabled
```

## `[Setting: <Section>/<Key>]`

One line of your ini: `Key=` in `[Section]`.

| Field | Meaning |
|---|---|
| `Label` | The setting's name in the menu. Default: the key. |
| `Help` | Shown when the player points at the setting. |
| `Type` | `Bool`, `Number`, `Whole`, `Color`, `Key`, `Pad` or `Text` (see `Adding your mod.md`). Not needed if your plugin's `ModMenu_GetSettings` lists the setting. Without a type, the value is shown but can't be changed. |
| `Min`, `Max` | The allowed range (`Number`, `Whole`). Values are kept inside it. |
| `Default` | Written as in the ini (`1`, `0.5`, `C9A55A`, `F8`). Used by "Restore defaults on this page", and shown when the ini has no such line. |
| `Format` | How the number is shown, printf style: `%.2f` (2 decimals), `%.0f min`, `%d dr`, `%.1f%%` (a % sign). Default `%.2f` / `%d`. |
| `Step` | How much the value changes per pixel when dragged (the player's "Drag speed" setting scales it). Default: the range / 1000. |
| `Choices` | `Whole` only: shows a drop-down list of names instead of a number. `Choices=Easy \| Normal \| Hard` (names between `\|`): the first name is the value `Min` (or 0 without a range), the next one `Min`+1... `Choices=[Section]`: the names of that ini section's lines, in file order (a list of presets, say), read again every time the menu opens. A value with no name is shown as its number. |
| `MaxLength` | `Text` only: the most characters the player can type (bytes, UTF-8). Default 60, at most 250. |
| `Restart` | `1` = takes effect only after the game restarts (gets a `*`). |
| `Independent` | `1` = stays changeable while the page's `Switch` is off (for a setting that works without the feature). |

Numbers (`Number`, `Whole`) are dragged left and right, or double-clicked to type a value (Enter keeps it, Esc
cancels; it is kept inside `Min`..`Max`). A `Text` setting is a box the player clicks and types into; the text is
written when they press Enter or click elsewhere, without `=`, `[`, `]`, `;` or control characters.

## `[Button: <Section>/<Key>]`

A button that asks your plugin to do something (save a preset, delete one...). Needs a plugin that exports
`ModMenu_ButtonPressed` (see `include\ModMenuAPI.h`); without one, clicking it says why nothing happened. Section
and key are only names handed to your plugin; they need not exist in your ini.

| Field | Meaning |
|---|---|
| `Label` | The text on the button. Default: the key. |
| `Help` | Shown when the player points at the button. |
| `Confirm` | A yes/no question asked first (for anything that can't be undone, like "Delete this preset?"). |

Before calling your plugin, the menu saves every change the player made; afterwards it reads your ini again, so
lines your plugin added or removed (a new name in a `Choices=[Section]` list, a new table row) show at once. Your
plugin's short answer (up to 255 characters) is shown beside the button for a few seconds, gold if it worked,
red-brown if it didn't.

## `[Heading]` and `[Note]`

`Text=` — a small gold title, or a grey line of text, between settings.

## `[Table: <Section>]`

For a section where each line is one item: `Name=value, value, word`. Each line is a row; the columns are the
values after the `=`, split at the commas.

| Field | Meaning |
|---|---|
| `Label` | A gold title above the table. |
| `Help` | Shown when the player points at the title. |
| `Skip` | Keys in the section that are not rows (ordinary settings that share the section), comma-separated. |
| `RowsFrom` | Take the row names from another section's keys instead. Rows with no line in this section show each column's `Empty` value. Example: one row per food in `[Food]`, even for foods that have no `[Spoilage]` line yet. |
| `Restart` | `1` = changes take effect after a restart. |
| `Default:<row>` | The row's default line, as in the ini, e.g. `Default:Bread=60`. One per default row. With these, "Restore defaults on this page" puts every listed row back, and sets rows that are not listed to the `Empty` value (removing their line) when a column has `Empty`. Without any, the table is left alone. A plugin can hand them over instead (`MODMENU_ROW`, see "Adding your mod"). |

Then one `[Column: <heading>]` block per value, in the order they appear in the line:

| Field | Meaning |
|---|---|
| `Type` | `Number`, `Whole`, `Flag` or `Keep`. |
| `Min`, `Max`, `Format`, `Step` | As for settings. |
| `Help` | Shown when the player points at the column heading or a cell. |
| `Word` | `Flag` only: the word written at the end of the line when ticked (`rots`, `last`). Default: the column heading. |
| `Empty` | This value means "no line": a row set to it is removed from the ini. `Empty=0` with the help "0 = never" is the usual pattern. |

- `Keep` columns are not shown and are written back unchanged (an item ID, a name).
- `Flag` columns are words that may follow the values in any order; they are written at the end.

Example: the ini line `Raw Meat=000001836BEE04C4, 25, 0` with an optional `, last`:

```ini
[Table: Food]
Label=What each food gives

[Column: Item ID]
Type=Keep

[Column: Food]
Type=Number
Min=0
Max=100

[Column: Drink]
Type=Number
Min=0
Max=100

[Column: Last resort]
Type=Flag
Word=last
```
