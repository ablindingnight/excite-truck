#ifndef GAME_PHYSDRIVER_H
#define GAME_PHYSDRIVER_H

// Physics drivers (physdriver.cpp): DriverInterface, the input slots playcar.cpp's replay Recorder reads each tick,
// and PhysDriver, one local player's Wii Remote bindings and state. Member names are reconstructed.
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
    // Does no input or rumble cleanup when a physical driver is destroyed.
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
    s32 ch;         // offset 0x8: controller channel of that player, = the slot in play (4 when none: league.cpp)
    // Steer input, negative left: buttons ramp it within -1 to 1 and recentre it; an axis goes through the dead zone.
    f32 steer;      // offset 0xC
    f32 steerAdd;   // offset 0x10: second steering input (steer2 buttons), added to steer by Steer()
    // Brake input, 0 to 1: a digital button adds 12 x brkSpeed a second less a 6 x bleed; Brake() adds brakeAdd.
    f32 brake;      // offset 0x14
    f32 brakeAdd;   // offset 0x18: second brake input (braking2 binding), added to brake
    f32 clutchInput;  // offset 0x1C: clutch pedal 0 to 1; ClutchEngagement is 1 when it is nearly 0
    // Before throttleAdd is added: a ramp if gamePad, dthr or a digital binding is used, else deadzone and overshoot.
    f32 throttle;   // offset 0x20
    f32 throttleAdd;  // offset 0x24: second throttle input (throttle2 binding), added to throttle
    // EBrake returns the raw sample, initially zero. The default e_brake binding is empty.
    f32 eBrakeInput;        // offset 0x28
    // Wii Remote steering: the axis is rjoy.cpp's CalculateSteerResponse(-2 x KPAD acc.z, in g). This dead zone, 0.05
    // (Init, and ResetControls' steer_dead_spot), and steerOver 0.1 (Init) start it above 0.043 of the axis (0.064 g of
    // acc.z) and make it full from 0.913 (0.46 g).
    f32 steerDead;    // offset 0x2C: dead zone, option steer_dead_spot
    f32 steerOver;    // offset 0x30: overshoot (full output reached early), option steer_overshoot
    f32 steerSpeed;   // offset 0x34: how fast keys move the steering, option steer_speed
    f32 thrDead;      // offset 0x38: throttle dead zone, option throttle_dead_spot
    // Throttle axis overshoot, 0.35 from ResetControls. No effect: Button 1 is digital and throttle2 is unbound.
    f32 thrOver;      // offset 0x3C
    // Gamepad and digital throttle ramps rise at 6 times thrSpeed and fall at 9 times thrSpeed.
    f32 thrSpeed;     // offset 0x40
    f32 brkDead;      // offset 0x44: brake dead zone, option brake_dead_spot
    // Brake axis overshoot, 0.1 from ResetControls. No effect: Button 2 is digital and braking2 is unbound.
    f32 brkOver;      // offset 0x48
    // Digital brake ramp rate: 2 from Init (option "brake_speed", left at that; min 0.02); net 6x up and down a second.
    f32 brkSpeed;     // offset 0x4C
    s32 gear;       // offset 0x50: selected gear, -1 reverse, 0 when no gear is selected
    s32 maxGear;    // offset 0x54: highest gear the car has (SetMaxGear)
    // Boost: either horn binding can set this. Fewer than 40 ticks since a pause or race reset force it off.
    u8 hornHeld;         // offset 0x58
    u8 shiftHeld;         // offset 0x59: a shift button is down, so one press changes one gear
    // Ordinary shifting samples either reverse button, both unbound by default. Free shift leaves this flag alone.
    u8 reverseHeld;         // offset 0x5A
    // Help returns the last held state. The horn's pause guard (39 ticks after a pause or race reset) leaves it alone.
    u8 helpHeld;         // offset 0x5B
    u8 force_feedback_enabled;         // offset 0x5C: 0 until Init, then 1; gates UpdateRumbleEffects
    // New press of the primary throttle binding. The secondary throttle and SetThrottle do not set this flag.
    u8 throttleJustPressed;         // offset 0x5D
    // The constructor and Init both set this byte to 1. No game code reads it.
    u8 b5E;         // offset 0x5E
    u8 pad5F;
    f32 nonlin;     // offset 0x60: steering curve strength 0 to 1, option nonlinear_steering
    f32 nonlin2;    // offset 0x64: second curve term, from the part of the option above 1
    // Airlift returns the held sample. The arena respawn test short circuits because gAirliftEnabled stays zero.
    u8 airliftHeld;         // offset 0x68
    u8 pad69[0x6C - 0x69];
    // steer_left binding. A press decreases steer on the digital path. The axis path subtracts left from right.
    DButton steerLeftButton;    // offset 0x6C
    // Joy Right axis: rjoy's steering value x (from KPAD acc.z), + to the right. Steering takes right minus left. The
    // button ramp is unused with the shipped bindings.
    DButton steerRightButton;    // offset 0x7C
    // Button 1 (the remote's 2). The digital fallback can drive throttle while the press test still uses this one.
    DButton throttleButton;    // offset 0x8C
    // Button 2 (the remote's 1) in the US game. IsDigitalBrake tests this binding or gamePad. The fallback is empty.
    DButton brakingButton;    // offset 0x9C
    // The e_brake binding starts empty. If bound, it supplies an axis value without the 0.2 held-button threshold.
    DButton eBrakeButton;    // offset 0xAC
    // Unbound in the US game. If Button 1 is missing, Update falls back to this binding and reads zero.
    DButton digThrottleButton;    // offset 0xBC
    // Unbound in the US game. If Button 2 is missing, Update falls back to this binding and reads zero.
    DButton digBrakingButton;    // offset 0xCC
    // Unbound in the US game. Update reads zero for throttleAdd and skips the digital ramp.
    DButton throttle2Button;    // offset 0xDC
    // Unbound in the US game. Update reads zero for brakeAdd and skips the digital ramp.
    DButton braking2Button;    // offset 0xEC
    // Primary reverse starts unbound. If held it skips alt_reverse. Free shift skips both tests.
    DButton reverseButton;    // offset 0xFC
    // Unbound fallback for ordinary reverse. Free shift uses its own reverse binding.
    DButton altReverseButton;   // offset 0x10C
    // First horn control tested: POV Any (any +Control Pad direction). Off for 39 ticks after a pause or race reset.
    DButton hornButton;   // offset 0x11C
    // The standard preset leaves horn2 empty. It shares the pause guard and is checked only if the first horn is up.
    DButton horn2Button;   // offset 0x12C
    // Unused: never bound, and the player auto-shifts. Pressed, it would beat downshift and latch, even at max gear.
    DButton upshiftButton;   // offset 0x13C
    // Unused: never bound, and the player auto-shifts. Pressed without upshift, it would shift down, as far as -1.
    DButton downshiftButton;   // offset 0x14C
    // No shipped clutch binding. Update would ramp a digital input up at 10 per second and down at 5.
    DButton clutchButton;   // offset 0x15C
    // Help, Button 5 (A), sampled as a held button. The player car detects the new press from successive samples.
    DButton helpButton;   // offset 0x16C
    // The unbound airlift control is still polled. The player never enables the arena respawn check.
    DButton airliftButton;   // offset 0x17C
    // If assigned, steer2_left subtracts after centering. It starts unbound and digital steering ignores it.
    DButton steer2LeftButton;   // offset 0x18C
    // Unbound by default. Adds the step the left control subtracts before clamping secondary steering to [-1, 1].
    DButton steer2RightButton;   // offset 0x19C
    // Unbound by default. The left sample reduces the look target before filtering. playcar's ReadControls ignores
    // Look's result.
    DButton lookLeftButton;   // offset 0x1AC
    // Unbound positive side of the look axis. The filtered target moves lookInput by at most four times dt per update.
    DButton lookRightButton;   // offset 0x1BC
    // Sampled first for rear view. Mirror control can force it on. Both bindings start empty.
    DButton lookBackButton;   // offset 0x1CC
    // Unused (free shift is never on): six forward gear bindings; the last pressed slot found wins, then freeRev.
    DButton freeG[6];  // offset 0x1DC
    // Unused (free shift is never on). Defaults to POV Right; it would override the forward gear buttons.
    DButton freeRev;   // offset 0x23C
    // Button 4 (Minus). A new press posts event (0, 0) after mirror control and before the directions; no effect.
    DButton viewButton;   // offset 0x24C
    // Unbound by default. A new race_info press posts (2, 0) first and later presses can replace that ID.
    DButton raceInfoButton;   // offset 0x25C
    // Unbound by default. A car_info press posts (1, 0) over race_info before mirror, view and direction checks.
    DButton carInfoButton;   // offset 0x26C
    // Holding mirror_control forces the rear view input. A new press also posts player button event 3.
    DButton mirrorControlButton;   // offset 0x27C
    // Joy Down: rjoy's tilt value y = -4 / (3 pi) x rjoy's angle (rad, -atan2(acc.x, -acc.y)), clamped to -1..1;
    // + when the far end tips back (measured). It is subtracted from pitch_down, so pitch is -y, -1 to 1.
    DButton pitchUpButton;   // offset 0x28C
    // Starts with Joy Up in the default bindings. Pitch reports pitch_down minus pitch_up.
    DButton pitchDownButton;   // offset 0x29C
    // Unbound after ResetAllControls clears JB Left. The driver subtracts roll_left from roll_right.
    DButton rollLeftButton;   // offset 0x2AC
    // ResetAllControls clears JB Right. Roll reports right minus left before the car applies its direction sign.
    DButton rollRightButton;   // offset 0x2BC
    // Four directional bindings from sel_up, sel_down, sel_left and sel_right (POV). Init assigns all four to pad c.
    DButton dpad[4];  // offset 0x2CC
    f32 rumA[3];    // offset 0x30C: rumble set by SetRumbleA; UpdateRumbleEffects passes it to an empty stub
    f32 rumB[3];    // offset 0x318: rumble set by SetRumbleB; UpdateRumbleEffects passes it to an empty stub
    f32 rumC[2];    // offset 0x324: Wii Remote rumble set by SetRumbleC; only the first value reaches the motor
    f32 lookInput;       // offset 0x32C: look left/right axis, eased toward its target; nothing uses Look()'s value
    // Pitch down minus pitch up; < 0 = nose up. The recorder maps it to a byte and the car receives the signed command.
    f32 pitchInput;       // offset 0x330
    // Right minus left. Empty bindings give zero, recorded as byte 128 and decoded near +1/255 before mirror reversal.
    f32 rollInput;       // offset 0x334
    // Rear view request from the look-back binding. Holding the mirror control also sets it.
    u8 lookBackHeld;        // offset 0x338
    u8 pad339[3];
    // Creating a controller driver clears this float. No input calculation reads it.
    f32 f33C;       // offset 0x33C
    bool gamePad;     // offset 0x340: option game_pad; steering, throttle and brake use the digital ramps
    // Unused: option free_shift, never set (Init writes 0, no other writer); on, gears would come from freeG/freeRev.
    bool freeShift;   // offset 0x341
    bool steering_gain_boost;        // offset 0x342: pad flag 8: linear steering times 1.5; never set (no pad has it)
    bool linear_steering;        // offset 0x343: input kind 4 or pad flag 2 or 8; skips the curve. Never set
    // Set even if reading the pad fails. Axis steering then uses dead zone and overshoot without the two curves.
    bool is_wii_remote;  // offset 0x344
    bool digThrottle;  // offset 0x345: option digital_throttle; cleared when the player has pedals
    bool digBraking;  // offset 0x346: option digital_braking; cleared when the player has pedals
    u8 pad347;
    s32 driving_option_section;       // offset 0x348: PLAYER_CAREER (16) with rivals, never on; else PLAYER0 + player
    s32 option_section;       // offset 0x34C: this controller's section, CONTROL + the channel it was built with
    // Rumble allowed (SetRumble). playcar's ReadControls sets it each tick: on only while recording (not in a replay),
    // not frozen, the tutorial challenge list closed and no damage; off (also while the AI drives) stops the motor.
    u8 rumble;      // offset 0x350
};

int ResetPhysDrivers(void);
void FreePhysDrivers(void);
void PhysDriverUpdate(f32 dt);
void UpdatePhysDrivers(f32 dt);
void InitDriverInput(void);
PhysDriver* GetOrCreatePhysDriver(int i);

#endif
