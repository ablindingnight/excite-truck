// AI car spacing (0x80139044-0x801390B0): half the current league's car length plus a one-foot margin.
// Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"

#include "game/league.h"



extern "C" {

void fn_80139044(int*) {}

f32 GetAiCarHalfLength(void) { return 0.305f + GetLeague(-1)->carLen * 0.5f; }

}  // extern "C"


u32 lbl_8055E110 = ARGB(0xFF, 0xFF, 0, 0);
u32 lbl_8055E114 = ARGB(0xFF, 0xFF, 0, 0);
