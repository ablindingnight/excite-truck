#ifndef GAME_TEDASH_H
#define GAME_TEDASH_H
// tedash.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void LoadTedashValues(void);
void FreeTedash(void);
void UpdateTedash(void);
void DrawTedash(void);
void AddTedashStat(const char* name, u32* value);
void EnterTedash(void);
void LeaveTedash(void);
}

extern bool gDebugGroundLayerDraw;

#endif
