#include "menufile.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>

#include "PadButtons.h"
#include "keys.h"
#include "log.h"

namespace menufile {
namespace {

constexpr wchar_t kMissing[] = L"\x1";      // GetPrivateProfileString default = "not in the file"
constexpr const char* kDefaultPage = "Settings";
constexpr size_t kSectionBuffer = 64 * 1024;  // characters read for one ini section (tables)
constexpr size_t kColorDigits = 6;           // a colour: RRGGBB
constexpr char kChoiceHeadingMark = '#';     // a Choices entry (or a line of a Choices=[Section]) starting with it is a heading

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

bool Same(const std::string& a, const char* b) { return _stricmp(a.c_str(), b) == 0; }

// "\n" in a text = a new line.
std::string Unescape(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') {
            out += '\n';
            ++i;
        } else {
            out += s[i];
        }
    }
    return out;
}

// "Name one | Name two" -> the names (a name may hold commas).
std::vector<std::string> SplitChoices(const std::string& s) {
    std::vector<std::string> out;
    size_t at = 0;
    while (at <= s.size()) {
        const size_t bar = s.find('|', at);
        const std::string part = Trim(s.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
        if (!part.empty()) out.push_back(part);
        if (bar == std::string::npos) break;
        at = bar + 1;
    }
    return out;
}

// One entry of a Choices list: a "#..." entry is a heading before the next name, anything else a name.
void AddChoice(Item& it, const std::string& entry) {
    if (!entry.empty() && entry[0] == kChoiceHeadingMark) it.choiceHeadings.push_back({it.choices.size(), Trim(entry.substr(1))});
    else it.choices.push_back(entry);  // (even "": a line "=1" has always taken a number)
}

std::vector<std::string> SplitList(const std::string& s) {
    std::vector<std::string> out;
    size_t at = 0;
    while (at <= s.size()) {
        const size_t comma = s.find(',', at);
        const std::string part = Trim(s.substr(at, comma == std::string::npos ? std::string::npos : comma - at));
        out.push_back(part);
        if (comma == std::string::npos) break;
        at = comma + 1;
    }
    return out;
}

// "Section/Key" -> the reference (empty if there is no slash).
SettingRef ParseRef(const std::string& s) {
    const size_t slash = s.find('/');
    if (slash == std::string::npos) return {};
    return {Trim(s.substr(0, slash)), Trim(s.substr(slash + 1))};
}

Type ParseType(const std::string& t) {
    if (Same(t, "Bool") || Same(t, "Checkbox") || Same(t, "OnOff")) return Type::Bool;
    if (Same(t, "Number") || Same(t, "Decimal") || Same(t, "Float")) return Type::Number;
    if (Same(t, "Whole") || Same(t, "Integer") || Same(t, "Int")) return Type::Whole;
    if (Same(t, "Color") || Same(t, "Colour")) return Type::Color;
    if (Same(t, "Key")) return Type::Key;
    if (Same(t, "Pad") || Same(t, "Gamepad") || Same(t, "Button")) return Type::Pad;
    if (Same(t, "Keep")) return Type::Keep;
    if (Same(t, "Flag")) return Type::Flag;
    if (Same(t, "Text")) return Type::Text;
    return Type::Unknown;
}

Type FromApi(int t) {
    switch (t) {
        case MODMENU_BOOL: return Type::Bool;
        case MODMENU_NUMBER: return Type::Number;
        case MODMENU_WHOLE: return Type::Whole;
        case MODMENU_COLOR: return Type::Color;
        case MODMENU_KEY: return Type::Key;
        case MODMENU_PAD: return Type::Pad;
        case MODMENU_TEXT: return Type::Text;
        default: return Type::Unknown;
    }
}

std::string ReadFileUtf8(const std::wstring& path) {
    std::string s;
    if (FILE* f = _wfopen(path.c_str(), L"rb")) {
        char buf[4096];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) s.append(buf, n);
        std::fclose(f);
    }
    if (s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xEF && static_cast<unsigned char>(s[1]) == 0xBB &&
        static_cast<unsigned char>(s[2]) == 0xBF)
        s.erase(0, 3);
    return s;
}

