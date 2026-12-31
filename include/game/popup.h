#ifndef GAME_POPUP_H
#define GAME_POPUP_H
// Declares the help popups' load, trigger, pause, input and draw functions; in the US game only the Tutorial's queued
// popups (popup 8) show (see popup.cpp's top).
// Implemented by popup.cpp; used by betarace, carbody, gameloop, overlay, phystask, and tutorial.

class IOverlayCmd;
// popup.cpp's functions that other files call, as it defines them.
#include "game/common.h"

void LoadPopupDefinitions(void);
void ClearPopupResources(void);
void SavePopupSeenFlags(void);
void UpdatePopupPause(void);
int IsPopupActive(void);
int TryShowPopup(int id, int sound);
int DrawPopup(void);
int HandlePopupInput(int key);
void QueuePopup(const char* arg, const char* text, void (*draw)(const char*, const char*), IOverlayCmd* drawer);

#endif
