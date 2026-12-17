#ifndef GAME_POPUP_H
#define GAME_POPUP_H

class IOverlayCmd;
// popup.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void LoadPopupDefinitions(void);
void ClearPopupResources(void);
void SavePopupSeenFlags(void);
void UpdatePopupPause(void);
int IsPopupActive(void);
int TryShowPopup(int id, int sound);
int DrawPopup(void);
int HandlePopupInput(int key);
void QueuePopup(const char* arg, const char* text, void (*draw)(const char*, const char*), IOverlayCmd* drawer);
}

#endif
