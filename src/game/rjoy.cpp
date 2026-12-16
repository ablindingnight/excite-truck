// Remote input ("rjoy", 0x802E77B8-0x802E86D4): per-socket Wii Remote state on top of KPAD/WPAD. It polls
// the remotes every 15 ms, tracks connect/disconnect and probe errors, turns the remote's tilt into a
// steering value and an analogue throttle, keeps a short history of the tilt angle, drives the rumble motor
// with a PWM accumulator and watches the radio sensitivity. Names are guesses apart from the strings.
// Talks to: kernel (reset callback, clock), homebtn, discerr, sysconfig (rumble setting), mem, spu (remote
// speaker). Used by joy, physdriver, phystask, contmenu, controls, escape and mroll.
#include <string.h>
#include "game/common.h"
#include "game/rjoy.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/discerr.h"
#include "game/homebtn.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/joy.h"
#include <revolution/KPAD/KPAD.h>
#include <revolution/WPAD/WPAD.h>
#include "game/mathutil.h"
#include <math.h>
#include "game/joydir.h"

extern "C" {
u8 IsRumbleEnabled(void);
void RegisterResetCallback(int (*cb)(int, int), const char* name);
void RequestHomeMenu(void);
void HandleHomeButtonActivation(void);
void SpuNotifyRemoteConnection(s32 channel, s32 result);

typedef void (*WPADConnectCallback)(s32 chan, s32 result);
typedef void (*WPADInfoCallback)(s32 chan, s32 result);
void PADInit(void);
void __WPADShutdown(void);
void __WPADReconnect(void);
u8 WPADGetRadioSensitivity(s32 chan);
}

// One KPAD status record (only the fields this unit reads).
struct KStatus {
    u32 hold;     // offset 0x0
    u32 trig;     // offset 0x4
    u32 release;  // offset 0x8
    f32 accX;     // offset 0xC
    f32 accY;     // offset 0x10
    f32 accZ;     // offset 0x14
    u8 pad18[0x5C - 0x18];
    s32 devType;  // offset 0x5C
    u8 pad60[0x85 - 0x60];
    s8 err;       // offset 0x85
    u8 pad86[0x88 - 0x86];
};

// One remote socket: 0x638 bytes.
struct Remote {
    u8 connected;   // offset 0x0
    u8 pad1[3];
    JoyStatus status;  // offset 0x4
    s32 histPos;    // offset 0x68
    f32 angle;      // offset 0x6C
    f32 hist[16];   // offset 0x70
    u16 rumble;     // offset 0xB0
    u8 padB2[2];
    s32 pwm;        // offset 0xB4
    s32 lastOn;     // offset 0xB8
    s32 lastOff;    // offset 0xBC
    s32 lastHome;   // offset 0xC0
    u8 present;     // offset 0xC4
    u8 home;        // offset 0xC5
    u8 padC6[2];
    KStatus kpad[10];  // offset 0xC8
    WPADInfo info;  // offset 0x618
    u8 sens;        // offset 0x630
    u8 infoBusy;    // offset 0x631
    u8 pad632[2];
    s32 lastInfo;   // offset 0x634
};

u8 gRumbleAllowed;   // motor allowed
u8 gRumbleLastPause = 0;  // last pause state
s32 gWpadAllocCount;  // allocations
s32 gLastJoyPollTime;  // last poll
s32 gRemotePollCount;
Remote gRemoteControllers[4];
void* gWpadAllocs[4];
WPADConnectCallback gOldWpadConnectCallbacks[4];
s32 gRemoteDeviceTypes[4];


