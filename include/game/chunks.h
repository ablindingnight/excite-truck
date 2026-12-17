#ifndef GAME_CHUNKS_H
#define GAME_CHUNKS_H
// Loads reusable scene pieces and updates spinning parts.
#include "game/common.h"

struct Chunks;

extern "C" {
void ClearChunkSystems(void);
void InitChunkSpins(void);
void EndChunkSpins(void);
void ResetChunkSystemList(void);
void ResetChunkSystems(void);
void UpdateSpinRotations(void);
void DrawAllChunkSystems(void);
Chunks* CreateDefaultChunkSystem(int type, const char* base, int inst, const char* remap);
Chunks* GetOrCreateChunkSystem(const char* name);
void ReleaseChunkSystem(Chunks* sys);
}

#endif
