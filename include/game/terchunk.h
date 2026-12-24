#ifndef GAME_TERCHUNK_H
#define GAME_TERCHUNK_H
// terchunk.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitTerrainChunks(void);
void FreeTerChunks(void);
void DrawTerChunks(void);
void UpdateTerrainChunkStreaming(void);
void DrawVisibleTerChunks(void);
void RequestTerChunkPrefetch(const ValVec3* pos);
int CountLoadingTerChunks(void);
}

#endif
