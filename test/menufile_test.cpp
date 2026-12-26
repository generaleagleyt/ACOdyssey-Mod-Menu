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

static void WriteFile(const std::wstring& path, const std::string& utf8, bool utf16) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return;
    if (utf16) {
        const std::wstring w = Wide(utf8);
        std::fwrite("\xFF\xFE", 1, 2, f);
        std::fwrite(w.data(), sizeof(wchar_t), w.size(), f);
    } else {
        std::fwrite(utf8.data(), 1, utf8.size(), f);
    }
    std::fclose(f);
}

// Headings in Choices lists ("#" entries): a menu file and its ini, written here so the test needs nothing else.
static const char* kHeadingMenu =
    "[Mod]\r\nName=Heading Test\r\nIni=HeadingTest.ini\r\n"
    "[Setting: L/Inline]\r\nType=Whole\r\nChoices=#Start | A | B | # | C | #Trailing\r\n"
    "[Setting: L/FromSection]\r\nType=Whole\r\nMin=1\r\nMax=99\r\nChoices=[Skins]\r\n";
static const char* kHeadingIni =
    "[L]\r\nInline=2\r\nFromSection=3\r\n"
    "[Skins]\r\nOwn look=0\r\n# Named characters\r\nBarnabas=1\r\n#Townsfolk=\r\nFisherman=2\r\n; a comment\r\nno equals sign\r\nGuard=3\r\n";

// Groups, colour squares and settings side by side (1.2.0).
static const char* kGroupMenu =
    "[Mod]\r\nName=Group Test\r\nIni=GroupTest.ini\r\n[Page: Clothes]\r\n"
    "[Group: Cloth]\r\nOpen=1\r\nHelp=Cloth help\r\n"
    "[Setting: C/Shirt]\r\nType=Whole\r\nChoices=[Colours]\r\nPalette=1\r\n"
    "[Setting: C/Bright]\r\nType=Whole\r\nChoices=Low | High\r\nBeside=1\r\n"
    "[Group: More]\r\n[Setting: C/Plain]\r\nType=Whole\r\nChoices=[Names]\r\n[Group]\r\n[Note]\r\nText=End\r\n";
static const char* kGroupIni =
    "[C]\r\nShirt=2\r\nBright=1\r\nPlain=0\r\n"
    "[Colours]\r\nDefault=0\r\n# Red\r\nRed, pale=1, D9A9A9\r\nRed, full=2, D94F4F\r\nBroken=3, XYZ\r\n"
    "[Names]\r\nOne=0\r\nTwo=1\r\n";