Page& CurrentPage(Mod& m) {
    if (m.pages.empty()) m.pages.push_back({kDefaultPage, {}});
    return m.pages.back();
}

bool SameRef(const Item& it, const SettingRef& r) {
    return it.kind == Item::Setting && _stricmp(it.section.c_str(), r.section.c_str()) == 0 && _stricmp(it.key.c_str(), r.key.c_str()) == 0;
}

// A page's Switch= must be a Bool setting on that page, and Requires= Bool settings of the mod; others are dropped
// (with a line in the log), so the page is never greyed out by a name that doesn't exist.
void CheckSwitches(Mod& m) {
    for (Page& pg : m.pages) {
        if (!pg.switchRef.key.empty()) {
            const Item* sw = nullptr;
            for (const Item& it : pg.items)
                if (SameRef(it, pg.switchRef)) sw = &it;
            if (sw && sw->type == Type::Unknown && !m.pluginRunning) {  // the plugin that gives its type isn't running
                pg.switchRef = {};
            } else if (!sw || sw->type != Type::Bool) {
                m.problems.push_back("[Page: " + pg.name + "] Switch=" + pg.switchRef.section + "/" + pg.switchRef.key +
                                     (sw ? " is not a Bool setting" : " is not a [Setting] on this page"));
                pg.switchRef = {};
            }
        }
        for (size_t i = 0; i < pg.needs.size();) {
            const Item* r = FindSetting(m, pg.needs[i]);
            if (r && r->type == Type::Bool) {
                ++i;
                continue;
            }
            if (r && r->type == Type::Unknown && !m.pluginRunning) {
                pg.needs.erase(pg.needs.begin() + i);
                continue;
            }
            m.problems.push_back("[Page: " + pg.name + "] Requires=" + pg.needs[i].section + "/" + pg.needs[i].key +
                                 (r ? " is not a Bool setting" : " is not a [Setting] of this mod"));
            pg.needs.erase(pg.needs.begin() + i);
        }
    }
}

