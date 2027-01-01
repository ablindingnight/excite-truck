#ifndef GAME_CONTROLS_H
#define GAME_CONTROLS_H
// The front end sets up controller bindings and driving options here. The old binding editor is unused.
#include "game/common.h"

void ShowControlsMenu(int controller);
int GetControllerConfig(void);
void SetControllerConfig(int value);
void InitDrivingOptions(void);
void ResetAllControls(void);
const char* GetControllerConfigName(int index);

#endif
