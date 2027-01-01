#ifndef GAME_RADAR_H
#define GAME_RADAR_H
// Draw the Crush radar for the truck the camera follows.
#include "game/common.h"

class ILayout;

void DrawRadar(ILayout* layout, s32 tex, int self, f32 range);

#endif
