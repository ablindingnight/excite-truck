#ifndef GAME_TERCHUNK_H
#define GAME_TERCHUNK_H
// Far terrain and the empty chunk list (terchunk.cpp).
#include "game/common.h"

void InitTerrainChunks(void);
void FreeTerChunks(void);
void DrawTerChunks(void);
void UpdateTerrainChunkStreaming(void);
void DrawVisibleTerChunks(void);
void RequestTerChunkPrefetch(const ValVec3* pos);
int CountLoadingTerChunks(void);

#endif
