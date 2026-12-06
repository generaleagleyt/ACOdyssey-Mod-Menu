# Changing the texts in the Mod Menu

Every name and help text in the Mod Menu comes from a plain text file, one per mod, in:

```
<game folder>\plugins\ModMenu\
```

For example `Survival Mode.ini` and `Mod Menu.ini`. Open one in Notepad. Each setting looks like this:

```ini
[Setting: Drain/FoodHours]
Label=Food lasts
Help=Hours of play for a full Food bar to run empty.
Format=%.2f h
```

- **Label** is the setting's name in the menu. Change the text after `=`.
- **Help** is the text that appears when you point at the setting. Write `\n` where you want a new line.
- **Format** is how the number is shown: `%.2f h` means "2 decimals, then h". You can change the word after it
  (`%.2f hours`), or the decimals (`%.1f h`).
- Page names are the `[Page: ...]` lines: change the text after `Page:`.
- You can move a `[Setting: ...]` block (with its lines) to another place or page; the menu shows them in the
  order of the file.

Don't change the part in square brackets after `Setting:` — that is where the value lives in the mod's ini.

Save the file (keep the name), then close and open the Mod Menu: the new texts show at once, no restart needed.

If the menu stops showing something, look at `plugins\ModMenu.log`: it names the line it didn't understand.

**Keep a copy of your edited file.** Updating a mod replaces its menu file with the mod author's version.
