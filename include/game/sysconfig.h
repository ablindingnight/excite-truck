#ifndef GAME_SYSCONFIG_H
#define GAME_SYSCONFIG_H
// sysconfig.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void InitializeSystemConfig(void);
void SystemConfigEnd(void);
void UpdateWpadSettings(void);
s32 GetSystemAspectRatio(void);
s32 GetConsoleSoundMode(void);
int IsProgressiveMode(void);
bool IsRumbleEnabled(void);
f32 GetWpadSpeakerVolume(void);
}

#endif
