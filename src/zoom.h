#pragma once
// Bringing the game's camera closer or further while the menu is open during play: the mouse wheel over the game
// (not over the menu). The camera's place is data (kit camdata: one object per camera situation, 12 points each);
// the zoom scales every object's points toward the hero, under the kit's camera hold (camhold) so the Third Person
// Camera Editor doesn't take the zoom for the game's camera. The numbers found are put back when the menu closes,
// another page is shown, or a loading screen comes.
#include <windows.h>

#include <string>

namespace zoom {

// Wheel notches over the game: > 0 = closer.
void Wheel(float notches);

// Each frame (render thread). `active` = the menu is open during play; `page` = the page shown ("mod/page");
// `loadings` = loading screens seen so far.
void Frame(bool active, const std::string& page, unsigned loadings);

// The zoom now (1 = the game's own distance), for the menu's hint.
float Factor();

}  // namespace zoom
