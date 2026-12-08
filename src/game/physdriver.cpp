// Physics driver input (0x8017EB80-0x8018185C): the per-player DriverInterface objects that turn controller
// input (dead spots, overshoot, smoothing) into steering/throttle/brake for the physics, plus rumble and
// the button event messages. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/joy.h"
#include "game/mathutil.h"

struct DButton;

void* operator new(size_t size, const char* tag);

extern "C" {
void StopRumble(int ch);
void DebugPrint(const char* fmt, ...);
void GamePanic(const char* fmt, ...);
void fn_802E8524(int a, int ch);
void SetRemoteRumble(int ch, f32 a, f32 b);
void fn_802E85A8(int ch, f32 a, f32 b, f32 c);
void fn_802E85AC(int ch, f32 a, f32 b);
void PushRemoteTiltHistory(int ch);
int IsPhysicsPaused(void);
int AreRivalsEnabled(void);
int fn_801B526C(void);
int IsInterludePlaying(void);
int fn_801A8EE4(void* b);  // button held
int IsBindingJustPressed(void* b);  // button pressed
void PostPlayerButtonEvent(int car, u32 kind, u32 idx);
s32 GetCameraMode(int car);
void InitDriverInput(void);
int SyncOptionBool(void* t, const char* name, u8* out);
int GetOrSetOptionFloat(void* t, const char* name, f32* out);
s32 GetPlayerController(s32 car);
f32 fn_8014C8F8(f32 x, f32 lo, f32 hi);
f32 fn_801429D0(f32 a, f32 b);
void BindInputKey(const char* a, const char* b, void* t);
void SaveInputBinding(DButton* b, const char* name, void* t);
void BindInputToDevice(DButton* b, const char* name);
int sprintf(char* buf, const char* fmt, ...);
int ReadJoyStatus(void* out, s32 ch);
void InitializeJoyStatus(int a);
int IsBindingPressed(void* b);  // button down
int ControlExists(void* b);  // button bound
f32 GetJoystickAxisValue(void* b);  // button analog value
f32 LerpFloat(f32 a, f32 b, f32 t);
int fn_802E85B0(s32 ch);
int fn_80179300(void);
}

struct DButton {
    DButton(s32 c = 0);
    u8 pad0[0x4];
    s32 ch;  // offset 0x4
    u8 pad8[0x4];
    u8 bC;   // offset 0xC
    u8 padD[3];
};

struct ValTable;

class DriverInterface {
public:
    DriverInterface(void);
    virtual void SetGear(int g) = 0;     // 0x8
    virtual f32 Steer(void) = 0;         // 0xC
    virtual f32 Throttle(void) = 0;      // 0x10
    virtual f32 Brake(void) = 0;         // 0x14
    virtual f32 Grip(void) = 0;          // 0x18
    virtual f32 vf1C(void) = 0;          // 0x1C
    virtual s32 MaxGear(void) = 0;       // 0x20
    virtual void SetMaxGear(s32 g) = 0;  // 0x24
    virtual void SetThrottle(f32 v) = 0;  // 0x28
    virtual u8 vf2C(void) = 0;           // 0x2C
    virtual u8 vf30(void) = 0;           // 0x30
    virtual u8 vf34(void) = 0;           // 0x34
    virtual u8 vf38(void) = 0;           // 0x38
    virtual u8 vf3C(void) = 0;           // 0x3C
    virtual f32 vf40(void) = 0;          // 0x40
    virtual f32 vf44(void) = 0;          // 0x44
    virtual f32 vf48(void) = 0;          // 0x48
    virtual u8 vf4C(void) = 0;           // 0x4C
    virtual void SetRumbleA(f32 a, f32 b, f32 c) = 0;  // 0x50
    virtual void SetRumbleB(f32 a, f32 b, f32 c) = 0;  // 0x54
    virtual void SetRumbleC(f32 a, f32 b) = 0;         // 0x58
    virtual int vf5C(void) = 0;          // 0x5C
    virtual int vf60(void) = 0;          // 0x60
    virtual int vf64(void) = 0;          // 0x64
    virtual u8 vf68(void) = 0;           // 0x68
    virtual s32 vf6C(void) = 0;          // 0x6C
    virtual s32 vf70(void) = 0;          // 0x70
    virtual void Buttons(void);          // 0x74
    virtual void SetRumble(u8 on);       // 0x78
    virtual void Stop(void);             // 0x7C
    virtual ~DriverInterface(void) {}    // 0x80
};

