// Physics driver input (0x8017EB80-0x8018185C): the per-player DriverInterface objects that turn controller
// input (dead spots, overshoot, smoothing) into steering/throttle/brake for the physics, plus rumble and
// the button event messages. Names are guesses apart from the strings.
// Talks to: rjoy, joy, inputbind, options, playcar, phystask.
#include <stdio.h>
#include "game/common.h"
#include "game/options.h"
#include "game/physreplay.h"
#include "game/interlude.h"
#include "game/modeinl.h"
#include "game/league.h"
#include "game/carrival.h"
#include "game/physics.h"
#include "game/rjoy.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/joy.h"
#include "game/mathutil.h"

struct DButton;

void* operator new(size_t size, const char* tag);

extern "C" {
void SetControllerForceFeedbackEnabled(int a, int ch);
void SetRemoteRumble(int ch, f32 a, f32 b);
void fn_802E85A8(int ch, f32 a, f32 b, f32 c);
void fn_802E85AC(int ch, f32 a, f32 b);
void PushRemoteTiltHistory(int ch);
int IsDigitalBinding(void* binding);  // button held
int IsBindingJustPressed(void* binding);  // button pressed
void PostPlayerButtonEvent(int car, u32 kind, u32 idx);
s32 GetCameraMode(int car);
void InitDriverInput(void);
void BindInputKey(const char* a, const char* b, int section);
void SaveInputBinding(DButton* binding, const char* key, int section);
void BindInputToDevice(DButton* binding, const char* name);
void InitializeJoyStatus(int a);
int IsBindingPressed(void* binding);  // button down
int ControlExists(void* binding);  // button bound
f32 GetJoystickAxisValue(void* binding);  // button analog value
int fn_802E85B0(s32 ch);
int GetFramesSincePause(void);
}

#include "game/physdriver.h"

bool gDriverInputInitialized;
bool gDriverSmoothing;
bool gPhysDriversReady;

PhysDriver* gPhysDrivers[4];

f32 gForceFeedbackDeadbandWidth = 0.15f;
f32 gForceFeedbackTorqueGain = 1.0f;
f32 gForceFeedbackInbandDamping = 0.3f;
f32 gForceFeedbackOutbandDamping = 0.1f;
f32 gForceFeedbackInbandSpring = 0.3f;
f32 gForceFeedbackOutbandSpring = 0.2f;





extern "C" {

f32 ApplyDeadzoneAndOvershoot(f32 x, f32 dead, f32 over) {
    f32 t = (1.0f + dead + over) * FAbs(x) - dead;
    t = MIN(1.0f, t);
    t = MAX(t, 0.0f);
    if (x >= 0.0f) {
        return t;
    }
    return -t;
}

int ResetPhysicsFlagsAndState(void) {
    gPhysDriversReady = true;
    gDriverInputInitialized = false;
    gDriverSmoothing = false;
    for (int i = 0; i < 4; i++) {
        gPhysDrivers[i] = 0;
    }
    InitDriverInput();
    return 1;
}

void FreePhysDrivers(void) {
    for (int i = 0; i < 4; i++) {
        SetControllerForceFeedbackEnabled(0, i);
        if (gPhysDrivers[i]) {
            delete gPhysDrivers[i];
            gPhysDrivers[i] = 0;
        }
    }
    gPhysDriversReady = false;
}

}  // extern "C"

PhysDriver::~PhysDriver(void) {}

inline f32 Clamp(f32 x, f32 lo, f32 hi) {
    x = MIN(hi, x);
    x = MAX(x, lo);
    return x;
}

inline f32 Max(f32 a, f32 b) { return a > b ? a : b; }

inline f32 Min(f32 a, f32 b) { return a < b ? a : b; }

extern "C" {
f32 ApplyDeadzoneAndOvershoot(f32 x, f32 dead, f32 over);
inline f32 GetAbsoluteValue(f32 x);
inline void UpdateRumbleEffects(PhysDriver* driver);
}

