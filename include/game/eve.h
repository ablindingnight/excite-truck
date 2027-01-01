#ifndef GAME_EVE_H
#define GAME_EVE_H
// Track and contest lists used by the menus and race setup in eve.cpp.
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

// On a mode change, this unloads the current eves unless the current mode is kEveNone. It loads the saved
// mode's eves unless that mode is kEveNone.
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
