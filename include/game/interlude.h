#ifndef GAME_INTERLUDE_H
#define GAME_INTERLUDE_H
// interlude.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct CamView;

#ifdef __cplusplus
extern "C" {
#endif

int IsInterludePlaying(void);

int ApplyInterludeCamera(CamView* view, int idx);
void ApplyInterludeFade(s32* alpha);
void ClearInterludeState(void);
void DrawInterludeEditor(void);
void FreeInterludeActionList(void);
int HandleInterludeKey(int key);

void InitInterlude(void);
void ResetInterlude(void);
void UpdateInterludeAiOrders(void);
void UpdateInterludeMessage(void);
void debug_event(void);

#ifdef __cplusplus
}
#endif

#endif
