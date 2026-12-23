#ifndef GAME_CHUNKS_H
#define GAME_CHUNKS_H
// Loads reusable scene pieces and updates spinning parts.
#include "game/common.h"

// A set of flying pieces; chunks.cpp has the kinds.
class Chunks {
public:
    virtual ~Chunks(void) {}
    virtual void Reset(void) = 0;
    virtual void Update(void) = 0;
    virtual void Draw(void) = 0;
    virtual void Spawn(const ValVec3* pos, const ValVec3* vel, int slot, int a) = 0;
};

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
