#include "zoom.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

#include "camdata.h"
#include "camhold.h"
#include "log.h"

namespace zoom {
namespace {

// ---- Tuning ----
constexpr float kNotchShare = 0.9f;   // one wheel notch toward the game: the camera's distance x this (away: / this)
constexpr float kMinFactor = 0.3f;    // the closest (Character Editor: x 0.24 of the standing camera faded the hero out)
constexpr float kMaxFactor = 1.8f;    // the furthest
constexpr float kSnapShare = 0.02f;   // this near the game's own distance counts as it (the camera is given back)
constexpr ULONGLONG kSettleAfterTakeMs = 400;  // after taking the hold, before writing: a Camera Editor step in flight ends
constexpr ULONGLONG kTakeRetryMs = 2000;       // another mod holds the camera: ask again this often
constexpr char kWho[] = "Mod Menu";            // our name in the camera hold

struct Obj {
    uintptr_t addr;
    float found[camdata::kFloats];  // what it held before the zoom (put back after)
    float wrote[camdata::kFloats];  // what we wrote last
};

// The objects, found by a background search (a few seconds over all memory).
std::mutex g_mx;
std::vector<uintptr_t> g_objects;
bool g_haveObjects = false;
std::atomic<bool> g_searching{false};
// The zoom (render thread only).
std::vector<Obj> g_written;
float g_want = 1.0f, g_applied = 1.0f;
bool g_held = false, g_loggedBusy = false, g_gaveUp = false, g_started = false;
ULONGLONG g_takenAt = 0, g_lastTry = 0;
std::string g_page;
unsigned g_loadings = 0;

// A Third Person Camera Editor older than 0.2.0 doesn't know the camera hold: it would keep the zoom for good.
bool OldCameraEditor() {
    HMODULE m = GetModuleHandleW(L"ThirdPersonCameraEditor.asi");
    return m && !GetProcAddress(m, "TPCE_HonoursCameraHold");
}

DWORD WINAPI Search(LPVOID) {
    camdata::ScanStats st;
    std::vector<uintptr_t> found = camdata::FindObjects(&st);
    LOG("zoom: %zu camera object(s) found (%.1f s)", found.size(), st.seconds);
    {
        std::lock_guard<std::mutex> lk(g_mx);
        g_objects = std::move(found);
        g_haveObjects = true;
    }
    g_searching = false;
    return 0;
}

void StartSearch() {
    if (g_searching.exchange(true)) return;
    if (HANDLE t = CreateThread(nullptr, 0, Search, nullptr, 0, nullptr)) CloseHandle(t);
    else g_searching = false;
}

void Scaled(const float* from, float k, float* out) {
    for (int i = 0; i < camdata::kFloats; ++i) out[i] = from[i] * k;
}

// The numbers found put back, where our zoom is still there (the game may have reused an object meanwhile).
void Release(const char* why) {
    size_t back = 0, changed = 0;
    float now[camdata::kFloats];
    for (const Obj& o : g_written) {
        if (!camdata::Read(o.addr, now) || std::memcmp(now, o.wrote, sizeof now) != 0) {
            ++changed;
            continue;
        }
        if (camdata::Write(o.addr, o.found)) ++back;
    }
    if (!g_written.empty()) LOG("zoom: off (%s): %zu camera object(s) put back, %zu changed meanwhile (left)", why, back, changed);
    g_written.clear();
    if (g_held) camhold::Give();
    g_held = false;
    g_takenAt = 0;
    g_applied = 1.0f;
    g_started = false;
}

// The zoom written: the first time, what each object holds is kept; after that only objects still holding our last
// numbers are changed.
void Apply() {
    size_t failed = 0;
    if (!g_started) {
        std::vector<uintptr_t> objects;
        {
            std::lock_guard<std::mutex> lk(g_mx);
            objects = g_objects;
        }
        for (uintptr_t a : objects) {
            Obj o{a, {}, {}};
            if (!camdata::Read(a, o.found)) {
                ++failed;
                continue;
            }
            Scaled(o.found, g_want, o.wrote);
            if (!camdata::Write(a, o.wrote)) {
                ++failed;
                continue;
            }
            g_written.push_back(o);
        }
        g_started = true;
    } else {
        float now[camdata::kFloats];
        for (size_t i = 0; i < g_written.size();) {
            Obj& o = g_written[i];
            float next[camdata::kFloats];
            Scaled(o.found, g_want, next);
            if (!camdata::Read(o.addr, now) || std::memcmp(now, o.wrote, sizeof now) != 0 || !camdata::Write(o.addr, next)) {
                ++failed;  // changed by the game meanwhile: left alone
                g_written.erase(g_written.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            std::memcpy(o.wrote, next, sizeof next);
            ++i;
        }
    }
    g_applied = g_want;
    LOG("zoom: the camera's distance x %.2f (%zu camera object(s), %zu not changed)", g_applied, g_written.size(), failed);
}

}  // namespace

void Wheel(float notches) {
    if (notches == 0.0f) return;
    float k = g_want * std::pow(kNotchShare, notches);
    k = std::clamp(k, kMinFactor, kMaxFactor);
    if (std::fabs(k - 1.0f) < kSnapShare) k = 1.0f;
    g_want = k;
}

float Factor() { return g_applied; }

void Frame(bool active, const std::string& page, unsigned loadings) {
    if (loadings != g_loadings) {  // a loading screen: the objects may be new
        g_loadings = loadings;
        Release("a loading screen");
        std::lock_guard<std::mutex> lk(g_mx);
        g_objects.clear();
        g_haveObjects = false;
        g_gaveUp = false;
        g_want = 1.0f;
    }
    if (!active || page != g_page) {
        if (g_held || !g_written.empty()) Release(active ? "another page is shown" : "the menu closed");
        g_want = 1.0f;
        g_page = page;
        g_loggedBusy = false;
        if (!active) return;
    }
    if (g_want == 1.0f) {
        if (g_held || !g_written.empty()) Release("back to the game's distance");
        return;
    }
    if (g_gaveUp || (g_started && g_want == g_applied)) return;
    bool have;
    {
        std::lock_guard<std::mutex> lk(g_mx);
        have = g_haveObjects;
    }
    if (!have) {
        StartSearch();
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (!g_held) {
        if (OldCameraEditor()) {
            if (!g_loggedBusy) LOG("zoom: the Third Person Camera Editor installed is older than 0.2.0 (no camera hold): no zoom");
            g_loggedBusy = true;
            return;
        }
        if (g_lastTry && now - g_lastTry < kTakeRetryMs) return;
        g_lastTry = now;
        if (!camhold::Take(kWho)) {
            std::string who;
            camhold::HeldByOther(&who);
            if (!g_loggedBusy) LOG("zoom: %s holds the camera: no zoom until it gives it back", who.c_str());
            g_loggedBusy = true;
            return;
        }
        g_held = true;
        g_takenAt = now;
        return;
    }
    if (now - g_takenAt < kSettleAfterTakeMs) return;
    Apply();
    if (g_written.empty()) {
        LOG("zoom: no camera object could be changed: no zoom until the next loading screen");
        g_gaveUp = true;
        Release("nothing written");
    }
}

}  // namespace zoom
