#include "ui.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

#include <Xinput.h>

#include "PadButtons.h"
#include "menuevents.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "input.h"
#include "log.h"
#include "menufile.h"
#include "overlay.h"
#include "padblock.h"

namespace ui {
namespace {

using menufile::Item;
using menufile::Type;

// ---- Tuning: colours (RRGGBB, like the game's menus), layout and texts ----
constexpr unsigned kPanelColor = 0x1A262B;      // window background
constexpr float kPanelAlpha = 0.97f;
constexpr unsigned kFrameColor = 0x2B383A;      // input boxes, the game's empty-bar colour
constexpr unsigned kFrameHoverColor = 0x34474E;
constexpr unsigned kBorderColor = 0x34474E;
constexpr unsigned kOuterColor = 0x2F4148;      // the MODS button's outer frame
constexpr unsigned kGoldColor = 0xC9A55A;       // hover borders, checkmarks, slider grabs, selected page
constexpr unsigned kTitleColor = 0xD9CBA8;      // titles and labels
constexpr unsigned kTextColor = 0xD9CBA8;
constexpr unsigned kDimColor = 0xA89F8C;        // notes, help
constexpr unsigned kModNameColor = 0x8C8471;    // a mod's name above its pages
constexpr unsigned kSelectedColor = 0x2F4148;   // the selected page's background
constexpr float kPageListWidthEm = 11.0f;       // the page list's width, in text heights
constexpr float kPageIndentEm = 0.6f;           // pages under their mod's name
constexpr float kLabelShare = 0.56f;            // the setting names' share of the page width
constexpr float kButtonTitleScale = 1.05f;      // MODS text height, as a share of the button height x 0.5
constexpr float kRoundingEm = 0.0f;             // square corners, like the game
constexpr float kWriteEverySec = 0.15f;         // while a slider is dragged, its value is saved this often
constexpr float kMessageSec = 3.5f;             // the "open a game menu first" message
constexpr float kMessageY = 0.12f;              // ...its height on the screen (share)
constexpr int kMaxMenusOpen = 8;                // counts above this are treated as stuck
constexpr float kPointerRefHeight = 1080.0f;    // PointerSpeed 1 = one pixel per mouse step at this screen height
constexpr float kFramePadXEm = 0.45f;           // space inside input boxes and buttons (text heights)
constexpr float kFramePadYEm = 0.22f;
constexpr float kItemSpacingXEm = 0.6f;         // space between things
constexpr float kItemSpacingYEm = 0.42f;
constexpr float kTooltipWidthEm = 28.0f;        // long help texts wrap at this width (text heights)
constexpr float kFineDragShare = 0.1f;          // holding Shift while dragging a number: this share of the speed
constexpr float kImGuiWheelStepEm = 5.0f;       // ImGui scrolls this many text heights per wheel notch (imgui.cpp)
constexpr int kTypingStartFrames = 10;          // the typing box gives up if it hasn't got the keyboard after this many frames
constexpr int kTypeFallbackFrames = 2;          // a key press with no Windows message after this many frames is typed by the menu
constexpr int kNumberTypeMax = 40;              // characters in a number's typing box
constexpr float kButtonMessageSec = 5.0f;       // a [Button]'s answer stays this long
constexpr unsigned kProblemColor = 0xD9826B;    // a [Button] that failed: its answer's colour
constexpr unsigned kOffPageColor = 0x8C8471;    // a page whose feature is switched off, in the page list
constexpr float kSwitchGapEm = 0.25f;           // space under a page's switch, above the line

constexpr const char* kTitleFmt = "MODS  \xE2\x80\xBA  %s%s%s###modmenu";
constexpr const char* kButtonText = "MODS";
constexpr const char* kRestartMark = " *";
constexpr const char* kRestartNote = "* takes effect after you restart the game";
constexpr const char* kRestartHelp = "Takes effect after you restart the game.";
constexpr const char* kSavedLive = "Changes take effect at once and are saved to %s.";
constexpr const char* kSavedRestart = "Changes are saved to %s and take effect when the game is restarted.";
constexpr const char* kSavedNotRunning = "%s is not running: changes are saved to %s and used when it runs.";
constexpr const char* kDefaultsButton = "Restore defaults on this page";
constexpr const char* kCloseButton = "Close";
constexpr const char* kPressKey = "press a key...";
constexpr const char* kPressPad = "press a pad button...";
constexpr const char* kPadHelp = "Click, then press a button on the gamepad. Esc cancels; Delete sets it to None.";
constexpr const char* kNoMods = "No mods to show. Mods add themselves with a file in plugins\\ModMenu\\.";
constexpr const char* kMsgOpenFromMenu = "Open the Esc menu or the map first, then press %s for the mod settings";
constexpr const char* kMsgLoadFirst = "Load a save first: the mod settings open from the Esc menu or the map";
constexpr const char* kMsgLoading = "The mod settings open once the loading screen is over";
constexpr const char* kEditViewButton = "Editing view";
constexpr const char* kEditViewHelp = "A low window at the bottom of the screen with only this page, so you can watch the game while you change it.";
constexpr const char* kFullViewButton = "Full view";
constexpr const char* kFullViewHelp = "Back to the full window with every mod and page.";
constexpr const char* kPickMod = "Pick a mod on the left to see its settings.";
constexpr float kArrowEm = 0.32f;               // size of the open/closed arrow before a mod's name (font sizes)
constexpr const char* kRowHeader = "";
constexpr const char* kTypeHelp = "Double-click to type a value (Enter keeps it, Esc cancels). Hold Shift while dragging for fine steps.";
constexpr const char* kRequiresFmt = "This page has no effect while \"%s\" is off.";
constexpr const char* kYes = "Yes";
constexpr const char* kNo = "No";

// Keys the key-binding buttons won't take (clicking uses them; Esc cancels).
constexpr int kNotBindable[] = {VK_LBUTTON, VK_RBUTTON, VK_ESCAPE, VK_LSHIFT, VK_RSHIFT, VK_LCONTROL, VK_RCONTROL, VK_LMENU, VK_RMENU};

std::wstring g_menuFolder, g_pluginsDir;
std::vector<menufile::Mod> g_mods;
size_t g_mod = 0, g_page = 0;
constexpr size_t kNone = static_cast<size_t>(-1);
size_t g_expanded = kNone;   // the mod whose pages are listed (one at a time; none at first)
bool g_picked = false;       // a page has been chosen (until then the right side says "pick a mod")
bool g_inGame = false;       // a save has been loaded since the game started / the player left to the title
bool g_open = false;
bool g_playMode = false;     // open during play (no game menu): own pointer; mouse movement and pad kept from the game
bool g_editView = false;     // the editing view: one page in a low window (kept for the session)
bool g_placeWindow = false;  // put the window at its view's place on the next frame
bool g_loading = false;      // a loading screen is on (until control is back)
bool g_loadingEndKnown = true;  // the "control is back" event is watched (else a loading screen never blocks)
float g_ptrX = 0.0f, g_ptrY = 0.0f;  // the menu's pointer during play (window pixels)
POINT g_osPtrAtPlay{-1, -1};  // where the Windows pointer was when play mode began (it is followed once it moves)
bool g_followOsPtr = false;   // no raw mouse movement, but the Windows pointer moves: follow it
Item* g_binding = nullptr;   // waiting for a key for this setting
bool g_bindingArmed = false; // ...after the click that started it was released
bool g_keyWas[256] = {};
unsigned g_padWas = 0;       // gamepad buttons held last frame (while waiting for a pad button)
int g_menusOpen = 0;         // game menus open (map, inventory...)
int g_escPages = 0;          // Esc menu pages alive
std::string g_message;
ULONGLONG g_messageUntil = 0;
ULONGLONG g_lastWrite = 0;
int (*g_testKey)(int) = nullptr;
int (*g_testPage)() = nullptr;  // the stand-in game picks the page to show (pictures of every page)
int (*g_testView)() = nullptr;  // the stand-in game picks the view (1 = editing view, 2 = full view, 0 = leave it)
unsigned (*g_testPad)() = nullptr;  // the stand-in game's gamepad
float g_dragK = 1.0f;        // this frame's drag speed (DragSpeed, slower while Shift is held)

// The menu's own typing box (ImGui's double-click-to-type loses the keyboard at once in the game): one value at a
// time, named by the address of what is typed (a setting, or a table cell's value).
struct Typing {
    const void* owner = nullptr;
    char buf[menufile::kTextMaxLimit + 1] = {};
    int waited = 0;      // frames without the keyboard
    bool focus = false;  // ask for the keyboard on the next draw
    bool had = false;    // the box has had the keyboard
} g_type;

// Typing during play: if the game gets no Windows messages for typed keys, the menu types them from the keyboard
// state itself (checked per press: a press with no message after kTypeFallbackFrames is typed by the menu).
struct RawTyping {
    bool wmChars = false, wmKeys = false;  // typed characters / editing keys did arrive as messages (then never type them)
    bool logged = false;
    bool was[256] = {};
    unsigned pendingFrame[256] = {};       // frame of a press not yet decided (0 = none)
    unsigned pendingMsgs[256] = {};        // the message count at that press
    bool injectedDown[256] = {};
    unsigned frame = 0;
} g_raw;

// [Button]s: the one waiting for "Yes", and the last answer shown next to its button.
const Item* g_confirm = nullptr;
const Item* g_answerFor = nullptr;
std::string g_answer;
bool g_answerOk = true;
ULONGLONG g_answerUntil = 0;

// ModMenu_Refresh: mods whose values are read again on the next frame ("" = all). Any thread may add.
std::mutex g_refreshLock;
std::vector<std::string> g_refresh;

ImVec4 Col(unsigned rgb, float a = 1.0f) {
    return ImVec4(((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, a);
}
ImU32 U32(unsigned rgb, float a = 1.0f) { return ImGui::ColorConvertFloat4ToU32(Col(rgb, a)); }

bool Down(int vk, bool focused) {
    if (g_testKey) return g_testKey(vk) != 0;
    if (!focused) return false;
    // During play the raw input the game reads counts too, in case the game hides keys and clicks from Windows.
    return (GetAsyncKeyState(vk) & 0x8000) != 0 || (g_open && g_playMode && input::RawDown(vk));
}

bool Pressed(int vk, bool focused) {
    if (vk <= 0 || vk > 255) return false;
    const bool d = Down(vk, focused);
    const bool p = d && !g_keyWas[vk];
    g_keyWas[vk] = d;
    return p;
}

// Buttons held on any connected gamepad (button bits as in PadButtons.h). Only called while waiting for one.
unsigned PadNow() {
    if (g_testPad) return g_testPad();
    using GetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
    static GetStateFn fn = [] {
        for (const wchar_t* dll : {L"xinput9_1_0.dll", L"xinput1_4.dll", L"xinput1_3.dll"})
            if (HMODULE m = GetModuleHandleW(dll))
                if (FARPROC f = GetProcAddress(m, "XInputGetState")) return reinterpret_cast<GetStateFn>(f);
        HMODULE m = LoadLibraryW(L"xinput1_4.dll");
        return m ? reinterpret_cast<GetStateFn>(GetProcAddress(m, "XInputGetState")) : nullptr;
    }();
    unsigned all = 0;
    padblock::RawScope raw;  // the real pad, not the idle one the game is shown during play
    for (DWORD user = 0; fn && user < 4; ++user) {
        XINPUT_STATE s{};
        if (fn(user, &s) == ERROR_SUCCESS) all |= padbuttons::Bits(s.Gamepad.wButtons, s.Gamepad.bLeftTrigger, s.Gamepad.bRightTrigger);
    }
    return all;
}

void FlushAll() {
    for (menufile::Mod& m : g_mods) menufile::WriteDirty(m);
    g_lastWrite = GetTickCount64();
}

void Load() {
    g_type.owner = nullptr;  // the old items are gone
    g_confirm = g_answerFor = nullptr;
    g_mods = menufile::LoadAll(g_menuFolder, g_pluginsDir);
    for (const menufile::Mod& m : g_mods) {
        size_t n = 0;
        for (const menufile::Page& p : m.pages) n += p.items.size();
        LOG("menu: %s %s: %zu page(s), %zu row(s), saved to %ls%s", m.name.c_str(), m.version.c_str(), m.pages.size(), n, m.ini.c_str(),
            m.plugin.empty() ? "" : m.pluginRunning ? (m.live ? " (plugin running, changes at once)" : " (plugin running)") : " (plugin NOT running)");
        for (const std::string& p : m.problems) LOG("menu:   %ls %s", m.file.c_str(), p.c_str());
    }
    if (g_mod >= g_mods.size()) g_mod = 0, g_page = 0, g_picked = false;
    if (g_expanded != kNone && g_expanded >= g_mods.size()) g_expanded = kNone;
    if (!g_mods.empty() && g_page >= g_mods[g_mod].pages.size()) g_page = 0;
}

// What the game is kept from, for the menu's state: over a game menu, key and button presses; during play, also
// mouse movement (the camera) and the gamepad, and the menu draws its own pointer.
void ApplyInput(const OwnConfig& cfg) {
    const bool play = g_open && g_playMode;
    overlay::SetMenuInput(g_open, cfg.drawCursor || play);
    input::SetCapture(g_open, play);
    padblock::SetBlocked(play);
    overlay::SetPointer(play, g_ptrX, g_ptrY);
}

void SetOpen(bool open, const OwnConfig& cfg, bool play = false) {
    if (open == g_open) return;
    g_open = open;
    g_binding = nullptr;
    if (open) {
        Load();
        g_playMode = play;
        g_placeWindow = true;
    } else {
        g_type.owner = nullptr;
        g_confirm = nullptr;
        FlushAll();
        long dx, dy;
        const bool moved = input::TakeMovement(dx, dy);
        if (g_playMode) LOG("menu: mouse movement %s while open in play", moved ? "was kept from the game" : "never arrived through raw input");
    }
    ApplyInput(cfg);
    LOG("menu: %s%s", open ? "opened" : "closed", open && play ? " during play" : "");
}

// A help box under the pointer; long texts wrap (else they run off the screen).
void Tip(const char* text, const char* more = nullptr) {
    if (!ImGui::BeginTooltip()) return;
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * kTooltipWidthEm);
    if (text && *text) ImGui::TextUnformatted(text);
    if (more && *more) ImGui::TextUnformatted(more);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}

void Help(const char* help, bool restart) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled)) return;
    if ((help && *help) || restart) Tip(help, restart ? kRestartHelp : nullptr);
}

