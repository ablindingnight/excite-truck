#ifndef GAME_CONTROLS_H
#define GAME_CONTROLS_H
// controls.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
void ShowControlsMenu(int controller);
int GetControllerConfig(void);
void SetControllerConfig(int value);
void InitDrivingOptions(void);
void ResetAllControls(void);
const char*GetControllerConfigName(int index);
}

#endif
