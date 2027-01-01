#ifndef GAME_PROFILE_H
#define GAME_PROFILE_H
// profile.cpp's functions that other files call (popwarn.cpp MenuDoDemo, uioptions.cpp), as it defines them. Only
// RunDemoProfileMenu runs in the US game; the other three never run (see profile.cpp's top).
#include "game/common.h"

void InitializeProfileSlot(void);
void SelectAndLoadProfile(void);
int RunDemoProfileMenu(void);
void ShowSoundtrackMenu(void);  // empty in the shipped game

#endif
