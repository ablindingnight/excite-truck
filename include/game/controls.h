#ifndef GAME_CONTROLS_H
#define GAME_CONTROLS_H
// controls.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

const char*GetControllerConfigName(int index);
void ResetAllControls(void);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif

void InitDrivingOptions(void);
void ShowControlsMenu(int controller);
int GetControllerConfig(void);
void SetControllerConfig(int value);
#ifdef __cplusplus
}
#endif

#endif
