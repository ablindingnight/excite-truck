// Arena control, race status, respawn, and results.
#ifndef GAME_AMASTER_H
#define GAME_AMASTER_H

#include "game/common.h"
#include "game/respawn.h"

class CarBody;
struct PlayerLook;
struct RaceSetup;
struct RaceStandings;
struct StatePacket;

#ifdef __cplusplus
extern "C" {
#endif
void InitializeArenaMaster(const RaceSetup* setup);
void LoadArenaMaster(void);
void ShutdownArenaMaster(void);
void ResetMasterState(void);
void UpdateArenaMaster(void);
void FillArenaStatus(StatePacket* p);
void DrawArenaOverlay(int player);
void DrawArenaReplayOverlay(int player);
int GetArenaOverlayFlags(int player);
void StartGreenFlag(void);
int HasGreenFlagStarted(void);
int IsPlayerDrivingCar(int car);
int IsCarRacing(int car);
int IsArenaDone(void);
void HandleCarContact(CarBody* car, CarBody* other_car, const ValVec3* contact, const ValVec3* hit);
void NotifyCarsCollided(int a, int b);
void RespawnArenaCar(int car);
void ApplyDamageFactor(int car, PlayerLook* look);
int FillArenaResults(RaceStandings* results);
void LockArenaResults(void);
void UnlockArenaResults(void);
int HandleMasterKey(int p, u16 key);
int DrawArenaPostRace(void);
void DrawArenaModels(void);
void DrawArenaEffects(void);
int DrawArenaPreRace(void);
int DrawArenaIntro(int player);
int DrawArenaTimesPage(void);
f32 GetArenaIntroTime(void);
int HasArenaPostRace(void);
int HasArenaPreRace(void);
f32 GetCarRumbleLevel(int i);
void SetCarRumbleLevel(int car_index, f32 rumble);
void DrawArenaPage(void);
void EnterArenaPage(void);
void LeaveArenaPage(void);
void UpdateArenaPage(void);
int HandleArenaPageKey(int p);
int HasArenaFinishDelayElapsed(void);
int IsArenaOver(void);
#ifdef __cplusplus
}
#endif

#endif
