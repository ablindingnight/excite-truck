#ifndef GAME_INTERLUDE_H
#define GAME_INTERLUDE_H
// interlude.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct CamView;

extern "C" {
void ClearInterludeState(void);
void InitInterlude(void);
void FreeInterludeActionList(void);
void ResetInterlude(void);
void debug_event(void);
void UpdateInterludeAiOrders(void);
int IsInterludePlaying(void);
int ApplyInterludeCamera(CamView* view, int idx);
void ApplyInterludeFade(s32* alpha);
void UpdateInterludeMessage(void);
void DrawInterludeEditor(void);
int HandleInterludeKey(int key);
}

#endif
