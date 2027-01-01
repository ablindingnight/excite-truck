// Runs but does nothing: these steps add no work during setup, reset or cleanup for computer drivers,
// while tracking nearby trucks or when asked to resume physics. The game tracks player trucks too.
// Unused: the game never selects the extra display. It would draw nothing and handle no keys.
// Talks to: aidriver, gameloop, physics.
#include "game/aistub.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"


// Runs but does nothing: ignores the full number of trucks on the starting grid.
// Unused: extra entries would count too, but the game puts no extras on the grid.
void OnAiGridSetup(int n) {}

// Runs but does nothing: cleanup reaches this step before deleting the tracking records for individual trucks.
void OnAiRaceDataFreed(void) {}

// Runs but does nothing: race reset has already rebuilt the information used to find nearby trucks.
void OnAiRaceReset(void) {}

// Unused: the game never selects this display. It would draw nothing.
void AiStubModeDraw(void) {}

// Unused: this would leave every key for the game's usual input checks.
int AiStubModeKey(int) { return 0; }

// Runs but does nothing: a race reset starts tracking the truck before this step. After this step the
// game schedules a fresh start for the next tracking update.
void OnAiCarActivated(s32 idx) {}

// Runs but does nothing: before this step each tracking update clears any request to restart tracking.
// The game continues tracking the truck even when there was no request.
void OnAiCarDeactivated(s32 idx) {}

// Runs but does nothing: the game has asked to resume physics. A finished replay can still block that request.
void OnAiPhysicsResumed(void) {}