class PhysDriver : public DriverInterface {
public:
    PhysDriver(int i);
    void Init(void);
    void Update(f32 dt);
    virtual void SetGear(int g);
    virtual f32 Steer(void);
    virtual f32 Throttle(void);
    virtual f32 Brake(void);
    virtual f32 Grip(void);
    virtual f32 vf1C(void);
    virtual s32 MaxGear(void);
    virtual void SetMaxGear(s32 g);
    virtual void SetThrottle(f32 v);
    virtual u8 vf2C(void);
    virtual u8 vf30(void);
    virtual u8 vf34(void);
    virtual u8 vf38(void);
    virtual u8 vf3C(void);
    virtual f32 vf40(void);
    virtual f32 vf44(void);
    virtual f32 vf48(void);
    virtual u8 vf4C(void);
    virtual void SetRumbleA(f32 a, f32 b, f32 c);
    virtual void SetRumbleB(f32 a, f32 b, f32 c);
    virtual void SetRumbleC(f32 a, f32 b);
    virtual int vf5C(void);
    virtual int vf60(void);
    virtual int vf64(void);
    virtual u8 vf68(void);
    virtual s32 vf6C(void);
    virtual s32 vf70(void);
    virtual void Buttons(void);
    virtual void SetRumble(u8 on);
    virtual void Stop(void);
    virtual ~PhysDriver(void);
    s32 car;        // offset 0x4
    s32 ch;         // offset 0x8
    f32 steer;      // offset 0xC
    f32 steerAdd;   // offset 0x10
    f32 brake;      // offset 0x14
    f32 brakeAdd;   // offset 0x18
    f32 grip;       // offset 0x1C
    f32 throttle;   // offset 0x20
    f32 throttleAdd;  // offset 0x24
    f32 f28;        // offset 0x28
    f32 steerDead;    // offset 0x2C
    f32 steerOver;    // offset 0x30
    f32 steerSpeed;   // offset 0x34
    f32 thrDead;      // offset 0x38
    f32 thrOver;      // offset 0x3C
    f32 thrSpeed;     // offset 0x40
    f32 brkDead;      // offset 0x44
    f32 brkOver;      // offset 0x48
    f32 brkSpeed;     // offset 0x4C
    s32 maxGear;    // offset 0x50
    s32 gear;       // offset 0x54
    u8 b58;         // offset 0x58
    u8 b59;         // offset 0x59
    u8 b5A;         // offset 0x5A
    u8 b5B;         // offset 0x5B
    u8 b5C;         // offset 0x5C
    u8 b5D;         // offset 0x5D
    u8 b5E;         // offset 0x5E
    u8 pad5F;
    f32 nonlin;     // offset 0x60
    f32 nonlin2;    // offset 0x64
    u8 b68;         // offset 0x68
    u8 pad69[0x6C - 0x69];
    DButton b6C;    // offset 0x6C
    DButton b7C;    // offset 0x7C
    DButton b8C;    // offset 0x8C
    DButton b9C;    // offset 0x9C
    DButton bAC;    // offset 0xAC
    DButton bBC;    // offset 0xBC
    DButton bCC;    // offset 0xCC
    DButton bDC;    // offset 0xDC
    DButton bEC;    // offset 0xEC
    DButton bFC;    // offset 0xFC
    DButton b10C;   // offset 0x10C
    DButton b11C;   // offset 0x11C
    DButton b12C;   // offset 0x12C
    DButton b13C;   // offset 0x13C
    DButton b14C;   // offset 0x14C
    DButton b15C;   // offset 0x15C
    DButton b16C;   // offset 0x16C
    DButton b17C;   // offset 0x17C
    DButton b18C;   // offset 0x18C
    DButton b19C;   // offset 0x19C
    DButton b1AC;   // offset 0x1AC
    DButton b1BC;   // offset 0x1BC
    DButton b1CC;   // offset 0x1CC
    DButton freeG[6];  // offset 0x1DC
    DButton freeRev;   // offset 0x23C
    DButton b24C;   // offset 0x24C
    DButton b25C;   // offset 0x25C
    DButton b26C;   // offset 0x26C
    DButton b27C;   // offset 0x27C
    DButton b28C;   // offset 0x28C
    DButton b29C;   // offset 0x29C
    DButton b2AC;   // offset 0x2AC
    DButton b2BC;   // offset 0x2BC
    DButton dpad[4];  // offset 0x2CC
    f32 rumA[3];    // offset 0x30C
    f32 rumB[3];    // offset 0x318
    f32 rumC[2];    // offset 0x324
    f32 f32C;       // offset 0x32C
    f32 f330;       // offset 0x330
    f32 f334;       // offset 0x334
    u8 b338;        // offset 0x338
    u8 pad339[3];
    f32 f33C;       // offset 0x33C
    u8 forced;      // offset 0x340
    u8 freeShift;   // offset 0x341
    u8 b342;        // offset 0x342
    u8 b343;        // offset 0x343
    u8 b344;        // offset 0x344
    u8 digThrottle;  // offset 0x345
    u8 digBraking;  // offset 0x346
    u8 pad347;
    s32 f348;       // offset 0x348
    s32 f34C;       // offset 0x34C
    u8 rumble;      // offset 0x350
};