extern "C" {

int fn_802E77B8(s32 chan) { return 0; }

const char* GetControllerErrorString(s32 err) {
    switch (err) {
    case WPAD_ERR_OK:
        return "NONE";
    case WPAD_ERR_NO_CONTROLLER:
        return "NO_CONTROLLER";
    case WPAD_ERR_BUSY:
        return "BUSY";
    case WPAD_ERR_TRANSFER:
        return "TRANSFER";
    case WPAD_ERR_INVALID:
        return "INVALID";
    default:
        return "???";
    }
}

f32 ApplyDeadzoneAndClamp(f32 x, f32 dead) {
    f32 k = 1.0f / (1.0f - dead);
    if (x >= 0.0f) {
        f32 v = k * (x - dead);
        return MaxF(MinF(1.5f, v), 0.0f);
    }
    f32 v = k * (x + dead);
    return MaxF(MinF(0.0f, v), -1.5f);
}


// Average of two sideways samples, blended toward a squared response curve (blend 0 in this build).
f32 CalculateSteerResponse(f32 x) {
    f32 v = 0.5f * (ApplyDeadzoneAndClamp(x - 0.05f, 0.1f) + ApplyDeadzoneAndClamp(0.05f + x, 0.1f));
    return Lerp(v, (f32)__fabs(v) * v, 0.0f);
}

void UpdateRumbleMotor(s32 chanArg, s32 a) {
    const s32 chan = chanArg;
    Remote* r = &gRemoteControllers[chan];
    s32 now = GetMilliseconds();
    int off = IsDiscErrorActive();
    if (r->rumble < 0x5000) {
        if (now - r->lastOff > 1000) {
            r->lastOn = now;
        }
    } else {
        r->lastOff = now;
        if (now - r->lastOn > 5000) {
            off = 1;
        }
    }
    if (!gRumbleAllowed) {
        off = 1;
    }
    u32 cmd;
    if (!off) {
        r->pwm += r->rumble;
        cmd = r->pwm >= 0x8000;
        if (cmd) {
            r->pwm -= 0x10000;
        }
    } else {
        cmd = 0;
        r->pwm = 0;
    }
    WPADControlMotor(chan, cmd);
}

void* AllocateWpadMemory(u32 size) {
    SetMemAlignment(0x80);
    UseMem2ForNextAlloc();
    void* p = MemAlloc("wpad", size);
    gWpadAllocs[gWpadAllocCount++] = p;
    return p;
}

int FreeWpadMemory(void* allocation) {
    int k = -1;
    for (int i = 0; i < gWpadAllocCount; i++) {
        if (gWpadAllocs[i] == allocation) {
            k = i;
        }
    }
    gWpadAllocs[k] = gWpadAllocs[--gWpadAllocCount];
    MemFreeType1(allocation);
    return 1;
}

int HandleWPADShutdown(int phase, int mode) {
    if (phase == 1) {
        MemAllowWhenDisabled();
        if (mode != 2) {
            __WPADReconnect();
        } else {
            __WPADShutdown();
        }
        DebugPrint("rjoy: waiting for WPAD to shut down and reconnect");
        while (WPADGetStatus() == 4) {
        }
        DebugPrint("rjoy: WPAD has shut itself down");
    }
    return 0;
}

void HandleWpadConnect(s32 chan, s32 result) {
    if (chan < 0 || chan >= 4) {
        return;
    }
    if (gOldWpadConnectCallbacks[chan]) {
        gOldWpadConnectCallbacks[chan](chan, result);
    }
    Remote* r = &gRemoteControllers[chan];
    if (result == -1) {
        r->present = 0;
    } else if (result == 0) {
        r->present = 1;
    }
    SpuNotifyRemoteConnection(chan, result);
}

void OnRemoteInfoDone(s32 chan, s32 result) {
    if (chan >= 0 && chan < 4) {
        gRemoteControllers[chan].infoBusy = 0;
    }
}

void UpdateRumbleAllowed(void) { gRumbleAllowed = IsRumbleEnabled(); }

void InitializeWiiControllers(void) {
    WPADRegisterAllocator(AllocateWpadMemory, FreeWpadMemory);
    PADInit();
    KPADInit();
    while (WPADGetStatus() != 3) {
    }
    for (int i = 0; i < 4; i++) {
        gOldWpadConnectCallbacks[i] = WPADSetConnectCallback(i, HandleWpadConnect);
    }
    RegisterResetCallback(HandleWPADShutdown, "Joy");
    UpdateRumbleAllowed();
    gRumbleLastPause = 1;
}

void ShutdownWpadControllers(void) {
    for (int i = 0; i < 4; i++) {
        WPADSetConnectCallback(i, gOldWpadConnectCallbacks[i]);
    }
    for (int i = 0; i < 4; i++) {
        WPADDisconnect(i);
    }
    __WPADShutdown();
    DebugPrint("rjoy: waiting for WPAD to shut down");
    while (WPADGetStatus() == 4) {
    }
    DebugPrint("rjoy: WPAD has shut itself down");
    for (int i = 0; i < gWpadAllocCount; i++) {
        MemFreeType1(gWpadAllocs[i]);
    }
    gWpadAllocCount = 0;
}

namespace {

const f32 kMinAxis = -1;

}  // namespace

static inline f32 Clamp1(f32 x) {
    return MaxF(MinF(1.0f, x), kMinAxis);
}

void UpdateJoystickInput(Remote* remote, const KStatus* status) {
    u32 hold = status->hold;
    remote->status.lowBattery = remote->info.lowBat != 0;
    remote->status.info.hold = 0x800F;
    remote->status.info.bits = 0xFF;
    remote->status.info.b |= 0x10;
    u32 d = 0;
    // The remote is held sideways: its d-pad is turned a quarter.
    if (hold & WPAD_BUTTON_RIGHT) {
        d |= kJoyUp;
    }
    if (hold & WPAD_BUTTON_LEFT) {
        d |= kJoyDown;
    }
    if (hold & WPAD_BUTTON_UP) {
        d |= kJoyLeft;
    }
    if (hold & WPAD_BUTTON_DOWN) {
        d |= kJoyRight;
    }
    f32 x = status->accX;
    f32 y = -status->accY;
    remote->status.dir = d;
    remote->angle = -(f32)atan2(x, y);
    f32 ang = remote->angle;
    if (ang > 3.1415927f) {
        ang -= 6.2831855f;
    } else if (ang < -3.1415927f) {
        ang += 6.2831855f;
    }
    remote->status.x = CalculateSteerResponse(Clamp1(-2.0f * status->accZ));
    remote->status.y = Clamp1((1.0f / 6.0f) * (-8.0f * ang / 3.1415927f));
    remote->status.buttons[1] = (hold >> 9) & 1;
    remote->status.buttons[0] = (hold >> 8) & 1;
    remote->status.buttons[4] = (hold >> 11) & 1;
    remote->status.buttons[2] = (hold >> 10) & 1;
    remote->status.buttons[7] = (hold >> 4) & 1;
    remote->status.buttons[3] = (hold >> 12) & 1;
    remote->status.buttons[5] = (hold >> 15) & 1;
    remote->status.info.b |= 0x20;
    remote->status.acc[0] = 0.01f * -status->accZ;
    remote->status.acc[1] = 0.01f * status->accY;
    remote->status.acc[2] = 0.01f * -status->accX;
}

s8 gLastRemoteErrors[8] = {6, 6, 6, 6};
void UpdateRemoteControllerStatus(void) {
    s32 now = GetMilliseconds();
    if (gLastJoyPollTime < now && now - gLastJoyPollTime < 15) {
        return;
    }
    gLastJoyPollTime = now;
    gRemotePollCount++;
    u32 paused = IsHomeButtonActive();
    if (paused != gRumbleLastPause) {
        gRumbleLastPause = paused;
        for (int i = 0; i < 4; i++) {
            if (paused) {
                KPADEnableDPD(i);
            } else {
                KPADDisableDPD(i);
            }
        }
    }
    Remote* r;
    s32* type;
    s8* last;
    Remote* q;
    int chan;
    for (chan = 0; chan < 4; chan++) {
        r = &gRemoteControllers[chan];
        type = &gRemoteDeviceTypes[chan];
        last = &gLastRemoteErrors[chan];
        memset(r->kpad, 0, sizeof(r->kpad));
        int busy = 0;
        q = gRemoteControllers;
        for (int k = 0; k < 4; k++, q++) {
            if (q->infoBusy) {
                busy = 1;
            }
        }
        if (!busy && now - r->lastInfo > 10000) {
            r->lastInfo = now;
            r->infoBusy = 1;
            s32 res = WPADGetInfoAsync(chan, &r->info, OnRemoteInfoDone);
            if (res != 0) {
                r->infoBusy = 0;
                if (res == -1) {
                    memset(&r->info, 0, sizeof(r->info));
                }
            }
        }
        s32 probe = WPADProbe(chan, type);
        if (KPADRead(chan, (KPADStatus*)r->kpad, 1) >= 1 && probe == 0 && r->present) {
            int err = r->kpad[0].err;
            if (err != *last) {
                DebugPrint("rjoy: #%d: %s -> %s", chan, GetControllerErrorString(*last), GetControllerErrorString(err));
                *last = err;
            }
            if (err == 0) {
                if (!r->connected) {
                    r->connected = 1;
                    r->pwm = 0;
                    r->home = 1;
                    DebugPrint("rjoy: #%d: connected", chan);
                }
                r->sens = WPADGetRadioSensitivity(chan);
                if (!IsHomeButtonActive()) {
                    UpdateRumbleMotor(chan, 0x3091);
                }
                UpdateJoystickInput(r, r->kpad);
            }
        } else if (!r->present && r->connected) {
            r->connected = 0;
            DebugPrint("rjoy: #%d: disconnected", chan);
        }
        if (r->status.buttons[5]) {
            if (!r->home) {
                r->home = 1;
                RequestHomeMenu();
            }
        } else {
            r->home = 0;
        }
        int hold = fn_802E77B8(chan) && r->status.buttons[7] && r->status.buttons[5] && r->status.buttons[3];
        s32 t = GetMilliseconds();
        if (!hold) {
            r->lastHome = t;
        } else if (t - r->lastHome > 1000) {
            ResetSystem(0);
        }
    }
    HandleHomeButtonActivation();
}

void InitJoyButtonMap(s32* button_map) {
    button_map[0] = 3;
    button_map[1] = 0;
    button_map[2] = 2;
    button_map[3] = 1;
    button_map[4] = 7;
    button_map[9] = -1;
    button_map[12] = 4;
    button_map[13] = -1;
    button_map[10] = -1;
    button_map[11] = -1;
    button_map[5] = 5;
    button_map[6] = 6;
}

u8 GetRemoteStatus(JoyStatus* out, s32 chan) {
    Remote* r = &gRemoteControllers[chan];
    *out = r->status;
    return r->connected;
}

int GetControllerConnectionStatus(s32 chan) { return gRemoteControllers[chan].connected; }

void SetRemoteRumble(s32 chan, f32 strength, f32 b);

void StopRumble(s32 chan) { SetRemoteRumble(chan, 0.0f, 0.0f); }

void SetControllerForceFeedbackEnabled(int, int) {}

void SetRemoteRumble(s32 chan, f32 strength, f32 b) {
    f32 v = 65535.0f * (strength - 0.01f);
    int x = (int)(v < 0.0f ? v - 0.5f : 0.5f + v);
    x = x > 0 ? x : 0;
    gRemoteControllers[chan].rumble = x < 0xFFFF ? x : 0xFFFF;
}

void SetControllerRumbleB(int, f32, f32, f32) {}

void SetControllerRumbleA(int, f32, f32) {}

int GetControllerInputKind(s32) { return 3; }

const char* GetControllerSocketName(s32 chan) {
    const char* names[4] = {"Controller Socket 1", "Controller Socket 2", "Controller Socket 3", "Controller Socket 4"};
    return names[chan];
}

void PushRemoteTiltHistory(s32 chan) {
    Remote* r = &gRemoteControllers[chan];
    f32 lo = -DegToRad(30.0f);
    f32 hi = DegToRad(15.0f);
    f32 a = hi < r->angle ? hi : r->angle;
    a = a > lo ? a : lo;
    r->hist[r->histPos] = a;
    r->histPos = (r->histPos + 1) % 16;
}

void SetRemoteHorizontalGrip(int) {}

KStatus* GetRemoteKpadStatus(s32 chan) {
    Remote* r = &gRemoteControllers[chan];
    if (r->connected) {
        return r->kpad;
    }
    return 0;
}

int HasNunchuk(s32 chan) { return gRemoteControllers[chan].kpad[0].devType == 1; }

u8 GetRemoteSensitivity(s32 chan) { return gRemoteControllers[chan].sens; }

}  // extern "C"
