#include "ui.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <map>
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
#include "zoom.h"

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
// Drop-down lists (Choices=): arrows, keys, search box, headings
constexpr int kChoiceSearchFrom = 15;           // a list with more names than this gets a search box at the top
constexpr int kChoiceListRows = 15;             // ...and shows this many rows when open, then scrolls
constexpr int kChoiceSearchMax = 60;            // characters in the search box
constexpr unsigned kChoiceHeadingColor = kGoldColor;  // headings inside a list ("#" lines)
constexpr float kStepGapEm = 0.2f;              // space between a list and its arrows (text heights)
constexpr bool kStepWraps = false;              // an arrow past the last name: stop there (false) or go on at the first (true)
constexpr float kStepRepeatDelaySec = 0.5f;     // holding an arrow (button, key or D-pad): the first repeat after this long
constexpr float kStepRepeatEverySec = 0.33f;    // ...then one step this often (0 = one step per press)
constexpr int kStepKeyPrev = VK_LEFT;           // keys that step the list under the pointer (or the last one used)
constexpr int kStepKeyNext = VK_RIGHT;
constexpr unsigned kStepPadPrev = 0x0004;       // ...gamepad buttons that do the same during play (PadButtons.h: DpadLeft)
constexpr unsigned kStepPadNext = 0x0008;       // (DpadRight)

// Colour squares (a list's names with a colour) and the palette (Palette=1: the open list as rows of squares)
constexpr float kSquareEm = 1.15f;              // a square in the palette (text heights)
constexpr float kSquareGapEm = 0.18f;
constexpr float kPreviewSquareShare = 0.62f;    // the square in the closed list's box (share of the box's height)
constexpr float kSquareLineEm = 0.12f;          // the frame of the square in use, and of the one under the pointer
constexpr unsigned kSquareEdgeColor = 0x11191D; // every square's thin edge
constexpr int kPaletteColumns = 2;              // the rows of squares stand in this many columns
constexpr int kPaletteRowSquares = 4;           // squares in a row, then the next line
constexpr float kPaletteColumnGapEm = 1.2f;
constexpr bool kPaletteStaysOpen = true;        // picking a colour leaves the palette open (watch the game, pick the next)
// Groups ([Group]: settings under a title that folds)
constexpr float kGroupIndentEm = 0.9f;          // a group's settings stand this far in
constexpr float kGroupGapEm = 0.15f;            // space above a group's title
// Two settings on one line (Beside=1): the shares of the page's width
constexpr float kPairLabelShare = 0.30f, kPairValueShare = 0.42f, kPairBesideShare = 0.28f;
// Buttons at the right end of a setting's line ([Button] with Beside=1 after a setting)
constexpr float kButtonRowLabelShare = 0.32f;   // the setting's name: this share of what the buttons leave
constexpr float kButtonRowMinControlEm = 8.0f;  // the setting's box needs at least this much room (text heights),
                                                // else the buttons go on the line under the setting
// The editing view (one page, so the game can be watched while it is changed): at the bottom (its size and place
// are in ModMenu.ini [EditView]), at the top (the same size, as far from the top edge as the bottom one is from the
// bottom edge), or as a narrow window along the left or right side:
constexpr float kSideViewWidthEm = 24.0f;       // a side view's width (text heights)...
constexpr float kSideViewMaxShare = 0.45f;      // ...but at most this share of the screen's width
constexpr float kSideViewHeight = 0.80f;        // its height (share of the screen's height)
constexpr float kSideViewMiddleY = 0.50f;       // where its middle sits, down the screen (share of the height)
constexpr float kSideViewMargin = 0.015f;       // its gap from the screen's side (share of the screen's height)
constexpr float kSideLabelShare = 0.45f;        // the setting names' share of a side view's width
constexpr float kFooterGapEm = 1.0f;            // the footer: least room between "Restore defaults" and the view buttons
constexpr float kFooterButtonPadEm = 1.0f;      // ...room on each side of a view button's or Close's text
constexpr float kModListMaxShare = 0.85f;       // the editing view's list of mods (from "MODS" in its title): at most
                                                // this share of the screen's height, then it scrolls
constexpr float kModListEdgeGap = 0.01f;        // ...and keeps this gap (share of the screen height) to the screen's edges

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
constexpr const char* kEditViewLabel = "Editing view:";  // a text before the editing view's places
constexpr const char* kEditViewHelp = "Only this page, in a smaller window, so you can watch the game while you change it.";
constexpr const char* kBottomViewButton = "Bottom";
constexpr const char* kBottomViewHelp = "The editing view: a low window at the bottom of the screen with only this page, so you can watch the game while you change it.";
constexpr const char* kTopViewButton = "Top";
constexpr const char* kTopViewHelp = "The editing view at the top of the screen: only this page, so you can watch the game while you change it.";
constexpr const char* kLeftViewButton = "Left";
constexpr const char* kLeftViewHelp = "The editing view as a narrow window along the left side of the screen.";
constexpr const char* kRightViewButton = "Right";
constexpr const char* kRightViewHelp = "The editing view as a narrow window along the right side of the screen.";
constexpr const char* kFullViewButton = "Full view";
constexpr const char* kFullViewHelp = "Back to the full window with every mod and page.";
constexpr const char* kPickMod = "Pick a mod on the left to see its settings.";
constexpr float kArrowEm = 0.32f;               // size of the open/closed arrow before a mod's name (font sizes)
constexpr const char* kRowHeader = "";
constexpr const char* kTypeHelp = "Double-click to type a value (Enter keeps it, Esc cancels). Hold Shift while dragging for fine steps. Right-click: back to its default.";
constexpr const char* kModsHelp = "Other mods and their pages";  // the editing view's title: "MODS" opens the list
constexpr const char* kRequiresFmt = "This page has no effect while \"%s\" is off.";
constexpr const char* kYes = "Yes";
constexpr const char* kNo = "No";
constexpr const char* kSearchHint = "Type to search";
constexpr const char* kNoMatches = "No names match.";
constexpr const char* kStepHelp = "The arrows step to the previous / next name. So do the Left and Right keys, for the list under the pointer (or the last one used), and the D-pad while the menu is open during play.";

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
// The view: the full window, or the editing view (one page) at one of its places. Kept for the session.
enum class View { Full, Bottom, Top, Left, Right };
View g_view = View::Full;
bool g_placeWindow = false;  // put the window at its view's place on the next frame
bool g_turning = false;      // during play: the right button is held on the game, the mouse turns the camera
unsigned g_loadings = 0;     // loading screens seen (the zoom lets go of the camera at each)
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
int (*g_testView)() = nullptr;  // the stand-in game picks the view (1 = editing view at the bottom, 2 = full view,
                                //   3 = top, 4 = left, 5 = right; 0 = leave it)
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
// state itself (checked per press: a press after which no message has come since typing began, kTypeFallbackFrames
// later, is typed by the menu). The counts are taken when typing begins, not at the press: the game's window thread
// handles a key's message before the menu's next frame even sees the key down, so a count taken at the press
// already holds that press's own message (and every character came twice).
struct RawTyping {
    bool wmChars = false, wmKeys = false;  // typed characters / editing keys did arrive as messages (then never type them)
    bool logged = false;
    bool typing = false;                   // typing a value in, last frame
    unsigned charsAtStart = 0, keysAtStart = 0;  // the message counts when typing began
    int typedByMenu = 0;                   // characters and editing keys the menu typed itself since then (for the log)
    bool was[256] = {};
    unsigned pendingFrame[256] = {};       // frame of a press not yet decided (0 = none)
    bool injectedDown[256] = {};
    unsigned frame = 0;
} g_raw;

