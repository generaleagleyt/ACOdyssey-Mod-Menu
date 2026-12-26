# Menu file reference

A menu file is a UTF-8 text file in `plugins\ModMenu\`, one per mod. It is made of blocks: a line in square
brackets starts a block, and the `Name=Value` lines below it belong to that block. Lines starting with `;` or `#`
are comments. Field names are not case-sensitive. In `Label`, `Help`, `Text` and `Confirm`, write `\n` for a new line.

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
| `Choices` | `Whole` only: shows a drop-down list of names instead of a number, with an arrow on each side to step to the previous / next name. `Choices=Easy \| Normal \| Hard` (names between `\|`): the first name is the value `Min` (or 0 without a range), the next one `Min`+1... `Choices=[Section]`: the names of that ini section's lines, in file order (a list of presets, say), read again every time the menu opens. A value with no name is shown as its number. Long lists get a search box, and a list can have headings: see "Drop-down lists" below. |
| `Palette` | `1` = the open list shows its colours as squares: see "Colour squares" below. Needs Mod Menu 1.2.0. |
| `Beside` | `1` = drawn on the line of the setting above it, in a column of its own whose title is this setting's `Label` (a colour's brightness, say). Needs Mod Menu 1.2.0; older ones give it its own line. |
| `MaxLength` | `Text` only: the most characters the player can type (bytes, UTF-8). Default 60, at most 250. |
| `Restart` | `1` = takes effect only after the game restarts (gets a `*`). |
| `Independent` | `1` = stays changeable while the page's `Switch` is off (for a setting that works without the feature). |

Numbers (`Number`, `Whole`) are dragged left and right, or double-clicked to type a value (Enter keeps it, Esc
cancels; it is kept inside `Min`..`Max`). A `Text` setting is a box the player clicks and types into; the text is
written when they press Enter or click elsewhere, without `=`, `[`, `]`, `;` or control characters.

### Drop-down lists (`Choices`)

- **Stepping**: the ◀ and ▶ arrows beside the list step to the previous / next name; holding one keeps stepping
  (slowly). The Left and Right keys do the same for the list under the pointer, or else the last list used (it
  has a gold frame); so does the gamepad's D-pad while the menu is open during play. The arrows stop at the first
  and last name. Every step is a change, saved and handed to your plugin like a name picked from the list, so a
  plugin that applies the setting at once (a skin, a preset) shows each name as the player steps through.
- **Search**: a list with more than 15 names gets a search box at the top when it opens. The player types part of
  a name ("barn") and only matching names stay, under their headings; a heading that matches keeps all its names.
  Enter picks the first one shown.
- **Headings**: an entry starting with `#` is a heading, shown as a divider the player can't pick. It **takes no
  number**: the names around it keep theirs. In a `Choices=[Section]` list, write it as its own line,
  `# Named characters` (an `=` after it is allowed and ignored); in a `Choices=` line, as an entry between `|`:
  `Choices=Own look | # Named characters | Barnabas | Myrrine`. A `#` alone is a plain line. Headings need Mod
  Menu 1.2.0; 1.0.x took `#` lines of a section for comments, so a `Choices=[Section]` list with headings keeps
  the right numbers there too (without the dividers). Your own plugin must skip the `#` lines the same way if it
  reads that list.

```ini
[KassandraSkins]
Own look=0
# Named characters
Barnabas=1
Myrrine=2
# Townsfolk
Fisherman=3
```

Here `Barnabas` is 1, `Myrrine` 2 and `Fisherman` 3, as they would be without the headings.

### Colour squares (`Palette=1`)

In a `Choices=[Section]` list, a name can carry a colour after its number: `Name=<number>, RRGGBB`. With
`Palette=1` the open list shows those names as squares, one row per heading (the heading is the row's title), and
the names without a colour as an ordinary list on the left. Pointing at a square shows its name. The list stays open
after a click on a square, so the player can try several; a click elsewhere or Esc closes it.

```ini
[ShirtColours]
Default=0
# Ready-made
Athenian=1
# Red
Red, pale=2, D9A9A9
Red, full=3, D94F4F
# Blue
Blue, pale=4, A9B4D9
Blue, full=5, 4F6BD9
```

Needs Mod Menu 1.2.0; older ones show a plain list with the same numbers.

## `[Group: <name>]`

Gathers the settings after it under a title the player can click to fold or unfold them. A group ends at the next
`[Group]`, `[Heading]` or `[Page]`; a `[Group]` without a name only ends the one before it. A folded title shows what is changed
inside.

| Field | Meaning |
|---|---|
| `Text` | The title, if it should differ from the name after `Group:`. |
| `Open` | `1` = unfolded when the page is first shown. Default: folded. |
| `Help` | Shown when the player points at the title. |

```ini
[Group: Cloth]
Open=1

[Setting: Clothes/ShirtColour]
Label=Shirt
Choices=[ShirtColours]
Palette=1

[Setting: Clothes/ShirtBrightness]
Label=Brightness
Choices=[Brightness]
Beside=1

[Group]
```

Needs Mod Menu 1.2.0; older ones show the same settings without titles.

## `[Button: <Section>/<Key>]`

A button that asks your plugin to do something (save a preset, delete one...). Needs a plugin that exports
`ModMenu_ButtonPressed` (see `include\ModMenuAPI.h`); without one, clicking it says why nothing happened. Section
and key are only names handed to your plugin; they need not exist in your ini.

| Field | Meaning |
|---|---|
| `Label` | The text on the button. Default: the key. |
| `Help` | Shown when the player points at the button. |
| `Confirm` | A yes/no question asked first (for anything that can't be undone, like "Delete this preset?"). |
| `Beside` | `1` = at the right end of the line of the setting above it, with no column title. Several `Beside=1` buttons after one setting stand side by side in file order; after a button, they join that button's line. Where the window is too narrow (the editing view along a side), they go on the line under the setting. A `Beside=1` button right under anything else (a heading, a note, a table, a group's title) gets its own line, and ModMenu.log names it. Needs Mod Menu 1.2.0; older ones give each button its own line. |

Before calling your plugin, the menu saves every change the player made; afterwards it reads your ini again, so
lines your plugin added or removed (a new name in a `Choices=[Section]` list, a new table row) show at once. Your
plugin's short answer (up to 255 characters) is shown beside the button for a few seconds, gold if it worked,
red-brown if it didn't. A `Beside=1` button's answer shows on the line under its row.

```ini
[Setting: General/Preset]
Label=Preset
Choices=[Presets]

[Button: Presets/Load]
Label=Load
Beside=1

[Button: Presets/Overwrite]
Label=Overwrite
Confirm=Save the current look over this preset?
Beside=1

[Button: Presets/Delete]
Label=Delete
Confirm=Delete this preset?
Beside=1
```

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
