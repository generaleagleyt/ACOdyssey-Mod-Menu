#include "menuevents.h"

namespace gameevents {

// Class name, the stand-in game's constructor (TestHost, shared with Survival Mode), [destructor instead, log label].
const Watch kMenuEvents[kKindCount] = {
    {"OnEnterMenuEvent", "SurvivalTest_MenuEnterCtor"},
    {"OnExitMenuEvent", "SurvivalTest_MenuExitCtor"},
    {"OnEnteredMainMenuEvent", "SurvivalTest_MainMenuEnteredCtor"},
    {"OnExitedMainMenuEvent", "SurvivalTest_MainMenuExitedCtor"},
    {"ReturnToTitleScreenEvent", "SurvivalTest_ReturnToTitleCtor"},
    {"BladePage", "SurvivalTest_EscPageCtor", false, "Esc menu opened"},
    {"BladePage", "SurvivalTest_EscPageDtor", true, "Esc menu closed"},
    {"StartLoadingEvent", "SurvivalTest_LoadStartCtor"},
    {"WorldTransitionEndEvent", "SurvivalTest_WorldTransitionEndCtor"},
};

}  // namespace gameevents
