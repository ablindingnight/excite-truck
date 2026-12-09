// Track graph hooks (0x801FC8A8-0x801FC914): loads "track.grf" and forwards the graph's lifecycle calls.
// Names are guesses apart from the file name.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
void fn_801EBEF4(f32 scale);
void LoadGrafResource(const char* name);
void UnloadGrafResource(void);
void PrepareGroundForView(void);
void DrawTrackGraf(void);
}


extern "C" {

void LoadTrackGraf(void) {
    fn_801EBEF4(2.0f);
    LoadGrafResource("track.grf");
}

void fn_801FC8D8(void) { UnloadGrafResource(); }

int fn_801FC8DC(void*) {
    LoadTrackGraf();
    return 1;
}

void fn_801FC900(void) { fn_801FC8D8(); }

void fn_801FC904(void) { PrepareGroundForView(); }

void fn_801FC908(int) { DrawTrackGraf(); }

}  // extern "C"
