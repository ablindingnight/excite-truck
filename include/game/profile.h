#ifndef GAME_PROFILE_H
#define GAME_PROFILE_H
// profile.cpp's functions that other files call, as it defines them.
#include "game/common.h"

void InitializeProfileSlot(void);
void SelectAndLoadProfile(void);
int RunDemoProfileMenu(void);
void ShowSoundtrackMenu(void);  // empty in the shipped game

#endif
