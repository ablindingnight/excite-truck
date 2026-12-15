#ifndef GAME_UIAPI_H
#define GAME_UIAPI_H
// uiapi.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void UIHideGroup(s32 group);
void UIShowGroup(s32 group);
void PlayUISound(s32 sound_index);
f32 GetUIFrameTime(void);
void UISetMenuIndex(s32 menu_index);
s32 UIGetMenuIndex(void);
void UIDisableGroup(s32 group);

#ifdef __cplusplus
}
#endif

#endif