inline void PhysDriver::Update(f32 dt) {
    u8 dthr;
    u8 dbrk;
    DButton* b;
    if (GetPlayerController(car) != ch) {
        DebugPrint("driver: controller changed for player %d", car);
        Init();
    }
    dthr = digThrottle;
    dbrk = digBraking;
    b342 = 0;
    b343 = 0;
    {
        s32 c = throttleButton.ch;
        JoyStatus info;
        if (fn_802E85B0(c) == 4) {
            b343 = 1;
            dthr = 0;
            dbrk = 0;
        }
        if (ReadJoyStatus(&info, c)) {
            if (info.info.b & 2) {
                b343 = 1;
                dthr = 0;
                dbrk = 0;
            }
            if (info.info.b & 8) {
                b342 = 1;
                b343 = 1;
            }
        }
    }
    if (forced || IsDigitalBinding(&steerLeftButton) || IsDigitalBinding(&steerRightButton)) {
        {
            f32 rate;
            f32 ret = 1.9f * (rate = 2.5f * steerSpeed);
            f32 tot = ret + rate;
            if (steer > 0.0f) {
                steer = Max(steer - ret * dt, 0.0f);
            }
            if (steer < 0.0f) {
                steer = Min(steer + ret * dt, 0.0f);
            }
            if (IsBindingPressed(&steerLeftButton)) {
                steer -= tot * dt;
            }
            if (IsBindingPressed(&steerRightButton)) {
                steer += tot * dt;
            }
            if (steer > 1.0f) {
                steer = 1.0f;
            }
            if (steer < -1.0f) {
                steer = -1.0f;
            }
        }
    } else {
        f32 prev = steer;
        f32 r = GetJoystickAxisValue(&steerRightButton);
        f32 l = GetJoystickAxisValue(&steerLeftButton);
        f32 v = -l + r;
        if (b344) {
            steer = ApplyDeadzoneAndOvershoot(v, steerDead, steerOver);
        } else if (!b343) {
            steer = ApplyDeadzoneAndOvershoot(v, steerDead, steerOver);
            steer = steer * (1.0f + nonlin * GetAbsoluteValue(steer) - nonlin);
            steer = steer * (1.0f + nonlin2 * GetAbsoluteValue(steer) - nonlin2);
        } else {
            steer = v;
            if (b342) {
                steer *= 1.5f;
            }
        }
        if (gDriverSmoothing) {
            steer = LerpFloat(steer, prev, 0.4f);
        }
    }
    {
        f32 rate;
        f32 ret = 1.9f * (rate = 2.5f * steerSpeed);
        f32 tot = ret + rate;
        if (steerAdd > 0.0f) {
            steerAdd = Max(steerAdd - ret * dt, 0.0f);
        }
        if (steerAdd < 0.0f) {
            steerAdd = Min(steerAdd + ret * dt, 0.0f);
        }
        if (IsBindingPressed(&steer2LeftButton)) {
            steerAdd -= tot * dt;
        }
        if (IsBindingPressed(&steer2RightButton)) {
            steerAdd += tot * dt;
        }
        if (steerAdd > 1.0f) {
            steerAdd = 1.0f;
        }
        if (steerAdd < -1.0f) {
            steerAdd = -1.0f;
        }
    }
    b = &throttleButton;
    if (!ControlExists(&throttleButton)) {
        b = &digThrottleButton;
    } else if (dthr && ControlExists(&digThrottleButton)) {
        b = &digThrottleButton;
    }
    if (forced || dthr || IsDigitalBinding(b)) {
        {
            f32 up = 6.0f * thrSpeed;
            f32 down = 1.5f * up;
            if (IsBindingPressed(b)) {
                throttle = Min(throttle + up * dt, 1.0f);
            } else {
                throttle = Max(throttle - down * dt, 0.0f);
            }
        }
    } else {
        throttle = ApplyDeadzoneAndOvershoot(GetJoystickAxisValue(b), thrDead, thrOver);
    }
    if (forced || IsDigitalBinding(&throttle2Button)) {
        {
            f32 up = 6.0f * thrSpeed;
            f32 down = 1.5f * up;
            if (IsBindingPressed(&throttle2Button)) {
                throttleAdd = Min(throttleAdd + up * dt, 1.0f);
            } else {
                throttleAdd = Max(throttleAdd - down * dt, 0.0f);
            }
        }
    } else {
        throttleAdd = ApplyDeadzoneAndOvershoot(GetJoystickAxisValue(&throttle2Button), thrDead, thrOver);
    }
    {
    DButton* bb = &brakingButton;
    if (!ControlExists(&brakingButton)) {
        bb = &digBrakingButton;
    } else if (dbrk && ControlExists(&digBrakingButton)) {
        bb = &digBrakingButton;
    }
    if (forced || dbrk || IsDigitalBinding(bb)) {
        {
            f32 up = 12.0f * brkSpeed;
            f32 down = 6.0f * brkSpeed;
            if (brake > 0.0f) {
                brake = Max(brake - down * dt, 0.0f);
            }
            if (IsBindingPressed(bb)) {
                brake += up * dt;
            }
            if (brake > 1.0f) {
                brake = 1.0f;
            }
        }
    } else {
        brake = ApplyDeadzoneAndOvershoot(GetJoystickAxisValue(bb), brkDead, brkOver);
    }
    }
    if (forced || IsDigitalBinding(&braking2Button)) {
        {
            f32 up = 12.0f * brkSpeed;
            f32 down = 6.0f * brkSpeed;
            if (brakeAdd > 0.0f) {
                brakeAdd = Max(brakeAdd - down * dt, 0.0f);
            }
            if (IsBindingPressed(&braking2Button)) {
                brakeAdd += up * dt;
            }
            if (brakeAdd > 1.0f) {
                brakeAdd = 1.0f;
            }
        }
    } else {
        brakeAdd = ApplyDeadzoneAndOvershoot(GetJoystickAxisValue(&braking2Button), brkDead, brkOver);
    }
    eBrakeInput = GetJoystickAxisValue(&eBrakeButton);
    if (!freeShift) {
        u8 rev = 0;
        if (IsBindingPressed(&reverseButton) || IsBindingPressed(&altReverseButton)) {
            rev = 1;
        }
        reverseHeld = rev;
    }
    if (IsDigitalBinding(&clutchButton)) {
        if (IsBindingPressed(&clutchButton)) {
            clutchInput += 10.0f * dt;
        } else if (clutchInput > 0.0f) {
            clutchInput = Max(clutchInput - 5.0f * dt, 0.0f);
        }
        if (clutchInput > 1.0f) {
            clutchInput = 1.0f;
        }
    } else {
        clutchInput = GetJoystickAxisValue(&clutchButton);
    }
    helpHeld = IsBindingPressed(&helpButton);
    {
        u8 horn = 0;
        if (IsBindingPressed(&hornButton) || IsBindingPressed(&horn2Button)) {
            horn = 1;
        }
        hornHeld = horn;
    }
    throttleJustPressed = IsBindingJustPressed(&throttleButton);
    if (GetFramesSincePause() < 40) {
        hornHeld = 0;
    }
    airliftHeld = IsBindingPressed(&airliftButton);
    {
        f32 l = GetJoystickAxisValue(&lookLeftButton);
        f32 v = ApplyDeadzoneAndOvershoot(-l + GetJoystickAxisValue(&lookRightButton), 0.4f, 0.07f);
        f32 k = 4.0f * dt;
        lookInput += Clamp(v - lookInput, -k, k);
    }
    lookBackHeld = IsBindingPressed(&lookBackButton);
    if (IsBindingPressed(&mirrorControlButton)) {
        lookBackHeld = 1;
    }
    {
        f32 a = GetJoystickAxisValue(&pitchUpButton);
        pitchInput = GetJoystickAxisValue(&pitchDownButton) - a;
    }
    {
        f32 a = GetJoystickAxisValue(&rollLeftButton);
        rollInput = GetJoystickAxisValue(&rollRightButton) - a;
    }
    if (!freeShift) {
        if (IsBindingPressed(&upshiftButton)) {
            if (!shiftHeld) {
                if (gear < maxGear) {
                    gear++;
                }
                shiftHeld = 1;
            }
        } else if (IsBindingPressed(&downshiftButton)) {
            if (!shiftHeld) {
                if (gear > -1) {
                    gear--;
                }
                shiftHeld = 1;
            }
        } else {
            shiftHeld = 0;
        }
    } else {
        int k;
        shiftHeld = 0;
        gear = 0;
        for (k = 0; k < maxGear; k++) {
            if (IsBindingPressed(&freeG[k])) {
                gear = k + 1;
            }
        }
        if (IsBindingPressed(&freeRev)) {
            gear = -1;
        }
    }
    UpdateRumbleEffects(this);
}

