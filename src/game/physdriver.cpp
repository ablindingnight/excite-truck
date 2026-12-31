// Physics drivers: each local player's Wii Remote, read once a physics tick (1/59.94 s) into the truck's controls; AI
// trucks don't use them (aidriver.cpp). playcar's replay Recorder makes one PhysDriver per local player (slot 0, and 1
// in Versus; slot i reads remote channel i, league.cpp) and reads it later in the same tick. physics.cpp clears them at
// race start and deletes them at race end; retries and replays keep them. No mode tests here; replays drive from the
// recording. Bindings: controls.cpp's "NES Grip" set (remote held sideways), reset at boot, never changed in play.
// Steer: turn the remote (KPAD acc.z; "turn right = steer right", measured), -1 left to +1 right, none under 0.064 g,
// full from 0.46 g (worked out at steerDead, physdriver.h). Throttle: the remote's 2 (binding "Button 1"), 0 to 1 in 12
// ticks, back in 8. Brake: its 1 ("Button 2"), full in 4 ticks, off in 5. Boost ("horn": any +Control Pad direction):
// off for 39 ticks after a pause or a race reset (start, restart, replay). Help (respawn): A. Pitch: rjoy's tilt angle,
// no dead zone, negative = nose up ("tip the far end back", measured). Rumble: one tick late, the remote gets 0.4 x
// playcar's first SetRumbleC value (push, stall); sets A and B go to empty stubs. Paused ticks only stop it.
// Dead in the US game: PhysDriverUpdate's body (flag set before any race frame); the digital steering, analog pedal,
// curve, smoothing, game_pad and has_pedals paths (axis and button bindings, Wii Remote flag always 1, options never
// set); every unbound control (second inputs, clutch, e-brake, reverse, gears, look, look back, mirror, roll, airlift,
// car and race info); 5 of the 6 ff_ values; the tilt history (never read); the button events' effects (Buttons).
// Talks to: playcar, rjoy, joy, inputbind, options, controls, league, phystask, physics, cammgr.
#include "game/cammgr.h"
#include "game/mem.h"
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
#include "game/phystask.h"
#include "game/binding.h"

struct DButton;



#include "game/physdriver.h"

bool gDriverInputInitialized;
bool gDriverSmoothing;
bool gPhysDriversReady;

PhysDriver* gPhysDrivers[kLocalPlayerSlots];

// The ff_ options, read by PhysDriver::Init. Only the torque gain is used (UpdateRumbleEffects); nothing reads the
// other five.
f32 gForceFeedbackDeadbandWidth = 0.15f;
f32 gForceFeedbackTorqueGain = 1.0f;
f32 gForceFeedbackInbandDamping = 0.3f;
f32 gForceFeedbackOutbandDamping = 0.1f;
f32 gForceFeedbackInbandSpring = 0.3f;
f32 gForceFeedbackOutbandSpring = 0.2f;





// Map an axis in -1..1: output is 0 up to dead / (1 + dead + over), then rises linearly to full output at (1 + dead)
// / (1 + dead + over).
f32 ApplyDeadzoneAndOvershoot(f32 x, f32 dead, f32 over) {
    f32 t = (1.0f + dead + over) * AbsFloat(x) - dead;
    t = Clamp(t, 0.0f, 1.0f);
    if (x >= 0.0f) {
        return t;
    }
    return -t;
}

// Forget all drivers (the pointers are cleared, not freed) and set the input up again. BeginPhysicsInit calls it at
// race start (FreePhysDrivers deleted the last race's); playcar's Recorder then makes new ones. Retries and replays
// keep them; playcar's truck reset sets their gear and throttle (PlayerDriver::Reset, Connect) and stops the rumble.
int ResetPhysDrivers(void) {
    gPhysDriversReady = true;
    gDriverInputInitialized = false;
    gDriverSmoothing = false;
    for (int i = 0; i < kLocalPlayerSlots; i++) {
        gPhysDrivers[i] = 0;
    }
    InitDriverInput();
    return 1;
}

// Delete the drivers. The force feedback off call made for each slot is an empty stub.
void FreePhysDrivers(void) {
    for (int i = 0; i < kLocalPlayerSlots; i++) {
        SetControllerForceFeedbackEnabled(0, i);
        if (gPhysDrivers[i]) {
            delete gPhysDrivers[i];
            gPhysDrivers[i] = 0;
        }
    }
    gPhysDriversReady = false;
}