// A name in a table's first column: wraps inside its column instead of running under the control beside it.
void Name(const char* text, const char* mark = "") {
    ImGui::AlignTextToFramePadding();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::Text("%s%s", text, mark);
    ImGui::PopTextWrapPos();
}

void StartTyping(const void* owner, const std::string& text) {
    g_type = Typing{};
    g_type.owner = owner;
    std::snprintf(g_type.buf, sizeof g_type.buf, "%s", text.c_str());
    g_type.focus = true;
}

enum class TypeState { NotTyping, Typing, Done };

// The typing box for `owner`, if it is being typed: asks for the keyboard (not through a click, which is what
// fails in the game), and ends on Enter, Esc (ImGui puts the old text back), a click elsewhere or Tab. Done = `out`
// holds the final text.
TypeState TypingBox(const void* owner, bool numbers, int maxLength, std::string& out) {
    if (g_type.owner != owner) return TypeState::NotTyping;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (g_type.focus) {
        ImGui::SetKeyboardFocusHere();
        g_type.focus = false;
    }
    const size_t size = std::min(sizeof g_type.buf, static_cast<size_t>(std::max(1, maxLength)) + 1);
    ImGui::InputText("##type", g_type.buf, size, ImGuiInputTextFlags_AutoSelectAll | (numbers ? ImGuiInputTextFlags_CharsScientific : 0));
    const bool active = ImGui::IsItemActive();
    bool done = false;
    if (active) {
        g_type.had = true;
    } else if (g_type.had) {
        done = true;
    } else if (++g_type.waited > kTypingStartFrames) {
        LOG("menu: the typing box did not get the keyboard within %d frames", kTypingStartFrames);
        done = true;
    }
    if (!done) return TypeState::Typing;
    out = g_type.buf;
    g_type.owner = nullptr;
    return TypeState::Done;
}