inline void PhysDriver::Init(void) {
    int k;
    bool pedals;
    JoyStatus info;
    char buf[0x40];
    ch = GetPlayerController(car);
    steerDead = 0.05f;
    thrDead = 0.05f;
    brkDead = 0.15f;
    steerSpeed = 1.0f;
    thrSpeed = 0.9f;
    brkSpeed = 2.0f;
    steerOver = 0.1f;
    thrOver = 0.5f;
    brkOver = 0.1f;
    forced = 0;
    freeShift = 0;
    GetOrSetOptionFloat(option_section, "steer_dead_spot", &steerDead);
    GetOrSetOptionFloat(option_section, "throttle_dead_spot", &thrDead);
    GetOrSetOptionFloat(option_section, "brake_dead_spot", &brkDead);
    GetOrSetOptionFloat(option_section, "steer_overshoot", &steerOver);
    GetOrSetOptionFloat(option_section, "throttle_overshoot", &thrOver);
    GetOrSetOptionFloat(option_section, "brake_overshoot", &brkOver);
    GetOrSetOptionFloat(option_section, "steer_speed", &steerSpeed);
    GetOrSetOptionFloat(option_section, "throttle_speed", &thrSpeed);
    GetOrSetOptionFloat(option_section, "brake_speed", &brkSpeed);
    GetOrSetOptionFloat(option_section, "nonlinear_steering", &nonlin);
    force_feedback_enabled = 1;
    SyncOptionBool(option_section, "game_pad", &forced);
    SyncOptionBool(option_section, "free_shift", &freeShift);
    b5E = 1;
    nonlin2 = Clamp(nonlin - 1.0f, 0.0f, 1.0f);
    nonlin = Clamp(nonlin, 0.0f, 1.0f);
    steerSpeed = Max(steerSpeed, 0.02f);
    thrSpeed = Max(thrSpeed, 0.02f);
    brkSpeed = Max(brkSpeed, 0.02f);
    if (vf5C()) {
        nonlin = 0.0f;
    }
    SetControllerForceFeedbackEnabled(force_feedback_enabled, ch);
    {
        const char* sel[4] = {"sel_up", "sel_down", "sel_left", "sel_right"};
        const char* pov[4] = {"POV Front", "POV Back", "POV Left", "POV Right"};
        for (k = 0; k < 4; k++) {
            BindInputKey(sel[k], pov[k], option_section);
            SaveInputBinding(&dpad[k], sel[k], option_section);
        }
    }
    SaveInputBinding((&steerLeftButton), "steer_left", option_section);
    SaveInputBinding((&steerRightButton), "steer_right", option_section);
    SaveInputBinding((&steer2LeftButton), "steer2_left", option_section);
    SaveInputBinding((&steer2RightButton), "steer2_right", option_section);
    SaveInputBinding((&throttleButton), "throttle", option_section);
    SaveInputBinding((&brakingButton), "braking", option_section);
    SaveInputBinding((&digThrottleButton), "dig_throttle", option_section);
    SaveInputBinding((&digBrakingButton), "dig_braking", option_section);
    SaveInputBinding((&throttle2Button), "throttle2", option_section);
    SaveInputBinding((&braking2Button), "braking2", option_section);
    SaveInputBinding((&viewButton), "view", option_section);
    SaveInputBinding((&raceInfoButton), "race_info", option_section);
    SaveInputBinding((&carInfoButton), "car_info", option_section);
    SaveInputBinding((&mirrorControlButton), "mirror_control", option_section);
    SaveInputBinding((&eBrakeButton), "e_brake", option_section);
    SaveInputBinding((&reverseButton), "reverse", option_section);
    SaveInputBinding((&altReverseButton), "alt_reverse", option_section);
    SaveInputBinding((&clutchButton), "clutch", option_section);
    SaveInputBinding((&upshiftButton), "upshift", option_section);
    SaveInputBinding((&downshiftButton), "downshift", option_section);
    SaveInputBinding((&helpButton), "help", option_section);
    SaveInputBinding((&airliftButton), "airlift", option_section);
    SaveInputBinding((&hornButton), "horn", option_section);
    SaveInputBinding((&horn2Button), "horn2", option_section);
    SaveInputBinding((&lookLeftButton), "look_left", option_section);
    SaveInputBinding((&lookRightButton), "look_right", option_section);
    SaveInputBinding((&lookBackButton), "look_back", option_section);
    SaveInputBinding((&pitchUpButton), "pitch_up", option_section);
    SaveInputBinding((&pitchDownButton), "pitch_down", option_section);
    SaveInputBinding((&rollLeftButton), "roll_left", option_section);
    SaveInputBinding((&rollRightButton), "roll_right", option_section);
    GetOrSetOptionFloat(option_section, "ff_deadband_width", &gForceFeedbackDeadbandWidth);
    GetOrSetOptionFloat(option_section, "ff_torque_gain", &gForceFeedbackTorqueGain);
    GetOrSetOptionFloat(option_section, "ff_inband_damping", &gForceFeedbackInbandDamping);
    GetOrSetOptionFloat(option_section, "ff_outband_damping", &gForceFeedbackOutbandDamping);
    GetOrSetOptionFloat(option_section, "ff_inband_spring", &gForceFeedbackInbandSpring);
    GetOrSetOptionFloat(option_section, "ff_outband_spring", &gForceFeedbackOutbandSpring);
    freeShift = 0;
    SyncOptionBool(option_section, "free_shift", &freeShift);
    digBraking = 0;
    digThrottle = 1;
    SyncOptionBool(option_section, "digital_braking", &digBraking);
    SyncOptionBool(option_section, "digital_throttle", &digThrottle);
    pedals = 0;
    SyncOptionBool(option_section, "has_pedals", &pedals);
    if (pedals) {
        DebugPrint("has_pedals");
        digBraking = 0;
        digThrottle = 0;
    }
    BindInputToDevice((&freeG[0]), "Button 6");
    BindInputToDevice((&freeG[1]), "Button 7");
    BindInputToDevice((&freeG[2]), "Button 1");
    BindInputToDevice((&freeG[3]), "Button 2");
    BindInputToDevice((&freeG[4]), "POV Front");
    BindInputToDevice((&freeG[5]), "POV Left");
    BindInputToDevice((&freeRev), "POV Right");
    {
        int j;
        for (j = 0; j < 6; j++) {
            sprintf(buf, "free_g%d", j + 1);
            SaveInputBinding((&freeG[j]), buf, option_section);
        }
    }
    SaveInputBinding((&freeRev), "free_reverse", option_section);
    {
        s32 c = ch;
        steerLeftButton.ch = c;
        steerRightButton.ch = c;
        steer2LeftButton.ch = c;
        steer2RightButton.ch = c;
        throttleButton.ch = c;
        brakingButton.ch = c;
        eBrakeButton.ch = c;
        throttle2Button.ch = c;
        braking2Button.ch = c;
        digThrottleButton.ch = c;
        digBrakingButton.ch = c;
        reverseButton.ch = c;
        altReverseButton.ch = c;
        upshiftButton.ch = c;
        downshiftButton.ch = c;
        clutchButton.ch = c;
        hornButton.ch = c;
        horn2Button.ch = c;
        airliftButton.ch = c;
        viewButton.ch = c;
        raceInfoButton.ch = c;
        carInfoButton.ch = c;
        mirrorControlButton.ch = c;
        helpButton.ch = c;
        lookLeftButton.ch = c;
        lookRightButton.ch = c;
        lookBackButton.ch = c;
        pitchUpButton.ch = c;
        pitchDownButton.ch = c;
        rollLeftButton.ch = c;
        rollRightButton.ch = c;
        dpad[0].ch = c;
        dpad[1].ch = c;
        dpad[2].ch = c;
        dpad[3].ch = c;
        b344 = 0;
        if (ReadJoyStatus(&info, c) && (info.info.b & 0x10)) {
            b344 = 1;
        }
        b344 = 1;
    }
}

