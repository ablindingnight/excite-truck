// Remote input ("rjoy", 0x802E77B8-0x802E86D4): per-socket Wii Remote state on top of KPAD/WPAD. It polls
// the remotes every 15 ms, tracks connect/disconnect and probe errors, turns the remote's tilt into a
// steering value and an analogue throttle, keeps a short history of the tilt angle, drives the rumble motor
// with a PWM accumulator and watches the radio sensitivity. Names are guesses apart from the strings.
#include "game/common.h"
#include <revolution/KPAD/KPAD.h>
#include <revolution/WPAD/WPAD.h>
#include "game/mathutil.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
double atan2(double y, double x);
void DebugPrint(const char* fmt, ...);
s32 GetMilliseconds(void);  // milliseconds
int IsDiscErrorActive(void);
u8 IsRumbleEnabled(void);
void RegisterResetCallback(int (*cb)(int, int), const char* name);
int IsHomeButtonActive(void);
void fn_802ECBF8(void);
void ResetSystem(int a);
void HandleHomeButtonActivation(void);
void fn_802E6B44(s32 chan, s32 result);
void SetMemAlignment(int a);
void UseMem2ForNextAlloc(void);
void* MemAllocType1(const char* tag, u32 size);
void MemFreeType1(void* p);
void MemAllowWhenDisabled(void);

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
    f32 steer;      // offset 0x4
    f32 throttle;   // offset 0x8
    u8 padC[0x24 - 0xC];
    u8 b24;         // offset 0x24: buttons
    u8 b25;
    u8 b26;
    u8 b27;
    u8 b28;
    u8 b29;
    u8 b2A;
    u8 b2B;
    u8 pad2C[0x44 - 0x2C];
    u32 dir;        // offset 0x44
    u32 a48;        // offset 0x48
    u32 a4C;        // offset 0x4C
    u8 pad50[0x54 - 0x50];
    u32 flags;      // offset 0x54
    f32 acc[3];     // offset 0x58
    u8 isExt;       // offset 0x64
    u8 pad65[3];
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

ModuleTag lbl_80560000;
u8 lbl_80560008;   // motor allowed
u8 lbl_80560009 = 0;  // last pause state
s32 gWpadAllocCount;  // allocations
s32 lbl_80560010;  // last poll
s32 lbl_80560014;  // polls
Remote gRemoteControllers[4];
void* gWpadAllocs[4];
WPADConnectCallback gOldWpadConnectCallbacks[4];
s32 lbl_80507278[4];


