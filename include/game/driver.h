#ifndef GAME_DRIVER_H
#define GAME_DRIVER_H
// driver.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

int GetNumPlayers(void);
void ClearPlayer(int slot);
void SetPlayerName(const char* name, int slot);
void SetPlayer(int slot, s32 id, s32 vehicle, u32 color);
void SetNumPlayers(int n);

void DriverInit(void);
void DriverShutdown(void);
const char* GetBaseChassisName(const char* chassis);
int GetNumDrivers(void);
int GetNumVehicles(void);
int IsPlayerDriver(s32 id, int slot);
void SetDriverColor(s32 id, u32 color);
void SetListDriverColor(s32 id, u32 color);
void SetPlayerDriver(s32 id, int slot);

#endif