extern "C" {

inline void UpdateRumbleEffects(PhysDriver* driver) {
    f32 k = gForceFeedbackTorqueGain;
    if (!IsPhysicsPaused() && !IsPhysicsPacketPlayback() && !IsInterludePlaying() && driver->force_feedback_enabled && driver->rumble) {
        fn_802E85AC(driver->ch, driver->rumA[2] + driver->rumA[0] * k, driver->rumA[1] * k);
        f32 b1 = driver->rumB[1];
        fn_802E85A8(driver->ch, driver->rumB[0] * k, b1, driver->rumB[2] * k);
        SetRemoteRumble(driver->ch, 0.4f * FAbs(driver->rumC[0] * k), FAbs(driver->rumC[1]));
    } else {
        StopRumble(driver->ch);
    }
}

inline f32 GetAbsoluteValue(f32 x) {
    return AbsD(x);
}

}  // extern "C"

extern "C" void PhysDriverUpdate(f32 dt) {
    if (!gDriverInputInitialized) {
        PhysDriver* d;
        GamePanic("I don't expect PhysDriverUpdate (fg) to be used");
        InitializeJoyStatus(1);
        for (int i = 0; i < 4; i++) {
            d = gPhysDrivers[i];
            if (d) {
                d->Update(dt);
            }
        }
    }
}

