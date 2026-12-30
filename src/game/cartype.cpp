// Car type helpers: subsystem start/stop and CarTypeIsReal.
// Called by: carinfo, interlude, race, recordmgr.
#include "game/carsetup.h"
#include "game/common.h"
#include "game/lightset.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/raceopts.h"
#include "game/cartypes.h"



// Resets tires for all four player slots and zeros all 32 car tweaks.
void ResetTiresAndTweaks(void) {
    ResetAllPlayerTires();
    ClearCarTweaks();
}

// Calls CarSetupEnd and then LightSetEnd. Both are empty in this build.
void CarTypeEnd(void) {
    CarSetupEnd();
    LightSetEnd();
}

// Whether a car of type counts as real: player, computer and remote yes, a trailer no, kCarExtra when opts (the
// world's when 0) has flag 1.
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
