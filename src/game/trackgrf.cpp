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

void UnloadTrackGraf(void) { UnloadGrafResource(); }

// Calls LoadTrackGraf and returns 1 without using the race setup or testing the load result.
int LoadTrackGrafForRace(RaceSetup*) {
    LoadTrackGraf();
    return 1;
}

void UnloadTrackGrafForRace(void) { UnloadTrackGraf(); }

void PrepareTrackGrafView(void) { PrepareGroundForView(); }

void DrawTrackGrafView(int) { DrawTrackGraf(); }