ModuleTag lbl_8055E4B0;
bool lbl_8055E4B8;
bool gDriverSmoothing;
bool lbl_8055E4BA;

PhysDriver* gPhysDrivers[4];

f32 gForceFeedbackDeadbandWidth = 0.15f;
f32 gForceFeedbackTorqueGain = 1.0f;
f32 gForceFeedbackInbandDamping = 0.3f;
f32 gForceFeedbackOutbandDamping = 0.1f;
f32 gForceFeedbackInbandSpring = 0.3f;
f32 gForceFeedbackOutbandSpring = 0.2f;




static inline f32 AbsD(f32 x) {
    double d = __fabs(x);
    return d;
}

extern "C" {

f32 ApplyDeadzoneAndOvershoot(f32 x, f32 dead, f32 over) {
    f32 t = (1.0f + dead + over) * AbsD(x) - dead;
    t = MIN(1.0f, t);
    t = MAX(t, 0.0f);
    if (x >= 0.0f) {
        return t;
    }
    return -t;
}

int ResetPhysicsFlagsAndState(void) {
    lbl_8055E4BA = true;
    lbl_8055E4B8 = false;
    gDriverSmoothing = false;
    for (int i = 0; i < 4; i++) {
        gPhysDrivers[i] = 0;
    }
    InitDriverInput();
    return 1;
}

void FreePhysDrivers(void) {
    for (int i = 0; i < 4; i++) {
        fn_802E8524(0, i);
        if (gPhysDrivers[i]) {
            delete gPhysDrivers[i];
            gPhysDrivers[i] = 0;
        }
    }
    lbl_8055E4BA = false;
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
inline void UpdateRumbleEffects(PhysDriver* d);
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
        s32 c = b8C.ch;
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
    if (forced || fn_801A8EE4(&b6C) || fn_801A8EE4(&b7C)) {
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
            if (IsBindingPressed(&b6C)) {
                steer -= tot * dt;
            }
            if (IsBindingPressed(&b7C)) {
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
        f32 r = GetJoystickAxisValue(&b7C);
        f32 l = GetJoystickAxisValue(&b6C);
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
        if (IsBindingPressed(&b18C)) {
            steerAdd -= tot * dt;
        }
        if (IsBindingPressed(&b19C)) {
            steerAdd += tot * dt;
        }
        if (steerAdd > 1.0f) {
            steerAdd = 1.0f;
        }
        if (steerAdd < -1.0f) {
            steerAdd = -1.0f;
        }
    }
    b = &b8C;
    if (!ControlExists(&b8C)) {
        b = &bBC;
    } else if (dthr && ControlExists(&bBC)) {
        b = &bBC;
    }
    if (forced || dthr || fn_801A8EE4(b)) {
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
    if (forced || fn_801A8EE4(&bDC)) {
        {
            f32 up = 6.0f * thrSpeed;
            f32 down = 1.5f * up;
            if (IsBindingPressed(&bDC)) {
                throttleAdd = Min(throttleAdd + up * dt, 1.0f);
            } else {
                throttleAdd = Max(throttleAdd - down * dt, 0.0f);
            }
        }
    } else {
        throttleAdd = ApplyDeadzoneAndOvershoot(GetJoystickAxisValue(&bDC), thrDead, thrOver);
    }
    {
    DButton* bb = &b9C;
    if (!ControlExists(&b9C)) {
        bb = &bCC;
    } else if (dbrk && ControlExists(&bCC)) {
        bb = &bCC;
    }
    if (forced || dbrk || fn_801A8EE4(bb)) {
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
    if (forced || fn_801A8EE4(&bEC)) {
        {
            f32 up = 12.0f * brkSpeed;
            f32 down = 6.0f * brkSpeed;
            if (brakeAdd > 0.0f) {
                brakeAdd = Max(brakeAdd - down * dt, 0.0f);
            }
            if (IsBindingPressed(&bEC)) {
                brakeAdd += up * dt;
            }
            if (brakeAdd > 1.0f) {
                brakeAdd = 1.0f;
            }
        }
    } else {
        brakeAdd = ApplyDeadzoneAndOvershoot(GetJoystickAxisValue(&bEC), brkDead, brkOver);
    }
    f28 = GetJoystickAxisValue(&bAC);
    if (!freeShift) {
        u8 rev = 0;
        if (IsBindingPressed(&bFC) || IsBindingPressed(&b10C)) {
            rev = 1;
        }
        b5A = rev;
    }
    if (fn_801A8EE4(&b15C)) {
        if (IsBindingPressed(&b15C)) {
            grip += 10.0f * dt;
        } else if (grip > 0.0f) {
            grip = Max(grip - 5.0f * dt, 0.0f);
        }
        if (grip > 1.0f) {
            grip = 1.0f;
        }
    } else {
        grip = GetJoystickAxisValue(&b15C);
    }
    b5B = IsBindingPressed(&b16C);
    {
        u8 horn = 0;
        if (IsBindingPressed(&b11C) || IsBindingPressed(&b12C)) {
            horn = 1;
        }
        b58 = horn;
    }
    b5D = IsBindingJustPressed(&b8C);
    if (fn_80179300() < 40) {
        b58 = 0;
    }
    b68 = IsBindingPressed(&b17C);
    {
        f32 l = GetJoystickAxisValue(&b1AC);
        f32 v = ApplyDeadzoneAndOvershoot(-l + GetJoystickAxisValue(&b1BC), 0.4f, 0.07f);
        f32 k = 4.0f * dt;
        f32C += Clamp(v - f32C, -k, k);
    }
    b338 = IsBindingPressed(&b1CC);
    if (IsBindingPressed(&b27C)) {
        b338 = 1;
    }
    {
        f32 a = GetJoystickAxisValue(&b28C);
        f330 = GetJoystickAxisValue(&b29C) - a;
    }
    {
        f32 a = GetJoystickAxisValue(&b2AC);
        f334 = GetJoystickAxisValue(&b2BC) - a;
    }
    if (!freeShift) {
        if (IsBindingPressed(&b13C)) {
            if (!b59) {
                if (maxGear < gear) {
                    maxGear++;
                }
                b59 = 1;
            }
        } else if (IsBindingPressed(&b14C)) {
            if (!b59) {
                if (maxGear > -1) {
                    maxGear--;
                }
                b59 = 1;
            }
        } else {
            b59 = 0;
        }
    } else {
        int k;
        b59 = 0;
        maxGear = 0;
        for (k = 0; k < gear; k++) {
            if (IsBindingPressed(&freeG[k])) {
                maxGear = k + 1;
            }
        }
        if (IsBindingPressed(&freeRev)) {
            maxGear = -1;
        }
    }
    UpdateRumbleEffects(this);
}

inline void PhysDriver::Init(void) {
    int k;
    u8 pedals;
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
    GetOrSetOptionFloat((void*)f34C, "steer_dead_spot", &steerDead);
    GetOrSetOptionFloat((void*)f34C, "throttle_dead_spot", &thrDead);
    GetOrSetOptionFloat((void*)f34C, "brake_dead_spot", &brkDead);
    GetOrSetOptionFloat((void*)f34C, "steer_overshoot", &steerOver);
    GetOrSetOptionFloat((void*)f34C, "throttle_overshoot", &thrOver);
    GetOrSetOptionFloat((void*)f34C, "brake_overshoot", &brkOver);
    GetOrSetOptionFloat((void*)f34C, "steer_speed", &steerSpeed);
    GetOrSetOptionFloat((void*)f34C, "throttle_speed", &thrSpeed);
    GetOrSetOptionFloat((void*)f34C, "brake_speed", &brkSpeed);
    GetOrSetOptionFloat((void*)f34C, "nonlinear_steering", &nonlin);
    b5C = 1;
    SyncOptionBool((void*)f34C, "game_pad", &forced);
    SyncOptionBool((void*)f34C, "free_shift", &freeShift);
    b5E = 1;
    nonlin2 = Clamp(nonlin - 1.0f, 0.0f, 1.0f);
    nonlin = Clamp(nonlin, 0.0f, 1.0f);
    steerSpeed = Max(steerSpeed, 0.02f);
    thrSpeed = Max(thrSpeed, 0.02f);
    brkSpeed = Max(brkSpeed, 0.02f);
    if (vf5C()) {
        nonlin = 0.0f;
    }
    fn_802E8524(b5C, ch);
    {
        const char* sel[4] = {"sel_up", "sel_down", "sel_left", "sel_right"};
        const char* pov[4] = {"POV Front", "POV Back", "POV Left", "POV Right"};
        for (k = 0; k < 4; k++) {
            BindInputKey(sel[k], pov[k], (void*)f34C);
            SaveInputBinding(&dpad[k], sel[k], (void*)f34C);
        }
    }
    SaveInputBinding((&b6C), "steer_left", (void*)f34C);
    SaveInputBinding((&b7C), "steer_right", (void*)f34C);
    SaveInputBinding((&b18C), "steer2_left", (void*)f34C);
    SaveInputBinding((&b19C), "steer2_right", (void*)f34C);
    SaveInputBinding((&b8C), "throttle", (void*)f34C);
    SaveInputBinding((&b9C), "braking", (void*)f34C);
    SaveInputBinding((&bBC), "dig_throttle", (void*)f34C);
    SaveInputBinding((&bCC), "dig_braking", (void*)f34C);
    SaveInputBinding((&bDC), "throttle2", (void*)f34C);
    SaveInputBinding((&bEC), "braking2", (void*)f34C);
    SaveInputBinding((&b24C), "view", (void*)f34C);
    SaveInputBinding((&b25C), "race_info", (void*)f34C);
    SaveInputBinding((&b26C), "car_info", (void*)f34C);
    SaveInputBinding((&b27C), "mirror_control", (void*)f34C);
    SaveInputBinding((&bAC), "e_brake", (void*)f34C);
    SaveInputBinding((&bFC), "reverse", (void*)f34C);
    SaveInputBinding((&b10C), "alt_reverse", (void*)f34C);
    SaveInputBinding((&b15C), "clutch", (void*)f34C);
    SaveInputBinding((&b13C), "upshift", (void*)f34C);
    SaveInputBinding((&b14C), "downshift", (void*)f34C);
    SaveInputBinding((&b16C), "help", (void*)f34C);
    SaveInputBinding((&b17C), "airlift", (void*)f34C);
    SaveInputBinding((&b11C), "horn", (void*)f34C);
    SaveInputBinding((&b12C), "horn2", (void*)f34C);
    SaveInputBinding((&b1AC), "look_left", (void*)f34C);
    SaveInputBinding((&b1BC), "look_right", (void*)f34C);
    SaveInputBinding((&b1CC), "look_back", (void*)f34C);
    SaveInputBinding((&b28C), "pitch_up", (void*)f34C);
    SaveInputBinding((&b29C), "pitch_down", (void*)f34C);
    SaveInputBinding((&b2AC), "roll_left", (void*)f34C);
    SaveInputBinding((&b2BC), "roll_right", (void*)f34C);
    GetOrSetOptionFloat((void*)f34C, "ff_deadband_width", &gForceFeedbackDeadbandWidth);
    GetOrSetOptionFloat((void*)f34C, "ff_torque_gain", &gForceFeedbackTorqueGain);
    GetOrSetOptionFloat((void*)f34C, "ff_inband_damping", &gForceFeedbackInbandDamping);
    GetOrSetOptionFloat((void*)f34C, "ff_outband_damping", &gForceFeedbackOutbandDamping);
    GetOrSetOptionFloat((void*)f34C, "ff_inband_spring", &gForceFeedbackInbandSpring);
    GetOrSetOptionFloat((void*)f34C, "ff_outband_spring", &gForceFeedbackOutbandSpring);
    freeShift = 0;
    SyncOptionBool((void*)f34C, "free_shift", &freeShift);
    digBraking = 0;
    digThrottle = 1;
    SyncOptionBool((void*)f34C, "digital_braking", &digBraking);
    SyncOptionBool((void*)f34C, "digital_throttle", &digThrottle);
    pedals = 0;
    SyncOptionBool((void*)f34C, "has_pedals", &pedals);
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
            SaveInputBinding((&freeG[j]), buf, (void*)f34C);
        }
    }
    SaveInputBinding((&freeRev), "free_reverse", (void*)f34C);
    {
        s32 c = ch;
        b6C.ch = c;
        b7C.ch = c;
        b18C.ch = c;
        b19C.ch = c;
        b8C.ch = c;
        b9C.ch = c;
        bAC.ch = c;
        bDC.ch = c;
        bEC.ch = c;
        bBC.ch = c;
        bCC.ch = c;
        bFC.ch = c;
        b10C.ch = c;
        b13C.ch = c;
        b14C.ch = c;
        b15C.ch = c;
        b11C.ch = c;
        b12C.ch = c;
        b17C.ch = c;
        b24C.ch = c;
        b25C.ch = c;
        b26C.ch = c;
        b27C.ch = c;
        b16C.ch = c;
        b1AC.ch = c;
        b1BC.ch = c;
        b1CC.ch = c;
        b28C.ch = c;
        b29C.ch = c;
        b2AC.ch = c;
        b2BC.ch = c;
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

inline void UpdateRumbleEffects(PhysDriver* d) {
    f32 k = gForceFeedbackTorqueGain;
    if (!IsPhysicsPaused() && !fn_801B526C() && !IsInterludePlaying() && d->b5C && d->rumble) {
        fn_802E85AC(d->ch, d->rumA[2] + d->rumA[0] * k, d->rumA[1] * k);
        f32 b1 = d->rumB[1];
        fn_802E85A8(d->ch, d->rumB[0] * k, b1, d->rumB[2] * k);
        SetRemoteRumble(d->ch, 0.4f * FAbs(d->rumC[0] * k), FAbs(d->rumC[1]));
    } else {
        StopRumble(d->ch);
    }
}

inline f32 GetAbsoluteValue(f32 x) {
    double r = __fabs(x);
    return r;
}

}  // extern "C"

extern "C" void PhysDriverUpdate(f32 dt) {
    if (!lbl_8055E4B8) {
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
    return forced || fn_801A8EE4(&b6C) || fn_801A8EE4(&b7C);
}

extern "C" void fn_8017FF4C(f32 dt) {
    if (lbl_8055E4B8) {
        if (!IsPhysicsPaused() && !fn_801B526C()) {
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
    SyncOptionBool((void*)8, "smoothing", (u8*)&gDriverSmoothing);
    lbl_8055E4B8 = true;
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
    f34C = ch + 8;
    f33C = 0.0f;
    b5B = 0;
    b5C = 0;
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
    maxGear = 0;
    gear = 0;
    steer = 0.0f;
    steerAdd = 0.0f;
    brake = 0.0f;
    throttle = 0.0f;
    brakeAdd = 0.0f;
    throttleAdd = 0.0f;
    grip = 0.0f;
    f28 = 0.0f;
    b58 = 0;
    b5D = 0;
    b68 = 0;
    b59 = 0;
    b5A = 0;
    rumA[2] = 0.0f;
    rumA[1] = 0.0f;
    rumA[0] = 0.0f;
    rumB[2] = 0.0f;
    rumB[1] = 0.0f;
    rumB[0] = 0.0f;
    rumC[1] = 0.0f;
    rumC[0] = 0.0f;
    f32C = 0.0f;
    b338 = 0;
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

DButton::DButton(s32 c) {
    ch = c;
    bC = 0;
}

DriverInterface::DriverInterface(void) {}

void DriverInterface::Buttons(void) {}

void DriverInterface::SetRumble(u8 on) {}

void DriverInterface::Stop(void) {}

s32 PhysDriver::vf70(void) { return f34C; }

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

void PhysDriver::SetGear(int g) {
    gear = g;
    if (maxGear > g) {
        maxGear = g;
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

f32 PhysDriver::Grip(void) {
    f32 t = 1.1f - 1.2f * grip;
    t = MAX(0.0f, t);
    return MIN(1.0f, t);
}

f32 PhysDriver::vf1C(void) { return f28; }

s32 PhysDriver::MaxGear(void) { return maxGear; }

void PhysDriver::SetMaxGear(s32 g) { maxGear = g; }

void PhysDriver::SetThrottle(f32 v) {
    v = MIN(1.0f, v);
    v = MAX(v, 0.0f);
    throttle = v;
}

void PhysDriver::Buttons(void) {
    if (IsBindingJustPressed(&b25C)) {
        PostPlayerButtonEvent(car, 2, 0);
    }
    if (IsBindingJustPressed(&b26C)) {
        PostPlayerButtonEvent(car, 1, 0);
    }
    if (IsBindingJustPressed(&b27C)) {
        PostPlayerButtonEvent(car, 3, 0);
    }
    if (IsBindingJustPressed(&b24C)) {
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

void PhysDriver::Stop(void) {
    if (ch >= 0 && GetCameraMode(car) != 0x11) {
        PushRemoteTiltHistory(ch);
    }
}

u8 PhysDriver::vf2C(void) { return b58; }

u8 PhysDriver::vf30(void) { return b5D; }

u8 PhysDriver::vf3C(void) { return b68; }

u8 PhysDriver::vf34(void) { return b5A; }

u8 PhysDriver::vf38(void) { return b5B; }

f32 PhysDriver::vf40(void) { return f32C; }

f32 PhysDriver::vf44(void) { return f330; }

f32 PhysDriver::vf48(void) { return f334; }

u8 PhysDriver::vf4C(void) { return b338; }

int PhysDriver::vf60(void) {
    return forced || fn_801A8EE4(&b9C);
}

int PhysDriver::vf64(void) {
    return forced || fn_801A8EE4(&b8C);
}

u8 PhysDriver::vf68(void) { return b344; }