Mod Parse(const std::wstring& path, const std::wstring& pluginsDir) {
    Mod m;
    m.file = path;
    const std::wstring base = path.substr(path.find_last_of(L"\\/") + 1);
    m.name = Utf8(base.substr(0, base.find_last_of(L'.')));
    const std::string text = ReadFileUtf8(path);
    enum Block { None, ModB, PageB, SettingB, TableB, ColumnB, TextB, ButtonB, GroupB } block = None;
    Item* item = nullptr;
    Column* column = nullptr;
    int lineNo = 0;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        line = Trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        auto problem = [&](const std::string& what) {
            char at[32];
            std::snprintf(at, sizeof at, "line %d: ", lineNo);
            m.problems.push_back(at + what);
        };
        if (line.front() == '[' && line.back() == ']') {
            const std::string inner = Trim(line.substr(1, line.size() - 2));
            const size_t colon = inner.find(':');
            const std::string kind = Trim(inner.substr(0, colon));
            const std::string name = colon == std::string::npos ? std::string() : Trim(inner.substr(colon + 1));
            item = nullptr;
            column = nullptr;
            if (Same(kind, "Mod")) {
                block = ModB;
            } else if (Same(kind, "Page")) {
                block = PageB;
                m.pages.push_back({name.empty() ? kDefaultPage : name, {}});
            } else if (Same(kind, "Setting") || Same(kind, "Button")) {
                const bool button = Same(kind, "Button");
                const size_t slash = name.find('/');
                if (slash == std::string::npos) {
                    problem("[" + kind + ": " + name + "] needs Section/Key");
                    block = None;
                    continue;
                }
                block = button ? ButtonB : SettingB;
                Item it;
                it.kind = button ? Item::Button : Item::Setting;
                it.section = Trim(name.substr(0, slash));
                it.key = Trim(name.substr(slash + 1));
                it.label = it.key;
                CurrentPage(m).items.push_back(it);
                item = &CurrentPage(m).items.back();
            } else if (Same(kind, "Table")) {
                block = TableB;
                Item it;
                it.kind = Item::Table;
                it.section = name;
                CurrentPage(m).items.push_back(it);
                item = &CurrentPage(m).items.back();
            } else if (Same(kind, "Column")) {
                Page& pg = CurrentPage(m);
                if (pg.items.empty() || pg.items.back().kind != Item::Table) {
                    problem("[Column] must follow a [Table]");
                    block = None;
                    continue;
                }
                block = ColumnB;
                item = &pg.items.back();
                item->columns.push_back({});
                column = &item->columns.back();
                column->label = name;
            } else if (Same(kind, "Heading") || Same(kind, "Note")) {
                block = TextB;
                Item it;
                it.kind = Same(kind, "Heading") ? Item::Heading : Item::Note;
                it.label = name;
                CurrentPage(m).items.push_back(it);
                item = &CurrentPage(m).items.back();
            } else if (Same(kind, "Group")) {
                block = GroupB;
                Item it;
                it.kind = Item::Group;
                it.label = name;
                CurrentPage(m).items.push_back(it);
                item = &CurrentPage(m).items.back();
            } else {
                problem("unknown block [" + inner + "]");
                block = None;
            }
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            problem("'" + line + "' is not Name=Value");
            continue;
        }
        const std::string k = Trim(line.substr(0, eq));
        const std::string v = Trim(line.substr(eq + 1));
        const double num = std::strtod(v.c_str(), nullptr);
        bool used = true;
        switch (block) {
            case ModB:
                if (Same(k, "Name")) m.name = v;
                else if (Same(k, "Version")) m.version = v;
                else if (Same(k, "Ini")) m.iniName = v;
                else if (Same(k, "Plugin")) m.plugin = Wide(v);
                else if (Same(k, "Live")) m.live = num != 0;
                else if (Same(k, "Order")) m.order = static_cast<int>(num);
                else used = false;
                break;
            case SettingB:
                if (Same(k, "Label")) item->label = Unescape(v);
                else if (Same(k, "Help")) item->help = Unescape(v);
                else if (Same(k, "Type")) item->type = ParseType(v);
                else if (Same(k, "Min")) item->min = num, item->hasRange = true;
                else if (Same(k, "Max")) item->max = num, item->hasRange = true;
                else if (Same(k, "Default")) item->def = v, item->hasDefault = true;
                else if (Same(k, "Format")) item->format = v;
                else if (Same(k, "Step")) item->step = static_cast<float>(num);
                else if (Same(k, "Restart")) item->restart = num != 0;
                else if (Same(k, "Independent")) item->independent = num != 0;
                else if (Same(k, "Palette")) item->palette = num != 0;
                else if (Same(k, "Beside")) item->beside = num != 0;
                else if (Same(k, "MaxLength")) item->maxLength = std::clamp(static_cast<int>(num), 1, kTextMaxLimit);
                else if (Same(k, "Choices")) {
                    item->choices.clear();
                    item->choiceHeadings.clear();
                    if (v.size() > 2 && v.front() == '[' && v.back() == ']') item->choicesFrom = Trim(v.substr(1, v.size() - 2));
                    else for (const std::string& e : SplitChoices(v)) AddChoice(*item, e);
                }
                else used = false;
                break;
            case TableB:
                if (Same(k, "Label")) item->label = Unescape(v);
                else if (Same(k, "Help")) item->help = Unescape(v);
                else if (_strnicmp(k.c_str(), "Default:", 8) == 0) {
                    std::string row = Trim(k.substr(8));
                    for (char& c : row) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
                    item->rowDefaults[row] = v;
                    item->hasRowDefaults = true;
                }
                else if (Same(k, "RowsFrom")) item->rowsFrom = v;
                else if (Same(k, "Skip")) item->skip = SplitList(v);
                else if (Same(k, "Restart")) item->restart = num != 0;
                else used = false;
                break;
            case ColumnB:
                if (Same(k, "Label")) column->label = Unescape(v);
                else if (Same(k, "Help")) column->help = Unescape(v);
                else if (Same(k, "Type")) column->type = ParseType(v);
                else if (Same(k, "Min")) column->min = num;
                else if (Same(k, "Max")) column->max = num;
                else if (Same(k, "Format")) column->format = v;
                else if (Same(k, "Step")) column->step = static_cast<float>(num);
                else if (Same(k, "Word")) column->word = v;
                else if (Same(k, "Empty")) column->empty = num, column->hasEmpty = true;
                else used = false;
                break;
            case TextB:
                if (Same(k, "Text")) item->label = Unescape(v);
                else used = false;
                break;
            case GroupB:
                if (Same(k, "Text")) item->label = Unescape(v);
                else if (Same(k, "Help")) item->help = Unescape(v);
                else if (Same(k, "Open")) item->open = num != 0;
                else used = false;
                break;
            case ButtonB:
                if (Same(k, "Label")) item->label = Unescape(v);
                else if (Same(k, "Help")) item->help = Unescape(v);
                else if (Same(k, "Confirm")) item->confirm = Unescape(v);
                else if (Same(k, "Beside")) item->beside = num != 0;
                else used = false;
                break;
            case PageB:
                if (Same(k, "Switch")) {
                    m.pages.back().switchRef = ParseRef(v);
                    if (m.pages.back().switchRef.key.empty()) problem("Switch=" + v + " needs Section/Key");
                } else if (Same(k, "Requires")) {
                    for (const std::string& part : SplitList(v)) {
                        const SettingRef r = ParseRef(part);
                        if (r.key.empty()) problem("Requires=" + part + " needs Section/Key");
                        else m.pages.back().needs.push_back(r);
                    }
                } else {
                    used = false;
                }
                break;
            case None:
                used = true;  // inside a block that already had a problem
                break;
        }
        if (!used) problem("'" + k + "' is not a field here");
    }
    if (m.iniName.empty()) m.problems.push_back("[Mod] has no Ini= (the file the settings are saved to)");
    const std::wstring ini = Wide(m.iniName);
    const bool absolute = ini.size() > 1 && (ini[1] == L':' || ini[0] == L'\\' || ini[0] == L'/');
    m.ini = absolute ? ini : pluginsDir + ini;
    // A Beside=1 button stands on the line of the setting or button above it: it needs one.
    for (Page& pg : m.pages)
        for (size_t i = 0; i < pg.items.size(); ++i) {
            Item& it = pg.items[i];
            if (it.kind != Item::Button || !it.beside) continue;
            const Item::Kind above = i > 0 ? pg.items[i - 1].kind : Item::Heading;
            if (above == Item::Setting || above == Item::Button) continue;
            m.problems.push_back("[Button: " + it.section + "/" + it.key + "] Beside=1: no setting or button above it on its page; it gets its own line");
            it.beside = false;
        }
    // Columns: a Flag column needs a word; a table needs at least one column.
    for (Page& pg : m.pages)
        for (Item& it : pg.items) {
            if (it.kind == Item::Table && it.columns.empty()) m.problems.push_back("[Table: " + it.section + "] has no [Column]");
            for (Column& c : it.columns) {
                if (c.type == Type::Flag && c.word.empty()) c.word = c.label;
                if (c.type == Type::Unknown) m.problems.push_back("[Column: " + c.label + "] has an unknown Type");
            }
        }
    return m;
}