int PhysDriver::vf5C(void) {
    return forced || IsDigitalBinding(&steerLeftButton) || IsDigitalBinding(&steerRightButton);
}

extern "C" void UpdatePhysDrivers(f32 dt) {
    if (gDriverInputInitialized) {
        if (!IsPhysicsPaused() && !IsPhysicsPacketPlayback()) {
            PhysDriver* d;
            int i;
            InitializeJoyStatus(1);
            for (i = 0; i < 4; i++) {
                d = gPhysDrivers[i];
                if (d) {
                    d->Update(dt);
                }
            }
        } else {
            int i;
            for (i = 0; i < 4; i++) {
                PhysDriver* d = gPhysDrivers[i];
                if (d) {
                    d->rumC[0] = 0.0f;
                    d->rumC[1] = 0.0f;
                    d->rumA[2] = 0.0f;
                    d->rumA[1] = 0.0f;
                    d->rumA[0] = 0.0f;
                    d->rumB[2] = 0.0f;
                    d->rumB[1] = 0.0f;
                    d->rumB[0] = 0.0f;
                    if (d->ch >= 0) {
                        StopRumble(d->ch);
                    }
                }
            }
        }
    }
}


extern "C" void InitDriverInput(void) {
    PhysDriver* d;
    SyncOptionBool(8, "smoothing", &gDriverSmoothing);
    gDriverInputInitialized = true;
    for (int i = 0; i < 4; i++) {
        d = gPhysDrivers[i];
        if (d) {
            d->Init();
        }
    }
}

