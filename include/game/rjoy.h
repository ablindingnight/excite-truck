#ifndef GAME_RJOY_H
#define GAME_RJOY_H

struct JoyStatus;

struct KStatus;
// rjoy.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

int GetControllerConnectionStatus(s32 chan);
void StopRumble(s32 chan);


const char* GetControllerSocketName(s32 chan);
void SetRemoteRumble(s32 chan, f32 strength, f32 b);
void UpdateRemoteControllerStatus(void);
int GetControllerInputKind(s32 );
u8 GetRemoteSensitivity(s32 chan);
int HasNunchuk(s32 chan);
void InitJoyButtonMap(s32* button_map);
void InitializeWiiControllers(void);
KStatus* GetRemoteKpadStatus(s32 chan);
u8 GetRemoteStatus(JoyStatus* out, s32 chan);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void PushRemoteTiltHistory(s32 chan);
void SetControllerForceFeedbackEnabled(int, int);
void SetControllerRumbleA(int, f32, f32);
void SetControllerRumbleB(int, f32, f32, f32);
void SetRemoteHorizontalGrip(int);
void ShutdownWpadControllers(void);
void UpdateRumbleAllowed(void);
#ifdef __cplusplus
}
#endif

#endif
