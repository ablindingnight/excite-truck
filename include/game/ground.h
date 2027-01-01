#ifndef GAME_GROUND_H
#define GAME_GROUND_H
// Track height, slope and material queries, and updates for objects on changing terrain.
#include "game/common.h"

// The legacy Hint names refer to the optional 16-bit flags output, not a cached triangle index.
// ProjectToGround clears those flags; the height samplers do not read them.
// Signed storage preserves the negative sentinels and the Wii callers' sign-extending loads.
void ResetGroundHint(s16* flags);
f32 GroundUpdateHeightHint(s16* flags, f32 x, f32 z);
void BeginProfileZone(const char*, const char*);
void EndProfileZone(void);
f32 GetGroundHeightWithHint(s16* flags, f32 x, f32 z);
int SnapToGroundWithHint(s16* flags, ValVec3* pos);
int GetGroundAt(s16* flags, ValVec3* pos, ValVec3* normal, s32* material);
int QueryGroundAt(s16* flags, ValVec3* pos, ValVec3* normal, s32* material, f32 x, f32 z);
int ProjectPointToGround(s16* flags, const ValVec3* at, ValVec3* outPos, ValVec3* outNormal, s32* material,
                         f32 maxDist);
f32 GetGroundHeightKeepHint(const s16* flags, f32 x, f32 z);
int SnapToGroundKeepHint(const s16* flags, ValVec3* pos);
int GetGroundAtXZ(const s16* flags, ValVec3* pos, ValVec3* normal, s32* material, f32 x, f32 z);
f32 GetGroundHeightNoHint(f32 x, f32 z);
int SnapToGround(ValVec3* pos);
int GetGroundPointAndNormal(ValVec3* pos, ValVec3* normal, s32* material);
void BeginHeightDeforms(void);
void EndHeightDeforms(void);
// Register an object's height where terrain changes move the ground, so the game can rewrite it each
// physics tick. Nothing is registered where no change affects the spot. With fixed set, as for pickups,
// measure the height offset from the current ground. Otherwise measure from the ground before any
// terrain changes. Keep up to three changes that would raise or lower this spot most at full strength.
// Each tick, update the height using the saved offset and the current strength of each change.
void AddGroundHeightDeform(f32 x, f32 z, f32* y, int fixed);
void UpdateHeightDeforms(void);

#endif