inline PhysDriver::PhysDriver(int i) {
    car = i;
    ch = GetPlayerController(i);
    rumble = 0;
    if (AreRivalsEnabled()) {
        f348 = 0x10;
    } else {
        f348 = i + 0xC;
    }
    option_section = ch + 8;
    f33C = 0.0f;
    helpHeld = 0;
    force_feedback_enabled = 0;
    b5E = 1;
    nonlin = 1.0f;
    steerDead = 0.0f;
    steerSpeed = 1.0f;
    steerOver = 0.1f;
    thrDead = 0.1f;
    thrSpeed = 1.0f;
    thrOver = 0.1f;
    brkDead = 0.1f;
    brkSpeed = 1.0f;
    brkOver = 0.1f;
    gear = 0;
    maxGear = 0;
    steer = 0.0f;
    steerAdd = 0.0f;
    brake = 0.0f;
    throttle = 0.0f;
    brakeAdd = 0.0f;
    throttleAdd = 0.0f;
    clutchInput = 0.0f;
    eBrakeInput = 0.0f;
    hornHeld = 0;
    throttleJustPressed = 0;
    airliftHeld = 0;
    shiftHeld = 0;
    reverseHeld = 0;
    rumA[2] = 0.0f;
    rumA[1] = 0.0f;
    rumA[0] = 0.0f;
    rumB[2] = 0.0f;
    rumB[1] = 0.0f;
    rumB[0] = 0.0f;
    rumC[1] = 0.0f;
    rumC[0] = 0.0f;
    lookInput = 0.0f;
    lookBackHeld = 0;
    forced = 0;
    freeShift = 0;
    b342 = 0;
    b343 = 0;
    b344 = 0;
    Init();
}

extern "C" PhysDriver* GetOrCreatePhysDriver(int i) {
    if (!gPhysDrivers[i]) {
        gPhysDrivers[i] = new ("DriverInterface") PhysDriver(i);
    }
    return gPhysDrivers[i];
}

