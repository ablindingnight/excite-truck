// A stripped unit (0x80265D38-0x80265DCC): 21 empty virtual stubs and its statics. Names are guesses.
#include "game/common.h"

struct RaceSetup;

class CarBody;
#include "game/stub16.h"
#include "game/moduletag.h"
#include "game/halfblack.h"


// The StackAlloc overflow message (bonemgr's inline StackAlloc::Alloc prints it). Retail places it in this unit's
// .data, between credits and cammgr; ownership by this stripped unit is inferred from that position (unproven).
extern char gStackAllocOutOfMemoryFormat[] = "StackAlloc(%s:%d)::insufficient memory (max %dK)";

extern "C" {

void SpringCarInit(CarBody*, s32) {}

void SpringCarDestroy(CarBody*) {}

void NetCarInit(CarBody*, s32) {}

void NetCarDestroy(CarBody*) {}

void fn_80265D48(void) {}

void fn_80265D4C(void) {}

void NetworkRequestRaceExit(void) {}

void NetworkRequestRaceRestart(int) {}

int fn_80265D58(void) { return 0; }

void fn_80265D60(void) {}

int IsNetworkSessionActive(void) { return 0; }

int IsNetworkHost(void) { return 0; }

void fn_80265D74(void) {}

void fn_80265D78(void) {}

int IsRemoteCarConnected(int) { return 0; }

void fn_80265D84(void) {}

void fn_80265D88(void) {}

void OnWorldBegin(RaceSetup*) {}

void OnWorldEnd(void) {}

void Stub16ModeDraw(void) {}

Blend* fn_80265D98(void) { return 0; }

}  // extern "C"
