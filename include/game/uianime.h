#ifndef GAME_UIANIME_H
#define GAME_UIANIME_H
// Menu transitions and named effects. Prepare tracks for the next window, push them on open and pop on close.
#include "game/common.h"

void InitUiAnime(void);
void ResetUiAnime(void);
void PushUiAnimeState(void);
void PopAnimState(void);
void UiAnimeMarkAnimIndex(int i);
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

// Clears the current UI animation's reverse flag and returns 1 to the menu callback.
static inline int AdvanceMenu(void) {
    SetUiAnimeForward();
    return 1;
}

#endif
