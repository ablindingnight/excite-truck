#ifndef GAME_UIAPI_H
#define GAME_UIAPI_H
// uiapi.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void UIHideGroup(s32 arg0);
void UIShowGroup(s32 arg0);
void PlayUISound(s32 arg0);
f32 GetUIFrameTime(void);
void UISetMenuIndex(s32 arg0);
s32 UIGetMenuIndex(void);
void UIDisableGroup(s32 arg0);

#ifdef __cplusplus
}
#endif

#endif
