#ifndef GAME_GROUND_H
#define GAME_GROUND_H
// ground.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

// The legacy Hint names refer to the optional 16-bit flags output, not a cached triangle index.
// ProjectToGround clears those flags; the height samplers do not read them.
// Signed storage preserves the negative sentinels and the Wii callers' sign-extending loads.
void ResetGroundHint(s16* flags);
f32 GroundUpdateHeightHint(s16* flags, f32 x, f32 z);
f32 GetGroundHeightWithHint(s16* flags, f32 x, f32 z);
f32 GetGroundHeightKeepHint(const s16* flags, f32 x, f32 z);
int SnapToGroundWithHint(s16* flags, ValVec3* pos);
int SnapToGroundKeepHint(const s16* flags, ValVec3* pos);
int GetGroundAt(s16* flags, ValVec3* pos, ValVec3* normal, s32* material);
int QueryGroundAt(s16* flags, ValVec3* pos, ValVec3* normal, s32* material, f32 x, f32 z);
int ProjectPointToGround(s16* flags, const ValVec3* at, ValVec3* outPos, ValVec3* outNormal, s32* material, f32 maxDist);
int GetGroundAtXZ(const s16* flags, ValVec3* pos, ValVec3* normal, s32* material, f32 x, f32 z);
int GetGroundPointAndNormal(ValVec3* pos, ValVec3* normal, s32* material);
int SnapToGround(ValVec3* pos);
f32 GetGroundHeightNoHint(f32 x, f32 z);

void GetGroundHeightAt(f32 x, f32 z, f32* y, int fixed);

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void BeginProfileZone(const char*, const char*);
void EndProfileZone(void);
void BeginHeightDeforms(void);
void EndHeightDeforms(void);
void UpdateHeightDeforms(void);
#ifdef __cplusplus
}
#endif

#endif