// Buttons beside a setting or button (Beside=1 on a [Button]), and one with nothing above it.
static const char* kButtonMenu =
    "[Mod]\r\nName=Button Test\r\nIni=ButtonTest.ini\r\n[Page: Presets]\r\n"
    "[Setting: P/Preset]\r\nType=Whole\r\nChoices=A | B\r\n"
    "[Button: P/Load]\r\nBeside=1\r\nConfirm=Load it?\r\n"
    "[Button: P/Delete]\r\nLabel=Delete it\r\nBeside=1\r\n"
    "[Heading: More]\r\n"
    "[Button: P/Alone]\r\nBeside=1\r\n"
    "[Button: P/Next]\r\nBeside=1\r\n"
    "[Button: P/Own]\r\n";

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return 2;
    const std::wstring dir = std::wstring(argv[1]) + L"\\";
    WriteFile(dir + L"ModMenu\\Button Test.ini", kButtonMenu, false);
    WriteFile(dir + L"ButtonTest.ini", "[P]\r\nPreset=1\r\n", true);
    WriteFile(dir + L"ModMenu\\Heading Test.ini", kHeadingMenu, false);
    WriteFile(dir + L"HeadingTest.ini", kHeadingIni, true);
    WriteFile(dir + L"ModMenu\\Group Test.ini", kGroupMenu, false);
    WriteFile(dir + L"GroupTest.ini", kGroupIni, true);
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
        Check(featured && featured->choiceHeadings.size() == 2 && featured->choiceHeadings[1].before == 1 &&
                  featured->choiceHeadings[1].text == "Drinks",
              "Featured: [Prices]' # lines are headings (# Drinks before Wine), taking no number");
        Check(prices && prices->rows.size() == 2, "the Prices table leaves the # lines out");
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
    // Headings in Choices lists: "#" entries are dividers before the next name and take no number.
    Mod* hm = nullptr;
    for (Mod& m : mods)
        if (m.name == "Heading Test") hm = &m;
    Check(hm && hm->problems.empty(), "Heading Test loaded, no problems");
    if (hm) {
        for (int round = 0; round < 2; ++round) {  // and the same after reading the ini again (no headings twice)
            if (round) ReadValues(*hm);
            const char* again = round ? " (read again)" : "";
            Item* in = Find(*hm, "L", "Inline", Item::Setting);
            Item* fs = Find(*hm, "L", "FromSection", Item::Setting);
            const bool inOk = in && in->choices == std::vector<std::string>{"A", "B", "C"} && in->choiceHeadings.size() == 3 &&
                              in->choiceHeadings[0].before == 0 && in->choiceHeadings[0].text == "Start" &&
                              in->choiceHeadings[1].before == 2 && in->choiceHeadings[1].text.empty() &&
                              in->choiceHeadings[2].before == 3 && in->choiceHeadings[2].text == "Trailing" && in->value == 2;
            Check(inOk, (std::string("Inline: names A B C, headings Start / a line / Trailing, 2 = C") + again).c_str());
            const bool fsOk = fs && fs->choices == std::vector<std::string>{"Own look", "Barnabas", "Fisherman", "Guard"} &&
                              fs->choiceHeadings.size() == 2 && fs->choiceHeadings[0].before == 1 &&
                              fs->choiceHeadings[0].text == "Named characters" && fs->choiceHeadings[1].before == 2 &&
                              fs->choiceHeadings[1].text == "Townsfolk" && fs->value == 3;
            Check(fsOk, (std::string("[Skins]: 4 names (; comment and a line without = left out), 2 headings, Min 1: 3 = Fisherman") + again).c_str());
        }
    }
    Mod* gm = nullptr;
    for (Mod& m : mods)
        if (m.name == "Group Test") gm = &m;
    Check(gm && gm->problems.empty(), "Group Test loaded, no problems");
    if (gm) {
        std::vector<const Item*> groups;
        for (const Page& p : gm->pages)
            for (const Item& it : p.items)
                if (it.kind == Item::Group) groups.push_back(&it);
        Check(groups.size() == 3 && groups[0]->label == "Cloth" && groups[0]->open && groups[0]->help == "Cloth help" &&
                  groups[1]->label == "More" && !groups[1]->open && groups[2]->label.empty(), "groups: Cloth open, More folded, an end");
        const Item* shirt = Find(*gm, "C", "Shirt", Item::Setting);
        Check(shirt && shirt->palette && !shirt->beside && shirt->value == 2 && shirt->choices.size() == 4 && shirt->choices[2] == "Red, full" &&
                  shirt->choiceColors == std::vector<int>{kNoColor, 0xD9A9A9, 0xD94F4F, kNoColor}, "Palette: names, colours, a broken colour left out");
        const Item* bright = Find(*gm, "C", "Bright", Item::Setting);
        const Item* plain = Find(*gm, "C", "Plain", Item::Setting);
        Check(bright && bright->beside && bright->value == 1, "Beside read");
        Check(plain && !plain->palette && plain->choiceColors.empty(), "a list without colours has none");
    }
    Mod* bm = nullptr;
    for (Mod& m : mods)
        if (m.name == "Button Test") bm = &m;
    Check(bm != nullptr, "Button Test loaded");
    if (bm) {
        const Item* load = Find(*bm, "P", "Load", Item::Button);
        const Item* del = Find(*bm, "P", "Delete", Item::Button);
        const Item* alone = Find(*bm, "P", "Alone", Item::Button);
        const Item* next = Find(*bm, "P", "Next", Item::Button);
        const Item* own = Find(*bm, "P", "Own", Item::Button);
        Check(load && load->beside && load->confirm == "Load it?", "a button with Beside=1 and Confirm= after a setting");
        Check(del && del->beside && del->label == "Delete it", "a second Beside=1 button after it");
        Check(bm->problems.size() == 1 && bm->problems[0].find("[Button: P/Alone] Beside=1") != std::string::npos,
              "one problem: the Beside=1 button under a heading");
        Check(alone && !alone->beside, "...it gets its own line");
        Check(next && next->beside, "a Beside=1 button after that one stands beside it");
        Check(own && !own->beside, "a button without Beside=1 is on its own line");
    }
    std::printf("%s\n", g_fail ? "SOME CHECKS FAILED" : "ALL PASSED");
    return g_fail ? 1 : 0;
}
