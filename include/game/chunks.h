#ifndef GAME_CHUNKS_H
#define GAME_CHUNKS_H
// Debris chunk systems (car, terrain, wood): the Chunks base, the calls efxman.cpp makes, and the makers that
// sparks.cpp and partemit.cpp use. TerrainChunks is not terchunk.cpp's TerrainChunk (streamed terrain) nor
// sparks.cpp's TerChunk (a surface's debris settings).
#include "game/common.h"

enum ChunkType { CHUNK_TYPE_CAR = 1, CHUNK_TYPE_TERRAIN = 2, CHUNK_TYPE_WOOD = 3 };

// A set of flying pieces; chunks.cpp has the kinds.
class Chunks {
public:
    // Leaves model cleanup to the concrete chunk system when the system is deleted.
    virtual ~Chunks(void) {}
    virtual void Reset(void) = 0;
    virtual void Update(void) = 0;
    virtual void Draw(void) = 0;
    virtual void Spawn(const ValVec3* pos, const ValVec3* vel, int groundFlags, int color) = 0;
};

void ClearChunkSystems(void);
void InitChunkSpins(void);
void EndChunkSpins(void);
void ResetChunkSystemList(void);
void ResetChunkSystems(void);
void UpdateChunkSystems(void);
void DrawAllChunkSystems(void);
Chunks* CreateDefaultChunkSystem(int type, const char* base, int inst, const char* remap);
Chunks* GetOrCreateChunkSystem(const char* name);
void ReleaseChunkSystem(Chunks* sys);

#endif
