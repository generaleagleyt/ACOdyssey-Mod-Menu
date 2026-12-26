// ACO Mod Menu for Assassin's Creed Odyssey (Steam 1.5.6) - ASI plugin entry point.
// One in-game settings window (Esc menu > MODS, or End during play or in a game menu) for every mod that adds a menu file
// to plugins\ModMenu\. See docs\ for how mods add themselves.
#include <windows.h>

#include <string>

#include "ModMenuAPI.h"
#include "menuevents.h"
#include "input.h"
#include "log.h"
#include "overlay.h"
#include "ownconfig.h"
#include "startup.h"
#include "ui.h"

#define MODMENU_VERSION "1.2.0"

namespace {

OwnConfig g_cfg;
std::wstring g_dir;

DWORD WINAPI InitThread(LPVOID) {
    g_dir = startup::PluginDir();
    LOG("ACO Mod Menu %s starting", MODMENU_VERSION);
    g_cfg = ownconfig::Load(g_dir + L"ModMenu.ini");
    if (!g_cfg.enabled) {
        logx::Commit(g_dir + L"ModMenu.log");
        LOG("disabled in ModMenu.ini ([Menu] Enabled=0); doing nothing");
        return 0;
    }
    // Wait for a real game window (skips the launcher copy and the splash), up to 10 minutes.
    const HWND gameWindow = startup::WaitForGameWindow();
    if (!gameWindow) return 0;  // launcher copy: exits without ever writing the log
    logx::Commit(g_dir + L"ModMenu.log");
    LOG("game window found (%p)", gameWindow);
    Sleep(2000);  // let the game finish creating its renderer (and other plugins start)

    startup::HookSetupLock hookLock;
    input::Install();
    bool watched[gameevents::kKindCount];
    for (bool& w : watched) w = true;
    LOG("events: %d of %d game menu signals watched", gameevents::Install(gameevents::kMenuEvents, gameevents::kKindCount, watched),
        gameevents::kKindCount);
    ui::Init(g_dir + L"ModMenu\\", g_dir);
    ui::SetLoadingEndKnown(watched[gameevents::ControlBack]);
    const bool overlayOk = overlay::Install(nullptr, [](float, HWND hwnd) { ui::Frame(g_cfg, hwnd); }, g_cfg.font);
    hookLock.Release();
    if (!overlayOk) {
        LOG("overlay could not be installed; the menu can't be shown");
        return 0;
    }
    LOG("startup complete");
    return 0;
}

}  // namespace

// ---- Exports for other mods (see include\ModMenuAPI.h) ----
extern "C" __declspec(dllexport) int ModMenu_ApiVersion() { return MODMENU_API_VERSION; }
extern "C" __declspec(dllexport) int ModMenu_IsOpen() { return ui::IsOpen() ? 1 : 0; }
extern "C" __declspec(dllexport) void ModMenu_Refresh(const char* modName) { ui::RequestRefresh(modName); }
extern "C" __declspec(dllexport) int ModMenu_ShownPage(char* mod, int modSize, char* page, int pageSize) {
    return ui::ShownPage(mod, modSize, page, pageSize);
}

// ---- The Mod Menu's own settings, shown through the same interface as any mod's ----
extern "C" __declspec(dllexport) const char* ModMenu_ModVersion() { return MODMENU_VERSION; }
extern "C" __declspec(dllexport) int ModMenu_GetSettings(const ModMenuSetting** out) {
    const auto& list = ownconfig::Describe();
    *out = list.data();
    return static_cast<int>(list.size());
}
extern "C" __declspec(dllexport) void ModMenu_SettingChanged(const char* section, const char* key) {
    ownconfig::Reload(g_cfg, section, key);  // render thread, the same one that reads g_cfg
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        if (HANDLE t = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr)) CloseHandle(t);
    }
    return TRUE;
}