// What the mod's plugin says (types, ranges, defaults, version), and whether it wants to hear about changes.
void AskPlugin(Mod& m) {
    if (m.plugin.empty()) return;
    HMODULE h = GetModuleHandleW(m.plugin.c_str());
    m.pluginRunning = h != nullptr;
    if (!h) return;
    if (auto ver = reinterpret_cast<ModMenu_ModVersionFn>(GetProcAddress(h, "ModMenu_ModVersion")))
        if (const char* v = ver(); v && *v) m.version = v;
    m.changed = reinterpret_cast<ModMenu_SettingChangedFn>(GetProcAddress(h, "ModMenu_SettingChanged"));
    if (m.changed) m.live = true;
    m.pressed = reinterpret_cast<ModMenu_ButtonPressedFn>(GetProcAddress(h, "ModMenu_ButtonPressed"));
    auto get = reinterpret_cast<ModMenu_GetSettingsFn>(GetProcAddress(h, "ModMenu_GetSettings"));
    if (!get) return;
    const ModMenuSetting* list = nullptr;
    const int n = get(&list);
    if (n <= 0 || !list) return;
    for (Page& pg : m.pages)
        for (Item& it : pg.items) {
            if (it.kind == Item::Table) {  // a table's default rows
                for (int i = 0; i < n; ++i) {
                    const ModMenuSetting& s = list[i];
                    if (s.type != MODMENU_ROW || !s.section || !s.key || !s.defaultValue || _stricmp(s.section, it.section.c_str()) != 0)
                        continue;
                    if (!it.hasRowDefaults) it.rowDefaults.clear();  // the plugin's list wins over the menu file's
                    it.hasRowDefaults = true;
                    std::string row = s.key;
                    for (char& c : row) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
                    it.rowDefaults[row] = s.defaultValue;
                }
                continue;
            }
            if (it.kind != Item::Setting) continue;
            for (int i = 0; i < n; ++i) {
                const ModMenuSetting& s = list[i];
                if (!s.section || !s.key || s.type == MODMENU_ROW || _stricmp(s.section, it.section.c_str()) != 0 ||
                    _stricmp(s.key, it.key.c_str()) != 0)
                    continue;
                if (const Type t = FromApi(s.type); t != Type::Unknown) it.type = t;
                if (s.type == MODMENU_NUMBER || s.type == MODMENU_WHOLE) {
                    it.min = s.min;
                    it.max = s.max;
                    it.hasRange = true;
                }
                if (s.defaultValue) {
                    it.def = s.defaultValue;
                    it.hasDefault = true;
                }
                break;
            }
        }
}

