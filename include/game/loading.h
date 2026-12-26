#ifndef GAME_LOADING_H
#define GAME_LOADING_H
// loading.cpp's functions that other files call, as it defines them.
#include "game/common.h"

struct EventInfo;

void LoadTipsSequence(void);
void LoadingStopForOverlays(void);
void GetTipsCamera(ValMatrix* out, f32* out_fov);
void LoadingUpdate(void);
int LoadingDraw(void);
int LoadingHandleKey(int key);
void LoadingBegin(const EventInfo* info, s32 difficulty);
void LoadingStopForLoadScreen(void);
void DrawLoadingFull(void);
void LoadingFinish(void);
void LoadingNop(void);
void DrawLoadingTextOnly(void);
BOOL IsLoadingWaiting(void);
BOOL IsLoading(void);
BOOL IsLoadingFading(void);
BOOL LoadingFrame(void);
BOOL IsLoadingDone(void);
void LoadingFadeOut(void);
void LoadingInitHook(void);
void LoadingShutdownHook(void);

#endif
