// Checks the menu-file reader and the ini writer without a game: loads the menu files in <folder>\ModMenu\ against
// the inis in <folder>, changes a setting and some table rows, writes them, and prints what the ini then says.
// Usage: MenuFileTest.exe <folder>
#include <windows.h>

#include <cstdio>
#include <string>

#include "menufile.h"

using namespace menufile;

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    g_fail += !ok;
}

static std::string Ini(const std::wstring& ini, const char* section, const char* key) {
    wchar_t buf[256];
    GetPrivateProfileStringW(Wide(section).c_str(), Wide(key).c_str(), L"(none)", buf, 256, ini.c_str());
    return Utf8(buf);
}

static Item* Find(Mod& m, const char* section, const char* key, Item::Kind kind) {
    for (Page& p : m.pages)
        for (Item& it : p.items)
            if (it.kind == kind && _stricmp(it.section.c_str(), section) == 0 && (!key || _stricmp(it.key.c_str(), key) == 0)) return &it;
    return nullptr;
}

static Row* FindRow(Item& t, const char* name) {
    for (Row& r : t.rows)
        if (_stricmp(r.name.c_str(), name) == 0) return &r;
    return nullptr;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return 2;
    const std::wstring dir = std::wstring(argv[1]) + L"\\";
    std::vector<Mod> mods = LoadAll(dir + L"ModMenu\\", dir);
    Mod* survival = nullptr;
    for (Mod& m : mods) {
        std::printf("mod %s %s, %zu pages, %zu problem(s)\n", m.name.c_str(), m.version.c_str(), m.pages.size(), m.problems.size());
        for (const std::string& p : m.problems) std::printf("  problem: %s\n", p.c_str());
        if (m.name == "Survival Mode") survival = &m;
    }
    Check(survival != nullptr, "Survival Mode menu file loaded");
    if (!survival) return 1;
    Check(survival->problems.empty(), "no problems in the menu file");

    // A plain setting with no plugin running: the type comes from the menu file only if given; here none -> Unknown.
    Item* drain = Find(*survival, "Drain", "FoodHours", Item::Setting);
    Check(drain != nullptr, "[Drain] FoodHours is listed");

    Item* food = Find(*survival, "Food", nullptr, Item::Table);
    Item* spoil = Find(*survival, "Spoilage", nullptr, Item::Table);
    Check(food && food->rows.size() == 11, "Food table has 11 rows");
    Check(spoil && spoil->rows.size() == 11, "Spoilage table has a row per food (RowsFrom=Food)");
    if (!food || !spoil) return 1;
    Row* bread = FindRow(*food, "Bread");
    Row* rotten = FindRow(*food, "Rotten Meat");
    Check(bread && bread->value[1] == 30 && bread->value[2] == 0 && bread->value[3] == 0, "Bread = 30 food, 0 drink, not last");
    Check(rotten && rotten->value[3] == 1, "Rotten Meat is 'last'");
    Row* honey = FindRow(*spoil, "Honey Bottle");
    Row* meat = FindRow(*spoil, "Raw Meat");
    Check(honey && honey->value[0] == 0, "Honey Bottle never spoils (no line: shows 0)");
    Check(meat && meat->value[0] == 20 && meat->value[1] == 1, "Raw Meat spoils every 20 min and rots");
    if (!bread || !rotten || !honey || !meat) return 1;

    // Change: Bread drink 0 -> 4, Rotten Meat no longer last; Honey spoils every 90 min; Raw Meat stops spoiling.
    bread->value[2] = 4;
    bread->dirty = true;
    rotten->value[3] = 0;
    rotten->dirty = true;
    honey->value[0] = 90;
    honey->dirty = true;
    meat->value[0] = 0;
    meat->dirty = true;
    const int written = WriteDirty(*survival);
    std::printf("written %d\n", written);
    const std::wstring ini = survival->ini;
    std::printf("  Bread=%s\n  Rotten Meat=%s\n  [Spoilage] Honey Bottle=%s\n  [Spoilage] Raw Meat=%s\n", Ini(ini, "Food", "Bread").c_str(),
                Ini(ini, "Food", "Rotten Meat").c_str(), Ini(ini, "Spoilage", "Honey Bottle").c_str(), Ini(ini, "Spoilage", "Raw Meat").c_str());
    Check(Ini(ini, "Food", "Bread") == "000001836BED9290, 30, 4", "Bread written with its item ID kept");
    Check(Ini(ini, "Food", "Rotten Meat") == "000001836BED9278, 5, 0", "Rotten Meat lost 'last'");
    Check(Ini(ini, "Spoilage", "Honey Bottle") == "90", "Honey Bottle line added");
    Check(Ini(ini, "Spoilage", "Raw Meat") == "(none)", "Raw Meat line removed (0 = never)");
    Check(Ini(ini, "Spoilage", "ShareLost") != "(none)", "[Spoilage] ShareLost left alone");

    // Read back: the same values come out.
    ReadValues(*survival);
    honey = FindRow(*spoil, "Honey Bottle");
    Check(honey && honey->value[0] == 90 && honey->value[1] == 0, "read back: Honey Bottle 90, no rots");

    // Restore defaults on a table: the default lines as Survival.asi hands them over (MODMENU_ROW), here put in by hand.
    Check(SetDefault(*spoil) == 0, "a table without default lines: Restore does nothing");
    for (const char* line : {"raw meat=20, rots", "fish=20, rots", "bread=60", "chicken egg=30"}) {
        const std::string l = line;
        spoil->rowDefaults[l.substr(0, l.find('='))] = l.substr(l.find('=') + 1);
    }
    spoil->hasRowDefaults = true;
    food->rowDefaults["bread"] = "000001836BED9290, 30, 0";
    food->rowDefaults["rotten meat"] = "000001836BED9278, 5, 0, last";
    food->hasRowDefaults = true;
    Check(SetDefault(*spoil) == 11, "Spoilage: every row has a default (or none = never spoils)");
    Check(SetDefault(*food) == 2, "Food: only the rows with a default line are restored");
    WriteDirty(*survival);
    Check(Ini(ini, "Spoilage", "Raw Meat") == "20, rots", "restored: Raw Meat spoils every 20 min and rots");
    Check(Ini(ini, "Spoilage", "Honey Bottle") == "(none)", "restored: Honey Bottle line removed (not in the defaults)");
    Check(Ini(ini, "Food", "Bread") == "000001836BED9290, 30, 0", "restored: Bread drink back to 0");
    Check(Ini(ini, "Food", "Rotten Meat") == "000001836BED9278, 5, 0, last", "restored: Rotten Meat is 'last' again");
    Check(Ini(ini, "Food", "Fish") != "(none)", "restored: Fish (no default given) left alone");

    // A mod with no plugin: everything comes from its menu file (docs\example).
    Mod* ex = nullptr;
    for (Mod& m : mods)
        if (m.name == "Example Mod") ex = &m;
    Check(ex && ex->problems.empty() && ex->version == "1.2" && !ex->live, "Example Mod loaded, no problems, not live");
    if (ex) {
        Item* strength = Find(*ex, "General", "Strength", Item::Setting);
        Item* toggle = Find(*ex, "Keys", "Toggle", Item::Setting);
        Item* color = Find(*ex, "Display", "TextColor", Item::Setting);
        Item* prices = Find(*ex, "Prices", nullptr, Item::Table);
        Check(strength && strength->type == Type::Number && strength->value == 1.5 && strength->hasDefault, "Strength: number 1.5");
        Check(toggle && toggle->type == Type::Key && toggle->value == VK_F9 && toggle->restart, "Toggle: key F9, restart");
        Check(color && color->type == Type::Color && static_cast<unsigned>(color->value) == 0xD9CBA8, "TextColor: D9CBA8");
        Check(strength && strength->help.find('\n') != std::string::npos, "a \\n in Help is a new line");
        Row* wine = prices ? FindRow(*prices, "Wine") : nullptr;
        Check(wine && wine->value[0] == 40 && wine->value[2] == 1, "Wine: 40 dr, rare");
        Item* difficulty = Find(*ex, "General", "Difficulty", Item::Setting);
        Item* featured = Find(*ex, "General", "Featured", Item::Setting);
        Check(difficulty && difficulty->choices.size() == 3 && difficulty->choices[2] == "Hard" && difficulty->value == 3,
              "Difficulty: a list of 3 names, 3 = Hard");
        Check(featured && featured->choices.size() == 2 && featured->choices[1] == "Wine" && featured->value == 2,
              "Featured: the [Prices] line names, 2 = Wine");
        Item* title = Find(*ex, "General", "Title", Item::Setting);
        Item* restock = Find(*ex, "General", "Restock", Item::Button);
        Check(title && title->type == Type::Text && title->text == "The Golden Goat" && title->maxLength == 30, "Title: text, max 30");
        Check(restock && restock->label == "Restock the shop now" && !restock->confirm.empty(), "Restock: a button with a question");
        const Item* sw = ex->pages.empty() ? nullptr : FindSetting(*ex, ex->pages[0].switchRef);
        Check(sw && sw->key == "Enabled" && sw->type == Type::Bool && sw->value == 1, "General page: Switch=General/Enabled, on");
        Check(CleanText("  a=b [c]; d\te  ", 60) == "ab c de", "CleanText leaves out = [ ] ; and control characters");
        Check(CleanText("abc\xC3\xA9", 4) == "abc", "CleanText cuts on a whole UTF-8 character");
        if (title) {
            title->text = "New; name";
            title->text = CleanText(title->text, title->maxLength);
            title->dirty = true;
            WriteDirty(*ex);
            Check(Ini(ex->ini, "General", "Title") == "New name", "Title written as typed (without ;)");
        }
        std::string answer;
        if (restock) Check(!PressButton(*ex, *restock, answer) && !answer.empty(), "a button with no plugin says why nothing happened");
        if (strength && toggle && wine) {
            strength->value = 0.25;
            strength->dirty = true;
            toggle->value = VK_HOME;
            toggle->dirty = true;
            wine->value[2] = 0;
            wine->dirty = true;
            WriteDirty(*ex);
            Check(Ini(ex->ini, "General", "Strength") == "0.25", "Strength written as 0.25");
            Check(Ini(ex->ini, "Keys", "Toggle") == "Home", "Toggle written as Home");
            Check(Ini(ex->ini, "Prices", "Wine") == "40, 2", "Wine written without rare");
            Check(SetDefault(*strength) && strength->value == 1, "Strength back to its default 1");
        }
    }
    std::printf("%s\n", g_fail ? "SOME CHECKS FAILED" : "ALL PASSED");
    return g_fail ? 1 : 0;
}