// [Button]s: the one waiting for "Yes", and the last answer shown next to its button.
const Item* g_confirm = nullptr;
const Item* g_answerFor = nullptr;
std::string g_answer;
bool g_answerOk = true;
ULONGLONG g_answerUntil = 0;

// Drop-down lists (Choices): which one the Left/Right keys step, held arrows, and the open list's search box.
const Item* g_stepTarget = nullptr;     // the last list used (an arrow clicked, opened, picked from, stepped)
const Item* g_stepHoverNow = nullptr;   // the list whose row is under the pointer, this frame (noted while drawing)
const Item* g_stepHoverPrev = nullptr;  // ...last frame's: the keys step this one first
struct StepRepeat {
    const void* owner = nullptr;  // the list whose arrow is held
    int dir = 0;                  // -1 previous, +1 next
    ULONGLONG next = 0;           // the next repeat
};
StepRepeat g_stepMouse, g_stepKeys;  // an arrow button held with the mouse; a key or D-pad button held
char g_search[kChoiceSearchMax + 1] = {};
std::string g_searchWas;             // last frame's search (a change scrolls the list back to the top)

std::map<std::string, bool> g_unfolded;  // groups the player folded or unfolded (kept for the session; "mod/page/title")

// ModMenu_Refresh: mods whose values are read again on the next frame ("" = all). Any thread may add.
std::mutex g_refreshLock;
std::vector<std::string> g_refresh;

ImVec4 Col(unsigned rgb, float a = 1.0f) {
    return ImVec4(((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, a);
}
ImU32 U32(unsigned rgb, float a = 1.0f) { return ImGui::ColorConvertFloat4ToU32(Col(rgb, a)); }

const char* ViewName(View v) {
    switch (v) {
        case View::Bottom: return "editing view (bottom)";
        case View::Top: return "editing view (top)";
        case View::Left: return "editing view (left)";
        case View::Right: return "editing view (right)";
        default: return "full view";
    }
}

void SetView(View v) {
    g_view = v;
    g_placeWindow = true;
    LOG("menu: %s", ViewName(v));
}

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
    g_stepTarget = g_stepHoverNow = g_stepHoverPrev = nullptr;
    g_stepMouse = g_stepKeys = StepRepeat{};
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
    if (!play && g_turning) g_turning = false, input::SetMovementPass(false);
    padblock::SetBlocked(play);
    overlay::SetPointer(play, g_ptrX, g_ptrY);
}

// What the open menu shows, for ModMenu_ShownPage (read by other plugins' threads; written each frame here).
struct Shown {
    int state = 0;  // ShownPage's answer
    std::string mod, page;
};
std::mutex g_shownLock;
Shown g_shown;
void Publish(int state, const std::string& mod, const std::string& page) {
    std::lock_guard<std::mutex> lock(g_shownLock);
    if (g_shown.state == state && g_shown.mod == mod && g_shown.page == page) return;
    g_shown = {state, mod, page};
    LOG("menu: shows %s", state ? (mod + " > " + page + (state == 2 ? " (during play)" : " (over a game menu)")).c_str() : "no page");
}
void PublishNothing() { Publish(0, std::string(), std::string()); }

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
        PublishNothing();
        long dx, dy;
        const bool moved = input::TakeMovement(dx, dy);
        if (g_playMode) LOG("menu: mouse movement %s while open in play", moved ? "was kept from the game" : "never arrived through raw input");
    }
    ApplyInput(cfg);
    LOG("menu: %s%s", open ? "opened" : "closed", open && play ? " during play" : "");
}

// A help box under the pointer; long texts wrap (else they run off the screen).
void Tip(const char* text, const char* more = nullptr, const char* last = nullptr) {
    if (!ImGui::BeginTooltip()) return;
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * kTooltipWidthEm);
    if (text && *text) ImGui::TextUnformatted(text);
    if (more && *more) ImGui::TextUnformatted(more);
    if (last && *last) ImGui::TextUnformatted(last);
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

// "barn" in "Barnabas": case is ignored (A-Z). `lowerQuery` is already lower-case.
bool Contains(const std::string& text, const std::string& lowerQuery) {
    if (lowerQuery.empty()) return true;
    std::string t = text;
    for (char& c : t) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return t.find(lowerQuery) != std::string::npos;
}

// A held arrow (button, key or D-pad), asked once per frame: true on the press, then after kStepRepeatDelaySec once
// every kStepRepeatEverySec. dir 0 = not held (forgets the hold if it was this list's).
bool RepeatStep(StepRepeat& r, const void* owner, int dir) {
    const ULONGLONG now = GetTickCount64();
    if (dir == 0) {
        if (r.owner == owner) r = StepRepeat{};
        return false;
    }
    if (r.owner != owner || r.dir != dir) {
        r = StepRepeat{owner, dir, now + static_cast<ULONGLONG>(kStepRepeatDelaySec * 1000)};
        return true;
    }
    if (kStepRepeatEverySec <= 0.0f || now < r.next) return false;
    r.next = now + static_cast<ULONGLONG>(kStepRepeatEverySec * 1000);
    return true;
}

// The name one step (dir -1 or +1) from name `at` in a list of n names; -1 = none (an end, and kStepWraps is off).
// A value with no name steps onto the list.
long long StepFrom(long long at, long long n, int dir) {
    if (n <= 0) return -1;
    if (at < 0 || at >= n) {
        if ((at < 0) == (dir > 0)) return dir > 0 ? 0 : n - 1;  // toward the list
        return kStepWraps ? (dir > 0 ? 0 : n - 1) : -1;
    }
    long long to = at + dir;
    if (to < 0 || to >= n) to = kStepWraps ? (to < 0 ? n - 1 : 0) : -1;
    return to == at ? -1 : to;
}

bool ItemsDisabled() { return (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0; }

// The pointer is over the row of a drop-down list (its name or its control): the keys step that list next frame.
void NoteStepHover(const Item& it) {
    if (it.type == Type::Whole && !it.choices.empty() && !ItemsDisabled() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem))
        g_stepHoverNow = &it;
}

// The colour of a list's name (menufile::kNoColor = it has none).
int ChoiceColorOf(const Item& s, long long i) {
    return i >= 0 && i < static_cast<long long>(s.choiceColors.size()) ? s.choiceColors[static_cast<size_t>(i)] : menufile::kNoColor;
}

void DrawSquare(ImDrawList* dl, ImVec2 at, float side, unsigned rgb) {
    dl->AddRectFilled(at, ImVec2(at.x + side, at.y + side), U32(rgb));
    dl->AddRect(at, ImVec2(at.x + side, at.y + side), U32(kSquareEdgeColor));
}

// Spaces that leave room for a square of `side` before a text.
std::string RoomForSquare(float side) {
    const float space = std::max(1.0f, ImGui::CalcTextSize(" ").x);
    return std::string(static_cast<size_t>(std::ceil((side + ImGui::GetFontSize() * kStepGapEm) / space)), ' ');
}

float TextRowHeight() { return ImGui::GetFontSize() * (kSquareEm + kSquareGapEm); }

