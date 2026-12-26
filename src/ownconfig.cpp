#include "ownconfig.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

#include "keys.h"
#include "log.h"

namespace ownconfig {
namespace {

// One definition per setting: the ini file, its defaults and what the menu is told all come from here.
struct Entry {
    const char* section;
    const char* key;
    int type;
    double min, max;
    const char* def;         // default, as written in the ini
    const char* comment;     // written above it in a new ModMenu.ini
    bool OwnConfig::*b = nullptr;
    float OwnConfig::*f = nullptr;
    int OwnConfig::*i = nullptr;
};
const Entry kEntries[] = {
    {"Menu", "Enabled", MODMENU_BOOL, 0, 1, "1", "0 = the Mod Menu does nothing", &OwnConfig::enabled},
    {"Menu", "Key", MODMENU_KEY, 0, 0, "End", "opens / closes the menu: while you play, or while the Esc menu, the map or the inventory is open",
     nullptr, nullptr, &OwnConfig::key},
    {"Menu", "InPlay", MODMENU_BOOL, 0, 1, "1",
     "1 = the key also opens the menu while you play. The game keeps running behind it but gets no keys, mouse or gamepad "
     "until you close it; 0 = only over the Esc menu, the map or the inventory",
     &OwnConfig::inPlay},
    {"Menu", "PointerSpeed", MODMENU_NUMBER, 0.1, 5, "1", "how fast the menu's mouse pointer moves while you play (1 = normal)",
     nullptr, &OwnConfig::pointerSpeed},
    {"Menu", "DragSpeed", MODMENU_NUMBER, 0.05, 2, "0.5",
     "how fast a number changes as you drag it with the mouse (1 = fast, lower = finer). Hold Shift while dragging for "
     "even finer steps",
     nullptr, &OwnConfig::dragSpeed},
    {"Menu", "ScrollSpeed", MODMENU_NUMBER, 0.2, 10, "2.5", "how many rows the mouse wheel scrolls per notch", nullptr,
     &OwnConfig::scrollRows},
    {"Menu", "Width", MODMENU_NUMBER, 0.2, 1, "0.5", "the window's size, as shares of the screen", nullptr, &OwnConfig::width},
    {"Menu", "Height", MODMENU_NUMBER, 0.2, 1, "0.72", nullptr, nullptr, &OwnConfig::height},
    {"Menu", "FontSize", MODMENU_NUMBER, 0.008, 0.06, "0.02", "text height, as a share of the screen height", nullptr,
     &OwnConfig::fontSize},
    {"Menu", "DrawCursor", MODMENU_BOOL, 0, 1, "0", "1 = the menu draws its own mouse pointer (if the game's doesn't show)",
     &OwnConfig::drawCursor},
    {"Button", "Enabled", MODMENU_BOOL, 0, 1, "1", "1 = a MODS button on the Esc menu opens the menu", &OwnConfig::button},
    {"Button", "X", MODMENU_NUMBER, 0, 1, "0.84", "the button's top-left corner and size, as shares of the screen", nullptr,
     &OwnConfig::buttonX},
    {"Button", "Y", MODMENU_NUMBER, 0, 1, "0.05", nullptr, nullptr, &OwnConfig::buttonY},
    {"Button", "Width", MODMENU_NUMBER, 0.02, 1, "0.12", nullptr, nullptr, &OwnConfig::buttonWidth},
    {"Button", "Height", MODMENU_NUMBER, 0.01, 1, "0.045", nullptr, nullptr, &OwnConfig::buttonHeight},
    {"EditView", "Width", MODMENU_NUMBER, 0.2, 1, "0.62",
     "the editing view (the Editing view button): one page in a low window, so the middle of the screen stays free. "
     "Its size, as shares of the screen (the Top button's window has the same size)",
     nullptr, &OwnConfig::editWidth},
    {"EditView", "Height", MODMENU_NUMBER, 0.1, 1, "0.3", nullptr, nullptr, &OwnConfig::editHeight},
    {"EditView", "X", MODMENU_NUMBER, 0, 1, "0.5", "where the middle of its bottom edge sits, as shares of the screen", nullptr,
     &OwnConfig::editX},
    {"EditView", "Y", MODMENU_NUMBER, 0, 1, "0.985", nullptr, nullptr, &OwnConfig::editY},
    {"EditView", "Opacity", MODMENU_NUMBER, 0.2, 1, "0.85", "its background: 1 = solid, lower = see-through", nullptr,
     &OwnConfig::editOpacity},
    {"EditView", "ScrollSpeed", MODMENU_NUMBER, 0.2, 10, "1", "how many rows the mouse wheel scrolls per notch there", nullptr,
     &OwnConfig::editScrollRows},
};
constexpr const char* kFontComment =
    "; a font in C:\\Windows\\Fonts (e.g. segoeuib.ttf, georgiab.ttf) or a full path; read when the game starts";
constexpr const char* kHeader =
    "; ACO Mod Menu settings. Most of them can also be changed in the menu itself (Esc menu > MODS > Mod Menu).\r\n";

std::wstring g_path;

std::wstring W(const char* s) {
    std::wstring w;
    for (; *s; ++s) w += static_cast<wchar_t>(static_cast<unsigned char>(*s));
    return w;
}

std::string Raw(const char* section, const char* key) {
    wchar_t buf[256];
    GetPrivateProfileStringW(W(section).c_str(), W(key).c_str(), L"\x1", buf, 256, g_path.c_str());
    std::string s;
    for (const wchar_t* p = buf; *p; ++p) s += static_cast<char>(*p < 128 ? *p : '?');
    return s;
}

void Read(const Entry& e, OwnConfig& c) {
    std::string v = Raw(e.section, e.key);
    if (v == "\x1") v = e.def;  // not in the file
    const double num = std::strtod(v.c_str(), nullptr);
    switch (e.type) {
        case MODMENU_BOOL: c.*e.b = num != 0; break;
        case MODMENU_NUMBER: {
            char* end = nullptr;
            const double d = std::strtod(v.c_str(), &end);
            const bool ok = end != v.c_str() && d >= e.min && d <= e.max;
            if (!ok) LOG("config: [%s] %s='%s' is invalid or out of range; using %s", e.section, e.key, v.c_str(), e.def);
            c.*e.f = static_cast<float>(ok ? d : std::strtod(e.def, nullptr));
            break;
        }
        case MODMENU_KEY: {
            const int vk = keys::Parse(v);
            if (!vk) LOG("config: [%s] %s='%s' is not a key name; using %s", e.section, e.key, v.c_str(), e.def);
            c.*e.i = vk ? vk : keys::Parse(e.def);
            break;
        }
        default: break;
    }
}

void WriteDefaults() {
    std::string text = kHeader;
    const char* section = "";
    for (const Entry& e : kEntries) {
        if (std::strcmp(section, e.section) != 0) {
            section = e.section;
            text += std::string("\r\n[") + section + "]\r\n";
            if (std::strcmp(section, "Menu") == 0) text += std::string(kFontComment) + "\r\nFont=segoeuib.ttf\r\n";
        }
        if (e.comment) text += std::string("; ") + e.comment + "\r\n";
        text += std::string(e.key) + "=" + e.def + "\r\n";
    }
    if (FILE* f = _wfopen(g_path.c_str(), L"wb")) {
        std::fwrite(text.data(), 1, text.size(), f);
        std::fclose(f);
        LOG("config: wrote a new ModMenu.ini with the defaults");
    }
}

}  // namespace

OwnConfig Load(const std::wstring& path) {
    g_path = path;
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) WriteDefaults();
    OwnConfig c;
    for (const Entry& e : kEntries) {
        if (Raw(e.section, e.key) == "\x1") WritePrivateProfileStringW(W(e.section).c_str(), W(e.key).c_str(), W(e.def).c_str(), path.c_str());
        Read(e, c);
    }
    wchar_t font[MAX_PATH];
    GetPrivateProfileStringW(L"Menu", L"Font", c.font.c_str(), font, MAX_PATH, path.c_str());
    c.font = font;
    if (!c.font.empty() && c.font.find(L'\\') == std::wstring::npos && c.font.find(L'/') == std::wstring::npos) {
        wchar_t win[MAX_PATH];
        GetWindowsDirectoryW(win, MAX_PATH);
        c.font = std::wstring(win) + L"\\Fonts\\" + c.font;
    }
    return c;
}

void Reload(OwnConfig& c, const char* section, const char* key) {
    for (const Entry& e : kEntries)
        if (_stricmp(e.section, section) == 0 && _stricmp(e.key, key) == 0) Read(e, c);
}

const std::vector<ModMenuSetting>& Describe() {
    static const std::vector<ModMenuSetting> list = [] {
        std::vector<ModMenuSetting> v;
        for (const Entry& e : kEntries) v.push_back({e.section, e.key, e.type, e.min, e.max, e.def});
        return v;
    }();
    return list;
}

}  // namespace ownconfig