std::string ReadRaw(const Mod& m, const std::string& section, const std::string& key, bool* found) {
    wchar_t buf[1024];
    GetPrivateProfileStringW(Wide(section).c_str(), Wide(key).c_str(), kMissing, buf, 1024, m.ini.c_str());
    *found = std::wcscmp(buf, kMissing) != 0;
    return *found ? Trim(Utf8(buf)) : std::string();
}

// The lines of a section, in file order, as Windows gives them (trimmed; ";" comments already left out).
std::vector<std::string> SectionLines(const Mod& m, const std::string& section) {
    std::vector<wchar_t> buf(kSectionBuffer);
    const DWORD n = GetPrivateProfileSectionW(Wide(section).c_str(), buf.data(), static_cast<DWORD>(buf.size()), m.ini.c_str());
    std::vector<std::string> out;
    for (DWORD i = 0; i < n;) {
        const std::wstring line = buf.data() + i;
        i += static_cast<DWORD>(line.size()) + 1;
        if (!line.empty()) out.push_back(Trim(Utf8(line)));
    }
    return out;
}

// "key=value" lines of a section, in file order (comments starting with ; or # left out).
std::vector<std::pair<std::string, std::string>> ReadSection(const Mod& m, const std::string& section) {
    std::vector<std::pair<std::string, std::string>> out;
    for (const std::string& line : SectionLines(m, section)) {
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        out.push_back({Trim(line.substr(0, eq)), Trim(line.substr(eq + 1))});
    }
    return out;
}

// The colour of a list's line, "1, A03020" -> 0xA03020 (kNoColor = it has none).
int ChoiceColor(const std::string& value) {
    const std::vector<std::string> parts = SplitList(value);
    if (parts.size() < 2 || parts[1].size() != kColorDigits) return kNoColor;
    char* end = nullptr;
    const unsigned long v = std::strtoul(parts[1].c_str(), &end, 16);
    return end && !*end ? static_cast<int>(v) : kNoColor;
}

