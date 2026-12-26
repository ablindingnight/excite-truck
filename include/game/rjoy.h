#ifndef GAME_RJOY_H
#define GAME_RJOY_H
// Declares per-socket Wii Remote polling, connection/Nunchuk checks, tilt history, sensitivity, and PWM rumble control.
// Implemented by rjoy.cpp; used by joy, physdriver, phystask, spu, homebtn, discerr, and menu screens.

struct JoyStatus;

struct KPADStatus;
// rjoy.cpp's functions that other files call, as it defines them.
#include "game/common.h"

void UpdateRumbleAllowed(void);
void InitializeWiiControllers(void);
void ShutdownWpadControllers(void);
void UpdateRemoteControllerStatus(void);
void InitJoyButtonMap(s32* button_map);
u8 GetRemoteStatus(JoyStatus* out, s32 chan);
int GetControllerConnectionStatus(s32 chan);
void StopRumble(s32 chan);
void SetControllerForceFeedbackEnabled(int, int);
void SetRemoteRumble(s32 chan, f32 strength, f32 b);
void SetControllerRumbleB(int, f32, f32, f32);
void SetControllerRumbleA(int, f32, f32);
int GetControllerInputKind(s32 );
const char* GetControllerSocketName(s32 chan);
void PushRemoteTiltHistory(s32 chan);
void SetRemoteHorizontalGrip(int);
KPADStatus* GetRemoteKpadStatus(s32 chan);
int HasNunchuk(s32 chan);
u8 GetRemoteSensitivity(s32 chan);

#endif