extern "C" {

int fn_802E77B8(s32 chan) { return 0; }

const char* GetControllerErrorString(s32 err) {
    switch (err) {
    case 0:
        return "NONE";
    case -1:
        return "NO_CONTROLLER";
    case -2:
        return "BUSY";
    case -3:
        return "TRANSFER";
    case -4:
        return "INVALID";
    default:
        return "???";
    }
}

f32 ApplyDeadzoneAndClamp(f32 x, f32 dead) {
    f32 k = 1.0f / (1.0f - dead);
    if (x >= 0.0f) {
        f32 v = k * (x - dead);
        f32 r = 1.5f;
        r = r < v ? r : v;
        if (r > 0.0f) {
            return r;
        }
        return 0.0f;
    }
    f32 v = k * (x + dead);
    f32 r = 0.0f;
    r = r < v ? r : v;
    r = r > -1.5f ? r : -1.5f;
    return r;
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
    if (!lbl_80560008) {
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
    void* p = MemAllocType1("wpad", size);
    gWpadAllocs[gWpadAllocCount++] = p;
    return p;
}

int FreeWpadMemory(void* p) {
    int k = -1;
    for (int i = 0; i < gWpadAllocCount; i++) {
        if (gWpadAllocs[i] == p) {
            k = i;
        }
    }
    gWpadAllocs[k] = gWpadAllocs[--gWpadAllocCount];
    MemFreeType1(p);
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
    fn_802E6B44(chan, result);
}

void OnRemoteInfoDone(s32 chan, s32 result) {
    if (chan >= 0 && chan < 4) {
        gRemoteControllers[chan].infoBusy = 0;
    }
}

void fn_802E7C40(void) { lbl_80560008 = IsRumbleEnabled(); }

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
    fn_802E7C40();
    lbl_80560009 = 1;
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
    f32 r = 1.0f;
    r = r < x ? r : x;
    r = r > kMinAxis ? r : kMinAxis;
    return r;
}

void UpdateJoystickInput(Remote* r, const KStatus* k) {
    u32 hold = k->hold;
    r->isExt = r->info.lowBat != 0;
    r->a48 = 0x800F;
    r->a4C = 0xFF;
    r->flags |= 0x10;
    u32 d = 0;
    if (hold & 2) {
        d |= 1;
    }
    if (hold & 1) {
        d |= 4;
    }
    if (hold & 8) {
        d |= 8;
    }
    if (hold & 4) {
        d |= 2;
    }
    f32 x = k->accX;
    f32 y = -k->accY;
    r->dir = d;
    r->angle = -(f32)atan2(x, y);
    f32 ang = r->angle;
    if (ang > 3.1415927f) {
        ang -= 6.2831855f;
    } else if (ang < -3.1415927f) {
        ang += 6.2831855f;
    }
    r->steer = CalculateSteerResponse(Clamp1(-2.0f * k->accZ));
    r->throttle = Clamp1((1.0f / 6.0f) * (-8.0f * ang / 3.1415927f));
    r->b25 = (hold >> 9) & 1;
    r->b24 = (hold >> 8) & 1;
    r->b28 = (hold >> 11) & 1;
    r->b26 = (hold >> 10) & 1;
    r->b2B = (hold >> 4) & 1;
    r->b27 = (hold >> 12) & 1;
    r->b29 = (hold >> 15) & 1;
    r->flags |= 0x20;
    r->acc[0] = 0.01f * -k->accZ;
    r->acc[1] = 0.01f * k->accY;
    r->acc[2] = 0.01f * -k->accX;
}

s8 lbl_8055D230[8] = {6, 6, 6, 6};
void UpdateRemoteControllerStatus(void) {
    s32 now = GetMilliseconds();
    if (lbl_80560010 < now && now - lbl_80560010 < 15) {
        return;
    }
    lbl_80560010 = now;
    lbl_80560014++;
    u32 paused = IsHomeButtonActive();
    if (paused != lbl_80560009) {
        lbl_80560009 = paused;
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
        type = &lbl_80507278[chan];
        last = &lbl_8055D230[chan];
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
        if (r->b29) {
            if (!r->home) {
                r->home = 1;
                fn_802ECBF8();
            }
        } else {
            r->home = 0;
        }
        int hold = fn_802E77B8(chan) && r->b2B && r->b29 && r->b27;
        s32 t = GetMilliseconds();
        if (!hold) {
            r->lastHome = t;
        } else if (t - r->lastHome > 1000) {
            ResetSystem(0);
        }
    }
    HandleHomeButtonActivation();
}

void fn_802E830C(s32* m) {
    m[0] = 3;
    m[1] = 0;
    m[2] = 2;
    m[3] = 1;
    m[4] = 7;
    m[9] = -1;
    m[12] = 4;
    m[13] = -1;
    m[10] = -1;
    m[11] = -1;
    m[5] = 5;
    m[6] = 6;
}

struct RemoteOut {
    f32 v0, v1, v2, v3, v4, v5, v6, v7;  // offset 0x0
    u8 b[0x20];                          // offset 0x20
    u32 w0;                              // offset 0x40
    u32 w[6];                            // offset 0x44
    u32 w7;                              // offset 0x5C
    u8 isExt;                            // offset 0x60
};

u8 GetRemoteStatus(RemoteOut* out, s32 chan) {
    Remote* r = &gRemoteControllers[chan];
    *out = *(RemoteOut*)&r->steer;
    return r->connected;
}

int GetControllerConnectionStatus(s32 chan) { return gRemoteControllers[chan].connected; }

void SetRemoteRumble(s32 chan, f32 strength, f32 b);

void StopRumble(s32 chan) { SetRemoteRumble(chan, 0.0f, 0.0f); }

void fn_802E8524(int, int) {}

void SetRemoteRumble(s32 chan, f32 strength, f32 b) {
    f32 v = 65535.0f * (strength - 0.01f);
    int x = (int)(v < 0.0f ? v - 0.5f : 0.5f + v);
    x = x > 0 ? x : 0;
    gRemoteControllers[chan].rumble = x < 0xFFFF ? x : 0xFFFF;
}

void fn_802E85A8(int, f32, f32, f32) {}

void fn_802E85AC(int, f32, f32) {}

int fn_802E85B0(s32) { return 3; }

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

void fn_802E8664(int) {}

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
