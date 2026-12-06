#pragma once
// The Mod Menu's own settings (ModMenu.ini). The menu shows them like any mod's: through
// plugins\ModMenu\Mod Menu.ini and the ModMenu_GetSettings export.
#include <windows.h>

#include <string>
#include <vector>

#include "ModMenuAPI.h"

struct OwnConfig {
    bool enabled = true;
    int key = VK_END;              // opens / closes the menu (in play, or while a game menu is open)
    bool inPlay = true;            // the key also opens the menu during play (outside the game's menus)
    float pointerSpeed = 1.0f;     // the menu's own pointer during play: screen pixels per mouse step at 1080p
    float dragSpeed = 0.5f;        // how fast a dragged number changes (1 = ImGui's speed; Shift = slower still)
    float scrollRows = 2.5f;       // setting rows the mouse wheel scrolls per notch
    bool button = true;            // a MODS button on the Esc menu
    float buttonX = 0.84f;         // the button's top-left corner and size (shares of the screen)
    float buttonY = 0.05f;
    float buttonWidth = 0.12f;
    float buttonHeight = 0.045f;
    float width = 0.50f;           // the window's size (shares of the screen)
    float height = 0.72f;
    float fontSize = 0.020f;       // text height (share of the screen height)
    bool drawCursor = false;       // the menu draws its own mouse pointer (always during play)
    float editWidth = 0.62f;       // the editing view: one page in a low window, the middle of the screen free
    float editHeight = 0.30f;      //   (size as shares of the screen)
    float editX = 0.50f;           //   where its bottom-middle point sits (shares of the screen)
    float editY = 0.985f;
    float editOpacity = 0.85f;     //   its background (1 = solid)
    float editScrollRows = 1.0f;   //   rows the mouse wheel scrolls per notch there
    std::wstring font = L"segoeuib.ttf";  // read once at start
};

namespace ownconfig {
// Reads ModMenu.ini (writing it with defaults when missing; adding keys a newer version introduced).
OwnConfig Load(const std::wstring& path);
// Re-reads one setting after the menu wrote it.
void Reload(OwnConfig& c, const char* section, const char* key);
// The settings for the ModMenu_GetSettings export.
const std::vector<ModMenuSetting>& Describe();
}  // namespace ownconfig
