#ifndef GAME_HEIGHTFLD_H
#define GAME_HEIGHTFLD_H
// heightfld.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int ProjectToGround(s16* flags, const ValVec3* in, ValVec3* out, ValVec3* normal, s32* material);


f32 GetHeightfieldHeight(ValVec3* normal, f32 x, f32 z);
#ifdef __cplusplus
}
#endif

#endif
