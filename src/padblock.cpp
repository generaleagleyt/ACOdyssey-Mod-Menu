#include "padblock.h"

#include <Xinput.h>
#include <MinHook.h>

#include <atomic>
#include <cstring>

#include "PadButtons.h"
#include "log.h"
#include "startup.h"

namespace padblock {
namespace {

using GetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
using TestPadFn = unsigned (*)();

constexpr int kMaxHooks = 6;
constexpr const wchar_t* kDlls[] = {L"xinput9_1_0.dll", L"xinput1_4.dll", L"xinput1_3.dll", L"xinput1_2.dll", L"xinput1_1.dll"};
const char* const kOrdinal100 = reinterpret_cast<const char*>(100);  // XInputGetState with the Guide button

GetStateFn g_orig[kMaxHooks] = {};
TestPadFn g_test = nullptr;  // the stand-in game's pad (slot 0)
std::atomic<bool> g_blocked{false};
std::atomic<DWORD> g_packetBump{0};  // changes with every switch, so the game reads the new state at once
bool g_installed = false;
thread_local int t_raw = 0;

DWORD Hooked(int i, DWORD user, XINPUT_STATE* st) {
    DWORD r = g_orig[i](user, st);
    if (g_test && st && user == 0 && r != ERROR_SUCCESS) {  // stand-in game: its pad is in slot 0
        const unsigned b = g_test();
        std::memset(st, 0, sizeof *st);
        st->Gamepad.wButtons = static_cast<WORD>(b & 0xFFFF);
        st->Gamepad.bLeftTrigger = (b & padbuttons::kLT) ? 255 : 0;
        st->Gamepad.bRightTrigger = (b & padbuttons::kRT) ? 255 : 0;
        r = ERROR_SUCCESS;
    }
    if (r != ERROR_SUCCESS || !st || t_raw > 0) return r;
    const DWORD packet = st->dwPacketNumber + g_packetBump.load(std::memory_order_relaxed);
    if (g_blocked.load(std::memory_order_relaxed)) std::memset(&st->Gamepad, 0, sizeof st->Gamepad);
    st->dwPacketNumber = packet;
    return r;
}

template <int I>
DWORD WINAPI Detour(DWORD user, XINPUT_STATE* st) {
    return Hooked(I, user, st);
}
constexpr GetStateFn kDetours[kMaxHooks] = {&Detour<0>, &Detour<1>, &Detour<2>, &Detour<3>, &Detour<4>, &Detour<5>};

void Install() {
    g_installed = true;
    g_test = reinterpret_cast<TestPadFn>(GetProcAddress(GetModuleHandleW(nullptr), "SurvivalTest_PadButtons"));
    startup::HookSetupLock lock;  // other plugins may hook XInput too
    const MH_STATUS mh = MH_Initialize();
    if (mh != MH_OK && mh != MH_ERROR_ALREADY_INITIALIZED) {
        LOG("pad: MinHook unavailable; the game will still see the gamepad while the menu is open");
        return;
    }
    void* done[kMaxHooks] = {};
    int n = 0;
    for (const wchar_t* dll : kDlls) {
        HMODULE m = GetModuleHandleW(dll);
        if (!m) continue;
        for (const char* proc : {"XInputGetState", kOrdinal100}) {
            void* target = reinterpret_cast<void*>(GetProcAddress(m, proc));
            if (!target || n >= kMaxHooks) continue;
            bool seen = false;
            for (int i = 0; i < n; ++i) seen |= done[i] == target;
            if (seen) continue;  // one DLL forwarding to another: hook the function once
            if (MH_CreateHook(target, reinterpret_cast<void*>(kDetours[n]), reinterpret_cast<void**>(&g_orig[n])) == MH_OK &&
                MH_EnableHook(target) == MH_OK) {
                done[n++] = target;
                LOG("pad: %ls %s hooked (the gamepad is kept from the game while the menu is open in play)", dll,
                    proc == kOrdinal100 ? "ordinal 100" : proc);
            }
        }
    }
    if (n == 0) LOG("pad: the game has no XInput loaded; nothing to keep from it");
}

}  // namespace

void SetBlocked(bool on) {
    if (on && !g_installed) Install();
    if (g_blocked.exchange(on) != on) g_packetBump.fetch_add(1);
}

RawScope::RawScope() { ++t_raw; }
RawScope::~RawScope() { --t_raw; }

}  // namespace padblock
