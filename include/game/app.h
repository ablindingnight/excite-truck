#ifndef GAME_APP_H
#define GAME_APP_H
// The application layer (app.cpp): its functions, as it defines them.
#include "game/common.h"

int ParseCommandLine(const char* args);
void AppMain(void);
void SetDirectToTrackName(const char* name);

#endif
