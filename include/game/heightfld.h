#ifndef GAME_HEIGHTFLD_H
#define GAME_HEIGHTFLD_H
// heightfld.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int ProjectToGround(s16* flags, const ValVec3* in, ValVec3* out, ValVec3* normal, s32* mat);


f32 GetHeightfieldHeight(ValVec3* normal, f32 x, f32 z);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
f32 GetUndeformedGroundHeight(f32 x, f32 z);
void AddHeightDeform(f32* out, int fixed, f32 x, f32 z);
void ApplyHeightDeforms(void);
void ClearHeightDeforms(void);
void FreeTrackHeightfield(void);
f32 GetTerrainCarLightScale(s16, f32, f32);
void HeightfieldBegin(int fake);
void HeightfieldEnd(void);
void ResetHeightDeforms(void);
void SetHeightMorphSpeed(int i, f32 w);
void SetHeightMorphWeight(int i, f32 w);
#ifdef __cplusplus
}
#endif

#endif
