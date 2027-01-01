// Keeps races local. The game always reports that there is no network session, even in Versus.
// Opening the pause, Sound or track music menu requests a pause in physics. Restart resets physics
// on this Wii. Quit ends the race, except in Tutorial where it returns to the lesson list.
// Race resets restart the physics clock. In normal real-time play the game catches up by at most eight
// physics steps each time it checks the clock. Network operations at truck setup and during a race do nothing.
// Unused: no race includes a remote truck. The connection test would always report disconnected.
// The extra memory reading for events and vehicle selection is always zero.
// Talks to: app, carinfo, escape, gamedo, gameloop, garage, netcar, phystask, springcar, trackmusic, voldash, world.
#include "game/common.h"

struct RaceSetup;

class CarBody;
#include "game/stub16.h"
#include "game/moduletag.h"
#include "game/halfblack.h"


// StackAlloc passes this format to GamePanic on overflow. The Wii panic path displays no message.
extern char gStackAllocOutOfMemoryFormat[] = "StackAlloc(%s:%d)::insufficient memory (max %dK)";

// Runs but does nothing: adds no setup between initializing the truck body and its driver.
void SpringCarInit(CarBody*, s32) {}

// Runs but does nothing: the game then stops and removes the truck's driver.
void SpringCarDestroy(CarBody*) {}

// Unused: no race includes a remote truck. This step would add nothing after resetting its home position and axes.
void NetCarInit(CarBody*, s32) {}

// Unused: no race includes a remote truck. This step would do nothing before the game frees the truck's saved updates.
void NetCarDestroy(CarBody*) {}

// Runs but does nothing: the game starts no network service before loading application resources.
void NetworkInit(void) {}

// Unused: the main menu loop keeps running. This would do nothing after application cleanup.
void NetworkShutdown(void) {}

// Unused: a client exit request would do nothing. Quit acts locally, including the return to lessons in Tutorial.
void NetworkRequestRaceExit(void) {}

// Unused: a host restart request would do nothing. The pause menu restarts physics locally.
void NetworkRequestRaceRestart(int) {}

// Supplies zero for the extra reading stored alongside the two heap usage figures.
int GetHeapMarkExtra(void) { return 0; }

// Runs but does nothing: adds no network reset after physics clears the truck message history names.
void NetworkResetRace(void) {}

// Reports no network session, keeping race controls, menu handling and physics timing on their local paths.
int IsNetworkSessionActive(void) { return 0; }

// Unused: the host test would always return false. Restart and Quit take the local path first.
int IsNetworkHost(void) { return 0; }

// Runs but does nothing: adds no network setup after the game selects the initial race controls.
void NetworkRaceBegin(void) {}

// Runs but does nothing: adds no network cleanup before the game saves the race camera choices.
void NetworkRaceEnd(void) {}

// Unused: no remote truck enters a race. The connection test would always report disconnected.
int IsRemoteCarConnected(int) { return 0; }

// Runs but does nothing: adds no network work before the green light check, even on paused ticks.
void NetworkPhysicsPreStep(void) {}

// Runs but does nothing: adds no network work after the lap crossing check, even on paused ticks.
void NetworkPhysicsPostStep(void) {}

// Runs but does nothing: leaves race setup unchanged between track object setup and ground setup.
void OnWorldBegin(RaceSetup*) {}

// Runs but does nothing: adds no cleanup between releasing the race AI and the fabric managers.
void OnWorldEnd(void) {}

// Unused: the game never selects this drawing option. It would draw nothing.
void Stub16ModeDraw(void) {}

// Unused: the game would supply no settings for blending a remote truck's predicted and received positions.
// Only a prediction on the first update that applies received controls after setup, or after waiting for the
// connection, would use fixed settings. Every later prediction would try to copy the missing settings,
// even when that first update skipped prediction.
Blend* GetNetCarBlend(void) { return 0; }
