#ifndef GAME_POPUP_H
#define GAME_POPUP_H

class IOverlayCmd;
// popup.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int TryShowPopup(int id, int sound);

void QueuePopup(const char* arg, const char* text, void (*draw)(const char*, const char*), IOverlayCmd* drawer);
#ifdef __cplusplus
}
#endif

#endif
