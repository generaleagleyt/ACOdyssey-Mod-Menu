#include "keys.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace keys {
namespace {

// Named keys besides letters, digits, F1-F24 and Num0-Num9 (the first name of a key is the one written).
// The same names as Survival Mode's ini, so a mod's existing key names keep working.
struct NamedKey {
    const char* name;
    int vk;
};
const NamedKey kNamedKeys[] = {
    {"Up", VK_UP},         {"Down", VK_DOWN},         {"Left", VK_LEFT},       {"Right", VK_RIGHT},
    {"Insert", VK_INSERT}, {"Ins", VK_INSERT},        {"Delete", VK_DELETE},   {"Del", VK_DELETE},
    {"Home", VK_HOME},     {"End", VK_END},           {"PageUp", VK_PRIOR},    {"PageDown", VK_NEXT},
    {"Tab", VK_TAB},       {"Enter", VK_RETURN},      {"Backspace", VK_BACK},  {"Space", VK_SPACE},
    {"Shift", VK_SHIFT},   {"Ctrl", VK_CONTROL},      {"Alt", VK_MENU},
    {"LButton", VK_LBUTTON}, {"LeftMouse", VK_LBUTTON}, {"RButton", VK_RBUTTON}, {"RightMouse", VK_RBUTTON},
    {"MButton", VK_MBUTTON}, {"MiddleMouse", VK_MBUTTON}, {"Mouse4", VK_XBUTTON1}, {"Mouse5", VK_XBUTTON2},
    // The number pad's other keys (Character Editor's key is NumMinus); then other spellings players or mods use.
    {"NumMinus", VK_SUBTRACT}, {"NumPlus", VK_ADD}, {"NumMultiply", VK_MULTIPLY}, {"NumDivide", VK_DIVIDE},
    {"NumDecimal", VK_DECIMAL}, {"Num-", VK_SUBTRACT}, {"Num+", VK_ADD}, {"Num*", VK_MULTIPLY}, {"Num/", VK_DIVIDE},
    {"Num.", VK_DECIMAL}, {"NumpadMinus", VK_SUBTRACT}, {"NumpadPlus", VK_ADD}, {"Numpad-", VK_SUBTRACT}, {"Numpad+", VK_ADD},
};

}  // namespace

int Parse(const std::string& raw) {
    std::string s;
    for (char c : raw)
        if (c != ' ' && c != '\t') s += static_cast<char>(toupper(static_cast<unsigned char>(c)));
    if (s.empty()) return 0;
    for (const NamedKey& k : kNamedKeys)
        if (_stricmp(s.c_str(), k.name) == 0) return k.vk;
    if (s.size() == 4 && s.rfind("NUM", 0) == 0 && s[3] >= '0' && s[3] <= '9') return VK_NUMPAD0 + (s[3] - '0');
    if (s.size() == 1 && ((s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= '0' && s[0] <= '9'))) return s[0];
    if (s.size() >= 2 && s[0] == 'F') {
        const int n = std::atoi(s.c_str() + 1);
        if (n >= 1 && n <= 24) return VK_F1 + n - 1;
    }
    if (s.rfind("0X", 0) == 0) {
        const int v = static_cast<int>(std::strtol(s.c_str() + 2, nullptr, 16));
        if (v > 0 && v < 256) return v;
    }
    return 0;
}

std::string Name(int vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, static_cast<char>(vk));
    if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return "Num" + std::to_string(vk - VK_NUMPAD0);
    for (const NamedKey& k : kNamedKeys)
        if (k.vk == vk) return k.name;
    char hex[8];
    std::snprintf(hex, sizeof hex, "0x%02X", vk);
    return hex;
}

}  // namespace keys