// Typed text -> a number within the range (a comma counts as the decimal point). False = not a number, or no change.
bool ApplyTyped(std::string t, double& v, bool whole, bool ranged, double lo, double hi) {
    std::replace(t.begin(), t.end(), ',', '.');
    char* end = nullptr;
    double d = std::strtod(t.c_str(), &end);
    if (end == t.c_str() || !std::isfinite(d)) return false;
    if (whole) d = std::round(d);
    if (ranged) d = std::clamp(d, lo, hi);
    if (d == v) return false;
    v = d;
    return true;
}

// A number: drag it, or double-click it to type a value. Returns true when the value changed.
bool NumberBox(const char* id, double& v, bool whole, float speed, bool ranged, double lo, double hi, const char* fmt) {
    std::string typed;
    switch (TypingBox(&v, true, kNumberTypeMax, typed)) {
        case TypeState::Typing: return false;
        case TypeState::Done: return ApplyTyped(typed, v, whole, ranged, lo, hi);
        default: break;
    }
    // NoInput: ImGui's own double-click-to-type is off (it is the part that fails in the game).
    const ImGuiSliderFlags f = ImGuiSliderFlags_NoSpeedTweaks | ImGuiSliderFlags_NoInput | (ranged ? ImGuiSliderFlags_AlwaysClamp : 0);
    bool changed = false;
    if (whole) {
        int x = static_cast<int>(std::llround(v));
        if (ImGui::DragInt(id, &x, speed, ranged ? static_cast<int>(lo) : 0, ranged ? static_cast<int>(hi) : 0, fmt, f)) v = x, changed = true;
    } else {
        float x = static_cast<float>(v);
        if (ImGui::DragFloat(id, &x, speed, ranged ? static_cast<float>(lo) : 0.0f, ranged ? static_cast<float>(hi) : 0.0f, fmt, f))
            v = x, changed = true;
    }
    // The second click of a double-click activates the box again: that is the moment to start typing.
    if (ImGui::IsItemActivated() && ImGui::GetIO().MouseClickedCount[ImGuiMouseButton_Left] >= 2) {
        char text[64];
        if (whole) std::snprintf(text, sizeof text, "%lld", std::llround(v));
        else std::snprintf(text, sizeof text, "%.6g", static_cast<double>(static_cast<float>(v)));
        StartTyping(&v, text);
    }
    return changed;
}

// A line of text: looks like a box; a click starts typing. Returns true when the text changed.
bool TextBox(Item& s) {
    std::string typed;
    const TypeState st = TypingBox(&s, false, s.maxLength, typed);
    if (st == TypeState::Typing) return false;
    if (st == TypeState::Done) {
        const std::string clean = menufile::CleanText(typed, s.maxLength);
        if (clean == s.text) return false;
        s.text = clean;
        return true;
    }
    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_FrameBgHovered));
    const bool click = ImGui::Button("##text", ImVec2(-FLT_MIN, 0));
    ImGui::PopStyleColor(2);
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->PushClipRect(a, b, true);
    dl->AddText(ImVec2(a.x + ImGui::GetStyle().FramePadding.x, a.y + ImGui::GetStyle().FramePadding.y), ImGui::GetColorU32(ImGuiCol_Text),
                s.text.c_str());
    dl->PopClipRect();
    if (click) StartTyping(&s, s.text);
    return false;
}

