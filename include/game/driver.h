#ifndef GAME_DRIVER_H
#define GAME_DRIVER_H
// Driver and vehicle lists, player assignments and profile paint choices in driver.cpp.
#include "game/common.h"

struct VehicleInfo;
struct DriverInfo;
struct VehicleColor;
struct PlayerLook;

void DriverInit(void);
void DriverShutdown(void);
int GetNumDrivers(void);
int GetNumVehicles(void);
VehicleInfo* GetDriverVehicle(s32 id);
const char* GetBaseChassisName(const char* chassis);
VehicleInfo* FindVehicleByFlags(u32 mask, int n);
DriverInfo* GetPlayerDriver(int slot);
VehicleInfo* GetPlayerVehicle(int slot);
int GetNumPlayers(void);
void SetNumPlayers(int n);
int IsPlayerDriver(s32 id, int slot);
void SetPlayerDriver(s32 id, int slot);
void SetDriverColor(s32 id, u32 color);
void SetListDriverColor(s32 id, u32 color);
void SetPlayer(int slot, s32 id, s32 vehicle, u32 color);
void SetPlayerName(const char* name, int slot);
void ClearPlayer(int slot);
void GetPlayerLook(PlayerLook* out, s32 vehicleId);
VehicleColor* GetVehicleColor(VehicleInfo* vehicle, int slot);

#endif
