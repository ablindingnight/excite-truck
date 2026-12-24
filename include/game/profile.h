#ifndef GAME_PROFILE_H
#define GAME_PROFILE_H
// profile.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void InitializeProfileSlot(void);
void SelectAndLoadProfile(void);
int RunDemoProfileMenu(void);
void ShowSoundtrackMenu(void);
}

#endif