// A Choices=[Section] list: each line's name, and its "#" lines as headings ("# Named characters", with or without
// "=" after it). Mod Menu 1.0.x took # lines for comments, so a list with headings keeps its numbers there too.
void ReadChoices(const Mod& m, Item& it) {
    it.choices.clear();
    it.choiceHeadings.clear();
    it.choiceColors.clear();
    std::vector<int> colors;
    bool any = false;
    for (const std::string& line : SectionLines(m, it.choicesFrom)) {
        if (line.empty() || line[0] == ';') continue;
        const size_t eq = line.find('=');
        if (line[0] == kChoiceHeadingMark) AddChoice(it, Trim(line.substr(0, eq)));
        else if (eq != std::string::npos) {
            AddChoice(it, Trim(line.substr(0, eq)));
            colors.push_back(ChoiceColor(line.substr(eq + 1)));
            any |= colors.back() != kNoColor;
        }
    }
    if (any && colors.size() == it.choices.size()) it.choiceColors = colors;
}

// One setting's text -> its value (false = not a valid value of that type).
bool ParseValue(Type t, const std::string& s, double& out) {
    if (s.empty()) return false;
    char* end = nullptr;
    switch (t) {
        case Type::Bool:
        case Type::Number:
        case Type::Whole: {
            const double d = std::strtod(s.c_str(), &end);
            if (end == s.c_str()) return false;
            out = t == Type::Bool ? (d != 0 ? 1 : 0) : t == Type::Whole ? std::round(d) : d;
            return true;
        }
        case Type::Color: {
            if (s.size() != 6) return false;
            const unsigned long v = std::strtoul(s.c_str(), &end, 16);
            if (!end || *end) return false;
            out = static_cast<double>(v);
            return true;
        }
        case Type::Key: {
            const int vk = keys::Parse(s);
            out = vk;
            return vk != 0;
        }
        case Type::Pad: {  // "None" is a value too (0)
            unsigned bit = 0;
            if (!padbuttons::Parse(s, bit)) return false;
            out = bit;
            return true;
        }
        default: return false;
    }
}

std::string FormatValue(Type t, double v) {
    char buf[64];
    switch (t) {
        case Type::Bool: return v != 0 ? "1" : "0";
        case Type::Number: std::snprintf(buf, sizeof buf, "%.6g", v); return buf;
        case Type::Whole: std::snprintf(buf, sizeof buf, "%lld", static_cast<long long>(std::llround(v))); return buf;
        case Type::Color: std::snprintf(buf, sizeof buf, "%06X", static_cast<unsigned>(v) & 0xFFFFFF); return buf;
        case Type::Key: return keys::Name(static_cast<int>(v));
        case Type::Pad: return padbuttons::Name(static_cast<unsigned>(v));
        default: return {};
    }
}

void ParseRow(const Item& table, const std::string& value, bool exists, Row& r) {
    r.raw.assign(table.columns.size(), std::string());
    r.value.assign(table.columns.size(), 0.0);
    for (size_t c = 0; c < table.columns.size(); ++c)
        if (table.columns[c].hasEmpty && !exists) r.value[c] = table.columns[c].empty;
    if (!exists) return;
    size_t next = 0;  // the next column that takes a value by position (not a Flag)
    for (const std::string& tok : SplitList(value)) {
        if (tok.empty()) continue;
        bool flag = false;
        for (size_t c = 0; c < table.columns.size(); ++c)
            if (table.columns[c].type == Type::Flag && _stricmp(table.columns[c].word.c_str(), tok.c_str()) == 0) {
                r.value[c] = 1;
                flag = true;
            }
        if (flag) continue;
        while (next < table.columns.size() && table.columns[next].type == Type::Flag) ++next;
        if (next >= table.columns.size()) break;
        r.raw[next] = tok;
        r.value[next] = std::strtod(tok.c_str(), nullptr);
        ++next;
    }
}

std::string RowText(const Item& table, const Row& r, bool* remove) {
    *remove = false;
    std::string out;
    auto add = [&out](const std::string& s) { out += (out.empty() ? "" : ", ") + s; };
    for (size_t c = 0; c < table.columns.size(); ++c) {
        const Column& col = table.columns[c];
        if (col.hasEmpty && r.value[c] == col.empty) *remove = true;
        switch (col.type) {
            case Type::Keep: add(r.raw[c]); break;
            case Type::Number: add(FormatValue(Type::Number, r.value[c])); break;
            case Type::Whole: add(FormatValue(Type::Whole, r.value[c])); break;
            default: break;
        }
    }
    for (size_t c = 0; c < table.columns.size(); ++c)
        if (table.columns[c].type == Type::Flag && r.value[c] != 0) add(table.columns[c].word);
    return out;
}

