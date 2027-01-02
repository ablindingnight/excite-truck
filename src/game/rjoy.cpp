// Wii Remote input and rumble for up to four sideways Remotes. The game turns the direction pad a quarter turn.
// By default, tilt steers and controls pitch, 2 accelerates and 1 brakes. Any pad direction requests boost
// once 40 unpaused physics ticks have passed since reset or pause. Frozen physics or an open Tutorial list
// blocks that request.
// The input loop and the disc error screen both poll the Remotes. A call skips the poll if the clock
// has advanced by 1 to 14 milliseconds since the last poll. A second call in the same millisecond can run.
// A connection notice alone does not make a Remote ready. A successful probe and an error-free sample
// are also needed. A bad read keeps the last controls. After a disconnect the input loop still copies
// them, but reports the Remote as disconnected and gives the driving controls zero input.
// A fresh HOME press requests the HOME Menu. Holding HOME while connecting does not count. A disc
// error blocks the menu. The menu stops the motors on entry and refreshes the rumble setting on exit.
// Outside the menu, good samples drive the motors in pulses. Disc errors, disabled rumble and sustained
// strong rumble can stop them. The speaker needs a strong enough radio signal.
// With a wheel on the ground and outside the blimp view, the driver saves up to 16 recent tilt angles.
// Nothing reads that history. The button combination for resetting the console is disabled.
// Talks to: joy, controls, inputbind, physdriver, phystask, homebtn, discerr, sysconfig, spu, kernel.
#include "game/round.h"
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
#include <revolution/WPAD/WPADInternal.h>
#include "game/mathutil.h"
#include <math.h>
#include "game/joydir.h"
#include "game/spu.h"
#include "game/sysconfig.h"

extern "C" {


typedef void (*WPADConnectCallback)(s32 chan, s32 result);
typedef void (*WPADInfoCallback)(s32 chan, s32 result);
void PADInit(void);
u8 WPADGetRadioSensitivity(s32 chan);
}

