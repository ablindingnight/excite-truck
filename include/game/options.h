#ifndef GAME_OPTIONS_H
#define GAME_OPTIONS_H
// options.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void GetOrSetOptionFloat(int section, const char* name, f32* setting);
void SyncOptionBool(int section, const char* name, bool* setting);
void SetOptionFloatValue(int section, const char* name, f32 setting);
void SetOptionBooleanValue(int section, const char* name, bool setting);


int RegisterOptionCallback(const char* name, void(*fn)(void));
void RemoveOptionCallback(int i, void(*fn)(void));
int AreOptionsLoaded(void);
void CheckForLeakedCallbacks(void);
void LoadOptionString(int section, const char* name, char* buf, int size);
void LoadOptionsFile(void);
void OptionsDefault(int section);
void SetOptionInt(int section, const char* name, s32 setting);
void SyncOptionInt(int section, const char* name, s32* setting);
void SetOptionString(int section, const char* name, const char* text);
#ifdef __cplusplus
}
#endif

#endif