// A palette's rows: each heading with the coloured names under it (the names from `from` up to `to`).
struct PaletteRow {
    std::string title;
    size_t from = 0, to = 0;
};
std::vector<PaletteRow> PaletteRows(const Item& s, size_t count) {
    std::vector<PaletteRow> rows;
    std::string title;
    for (size_t i = 0, h = 0; i < count; ++i) {
        bool fresh = rows.empty();
        for (; h < s.choiceHeadings.size() && s.choiceHeadings[h].before <= i; ++h) title = s.choiceHeadings[h].text, fresh = true;
        if (ChoiceColorOf(s, static_cast<long long>(i)) == menufile::kNoColor) {
            title.clear();
            continue;
        }
        if (fresh || rows.back().to != i || static_cast<int>(i - rows.back().from) >= kPaletteRowSquares) rows.push_back({fresh ? title : std::string(), i, i});
        rows.back().to = i + 1;
    }
    return rows;
}
bool ShowsPalette(const Item& s) { return s.palette && !s.choiceColors.empty(); }

// The sizes of an open palette: the names without a colour on the left, the squares on the right.
struct PaletteSize {
    float names = 0, title = 0, column = 0, height = 0;
};
PaletteSize SizeOfPalette(const Item& s, size_t count) {
    const ImGuiStyle& st = ImGui::GetStyle();
    const float em = ImGui::GetFontSize();
    PaletteSize z;
    int names = 0;
    for (size_t i = 0; i < count; ++i)
        if (ChoiceColorOf(s, static_cast<long long>(i)) == menufile::kNoColor) z.names = std::max(z.names, ImGui::CalcTextSize(s.choices[i].c_str()).x), ++names;
    for (const menufile::ChoiceHeading& h : s.choiceHeadings)  // a heading over plain names takes a line there
        if (h.before < count && ChoiceColorOf(s, static_cast<long long>(h.before)) == menufile::kNoColor)
            z.names = std::max(z.names, ImGui::CalcTextSize(h.text.c_str()).x + st.SeparatorTextPadding.x * 2.0f), ++names;
    if (names) z.names += st.ScrollbarSize + st.ItemSpacing.x;
    const std::vector<PaletteRow> rows = PaletteRows(s, count);
    for (const PaletteRow& r : rows) z.title = std::max(z.title, ImGui::CalcTextSize(r.title.c_str()).x);
    z.title += st.ItemSpacing.x;
    z.column = z.title + kPaletteRowSquares * em * (kSquareEm + kSquareGapEm);
    const size_t perColumn = (rows.size() + kPaletteColumns - 1) / kPaletteColumns;
    z.height = std::max(perColumn * TextRowHeight(), std::min(names, kChoiceListRows) * ImGui::GetTextLineHeightWithSpacing());
    return z;
}

