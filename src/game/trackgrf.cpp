// Track graph hooks (0x801FC8A8-0x801FC914): loads "track.grf" and forwards the graph's lifecycle calls.
// Names are guesses apart from the file name.
// LoadTrackGraf / LoadTrackGrafForRace and UnloadTrackGraf; also the per-view prepare and draw forwarders.
// Talks to: graf; called from world.
#include "game/graf.h"
#include "game/common.h"
#include "game/moduletag.h"

struct RaceSetup;

extern "C" {
}


extern "C" {

void LoadTrackGraf(void) {
    SetGrafCullDistanceBias(2.0f);
    LoadGrafResource("track.grf");
}

void UnloadTrackGraf(void) { UnloadGrafResource(); }

int LoadTrackGrafForRace(RaceSetup*) {
    LoadTrackGraf();
    return 1;
}

void UnloadTrackGrafForRace(void) { UnloadTrackGraf(); }

void PrepareTrackGrafView(void) { PrepareGroundForView(); }

void DrawTrackGrafView(int) { DrawTrackGraf(); }

}  // extern "C"
