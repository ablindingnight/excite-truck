#ifndef GAME_VERSION_H
#define GAME_VERSION_H
// Supplies the build description at startup and an empty step during race setup and cleanup.
#include "game/common.h"

// Runs but does nothing: the game makes no changes here when a track loads or closes.
extern "C" {
void fn_8000D878(void);
}

const char* GetBuildString(void);

#endif
