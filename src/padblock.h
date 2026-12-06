#pragma once
// Keeping the gamepad from the game while the menu is open during play: the game reads the pad through XInput, and
// while blocked it is told the pad is idle (no buttons, triggers or sticks). Survival Mode's gamepad module hooks the
// same function for its combos; the hooks chain.
#include <windows.h>

namespace padblock {

// On: the game sees an idle pad. The first call with true hooks XInputGetState in every XInput DLL the game has
// loaded (late, so this hook runs before any other plugin's and its idle pad is what the game gets).
void SetBlocked(bool on);

// While one of these lives on a thread, XInput calls on that thread see the real pad (the menu's own reads).
struct RawScope {
    RawScope();
    ~RawScope();
};

}  // namespace padblock
