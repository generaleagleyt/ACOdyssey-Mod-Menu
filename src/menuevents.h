#pragma once
// The game events the menu listens to, to know which game menus are open (the kit's gameevents module hooks them;
// an event's kind is its place in this list). Each line of the list in menuevents.cpp matches one name here.
#include "gameevents.h"

namespace gameevents {

enum Kind : int {
    MenuEnter,        // a menu opened (map, inventory...)
    MenuExit,         // a menu closed
    MainMenuEntered,  // the in-game menu hub opened (map, inventory...), NOT the title screen
    MainMenuExited,   // ...and closed
    ReturnToTitle,    // "quit to main menu" chosen
    EscPageOpened,    // the Esc menu (class BladePage) was built
    EscPageClosed,    // ...and deleted
    LoadingStarted,   // a loading screen began
    ControlBack,      // the player has control again after a loading screen (WorldTransitionEndEvent)
    kKindCount
};

extern const Watch kMenuEvents[kKindCount];

}  // namespace gameevents