template <class Pick>
void PaletteList(Item& s, size_t count, long long at, Pick pick, bool appearing) {
    const float em = ImGui::GetFontSize(), side = em * kSquareEm, step = em * (kSquareEm + kSquareGapEm);
    const PaletteSize z = SizeOfPalette(s, count);
    if (z.names > 0) {
        ImGui::BeginChild("##names", ImVec2(z.names, 0));
        for (size_t i = 0, h = 0; i < count; ++i) {
            const bool plain = ChoiceColorOf(s, static_cast<long long>(i)) == menufile::kNoColor;
            for (; h < s.choiceHeadings.size() && s.choiceHeadings[h].before <= i; ++h) {
                if (!plain) continue;
                ImGui::PushStyleColor(ImGuiCol_Text, Col(kChoiceHeadingColor));
                if (s.choiceHeadings[h].text.empty()) ImGui::Separator();
                else ImGui::SeparatorText(s.choiceHeadings[h].text.c_str());
                ImGui::PopStyleColor();
            }
            if (!plain) continue;
            const bool sel = static_cast<long long>(i) == at;
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::Selectable(s.choices[i].c_str(), sel, kPaletteStaysOpen ? ImGuiSelectableFlags_NoAutoClosePopups : ImGuiSelectableFlags_None))
                pick(static_cast<long long>(i));
            if (sel && appearing) ImGui::SetScrollHereY(0.5f);
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::SameLine(0, em * kPaletteColumnGapEm);
    }
    ImGui::BeginChild("##squares", ImVec2(0, 0));
    const std::vector<PaletteRow> rows = PaletteRows(s, count);
    const size_t perColumn = std::max<size_t>(1, (rows.size() + kPaletteColumns - 1) / kPaletteColumns);
    const ImVec2 origin = ImGui::GetCursorPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (size_t r = 0; r < rows.size(); ++r) {
        const float x = origin.x + static_cast<float>(r / perColumn) * (z.column + em * kPaletteColumnGapEm);
        const float y = origin.y + static_cast<float>(r % perColumn) * TextRowHeight();
        ImGui::SetCursorPos(ImVec2(x, y + (side - em) * 0.5f));
        ImGui::TextUnformatted(rows[r].title.c_str());
        for (size_t i = rows[r].from; i < rows[r].to; ++i) {
            ImGui::SetCursorPos(ImVec2(x + z.title + static_cast<float>(i - rows[r].from) * step, y));
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::InvisibleButton("##square", ImVec2(side, side))) {
                pick(static_cast<long long>(i));
                if (!kPaletteStaysOpen) ImGui::CloseCurrentPopup();
            }
            const bool over = ImGui::IsItemHovered(), sel = static_cast<long long>(i) == at;
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            DrawSquare(dl, a, side, static_cast<unsigned>(s.choiceColors[i]));
            if (sel || over) dl->AddRect(a, b, U32(sel ? kGoldColor : kTextColor), 0.0f, 0, em * kSquareLineEm);
            if (over) Tip(s.choices[i].c_str());
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
}

// The open list of a drop-down: a search box first when it is long (more than kChoiceSearchFrom names), then the
// names that match it, under their "#" headings. `pick` takes a name's place in the list.
template <class Pick>
void ChoiceList(Item& s, size_t count, long long at, Pick pick) {
    const bool appearing = ImGui::IsWindowAppearing();
    if (appearing) {
        g_search[0] = '\0';
        g_searchWas.clear();
        g_stepTarget = &s;
    }
    const bool searchable = count > static_cast<size_t>(kChoiceSearchFrom);
    bool enter = false;
    if (searchable) {
        if (appearing) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-FLT_MIN);
        const bool wasTyping = ImGui::GetActiveID() == ImGui::GetID("##search");
        enter = ImGui::InputTextWithHint("##search", kSearchHint, g_search, sizeof g_search, ImGuiInputTextFlags_EnterReturnsTrue);
        if (wasTyping && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();  // Esc closes the list (not the menu)
        ImGui::BeginChild("##list", ImVec2(0, 0));  // the rest of the list's box (sized by ChoiceControl); it scrolls, the search box stays
    }
    std::string query;
    for (const char* p = g_search; searchable && *p; ++p) query += static_cast<char>(tolower(static_cast<unsigned char>(*p)));
    while (!query.empty() && query.back() == ' ') query.pop_back();
    while (!query.empty() && query.front() == ' ') query.erase(0, 1);
    if (searchable && query != g_searchWas) {
        ImGui::SetScrollY(0.0f);
        g_searchWas = query;
    }
    if (ShowsPalette(s) && query.empty()) {  // (while searching: the names that match, in a plain list)
        PaletteList(s, count, at, pick, appearing);
        if (searchable) ImGui::EndChild();
        if (enter) ImGui::CloseCurrentPopup();
        return;
    }
    // Which names show: those that match the search, and all the names under a heading that matches.
    const std::vector<menufile::ChoiceHeading>& heads = s.choiceHeadings;
    std::vector<char> show(count, 1);
    if (!query.empty()) {
        const menufile::ChoiceHeading* under = nullptr;
        for (size_t i = 0, h = 0; i < count; ++i) {
            while (h < heads.size() && heads[h].before <= i) under = &heads[h++];
            show[i] = Contains(s.choices[i], query) || (under && Contains(under->text, query));
        }
    }
    long long firstShown = -1;
    for (size_t i = 0, h = 0; i < count; ++i) {
        for (; h < heads.size() && heads[h].before <= i; ++h) {  // the headings before this name
            const size_t end = h + 1 < heads.size() ? std::min(heads[h + 1].before, count) : count;
            bool any = query.empty();  // while searching, only headings with names shown under them
            for (size_t j = heads[h].before; !any && j < end; ++j) any = show[j] != 0;
            if (!any) continue;
            ImGui::PushStyleColor(ImGuiCol_Text, Col(kChoiceHeadingColor));
            if (heads[h].text.empty()) ImGui::Separator();
            else ImGui::SeparatorText(heads[h].text.c_str());
            ImGui::PopStyleColor();
        }
        if (!show[i]) continue;
        if (firstShown < 0) firstShown = static_cast<long long>(i);
        const bool sel = static_cast<long long>(i) == at;
        ImGui::PushID(static_cast<int>(i));
        const int color = ChoiceColorOf(s, static_cast<long long>(i));
        const float square = ImGui::GetTextLineHeight();
        const ImVec2 rowAt = ImGui::GetCursorScreenPos();
        if (ImGui::Selectable((s.choiceColors.empty() ? s.choices[i] : RoomForSquare(square) + s.choices[i]).c_str(), sel)) pick(static_cast<long long>(i));
        if (color != menufile::kNoColor) DrawSquare(ImGui::GetWindowDrawList(), rowAt, square, static_cast<unsigned>(color));
        if (sel && appearing) ImGui::SetScrollHereY(0.5f);
        ImGui::PopID();
    }
    if (firstShown < 0 && !query.empty()) ImGui::TextDisabled("%s", kNoMatches);
    if (searchable) ImGui::EndChild();
    if (enter) {  // Enter: the first name shown (with nothing typed: just close)
        if (!query.empty() && firstShown >= 0) pick(firstShown);
        ImGui::CloseCurrentPopup();
    }
}

// A whole-number setting with Choices: a drop-down list of names (the first name is the value Min, or 0) between a
// "previous" and a "next" arrow. The Left/Right keys (and the D-pad during play) step the list under the pointer, or
// else the last one used, which has a gold frame. Every step is a change, as if picked from the list.
void ChoiceControl(Item& s, bool focused) {
    const double first = s.hasRange ? s.min : 0.0;
    size_t count = s.choices.size();
    if (s.hasRange && s.max >= s.min) count = std::min(count, static_cast<size_t>(s.max - s.min) + 1);
    const long long n = static_cast<long long>(count);
    const long long at = std::llround(s.value - first);
    const bool disabled = ItemsDisabled();
    const bool keyTarget = !disabled && (g_stepHoverPrev ? g_stepHoverPrev : g_stepTarget) == &s;
    auto pick = [&](long long i) {
        if (i < 0 || i >= n) return;
        g_stepTarget = &s;
        if (first + static_cast<double>(i) == s.value) return;
        s.value = first + static_cast<double>(i);
        s.dirty = true;
    };
    const long long prevAt = StepFrom(at, n, -1), nextAt = StepFrom(at, n, 1);
    char number[32];
    std::snprintf(number, sizeof number, "%lld", std::llround(s.value));
    const char* preview = at >= 0 && at < n ? s.choices[static_cast<size_t>(at)].c_str() : number;

    const float side = ImGui::GetFrameHeight(), gap = ImGui::GetFontSize() * kStepGapEm;
    int mouseDir = 0;
    ImGui::BeginGroup();
    ImGui::BeginDisabled(prevAt < 0);
    ImGui::ArrowButton("##prev", ImGuiDir_Left);
    if (prevAt >= 0 && ImGui::IsItemActive()) mouseDir = -1;
    ImGui::EndDisabled();
    ImGui::SameLine(0, gap);
    const float boxW = std::max(side, ImGui::GetContentRegionAvail().x - side - gap);
    ImGui::SetNextItemWidth(boxW);
    const bool searchable = count > static_cast<size_t>(kChoiceSearchFrom);
    if (ShowsPalette(s)) {
        const ImGuiStyle& st = ImGui::GetStyle();
        const PaletteSize z = SizeOfPalette(s, count);
        const float gaps = ImGui::GetFontSize() * kPaletteColumnGapEm * static_cast<float>(kPaletteColumns - 1 + (z.names > 0 ? 1 : 0));
        ImGui::SetNextWindowSize(ImVec2(z.names + z.column * kPaletteColumns + gaps + st.WindowPadding.x * 2.0f + st.ScrollbarSize,
                                        z.height + (searchable ? ImGui::GetFrameHeightWithSpacing() : 0.0f) + st.WindowPadding.y * 2.0f + st.ItemSpacing.y));
    } else if (searchable) {
        // A long list's box when open: as wide as its widest name (or heading), kChoiceListRows rows under the search box.
        const ImGuiStyle& st = ImGui::GetStyle();
        float widest = ImGui::CalcTextSize(kSearchHint).x;
        for (size_t i = 0; i < count; ++i) widest = std::max(widest, ImGui::CalcTextSize(s.choices[i].c_str()).x);
        for (const menufile::ChoiceHeading& hd : s.choiceHeadings)
            widest = std::max(widest, ImGui::CalcTextSize(hd.text.c_str()).x + st.SeparatorTextPadding.x * 2.0f);
        const float w = std::max(boxW, widest + st.ScrollbarSize + st.ItemSpacing.x + st.WindowPadding.x * 2.0f);
        const float h = ImGui::GetFrameHeightWithSpacing() + kChoiceListRows * ImGui::GetTextLineHeightWithSpacing() + st.WindowPadding.y * 2.0f;
        ImGui::SetNextWindowSize(ImVec2(w, h));  // (used only if the list opens)
    }
    // The box of a list with colours: the colour in use as a square before its name.
    const int inUse = ChoiceColorOf(s, at);
    const float square = side * kPreviewSquareShare;
    const std::string withSquare = inUse == menufile::kNoColor ? std::string() : RoomForSquare(square) + preview;
    const ImVec2 boxAt = ImGui::GetCursorScreenPos();
    ImDrawList* boxList = ImGui::GetWindowDrawList();
    const bool open = ImGui::BeginCombo("##v", withSquare.empty() ? preview : withSquare.c_str(), ImGuiComboFlags_HeightLarge);
    if (inUse != menufile::kNoColor)
        DrawSquare(boxList, ImVec2(boxAt.x + ImGui::GetFontSize() * kFramePadXEm, boxAt.y + (side - square) * 0.5f), square, static_cast<unsigned>(inUse));
    if (open) {
        ChoiceList(s, count, at, pick);
        ImGui::EndCombo();
    } else {
        if (keyTarget) ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), U32(kGoldColor));
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
            Tip(s.help.c_str(), s.restart ? kRestartHelp : nullptr, kStepHelp);
    }
    ImGui::SameLine(0, gap);
    ImGui::BeginDisabled(nextAt < 0);
    ImGui::ArrowButton("##next", ImGuiDir_Right);
    if (nextAt >= 0 && ImGui::IsItemActive()) mouseDir = 1;
    ImGui::EndDisabled();
    ImGui::EndGroup();
    NoteStepHover(s);

    // The arrows: a step on the press, then more while held.
    if (RepeatStep(g_stepMouse, &s, mouseDir)) pick(mouseDir < 0 ? prevAt : nextAt);
    // The keys and the D-pad (the game doesn't see the pad during play): for the list under the pointer, or the last one
    // used; not while something is typed, a key is being set, a list is open or something is held.
    int keyDir = 0;
    if (keyTarget && !open && !ImGui::GetIO().WantTextInput && !g_binding && !ImGui::IsAnyItemActive()) {
        const unsigned pad = g_open && g_playMode ? PadNow() : 0;
        if (Down(kStepKeyPrev, focused) || (pad & kStepPadPrev)) keyDir = -1;
        else if (Down(kStepKeyNext, focused) || (pad & kStepPadNext)) keyDir = 1;
    }
    if (RepeatStep(g_stepKeys, &s, keyDir)) pick(keyDir < 0 ? prevAt : nextAt);
}