// A whole-number setting with Choices: a drop-down list of names (the first name is the value Min, or 0).
void ChoiceControl(Item& s) {
    const double first = s.hasRange ? s.min : 0.0;
    size_t count = s.choices.size();
    if (s.hasRange && s.max >= s.min) count = std::min(count, static_cast<size_t>(s.max - s.min) + 1);
    const long long at = std::llround(s.value - first);
    char number[32];
    std::snprintf(number, sizeof number, "%lld", std::llround(s.value));
    const char* preview = at >= 0 && static_cast<size_t>(at) < count ? s.choices[static_cast<size_t>(at)].c_str() : number;
    if (ImGui::BeginCombo("##v", preview, ImGuiComboFlags_HeightLarge)) {
        for (size_t i = 0; i < count; ++i) {
            const bool sel = static_cast<long long>(i) == at;
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::Selectable(s.choices[i].c_str(), sel)) s.value = first + static_cast<double>(i), s.dirty = true;
            if (sel) ImGui::SetItemDefaultFocus();
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
}

const char* Fmt(const std::string& f, const char* fallback) { return f.empty() ? fallback : f.c_str(); }

// The control for one setting, filling its cell.
void Control(Item& s, bool focused) {
    ImGui::PushID(&s);
    ImGui::SetNextItemWidth(-FLT_MIN);
    const float lo = static_cast<float>(s.min), hi = static_cast<float>(s.max);
    switch (s.type) {
        case Type::Bool: {
            bool b = s.value != 0;
            if (ImGui::Checkbox("##v", &b)) s.value = b ? 1 : 0, s.dirty = true;
            break;
        }
        case Type::Number: {
            const float speed = (s.step > 0 ? s.step : s.hasRange ? (hi - lo) / 1000.0f : 0.01f) * g_dragK;
            if (NumberBox("##v", s.value, false, speed, s.hasRange, s.min, s.max, Fmt(s.format, "%.2f"))) s.dirty = true;
            if (s.help.empty() && g_type.owner != &s.value && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) Tip(kTypeHelp);
            break;
        }
        case Type::Whole: {
            if (!s.choices.empty()) {
                ChoiceControl(s);
                break;
            }
            const float speed = (s.step > 0 ? s.step : s.hasRange ? std::max(0.1f, (hi - lo) / 2000.0f) : 0.2f) * g_dragK;
            if (NumberBox("##v", s.value, true, speed, s.hasRange, s.min, s.max, Fmt(s.format, "%d"))) s.dirty = true;
            if (s.help.empty() && g_type.owner != &s.value && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) Tip(kTypeHelp);
            break;
        }
        case Type::Text: {
            if (TextBox(s)) s.dirty = true;
            break;
        }
        case Type::Color: {
            const unsigned v = static_cast<unsigned>(s.value);
            float c[3] = {((v >> 16) & 0xFF) / 255.0f, ((v >> 8) & 0xFF) / 255.0f, (v & 0xFF) / 255.0f};
            if (ImGui::ColorEdit3("##v", c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {
                auto b = [](float f) { return static_cast<unsigned>(std::clamp(f, 0.0f, 1.0f) * 255.0f + 0.5f); };
                s.value = static_cast<double>(b(c[0]) << 16 | b(c[1]) << 8 | b(c[2]));
                s.dirty = true;
            }
            break;
        }
        case Type::Key: {
            const bool waiting = g_binding == &s;
            const std::string name = waiting ? kPressKey : menufile::KeyName(static_cast<int>(s.value));
            if (ImGui::Button(name.c_str(), ImVec2(-FLT_MIN, 0)) && !waiting) {
                g_binding = &s;
                g_bindingArmed = false;
            }
            if (waiting) {
                // Wait until the click is released, then take the next key pressed (Esc cancels).
                if (!g_bindingArmed) {
                    g_bindingArmed = !Down(VK_LBUTTON, focused);
                    for (int vk = 1; vk < 256; ++vk) g_keyWas[vk] = Down(vk, focused);
                } else {
                    for (int vk = 1; vk < 256; ++vk) {
                        const bool was = g_keyWas[vk];
                        if (!Pressed(vk, focused) || was) continue;
                        if (vk == VK_ESCAPE) {
                            g_binding = nullptr;
                            break;
                        }
                        if (std::find(std::begin(kNotBindable), std::end(kNotBindable), vk) != std::end(kNotBindable)) continue;
                        s.value = vk;
                        s.dirty = true;
                        g_binding = nullptr;
                        break;
                    }
                }
            }
            break;
        }
        case Type::Pad: {
            const bool waiting = g_binding == &s;
            const std::string name = waiting ? kPressPad : padbuttons::Name(static_cast<unsigned>(s.value));
            if (ImGui::Button(name.c_str(), ImVec2(-FLT_MIN, 0)) && !waiting) {
                g_binding = &s;
                g_bindingArmed = false;
            }
            if (waiting) {
                // Wait until the click is released and no pad button is held, then take the next pad button.
                const unsigned pad = PadNow();
                if (!g_bindingArmed) {
                    g_bindingArmed = !Down(VK_LBUTTON, focused) && pad == 0;
                    for (int vk = 1; vk < 256; ++vk) g_keyWas[vk] = Down(vk, focused);
                } else {
                    const unsigned fresh = pad & ~g_padWas;
                    const bool esc = Pressed(VK_ESCAPE, focused);
                    const bool clear = Pressed(VK_DELETE, focused) | Pressed(VK_BACK, focused);
                    if (esc) {
                        g_binding = nullptr;
                    } else if (clear || fresh) {
                        s.value = clear ? 0 : (fresh & (~fresh + 1));  // the lowest new button
                        s.dirty = true;
                        g_binding = nullptr;
                    }
                }
                g_padWas = pad;
            }
            if (s.help.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) Tip(kPadHelp);
            break;
        }
        default:
            ImGui::TextDisabled("%s", s.text.c_str());
            break;
    }
    Help(s.help.c_str(), s.restart);
    ImGui::PopID();
}

// A table: one row per ini line; the row's name, then one control per visible column.
void DrawTable(Item& t) {
    if (!t.label.empty()) {
        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Text, Col(kGoldColor));
        ImGui::TextUnformatted(t.label.c_str());
        ImGui::PopStyleColor();
        Help(t.help.c_str(), t.restart);
    }
    std::vector<size_t> shown;
    for (size_t c = 0; c < t.columns.size(); ++c)
        if (t.columns[c].type != Type::Keep && t.columns[c].type != Type::Unknown) shown.push_back(c);
    if (shown.empty() || t.rows.empty()) {
        if (t.rows.empty()) ImGui::TextDisabled("(no lines in [%s])", t.section.c_str());
        return;
    }
    ImGui::PushID(&t);
    if (ImGui::BeginTable("tbl", static_cast<int>(shown.size()) + 1, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn(kRowHeader, ImGuiTableColumnFlags_WidthStretch, 1.4f);
        for (size_t c : shown) ImGui::TableSetupColumn(t.columns[c].label.c_str(), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
        for (int i = 0; i <= static_cast<int>(shown.size()); ++i) {
            ImGui::TableSetColumnIndex(i);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", i == 0 ? kRowHeader : t.columns[shown[i - 1]].label.c_str());
            ImGui::PopTextWrapPos();
            if (i > 0) Help(t.columns[shown[i - 1]].help.c_str(), false);
        }
        for (menufile::Row& r : t.rows) {
            ImGui::PushID(&r);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            Name(r.name.c_str());
            for (size_t i = 0; i < shown.size(); ++i) {
                const menufile::Column& col = t.columns[shown[i]];
                double& v = r.value[shown[i]];
                ImGui::TableSetColumnIndex(static_cast<int>(i) + 1);
                ImGui::PushID(static_cast<int>(i));
                ImGui::SetNextItemWidth(-FLT_MIN);
                const float lo = static_cast<float>(col.min), hi = static_cast<float>(col.max);
                const bool ranged = col.max > col.min;
                if (col.type == Type::Flag) {
                    bool b = v != 0;
                    if (ImGui::Checkbox("##f", &b)) v = b ? 1 : 0, r.dirty = true;
                } else if (col.type == Type::Whole) {
                    if (NumberBox("##w", v, true, (col.step > 0 ? col.step : 0.2f) * g_dragK, ranged, col.min, col.max, Fmt(col.format, "%d")))
                        r.dirty = true;
                } else {
                    if (NumberBox("##n", v, false, (col.step > 0 ? col.step : ranged ? (hi - lo) / 1000.0f : 0.01f) * g_dragK, ranged,
                                  col.min, col.max, Fmt(col.format, "%.2f")))
                        r.dirty = true;
                }
                Help(col.help.c_str(), t.restart);
                ImGui::PopID();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::PopID();
}

// A [Button]: runs the mod's ModMenu_ButtonPressed (after "Yes" if it has Confirm=), then shows its answer beside it.
void DrawButtonItem(menufile::Mod& mod, Item& it, float px) {
    ImGui::PushID(&it);
    bool run = false;
    if (ImGui::Button(it.label.c_str())) {
        if (it.confirm.empty()) {
            run = true;
        } else {
            g_confirm = &it;
            ImGui::OpenPopup("##confirm");
        }
    }
    Help(it.help.c_str(), false);
    if (g_answerFor == &it && GetTickCount64() < g_answerUntil && !g_answer.empty()) {
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, Col(g_answerOk ? kGoldColor : kProblemColor));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(g_answer.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
    if (g_confirm == &it && ImGui::BeginPopupModal("##confirm", nullptr,
                                                   ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::PushTextWrapPos(px * kTooltipWidthEm);
        ImGui::TextUnformatted(it.confirm.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        const float w = std::max(ImGui::CalcTextSize(kYes).x, ImGui::CalcTextSize(kNo).x) + px * 2.0f;
        if (ImGui::Button(kYes, ImVec2(w, 0))) run = true, g_confirm = nullptr, ImGui::CloseCurrentPopup();
        ImGui::SameLine();
        if (ImGui::Button(kNo, ImVec2(w, 0))) g_confirm = nullptr, ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (run) {
        g_type.owner = nullptr;  // the values are read again: a value being typed may move
        std::string answer;
        g_answerOk = menufile::PressButton(mod, it, answer);
        g_answer = answer;
        g_answerFor = &it;
        g_answerUntil = GetTickCount64() + static_cast<ULONGLONG>(kButtonMessageSec * 1000);
    }
    ImGui::PopID();
}

// ---- Page switches (Switch= / Requires= in the menu file) ----
bool IsRef(const Item& it, const menufile::SettingRef& r) {
    return it.kind == Item::Setting && !r.key.empty() && _stricmp(it.section.c_str(), r.section.c_str()) == 0 &&
           _stricmp(it.key.c_str(), r.key.c_str()) == 0;
}

// The page's own switch (nullptr = none).
Item* SwitchOf(menufile::Page& pg) {
    for (Item& it : pg.items)
        if (IsRef(it, pg.switchRef)) return &it;
    return nullptr;
}

// The first of the page's Requires= settings that is off (nullptr = all on, or none).
const Item* RequiredOff(const menufile::Mod& m, const menufile::Page& pg) {
    for (const menufile::SettingRef& r : pg.needs)
        if (const Item* it = menufile::FindSetting(m, r); it && it->value == 0) return it;
    return nullptr;
}

// The page's feature is on: its switch and everything it requires.
bool PageOn(const menufile::Mod& m, menufile::Page& pg) {
    const Item* sw = SwitchOf(pg);
    return !RequiredOff(m, pg) && (!sw || sw->value != 0);
}

// A name in the mod/page list: wraps onto more lines instead of being cut off at the list's edge. `indent` = room
// left of the text (for the open/closed arrow). Returns true when clicked.
bool ListEntry(const char* text, bool selected, float indent, unsigned color) {
    const float wrap = std::max(1.0f, ImGui::GetContentRegionAvail().x - indent);
    const ImVec2 size = ImGui::CalcTextSize(text, nullptr, false, wrap);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::PushID(text);
    const bool clicked = ImGui::Selectable("##entry", selected, ImGuiSelectableFlags_None, ImVec2(0, size.y));
    ImGui::PopID();
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(at.x + indent, at.y), U32(color), text, nullptr, wrap);
    return clicked;
}

void PushStyle(float px) {
    ImGui::PushFont(nullptr, px);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, kRoundingEm * px);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, kRoundingEm * px);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px * 0.9f, px * 0.7f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px * kFramePadXEm, px * kFramePadYEm));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(px * kItemSpacingXEm, px * kItemSpacingYEm));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, px * 0.6f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, Col(kPanelColor, kPanelAlpha));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Col(kPanelColor, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, Col(kPanelColor, 0.98f));
    ImGui::PushStyleColor(ImGuiCol_Border, Col(kBorderColor));
    ImGui::PushStyleColor(ImGuiCol_TitleBg, Col(kOuterColor));
    ImGui::PushStyleColor(ImGuiCol_TitleBgActive, Col(kOuterColor));
    ImGui::PushStyleColor(ImGuiCol_Text, Col(kTextColor));
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, Col(kDimColor));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Col(kFrameColor));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, Col(kFrameHoverColor));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, Col(kFrameHoverColor));
    ImGui::PushStyleColor(ImGuiCol_CheckMark, Col(kGoldColor));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, Col(kGoldColor));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, Col(kGoldColor));
    ImGui::PushStyleColor(ImGuiCol_Button, Col(kFrameColor));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Col(kFrameHoverColor));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, Col(kGoldColor, 0.6f));
    ImGui::PushStyleColor(ImGuiCol_Header, Col(kSelectedColor));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, Col(kFrameHoverColor));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, Col(kSelectedColor));
    ImGui::PushStyleColor(ImGuiCol_Separator, Col(kBorderColor));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, Col(kPanelColor, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, Col(kFrameHoverColor));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, Col(kGoldColor, 0.7f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, Col(kGoldColor));
    ImGui::PushStyleColor(ImGuiCol_NavCursor, Col(kGoldColor));
    ImGui::PushStyleColor(ImGuiCol_TableRowBg, Col(kPanelColor, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_TableRowBgAlt, Col(kFrameColor, 0.35f));
    ImGui::PushStyleColor(ImGuiCol_TableHeaderBg, Col(kOuterColor));
}

