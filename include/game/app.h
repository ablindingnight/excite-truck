#ifndef GAME_APP_H
#define GAME_APP_H
// The kernel calls the parser and AppMain. The direct launch setter needs a switch absent on Wii startup.
#include "game/common.h"

int ParseCommandLine(const char* args);
void AppMain(void);
void SetDirectToTrackName(const char* name);

#endif
