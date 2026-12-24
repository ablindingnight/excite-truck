#ifndef GAME_UIANIME_H
#define GAME_UIANIME_H
// uianime.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void InitUiAnime(void);
void ResetUiAnime(void);
void PushUiAnimeState(void);
void PopAnimState(void);
void UiAnimeMarkWidgetStyle(int i);
void SetUiAnimeReverse(void);
void SetPendingUiAnimeReverse(void);
int IsUiAnimeForward(void);
void SetUiAnimeForward(void);
void SetUiAnimFile(const char* name);
void UiAnimeTick(int which, f32* out, f32 t);
void LoadUiAnimsForLayout(const char* name);
void StartSpecialUiAnime(const char* name);
void StopSpecialUiAnime(const char* name);
int GetSpecialUiAnimeState(const char* name);
void FinishUiAnimsForLayout(void);
}

static inline int AdvanceMenu(void) {
    SetUiAnimeForward();
    return 1;
}

#endif