void PopStyle() {
    ImGui::PopStyleColor(29);
    ImGui::PopStyleVar(8);
    ImGui::PopFont();
}

std::string Upper(const std::string& s) {
    std::string u = s;
    for (char& c : u)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return u;
}

// The window: mods and their pages on the left, the chosen page on the right, notes and buttons at the bottom.
void DrawWindow(const OwnConfig& cfg, float W, float H, bool focused) {
    const float px = cfg.fontSize * H;
    menufile::Mod* mod = g_mods.empty() || !g_picked ? nullptr : &g_mods[g_mod];
    const bool edit = g_editView && mod && g_page < mod->pages.size();  // the editing view needs a page
    PushStyle(px);
    if (edit) ImGui::PushStyleColor(ImGuiCol_WindowBg, Col(kPanelColor, cfg.editOpacity));
    const ImGuiCond place = g_placeWindow ? ImGuiCond_Always : ImGuiCond_Appearing;
    g_placeWindow = false;
    if (edit) {
        ImGui::SetNextWindowSize(ImVec2(cfg.editWidth * W, cfg.editHeight * H), ImGuiCond_Always);
        ImGui::SetNextWindowPos(ImVec2(cfg.editX * W, cfg.editY * H), place, ImVec2(0.5f, 1.0f));
    } else {
        ImGui::SetNextWindowSize(ImVec2(cfg.width * W, cfg.height * H), ImGuiCond_Always);
        ImGui::SetNextWindowPos(ImVec2(W * 0.5f, H * 0.5f), place, ImVec2(0.5f, 0.5f));
    }
    char title[256];
    if (edit) std::snprintf(title, sizeof title, kTitleFmt, Upper(mod->name).c_str(), "  \xE2\x80\xBA  ", mod->pages[g_page].name.c_str());
    else if (mod) std::snprintf(title, sizeof title, kTitleFmt, Upper(mod->name).c_str(), mod->version.empty() ? "" : "  ", mod->version.c_str());
    else std::snprintf(title, sizeof title, "%s###modmenu", kButtonText);
    bool open = true;
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin(title, &open, flags)) {
        const float footer = ImGui::GetFrameHeightWithSpacing() + (edit ? 0.0f : ImGui::GetTextLineHeightWithSpacing() * 1.2f);
        // Mods and their pages (not in the editing view).
        if (!edit) ImGui::BeginChild("pages", ImVec2(px * kPageListWidthEm, -footer), ImGuiChildFlags_Borders);
        for (size_t mi = 0; !edit && mi < g_mods.size(); ++mi) {
            ImGui::PushID(static_cast<int>(mi));
            if (mi > 0) ImGui::Spacing();
            // The mod's name: click to show its pages (and hide the others'), click again to hide them.
            const bool expanded = g_expanded == mi;
            if (ListEntry(Upper(g_mods[mi].name).c_str(), false, ImGui::CalcTextSize("    ").x, kModNameColor)) {
                if (expanded) {
                    g_expanded = kNone;
                } else {
                    g_expanded = mi;
                    if (!(g_picked && g_mod == mi)) g_mod = mi, g_page = 0, g_picked = !g_mods[mi].pages.empty();
                    g_binding = nullptr;
                }
            }
            {
                const ImVec2 r0 = ImGui::GetItemRectMin();
                const float a = px * kArrowEm, cx = r0.x + px * 0.45f, cy = r0.y + ImGui::GetTextLineHeight() * 0.5f;  // by the first line
                ImDrawList* dl = ImGui::GetWindowDrawList();
                if (expanded) dl->AddTriangleFilled(ImVec2(cx - a, cy - a * 0.5f), ImVec2(cx + a, cy - a * 0.5f), ImVec2(cx, cy + a * 0.6f), U32(kGoldColor));
                else dl->AddTriangleFilled(ImVec2(cx - a * 0.5f, cy - a), ImVec2(cx + a * 0.6f, cy), ImVec2(cx - a * 0.5f, cy + a), U32(kModNameColor));
            }
            if (!expanded) {
                ImGui::PopID();
                continue;
            }
            ImGui::Indent(px * kPageIndentEm);
            for (size_t pi = 0; pi < g_mods[mi].pages.size(); ++pi) {
                ImGui::PushID(static_cast<int>(pi));
                const bool sel = g_picked && mi == g_mod && pi == g_page;
                const unsigned color = sel ? kGoldColor : PageOn(g_mods[mi], g_mods[mi].pages[pi]) ? kTextColor : kOffPageColor;
                if (ListEntry(g_mods[mi].pages[pi].name.c_str(), sel, 0.0f, color))
                    g_mod = mi, g_page = pi, g_picked = true, g_binding = nullptr;
                ImGui::PopID();
            }
            ImGui::Unindent(px * kPageIndentEm);
            ImGui::PopID();
        }
        if (!edit) {
            ImGui::EndChild();
            ImGui::SameLine();
        }
        // The editing view: the mod's pages as a row of buttons (wrapping onto more rows if they don't fit).
        if (edit && mod->pages.size() > 1) {
            const ImGuiStyle& st = ImGui::GetStyle();
            for (size_t pi = 0; pi < mod->pages.size(); ++pi) {
                const char* name = mod->pages[pi].name.c_str();
                const float w = ImGui::CalcTextSize(name).x + st.FramePadding.x * 2.0f;
                if (pi > 0) {
                    ImGui::SameLine();
                    if (ImGui::GetContentRegionAvail().x < w) ImGui::NewLine();
                }
                const bool sel = pi == g_page;
                const bool dim = !sel && !PageOn(*mod, mod->pages[pi]);
                if (dim) ImGui::PushStyleColor(ImGuiCol_Text, Col(kOffPageColor));
                if (sel) {
                    ImGui::PushStyleColor(ImGuiCol_Text, Col(kGoldColor));
                    ImGui::PushStyleColor(ImGuiCol_Button, Col(kSelectedColor));
                    ImGui::PushStyleColor(ImGuiCol_Border, Col(kGoldColor));
                }
                ImGui::PushID(static_cast<int>(pi));
                if (ImGui::Button(name) && !sel) g_page = pi, g_binding = nullptr;
                ImGui::PopID();
                if (sel) ImGui::PopStyleColor(3);
                if (dim) ImGui::PopStyleColor();
            }
        }
        // The page (each page keeps its own scroll position).
        char childName[48];
        std::snprintf(childName, sizeof childName, "settings_%zu_%zu", g_mod, g_page);
        ImGui::BeginChild(childName, ImVec2(0, -footer), ImGuiChildFlags_Borders);
        menufile::Page* page = mod && g_page < mod->pages.size() ? &mod->pages[g_page] : nullptr;
        bool anyRestart = false;
        if (!page) {
            ImGui::TextDisabled("%s", g_mods.empty() ? kNoMods : kPickMod);
        } else {
            if (!edit) {  // (the editing view has the page's name in its title)
                ImGui::PushStyleColor(ImGuiCol_Text, Col(kGoldColor));
                ImGui::TextUnformatted(page->name.c_str());
                ImGui::PopStyleColor();
                ImGui::Separator();
            }
            // Requires=: the whole page greyed out while a setting it needs is off (said at the top).
            const Item* needed = RequiredOff(*mod, *page);
            if (needed) {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextDisabled(kRequiresFmt, needed->label.c_str());
                ImGui::PopTextWrapPos();
                ImGui::BeginDisabled();
            }
            // Switch=: the page's on/off setting first, under a line; while it is off the rest is greyed out.
            Item* sw = SwitchOf(*page);
            if (sw && ImGui::BeginTable("switch", 2, ImGuiTableFlags_SizingStretchProp)) {
                anyRestart |= sw->restart;
                ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, kLabelShare);
                ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 1.0f - kLabelShare);
                ImGui::PushID(sw);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::PushStyleColor(ImGuiCol_Text, Col(kGoldColor));
                Name(sw->label.c_str(), sw->restart ? kRestartMark : "");
                ImGui::PopStyleColor();
                Help(sw->help.c_str(), sw->restart);
                ImGui::TableSetColumnIndex(1);
                Control(*sw, focused);
                ImGui::PopID();
                ImGui::EndTable();
                ImGui::Dummy(ImVec2(0, px * kSwitchGapEm));
                ImGui::Separator();
            }
            const bool switchedOff = sw && sw->value == 0;
            bool inRows = false;
            auto endRows = [&inRows] {
                if (inRows) ImGui::EndTable();
                inRows = false;
            };
            for (Item& it : page->items) {
                if (&it == sw) continue;
                anyRestart |= it.restart;
                const bool grey = switchedOff && !it.independent && it.kind != Item::Heading && it.kind != Item::Note;
                if (it.kind == Item::Setting) {
                    if (!inRows && ImGui::BeginTable("rows", 2, ImGuiTableFlags_SizingStretchProp)) {
                        inRows = true;
                        ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, kLabelShare);
                        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 1.0f - kLabelShare);
                    }
                    if (!inRows) continue;
                    ImGui::PushID(&it);
                    ImGui::TableNextRow();
                    if (grey) ImGui::BeginDisabled();
                    ImGui::TableSetColumnIndex(0);
                    Name(it.label.c_str(), it.restart ? kRestartMark : "");
                    Help(it.help.c_str(), it.restart);
                    ImGui::TableSetColumnIndex(1);
                    Control(it, focused);
                    if (grey) ImGui::EndDisabled();
                    ImGui::PopID();
                    continue;
                }
                endRows();
                if (grey) ImGui::BeginDisabled();
                if (it.kind == Item::Table) {
                    DrawTable(it);
                } else if (it.kind == Item::Button) {
                    DrawButtonItem(*mod, it, px);
                } else if (it.kind == Item::Heading) {
                    ImGui::Spacing();
                    ImGui::PushStyleColor(ImGuiCol_Text, Col(kGoldColor));
                    ImGui::TextUnformatted(it.label.c_str());
                    ImGui::PopStyleColor();
                } else {
                    ImGui::PushTextWrapPos(0.0f);
                    ImGui::TextDisabled("%s", it.label.c_str());
                    ImGui::PopTextWrapPos();
                }
                if (grey) ImGui::EndDisabled();
            }
            endRows();
            if (needed) ImGui::EndDisabled();
        }
        if (anyRestart) ImGui::TextDisabled("%s", kRestartNote);
        ImGui::EndChild();
        // Footer.
        if (edit) {
        } else if (mod) {
            const std::string plugin = menufile::Utf8(mod->plugin);
            if (!mod->plugin.empty() && !mod->pluginRunning) ImGui::TextDisabled(kSavedNotRunning, plugin.c_str(), mod->iniName.c_str());
            else ImGui::TextDisabled(mod->live ? kSavedLive : kSavedRestart, mod->iniName.c_str());
        } else {
            ImGui::TextUnformatted("");
        }
        if (page && ImGui::Button(kDefaultsButton)) {
            int n = 0;
            for (Item& it : page->items) n += menufile::SetDefault(it);
            LOG("menu: %s > %s: %d setting(s) set to their defaults", mod->name.c_str(), page->name.c_str(), n);
        }
        ImGui::SameLine();
        const char* viewText = edit ? kFullViewButton : kEditViewButton;
        const float viewW = page ? ImGui::CalcTextSize(viewText).x + px * 2.0f : 0.0f;
        const float closeW = ImGui::CalcTextSize(kCloseButton).x + px * 2.0f;
        const float gap = ImGui::GetStyle().ItemSpacing.x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - closeW - (page ? viewW + gap : 0.0f)));
        if (page) {
            if (ImGui::Button(viewText, ImVec2(viewW, 0))) {
                g_editView = !edit;
                g_placeWindow = true;
                LOG("menu: %s", g_editView ? "editing view" : "full view");
            }
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) Tip(edit ? kFullViewHelp : kEditViewHelp);
            ImGui::SameLine();
        }
        if (ImGui::Button(kCloseButton, ImVec2(closeW, 0))) open = false;
    }
    ImGui::End();
    if (edit) ImGui::PopStyleColor();
    PopStyle();
    if (!open) SetOpen(false, cfg);
}

