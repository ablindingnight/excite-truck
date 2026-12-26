#ifndef GAME_EVE_H
#define GAME_EVE_H
// eve.cpp's functions that other files call, as it defines them.
#include "game/common.h"
#include "game/evemode.h"

void LoadArcadeEves(void);
void LoadCareerEves(void);
void LoadDemoEves(void);
void LoadModeEves(int mode);
void UnloadEves(void);
int GetEveMode(void);
int GetNumTracks(void);
int GetNumEvents(void);
const char* GetEventDisplayName(int i);
int GetEventSizeClass(int i);

// Puts back the eve mode saved earlier, unloading the current eves and loading the saved mode's when they differ.
static inline void RestoreEventMode(const int* savedMode) {
    int cur = GetEveMode();
    if (*savedMode != cur) {
        if (cur != kEveNone) {
            UnloadEves();
        }
        if (*savedMode != kEveNone) {
            LoadModeEves(*savedMode);
        }
    }
}

#endif
