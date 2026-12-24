#ifndef GAME_HEIGHTFLD_H
#define GAME_HEIGHTFLD_H
// heightfld.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void FreeTrackHeightfield(void);
void HeightfieldBegin(int fake);
void HeightfieldEnd(void);
int ProjectToGround(s16* flags, const ValVec3* in, ValVec3* out, ValVec3* normal, s32* mat);
f32 GetTerrainCarLightScale(s16, f32, f32);
void SetHeightMorphWeight(int i, f32 w);
void SetHeightMorphSpeed(int i, f32 w);
void ResetHeightDeforms(void);
void ClearHeightDeforms(void);
f32 GetHeightfieldHeight(ValVec3* normal, f32 x, f32 z);
void AddHeightDeform(f32* out, int fixed, f32 x, f32 z);
void ApplyHeightDeforms(void);
f32 GetUndeformedGroundHeight(f32 x, f32 z);
f32 GetTerrainMorphSpeedAt(void* q, f32 x, f32 z);
void QueueTrackHeightfield(void);
int FindGroundLayersAt(void* q, f32 x, f32 z, int* out, f32 min_height, int capacity);
void OnHeightfieldFallback(int );
}

#endif