// The MODS button on the Esc menu, drawn like the game's tiles. True = clicked.
bool DrawButton(const OwnConfig& cfg, float W, float H, POINT m, bool clicked) {
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const float x = cfg.buttonX * W, y = cfg.buttonY * H, w = cfg.buttonWidth * W, h = cfg.buttonHeight * H;
    const bool hover = m.x >= x && m.x < x + w && m.y >= y && m.y < y + h;
    const float inset = h * 0.08f;
    dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), U32(kOuterColor, 0.9f), 0.0f, 0, 1.5f);
    dl->AddRectFilled(ImVec2(x + inset, y + inset), ImVec2(x + w - inset, y + h - inset), U32(kPanelColor, 0.92f));
    dl->AddRect(ImVec2(x + inset, y + inset), ImVec2(x + w - inset, y + h - inset), hover ? U32(kGoldColor) : U32(kBorderColor), 0.0f, 0,
                hover ? 2.0f : 1.5f);
    const float px = h * 0.5f * kButtonTitleScale;
    const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(px, FLT_MAX, 0, kButtonText);
    const ImVec2 at(x + (w - ts.x) * 0.5f, y + (h - ts.y) * 0.5f);
    dl->AddText(ImGui::GetFont(), px, ImVec2(at.x + 1, at.y + 1), IM_COL32(0, 0, 0, 200), kButtonText);
    dl->AddText(ImGui::GetFont(), px, at, hover ? U32(kGoldColor) : U32(kTitleColor), kButtonText);
    return hover && clicked;
}

void DrawMessage(const OwnConfig& cfg, float W, float H) {
    if (g_message.empty() || GetTickCount64() > g_messageUntil) return;
    const float left = (g_messageUntil - GetTickCount64()) / 1000.0f;
    const float alpha = std::min(1.0f, left / 0.5f);
    const float px = cfg.fontSize * H;
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(px, FLT_MAX, 0, g_message.c_str());
    const ImVec2 at((W - ts.x) * 0.5f, kMessageY * H);
    dl->AddRectFilled(ImVec2(at.x - px * 0.8f, at.y - px * 0.4f), ImVec2(at.x + ts.x + px * 0.8f, at.y + ts.y + px * 0.4f),
                      U32(kPanelColor, 0.85f * alpha));
    dl->AddText(ImGui::GetFont(), px, at, U32(kTitleColor, alpha), g_message.c_str());
}

// ModMenu_Refresh requests: save the player's pending changes, then read those mods' values again.
void DoRefreshes() {
    std::vector<std::string> names;
    {
        std::lock_guard<std::mutex> lock(g_refreshLock);
        names.swap(g_refresh);
    }
    if (names.empty() || !g_open) return;
    for (menufile::Mod& m : g_mods) {
        const bool want = std::any_of(names.begin(), names.end(), [&](const std::string& n) { return n.empty() || _stricmp(n.c_str(), m.name.c_str()) == 0; });
        if (!want) continue;
        g_type.owner = nullptr;  // a value being typed may move
        menufile::WriteDirty(m);
        menufile::ReadValues(m);
        LOG("menu: %s read again (its plugin asked)", m.name.c_str());
    }
}

// Characters and editing keys for the typing box, from the keyboard state, when the game gets no Windows messages
// for them during play (then ImGui would never see what the player types). Each press waits kTypeFallbackFrames for
// its message; a press that got one proves messages arrive, and from then on the menu leaves typing to them.
struct EditKey {
    int vk;
    ImGuiKey key;
};
constexpr EditKey kEditKeys[] = {{VK_BACK, ImGuiKey_Backspace}, {VK_DELETE, ImGuiKey_Delete}, {VK_LEFT, ImGuiKey_LeftArrow},
                                 {VK_RIGHT, ImGuiKey_RightArrow}, {VK_HOME, ImGuiKey_Home},    {VK_END, ImGuiKey_End},
                                 {VK_RETURN, ImGuiKey_Enter},    {VK_ESCAPE, ImGuiKey_Escape}};

