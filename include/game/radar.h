#ifndef GAME_RADAR_H
#define GAME_RADAR_H
// radar.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

class ILayout;

extern "C" {
void DrawRadar(ILayout* layout, s32 tex, int self, f32 range);
}

#endif