inline void UpdateRumbleEffects(PhysDriver* driver);

// One tick's read of this player's remote (UpdatePhysDrivers, unpaused ticks). Re-runs Init if the slot's controller
// changed (never mid-race). Digital bindings ramp a value a second: steering 7.25 x steerSpeed while a side is held,
// always recentring at 4.75 x; throttle up 6 x thrSpeed, down 9 x; brake up 12 x brkSpeed, always bleeding 6 x (net
// 6 x). Axes go through the dead zone and overshoot (and the two curves, not on the Wii Remote). Then the other
// controls and gears, and last the rumble playcar set on the tick before.
inline void PhysDriver::Update(f32 dt) {
    u8 dthr;
    u8 dbrk;
    DButton* b;
    // Reinitialize if controller changed and detect analog steering/pedal capability flags.
    if (GetPlayerController(player) != ch) {
        DebugPrint("driver: controller changed for player %d", player);
        Init();
    }
    dthr = digThrottle;
    dbrk = digBraking;
    steering_gain_boost = 0;
    linear_steering = 0;
    s32 c = throttleButton.pad;
    JoyStatus info;
    // Input kind 4 and pad flags 2 and 8 would mark other controllers. None fires: GetControllerInputKind returns 3
    // and the Wii Remote reports only flags 0x10 and 0x20.
    if (GetControllerInputKind(c) == 4) {
        linear_steering = 1;
        dthr = 0;
        dbrk = 0;
    }
    if (ReadJoyStatus(&info, c)) {
        if (info.info.b & 2) {
            linear_steering = 1;
            dthr = 0;
            dbrk = 0;
        }
        if (info.info.b & 8) {
            steering_gain_boost = 1;
            linear_steering = 1;
        }
    }
    // Update primary steering (digital ramp or analog curve/smoothing) and secondary steering.
    if (gamePad || IsDigitalBinding(&steerLeftButton) || IsDigitalBinding(&steerRightButton)) {
        f32 rate;
        f32 ret = 1.9f * (rate = 2.5f * steerSpeed);
        f32 tot = ret + rate;
        if (steer > 0.0f) {
            steer = MaxF(steer - ret * dt, 0.0f);
        }
        if (steer < 0.0f) {
            steer = MinF(steer + ret * dt, 0.0f);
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
    } else {
        f32 prev = steer;
        f32 v = -GetJoystickAxisValue(&steerLeftButton) + GetJoystickAxisValue(&steerRightButton);
        if (is_wii_remote) {
            steer = ApplyDeadzoneAndOvershoot(v, steerDead, steerOver);
        } else if (!linear_steering) {
            steer = ApplyDeadzoneAndOvershoot(v, steerDead, steerOver);
            steer = steer * (1.0f + nonlin * AbsFloat(steer) - nonlin);
            steer = steer * (1.0f + nonlin2 * AbsFloat(steer) - nonlin2);
        } else {
            steer = v;
            if (steering_gain_boost) {
                steer *= 1.5f;
            }
        }
        if (gDriverSmoothing) {
            steer = Lerp(steer, prev, 0.4f);
        }
    }
    // Secondary steering always uses the digital ramp
    f32 rate = 2.5f * steerSpeed;
    f32 ret = 1.9f * rate;
    f32 tot = ret + rate;
    if (steerAdd > 0.0f) {
        steerAdd = MaxF(steerAdd - ret * dt, 0.0f);
    }
    if (steerAdd < 0.0f) {
        steerAdd = MinF(steerAdd + ret * dt, 0.0f);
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
    // Update primary and secondary throttle inputs (digital ramp or analog axis).
    b = &throttleButton;
    if (!ControlExists(&throttleButton)) {
        b = &digThrottleButton;
    } else if (dthr && ControlExists(&digThrottleButton)) {
        b = &digThrottleButton;
    }
    if (gamePad || dthr || IsDigitalBinding(b)) {
        f32 up = 6.0f * thrSpeed;
        f32 down = 1.5f * up;
        if (IsBindingPressed(b)) {
            throttle = MinF(throttle + up * dt, 1.0f);
        } else {
            throttle = MaxF(throttle - down * dt, 0.0f);
        }
    } else {
        throttle = ApplyDeadzoneAndOvershoot(GetJoystickAxisValue(b), thrDead, thrOver);
    }
    if (gamePad || IsDigitalBinding(&throttle2Button)) {
        f32 up = 6.0f * thrSpeed;
        f32 down = 1.5f * up;
        if (IsBindingPressed(&throttle2Button)) {
            throttleAdd = MinF(throttleAdd + up * dt, 1.0f);
        } else {
            throttleAdd = MaxF(throttleAdd - down * dt, 0.0f);
        }
    } else {
        throttleAdd = ApplyDeadzoneAndOvershoot(GetJoystickAxisValue(&throttle2Button), thrDead, thrOver);
    }
    // Update primary and secondary brake inputs (digital ramp or analog axis).
DButton* bb = &brakingButton;
if (!ControlExists(&brakingButton)) {
    bb = &digBrakingButton;
} else if (dbrk && ControlExists(&digBrakingButton)) {
    bb = &digBrakingButton;
}
if (gamePad || dbrk || IsDigitalBinding(bb)) {
    f32 up = 12.0f * brkSpeed;
    f32 down = 6.0f * brkSpeed;
    if (brake > 0.0f) {
        brake = MaxF(brake - down * dt, 0.0f);
    }
    if (IsBindingPressed(bb)) {
        brake += up * dt;
    }
    if (brake > 1.0f) {
        brake = 1.0f;
    }
} else {
    brake = ApplyDeadzoneAndOvershoot(GetJoystickAxisValue(bb), brkDead, brkOver);
}
    if (gamePad || IsDigitalBinding(&braking2Button)) {
        f32 up = 12.0f * brkSpeed;
        f32 down = 6.0f * brkSpeed;
        if (brakeAdd > 0.0f) {
            brakeAdd = MaxF(brakeAdd - down * dt, 0.0f);
        }
        if (IsBindingPressed(&braking2Button)) {
            brakeAdd += up * dt;
        }
        if (brakeAdd > 1.0f) {
            brakeAdd = 1.0f;
        }
    } else {
        brakeAdd = ApplyDeadzoneAndOvershoot(GetJoystickAxisValue(&braking2Button), brkDead, brkOver);
    }
    // Reads the e-brake, clutch, other buttons and look, pitch and roll axes. It checks the reverse buttons
    // only outside free shift. Free shift uses freeRev below.
    eBrakeInput = GetJoystickAxisValue(&eBrakeButton);
    if (!freeShift) {
        reverseHeld = IsBindingPressed(&reverseButton) || IsBindingPressed(&altReverseButton);
    }
    if (IsDigitalBinding(&clutchButton)) {
        if (IsBindingPressed(&clutchButton)) {
            clutchInput += 10.0f * dt;
        } else if (clutchInput > 0.0f) {
            clutchInput = MaxF(clutchInput - 5.0f * dt, 0.0f);
        }
        if (clutchInput > 1.0f) {
            clutchInput = 1.0f;
        }
    } else {
        clutchInput = GetJoystickAxisValue(&clutchButton);
    }
    helpHeld = IsBindingPressed(&helpButton);
    hornHeld = IsBindingPressed(&hornButton) || IsBindingPressed(&horn2Button);
    throttleJustPressed = IsBindingJustPressed(&throttleButton);
    if (GetFramesSincePause() < 40) {
        hornHeld = 0;
    }
    airliftHeld = IsBindingPressed(&airliftButton);
    f32 l = GetJoystickAxisValue(&lookLeftButton);
    f32 v = ApplyDeadzoneAndOvershoot(-l + GetJoystickAxisValue(&lookRightButton), 0.4f, 0.07f);
    f32 k = 4.0f * dt;
    lookInput += Clamp(v - lookInput, -k, k);
    lookBackHeld = IsBindingPressed(&lookBackButton);
    // Never true: mirror_control is never bound (controls.cpp).
    if (IsBindingPressed(&mirrorControlButton)) {
        lookBackHeld = 1;
    }
    pitchInput = GetJoystickAxisValue(&pitchDownButton) - GetJoystickAxisValue(&pitchUpButton);
    rollInput = GetJoystickAxisValue(&rollRightButton) - GetJoystickAxisValue(&rollLeftButton);
    // Update manual gear selection (sequential or direct bindings) and controller rumble.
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

// Read this controller's options, bind the buttons, and set up force feedback. A default set here counts only when its
// option is missing: ResetControls (controls.cpp) writes steer_dead_spot 0.05, nonlinear_steering 1.0,
// throttle_overshoot 0.35, brake_overshoot 0.1 and digital_throttle/braking false at boot, and those win. The
// constructor's tuning values are overwritten here (its nonlin 1.0 is only that option's default).
inline void PhysDriver::Init(void) {
    int k;
    bool pedals;
    JoyStatus info;
    char buf[0x40];
    ch = GetPlayerController(player);
    steerDead = 0.05f;
    thrDead = 0.05f;
    brkDead = 0.15f;
    steerSpeed = 1.0f;
    thrSpeed = 0.9f;
    brkSpeed = 2.0f;
    steerOver = 0.1f;
    thrOver = 0.5f;
    brkOver = 0.1f;
    gamePad = 0;
    freeShift = 0;
    // Load steering, throttle, and brake dead-zone/speed options and clamp ranges.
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
    SyncOptionBool(option_section, "game_pad", &gamePad);
    SyncOptionBool(option_section, "free_shift", &freeShift);
    b5E = 1;
    nonlin2 = Clamp(nonlin - 1.0f, 0.0f, 1.0f);
    nonlin = Clamp(nonlin, 0.0f, 1.0f);
    steerSpeed = MaxF(steerSpeed, 0.02f);
    thrSpeed = MaxF(thrSpeed, 0.02f);
    brkSpeed = MaxF(brkSpeed, 0.02f);
    if (IsDigitalSteer()) {
        nonlin = 0.0f;
    }
    SetControllerForceFeedbackEnabled(force_feedback_enabled, ch);
    const char* sel[4] = {"sel_up", "sel_down", "sel_left", "sel_right"};
    const char* pov[4] = {"POV Front", "POV Back", "POV Left", "POV Right"};
    for (k = 0; k < 4; k++) {
        BindInputKey(sel[k], pov[k], option_section);
        LoadInputBinding(&dpad[k], sel[k], option_section);
    }
    // Bind driving controls, force-feedback curves, digital/pedal flags, and free-shift gears.
    LoadInputBinding((&steerLeftButton), "steer_left", option_section);
    LoadInputBinding((&steerRightButton), "steer_right", option_section);
    LoadInputBinding((&steer2LeftButton), "steer2_left", option_section);
    LoadInputBinding((&steer2RightButton), "steer2_right", option_section);
    LoadInputBinding((&throttleButton), "throttle", option_section);
    LoadInputBinding((&brakingButton), "braking", option_section);
    LoadInputBinding((&digThrottleButton), "dig_throttle", option_section);
    LoadInputBinding((&digBrakingButton), "dig_braking", option_section);
    LoadInputBinding((&throttle2Button), "throttle2", option_section);
    LoadInputBinding((&braking2Button), "braking2", option_section);
    LoadInputBinding((&viewButton), "view", option_section);
    LoadInputBinding((&raceInfoButton), "race_info", option_section);
    LoadInputBinding((&carInfoButton), "car_info", option_section);
    LoadInputBinding((&mirrorControlButton), "mirror_control", option_section);
    LoadInputBinding((&eBrakeButton), "e_brake", option_section);
    LoadInputBinding((&reverseButton), "reverse", option_section);
    LoadInputBinding((&altReverseButton), "alt_reverse", option_section);
    LoadInputBinding((&clutchButton), "clutch", option_section);
    LoadInputBinding((&upshiftButton), "upshift", option_section);
    LoadInputBinding((&downshiftButton), "downshift", option_section);
    LoadInputBinding((&helpButton), "help", option_section);
    LoadInputBinding((&airliftButton), "airlift", option_section);
    LoadInputBinding((&hornButton), "horn", option_section);
    LoadInputBinding((&horn2Button), "horn2", option_section);
    LoadInputBinding((&lookLeftButton), "look_left", option_section);
    LoadInputBinding((&lookRightButton), "look_right", option_section);
    LoadInputBinding((&lookBackButton), "look_back", option_section);
    LoadInputBinding((&pitchUpButton), "pitch_up", option_section);
    LoadInputBinding((&pitchDownButton), "pitch_down", option_section);
    LoadInputBinding((&rollLeftButton), "roll_left", option_section);
    LoadInputBinding((&rollRightButton), "roll_right", option_section);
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
    int j;
    for (j = 0; j < 6; j++) {
        sprintf(buf, "free_g%d", j + 1);
        LoadInputBinding((&freeG[j]), buf, option_section);
    }
    LoadInputBinding((&freeRev), "free_reverse", option_section);
    // Assign the player's controller channel to every binding but the free-shift ones (freeG and freeRev keep pad 0),
    // and mark Wii Remote mode.
    s32 c = ch;
    steerLeftButton.pad = c;
    steerRightButton.pad = c;
    steer2LeftButton.pad = c;
    steer2RightButton.pad = c;
    throttleButton.pad = c;
    brakingButton.pad = c;
    eBrakeButton.pad = c;
    throttle2Button.pad = c;
    braking2Button.pad = c;
    digThrottleButton.pad = c;
    digBrakingButton.pad = c;
    reverseButton.pad = c;
    altReverseButton.pad = c;
    upshiftButton.pad = c;
    downshiftButton.pad = c;
    clutchButton.pad = c;
    hornButton.pad = c;
    horn2Button.pad = c;
    airliftButton.pad = c;
    viewButton.pad = c;
    raceInfoButton.pad = c;
    carInfoButton.pad = c;
    mirrorControlButton.pad = c;
    helpButton.pad = c;
    lookLeftButton.pad = c;
    lookRightButton.pad = c;
    lookBackButton.pad = c;
    pitchUpButton.pad = c;
    pitchDownButton.pad = c;
    rollLeftButton.pad = c;
    rollRightButton.pad = c;
    dpad[0].pad = c;
    dpad[1].pad = c;
    dpad[2].pad = c;
    dpad[3].pad = c;
    is_wii_remote = 0;
    if (ReadJoyStatus(&info, c) && (info.info.b & 0x10)) {
        is_wii_remote = 1;
    }
    is_wii_remote = 1;
}

// Pass the stored rumble values on while the race runs and rumble is on (most scaled by the torque gain); otherwise
// stop the motor. Sets A and B go to empty stubs; only set C drives the Wii Remote, and its second value is unused.
// Set C's first value is playcar's 0.033 x |CarBody::push| (m/s^2) + min(1, 10 x stallTime); the motor runs in about
// that share (times 0.4) of rjoy.cpp's motor updates (UpdateRumbleMotor's PWM, with its 5 s cut-off).
inline void UpdateRumbleEffects(PhysDriver* driver) {
    f32 k = gForceFeedbackTorqueGain;
    if (!IsPhysicsPaused() && !IsPhysicsPacketPlayback() && !IsInterludePlaying() && driver->force_feedback_enabled &&
        driver->rumble) {
        SetControllerRumbleA(driver->ch, driver->rumA[2] + driver->rumA[0] * k, driver->rumA[1] * k);
        f32 b0 = driver->rumB[0] * k;
        f32 b1 = driver->rumB[1];
        f32 b2 = driver->rumB[2] * k;
        SetControllerRumbleB(driver->ch, b0, b1, b2);
        SetRemoteRumble(driver->ch, 0.4f * AbsFloat(driver->rumC[0] * k), AbsFloat(driver->rumC[1]));
    } else {
        StopRumble(driver->ch);
    }
}

// Does nothing once InitDriverInput has run (ResetPhysDrivers clears the flag and runs InitDriverInput at once);
// before that it panics (GamePanic exits). The drivers are updated by UpdatePhysDrivers.
void PhysDriverUpdate(f32 dt) {
    if (!gDriverInputInitialized) {
        PhysDriver* d;
        GamePanic("I don't expect PhysDriverUpdate (fg) to be used");
        InitializeJoyStatus(1);
        for (int i = 0; i < kLocalPlayerSlots; i++) {
            d = gPhysDrivers[i];
            if (d) {
                d->Update(dt);
            }
        }
    }
}

// Treats steering as digital if gamePad is set or either steering binding is digital.
int PhysDriver::IsDigitalSteer(void) {
    return gamePad || IsDigitalBinding(&steerLeftButton) || IsDigitalBinding(&steerRightButton);
}

// Each physics tick: read the four remotes and update every driver; on a paused tick (or in packet playback, never on)
// read nothing, zero their rumble values and stop the motors instead.
void UpdatePhysDrivers(f32 dt) {
    if (gDriverInputInitialized) {
        if (!IsPhysicsPaused() && !IsPhysicsPacketPlayback()) {
            PhysDriver* d;
            int i;
            InitializeJoyStatus(1);
            for (i = 0; i < kLocalPlayerSlots; i++) {
                d = gPhysDrivers[i];
                if (d) {
                    d->Update(dt);
                }
            }
        } else {
            int i;
            for (i = 0; i < kLocalPlayerSlots; i++) {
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


// Read the "smoothing" option, mark input ready, and re-run Init on any driver that already exists.
void InitDriverInput(void) {
    PhysDriver* d;
    SyncOptionBool(8, "smoothing", &gDriverSmoothing);  // section 8 is CONTROL, the first controller's
    gDriverInputInitialized = true;
    for (int i = 0; i < kLocalPlayerSlots; i++) {
        d = gPhysDrivers[i];
        if (d) {
            d->Init();
        }
    }
}

// Create the driver for player slot i; option_section is CONTROL + the controller's channel.
inline PhysDriver::PhysDriver(int i) {
    player = i;
    ch = GetPlayerController(i);
    rumble = 0;
    if (AreRivalsEnabled()) {
        driving_option_section = 0x10;
    } else {
        driving_option_section = i + 0xC;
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
    gamePad = 0;
    freeShift = 0;
    steering_gain_boost = 0;
    linear_steering = 0;
    is_wii_remote = 0;
    Init();
}

// The slot's driver, created on first use.
PhysDriver* GetOrCreatePhysDriver(int i) {
    if (!gPhysDrivers[i]) {
        gPhysDrivers[i] = new ("DriverInterface") PhysDriver(i);
    }
    return gPhysDrivers[i];
}

// Stores the channel as the button's pad and clears its latch.
DButton::DButton(s32 channel) {
    pad = channel;
    latched = 0;
}

// Empty interface constructor run before PhysDriver initializes the player's controls.
DriverInterface::DriverInterface(void) {}

// Empty button hook overridden by the physical driver used for player input.
void DriverInterface::Buttons(void) {}

// Empty rumble hook bypassed by the physical driver's override.
void DriverInterface::SetRumble(u8 on) {}

// Empty tilt history hook overridden by the physical driver.
void DriverInterface::PushTiltHistory(void) {}

// Returns the binding and feedback option section saved as the original controller number plus eight.
s32 PhysDriver::OptionSection(void) { return option_section; }

// Returns 12 plus the player index for driving options. Section 16 requires rivals, which stay disabled.
s32 PhysDriver::DrivingOptionSection(void) { return driving_option_section; }

// Stores the three values of rumble set A.
void PhysDriver::SetRumbleA(f32 a, f32 b, f32 c) {
    rumA[0] = a;
    rumA[1] = b;
    rumA[2] = c;
}

// Stores the three values of rumble set B.
void PhysDriver::SetRumbleB(f32 a, f32 b, f32 c) {
    rumB[0] = a;
    rumB[1] = b;
    rumB[2] = c;
}

// Stores both rumble inputs. Only the first affects remote strength. SetRemoteRumble ignores the second.
void PhysDriver::SetRumbleC(f32 a, f32 b) {
    rumC[0] = a;
    rumC[1] = b;
}

// Sets the highest gear allowed and lowers the current gear to it if it is above.
void PhysDriver::SetMaxGear(int gear_limit) {
    maxGear = gear_limit;
    if (gear > gear_limit) {
        gear = gear_limit;
    }
}

// Steering for the physics: the two steering inputs summed and clamped, or just the first when steering is digital.
f32 PhysDriver::Steer(f32 speed) {
    f32 result = Clamp(steer + steerAdd, MinF(steer, -1.0f), MaxF(steer, 1.0f));
    if (IsDigitalSteer()) {
        result = steer;
    }
    return result;
}

// Caps the sum of both throttle inputs at one. The second binding defaults to empty.
f32 PhysDriver::Throttle(void) { return MinF(throttle + throttleAdd, 1.0f); }

// Caps the sum of both brake inputs at one. The second binding defaults to empty.
f32 PhysDriver::Brake(void) { return MinF(brake + brakeAdd, 1.0f); }

// 1 (fully engaged) while the clutch input is under about 0.08, falling linearly to 0 by about 0.92.
f32 PhysDriver::ClutchEngagement(void) {
    f32 t = 1.1f - 1.2f * clutchInput;
    t = MaxF(0.0f, t);
    return MinF(1.0f, t);
}

// Returns the sampled emergency brake input, zero with the default empty binding.
f32 PhysDriver::EBrake(void) { return eBrakeInput; }

// Returns the driver's gear before the recorder adds one for packet storage.
s32 PhysDriver::Gear(void) { return gear; }

// Stores the requested gear directly without checking the shift limits.
void PhysDriver::SetGear(s32 requested_gear) { gear = requested_gear; }

// Clamps the supplied throttle to the range from zero to one and stores it.
void PhysDriver::SetThrottle(f32 throttle_input) {
    throttle_input = Clamp(throttle_input, 0.0f, 1.0f);
    throttle = throttle_input;
}

// Post one event per just-pressed button: 0 view, 1 car info, 2 race info, 3 mirror, 4 d-pad (first direction found).
// Only 0 (Minus) and 4 are posted (the rest are never bound, controls.cpp), and neither changes anything: the race
// camera table holds only mode 4 (gameloop.cpp), and every race overlay takes only type 1000 key events. Called each
// unpaused tick by playcar's HybridDriver::UpdateControls (Recorder::Buttons), in replays too.
void PhysDriver::Buttons(void) {
    if (IsBindingJustPressed(&raceInfoButton)) {
        PostPlayerButtonEvent(player, 2, 0);
    }
    if (IsBindingJustPressed(&carInfoButton)) {
        PostPlayerButtonEvent(player, 1, 0);
    }
    if (IsBindingJustPressed(&mirrorControlButton)) {
        PostPlayerButtonEvent(player, 3, 0);
    }
    if (IsBindingJustPressed(&viewButton)) {
        PostPlayerButtonEvent(player, 0, 0);
    }
    for (int i = 0; i < 4; i++) {
        if (IsBindingJustPressed(&dpad[i])) {
            PostPlayerButtonEvent(player, 4, i);
            break;
        }
    }
}

// Turns rumble on or off; turning it off stops the motor on the driver's channel.
void PhysDriver::SetRumble(u8 on) {
    rumble = on;
    if (!on && ch >= 0) {
        StopRumble(ch);
    }
}

// Feed the Wii Remote tilt history, except in camera mode 0x11 (the blimp). No effect: nothing reads it (rjoy.cpp).
// playcar's HybridDriver::UpdateControls calls it on unpaused ticks with a wheel down.
void PhysDriver::PushTiltHistory(void) {
    if (ch >= 0 && GetCameraMode(player) != kCamBlimp) {
        PushRemoteTiltHistory(ch);
    }
}

// Returns the horn state used for boost, forced off while the ticks-since-pause count is below 40.
int PhysDriver::Horn(void) { return hornHeld; }

// Reports a new press of the primary throttle binding on the last input update.
int PhysDriver::ThrottleJustPressed(void) { return throttleJustPressed; }

// Returns the normally unbound airlift button state. The separate airlift enable flag stays clear.
int PhysDriver::Airlift(void) { return airliftHeld; }

// Returns the reverse flag sampled when free shift is off. Both bindings default to empty. Auto-reverse is separate.
int PhysDriver::Reverse(void) { return reverseHeld; }

// Returns the held help button state. The driver checks for a new press when deciding whether to respawn.
int PhysDriver::Help(void) { return helpHeld; }

// Returns the smoothed look input. Both axes default to unbound and playcar's ReadControls discards the result.
f32 PhysDriver::Look(void) { return lookInput; }

// Returns pitch-down input minus pitch-up input.
f32 PhysDriver::Pitch(void) { return pitchInput; }

// Returns right roll minus left roll. The standard horizontal grip clears both bindings.
f32 PhysDriver::Roll(void) { return rollInput; }

// Returns the look-back flag sampled from look-back or mirror. Both bindings default to empty.
int PhysDriver::LookBack(void) { return lookBackHeld; }

// Reports digital braking when gamePad is set or the primary brake binding is digital.
int PhysDriver::IsDigitalBrake(void) {
    return gamePad || IsDigitalBinding(&brakingButton);
}

// Reports digital throttle when gamePad is set or the primary throttle binding is digital.
int PhysDriver::IsDigitalThrottle(void) {
    return gamePad || IsDigitalBinding(&throttleButton);
}

// Returns the Wii Remote flag, which driver initialization sets to one regardless of the status check.
u8 PhysDriver::IsWiiRemote(void) { return is_wii_remote; }