void BackUpOnce(const Mod& m) {
    static std::set<std::wstring> done;
    if (!done.insert(m.ini).second) return;
    const std::wstring bak = m.ini + L".menu-backup";
    if (CopyFileW(m.ini.c_str(), bak.c_str(), FALSE)) LOG("%s: %ls copied to .menu-backup before the first change", m.name.c_str(), m.ini.c_str());
}

bool Write(const Mod& m, const std::string& section, const std::string& key, const std::string* value) {
    BackUpOnce(m);
    const bool ok = WritePrivateProfileStringW(Wide(section).c_str(), Wide(key).c_str(), value ? Wide(*value).c_str() : nullptr,
                                               m.ini.c_str()) != 0;
    LOG("%s: [%s] %s=%s %s", m.name.c_str(), section.c_str(), key.c_str(), value ? value->c_str() : "(removed)",
        ok ? "saved" : "could NOT be saved");
    if (ok && m.changed) m.changed(section.c_str(), key.c_str());
    return ok;
}

}  // namespace

std::string Utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring Wide(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string KeyName(int vk) { return keys::Name(vk); }

std::string CleanText(const std::string& s, int maxLength) {
    std::string out;
    for (const char c : s)
        if (static_cast<unsigned char>(c) >= 0x20 && c != 0x7F && c != '=' && c != '[' && c != ']' && c != ';') out += c;
    out = Trim(out);
    const size_t limit = static_cast<size_t>(std::clamp(maxLength, 1, kTextMaxLimit));
    if (out.size() > limit) {
        size_t cut = limit;
        while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) --cut;  // not inside a character
        out = Trim(out.substr(0, cut));
    }
    return out;
}

bool PressButton(Mod& m, const Item& button, std::string& message) {
    WriteDirty(m);
    message.clear();
    if (!m.pressed) {
        message = m.plugin.empty() ? "This button needs the mod's plugin (no Plugin= in its menu file)."
                  : m.pluginRunning ? Utf8(m.plugin) + " has no button handler (ModMenu_ButtonPressed)."
                                    : Utf8(m.plugin) + " is not running.";
        LOG("%s: button [%s] %s: %s", m.name.c_str(), button.section.c_str(), button.key.c_str(), message.c_str());
        return false;
    }
    char buf[256] = {};
    const int ok = m.pressed(button.section.c_str(), button.key.c_str(), buf, static_cast<int>(sizeof buf));
    buf[sizeof buf - 1] = '\0';
    message = buf;
    LOG("%s: button [%s] %s pressed: %s%s%s", m.name.c_str(), button.section.c_str(), button.key.c_str(), ok ? "done" : "FAILED",
        message.empty() ? "" : " - ", message.c_str());
    ReadValues(m);
    return ok != 0;
}

const Item* FindSetting(const Mod& m, const SettingRef& ref) {
    if (ref.key.empty()) return nullptr;
    for (const Page& pg : m.pages)
        for (const Item& it : pg.items)
            if (SameRef(it, ref)) return &it;
    return nullptr;
}

