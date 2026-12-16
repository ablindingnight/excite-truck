// Car type helpers (0x80279464-0x8027953C): subsystem start/stop and CarTypeIsReal. Names are guesses apart
// from the message.
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/raceopts.h"
#include "game/cartypes.h"

extern "C" {
void ResetAllPlayerTires(void);
void LightSetEnd(void);
void ClearCarTweaks(void);
void CarSetupEnd(void);
}



extern "C" {

void ResetTiresAndTweaks(void) {
    ResetAllPlayerTires();
    ClearCarTweaks();
}

void CarTypeEnd(void) {
    CarSetupEnd();
    LightSetEnd();
}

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

}  // extern "C"
