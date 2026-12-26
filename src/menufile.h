#pragma once
// Menu files (plugins\ModMenu\*.ini): which settings a mod shows, on which pages, with which texts.
// The format is described in docs\Menu file reference.txt.
#include <windows.h>

#include <map>
#include <string>
#include <vector>

#include "ModMenuAPI.h"

namespace menufile {

enum class Type { Unknown, Bool, Number, Whole, Color, Key, Keep, Flag, Pad, Text };

constexpr int kTextMaxDefault = 60;   // a Text setting's MaxLength when the menu file gives none (bytes, UTF-8)
constexpr int kTextMaxLimit = 250;    // ...and the most it may be

// A heading inside a Choices list: a "#" entry ("# Named characters" in the [Section], or "#Named characters" between
// the | of an inline list). Shown as a divider the player can't pick; it takes no number.
struct ChoiceHeading {
    size_t before = 0;  // it comes before this name (an index into Item::choices)
    std::string text;   // "" = a plain line
};

// One column of a table (a table row is one ini line "Name=value, value, word").
struct Column {
    std::string label, help, format, word;  // word: what a Flag column writes when ticked
    Type type = Type::Number;
    double min = 0, max = 0;
    float step = 0;
    bool hasEmpty = false;  // this value means "no line": the row is removed from the ini
    double empty = 0;
};

struct Row {
    std::string name;
    std::vector<std::string> raw;  // per column, as read (Keep columns are written back unchanged)
    std::vector<double> value;     // per column (Number/Whole; Flag = 0 or 1)
    bool dirty = false;
};

constexpr int kNoColor = -1;  // Item::choiceColors: this name has no colour square

struct Item {
    enum Kind { Setting, Table, Heading, Note, Button, Group } kind = Setting;
    std::string label, help;  // Heading/Note: the text is in label
    // Button: section/key are its names (passed to the plugin); Confirm= asks this yes/no question first
    std::string confirm;
    bool open = false;  // Group: unfolded when the page is first shown (Open=1). A Group with no text ends the one before it
    int maxLength = kTextMaxDefault;  // Text setting
    // Setting
    std::string section, key;
    Type type = Type::Unknown;
    double min = 0, max = 0;
    bool hasRange = false;
    std::string def;
    bool hasDefault = false;
    std::string format;
    float step = 0;
    bool restart = false;
    bool independent = false;  // Independent=1: not greyed out when the page's Switch is off
    // Choices= on a whole-number setting: shown as a drop-down list of names; the first name is the value Min (or 0)
    std::vector<std::string> choices;  // the names (from the menu file, or read from choicesFrom), headings left out
    std::vector<ChoiceHeading> choiceHeadings;  // the list's headings, in order
    std::string choicesFrom;           // "Choices=[Section]": the names of that ini section's lines, in file order
    std::vector<int> choiceColors;     // per name: its colour square, 0xRRGGBB ("Name=1, A03020" in the [Section]), or kNoColor; empty = none has one
    bool palette = false;              // Palette=1: the open list shows the names with a colour as squares in rows, a row per heading
    bool beside = false;               // Beside=1: drawn on the line of the setting above it (its Label is the column's title);
                                       //   a Button: at the right end of the line of the setting or button above it
    double value = 0;       // Bool 0/1, Number, Whole, Color (0xRRGGBB), Key (virtual-key code), Pad (button bit)
    std::string text;       // Text: the value; Unknown type: the raw value, shown as is
    bool dirty = false;
    // Table
    std::string rowsFrom;
    std::vector<std::string> skip;
    std::vector<Column> columns;
    std::vector<Row> rows;
    std::map<std::string, std::string> rowDefaults;  // lower-case row name -> its default line
    bool hasRowDefaults = false;
};

// A setting named by Section/Key (a page's Switch= or Requires=).
struct SettingRef {
    std::string section, key;
};

struct Page {
    std::string name;
    std::vector<Item> items;
    // Switch=Section/Key: the Bool setting (on this page) that turns the page's feature on and off. Drawn first; while
    // it is off, the page's other settings are greyed out (except Independent=1 ones).
    SettingRef switchRef;
    // Requires=Section/Key, ...: Bool settings of the mod (any page) this page needs; while one is off, the whole page
    // is greyed out, its switch too.
    std::vector<SettingRef> needs;
};

struct Mod {
    std::wstring file;       // the menu file
    std::string name, version;
    std::wstring ini;        // full path of the mod's ini
    std::string iniName;     // as written in the menu file, for the footer note
    std::wstring plugin;     // the mod's plugin file name ("" = none)
    bool live = false;       // changes take effect at once ([Mod] Live=1 or the plugin is told)
    bool pluginRunning = false;
    int order = 100;
    std::vector<Page> pages;
    std::vector<std::string> problems;  // shown in the log
    ModMenu_SettingChangedFn changed = nullptr;
    ModMenu_ButtonPressedFn pressed = nullptr;
};

// Reads every menu file in `folder` (and merges what each mod's plugin says about its settings), then the
// current values from each mod's ini. `pluginsDir` is where Ini= paths start.
std::vector<Mod> LoadAll(const std::wstring& folder, const std::wstring& pluginsDir);

// Re-reads the values of one mod (after its ini may have changed).
void ReadValues(Mod& m);

// Writes the items marked dirty to the mod's ini and tells its plugin. Returns how many were written.
int WriteDirty(Mod& m);

// Sets an item back to its default (a table: every row); marks what changed dirty. Returns how many changed
// values it has a default for (0 = no default known).
int SetDefault(Item& it);

// A Text setting's value as it may be written: no = [ ] ; or control characters, trimmed, at most maxLength bytes
// (cut on a whole UTF-8 character).
std::string CleanText(const std::string& s, int maxLength);

// The player clicked a [Button]: saves pending changes, asks the mod's plugin, then re-reads the mod's values.
// `message` gets the plugin's short answer (or why nothing happened). Returns true if the plugin said it worked.
bool PressButton(Mod& m, const Item& button, std::string& message);

// The Setting item named by `ref` on any page of the mod (nullptr = none, or ref is empty).
const Item* FindSetting(const Mod& m, const SettingRef& ref);

// Text of a value for the log and for "press a key" buttons.
std::string KeyName(int vk);

std::string Utf8(const std::wstring& w);
std::wstring Wide(const std::string& s);

}  // namespace menufile