std::vector<Mod> LoadAll(const std::wstring& folder, const std::wstring& pluginsDir) {
    std::vector<Mod> mods;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((folder + L"*.ini").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            Mod m = Parse(folder + fd.cFileName, pluginsDir);
            AskPlugin(m);
            CheckSwitches(m);
            ReadValues(m);
            mods.push_back(std::move(m));
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::stable_sort(mods.begin(), mods.end(), [](const Mod& a, const Mod& b) {
        return a.order != b.order ? a.order < b.order : _stricmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    return mods;
}

void ReadValues(Mod& m) {
    for (Page& pg : m.pages)
        for (Item& it : pg.items) {
            it.dirty = false;
            if (it.kind == Item::Setting) {
                bool found = false;
                const std::string raw = ReadRaw(m, it.section, it.key, &found);
                it.text = raw;
                double v = 0;
                if (!it.choicesFrom.empty()) ReadChoices(m, it);  // the names of another section's lines (they may have changed)
                if (it.type == Type::Unknown) continue;
                if (it.type == Type::Text) {
                    it.text = CleanText(found ? raw : it.hasDefault ? it.def : std::string(), it.maxLength);
                    continue;
                }
                if (!(found && ParseValue(it.type, raw, v)) && !(it.hasDefault && ParseValue(it.type, it.def, v))) v = 0;
                if (it.hasRange && (it.type == Type::Number || it.type == Type::Whole)) v = std::clamp(v, it.min, it.max);
                it.value = v;
            } else if (it.kind == Item::Table) {
                const auto lines = ReadSection(m, it.section);
                std::map<std::string, std::string> byName;
                std::vector<std::string> names;
                for (const auto& [k, v] : lines) {
                    if (std::any_of(it.skip.begin(), it.skip.end(), [&](const std::string& s) { return _stricmp(s.c_str(), k.c_str()) == 0; }))
                        continue;
                    std::string lower = k;
                    for (char& c : lower) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
                    byName[lower] = v;
                    names.push_back(k);
                }
                if (!it.rowsFrom.empty()) {
                    names.clear();
                    for (const auto& [k, v] : ReadSection(m, it.rowsFrom)) names.push_back(k);
                }
                it.rows.clear();
                for (const std::string& name : names) {
                    std::string lower = name;
                    for (char& c : lower) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
                    const auto f = byName.find(lower);
                    Row r;
                    r.name = name;
                    ParseRow(it, f == byName.end() ? std::string() : f->second, f != byName.end(), r);
                    it.rows.push_back(std::move(r));
                }
            }
        }
}

int WriteDirty(Mod& m) {
    int n = 0;
    for (Page& pg : m.pages)
        for (Item& it : pg.items) {
            if (it.kind == Item::Setting && it.dirty) {
                it.dirty = false;
                const std::string v = it.type == Type::Text ? CleanText(it.text, it.maxLength) : FormatValue(it.type, it.value);
                n += Write(m, it.section, it.key, &v);
            } else if (it.kind == Item::Table) {
                for (Row& r : it.rows) {
                    if (!r.dirty) continue;
                    r.dirty = false;
                    bool remove = false;
                    const std::string v = RowText(it, r, &remove);
                    n += Write(m, it.section, r.name, remove ? nullptr : &v);
                }
            }
        }
    return n;
}

int SetDefault(Item& it) {
    if (it.kind == Item::Table) {
        if (!it.hasRowDefaults) return 0;
        bool hasEmpty = false;
        for (const Column& c : it.columns) hasEmpty |= c.hasEmpty;
        int n = 0;
        for (Row& r : it.rows) {
            std::string lower = r.name;
            for (char& c : lower) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
            const auto d = it.rowDefaults.find(lower);
            if (d == it.rowDefaults.end() && !hasEmpty) continue;  // a row the player added: no default to go back to
            Row def;
            ParseRow(it, d == it.rowDefaults.end() ? std::string() : d->second, d != it.rowDefaults.end(), def);
            ++n;
            if (def.value != r.value || (d != it.rowDefaults.end() && def.raw != r.raw)) {
                for (size_t c = 0; c < it.columns.size(); ++c)
                    if (it.columns[c].type == Type::Keep && def.raw[c].empty()) def.raw[c] = r.raw[c];  // keep an ID
                r.value = def.value;
                r.raw = def.raw;
                r.dirty = true;
            }
        }
        return n;
    }
    if (it.kind != Item::Setting || !it.hasDefault) return 0;
    if (it.type == Type::Text) {
        const std::string d = CleanText(it.def, it.maxLength);
        if (d != it.text) it.text = d, it.dirty = true;
        return 1;
    }
    double v = 0;
    if (!ParseValue(it.type, it.def, v)) return 0;
    if (v != it.value) {
        it.value = v;
        it.dirty = true;
    }
    return 1;
}

}  // namespace menufile
