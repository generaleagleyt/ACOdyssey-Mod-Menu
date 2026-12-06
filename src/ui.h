#pragma once
#include <windows.h>

#include <string>

#include "ownconfig.h"

namespace ui {
// menuFolder = plugins\ModMenu\ (menu files); pluginsDir = where Ini= paths start.
void Init(const std::wstring& menuFolder, const std::wstring& pluginsDir);
// Once per frame, inside the ImGui frame: watches the game's menus, draws the MODS button and the window.
void Frame(OwnConfig& cfg, HWND hwnd);
// False = the game's "control is back after loading" event isn't watched: loading screens then never block the menu.
void SetLoadingEndKnown(bool known);
bool IsOpen();
// ModMenu_Refresh (any thread): read that mod's values again on the next frame (NULL / "" = every mod).
void RequestRefresh(const char* modName);
}  // namespace ui
