#ifndef GAME_LOADING_H
#define GAME_LOADING_H
// loading.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

BOOL IsLoadingActive(void);

void GetTipsCamera(ValMatrix* out, f32* out_fov);
void DrawLoadingFull(void);
void DrawLoadingTextOnly(void);
BOOL IsLoadingDone(void);
BOOL IsLoadingFading(void);
BOOL IsLoading(void);
void LoadTipsSequence(void);
int LoadingDraw(void);
void LoadingFadeOut(void);

struct EventInfo;

void LoadingBegin(const EventInfo* info, s32 difficulty);
void LoadingFinish(void);
BOOL LoadingFrame(void);
int LoadingHandleKey(int key);
void LoadingInitHook(void);
void LoadingNop(void);
void LoadingShutdownHook(void);
void LoadingStop2(void);
void LoadingStop3(void);
void LoadingUpdate(void);

#endif