DButton::DButton(s32 channel) {
    ch = channel;
    bC = 0;
}

DriverInterface::DriverInterface(void) {}

void DriverInterface::Buttons(void) {}

void DriverInterface::SetRumble(u8 on) {}

void DriverInterface::PushTiltHistory(void) {}

s32 PhysDriver::vf70(void) { return option_section; }

s32 PhysDriver::vf6C(void) { return f348; }

void PhysDriver::SetRumbleA(f32 a, f32 b, f32 c) {
    rumA[0] = a;
    rumA[1] = b;
    rumA[2] = c;
}

void PhysDriver::SetRumbleB(f32 a, f32 b, f32 c) {
    rumB[0] = a;
    rumB[1] = b;
    rumB[2] = c;
}

void PhysDriver::SetRumbleC(f32 a, f32 b) {
    rumC[0] = a;
    rumC[1] = b;
}

void PhysDriver::SetMaxGear(int gear_limit) {
    maxGear = gear_limit;
    if (gear > gear_limit) {
        gear = gear_limit;
    }
}

f32 PhysDriver::Steer(void) {
    f32 hi = MAX(steer, 1.0f);
    f32 lo = MIN(steer, -1.0f);
    hi = MIN(hi, steer + steerAdd);
    hi = MAX(hi, lo);
    if (vf5C()) {
        hi = steer;
    }
    return hi;
}

f32 PhysDriver::Throttle(void) { return MIN(throttle + throttleAdd, 1.0f); }

f32 PhysDriver::Brake(void) { return MIN(brake + brakeAdd, 1.0f); }

f32 PhysDriver::ClutchEngagement(void) {
    f32 t = 1.1f - 1.2f * clutchInput;
    t = MAX(0.0f, t);
    return MIN(1.0f, t);
}

f32 PhysDriver::EBrake(void) { return eBrakeInput; }

s32 PhysDriver::Gear(void) { return gear; }

void PhysDriver::SetGear(s32 requested_gear) { gear = requested_gear; }

void PhysDriver::SetThrottle(f32 throttle_input) {
    throttle_input = MIN(1.0f, throttle_input);
    throttle_input = MAX(throttle_input, 0.0f);
    throttle = throttle_input;
}

void PhysDriver::Buttons(void) {
    if (IsBindingJustPressed(&raceInfoButton)) {
        PostPlayerButtonEvent(car, 2, 0);
    }
    if (IsBindingJustPressed(&carInfoButton)) {
        PostPlayerButtonEvent(car, 1, 0);
    }
    if (IsBindingJustPressed(&mirrorControlButton)) {
        PostPlayerButtonEvent(car, 3, 0);
    }
    if (IsBindingJustPressed(&viewButton)) {
        PostPlayerButtonEvent(car, 0, 0);
    }
    for (int i = 0; i < 4; i++) {
        if (IsBindingJustPressed(&dpad[i])) {
            PostPlayerButtonEvent(car, 4, i);
            break;
        }
    }
}

void PhysDriver::SetRumble(u8 on) {
    rumble = on;
    if (!on && ch >= 0) {
        StopRumble(ch);
    }
}

void PhysDriver::PushTiltHistory(void) {
    if (ch >= 0 && GetCameraMode(car) != 0x11) {
        PushRemoteTiltHistory(ch);
    }
}

u8 PhysDriver::Horn(void) { return hornHeld; }

u8 PhysDriver::ThrottlePressed(void) { return throttleJustPressed; }

u8 PhysDriver::Airlift(void) { return airliftHeld; }

u8 PhysDriver::Reverse(void) { return reverseHeld; }

u8 PhysDriver::Help(void) { return helpHeld; }

f32 PhysDriver::Look(void) { return lookInput; }

f32 PhysDriver::Pitch(void) { return pitchInput; }

f32 PhysDriver::Roll(void) { return rollInput; }

u8 PhysDriver::LookBack(void) { return lookBackHeld; }

int PhysDriver::vf60(void) {
    return forced || IsDigitalBinding(&brakingButton);
}

int PhysDriver::vf64(void) {
    return forced || IsDigitalBinding(&throttleButton);
}

u8 PhysDriver::vf68(void) { return b344; }