const char* Fmt(const std::string& f, const char* fallback) { return f.empty() ? fallback : f.c_str(); }

void ControlInside(Item& s, bool focused);

// The control for one setting, filling its cell. A right-click on it sets that one setting back to its default.
void Control(Item& s, bool focused) {
    ImGui::BeginGroup();
    ControlInside(s, focused);
    ImGui::EndGroup();
    if (s.hasDefault && g_binding != &s && !ImGui::GetIO().WantTextInput && ImGui::IsItemHovered() &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Right) && menufile::SetDefault(s) > 0)
        LOG("menu: [%s] %s set back to its default (right-click)", s.section.c_str(), s.key.c_str());
}

void ControlInside(Item& s, bool focused) {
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
                ChoiceControl(s, focused);  // (shows its own help, over the list only: not over the arrows)
                ImGui::PopID();
                return;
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
            if (ImGui::ColorEdit3("##v", c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoOptions)) {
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

// A [Button]'s width as drawn.
float ButtonWidth(const Item& it) {
    return ImGui::CalcTextSize(it.label.c_str(), nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2.0f;
}

// The button's answer is still shown (for kButtonMessageSec after it was pressed).
bool AnswerShown(const Item& it) { return g_answerFor == &it && GetTickCount64() < g_answerUntil && !g_answer.empty(); }

// The last answer, where the cursor is (wrapping at the window's edge).
void DrawAnswer() {
    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, Col(g_answerOk ? kGoldColor : kProblemColor));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(g_answer.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

// The answer of whichever of `count` buttons from `first` was pressed last, on a line of its own; `x` = where it
// starts (window coordinates, -1 = the line's start).
void DrawAnswerOf(const menufile::Page& page, size_t first, size_t count, float x) {
    for (size_t k = first; k < first + count && k < page.items.size(); ++k) {
        if (!AnswerShown(page.items[k])) continue;
        if (x >= 0.0f) ImGui::SetCursorPosX(x);
        DrawAnswer();
        return;
    }
}

// How many Beside=1 [Button]s follow the item at `index` (they stand on its line).
size_t BesideButtons(const menufile::Page& page, size_t index) {
    size_t n = 0;
    while (index + 1 + n < page.items.size() && page.items[index + 1 + n].kind == Item::Button && page.items[index + 1 + n].beside) ++n;
    return n;
}

// The width of `count` buttons from `first` on one line.
float ButtonsWidth(const menufile::Page& page, size_t first, size_t count) {
    float w = 0.0f;
    for (size_t k = first; k < first + count; ++k) w += ButtonWidth(page.items[k]) + (k > first ? ImGui::GetStyle().ItemSpacing.x : 0.0f);
    return w;
}

// A [Button]: runs the mod's ModMenu_ButtonPressed (after "Yes" if it has Confirm=). Its answer is drawn apart.
void ButtonControl(menufile::Mod& mod, Item& it, float px) {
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

// A [Button] on its own line: its answer beside it.
void DrawButtonItem(menufile::Mod& mod, Item& it, float px) {
    ButtonControl(mod, it, px);
    if (!AnswerShown(it)) return;
    ImGui::SameLine();
    DrawAnswer();
}

// A [Button] and the Beside=1 buttons after it: one line (onto more lines if they don't fit), the answer under it.
void DrawButtonLine(menufile::Mod& mod, menufile::Page& page, size_t first, size_t count, float px) {
    for (size_t k = first; k < first + count; ++k) {
        if (k > first) {
            ImGui::SameLine();
            if (ImGui::GetContentRegionAvail().x < ButtonWidth(page.items[k])) ImGui::NewLine();
        }
        ButtonControl(mod, page.items[k], px);
    }
    DrawAnswerOf(page, first, count, -1.0f);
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

// What a folded group's title says of the settings in it that aren't at their defaults: the names chosen, or the labels.
std::string ChangedIn(const menufile::Page& page, size_t group) {
    std::string out;
    for (size_t i = group + 1; i < page.items.size() && page.items[i].kind != Item::Group && page.items[i].kind != Item::Heading; ++i) {
        const Item& it = page.items[i];
        if (it.kind != Item::Setting || !it.hasDefault || it.type == Type::Text || it.type == Type::Unknown) continue;
        Item def = it;
        menufile::SetDefault(def);
        if (def.value == it.value) continue;
        const long long at = std::llround(it.value - (it.hasRange ? it.min : 0.0));
        const bool named = it.type == Type::Whole && at >= 0 && at < static_cast<long long>(it.choices.size());
        out += (out.empty() ? "" : "  \xC2\xB7  ") + (named ? it.choices[static_cast<size_t>(at)] : it.label);
    }
    return out;
}

// A group's title: click it to fold or unfold. Returns whether it is unfolded.
bool GroupTitle(const std::string& key, const menufile::Page& page, size_t index, float px) {
    const Item& it = page.items[index];
    const auto kept = g_unfolded.find(key);
    bool open = kept != g_unfolded.end() ? kept->second : it.open;
    ImGui::Dummy(ImVec2(0, px * kGroupGapEm));
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x, height = ImGui::GetTextLineHeight();
    ImGui::PushID(&it);
    if (ImGui::Selectable("##group", false, ImGuiSelectableFlags_None, ImVec2(0, height))) g_unfolded[key] = open = !open;
    Help(it.help.c_str(), false);
    ImGui::PopID();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float a = px * kArrowEm, cx = at.x + px * 0.45f, cy = at.y + height * 0.5f;
    if (open) dl->AddTriangleFilled(ImVec2(cx - a, cy - a * 0.5f), ImVec2(cx + a, cy - a * 0.5f), ImVec2(cx, cy + a * 0.6f), U32(kGoldColor));
    else dl->AddTriangleFilled(ImVec2(cx - a * 0.5f, cy - a), ImVec2(cx + a * 0.6f, cy), ImVec2(cx - a * 0.5f, cy + a), U32(kGoldColor));
    const float titleX = at.x + px * kGroupIndentEm + px * 0.2f;
    dl->AddText(ImVec2(titleX, at.y), U32(kGoldColor), it.label.c_str());
    if (!open) {
        const std::string changed = ChangedIn(page, index);
        const float from = titleX + ImGui::CalcTextSize(it.label.c_str()).x + px;
        const float x = std::max(from, at.x + width - ImGui::CalcTextSize(changed.c_str()).x);
        dl->PushClipRect(ImVec2(from, at.y), ImVec2(at.x + width, at.y + height * 1.3f), true);
        dl->AddText(ImVec2(x, at.y), U32(kDimColor), changed.c_str());
        dl->PopClipRect();
    }
    return open;
}

// The run of settings from `index` on holds one that stands beside another (Beside=1): its title ("" = none).
const Item* BesideInRun(const menufile::Page& page, size_t index) {
    for (size_t i = index; i < page.items.size() && page.items[i].kind == Item::Setting; ++i)
        if (page.items[i].beside && i > index) return &page.items[i];
    return nullptr;
}

// A setting and the `count` Beside=1 buttons after it: name, box, then the buttons at the line's right end (the
// answer under the box). If the box would get less than kButtonRowMinControlEm, the setting gets an ordinary line
// (names `labelShare` of it) and the buttons the line under it. `switchedOff` = the page's switch is off.
void DrawButtonRow(menufile::Mod& mod, menufile::Page& page, size_t index, size_t count, float labelShare, bool switchedOff,
                   bool focused, float px) {
    Item& s = page.items[index];
    const ImGuiStyle& st = ImGui::GetStyle();
    const float buttonsW = ButtonsWidth(page, index + 1, count);
    const float room = ImGui::GetContentRegionAvail().x - buttonsW - st.CellPadding.x * 6.0f;  // for the name and the box
    const bool fits = room * (1.0f - kButtonRowLabelShare) >= kButtonRowMinControlEm * px;
    const float share = fits ? kButtonRowLabelShare : labelShare;
    float answerX = -1.0f;
    ImGui::PushID(&s);
    if (ImGui::BeginTable("buttonrow", fits ? 3 : 2, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, share);
        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 1.0f - share);
        if (fits) ImGui::TableSetupColumn("buttons", ImGuiTableColumnFlags_WidthFixed, buttonsW);
        ImGui::TableNextRow();
        const bool grey = switchedOff && !s.independent;
        if (grey) ImGui::BeginDisabled();
        ImGui::TableSetColumnIndex(0);
        Name(s.label.c_str(), s.restart ? kRestartMark : "");
        NoteStepHover(s);
        Help(s.help.c_str(), s.restart);
        ImGui::TableSetColumnIndex(1);
        if (fits) answerX = ImGui::GetCursorPosX();
        Control(s, focused);
        if (grey) ImGui::EndDisabled();
        if (fits) {
            ImGui::TableSetColumnIndex(2);
            if (switchedOff) ImGui::BeginDisabled();
            for (size_t k = index + 1; k <= index + count; ++k) {
                if (k > index + 1) ImGui::SameLine();
                ButtonControl(mod, page.items[k], px);
            }
            if (switchedOff) ImGui::EndDisabled();
        }
        ImGui::EndTable();
    }
    ImGui::PopID();
    if (fits) {
        DrawAnswerOf(page, index + 1, count, answerX);
        return;
    }
    if (switchedOff) ImGui::BeginDisabled();
    DrawButtonLine(mod, page, index + 1, count, px);
    if (switchedOff) ImGui::EndDisabled();
}

// The mods and their pages: one mod's pages shown at a time (click a mod's name). True = a page was clicked.
bool DrawModList(float px) {
    bool picked = false;
    for (size_t mi = 0; mi < g_mods.size(); ++mi) {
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
                g_mod = mi, g_page = pi, g_picked = true, g_binding = nullptr, picked = true;
            ImGui::PopID();
        }
        ImGui::Unindent(px * kPageIndentEm);
        ImGui::PopID();
    }
    return picked;
}

// The window: mods and their pages on the left, the chosen page on the right, notes and buttons at the bottom.
void DrawWindow(const OwnConfig& cfg, float W, float H, bool focused) {
    const float px = cfg.fontSize * H;
    menufile::Mod* mod = g_mods.empty() || !g_picked ? nullptr : &g_mods[g_mod];
    const bool edit = g_view != View::Full && mod && g_page < mod->pages.size();  // the editing view needs a page
    const bool side = edit && (g_view == View::Left || g_view == View::Right);
    const float labelShare = side ? kSideLabelShare : kLabelShare;
    g_stepHoverPrev = g_stepHoverNow;  // the list under the pointer last frame (the keys step it)
    g_stepHoverNow = nullptr;
    PushStyle(px);
    if (edit) ImGui::PushStyleColor(ImGuiCol_WindowBg, Col(kPanelColor, cfg.editOpacity));
    const ImGuiCond place = g_placeWindow ? ImGuiCond_Always : ImGuiCond_Appearing;
    g_placeWindow = false;
    if (side) {
        const float w = std::min(kSideViewWidthEm * px, kSideViewMaxShare * W), gap = kSideViewMargin * H;
        const bool left = g_view == View::Left;
        ImGui::SetNextWindowSize(ImVec2(w, kSideViewHeight * H), ImGuiCond_Always);
        ImGui::SetNextWindowPos(ImVec2(left ? gap : W - gap, kSideViewMiddleY * H), place, ImVec2(left ? 0.0f : 1.0f, 0.5f));
    } else if (edit) {
        const bool top = g_view == View::Top;
        ImGui::SetNextWindowSize(ImVec2(cfg.editWidth * W, cfg.editHeight * H), ImGuiCond_Always);
        ImGui::SetNextWindowPos(ImVec2(cfg.editX * W, (top ? 1.0f - cfg.editY : cfg.editY) * H), place, ImVec2(0.5f, top ? 0.0f : 1.0f));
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
        // The editing view: "MODS" in the title opens the list of mods and their pages.
        bool openModList = false;
        ImVec2 listAt;
        float listTop = 0.0f;  // the title's top edge: the list goes above it where there's no room below
        if (edit) {
            const ImRect bar = ImGui::GetCurrentWindow()->TitleBarRect();
            const ImVec2 at(bar.Min.x + ImGui::GetStyle().FramePadding.x, bar.Min.y);
            const ImVec2 to(at.x + ImGui::CalcTextSize(kButtonText).x, bar.Max.y);
            const ImVec2 m = ImGui::GetIO().MousePos;
            const bool over = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && m.x >= at.x && m.x < to.x && m.y >= at.y && m.y < to.y;
            if (over) {
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->PushClipRect(bar.Min, bar.Max, false);
                dl->AddText(ImVec2(at.x, bar.Min.y + (bar.GetHeight() - ImGui::GetFontSize()) * 0.5f), U32(kGoldColor), kButtonText);
                dl->AddLine(ImVec2(at.x, to.y - 2.0f), ImVec2(to.x, to.y - 2.0f), U32(kGoldColor));
                dl->PopClipRect();
                Tip(kModsHelp);
                if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) openModList = true;
            }
            listAt = ImVec2(bar.Min.x, bar.Max.y);
            listTop = bar.Min.y;
        }
        // The footer's buttons: "Restore defaults" on the left; the views' buttons and Close on the right, all on
        // one line, or (in a narrow window) the defaults button alone and the others on the lines under it.
        struct FootButton {
            const char* text;
            const char* help;
            View to;
            bool close;
            bool label;  // a text, not a button
            float w;
        };
        const bool hasPage = mod && g_page < mod->pages.size();
        std::vector<FootButton> foot;
        if (edit) foot.push_back({kFullViewButton, kFullViewHelp, View::Full, false, false, 0.0f});
        if (hasPage) {
            foot.push_back({kEditViewLabel, kEditViewHelp, View::Full, false, true, 0.0f});
            foot.push_back({kBottomViewButton, kBottomViewHelp, View::Bottom, false, false, 0.0f});
            foot.push_back({kTopViewButton, kTopViewHelp, View::Top, false, false, 0.0f});
            foot.push_back({kLeftViewButton, kLeftViewHelp, View::Left, false, false, 0.0f});
            foot.push_back({kRightViewButton, kRightViewHelp, View::Right, false, false, 0.0f});
        }
        foot.push_back({kCloseButton, nullptr, View::Full, true, false, 0.0f});
        const float footGap = ImGui::GetStyle().ItemSpacing.x;
        float footW = 0.0f;
        for (FootButton& b : foot) {
            b.w = ImGui::CalcTextSize(b.text).x + (b.label ? 0.0f : px * kFooterButtonPadEm * 2.0f);
            footW += b.w + (&b != &foot.front() ? footGap : 0.0f);
        }
        const float footRoom = ImGui::GetContentRegionAvail().x;
        const float defaultsW = hasPage ? ImGui::CalcTextSize(kDefaultsButton).x + ImGui::GetStyle().FramePadding.x * 2.0f : 0.0f;
        const bool footOneLine = defaultsW + (hasPage ? px * kFooterGapEm : 0.0f) + footW <= footRoom;
        std::vector<size_t> footBreaks;  // the first button of each line of view buttons (after the defaults button's)
        {
            float lineW = 0.0f;
            for (size_t k = 0; k < foot.size(); ++k) {
                if (k == 0 || (!footOneLine && lineW > 0.0f && lineW + footGap + foot[k].w > footRoom)) {
                    footBreaks.push_back(k);
                    lineW = foot[k].w;
                } else {
                    lineW += footGap + foot[k].w;
                }
            }
        }
        const int footLines = static_cast<int>(footBreaks.size()) + (hasPage && !footOneLine ? 1 : 0);
        const float footer = ImGui::GetFrameHeightWithSpacing() * static_cast<float>(footLines) +
                             (edit ? 0.0f : ImGui::GetTextLineHeightWithSpacing() * 1.2f);
        // Mods and their pages (in the editing view: from "MODS" in its title).
        if (!edit) {
            ImGui::BeginChild("pages", ImVec2(px * kPageListWidthEm, -footer), ImGuiChildFlags_Borders);
            DrawModList(px);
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
                ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, labelShare);
                ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 1.0f - labelShare);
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
            bool inRows = false, inPairs = false, inGroup = false, hidden = false;
            auto endRows = [&inRows] {
                if (inRows) ImGui::EndTable();
                inRows = false;
            };
            auto endGroup = [&] {
                endRows();
                if (inGroup) ImGui::Unindent(px * kGroupIndentEm);
                inGroup = hidden = false;
            };
            for (size_t i = 0; i < page->items.size(); ++i) {
                Item& it = page->items[i];
                if (&it == sw) continue;
                if (it.kind == Item::Group || it.kind == Item::Heading) endGroup();
                if (it.kind == Item::Group) {
                    if (it.label.empty()) continue;  // only ends the group before it
                    hidden = !GroupTitle(mod->name + "/" + page->name + "/" + it.label, *page, i, px);
                    inGroup = !hidden;
                    if (inGroup) ImGui::Indent(px * kGroupIndentEm);
                    continue;
                }
                if (hidden) continue;
                anyRestart |= it.restart;
                const bool grey = switchedOff && !it.independent && it.kind != Item::Heading && it.kind != Item::Note;
                if (it.kind == Item::Setting) {
                    // Beside=1 buttons after it: they stand at its line's right end (in a line of two settings,
                    // on a line of their own under it).
                    if (const size_t nb = BesideButtons(*page, i); nb > 0 && !(inRows && inPairs)) {
                        endRows();
                        DrawButtonRow(*mod, *page, i, nb, labelShare, switchedOff, focused, px);
                        i += nb;
                        continue;
                    }
                    const Item* beside = inRows ? nullptr : BesideInRun(*page, i);
                    const bool first = !inRows;
                    if (beside && i > 0 && page->items[i - 1].kind == Item::Group)  // its column title goes on the group's title line
                        ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetTextLineHeightWithSpacing() - ImGui::GetStyle().CellPadding.y);
                    if (!inRows && ImGui::BeginTable(beside ? "pairs" : "rows", beside ? 3 : 2, ImGuiTableFlags_SizingStretchProp)) {
                        inRows = true;
                        inPairs = beside != nullptr;
                        ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch, inPairs ? kPairLabelShare : labelShare);
                        ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, inPairs ? kPairValueShare : 1.0f - labelShare);
                        if (inPairs) {
                            ImGui::TableSetupColumn("beside", ImGuiTableColumnFlags_WidthStretch, kPairBesideShare);
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(2);
                            ImGui::TextDisabled("%s", beside->label.c_str());
                        }
                    }
                    if (!inRows) continue;
                    ImGui::PushID(&it);
                    if (grey) ImGui::BeginDisabled();
                    if (it.beside && inPairs && !first) {  // on the line of the setting above it
                        ImGui::TableSetColumnIndex(2);
                        Control(it, focused);
                        if (grey) ImGui::EndDisabled();
                        ImGui::PopID();
                        continue;
                    }
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    Name(it.label.c_str(), it.restart ? kRestartMark : "");
                    NoteStepHover(it);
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
                    if (const size_t nb = BesideButtons(*page, i); nb > 0) {  // buttons on one line
                        DrawButtonLine(*mod, *page, i, nb + 1, px);
                        i += nb;
                    } else {
                        DrawButtonItem(*mod, it, px);
                    }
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
            endGroup();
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
        for (size_t line = 0; line < footBreaks.size(); ++line) {
            const size_t from = footBreaks[line], to = line + 1 < footBreaks.size() ? footBreaks[line + 1] : foot.size();
            float lineW = 0.0f;
            for (size_t k = from; k < to; ++k) lineW += foot[k].w + (k > from ? footGap : 0.0f);
            if (line == 0 && (footOneLine || !page)) ImGui::SameLine();  // beside the defaults button (or the empty line)
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - lineW));
            for (size_t k = from; k < to; ++k) {
                const FootButton& b = foot[k];
                if (k > from) ImGui::SameLine();
                if (b.label) {
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextDisabled("%s", b.text);
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) Tip(b.help);
                    continue;
                }
                const bool current = edit && !b.close && b.to == g_view;  // the editing view's place now
                if (current) {
                    ImGui::PushStyleColor(ImGuiCol_Text, Col(kGoldColor));
                    ImGui::PushStyleColor(ImGuiCol_Button, Col(kSelectedColor));
                    ImGui::PushStyleColor(ImGuiCol_Border, Col(kGoldColor));
                }
                const bool pressed = ImGui::Button(b.text, ImVec2(b.w, 0));
                if (current) ImGui::PopStyleColor(3);
                if (b.help && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) Tip(b.help);
                if (pressed && b.close) open = false;
                else if (pressed && b.to != g_view) SetView(b.to);
            }
        }
        if (openModList) {
            g_expanded = g_mod;
            ImGui::OpenPopup("##mods");
            LOG("menu: the list of mods, from the editing view");
        }
        if (edit) {
            // Under the title where it fits, else on the side with more room (above, from the bottom view), never
            // taller than that room: a longer list scrolls. (Its height from the last frame; ImGui measures a new
            // list in a hidden first frame, so it shows in the right place.)
            static float listNeeds = 0.0f;
            const float w = px * kPageListWidthEm, gap = kModListEdgeGap * H;
            const float below = H - gap - listAt.y, above = listTop - gap;
            const bool under = listNeeds <= below || below >= above;
            const float most = std::max(px * 2.0f, std::min(kModListMaxShare * H, under ? below : above));
            const float x = std::clamp(listAt.x, gap, std::max(gap, W - gap - w));
            ImGui::SetNextWindowPos(ImVec2(x, under ? listAt.y : listTop), ImGuiCond_Always, ImVec2(0.0f, under ? 0.0f : 1.0f));
            ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0.0f), ImVec2(w, most));
            // (a scrollbar only when the list is taller than that: ImGui would add one to a list that just fits)
            if (ImGui::BeginPopup("##mods", listNeeds > most ? ImGuiWindowFlags_None : ImGuiWindowFlags_NoScrollbar)) {
                if (DrawModList(px)) ImGui::CloseCurrentPopup();
                {  // this frame's height (ContentSize is the last frame's: a list opened again measured 0 at first)
                    const ImGuiWindow* lw = ImGui::GetCurrentWindow();
                    listNeeds = lw->DC.CursorMaxPos.y - lw->DC.CursorStartPos.y + ImGui::GetStyle().WindowPadding.y * 2.0f;
                }
                static int placeLogged = 0;  // 1 under the title, 2 above it
                if (const int where = under ? 1 : 2; where != placeLogged) {
                    placeLogged = where;
                    LOG("menu: the list of mods %s the title (%.0f px tall, %.0f px of room)", under ? "under" : "above", listNeeds, most);
                }
                ImGui::EndPopup();
            }
        }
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
    if (typing && !g_raw.typing) {
        g_raw.charsAtStart = overlay::CharMessages();
        g_raw.keysAtStart = overlay::KeyMessages();
        g_raw.typedByMenu = 0;
    }
    g_raw.typing = typing;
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
        ++g_raw.typedByMenu;
        if (const ImGuiKey k = EditKeyOf(vk); k != ImGuiKey_None) {
            io.AddKeyEvent(k, true);
            g_raw.injectedDown[vk] = true;
            if (!down) release(vk);
        } else if (const wchar_t c = CharOf(vk, focused, hwnd)) {
            io.AddInputCharacterUTF16(c);
        }
    };
    auto decide = [&](int vk, bool down) {  // a pending press: has a message of its kind come since typing began?
        const bool edit = EditKeyOf(vk) != ImGuiKey_None;
        const unsigned now = edit ? overlay::KeyMessages() : overlay::CharMessages();
        g_raw.pendingFrame[vk] = 0;
        if (now != (edit ? g_raw.keysAtStart : g_raw.charsAtStart)) {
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
                ++g_loadings;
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

int ShownPage(char* mod, int modSize, char* page, int pageSize) {
    std::lock_guard<std::mutex> lock(g_shownLock);
    auto put = [](char* to, int size, const std::string& from) {
        if (!to || size <= 0) return;
        const size_t n = std::min(from.size(), static_cast<size_t>(size - 1));
        std::memcpy(to, from.data(), n);
        to[n] = 0;
    };
    put(mod, modSize, g_shown.state ? g_shown.mod : std::string());
    put(page, pageSize, g_shown.state ? g_shown.page : std::string());
    return g_shown.state;
}

void RequestRefresh(const char* modName) {
    std::lock_guard<std::mutex> lock(g_refreshLock);
    if (g_refresh.size() < 64) g_refresh.emplace_back(modName ? modName : "");
}

void Frame(OwnConfig& cfg, HWND hwnd) {
    TrackGameMenus();
    {  // the camera zoom: on while the menu is open during play, for the page shown
        const bool shown = g_open && g_playMode && g_picked && g_mod < g_mods.size() && g_page < g_mods[g_mod].pages.size();
        zoom::Frame(g_open && g_playMode, shown ? g_mods[g_mod].name + "/" + g_mods[g_mod].pages[g_page].name : std::string(), g_loadings);
    }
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
        PublishNothing();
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
    const bool listOpen = g_open && ImGui::GetCurrentContext()->OpenPopupStack.Size > 0;  // a list, a palette, a colour box
    if (listOpen && !g_binding && !typing && Pressed(VK_ESCAPE, focused)) ImGui::ClosePopupToLevel(0, true);  // Esc closes that first
    else if (!g_binding && Pressed(VK_ESCAPE, focused) && !typing) {  // while waiting for a key, Esc cancels that instead
        SetOpen(false, cfg);
        return;
    }

    // The menu's input: ImGui reads the pointer itself; buttons and wheel come from here (the game doesn't get them).
    ImGuiIO& io = ImGui::GetIO();
    // During play, on the game (not on the menu, no list open): the right button held turns the camera (the mouse's
    // movement reaches the game meanwhile, the menu's pointer stays), and the wheel brings the camera closer.
    const bool onGame = g_playMode && !listOpen && ImGui::GetCurrentContext()->HoveredWindow == nullptr;
    {
        static bool rWas = false;
        const bool rDown = Down(VK_RBUTTON, focused);
        if (!g_turning && rDown && !rWas && onGame) {
            g_turning = true;
            input::SetMovementPass(true);
            LOG("menu: turning the camera (right button held on the game)");
        } else if (g_turning && (!rDown || !g_playMode)) {
            g_turning = false;
            input::SetMovementPass(false);
        }
        rWas = rDown;
    }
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
    if (const float wheel = input::TakeWheel(); wheel != 0.0f && (onGame || g_turning)) {
        zoom::Wheel(wheel);
    } else if (wheel != 0.0f) {
        const bool editNow = g_view != View::Full && g_picked && g_mod < g_mods.size() && g_page < g_mods[g_mod].pages.size();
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
        LOG("menu: typing ended (click %d, Enter %d, Esc %d, Tab %d; %d character(s) arrived, %d key(s) typed by the menu "
            "itself; mouse %.0f,%.0f %s; widget 0x%08X, hovered 0x%08X, focus \"%s\", under the pointer \"%s\")",
            (why & 1) != 0, (why & 2) != 0, (why & 4) != 0, (why & 8) != 0, chars, g_raw.typedByMenu, io.MousePos.x, io.MousePos.y,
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
    if (const int tv = g_testView ? g_testView() : 0; tv > 0) {  // stand-in game: the view
        constexpr View kTestViews[] = {View::Full, View::Bottom, View::Full, View::Top, View::Left, View::Right};
        const View v = tv < static_cast<int>(std::size(kTestViews)) ? kTestViews[tv] : View::Full;
        if (v != g_view) SetView(v);
    }
    DoRefreshes();
    DrawWindow(cfg, W, H, focused);
    if (g_open && g_picked && g_mod < g_mods.size() && g_page < g_mods[g_mod].pages.size())
        Publish(g_playMode ? 2 : 1, g_mods[g_mod].name, g_mods[g_mod].pages[g_page].name);
    else
        PublishNothing();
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