ImGuiKey EditKeyOf(int vk) {
    for (const EditKey& e : kEditKeys)
        if (e.vk == vk) return e.key;
    return ImGuiKey_None;
}

bool IsCharKey(int vk) {
    return vk == VK_SPACE || (vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z') || (vk >= VK_NUMPAD0 && vk <= VK_DIVIDE) ||
           (vk >= VK_OEM_1 && vk <= VK_OEM_3) || (vk >= VK_OEM_4 && vk <= VK_OEM_8) || vk == VK_OEM_102;
}

// The character a key makes with the Shift / AltGr / Caps Lock state now, in the game window's keyboard layout.
wchar_t CharOf(int vk, bool focused, HWND hwnd) {
    BYTE ks[256] = {};
    const bool shift = Down(VK_SHIFT, focused) || Down(VK_LSHIFT, focused) || Down(VK_RSHIFT, focused);
    const bool ctrl = Down(VK_CONTROL, focused) || Down(VK_LCONTROL, focused) || Down(VK_RCONTROL, focused);
    const bool alt = Down(VK_MENU, focused) || Down(VK_LMENU, focused) || Down(VK_RMENU, focused);
    if (ctrl && !alt) return 0;  // Ctrl+key: a shortcut, not a character
    if (shift) ks[VK_SHIFT] = ks[VK_LSHIFT] = 0x80;
    if (ctrl) ks[VK_CONTROL] = ks[VK_LCONTROL] = 0x80;
    if (alt) ks[VK_MENU] = ks[VK_RMENU] = 0x80;
    ks[VK_CAPITAL] = static_cast<BYTE>(GetKeyState(VK_CAPITAL) & 1);
    ks[vk] = 0x80;
    wchar_t out[8] = {};
    const HKL layout = GetKeyboardLayout(GetWindowThreadProcessId(hwnd, nullptr));
    const int n = ToUnicodeEx(static_cast<UINT>(vk), MapVirtualKeyExW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC, layout), ks, out, 8,
                              0x4 /* don't change the keyboard state */, layout);
    return n == 1 && out[0] >= 0x20 ? out[0] : 0;
}

void RawTypingFrame(bool typing, bool focused, HWND hwnd) {
    ImGuiIO& io = ImGui::GetIO();
    ++g_raw.frame;
    auto release = [&](int vk) {
        if (!g_raw.injectedDown[vk]) return;
        io.AddKeyEvent(EditKeyOf(vk), false);
        g_raw.injectedDown[vk] = false;
    };
    auto type = [&](int vk, bool down) {  // the menu types this press itself
        if (!g_raw.logged) {
            g_raw.logged = true;
            LOG("menu: typed keys don't reach the menu as Windows messages; it reads them from the keyboard");
        }
        if (const ImGuiKey k = EditKeyOf(vk); k != ImGuiKey_None) {
            io.AddKeyEvent(k, true);
            g_raw.injectedDown[vk] = true;
            if (!down) release(vk);
        } else if (const wchar_t c = CharOf(vk, focused, hwnd)) {
            io.AddInputCharacterUTF16(c);
        }
    };
    auto decide = [&](int vk, bool down) {  // a pending press: did its message come?
        const bool edit = EditKeyOf(vk) != ImGuiKey_None;
        const unsigned now = edit ? overlay::KeyMessages() : overlay::CharMessages();
        g_raw.pendingFrame[vk] = 0;
        if (now != g_raw.pendingMsgs[vk]) {
            if (!(edit ? g_raw.wmKeys : g_raw.wmChars)) LOG("menu: typed %s arrive as Windows messages", edit ? "editing keys" : "characters");
            (edit ? g_raw.wmKeys : g_raw.wmChars) = true;
            return;
        }
        type(vk, down);
    };
    for (int vk = 1; vk < 256; ++vk) {
        const bool edit = EditKeyOf(vk) != ImGuiKey_None;
        if (!edit && !IsCharKey(vk)) continue;
        const bool d = typing && Down(vk, focused);
        const bool was = g_raw.was[vk];
        g_raw.was[vk] = d;
        if (!typing) {
            g_raw.pendingFrame[vk] = 0;
            release(vk);
            continue;
        }
        if (edit ? g_raw.wmKeys : g_raw.wmChars) {
            release(vk);
            continue;
        }
        if (d && !was) {
            g_raw.pendingFrame[vk] = g_raw.frame;
            g_raw.pendingMsgs[vk] = edit ? overlay::KeyMessages() : overlay::CharMessages();
        } else if (!d && was) {
            if (g_raw.pendingFrame[vk]) decide(vk, false);  // a tap shorter than the wait
            else release(vk);
        } else if (d && g_raw.pendingFrame[vk] && g_raw.frame - g_raw.pendingFrame[vk] >= static_cast<unsigned>(kTypeFallbackFrames)) {
            decide(vk, true);
        }
    }
}

void TrackGameMenus() {
    for (const gameevents::Event& e : gameevents::Poll()) {
        switch (e.kind) {
            case gameevents::MainMenuEntered:
            case gameevents::MenuEnter: g_menusOpen = std::min(g_menusOpen + 1, kMaxMenusOpen); break;
            case gameevents::MainMenuExited:
            case gameevents::MenuExit: g_menusOpen = std::max(g_menusOpen - 1, 0); break;
            case gameevents::EscPageOpened: g_escPages = std::min(g_escPages + 1, kMaxMenusOpen); break;
            case gameevents::EscPageClosed: g_escPages = std::max(g_escPages - 1, 0); break;
            case gameevents::LoadingStarted:  // no menu survives a loading screen; a save is being loaded
                g_menusOpen = g_escPages = 0;
                g_inGame = true;
                g_loading = g_loadingEndKnown;
                break;
            case gameevents::ControlBack: g_loading = false; break;
            case gameevents::ReturnToTitle:  // back to the title: its menus are not the game's
                g_menusOpen = g_escPages = 0;
                g_inGame = false;
                g_loading = false;
                break;
            default: break;
        }
        LOG("game: %s (by exe+0x%llX): %d menu(s), %d Esc page(s) open%s", gameevents::Name(e.kind),
            static_cast<unsigned long long>(e.caller), g_menusOpen, g_escPages, g_inGame ? "" : " (title screen: no MODS button)");
    }
}

}  // namespace

void Init(const std::wstring& menuFolder, const std::wstring& pluginsDir) {
    g_menuFolder = menuFolder;
    g_pluginsDir = pluginsDir;
    HMODULE exe = GetModuleHandleW(nullptr);
    g_testKey = reinterpret_cast<int (*)(int)>(GetProcAddress(exe, "SurvivalTest_KeyDown"));
    g_testPage = reinterpret_cast<int (*)()>(GetProcAddress(exe, "SurvivalTest_MenuPage"));
    g_testPad = reinterpret_cast<unsigned (*)()>(GetProcAddress(exe, "SurvivalTest_PadButtons"));
    g_testView = reinterpret_cast<int (*)()>(GetProcAddress(exe, "SurvivalTest_MenuView"));
    Load();  // logs what is there at start
}

void SetLoadingEndKnown(bool known) {
    g_loadingEndKnown = known;
    if (!known) LOG("menu: the end of loading screens can't be seen; the menu may open on a loading screen");
}

bool IsOpen() { return g_open; }

void RequestRefresh(const char* modName) {
    std::lock_guard<std::mutex> lock(g_refreshLock);
    if (g_refresh.size() < 64) g_refresh.emplace_back(modName ? modName : "");
}

