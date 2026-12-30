#ifndef GAME_PHYSDRIVER_H
#define GAME_PHYSDRIVER_H

// Existing physical-input driver records and interface, shared with their real controls-menu consumer.
// Reconstructed member names; option flags match the boolean option API.
#include "game/common.h"
#include "game/binding.h"

// A binding that knows its controller from the start.
struct DButton : Binding {
    DButton(s32 channel = 0);
};

struct ValTable;

// PhysDriver's control interface. The car's replay recorder holds the input source
// and forwards rumble settings through it.
class DriverInterface {
public:
    DriverInterface(void);
    virtual void SetMaxGear(int g) = 0;  // 0x8
    virtual f32 Steer(f32 speed) = 0;         // 0xC
    virtual f32 Throttle(void) = 0;      // 0x10
    virtual f32 Brake(void) = 0;         // 0x14
    virtual f32 ClutchEngagement(void) = 0;  // 0x18
    virtual f32 EBrake(void) = 0;          // 0x1C
    virtual s32 Gear(void) = 0;          // 0x20
    virtual void SetGear(s32 g) = 0;     // 0x24
    virtual void SetThrottle(f32 v) = 0;  // 0x28
    virtual int Horn(void) = 0;           // 0x2C
    virtual int ThrottleJustPressed(void) = 0;           // 0x30
    virtual int Reverse(void) = 0;           // 0x34
    virtual int Help(void) = 0;           // 0x38
    virtual int Airlift(void) = 0;           // 0x3C
    virtual f32 Look(void) = 0;          // 0x40
    virtual f32 Pitch(void) = 0;          // 0x44
    virtual f32 Roll(void) = 0;          // 0x48
    virtual int LookBack(void) = 0;           // 0x4C
    virtual void SetRumbleA(f32 a, f32 b, f32 c) = 0;  // 0x50
    virtual void SetRumbleB(f32 a, f32 b, f32 c) = 0;  // 0x54
    virtual void SetRumbleC(f32 a, f32 b) = 0;         // 0x58
    virtual int IsDigitalSteer(void) = 0;          // 0x5C
    virtual int IsDigitalBrake(void) = 0;          // 0x60
    virtual int IsDigitalThrottle(void) = 0;          // 0x64
    virtual u8 IsWiiRemote(void) = 0;    // 0x68
    virtual s32 DrivingOptionSection(void) = 0;          // 0x6C
    virtual s32 OptionSection(void) = 0;          // 0x70
    virtual void Buttons(void);          // 0x74
    virtual void SetRumble(u8 on);       // 0x78
    virtual void PushTiltHistory(void);  // 0x7C
    virtual ~DriverInterface(void) {}    // 0x80
};

