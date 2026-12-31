// Track graph hooks: loads "track.grf" and forwards the graph's lifecycle calls.
// LoadTrackGraf / LoadTrackGrafForRace and UnloadTrackGraf; also the per-view prepare and draw forwarders.
// Talks to: graf.
#include "game/graf.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/trackgrf.h"

struct RaceSetup;



// Requests a cull bias of 2 before loading track.grf. The setter stores 4 and a valid Graf load resets it to 1.
void LoadTrackGraf(void) {
    SetGrafCullDistanceBias(2.0f);
    LoadGrafResource("track.grf");
}

// Unloads the track graphics. With no track.grf, this shuts down ground visibility.
void UnloadTrackGraf(void) { UnloadGrafResource(); }

// Calls LoadTrackGraf and returns 1 without using the race setup or testing the load result.
int LoadTrackGrafForRace(RaceSetup*) {
    LoadTrackGraf();
    return 1;
}

// Runs the track graphics cleanup when the race world shuts down.
void UnloadTrackGrafForRace(void) { UnloadTrackGraf(); }

// Builds visible ground for the current view. In single view it also requests a water reflection if available.
void PrepareTrackGrafView(void) { PrepareGroundForView(); }

// Draws the prepared ground for the current view. The integer argument is ignored.
void DrawTrackGrafView(int) { DrawTrackGraf(); }
