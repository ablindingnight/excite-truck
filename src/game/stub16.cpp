// A stripped unit: 21 C-linkage network and race hooks with empty bodies or fixed return values, and its statics.
// Called by: app, carinfo, escape, gamedo, gameloop, garage, netcar, phystask, springcar, trackmusic, voldash, world.
#include "game/common.h"

struct RaceSetup;

class CarBody;
#include "game/stub16.h"
#include "game/moduletag.h"
#include "game/halfblack.h"


// StackAlloc passes this format to GamePanic on overflow. The Wii panic path displays no message.
extern char gStackAllocOutOfMemoryFormat[] = "StackAlloc(%s:%d)::insufficient memory (max %dK)";

// Provides an empty player and AI car hook between body and controller initialization.
void SpringCarInit(CarBody*, s32) {}

// Does nothing before the spring car stops and deletes its controller.
void SpringCarDestroy(CarBody*) {}

// Unused because races create no net cars. Would add no setup after the home transform reset.
void NetCarInit(CarBody*, s32) {}

// Unused because races create no net cars. Would do nothing before packet storage is freed.
void NetCarDestroy(CarBody*) {}

// Provides an empty network startup hook before application resources load.
void NetworkInit(void) {}

// Unused because the front end loops. Would do nothing after application resource cleanup.
void NetworkShutdown(void) {}

// Unused client exit request. The escape menu ends the local race without sending anything.
void NetworkRequestRaceExit(void) {}

// Unused host restart request. The escape menu restarts physics locally instead of passing 2 here.
void NetworkRequestRaceRestart(int) {}

// Supplies zero for the extra reading stored alongside the two heap usage figures.
int GetHeapMarkExtra(void) { return 0; }

// Provides an empty network reset hook after the per-car physics message history names are cleared.
void NetworkResetRace(void) {}

// Reports no network session, keeping race controls, menu handling and physics timing on their local paths.
int IsNetworkSessionActive(void) { return 0; }

// Unused host test that would return false. Both escape menu choices take the no-session branch first.
int IsNetworkHost(void) { return 0; }

// Does nothing between initial game mode selection and MemForbidWhenDisabled at race start.
void NetworkRaceBegin(void) {}

// Provides an empty network end hook before the race camera choices are saved.
void NetworkRaceEnd(void) {}

// Unused because no remote car is entered. Would report disconnected when testing whether the car is driven.
int IsRemoteCarConnected(int) { return 0; }

// Provides an empty network hook before green flag processing, even on paused ticks.
void NetworkPhysicsPreStep(void) {}

// Does nothing after lap crossing processing, even when the physics frame will not advance.
void NetworkPhysicsPostStep(void) {}

// Leaves the race setup unchanged after track objects are initialized and before heightfield startup.
void OnWorldBegin(RaceSetup*) {}

// Does nothing between freeing race AI data and releasing the fabric managers.
void OnWorldEnd(void) {}

// Unused draw hook in game mode 17. It has no drawing commands.
void Stub16ModeDraw(void) {}

// Unused without net cars. A linked car with first cleared would dereference this null result to copy the blend.
Blend* GetNetCarBlend(void) { return 0; }
