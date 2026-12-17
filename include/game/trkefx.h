#ifndef GAME_TRKEFX_H
#define GAME_TRKEFX_H
// trkefx.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void InitTrackEffectTables(void);
void FreeTrackEffectTables(void);
ValueNode*FindTrackEffectNode(const char* name);
ValueTable* GetTrackEffectTable(int index);
}

#endif
