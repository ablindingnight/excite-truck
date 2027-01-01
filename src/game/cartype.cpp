// Player and computer trucks both count as racers when the game prepares map icons and builds the results list.
// The map prepares icons through the last racer. The results list stops at the first truck that fails the test.
// Race setup assigns only player and computer trucks, so both checks cover the whole starting grid.
// Game startup resets four sets of tire presets and clears all 32 sets of truck adjustments.
// The game never reads those tire presets. Retry, Restart and replay skip this startup step.
// Unused: a remote truck would count and a trailer would not. An extra truck would count only in the special solo
// race setup that the game never uses. That setup would keep just one player truck.
// Talks to: race, lightset, carsetup, carinfo, recordmgr, interlude.
#include "game/carsetup.h"
#include "game/common.h"
#include "game/lightset.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/raceopts.h"
#include "game/cartypes.h"



// Resets four player records with four tire presets each and clears all 32 sets of truck adjustments.
void ResetTiresAndTweaks(void) {
    ResetAllPlayerTires();
    ClearCarTweaks();
}

// Unused: the title screen keeps the menu loop going. Shutdown would call the empty truck setup and lighting routines.
void CarTypeEnd(void) {
    CarSetupEnd();
    LightSetEnd();
}

// Counts player and computer trucks as racers. The results list supplies its own race options.
// Unused: the extra truck test would use the current race options if none were supplied.
// It would count an extra truck only under the special one-truck setup.
int CarTypeIsReal(int type, const RaceOpts* opts) {
    switch (type) {
    case kCarPlayer:
    case kCarComputer:
    case kCarRemote:
        return 1;
    case kCarTrailer:
        return 0;
    case kCarExtra:
        if (!opts) {
            opts = GetWorldRaceOpts();
        }
        return opts->flags & 1;
    default:
        GamePanic("CarTypeIsReal: Unrecognized CarType: %d", type);
        return 0;
    }
}
