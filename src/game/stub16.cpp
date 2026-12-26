// A stripped unit: 21 C-linkage network and race hooks with empty bodies or fixed return values, and its statics.
// Called by: app, carinfo, escape, gamedo, gameloop, garage, netcar, phystask, springcar, trackmusic, voldash, world.
#include "game/common.h"

struct RaceSetup;

class CarBody;
#include "game/stub16.h"
#include "game/moduletag.h"
#include "game/halfblack.h"


// The StackAlloc overflow message (bonemgr's inline StackAlloc::Alloc prints it). That this stripped unit owns it is
// unproven.
extern char gStackAllocOutOfMemoryFormat[] = "StackAlloc(%s:%d)::insufficient memory (max %dK)";

void SpringCarInit(CarBody*, s32) {}

void SpringCarDestroy(CarBody*) {}

void NetCarInit(CarBody*, s32) {}

void NetCarDestroy(CarBody*) {}

void NetworkInit(void) {}

void NetworkShutdown(void) {}

void NetworkRequestRaceExit(void) {}

void NetworkRequestRaceRestart(int) {}

int GetHeapMarkExtra(void) { return 0; }

void NetworkResetRace(void) {}

int IsNetworkSessionActive(void) { return 0; }

int IsNetworkHost(void) { return 0; }

void NetworkRaceBegin(void) {}

void NetworkRaceEnd(void) {}

int IsRemoteCarConnected(int) { return 0; }

void NetworkPhysicsPreStep(void) {}

void NetworkPhysicsPostStep(void) {}

void OnWorldBegin(RaceSetup*) {}

void OnWorldEnd(void) {}

void Stub16ModeDraw(void) {}

Blend* GetNetCarBlend(void) { return 0; }
