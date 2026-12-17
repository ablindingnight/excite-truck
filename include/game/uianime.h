#ifndef GAME_UIANIME_H
#define GAME_UIANIME_H
// uianime.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void UiAnimeTick(int which, f32* out, f32 t);
void SetUiAnimeForward(void);
void StartSpecialUiAnime(const char* name);

#ifdef __cplusplus
}
#endif

static inline int AdvanceMenu(void) {
    SetUiAnimeForward();
    return 1;
}


#ifdef __cplusplus
extern "C" {
#endif
int GetSpecialUiAnimeState(const char* name);
void SetUiAnimFile(const char* name);
void StopSpecialUiAnime(const char* name);
void InitUiAnime(void);
int IsUiAnimeForward(void);
void LoadUiAnimsForLayout(const char* name);
void PopAnimState(void);
void PushUiAnimeState(void);
void ResetUiAnime(void);
void SetPendingUiAnimeReverse(void);
void SetUiAnimeReverse(void);
void UiAnimeMarkWidgetStyle(int i);
#ifdef __cplusplus
}
#endif

#endif
