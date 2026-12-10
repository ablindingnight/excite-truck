// Car type helpers (0x80279464-0x8027953C): subsystem start/stop and CarTypeIsReal. Names are guesses apart
// from the message.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/raceopts.h"
#include "game/cartypes.h"

extern "C" {
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void ResetAllPlayerTires(void);
void fn_802793AC(void);
void ClearCarTweaks(void);
void fn_80279D3C(void);
}



extern "C" {

void ResetTiresAndTweaks(void) {
    ResetAllPlayerTires();
    ClearCarTweaks();
}

void fn_80279488(void) {
    fn_80279D3C();
    fn_802793AC();
}

int CarTypeIsReal(int type, RaceOpts* car) {
    switch (type) {
    case kCarPlayer:
    case kCarComputer:
    case kCarRemote:
        return 1;
    case kCarTrailer:
        return 0;
    case kCarExtra:
        if (!car) {
            car = GetWorldRaceOpts();
        }
        return car->flags & 1;
    default:
        GamePanic("CarTypeIsReal: Unrecognized CarType: %d", type);
        return 0;
    }
}

}  // extern "C"