void Frame(OwnConfig& cfg, HWND hwnd) {
    TrackGameMenus();
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const float W = static_cast<float>(rc.right - rc.left), H = static_cast<float>(rc.bottom - rc.top);
    if (W < 16 || H < 16) return;
    const bool focused = g_testKey || GetForegroundWindow() == hwnd;
    // Only in a loaded game: the title screen's menus (from launch until a save loads) don't count.
    const bool gameMenu = g_inGame && (g_menusOpen > 0 || g_escPages > 0);

    // Mouse in window pixels and a new left click (read here, not through ImGui, so the button works when closed).
    POINT mouse{-1, -1};
    if (focused && GetCursorPos(&mouse)) ScreenToClient(hwnd, &mouse);
    static bool lWas = false;
    const bool lDown = Down(VK_LBUTTON, focused);
    const bool clicked = lDown && !lWas;
    lWas = lDown;

    // During play (outside the game's menus): a save is loaded and no loading screen is on.
    const bool canPlay = cfg.inPlay && g_inGame && !g_loading;
    // While a number is being typed in, End and Esc belong to the typing (Esc cancels it), not to the menu.
    const bool typing = g_open && ImGui::GetIO().WantTextInput;
    RawTypingFrame(typing, focused, hwnd);
    const bool key =cfg.enabled && !g_binding && Pressed(cfg.key, focused) && !typing;
    DrawMessage(cfg, W, H);
    if (!cfg.enabled || (!gameMenu && !canPlay)) {
        SetOpen(false, cfg);
        if (key) {
            char msg[160];
            if (!g_inGame) std::snprintf(msg, sizeof msg, "%s", kMsgLoadFirst);
            else if (cfg.inPlay) std::snprintf(msg, sizeof msg, "%s", kMsgLoading);
            else std::snprintf(msg, sizeof msg, kMsgOpenFromMenu, menufile::KeyName(cfg.key).c_str());
            g_message = msg;
            g_messageUntil = GetTickCount64() + static_cast<ULONGLONG>(kMessageSec * 1000);
        }
        return;
    }
    g_messageUntil = 0;
    const bool play = !gameMenu;
    // The pointer starts in the middle when play mode begins.
    auto centrePointer = [&] {
        g_ptrX = W * 0.5f, g_ptrY = H * 0.5f;
        g_osPtrAtPlay = mouse;
        g_followOsPtr = false;
    };
    if (key) {
        if (!g_open && play) centrePointer();
        SetOpen(!g_open, cfg, play);
    }
    if (g_open && play != g_playMode) {  // a game menu opened or closed under the menu
        g_playMode = play;
        if (play) centrePointer();
        ApplyInput(cfg);
        LOG("menu: now %s", play ? "during play" : "over a game menu");
    }
    if (!g_open) {
        if (g_escPages > 0 && cfg.button && DrawButton(cfg, W, H, mouse, clicked)) SetOpen(true, cfg);
        return;
    }
    if (!g_binding && Pressed(VK_ESCAPE, focused) && !typing) {  // while waiting for a key, Esc cancels that instead
        SetOpen(false, cfg);
        return;
    }

    // The menu's input: ImGui reads the pointer itself; buttons and wheel come from here (the game doesn't get them).
    ImGuiIO& io = ImGui::GetIO();
    if (g_playMode) {
        // The game holds the Windows pointer in the middle during play: the menu's pointer follows the mouse's
        // movement (kept from the game), or the Windows pointer if no movement comes through raw input.
        long dx = 0, dy = 0;
        if (input::TakeMovement(dx, dy)) {
            const float k = cfg.pointerSpeed * H / kPointerRefHeight;
            g_ptrX = std::clamp(g_ptrX + dx * k, 0.0f, W - 1.0f);
            g_ptrY = std::clamp(g_ptrY + dy * k, 0.0f, H - 1.0f);
        } else if (!g_testKey && mouse.x >= 0 && (g_followOsPtr || mouse.x != g_osPtrAtPlay.x || mouse.y != g_osPtrAtPlay.y)) {
            // (not in the stand-in game: there the Windows pointer is the real desk's and would make the pictures random)
            g_followOsPtr = true;
            g_ptrX = static_cast<float>(mouse.x), g_ptrY = static_cast<float>(mouse.y);
        }
        overlay::SetPointer(true, g_ptrX, g_ptrY);
        io.AddMousePosEvent(g_ptrX, g_ptrY);
    } else if (mouse.x >= 0) {
        io.AddMousePosEvent(static_cast<float>(mouse.x), static_cast<float>(mouse.y));
    }
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, lDown);
    io.AddMouseButtonEvent(ImGuiMouseButton_Right, Down(VK_RBUTTON, focused));
    // The wheel: ScrollSpeed rows per notch (ImGui itself scrolls kImGuiWheelStepEm text heights).
    if (const float wheel = input::TakeWheel(); wheel != 0.0f) {
        const bool editNow = g_editView && g_picked && g_mod < g_mods.size() && g_page < g_mods[g_mod].pages.size();
        const float rowEm = 1.0f + 2.0f * kFramePadYEm + kItemSpacingYEm;  // one setting row, in text heights
        io.AddMouseWheelEvent(0.0f, wheel * (editNow ? cfg.editScrollRows : cfg.scrollRows) * rowEm / kImGuiWheelStepEm);
    }
    g_dragK = cfg.dragSpeed * (Down(VK_SHIFT, focused) ? kFineDragShare : 1.0f);

    // For game tests: what ended typing a value in (a click, Enter, Esc, Tab) and whether typed characters arrive,
    // plus ImGui's own record of which widget held the mouse and keys and which window took focus, around it.
    static bool wasTyping = false;
    static unsigned why = 0;
    static int chars = 0;
    if (typing && !wasTyping) why = 0, chars = 0, LOG("menu: typing a value in");
    ImGuiContext& gc = *ImGui::GetCurrentContext();
    gc.DebugLogFlags |= ImGuiDebugLogFlags_EventActiveId | ImGuiDebugLogFlags_EventFocus;
    if (typing || wasTyping) {
        const char* p = gc.DebugLogBuf.c_str();
        while (p && *p) {
            const char* nl = std::strchr(p, '\n');
            const int n = nl ? static_cast<int>(nl - p) : static_cast<int>(std::strlen(p));
            if (n > 0) LOG("menu:   imgui %.*s", n, p);
            p = nl ? nl + 1 : nullptr;
        }
    }
    gc.DebugLogBuf.clear();
    gc.DebugLogIndex.clear();
    if (!typing && wasTyping)
        LOG("menu: typing ended (click %d, Enter %d, Esc %d, Tab %d; %d character(s) arrived; mouse %.0f,%.0f %s; "
            "widget 0x%08X, hovered 0x%08X, focus \"%s\", under the pointer \"%s\")",
            (why & 1) != 0, (why & 2) != 0, (why & 4) != 0, (why & 8) != 0, chars, io.MousePos.x, io.MousePos.y,
            io.MouseDown[0] ? "down" : "up", gc.ActiveId, gc.HoveredId, gc.NavWindow ? gc.NavWindow->Name : "-",
            gc.HoveredWindow ? gc.HoveredWindow->Name : "-");
    wasTyping = typing;
    if (typing) {
        why |= (io.MouseClicked[0] ? 1u : 0u) | (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) ? 2u : 0u) |
               (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ? 4u : 0u) | (ImGui::IsKeyPressed(ImGuiKey_Tab, false) ? 8u : 0u);
        chars += io.InputQueueCharacters.Size;
    }

    if (g_testPage && g_testPage() > 0) {  // stand-in game: page N counted over all mods
        int n = g_testPage();
        for (size_t mi = 0; mi < g_mods.size() && n > 0; ++mi)
            for (size_t pi = 0; pi < g_mods[mi].pages.size() && n > 0; ++pi)
                if (--n == 0) g_mod = mi, g_page = pi, g_expanded = mi, g_picked = true;
    }
    if (g_testView && g_testView() > 0 && g_editView != (g_testView() == 1)) {  // stand-in game: the view
        g_editView = g_testView() == 1;
        g_placeWindow = true;
        LOG("menu: %s", g_editView ? "editing view" : "full view");
    }
    DoRefreshes();
    DrawWindow(cfg, W, H, focused);
    // Saved when nothing is being dragged, and every so often while something is (so the game follows along).
    bool dirty = false;
    for (const menufile::Mod& m : g_mods)
        for (const menufile::Page& p : m.pages)
            for (const Item& it : p.items) {
                dirty |= it.dirty;
                for (const menufile::Row& r : it.rows) dirty |= r.dirty;
            }
    if (dirty && !g_binding && (!ImGui::IsAnyItemActive() || GetTickCount64() - g_lastWrite > kWriteEverySec * 1000)) FlushAll();
}

}  // namespace ui
