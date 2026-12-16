#ifndef GAME_VIDSETUP_H
#define GAME_VIDSETUP_H
// vidsetup.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern s32 gLayoutWidth;

extern s32 gLayoutHeight;

extern s32 gScreenWidth;
extern s32 gScreenHeight;

#ifdef __cplusplus
extern "C" {
#endif

int SetFogEnabled(int on);
void FinishVideoFrame(void);
void StoreAndSetFogRange(f32 r, f32 g, f32 b);

void GetFogRange(f32* r, f32* g, f32* b);
void InitVideo(int unused);
void ShutdownVideo(void);
void VidClearGlare(void);
void VidInitGlare(int n);
void VidSetGlarePower(int i, f32 power);

#ifdef __cplusplus
}
#endif

#endif