// One remote socket: 0x638 bytes.
struct Remote {
    // Set on a good KPADRead, cleared once present is 0.
    u8 connected;   // offset 0x0
    u8 pad1[3];
    JoyStatus status;  // offset 0x4
    s32 histPos;    // offset 0x68
    // -atan2(acc.x, -acc.y) from the accelerometer, radians.
    f32 angle;      // offset 0x6C
    // The last 16 angles, clamped to -30..15 degrees; never read.
    f32 hist[16];   // offset 0x70
    // Strength, 0 to 0xFFFF; UpdateRumbleMotor switches the motor to average it.
    u16 rumble;     // offset 0xB0
    u8 padB2[2];
    // Running rumble total. At 32768 or more the motor turns on for this update and the total drops by 65536.
    s32 pwm;        // offset 0xB4
    // When the 5 s strong rumble limit starts: reset by low updates over 1 s after the last strong one.
    s32 lastOn;     // offset 0xB8
    // Time of the last request at or above the strong rumble threshold, in milliseconds.
    s32 lastOff;    // offset 0xBC
    // The reset shortcut is disabled, so each poll records the current time here.
    s32 lastHome;   // offset 0xC0
    // From the WPAD connect callback (HandleWpadConnect).
    u8 present;     // offset 0xC4
    // Set while HOME is held, so one press asks for the menu once.
    u8 home;        // offset 0xC5
    u8 padC6[2];
    // KPADRead fills only [0]; the HOME menu is given the pointer.
    KPADStatus kpad[10];  // offset 0xC8
    // WPADGetInfoAsync result, asked about every 10 s (lastInfo), one channel at a time.
    WPADInfo info;  // offset 0x618
    // WPADGetRadioSensitivity; spu.cpp streams to the speaker only above 0x55.
    u8 sens;        // offset 0x630
    // Set while a WPADGetInfoAsync is out.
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


// Disables the three-button reset shortcut on every channel. The HOME menu request is handled separately.
int IsResetComboEnabled(s32 chan) { return 0; }

// UpdateRemoteControllerStatus uses these names to log a change from
// one controller status to another.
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

// Maps the dead zone to zero and rescales the rest by 1 / (1 - dead).
// The input sign selects the clamp range, [0, 1.5] or [-1.5, 0].
f32 ApplyDeadzoneAndClamp(f32 x, f32 dead) {
    f32 k = 1.0f / (1.0f - dead);
    if (x >= 0.0f) {
        f32 v = k * (x - dead);
        return Clamp(v, 0.0f, 1.5f);
    }
    f32 v = k * (x + dead);
    return Clamp(v, -1.5f, 0.0f);
}


// Average of two sideways samples, blended toward a squared response curve (blend 0 in this build).
f32 CalculateSteerResponse(f32 x) {
    f32 v = 0.5f * (ApplyDeadzoneAndClamp(x - 0.05f, 0.1f) + ApplyDeadzoneAndClamp(0.05f + x, 0.1f));
    return Lerp(v, FAbs(v) * v, 0.0f);
}

// Pulse the motor according to the requested strength. A disc error or disabled rumble stops it and resets the total.
// A request of at least 20480 on the stored scale of 0 to 65535 counts as strong. It stops the motor
// if more than five seconds have passed since the timer was refreshed.
// The timer refreshes during low requests once more than one second has passed since the last strong request.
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

// Requests 0x80 alignment, selects MEM2 if available and records the pointer for FreeWpadMemory.
void* AllocateWpadMemory(u32 size) {
    SetMemAlignment(0x80);
    UseMem2ForNextAlloc();
    void* p = MemAlloc("wpad", size);
    gWpadAllocs[gWpadAllocCount++] = p;
    return p;
}

// Allocator callback for the Wiimote library: frees allocation with MemFreeType1 and replaces its entry in gWpadAllocs
// with the last entry; returns 1.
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

// Reset callback registered as "Joy": in phase 1 it calls __WPADReconnect (__WPADShutdown when mode is 2) and waits
// while WPADGetStatus() is 4. Returns 0 in every case.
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

// Connect callback for channels 0 to 3: passes the call to the callback that was set before, sets gRemoteControllers'
// present flag (0 for result -1, 1 for result 0) and tells SpuNotifyRemoteConnection.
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

// Clears infoBusy for channels 0 through 3 regardless of the result. Ignores other channel numbers.
void OnRemoteInfoDone(s32 chan, s32 result) {
    if (chan >= 0 && chan < 4) {
        gRemoteControllers[chan].infoBusy = 0;
    }
}

// Refreshes the system rumble permission at controller setup and on leaving HOME.
void UpdateRumbleAllowed(void) { gRumbleAllowed = IsRumbleEnabled(); }

// Registers the WPAD allocator, runs PADInit and KPADInit, waits for WPADGetStatus() to be 3, hooks HandleWpadConnect
// on channels 0 to 3 (keeping the old callbacks), registers the "Joy" reset callback and updates gRumbleAllowed.
void InitializeWiiControllers(void) {
    WPADRegisterAllocator(AllocateWpadMemory, FreeWpadMemory);
    PADInit();
    KPADInit();
    while (WPADGetStatus() != 3) {
    }
    for (int i = 0; i < 4; i++) {  // controller channels 0 to 3
        gOldWpadConnectCallbacks[i] = WPADSetConnectCallback(i, HandleWpadConnect);
    }
    RegisterResetCallback(HandleWPADShutdown, "Joy");
    UpdateRumbleAllowed();
    gRumbleLastPause = 1;
}

// Puts back the old connect callbacks on channels 0 to 3, disconnects them, calls __WPADShutdown and waits while
// WPADGetStatus() is 4, then frees every block in gWpadAllocs and sets gWpadAllocCount to 0.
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

// Clamps a joystick axis value to the range from -1 to 1.
static inline f32 Clamp1(f32 x) {
    return Clamp(x, kMinAxis, 1.0f);
}

// Fills the remote's JoyStatus from a KPAD sample: dir from the d-pad turned a quarter, angle from acc.x and acc.y,
// x from acc.z through CalculateSteerResponse, y from angle, buttons 0-5 and 7 from 2, 1, B, Minus, A, HOME and Plus,
// acc as 0.01 of the sample's with x and z swapped and negated, and lowBattery from info.lowBat.
void UpdateJoystickInput(Remote* remote, const KPADStatus* status) {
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
    f32 x = status->acc.x;
    f32 y = -status->acc.y;
    remote->status.dir = d;
    remote->angle = -(f32)atan2(x, y);
    f32 ang = remote->angle;
    if (ang > M_PI) {
        ang -= 2.0f * M_PI;
    } else if (ang < -M_PI) {
        ang += 2.0f * M_PI;
    }
    remote->status.x = CalculateSteerResponse(Clamp1(-2.0f * status->acc.z));
    remote->status.y = Clamp1((1.0f / 6.0f) * (-8.0f * ang / M_PI));
    remote->status.buttons[1] = (hold >> 9) & 1;
    remote->status.buttons[0] = (hold >> 8) & 1;
    remote->status.buttons[4] = (hold >> 11) & 1;
    remote->status.buttons[2] = (hold >> 10) & 1;
    remote->status.buttons[7] = (hold >> 4) & 1;
    remote->status.buttons[3] = (hold >> 12) & 1;
    remote->status.buttons[5] = (hold >> 15) & 1;
    remote->status.info.b |= 0x20;
    remote->status.acc.x = 0.01f * -status->acc.z;
    remote->status.acc.y = 0.01f * status->acc.y;
    remote->status.acc.z = 0.01f * -status->acc.x;
}

s8 gLastRemoteErrors[8] = {6, 6, 6, 6};
// Poll four Remotes, for the input loop or the disc error screen. Skip calls 1 to 14 ms after the last poll.
// A read error alone does not disconnect a Remote. The connection callback must report its absence.
void UpdateRemoteControllerStatus(void) {
    s32 now = GetMilliseconds();
    // Throttle polling to ~15 ms and toggle IR pointer tracking when the HOME menu opens or closes.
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
    // Read each remote and check HOME and reset. Only one controller info request can be pending at a time.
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
        if (KPADRead(chan, r->kpad, 1) >= 1 && probe == 0 && r->present) {
            int err = r->kpad[0].wpad_err;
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
        int hold = IsResetComboEnabled(chan) && r->status.buttons[7] && r->status.buttons[5] && r->status.buttons[3];
        s32 t = GetMilliseconds();
        if (!hold) {
            r->lastHome = t;
        } else if (t - r->lastHome > 1000) {
            ResetSystem(0);
        }
    }
    HandleHomeButtonActivation();
}

// Fills button_map (key slot -> button index): slots 0 to 6 get 3, 0, 2, 1, 7, 5, 6, slot 12 gets 4, and slots 9, 10,
// 11 and 13 get -1; slots 7 and 8 are left as they were.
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

// Copies the channel's current remote status even when disconnected and returns its connected flag.
u8 GetRemoteStatus(JoyStatus* out, s32 chan) {
    Remote* r = &gRemoteControllers[chan];
    *out = r->status;
    return r->connected;
}

// Reads the channel's cached connection flag for pad reads and controller presence checks.
int GetControllerConnectionStatus(s32 chan) { return gRemoteControllers[chan].connected; }


// Zeros the channel's requested rumble strength. The motor command is issued by the remote update.
void StopRumble(s32 chan) { SetRemoteRumble(chan, 0.0f, 0.0f); }

// Empty force feedback switch. The driver still tests its own enable flag before submitting rumble.
void SetControllerForceFeedbackEnabled(int, int) {}

// Stores round(65535 * (strength - 0.01)) clamped to 0 through 65535 for the channel. Ignores the third argument.
void SetRemoteRumble(s32 chan, f32 strength, f32 b) {
    int x = Round(65535.0f * (strength - 0.01f));
    x = MaxI(x, 0);
    gRemoteControllers[chan].rumble = MinI(x, 0xFFFF);
}

// Ignores all three B values. Only the first C value feeds the next remote rumble strength.
void SetControllerRumbleB(int, f32, f32, f32) {}

// Discards both A rumble values. The driver continues with B and the separate remote motor request.
void SetControllerRumbleA(int, f32, f32) {}

// Always reports kind 3. Neither the kind 4 test nor the pad flag tests for linear steering pass on the Wii Remote.
int GetControllerInputKind(s32) { return 3; }

// Returns Controller Socket 1 through 4 for channels 0 through 3 without checking the index.
const char* GetControllerSocketName(s32 chan) {
    const char* names[4] = {"Controller Socket 1", "Controller Socket 2", "Controller Socket 3", "Controller Socket 4"};
    return names[chan];
}

// Stores the remote's tilt angle, held between -30 and 15 degrees, in its 16 entry history.
void PushRemoteTiltHistory(s32 chan) {
    Remote* r = &gRemoteControllers[chan];
    f32 lo = -DegToRad(30.0f);
    f32 hi = DegToRad(15.0f);
    r->hist[r->histPos] = Clamp(r->angle, lo, hi);
    r->histPos = (r->histPos + 1) % 16;
}

// Empty grip setting hook. ResetAllControls still writes the button bindings for the selected configuration.
void SetRemoteHorizontalGrip(int) {}

// Returns the channel's KPAD status array if connected, otherwise zero.
KPADStatus* GetRemoteKpadStatus(s32 chan) {
    Remote* r = &gRemoteControllers[chan];
    if (r->connected) {
        return r->kpad;
    }
    return 0;
}

// Tests the first KPAD sample for device type 1 to keep the controller warning up while a Nunchuk is attached.
int HasNunchuk(s32 chan) { return gRemoteControllers[chan].kpad[0].dev_type == 1; }

// Reads cached radio sensitivity. Speaker streaming needs a value strictly above 0x55.
u8 GetRemoteSensitivity(s32 chan) { return gRemoteControllers[chan].sens; }
