#ifndef GAME_OPTIONS_H
#define GAME_OPTIONS_H
// Shared option table (options.cpp). Sync calls can insert values. Loading the save chunk triggers callbacks.
#include "game/common.h"

int AreOptionsLoaded(void);
void LoadOptionsFile(void);
void OptionsDefault(int section);
void CheckForLeakedCallbacks(void);
void GetOrSetOptionFloat(int section, const char* name, f32* setting);
void SetOptionFloatValue(int section, const char* name, f32 setting);
void SyncOptionInt(int section, const char* name, s32* setting);
void SetOptionInt(int section, const char* name, s32 setting);
void SyncOptionBool(int section, const char* name, bool* setting);
void SetOptionBooleanValue(int section, const char* name, bool setting);
void LoadOptionString(int section, const char* name, char* buf, int size);
void SetOptionString(int section, const char* name, const char* text);
int RegisterOptionCallback(const char* name, void(*fn)(void));
void RemoveOptionCallback(int i, void(*fn)(void));

#endif
