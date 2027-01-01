#ifndef GAME_TEDASH_H
#define GAME_TEDASH_H
// The race loads and frees the terrain panel and can register drawing statistics.
// Unused: The Wii game never opens the editor or runs its controls.
#include "game/common.h"

void LoadTedashValues(void);
void FreeTedash(void);
void UpdateTedash(void);
void DrawTedash(void);
void AddTedashStat(const char* name, u32* value);
void EnterTedash(void);
void LeaveTedash(void);

extern bool gDebugGroundLayerDraw;

#endif