// Player input driver cached in gPhysDrivers. Holds button bindings, steering,
// pedal and gear state, and rumble settings.
class PhysDriver : public DriverInterface {
public:
    PhysDriver(int i);
    void Init(void);
    void Update(f32 dt);
    virtual void SetMaxGear(int gear_limit);
    virtual f32 Steer(f32 speed);
    virtual f32 Throttle(void);
    virtual f32 Brake(void);
    virtual f32 ClutchEngagement(void);
    virtual f32 EBrake(void);
    virtual s32 Gear(void);
    virtual void SetGear(s32 requested_gear);
    virtual void SetThrottle(f32 throttle_input);
    virtual int Horn(void);
    virtual int ThrottleJustPressed(void);
    virtual int Reverse(void);
    virtual int Help(void);
    virtual int Airlift(void);
    virtual f32 Look(void);
    virtual f32 Pitch(void);
    virtual f32 Roll(void);
    virtual int LookBack(void);
    virtual void SetRumbleA(f32 a, f32 b, f32 c);
    virtual void SetRumbleB(f32 a, f32 b, f32 c);
    virtual void SetRumbleC(f32 a, f32 b);
    virtual int IsDigitalSteer(void);
    virtual int IsDigitalBrake(void);
    virtual int IsDigitalThrottle(void);
    virtual u8 IsWiiRemote(void);
    virtual s32 DrivingOptionSection(void);
    virtual s32 OptionSection(void);
    virtual void Buttons(void);
    virtual void SetRumble(u8 on);
    virtual void PushTiltHistory(void);
    s32 player;     // offset 0x4: local player slot
    s32 ch;         // offset 0x8: controller channel of that player (4 when none: InitializeLeagueData)
    f32 steer;      // offset 0xC
    f32 steerAdd;   // offset 0x10: second steering input (steer2 buttons), added to steer by Steer()
    f32 brake;      // offset 0x14
    f32 brakeAdd;   // offset 0x18: second brake input (braking2 binding), added to brake
    f32 clutchInput;  // offset 0x1C: clutch pedal 0 to 1; ClutchEngagement is 1 when it is nearly 0
    // Before throttleAdd is added: a ramp if gamePad, dthr or a digital binding is used, else deadzone and overshoot.
    f32 throttle;   // offset 0x20
    f32 throttleAdd;  // offset 0x24: second throttle input (throttle2 binding), added to throttle
    f32 eBrakeInput;        // offset 0x28
    f32 steerDead;    // offset 0x2C: dead zone, option steer_dead_spot
    f32 steerOver;    // offset 0x30: overshoot (full output reached early), option steer_overshoot
    f32 steerSpeed;   // offset 0x34: how fast keys move the steering, option steer_speed
    f32 thrDead;      // offset 0x38: throttle dead zone, option throttle_dead_spot
    // Throttle axis overshoot. Constructor sets 0.1, Init falls back to 0.5 and ResetControls supplies 0.35.
    f32 thrOver;      // offset 0x3C
    // Gamepad and digital throttle ramps rise at 6 times thrSpeed and fall at 9 times thrSpeed.
    f32 thrSpeed;     // offset 0x40
    f32 brkDead;      // offset 0x44: brake dead zone, option brake_dead_spot
    // brake_overshoot for both brake axes. Starts at 0.1 and affects the input scale before clamping.
    f32 brkOver;      // offset 0x48
    f32 brkSpeed;     // offset 0x4C
    s32 gear;       // offset 0x50: selected gear, -1 reverse, 0 when no gear is selected
    s32 maxGear;    // offset 0x54: highest gear the car has (SetMaxGear)
    // Either horn binding can set this. Fewer than 40 frames since pause forces it off.
    u8 hornHeld;         // offset 0x58
    u8 shiftHeld;         // offset 0x59: a shift button is down, so one press changes one gear
    u8 reverseHeld;         // offset 0x5A
    u8 helpHeld;         // offset 0x5B
    u8 force_feedback_enabled;         // offset 0x5C: 0 until Init, then 1; gates UpdateRumbleEffects
    u8 throttleJustPressed;         // offset 0x5D
    // The constructor and Init both set this byte to 1. No game code reads it.
    u8 b5E;         // offset 0x5E
    u8 pad5F;
    f32 nonlin;     // offset 0x60: steering curve strength 0 to 1, option nonlinear_steering
    f32 nonlin2;    // offset 0x64: second curve term, from the part of the option above 1
    u8 airliftHeld;         // offset 0x68
    u8 pad69[0x6C - 0x69];
    // steer_left binding. A press decreases steer on the digital path. The axis path subtracts left from right.
    DButton steerLeftButton;    // offset 0x6C
    // steer_right binding. A press adds to steer on the button path. The axis path takes right minus left.
    DButton steerRightButton;    // offset 0x7C
    // Primary throttle binding. The digital fallback can drive throttle while the press test still uses this one.
    DButton throttleButton;    // offset 0x8C
    // Primary braking binding. Update can fall back to digBrakingButton, but IsDigitalBrake checks this one or gamePad.
    DButton brakingButton;    // offset 0x9C
    DButton eBrakeButton;    // offset 0xAC
    // ResetControls leaves dig_throttle unbound. Selected if throttle is missing or digital is requested and it exists.
    DButton digThrottleButton;    // offset 0xBC
    // ResetControls leaves dig_braking unbound. Selected if braking is missing or digital is requested and it exists.
    DButton digBrakingButton;    // offset 0xCC
    // throttle2 sets throttleAdd. Ramp for gamePad or a digital binding. Otherwise use thrDead and thrOver.
    DButton throttle2Button;    // offset 0xDC
    // braking2 sets brakeAdd. For gamePad or digital input, decay before adding on press. Else use brkDead and brkOver.
    DButton braking2Button;    // offset 0xEC
    DButton reverseButton;    // offset 0xFC
    DButton altReverseButton;   // offset 0x10C
    DButton hornButton;   // offset 0x11C
    DButton horn2Button;   // offset 0x12C
    DButton upshiftButton;   // offset 0x13C
    DButton downshiftButton;   // offset 0x14C
    // Clutch input rises at 10 per second and falls at 5 for a digital binding. Otherwise it takes the axis value.
    DButton clutchButton;   // offset 0x15C
    DButton helpButton;   // offset 0x16C
    DButton airliftButton;   // offset 0x17C
    DButton steer2LeftButton;   // offset 0x18C
    DButton steer2RightButton;   // offset 0x19C
    DButton lookLeftButton;   // offset 0x1AC
    DButton lookRightButton;   // offset 0x1BC
    DButton lookBackButton;   // offset 0x1CC
    // Six forward gear bindings. The last pressed slot found wins, then a pressed reverse binding overrides it.
    DButton freeG[6];  // offset 0x1DC
    DButton freeRev;   // offset 0x23C
    DButton viewButton;   // offset 0x24C
    DButton raceInfoButton;   // offset 0x25C
    DButton carInfoButton;   // offset 0x26C
    // Holding mirror_control forces the rear view input. A new press also posts player button event 3.
    DButton mirrorControlButton;   // offset 0x27C
    DButton pitchUpButton;   // offset 0x28C
    DButton pitchDownButton;   // offset 0x29C
    DButton rollLeftButton;   // offset 0x2AC
    DButton rollRightButton;   // offset 0x2BC
    // Four directional bindings from sel_up, sel_down, sel_left and sel_right. Init assigns all four to pad c.
    DButton dpad[4];  // offset 0x2CC
    f32 rumA[3];    // offset 0x30C: rumble set by SetRumbleA; UpdateRumbleEffects passes it to an empty stub
    f32 rumB[3];    // offset 0x318: rumble set by SetRumbleB; UpdateRumbleEffects passes it to an empty stub
    f32 rumC[2];    // offset 0x324: Wii Remote rumble set by SetRumbleC; only the first value reaches the motor
    f32 lookInput;       // offset 0x32C: look left/right axis, eased toward its target; nothing uses Look()'s value
    f32 pitchInput;       // offset 0x330
    f32 rollInput;       // offset 0x334
    // Rear view request from the look-back binding. Holding the mirror control also sets it.
    u8 lookBackHeld;        // offset 0x338
    u8 pad339[3];
    f32 f33C;       // offset 0x33C
    bool gamePad;     // offset 0x340: option game_pad; steering, throttle and brake use the digital ramps
    bool freeShift;   // offset 0x341: option free_shift; gears come from the freeG buttons directly
    bool steering_gain_boost;        // offset 0x342: pad flag 8: linear steering times 1.5; never set (no pad has it)
    bool linear_steering;        // offset 0x343: input kind 4 or pad flag 2 or 8; skips the curve. Never set
    // Set even if reading the pad fails. Axis steering then uses dead zone and overshoot without the two curves.
    bool is_wii_remote;  // offset 0x344
    bool digThrottle;  // offset 0x345: option digital_throttle; cleared when the player has pedals
    bool digBraking;  // offset 0x346: option digital_braking; cleared when the player has pedals
    u8 pad347;
    s32 driving_option_section;       // offset 0x348: PLAYER_CAREER (16) with rivals, never on; else PLAYER0 + player
    s32 option_section;       // offset 0x34C: this controller's section, CONTROL + the channel it was built with
    u8 rumble;      // offset 0x350: rumble allowed (SetRumble); off stops the motor
};

int ResetPhysDrivers(void);
void FreePhysDrivers(void);
void PhysDriverUpdate(f32 dt);
void UpdatePhysDrivers(f32 dt);
void InitDriverInput(void);
PhysDriver* GetOrCreatePhysDriver(int i);

#endif
