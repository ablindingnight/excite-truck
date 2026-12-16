// AI driver (0x8019309C-0x80198F14): the per-car AI behind each computer opponent - tunables
// ("moveout_timer_f", "pass_hys_min", ...), wake/sleep/pit/wreck messages, racing-line following,
// passing and pushing, overheat and turbo management, and the per-frame steering and throttle.
// The AIDriver object is 0x30C bytes. Names are guesses apart from the strings.
// Run each tick by UpdateAiDrivers, which StepCarBodies (carbody.cpp) calls through UpdateAiDriversHook.
// Talks to: idealline, proxer (nearby cars), aiobst, orbit (rubber-banding), deity, carbody.
#include <revolution/MTX/vec.h>
#include "game/buildquery.h"
#include "game/lerpv2.h"
#include "game/common.h"
#include "game/league.h"
#include "game/controls.h"
#include "game/aiwidth.h"
#include "game/aidriver.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/random.h"
#include "game/loading.h"
#include "game/heightfld.h"
#include "game/log.h"
#include "game/dbgflag.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"
#include "game/proxer.h"
#include "game/aiexc.h"
#include "game/idealline.h"
#include "game/centerline.h"
#include "game/v2.h"
#include "game/raceopts.h"
#include "game/rvec.h"
#include "game/rigid.h"
#include "game/carbody.h"
#include "macros.h"
#include <string.h>
#include "game/mathutil.h"
#include "game/units.h"
#include "game/deity.h"
#include <math.h>
#include "game/clamp01.h"
#include "game/physstate.h"
#include "game/eventtype.h"
#include "game/cartypes.h"

#define F32(p, o) (*(f32*)((u8*)(p) + (o)))

// A mixed view: the car's DeityCar (car + 0x270, GetDeityCar; slot 0x08 = Reset) and the car's value table
// (car + 0x2C0). Its 0x08 is NOT a destructor; VMode below is destructor-first.
class VIface {
public:
    virtual void v08(void);
    virtual void v0C(int a);
    virtual u8* v10(void);
    virtual void v14(void);
    virtual u8* v18(void);
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual f32 v28(const char* k);
    virtual void v2C(void);
    virtual void v30(int a);
    virtual void v34(void);
    virtual void v38(void);
    virtual void v3C(void);
    virtual void v40(void);
    virtual void v44(void);
    virtual void v48(void);
    virtual void v4C(void);
    virtual void v50(void);
    virtual void v54(void);
    virtual void v58(void);
    virtual void v5C(void);
    virtual void v60(void);
    virtual void v64(void);
    virtual void v68(void);
    virtual void v6C(void);
    virtual void v70(void);
    virtual void v74(void);
    virtual void v78(void);
    virtual void v7C(void);
    virtual void v80(void);
    virtual void v84(void);
    virtual void v88(void);
    virtual void v8C(void);
    virtual void v90(void);
    virtual void v94(void);
    virtual void v98(void);
    virtual void v9C(void);
    virtual void vA0(void);
    virtual void vA4(void);
    virtual void vA8(void);
    virtual void vAC(s32 a);
};

// The game mode (GetGameMode, GameMode family: destructor at 0x08).
class VMode {
public:
    virtual ~VMode(void);
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(void);
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual void v28(void);
    virtual void v2C(void);
    virtual void v30(void);
    virtual void v34(void);
    virtual void v38(void);
    virtual void v3C(void);
    virtual void v40(void);
    virtual void v44(void);
    virtual void v48(void);
    virtual void v4C(void);
    virtual void v50(void);
    virtual void v54(void);
    virtual void v58(void);
    virtual void v5C(void);
    virtual void v60(void);
    virtual void v64(void);
    virtual void v68(void);
    virtual void v6C(void);
    virtual void v70(void);
    virtual void v74(void);
    virtual void v78(void);
    virtual void v7C(void);
    virtual void v80(void);
    virtual void v84(void);
    virtual void v88(void);
    virtual void v8C(void);
    virtual void v90(void);
    virtual void v94(void);
    virtual void v98(void);
    virtual void v9C(void);
    virtual void vA0(void);
    virtual void vA4(void);
    virtual void vA8(void);
    virtual void vAC(s32 a);
};

#define VI(p) ((VIface*)(p))


extern "C" {
CarBody* GetRaceCarRec(s32 id);
char* GetCarNumberString(int car, char* out);
void SetAISpeedFactor(s32 car, f32 speed_factor);
s32 GetSkillEntry(s32 car);
int IsOrbitActive(void);
void AttachCarToLines(s32 car);
int IsCarRacing(s32 car);
f32 GetTimeToGreenFlag(void);
void ResetLineFollowerPosition(s32 car_index);
void SetCarThrottle(void* car, f32 throttle);
void SetCarSteerInput(void* car, f32 steer);
void SetCarBrake(void* car, f32 brake);
void SetCarBoostHeld(void* car, int v);
void RestoreCarDamage(void* car);
void StartCarSpinout(void* car);
void* GetGameMode(void);
f32 GetAiRaceSkill(s32 car);
f32 GetOrbitSpeedFactor(s32 car);
int IsArenaOver(void);
s32 GetRacerCount(void);
s32 GetCarIdByPlace(s32 i);
struct NearCar;
f32 GetPredictedLineX(const NearCar* p);
struct DeityBlob;
DeityBlob* GetDeityCar(s32 id);
s32 GetOrbitSuicide(s32 car);
int FindAIObstacleGap(void* race_car, V2* out, int a, s32 o);
int GetOrbitPark(s32 car);
}

extern Proxer* gProxerPtr;
extern s32 gPhysicsFrame;
extern f32 gPhysicsTime;
extern f32 __float_epsilon[];

// Inline container, not a four-float vector: data/capacity/count/state at 0/4/8/C, then 0x600 bytes.
// SimpleArray/FixedSimpleArray have a different header. Element type and state meaning unproven.
struct AIVecBase {
    ~AIVecBase(void) { data = 0; }
    u8* data;  // offset 0x0
};

struct AIVec : AIVecBase {
    AIVec(void) {
        cap = 0x80;
        data = buf;
        count = 0;
        unkC = 0;
    }
    ~AIVec(void) {}
    s32 cap;   // offset 0x4
    s32 count; // offset 0x8
    s32 unkC;  // offset 0xC
    u8 buf[0x600];
};

extern CarBody* gCarBodies[8];  // cars (defined in carbody.cpp, the owner of 0x804348E8)
class AIDriver;
class ListedDriver;
AIDriver* gAiDrivers[8];  // AI drivers by car
struct DriverList {
    ListedDriver* items[8];
    s32 count;
} gAiDriverList;

f32 gAiCarWidth = 100000.0f;
f32 gAiCarLength = -100000.0f;

s32 gAiDisabledMode;  // what a disabled car does: 0 sleep (crush event), 1 pit. Its only write gives 0 or 1, so the switch's case 2 (restore damage) is unreachable here
f32 gAiMoveoutFactor;
f32 gAiPassHysteresisMin;
f32 gAiPassHysteresisMax;
s32 gLiveAiDriverCount;  // live AI drivers
f32 gAiLineLength;  // ideal line length, len[0]
f32 gAiMinTemperance;
f32 gAiMinHangout;
f32 gAiMaxHangout;
f32 gAiPushoutFactor;
f32 gAiYellowMoveoutFactor;
f32 gAiMoveoutTimerFactor;
f32 gAiPushLatSensitivity;
bool gAiPackOffTrackMode;
s32 lbl_8055E578;
f32 gAiDistanceAccumulator;
u8 lbl_8055E580;
f32 gAiMinOverheatTime;
f32 gAiMaxOverheatTime;
AIVec lbl_80434A10;

// How far v is along the ramp that starts at lo and is range long (0 at lo, 1 at lo + range). Three users: the two
// line-switch blends and the steering scale. Name unproven.
static inline f32 AiRamp(f32 v, f32 lo, f32 range) { return (v - lo) / range; }

#include "game/idriver.h"

/* Class name unproven */
// A driver that keeps itself in gAiDriverList: its out-of-line destructor (retail fn_80198DD0) unregisters it, which
// is what makes this unit emit its table (retail lbl_80333390). Init/Start/Stop stay pure (null slots).
class ListedDriver : public IDriver {
public:
    virtual ~ListedDriver(void);
    virtual void v48(void) = 0;  // called on every listed driver (slot 0x48); name unproven
};

extern "C" void GetPairRelativePos(Pair* pair, int car, V2* out);
extern "C" void GetProxerPairVelocity(Pair* pair, int car, V2* out);

// The drive targets passed to the control sink.
struct AITarget : V2 {
    f32 speed;  // offset 0x8
    f32 k;      // offset 0xC
};

// Another car near this one, seen from `car`.
struct NearCar {
    NearCar(void) {
        pair = 0;
        other = -1;
        flag = 0;
    }
    NearCar(Pair* p, int car) {
        pair = p;
        if (p) {
            GetPairRelativePos(p, car, &rel);
            GetProxerPairVelocity(p, car, &vel);
            flag = car == p->a ? p->aFlag : p->bFlag;
            other = car == p->a ? p->b : p->a;
        } else {
            rel.x = 0.0f;
            rel.y = 0.0f;
            vel.x = 0.0f;
            vel.y = 0.0f;
            flag = 0;
            other = 0;
        }
    }
    Pair* pair;  // offset 0x0
    V2 rel;      // offset 0x4
    V2 vel;      // offset 0xC
    u8 flag;     // offset 0x14
    s32 other;   // offset 0x18
};

// One side's best overtaking gap (AIDriver::Avoid left and right; filled by ConsiderAvoidTarget): the car to pass.
struct SideHit {
    u8 valid;
    NearCar hit;
    f32 best;
    s32 count;
    int Car() const { return valid ? hit.other : -1; }
};

// The AI driver (aidriver.cpp's new AIDriver). Field names unproven; fXX names are offsets.
class AIDriver : public IDriver {
public:
    AIDriver(void);
    virtual ~AIDriver(void);
    virtual void Init(void* car, void* q);
    virtual u32 Flags(void);
    virtual void Connect(void);
    virtual void Stop(void);
    virtual void Reset(void);
    virtual void OnHit(const RVec3* dir, RVec3* b, int kind, u8* other);
    virtual void OnImpulse(const RVec3* pt, RVec3* imp, int a, u8* other);
    virtual void OnPlaced(void);
    // Some code reaches the body through the const accessor, whose read MWCC does not merge with a plain one.
    CarBody* Body(void) const { return body; }
    // The lines blend over 1.5 s when the car changes line.
    struct Followers {
        LineFollower prev;
        LineFollower cur;
        f32 switchTime;
    };
    // The sub-blocks below are the ones Reset clears one by one.
    struct Aim {
        f32 offset;
        V2 pos;
        u8 valid;
    };
    struct Drive {
        AITarget target;
        u8 pad10[0x10];
        V2 dir;
        V2 linePos;
        f32 line_speed_ahead;
        f32 follow_lookahead_time;
        V2 lineSide;
        V2 lineDir;
        ILPos ahead;
    };
    struct Avoid {
        SideHit left;
        SideHit right;
        f32 lo;
        f32 hi;
        f32 x;
        f32 laneLo;
        f32 laneHi;
        f32 y;
        s32 car;
        f32 weight;
        f32 line;
        f32 push;
    };
    struct Tail {
        f32 time;
        f32 weight;
        f32 line;
        f32 side;
        u8 valid;
        s32 count;
        f32 lateral_heading;
        f32 predicted_lateral;
        f32 pass_side_offset;
        f32 relSpeed;
        s32 car;
        s32 lastCar;
    };
    struct Pass {
        u8 valid;
        f32 speed;
        f32 dist;
        f32 nextDist;
        f32 side;
        f32 carSpeed;
        f32 prediction_time;
        s32 car;
        s32 lastCar;
        s32 hold;
        f32 nudge;
        f32 lastNudge;
        f32 nudgeDecay;
        f32 nudgeTime;
        u8 f154;
        u8 pad155[0x164 - 0x155];
    };
    struct Times {
        f32 f1D4;
        f32 lost;
        f32 finish_time;
        f32 f1E0;
        f32 start;
        f32 f1E8;
        f32 held;
        f32 f1F0;
        f32 bumped;
        f32 last_obstacle_time;
        f32 turbo;
        f32 overheat;
        f32 airborne_start;
    };
    struct Wander {
        f32 cur;
        f32 tgt;
        f32 start;
        f32 t0;
        f32 dur;
        f32 next;
        f32 offset;
    };
    struct Controls {
        f32 steer;
        f32 throttle;
        f32 brake;
    };
    struct Now {
        f32 time;
        f32 speed;
        f32 laneHalf;
        f32 lateral;
        f32 latSpeed;
        f32 travel;
        f32 trackHalf;
        DState* state;
    };
    struct Tuning {
        AITune* from;
        AITune* to;
        f32 start;
        AITune cur;
    };
    struct Talk {
        u8 car;
        u8 f1;
        u8 f2;
        s32 follower_count;
        u8 liftTimer;  // set to 20 on the cars alongside; above 10 the AI lifts off near its target speed
    };

    s32 tick;              // offset 0x4
    Aim aim;               // offset 0x8
    s32 turn;              // offset 0x18
    f32 lineSpeed;         // offset 0x1C
    Drive drive;           // offset 0x20
    Avoid avoid;           // offset 0x74
    Tail tail;             // offset 0xEC
    Pass pass;             // offset 0x11C
    IdealFollower* ideal;  // offset 0x164
    Followers lines;       // offset 0x168
    Times times;           // offset 0x1D4
    u8 wasAirborne;        // offset 0x208
    f32 obstacle_offset;              // offset 0x20C
    s32 step;              // offset 0x210
    s32 nextStep;          // offset 0x214
    f32 stepTime;          // offset 0x218
    f32 f21C;              // offset 0x21C
    Wander wander;         // offset 0x220
    Controls ctl;          // offset 0x23C
    f32 steerDamp;         // offset 0x248
    f32 wheel_lock;              // offset 0x24C
    u8 onOffsetLine;       // offset 0x250
    f32 f254;              // offset 0x254
    f32 f258;              // offset 0x258
    f32 pitBlend;          // offset 0x25C
    s32 pitStep;           // offset 0x260
    f32 pitLine;           // offset 0x264
    s32 mode;              // offset 0x268 (DState::mode)
    Now now;               // offset 0x26C
    DeityBlob* deity;      // offset 0x28C
    s32 index;             // offset 0x290
    CarBody* body;         // offset 0x294
    CbWheel* wheels;       // offset 0x298
    s32 skill;             // offset 0x29C
    f32 stuck;             // offset 0x2A0
    u8 connected;          // offset 0x2A4
    u8 asleep;             // offset 0x2A5
    u8 held;               // offset 0x2A6
    u8 spinout_pending;               // offset 0x2A7
    f32 hitBrake;          // offset 0x2A8
    char name[8];          // offset 0x2AC
    s32 f2B4;              // offset 0x2B4
    f32 startLane;         // offset 0x2B8
    f32 startBlend;        // offset 0x2BC
    f32 finish_side;              // offset 0x2C0
    s32 rival;             // offset 0x2C4
    LineInfo* line;        // offset 0x2C8
    f32 line_length;              // offset 0x2CC
    u32 flags;             // offset 0x2D0
    Tuning tuning;         // offset 0x2D4
    Talk talk;             // offset 0x2FC
    u8 pad308[0x30C - 0x308];
};

extern "C" {

int RequestAIYield(AIDriver* driver, int car, int v) {
    AIDriver* other_driver = gAiDrivers[car];
    int r = 0;
    if (other_driver && other_driver->connected) {
        r = 1;
        other_driver->talk.car = driver->index;
        driver->talk.f1 = v;
    }
    return r;
}

int GetAIYieldState(AIDriver* d, int car) {
    AIDriver* driver = gAiDrivers[car];
    if (driver && driver->connected) {
        return driver->talk.f1;
    }
    return 0;
}

int ClearAiTalkCar(AIDriver* driver, int car) {
    if (driver->talk.car == (u8)car) {
        driver->talk.car = 0xFF;
        return 1;
    }
    return 0;
}

void SetAiLiftTimer(AIDriver* d, int car) {
    AIDriver* driver = gAiDrivers[car];
    if (driver) {
        driver->talk.liftTimer = 20;
    }
}

void CountAIFollower(AIDriver* d, int car) {
    AIDriver* driver = gAiDrivers[car];
    if (driver) {
        driver->talk.follower_count++;
    }
}

int fn_80193184(AIDriver* d, int car) {
    AIDriver* driver = gAiDrivers[car];
    if (driver) {
        return driver->talk.f2;
    }
    return 0;
}

f32 CalculateAiLookaheadTime(f32 t, f32 a, f32 b, f32 len) {
    f32 k = Clamp01(1.0f - t / len);
    return a + k * (b - a);
}

f32 GetAITemperance(f32 t, f32 len) {
    f32 x = 1.0f - t / len;
    f32 lo = gAiMinTemperance;
    x = 1.0f < x ? 1.0f : x;
    return x > lo ? x : lo;
}

void TransformPoint2DToWorld(V2* out, const V2* in, const ValMatrix* frame) {
    V2 org;
    V2 side;
    V2 dir;
    V2 r;
    dir.x = frame->rot.z.x;
    dir.y = frame->rot.z.z;
    f32 len = (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
    len = 0.01f > len ? 0.01f : len;
    f32 inv = 1.0f / len;
    dir.x *= inv;
    dir.y *= inv;
    org.x = frame->pos.x;
    org.y = frame->pos.z;
    side.x = dir.y;
    side.y = -dir.x;
    f32 inputX = in->x;
    f32 inputY = in->y;
    r.x = side.x * inputX;
    r.y = side.y * inputX;
    r.x += dir.x * inputY;
    r.y += dir.y * inputY;
    r.x += org.x;
    r.y += org.y;
    out->x = r.x;
    out->y = r.y;
}

void TransformPointToLocalXZ(V2* out, const V2* in, const ValMatrix* frame) {
    V2 org;
    V2 side;
    V2 dir;
    V2 rel;
    dir.x = frame->rot.z.x;
    dir.y = frame->rot.z.z;
    f32 len = (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
    len = 0.01f > len ? 0.01f : len;
    f32 inv = 1.0f / len;
    dir.x *= inv;
    dir.y *= inv;
    org.x = frame->pos.x;
    org.y = frame->pos.z;
    side.x = dir.y;
    side.y = -dir.x;
    rel.x = in->x - org.x;
    rel.y = in->y - org.y;
    f32 x = Dot2D(rel.x, rel.y, side.x, side.y);
    f32 y = Dot2D(rel.x, rel.y, dir.x, dir.y);
    out->x = x;
    out->y = y;
}

void ToAiCarLocalXZ(AIDriver* driver, V2* v) { TransformPointToLocalXZ(v, v, &driver->body->world); }

void AIDriver::OnImpulse(const RVec3* pt, RVec3* imp, int a, u8* other) {
    int isCar = 0;
    if (other && ((RigidBody*)other)->type == 'PCAR') {
        isCar = 1;
    }
    if (isCar) {
        times.bumped = now.time;
        if (DbgFlag(0x20)) {
            f32 impulse_length_sq = PSVECDotProduct(pt, pt);
            if (impulse_length_sq > 562500.0f) {
                s32 id = ((CarBody*)other)->index;
                s32 cur = rival;
                if (cur == id) {
                    CarBody* car = GetRaceCarRec(cur);
                    f32 up_impulse = 2000.0f + impulse_length_sq / 5000.0f;
                    up_impulse = up_impulse > 5000.0f ? up_impulse : 5000.0f;
                    car->AddImpulse(1.0f, RVec3(500.0f, up_impulse, 500.0f), *imp);
                    rival = -1;
                } else {
                    rival = id;
                }
            }
        }
    }
}

int ShouldBrakeForCrossingCar(RigidBody* a, RigidBody* b) {
    int r = 0;
    if ((f32)__fabs(PSVECDotProduct(&a->mtx.rot.z, &b->mtx.rot.z)) < 0.5f) {
        RVec3 d;
        d.x = b->mtx.pos.x - a->mtx.pos.x;
        d.y = b->mtx.pos.y - a->mtx.pos.y;
        d.z = b->mtx.pos.z - a->mtx.pos.z;
        f32 s = PSVECDotProduct(&d, &a->mtx.rot.z);
        r = s > -PSVECDotProduct(&d, &b->mtx.rot.z);
    }
    return r;
}

void AIDriver::OnPlaced(void) {
    wander.tgt = 0.0f;
    wander.start = 0.0f;
    wander.t0 = gPhysicsTime;
}


void AIDriver::OnHit(const RVec3* dir, RVec3* b, int kind, u8* other) {
    if (other) {
        RigidBody* other_body = (RigidBody*)other;
        if (other_body->type == 'PCAR') {
            RVec3 rel;
            CarBody* car = body;
            rel.x = other_body->mtx.pos.x - car->mtx.pos.x;
            rel.y = other_body->mtx.pos.y - car->mtx.pos.y;
            rel.z = other_body->mtx.pos.z - car->mtx.pos.z;
            if (PSVECDotProduct(&rel, &body->mtx.rot.z) > 0.0f) {
                f32 forward_speed = PSVECDotProduct(&other_body->vel, &other_body->mtx.rot.z);
                if (forward_speed > Mph(10.0f)) {
                    if ((f32)__fabs(PSVECDotProduct(&other_body->vel, &other_body->mtx.rot.x) / forward_speed) > 0.176f) {
                        hitBrake += 0.1f;
                    }
                }
            }
        }
        u32 t = other_body->type;
        if ((t == 'ACAR' || t == 'PCAR') && ShouldBrakeForCrossingCar(body, other_body)) {
            hitBrake += 0.1f;
        }
    }
    if (kind < 1000 && PSVECDotProduct(dir, &body->world.rot.z) < 0.0f) {
        RVec3 n = *dir;
        f32 m = PSVECMag(&n);
        m = 0.01f > m ? 0.01f : m;
        f32 inv = 1.0f / m;
        n.x *= inv;
        n.y *= inv;
        n.z *= inv;
        if ((f32)__fabs(PSVECDotProduct(&n, &body->world.rot.z)) > 0.5f) {
            f32 v = now.speed;
            if (v < Mph(50.0f)) {
                if (kind != 0x6D || v < Mph(5.0f)) {
                    if (mode != 1 || kind != 0x6D) {
                        stuck += 2.0f;
                    }
                }
            }
        }
    }
    if (kind == 0x3EA) {
        stuck += 2.0f;
    }
    switch (kind) {
    case 0x6D:
        talk.f2 = 0;
        break;
    }
}

void WakeAiDriver(AIDriver* driver);
void TryPitAiCar(AIDriver* driver, const char* why);

void AiDriverWake(AIDriver* driver) { WakeAiDriver(driver); }

inline void PitAiCarCommand(AIDriver* driver) { TryPitAiCar(driver, "console"); }

void ApplyAiWreckImpulse(AIDriver* driver);

// AI debug console commands: name and handler (stored as a pointer to member: this delta, vtable slot).
struct AICommand {
    const char* name;
    s32 thisDelta;
    s32 vtblSlot;
    void (*fn)(AIDriver* d);
};

void AiDriverSleep(AIDriver* driver);

AICommand gAICommands[4] = {
    {"wake", 0, -1, AiDriverWake},
    {"sleep", 0, -1, AiDriverSleep},
    {"pit", 0, -1, PitAiCarCommand},
    {"wreck", 0, -1, ApplyAiWreckImpulse},
};

void ApplyAiWreckImpulse(AIDriver* driver) {
    RVec3 pos;
    RVec3 at;
    RVec3 imp;
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = Lbf(3000.0f);
    CarBody* car = driver->body;
    imp.x = 10.0f;
    imp.y = 0.0f;
    imp.z = 0.0f;
    at.x = car->world.pos.x + imp.x;
    at.y = car->world.pos.y + imp.y;
    at.z = car->world.pos.z + imp.z;
    driver->body->AddImpulse(1.0f, pos, at);
}


}  // extern "C"

// AIDriver::AIDriver (fn_801938F4; aidriver.cpp's new AIDriver calls it).
AIDriver::AIDriver(void) {
    Followers* m = &lines;
    m->switchTime = -999.0f;
    m->cur.SetLine(0);
    m->prev.SetLine(0);
    body = 0;
    index = -1000;
}

extern "C" {

void SetAiSteerDamping(AIDriver* driver, int on);
void fn_8019416C(AIDriver* d, const char* why);

void AIDriver::Connect(void) {
    if (connected) {
        DebugPrint("AIDriver::Connect(): Car %d: already connected!", index);
        return;
    }
    connected = 1;
    wheel_lock = body->wheel_lock;
    SetAiSteerDamping(this, 1);
    AIDriver::Reset();
}

void AIDriver::Stop(void) {
    connected = 0;
    CarBody* car = body;
    car->nAdded = car->nSub;
}

AIDriver::~AIDriver(void) {
    s32 id = index;
    if (id != -1000) {
        gAiDrivers[id] = 0;
    }
    gLiveAiDriverCount--;
}

void AIDriver::Init(void* carp, void* q) {
    CarBody* car = (CarBody*)carp;
    body = car;
    nextStep = 2;
    connected = 0;
    index = car->index;
    GetCarNumberString(index, name);
    wheels = body->wheels;
    gAiDrivers[index] = this;
    DeityBlob* x = body->src;
    deity = x;
    ideal = x->Ideal();
    if (gLiveAiDriverCount++ == 0) {
        gAiCarWidth = GetLeague(-1)->carWid;
        gAiCarLength = GetLeague(-1)->carLen;
        lbl_8055E580 = 1;
        gAiDisabledMode = GetPhysicsRaceOpts()->type != kEventCrush;
        gAiLineLength = ideal->line->len[0];
        gAiMoveoutTimerFactor = GetAiTunable("moveout_timer_f", 1.0f);
        gAiYellowMoveoutFactor = GetAiTunable("yellow_moveout_f", 1.0f);
        gAiPushoutFactor = GetAiTunable("pushout_factor", 1.0f);
        gAiMinTemperance = GetAiTunable("min_temperance", 0.5f);
        GetAiTunable("moveout_factor", 1.0f);
        gAiMoveoutFactor = 1.0f;
        gAiPassHysteresisMin = GetAiTunable("pass_hys_min", 5.0f);
        gAiPassHysteresisMax = GetAiTunable("pass_hys_max", 13.0f);
        gAiMinHangout = GetAiTunable("min_hangout", 0.993f);
        gAiMaxHangout = GetAiTunable("max_hangout", 0.999f);
        gAiPushLatSensitivity = GetAiTunable("push_lat_sens", 1.1f);
        gAiMinOverheatTime = GetAiTunable("min_overheat_t", 60.0f);
        gAiMaxOverheatTime = GetAiTunable("max_overheat_t", 240.0f);
        lbl_8055E578 = 0;
    }
    AIDriver::Reset();
}

void AiDriverSleep(AIDriver* driver) { driver->asleep = 1; }

void WakeAiDriver(AIDriver* driver) {
    driver->Reset();
    driver->asleep = 0;
}

f32 PickAiOverheatTime(void) { return GetRandomFloatInRange(3, gAiMinOverheatTime, gAiMaxOverheatTime); }

void UpdateAiLinePosition(AIDriver* driver, f32 at_time);

void AIDriver::Reset(void) {
    f32 reset_time = gPhysicsTime;
    gAiDistanceAccumulator = 0.0f;
    gAiPackOffTrackMode = GetPhysicsMode() == kPhysModePackOffTrack;
    memset(&aim, 0, sizeof(aim));
    memset(&drive, 0, sizeof(drive));
    memset(&avoid, 0, sizeof(avoid));
    memset(&tail, 0, sizeof(tail));
    memset(&pass, 0, sizeof(pass));
    memset(&times, 0, sizeof(times));
    memset(&f21C, 0, sizeof(f21C));
    memset(&wander, 0, sizeof(wander));
    memset(&ctl, 0, sizeof(ctl));
    memset(&tuning, 0, sizeof(tuning));
    pitStep = 0;
    rival = -1;
    startLane = 0.0f;
    finish_side = 0.0f;
    pitLine = 0.0f;
    flags = 0;
    spinout_pending = 0;
    memset(&stepTime, 0, sizeof(stepTime));
    step = 0;
    f2B4 = gPhysicsFrame;
    times.f1D4 = -1000.0f;
    times.f1F0 = -1000.0f;
    times.f1E8 = -1000.0f;
    times.f1E0 = -1000.0f;
    times.start = -1000.0f;
    times.held = -1.0f;
    times.bumped = -1000.0f;
    times.last_obstacle_time = -1000.0f;
    times.turbo = -1000.0f;
    times.airborne_start = -1000.0f;
    times.overheat = PickAiOverheatTime();
    obstacle_offset = 0.0f;
    u8 on = 0;
    if ((GetPhysicsFlags() & 0x800) && body->car_type != kCarPlayer) {
        on = 1;
    }
    asleep = on;
    wasAirborne = 0;
    memset(&now, 0, sizeof(now));
    DeityBlob* p = deity;
    now.state = p->State();
    CarBody* car = body;
    f32 fullControl = 1.0f;
    f32 defaultSpeed = Mph(10.0f);
    f32 clearControl = 0.0f;
    pitBlend = clearControl;
    pass.nudge = clearControl;
    pass.lastNudge = clearControl;
    pass.nudgeDecay = fullControl;
    pass.nudgeTime = clearControl;
    pass.hold = 0;
    lineSpeed = defaultSpeed;
    startBlend = 6.0f;
    u8* x = (u8*)car->block.ai_settings;
    if (x) {
        SetAISpeedFactor(index, VI(x)->v28("speed_factor"));
    }
    skill = GetSkillEntry(index);
    if (IsOrbitActive()) {
        SetAISpeedFactor(index, 1.0f);
    }
    f254 = 0.0f;
    f258 = 0.5f;
    hitBrake = 0.0f;
    stuck = 0.0f;
    memset(&talk, 0, sizeof(talk));
    avoid.left.valid = 0;
    s32* f = &ideal->il.mode;
    BuildKind build = BuildMode();
    if (build == kBuildRetail) {
        onOffsetLine = 0;
        avoid.push = 0.0f;
        avoid.weight = 0.0f;
        tail.weight = 0.0f;
        tail.line = 0.0f;
        tail.lastCar = -1;
        tail.car = -1;
        steerDamp = 0.0f;
        wander.next = -1000.0f;
        wander.t0 = -1000.0f;
        wander.tgt = 0.0f;
        wander.start = 0.0f;
        wander.cur = 0.0f;
        ctl.brake = 0.0f;
        ctl.throttle = 0.0f;
        ctl.steer = 0.0f;
        pass.lastCar = -1;
        pass.valid = 0;
        pass.speed = 0.0f;
        avoid.left.count = 0;
        avoid.left.best = -1000.0f;
        avoid.right.count = 0;
        avoid.right.best = 1000.0f;
        avoid.right.valid = 0;
        avoid.left.valid = 0;
        avoid.lo = 0.0f;
        avoid.laneLo = 0.0f;
        avoid.hi = 0.0f;
        avoid.laneHi = 0.0f;
        tail.valid = 0;
        tail.count = 0;
        *f = 0;
    }
    if (body->car_type == kCarPlayer) {
        AttachCarToLines(index);
        int take = 0;
        if (!IsCarRacing(index)) {
            f32 l = gPhysicsTime;
            if (GetTimeToGreenFlag() < l) {
                take = 1;
            }
        }
        if (take) {
            DebugPrint("aicar: new player-takeover racingline zip performed!");
            ResetLineFollowerPosition(index);
        }
    }
    lines.switchTime = -999.0f;
    lines.cur.SetLine(0);
    lines.prev.SetLine(0);
    UpdateAiLinePosition(this, reset_time);
    mode = 6;
    held = 0;
    f21C = 1.0f;
    tuning.cur.onT = line->exc.tune.onT;
    tuning.cur.moveout = line->exc.tune.moveout;
    tuning.cur.passout = line->exc.tune.passout;
    tuning.cur.pushSens = line->exc.tune.pushSens;
    tuning.cur.lookahead = line->exc.tune.lookahead;
    tuning.cur.checks = line->exc.tune.checks;
    tuning.cur.landing = line->exc.tune.landing;
    tuning.from = &tuning.cur;
    tuning.to = &tuning.cur;
    tuning.start = reset_time;
    tick = index * 4;
}

void fn_8019416C(AIDriver* d, const char* why) {}

void SetAiThrottle(AIDriver* driver, f32 throttle) {
    driver->ctl.throttle = Clamp01(throttle);
    SetCarThrottle(driver->body, driver->ctl.throttle);
}

static inline s32 SignBit(f32 x) { return *(s32*)&x & 0x80000000; }
void ApplySmoothedAiSteering(AIDriver* driver, f32 steer) {
    f32 steer_delta = Clamp(steer - driver->ctl.steer, -0.2f, 0.2f);
    driver->ctl.steer += steer_delta;
    if (driver->steerDamp < 2.0f && SignBit(driver->body->steerAmount) != SignBit(driver->ctl.steer)) {
        driver->steerDamp += 0.1f;
    }
    f32 damping = Clamp01(driver->steerDamp);
    driver->ctl.steer = driver->ctl.steer * (1.0f - damping);
    driver->ctl.steer = Clamp(driver->ctl.steer, -1.0f, 1.0f);
    SetCarSteerInput(driver->body, driver->ctl.steer);
}

void SetAiBrakeInput(AIDriver* driver, f32 brake) {
    driver->ctl.brake = Clamp01(brake);
    SetCarBrake(driver->body, driver->ctl.brake);
}

void SetAiSteerDamping(AIDriver* driver, int on) {
    if ((driver->flags & 0x20) || on) {
        driver->body->steerYawDamping = 1;
    } else {
        driver->body->steerYawDamping = 0;
    }
}




void UpdateAiLostTime(AIDriver* driver) {
    if (IsLoadingActive()) {
        driver->flags |= 0x10;
    }
    int ok = 1;
    f32 lateral_limit = 60.0f;
    f32 lost_limit = 8.0f;
    if (!(driver->flags & 0x10)) {
        ok = driver->body->speed > Mph(15.0f);
        if (ok) {
            f32 dt = driver->now.time - driver->lines.switchTime;
            f32 v;
            int blend = dt < 1.5f;
            const LineFollower& cur = driver->lines.cur;
            if (blend) {
                f32 fraction = dt / 1.5f;
                const LineFollower& prev = driver->lines.prev;
                f32 current = SumProd(cur.dir.y, cur.off.x, -cur.dir.x, cur.off.y);
                f32 previous = SumProd(prev.dir.y, prev.off.x, -prev.dir.x, prev.off.y);
                v = Lerp(previous, current, fraction);
            } else {
                v = SumProd(cur.dir.y, cur.off.x, -cur.dir.x, cur.off.y);
            }
            ok = (f32)__fabs(v) < lateral_limit;
        }
        if (!ok && driver->times.lost >= lost_limit) {
            void* w = GetGameMode();
            ((VMode*)w)->vAC(driver->index);
            driver->times.lost = 0.0f;
        }
    }
    if (!ok) {
        driver->times.lost += 4.2375712f;
    } else {
        f32 v = driver->times.lost - 4.2375712f;
        driver->times.lost = v > 0.0f ? v : 0.0f;
    }
}

void TryPitAiCar(AIDriver* driver, const char* why);
void AiDriverSleep(AIDriver* driver);

void UpdateAiDisabledState(AIDriver* driver) {
    DState* s = driver->now.state;
    u8 w = s->impaired;
    driver->held = w;
    if (w) {
        if (driver->times.held < 0.0f) {
            driver->times.held = driver->now.time;
        }
        switch (gAiDisabledMode) {
        case 2:
            RestoreCarDamage(driver->body);
            break;
        case 1:
            if (!(driver->flags & 0x200)) {
                TryPitAiCar(driver, "disabled");
            }
            break;
        case 0:
            AiDriverSleep(driver);
            break;
        }
        DeityBlob* p = driver->deity;
        VI(p)->v30(-1);
    } else {
        driver->times.held = -1.0f;
    }
}


void StartAiPit(AIDriver* driver) {
    if (driver->pitStep == 0) {
        s32 pit_side = 1;
        driver->pitStep = 1;
        if (driver->turn == 1) {
            pit_side = -1;
        }
        driver->pitLine = (f32)pit_side * (driver->now.trackHalf + gAiCarWidth / 2.0f);
    }
}

void TryPitAiCar(AIDriver* driver, const char* why) {
    if (driver->body->car_type == kCarPlayer) {
        if (driver->now.state->mode == 3) {
            StartAiPit(driver);
        }
    } else {
        StartAiPit(driver);
    }
}

static inline f32 Blend(AIDriver* driver, AITune* from, AITune* to, int offset) {
    return LerpClamped(F32(from, offset), F32(to, offset), (driver->now.time - driver->tuning.start) / to->onT);
}

void UpdateAIExceptionBlend(AIDriver* driver) {
    AITune* e = driver->line->exc.Find(driver->now.travel);
    if (e != driver->tuning.to) {
        driver->tuning.from = driver->tuning.to;
        driver->tuning.to = e;
        driver->tuning.start = driver->now.time;
    }
    driver->tuning.cur.passout = Blend(driver, driver->tuning.from, driver->tuning.to, 0x8);
    driver->tuning.cur.moveout = Blend(driver, driver->tuning.from, driver->tuning.to, 0x4);
    driver->tuning.cur.pushSens = Blend(driver, driver->tuning.from, driver->tuning.to, 0xC);
    driver->tuning.cur.lookahead = Blend(driver, driver->tuning.from, driver->tuning.to, 0x10);
    driver->tuning.cur.checks = Blend(driver, driver->tuning.from, driver->tuning.to, 0x14);
}

void UpdateAiDriverFlag(AIDriver* driver);
void UpdateAiLineState(AIDriver* driver);

void RefreshAiDrivingState(AIDriver* driver) {
    UpdateAiDriverFlag(driver);
    driver->onOffsetLine = 0;
    driver->now.speed = driver->body->speed;
    driver->now.time = gPhysicsTime;
    UpdateAiLineState(driver);
    UpdateAIExceptionBlend(driver);
    driver->aim.valid = 0;
    driver->aim.offset = 0.0f;
}


f32 GetOrbitSideOffset(int i, f32* wander);

// Target lateral offset: the lane blend (plus the wander), scaled by the throttle response, pushed back when
// the car is over the lane edge and finally clamped to the track width.
static inline void LaneLimits(f32* limits, f32 width, f32 position) {
    limits[1] = width-position;
    limits[0] = -width-position;
}

// Same body as mathutil's AbsFloat; with AbsFloat at its one use, GetAiSideOffset differs in 9 of 162 rows (gain's register).
static inline f32 AbsF(f32 v) { double a = __fabs(v); return a; }

f32 GetAiSideOffset(AIDriver* driver, f32 t, int steer) {
    f32 wander;
    f32 out = 0.0f;
    driver->wander.cur = LerpClamped(driver->wander.start, driver->wander.tgt, (driver->now.time - driver->wander.t0) / driver->wander.dur);
    f32 k = GetOrbitSideOffset(driver->index, &wander);
    driver->wander.cur = driver->wander.cur + k * (wander - driver->wander.cur);
    f32 slow = gAiMoveoutFactor * (5.0f * gAiCarWidth * driver->tuning.cur.moveout);
    f32 fast = 1.5f * gAiCarWidth * gAiYellowMoveoutFactor;
    f32 resp = GetAITemperance(t, driver->line_length);
    int calm = driver->mode == 0 || driver->mode == 3;
    f32 gain = calm ? resp * slow : resp * fast;
    f32 push = 0.0f;
    if (steer && driver->aim.valid) {
        f32 x = driver->aim.offset;
        f32 over = gain / 2.0f + AbsF(x) - driver->now.laneHalf;
        over = over > 0.0f ? over : 0.0f;
        f32 sign = x > 0.0f ? 1.0f : -1.0f;
        push = -sign * over;
    }
    f32 bias = driver->pass.nudge;
    f32 lim[2] = {0};
    out += push + driver->wander.cur * gain;
    out += bias * driver->tuning.cur.passout;
    if (steer) {
        if ((f32)__fabs(driver->now.lateral) < 2.0f + driver->now.trackHalf) {
            LaneLimits(lim, driver->now.laneHalf, driver->aim.offset);
            f32 r = lim[1] < out ? lim[1] : out;
            out = r > lim[0] ? r : lim[0];
        } else {
            out = 0.0f;
        }
    }
    driver->wander.offset = out;
    return driver->wander.offset;
}


void LerpRVec3(AIDriver* d, RVec3* out, RVec3* a, RVec3* b, f32 t) {
    V2 c = V2C(Lerp(a->x, b->x, t), Lerp(a->y, b->y, t));
    out->x = c.x;
    out->y = c.y;
    out->z = a->z + t * (b->z - a->z);
}

f32 PingPongSmoothStep(f32 a, f32 b, f32 p, f32 x) {
    f32 s;
    x = (f32)fmod(x, p);
    if (x > p / 2.0f) {
        x = p - x;
    }
    f32 t = x / (p / 2.0f);
    if (t < -1.0f) {
        s = -1.0f;
    } else if (t > 1.0f) {
        s = 1.0f;
    } else if (t > 0.0f) {
        s = -2.0f * t * t * t + 3.0f * t * t;
    } else {
        s = -2.0f * t * t * t - 3.0f * t * t;
    }
    return a + s * (b - a);
}


extern "C" {
DeityBlob* GetDeityCarByIndex(int car);
f32 GetAiPitSpeed(void);
f32 GetGreenFlagTime(void);
class LineFollower;
void SampleIdealLineAhead(LineFollower* f, f32 dist, V2* outPos, V2* outDir, f32* outSpeed, ILPos* outIl);

void ComputeAiTargetLine(AIDriver* driver, AITarget* target, f32 t);
}

// Fills the drive targets: steering point, then the target speed (start ramp, following the leader of the
// group or drafting the first free car), a per-car wobble, and finally hands it all to the control sink.


// The speed bonus toward another car: n . (a - b). A template (name unproven): retail emits it right after
// ComputeAiGridTarget and BEFORE the DeityBlob::v2C copy that function queues; a plain or inline function comes after the copy.
template <class V>
f32 DotDiff(const V* n, const V* a, const V* b) {
    V v;
    v.x = a->x - b->x;
    v.y = a->y - b->y;
    v.z = a->z - b->z;
    return PSVECDotProduct(n, &v);
}

void ComputeAiGridTarget(AIDriver* driver, AITarget* target, f32 t) {
    ComputeAiTargetLine(driver, target, t);
    DState* g = driver->now.state;
    f32 grid_lane = g->grid.lane;
    target->x = target->x + driver->drive.lineSide.x * grid_lane;
    target->y = target->y + driver->drive.lineSide.y * grid_lane;
    f32 speed = GetAiPitSpeed();
    if (GetPhysicsFlags() & 0x400) {
        f32 now = gPhysicsTime;
        f32 k = Clamp01(InvLerp(0.0f, 7.0f, now - GetGreenFlagTime()));
        speed = Lerp(0.0f, speed, k);
    }
    if (g->grid.ahead == 0) {
        target->speed = speed;
        for (int i = 0; i < GetRacerCount(); i++) {
            CarBody* car;
            DeityBlob* r = GetDeityCarByIndex(i);
            if (i == driver->index) {
                continue;
            }
            if (r->State()->grid.ahead == 0) {
                car = driver->body;
                RigidBody* other = (RigidBody*)r->Car();
                target->speed = target->speed + DotDiff<ValVec3>(&driver->body->mtx.rot.z, &other->mtx.pos, &car->mtx.pos);
                break;
            }
        }
    } else {
        f32 gap = Ft(2.0f) + (gAiCarLength + GetAiCarHalfLength());
        f32 dist = PSVECDistance(&((RigidBody*)g->grid.ahead)->mtx.pos, &driver->body->mtx.pos);
        if (dist > gap) {
            target->speed = LerpRange(gap, 2.0f * gap, speed, Mph(10.0f) + speed, dist);
        } else {
            f32 lo = speed - Mph(10.0f);
            lo = 0.0f > lo ? 0.0f : lo;
            f32 k = Clamp01((dist - (Ft(2.0f) + gAiCarLength)) / (gap - (Ft(2.0f) + gAiCarLength)));
            target->speed = lo + k * (speed - lo);
        }
    }
    target->speed = target->speed + PingPongSmoothStep(-Mph(2.0f), Mph(2.0f), 5.0f, driver->now.time + 1.72f * driver->index);
    target->k = 0.7f;
    if (driver->body->link == 0) {
        target->speed = 0.0f;
        driver->flags |= 0x10;
    }
    driver->deity->v2C(target, &target->speed, (s32*)&driver->flags);
    driver->flags |= 0x826;
}


f32 GetAiDriverSkill(AIDriver* driver) { return GetAiRaceSkill(driver->index); }

}  // extern "C"

f32 CalculateAiLookaheadTime(f32 t, f32 a, f32 b, f32 len);
f32 GetAiSideOffset(AIDriver* driver, f32 t, int steer);
f32 GetAiDriverSkill(AIDriver* driver);
CarBody* GetRaceCarRec(s32 car);
extern "C" void GetPairRelativePos(Pair* pair, int car, V2* out);


extern "C" {

// The AI's driving target: how far ahead to look (from the line's curvature speed), the line point and
// speed there, ramp-ups after a start or restart, the steering offset, and (debug) chasing the car ahead.
// PROVISIONAL real initial line-curvature query; shared ABI unchanged.
// PROVISIONAL-AICAR-LINE-QUERY-OWNERS: real driver/parameter inputs and line-position query.
// The position is constructed before its distance expression is evaluated.
// Original helper APIs, boundaries, constness, and local ownership are unproven.
// GENUINE_DEBT: all inherited raw-layout, type, scope, and helper debt is retained.
// PROVISIONAL: real readonly line-position query for its following endpoint.
static inline f32 NextPositionCurvature(const ILPos* position) {
    return position->seg->next->unk24;
}

static inline f32 InitialLineCurvature(AIDriver* driver, LineInfo* prm) {
    ILPos point;
    SampleIdealLineAhead(driver->ideal, prm->params.curvDist + prm->params.curvT * driver->now.speed, 0, 0, 0, &point);
    return Lerp(point.seg->unk24, NextPositionCurvature(&point), point.t);
}
// PROVISIONAL: real readonly follower-resource query of its fourth span value.
static inline f32 FollowerResourceSpan3(const LineFollower* follower) {
    return follower->line->len[3];
}

// PROVISIONAL: target-speed output and clamped first lookahead distance.
static inline f32 InitialTargetDistance(AIDriver* driver, AITarget* target) {
    LineInfo* prm = driver->line;
    f32 curvature = InitialLineCurvature(driver, prm);
    target->k = driver->tuning.cur.lookahead * CalculateAiLookaheadTime(curvature, prm->params.minT,
                                                 prm->params.maxT, FollowerResourceSpan3(driver->ideal));
    f32 ahead = target->k * driver->now.speed;
    ahead = driver->line->params.minDist > ahead ? driver->line->params.minDist : ahead;
    return ahead;
}
// PROVISIONAL actual non-blending position/speed/height query.
// PROVISIONAL: readonly position owns its real following height endpoint query.
static inline f32 NextPositionHeight(const ILPos* position) {
    return position->seg->next->height;
}

static inline void QueryLineHeight(LineFollower* follower, f32 ahead, V2* pos, f32* speed, f32* height) {
    ILPos point;
    SampleIdealLineAhead(follower, ahead, pos, 0, speed, &point);
    *height = Lerp(point.seg->height, NextPositionHeight(&point), point.t);
}

// PROVISIONAL: two real line samples and their actual conditional speed result.
static inline void QueryTransitionTargets(AIDriver* driver, f32 ahead, f32 at,
                                       V2* prev_pos, V2* prev_dir, ILPos* prev_il,
                                       V2* cur_pos, V2* cur_dir, ILPos* cur_il, f32* speed, V2* pos) {
    f32 speedValues[2];
    SampleIdealLineAhead(&driver->lines.prev, ahead, prev_pos, prev_dir, &speedValues[0], prev_il);
    SampleIdealLineAhead(&driver->lines.cur, ahead, cur_pos, cur_dir, &speedValues[1], cur_il);
    if (speed) {
        f32 next = speedValues[1];
        f32 t = AiRamp(at, driver->lines.switchTime, 1.5f);
        *speed = speedValues[0] + t * (next - speedValues[0]);
    }
    if (pos) {
        *pos = LerpV2(*prev_pos, *cur_pos, AiRamp(at, driver->lines.switchTime, 1.5f));
    }
}

static inline void TargetLineAhead(AIDriver* driver, f32 ahead, V2* pos, f32* speed, f32* height) {
    f32 at = driver->now.time;
    int blend = at - driver->lines.switchTime < 1.5f;
    if (blend) {
        ILPos prev_il;
        ILPos cur_il;
        V2 prev_pos;
        V2 cur_pos;
        V2 prev_dir;
        V2 cur_dir;
        QueryTransitionTargets(driver, ahead, at, &prev_pos, &prev_dir, &prev_il, &cur_pos, &cur_dir, &cur_il, speed, pos);
        if (height) {
            // Same complete new-sample/old-sample blend as exact ComputeAiDriveTarget.
            // Original helper boundaries and local names remain unproven.
            f32 k = AiRamp(at, driver->lines.switchTime, 1.5f);
            IdealPoint* newPoint = cur_il.seg;
            IdealPoint* oldPoint = prev_il.seg;
            IdealPoint* newNext = newPoint->next;
            f32 newHeight = Lerp(newPoint->height, newNext->height, cur_il.t);
            f32 oldHeight = Lerp(oldPoint->height, NextPositionHeight(&prev_il), prev_il.t);
            *height = Lerp(oldHeight, newHeight, k);
        }
    } else if (height) {
        QueryLineHeight(&driver->lines.cur, ahead, pos, speed, height);
    } else {
        SampleIdealLineAhead(&driver->lines.cur, ahead, pos, 0, speed, 0);
    }
}
// PROVISIONAL: complete real relative-position query and used forward value.
static inline f32 RelativeForwardDistance(Pair* pair, int car) {
    V2 rel;
    GetPairRelativePos(pair, car, &rel);
    return rel.y;
}

// PROVISIONAL: complete real debug chase-target update.
static inline void ChaseLineTargets(AIDriver* driver, AITarget* target) {
    s32 lead = driver->rival;
    if (lead != -1) {
        Pair* pair = gProxerPtr->Rec(driver->index)->table[lead];
        if (pair->dist2 < 2500.0f) {
            CarBody* car = GetRaceCarRec(lead);
            f32 forward = RelativeForwardDistance(pair, driver->index);
            if (forward > 0.0f) {
                target->x = car->mtx.pos.x;
                target->y = car->mtx.pos.z;
                f32 v = car->driven_wheel_speed;
                target->speed = Mph(50.0f) + v;
            } else {
                f32 v = car->driven_wheel_speed - Mph(10.0f);
                target->speed = v > Mph(10.0f) ? v : Mph(10.0f);
            }
        }
    }
}

void ComputeAiTargetLine(AIDriver* driver, AITarget* target, f32 t) {
    f32 ahead = InitialTargetDistance(driver, target);
    TargetLineAhead(driver, ahead, target, &target->speed, &driver->aim.offset);
    driver->aim.pos.x = target->x;
    driver->aim.pos.y = target->y;
    driver->aim.valid = 1;
    TargetLineAhead(driver, 0.65f * ahead, 0, &target->speed, 0);
    target->speed = target->speed * GetAiDriverSkill(driver);
    if (driver->held) {
        f32 k = Clamp01(InvLerp(driver->times.held, driver->times.held + 10.0f, driver->now.time));
        target->speed = target->speed * Lerp(1.0f, 0.8f, Lerp(0.0f, 1.0f, k));
    }
    f32 side = GetAiSideOffset(driver, t, 0);
    target->x += driver->drive.lineSide.x * side;
    target->y = target->y + driver->drive.lineSide.y * side;
    if (driver->mode == 3) {
        f32 k = Clamp01(InvLerp(driver->times.finish_time, driver->times.finish_time + 12.0f, driver->now.time));
        target->speed = target->speed * Lerp(1.0f, 0.7f, k);
    }
    if (DbgFlag(0x20)) {
        ChaseLineTargets(driver, target);
    }
    driver->deity->v28(target, &target->speed, (s32*)&driver->flags);
}

void ComputeAiOffsetTargetLine(AIDriver* driver, AITarget* target, f32 t) {
    ComputeAiTargetLine(driver, target, t);
    f32 lane_offset = driver->startLane;
    target->x = target->x + driver->drive.lineSide.x * lane_offset;
    target->y = target->y + driver->drive.lineSide.y * lane_offset;
}

void BlendAiToPitLine(AIDriver* driver, V2* target_pos);
void UpdateAiPass(AIDriver* driver, AITarget* target);
void ApplyAiSideClearance(AIDriver* driver, AITarget* target);
void SteerAroundFollowedCar(AIDriver* driver, AITarget* target);
void SteerAIAroundObstacles(AIDriver* driver, V2* target_pos);

// A 2D point copied as words (array member; precip's PVec2 has float fields, so this one has its own name).
struct WordVec2 {
    f32 v[2];
};

struct Pos4 {
    WordVec2 p;
    f32 c;
    f32 d;
};

void ComputeAiDriveTarget(AIDriver* driver, AITarget* target) {
    driver->flags = 0;
    f32 dt = driver->now.time - driver->lines.switchTime;
    f32 t;
    bool blend = dt < 1.5f;
    if (blend) {
        f32 k = dt / 1.5f;
        IdealPoint* a = driver->lines.cur.il.seg;
        IdealPoint* b = driver->lines.prev.il.seg;
        IdealPoint* an = a->next;
        IdealPoint* bn = b->next;
        f32 va = Lerp(a->unk24, an->unk24, driver->lines.cur.il.t);
        f32 vb = Lerp(b->unk24, bn->unk24, driver->lines.prev.il.t);
        t = Lerp(vb, va, k);
    } else {
        IdealPoint* a = driver->lines.cur.il.seg;
        t = Lerp(a->unk24, a->next->unk24, driver->lines.cur.il.t);
    }
    if (driver->mode == 1) {
        ComputeAiGridTarget(driver, target, t);
    } else {
        ComputeAiTargetLine(driver, target, t);
        if (driver->now.time - driver->times.start < driver->startBlend) {
            Pos4 tmp;
            tmp.p = *(WordVec2*)target;
            tmp.c = target->speed;
            tmp.d = target->k;
            ComputeAiOffsetTargetLine(driver, (AITarget*)&tmp, t);
            f32 k = (driver->now.time - driver->times.start) / driver->startBlend;
            LerpRVec3(driver, (RVec3*)target, (RVec3*)&tmp, (RVec3*)target, k * k);
        }
    }
    BlendAiToPitLine(driver, target);
    driver->lineSpeed = target->speed;
    UpdateAiPass(driver, target);
    ApplyAiSideClearance(driver, target);
    SteerAroundFollowedCar(driver, target);
    SteerAIAroundObstacles(driver, target);
    if (GetOrbitPark(driver->index)) {
        driver->flags |= 0x50;
    }
}

void UpdateAiDriveTarget(AIDriver* driver) {
    ComputeAiDriveTarget(driver, &driver->drive.target);
    ToAiCarLocalXZ(driver, &driver->drive.target);
    f32 x = driver->drive.target.x;
    f32 y = driver->drive.target.y;
    driver->drive.dir.x = x;
    driver->drive.dir.y = y;
    f32 l = (f32)sqrt(x * x + y * y);
    l = 0.01f > l ? 0.01f : l;
    f32 inv = 1.0f / l;
    driver->drive.dir.x = driver->drive.dir.x * inv;
    driver->drive.dir.y = driver->drive.dir.y * inv;
}

void DecayAiSteerDamp(AIDriver* driver) { driver->steerDamp *= 0.9409f; }

void UpdateAiDriverFlag(AIDriver* driver) {
    DState* s = driver->now.state;
    s32 old = driver->mode;
    s32 new_mode = s->mode;
    if (old == new_mode) {
        return;
    }
    switch (new_mode) {
    case 0:
        driver->times.start = driver->now.time;
        driver->startLane = s->grid.lane;
        driver->pitStep = 0;
        break;
    case 1:
        driver->times.f1E8 = -1000.0f;
        break;
    case 3:
    {
        f32 v = driver->now.lateral;
        driver->times.finish_time = driver->now.time;
        driver->finish_side = v > 0.0f ? 1.0f : -1.0f;
    }
        break;
    default:
        GamePanic("AIDriver: Unrecognized flag %d", old);
        break;
    }
    driver->mode = new_mode;
}

void PickAiSideOffset(AIDriver* driver, f32 side_hint);
void fn_801961F8(AIDriver* d, const char* why);

void UpdateAIDrivingConditions(AIDriver* driver) {
    if (driver->spinout_pending && driver->body->airborne > 0) {
        driver->spinout_pending = 0;
        StartCarSpinout(driver->body);
    }
    if (!((f32)__fabs(driver->body->damage) <= __float_epsilon[0])) {
        fn_801961F8(driver, "i am damaged");
    }
    PickAiSideOffset(driver, 0.0f);
    SetAiSteerDamping(driver, driver->now.time - driver->times.bumped > 1.0f);
    switch (driver->pitStep) {
    case 1:
    {
        f32 off = driver->pitLine;
        if ((f32)__fabs(driver->now.lateral - off) < Ft(2.0f)) {
            driver->pitStep = 2;
        }
        break;
    }
    case 2:
        if (driver->now.speed < Mph(1.0f)) {
            AiDriverSleep(driver);
        }
        break;
    }
    if ((f32)__fabs(driver->now.lateral) > 1.0f + driver->now.trackHalf && !(driver->flags & 8)) {
        fn_8019416C(driver, "offroad");
    }
    int z = driver->body->airborne == 0;
    if (z && !driver->wasAirborne) {
        driver->times.airborne_start = driver->now.time;
    }
    driver->wasAirborne = z;
}


void PickAiSideOffset(AIDriver* driver, f32 side_hint) {
    static f32 sAiWanderTiming[9] = {5.0f, 15.0f, 4.0f, 1.0f, 1.5f, 0.9f, 0.3f, 0.8f, 0.4f};
    if (!(driver->wander.next < driver->now.time) && side_hint == 0.0f) {
        return;
    }
    bool on = GetPhysicsRaceOpts()->type != kEventZone;
    if (on) {
        int one = driver->mode == 1;
        f32* tbl;
        if (one) {
            tbl = sAiWanderTiming + 3;
        } else {
            tbl = sAiWanderTiming;
        }
        driver->wander.t0 = driver->now.time;
        driver->wander.next = GetRandomFloatInRange(3, tbl[0], tbl[1]);
        if (!one) {
            driver->wander.next *= gAiMoveoutTimerFactor;
        }
        f32 current = driver->wander.cur;
        f32 next = driver->wander.next;
        f32 now = driver->now.time;
        next += now;
        driver->wander.start = current;
        driver->wander.next = next;
        driver->wander.dur = tbl[2];
        if (one) {
            driver->wander.tgt = GetRandomFloatInRange(3, -0.5f, 0.5f);
        } else {
            driver->wander.tgt = GetRandomFloatInRange(3, -1.0f, 1.0f);
        }
        if (side_hint != 0.0f) {
            driver->wander.tgt = (side_hint > 0.0f ? 1.0f : -1.0f) * AbsFloat(driver->wander.tgt);
        }
    } else {
        f32 t = driver->now.time;
        f32 z = 0.0f;
        driver->wander.next = t;
        driver->wander.start = z;
        driver->wander.tgt = z;
        driver->wander.t0 = t;
        driver->wander.dur = t;
    }
}

void UpdateAiStuckState(AIDriver* driver) {
    if (!(driver->tick & 0x7F)) {
        UpdateAiLostTime(driver);
        UpdateAiDisabledState(driver);
    }
    if (driver->now.speed < Mph(15.0f) && driver->stuck > 100.0f) {
        driver->stuck = -200.0f;
        if (driver->pitStep == 0) {
            s32 m = driver->step;
            if (m != 1) {
                if (driver->nextStep == 2) {
                    driver->nextStep = m;
                    driver->step = 1;
                } else {
                    driver->step = 1;
                }
                driver->stepTime = driver->now.time;
            }
        } else {
            driver->pitStep = 2;
        }
    } else {
        driver->stuck *= 0.984064f;
    }
    driver->tick++;
}

}  // extern "C"

extern "C" {
u32 IdealPointTurnsCounterclockwise(IdealPoint* a);

// Tracks the car's race-line position; re-aims the line follower at most every 1.5 s.
// True when the driver had a line segment and the car has moved onto a different one.
static inline bool SegChanged(AIDriver* driver, CenterLine* seg) { return driver->lines.cur.line && driver->lines.cur.line != seg; }

void UpdateAiLinePosition(AIDriver* driver, f32 at_time) {
    LineFollower* pos = driver->deity->Line();
    driver->line_length = pos->line->len[3];
    driver->line = (LineInfo*)pos->line->blips;
    driver->turn = IdealPointTurnsCounterclockwise(pos->il.seg);
    CarBody* car = driver->body;
    bool changed = SegChanged(driver, pos->line);
    if (changed) {
        driver->lines.prev = driver->lines.cur;
        driver->lines.switchTime = gPhysicsTime;
    }
    driver->lines.cur = *pos;
    bool recent = at_time - driver->lines.switchTime < 1.5f;
    if (recent) {
        f32 s = car->front_extent_z;
        RVec3 p;
        p.x = car->world.pos.x + car->mtx.rot.z.x * s;
        p.y = car->world.pos.y + car->mtx.rot.z.y * s;
        p.z = car->world.pos.z + car->mtx.rot.z.z * s;
        V2 q;
        q.x = p.x;
        q.y = p.z;
        driver->lines.prev.Update(&q);
    }
}


// Re-anchors the AI on the ideal line: lane half-width and margin, track limits, the look-ahead point and
// the line direction there.
// Squared length (name unproven): retail evaluates the squares inside an inline, which is what orders them
// against the caller's other float work.

void UpdateAiLineState(AIDriver* driver) {
    if (driver->asleep) {
        return;
    }
    ILPos prev = driver->ideal->il;
    UpdateAiLinePosition(driver, driver->now.time);
    driver->ideal->il.mode = 0;
    f32 w = driver->ideal->il.seg->width;
    if (!(prev.seg->section & 1)) {
        w *= 100.0f;
    }
    driver->now.trackHalf = 0.5f * w;
    driver->now.laneHalf = 0.5f * (w - gAiCarWidth) - Ft(1.0f);
    int calm = driver->mode == 0 || driver->mode == 3;
    if (!calm) {
        driver->now.laneHalf = driver->now.laneHalf - Ft(2.0f);
    }
    if (driver->now.laneHalf <= 0.0f) {
        DebugPrint("%.1f == (%.1f-%.1f)/2-%.1f", driver->now.laneHalf, w, gAiCarWidth, Ft(1.0f));
    }
    driver->now.lateral = driver->ideal->lateral;
    driver->now.travel = driver->ideal->travel;
    driver->now.latSpeed = driver->ideal->latSpeed;
    driver->talk.f2 = 0;
    f32 speedScale = 0.5f;
    f32 ahead = MAX(gAiCarLength, 0.3f * driver->now.speed);
    ILPos il;
    SampleIdealLineAhead(driver->ideal, ahead, 0, 0, &driver->drive.line_speed_ahead, &il);
    driver->drive.follow_lookahead_time = speedScale;
    driver->drive.ahead = il;
    if (driver->drive.ahead.seg->type == 3) {
        driver->drive.line_speed_ahead = 40.0f;
    }
    if (il.seg) {
        V2 pos;
        V2 dir;
        il.Pos(&pos);
        il.Dir(&dir);
        f32 inv = 1.0f / (f32)sqrt(Len2(dir.x, dir.y));
        dir.x *= inv;
        dir.y *= inv;
        driver->drive.linePos.x = pos.x;
        driver->drive.linePos.y = pos.y;
        driver->drive.lineSide.x = dir.y;
        driver->drive.lineSide.y = -dir.x;
        driver->drive.lineDir.x = dir.x;
        driver->drive.lineDir.y = dir.y;
    }
}

void fn_801961F8(AIDriver* d, const char* why) {}

void ApplyAiRaceSpeedPolicy(AIDriver* driver) {
    driver->drive.target.speed = driver->drive.target.speed * GetOrbitSpeedFactor(driver->index);
    if (IsArenaOver()) {
        driver->flags |= 0x1150;
    }
}


void CalculateThrottleBrakeSplit(f32* throttle, f32* brake, s32* sign, f32 target_speed, f32 current_speed, f32 response_time) {
    f32 acceleration = (Mph(3.0f) + (target_speed - current_speed)) / response_time;
    if ((f32)AbsD(target_speed) < 0.1f) {
        *brake = 1.0f;
        *throttle = 0.0f;
        *sign = 0;
        return;
    }
    if (AbsFloat(current_speed) < Mph(1.0f) || SignBit(acceleration) == SignBit(current_speed)) {
        *throttle = AbsFloat(acceleration) / (0.5f * 9.81f);
        *brake = 0.0f;
    } else {
        *throttle = 0.0f;
        *brake = AbsFloat(acceleration) / (1.2f * 9.81f);
    }
    *sign = target_speed > 0.0f ? 1 : -1;
}

void IdleAiCar(AIDriver* driver) {
    SetCarBrake(driver->body, 1.0f);
    SetCarThrottle(driver->body, 0.0f);
    SetCarSteerInput(driver->body, 0.0f);
    SetCarBoostHeld(driver->body, 0);
    gProxerPtr->SortCar(driver->index);
    gProxerPtr->SetActive(driver->index, 0);
}

void AiRefreshDrivingState(AIDriver* driver) { RefreshAiDrivingState(driver); }

void UpdateActiveAiCar(AIDriver* driver) {
    fn_801961F8(driver, 0);
    f32 v = driver->body->speed;
    gAiDistanceAccumulator += (2.0f * 0.016683351f) * v;
    gProxerPtr->SetActive(driver->index, 1);
    DecayAiSteerDamp(driver);
    UpdateAIDrivingConditions(driver);
    UpdateAiStuckState(driver);
}

void ScanAiNearbyCars(AIDriver* driver);

void AiScanNearby(AIDriver* driver) { ScanAiNearbyCars(driver); }

void UpdateAiDriveTargetForState(AIDriver* driver) {
    switch (driver->step) {
    case 0:
        UpdateAiDriveTarget(driver);
        break;
    case 1:
        break;
    }
}

int IsPCar(int car_index) { return gCarBodies[car_index]->type == 'PCAR'; }

int IsPlayerCarBehind(int place) {
    s32 n = GetRacerCount();
    for (; place <= n; place++) {
        if (IsPCar(GetCarIdByPlace(place - 1))) {
            return 1;
        }
    }
    return 0;
}

void ReactToAICarThrown(AIDriver* driver) {
    DeityBlob* p = driver->deity;
    if (IsPlayerCarBehind(p->State()->place)) {
        driver->spinout_pending = 1;
        if (RandomInt(3, 10) < 5) {
            StartCarSpinout(driver->body);
            f32 s = RandomInt(3, 2) ? -1.0f : 1.0f;
            CarBody* car = driver->body;
            f32 v = car->mass;
            f32 k = 59.94f * (1000.0f * v) * s;
            RVec3 torque;
            torque.x = car->mtx.rot.x.x * k;
            torque.y = car->mtx.rot.x.y * k;
            torque.z = car->mtx.rot.x.z * k;
            driver->body->AddTorque(torque);
        }
    }
}

int GetGroundPointAndNormal(RVec3* pos, RVec3* normal, int flags);
void SetCarPitchInput(CarBody* car, f32 pitch);
void SetCarRollInput(CarBody* car, f32 roll);


// Steers the truck's attitude: in the air level it against up; on the ground pitch from height and speed.
void UpdateAiTruckAttitude(AIDriver* driver) {
    if (driver->body->airborne != 0) {
        return;
    }
    RVec3 up;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    RVec3 pos = driver->body->mtx.pos;
    GetGroundPointAndNormal(&pos, &up, 0);
    f32 h = MaxF(0.0f, driver->body->mtx.pos.y - pos.y);
    f32 vy = MinF(driver->body->vel.y, -0.01f);
    bool air = -h / vy < 1.0f;
    f32 gain = 5.0f;
    if (air) {
        f32 a = gain * PSVECDotProduct(&up, &driver->body->mtx.rot.z);
        a = MinF(1.0f, a);
        SetCarPitchInput(driver->body, MaxF(a, -1.0f));
        a = gain * PSVECDotProduct(&up, &driver->body->mtx.rot.x);
        a = MinF(1.0f, a);
        SetCarRollInput(driver->body, MaxF(a, -1.0f));
    } else {
        f32 range = 1.0f;
        f32 k = MinF(1.0f, AiRamp((f32)__fabs(driver->ctl.steer), 0.0f, range));
        k = MaxF(k, 0.0f);
        f32 a = gain * (driver->body->mtx.rot.z.y - Lerp(0.7f, -0.4f, k));
        a = MinF(1.0f, a);
        SetCarPitchInput(driver->body, MaxF(a, -1.0f));
        SetCarRollInput(driver->body, 0.0f);
    }
}

void UpdateAiCarControls(AIDriver* d);
void UpdateAiStuckRecovery(AIDriver* driver);

void UpdateAiControlsForState(AIDriver* driver) {
    switch (driver->step) {
    case 0:
        UpdateAiCarControls(driver);
        UpdateAiTruckAttitude(driver);
        break;
    case 1:
        UpdateAiStuckRecovery(driver);
        break;
    }
}

void FinishAiDriverUpdate(AIDriver* driver) {
    driver->talk.follower_count = 0;
    if (driver->onOffsetLine) {
        driver->f254 *= 0.98f * 0.98f;
        return;
    }
    f32 v = 0.01f + driver->f254;
    driver->f254 = 1.0f < v ? 1.0f : v;
}

}  // extern "C"

// AI drivers gathered for one update pass.
struct CarList {
    s32 count;   // offset 0x0
    AIDriver* cars[8]; // offset 0x4
    void Add(AIDriver* driver) { cars[count++] = driver; }
};

extern "C" {
int EvaluateBuildQueryCase(int car);

// Updates every active AI driver: paused/scripted ones only get the base update and path step, the rest
// run the full pipeline; then each listed driver's v48.
void UpdateAiDrivers(void) {
    CarList full;
    CarList hold;
    int paused;
    int k;
    int i;
    AIDriver* driver;
    full.count = 0;
    hold.count = 0;
    paused = IsPhysicsFrozen();
    for (i = 0; i < 8; i++) {
        driver = gAiDrivers[i];
        if (driver && EvaluateBuildQueryCase(i) && driver->connected) {
            if (paused || driver->asleep) {
                hold.Add(driver);
            } else {
                full.Add(driver);
            }
        }
    }
    for (k = 0; k < hold.count; k++) {
        AiRefreshDrivingState(hold.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        AiRefreshDrivingState(full.cars[k]);
    }
    for (k = 0; k < hold.count; k++) {
        IdleAiCar(hold.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        UpdateActiveAiCar(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        AiScanNearby(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        UpdateAiDriveTargetForState(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        UpdateAiControlsForState(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        FinishAiDriverUpdate(full.cars[k]);
    }
    for (k = 0; k < gAiDriverList.count; k++) {
        gAiDriverList.items[k]->v48();
    }
}

// Updates every AI driver through the shared tick hook.
void UpdateAiDriversHook(void) { UpdateAiDrivers(); }

extern const f32 kAiStuckRecoveryPhaseEnds[2];  // phase ends: 0.1 s, 1 s
const f32 kAiStuckRecoveryPhaseEnds[2] = {0.1f, 1.0f};
void RequestCarGear(void* car, int gear);
void SetCarClutchEngagement(void* car, f32 engagement);

// Start-line launch: a first push, then hold the line until the other car is ready.
void UpdateAiStuckRecovery(AIDriver* driver) {
    f32 t = driver->now.time - driver->stepTime;
    int phase;
    for (phase = 0; phase < 2; phase++) {
        if (t < kAiStuckRecoveryPhaseEnds[phase]) {
            break;
        }
    }
    CbWheel* o = driver->wheels;
    if (!o[3].grounded || !o[2].grounded) {
        phase = -1;
    }
    switch (phase) {
    case 0: {
        CarBody* car = driver->body;
        RVec3 reverse_force;
        ScaleTo(&reverse_force.x, &car->world.rot.z.x, -Lbf(10000.0f));
        driver->Body()->AddForceAt(reverse_force, driver->body->world.pos);
    }
    case 1: {
        V2 v;
        v.x = 0.0f;
        v.y = 1.0f;
        f32 ax;
        f32 ay;
        ay = driver->drive.dir.y;
        ax = driver->drive.dir.x;
        f32 s = -(v.y * ax + -v.x * ay);
        s = MIN(1.0f, s);
        s = MAX(s, -1.0f);
        SetCarSteerInput(driver->body, s);
        RequestCarGear(driver->body, -1);
        SetCarBrake(driver->body, 0.0f);
        SetCarClutchEngagement(driver->body, 1.0f);
        if ((f32)__fabs(driver->now.speed) < Mph(10.0f)) {
            SetCarThrottle(driver->body, 1.0f);
        }
        if (driver->now.speed < Mph(10.0f)) {
            SetCarClutchEngagement(driver->body, 0.0f);
            CarBody* car = driver->body;
            RVec3 low_speed_force;
            ScaleTo(&low_speed_force.x, &car->world.rot.z.x, -Lbf(7000.0f));
            driver->Body()->AddForceAt(low_speed_force, driver->body->world.pos);
        }
        break;
    }
    case -1:
        break;
    default:
        driver->step = driver->nextStep;
        driver->nextStep = 2;
        break;
    }
}

extern "C" int __fpclassifyf(f32 x);

static inline int IsNan(f32 x) { return __fpclassifyf(x) == 1; }
static inline int IsFinite(f32 x) { return __fpclassifyf(x) > 2; }

void DecayAiPassNudge(AIDriver* driver) {
    driver->pass.nudge *= driver->pass.nudgeDecay;
    int any = 0;
    if (driver->avoid.right.valid || driver->avoid.left.valid) {
        any = 1;
    }
    if (any) {
        if (SignBit(driver->avoid.x) == SignBit(driver->pass.nudge)) {
            driver->pass.nudge *= 0.9f * 0.9f;
        }
    }
    if ((f32)AbsD(driver->pass.nudge) < (f32)AbsD(driver->pass.lastNudge)) {
        f32 t = driver->pass.nudgeTime;
        int ok = 0;
        if (!IsNan(t) && IsFinite(t)) {
            ok = 1;
        }
        if (!ok) {
            driver->pass.nudgeTime = driver->now.time + GetRandomFloatInRange(3, gAiPassHysteresisMin, gAiPassHysteresisMax);
        }
    }
    driver->pass.lastNudge = driver->pass.nudge;
}

extern "C" void GetPairRelativePos(Pair* pair, int car, V2* out);
void GetProxerPairVelocity(Pair* pair, int car, V2* out);
int CheckFollowTarget(AIDriver* driver, const NearCar* nearby_car);
int ConsiderAvoidTarget(AIDriver* driver, const NearCar* nearby_car);
int ConsiderPassTarget(AIDriver* driver, const NearCar* nearby_car);

// How many nearby cars each check may react to per frame.
struct NearBudget {
    s32 avoid;
    s32 block;
    s32 draft;
};

static const NearBudget kNearBudget = {4, 0, 8};

// Resets the avoidance state and runs the nearby cars (closest first) through the avoid / block / draft
// checks, each with its own budget.
void ScanAiNearbyCars(AIDriver* driver) {
    DecayAiPassNudge(driver);
    f32 half = driver->now.laneHalf;
    driver->avoid.left.valid = 0;
    driver->avoid.right.valid = 0;
    driver->tail.valid = 0;
    driver->tail.count = 0;
    driver->avoid.left.count = 0;
    driver->avoid.left.best = -1000.0f;
    driver->avoid.right.count = 0;
    driver->avoid.right.best = 1000.0f;
    driver->avoid.right.valid = 0;
    driver->avoid.left.valid = 0;
    f32 lo = -half;
    driver->avoid.lo = lo;
    driver->avoid.laneLo = lo;
    driver->avoid.hi = half;
    driver->avoid.laneHi = half;
    driver->pass.valid = 0;
    driver->pass.speed = 0.0f;
    gProxerPtr->SortCar(driver->index);
    NearBudget budget = kNearBudget;
    int me;
    int n = gProxerPtr->count - 1;
    for (int i = 0; i < n; i++) {
        me = driver->index;
        Pair* pair = gProxerPtr->Rec(me)->table[gProxerPtr->count * 2 + i];
        if (!pair || !(me == pair->a ? pair->aFlag : pair->bFlag)) {
            break;
        }
        NearCar nearby_car(pair, me);
        if (nearby_car.pair->close) {
            if (budget.avoid > 0 && ConsiderAvoidTarget(driver, &nearby_car)) {
                budget.avoid--;
            }
        } else {
            if (budget.draft > 0 && ConsiderPassTarget(driver, &nearby_car)) {
                budget.draft--;
            }
            if (budget.block > 0 && CheckFollowTarget(driver, &nearby_car)) {
                budget.block--;
            }
        }
    }
}

int IsAiCarDisconnected(int car) {
    AIDriver* driver = gAiDrivers[car];
    int r = 1;
    if (driver && driver->connected) {
        r = 0;
    }
    return r;
}

int ConsiderAvoidTarget(AIDriver* driver, const NearCar* nearby_car) {
    f32 z;
    f32 x;
    f32 ax;
    int any = 0;
    z = nearby_car->rel.y;
    x = nearby_car->rel.x;
    int fast = driver->now.speed > Mph(5.0f);
    ax = (f32)__fabs(x);
    bool near = ax < gAiCarWidth + 1.1f * gAiCarWidth;
    if (!(driver->flags & 1) && fast && near) {
        if (x > 0.0f) {
            f32 v = driver->now.lateral + x;
            if (v < driver->avoid.right.best) {
                driver->avoid.right.best = v;
                driver->avoid.right.hit = *nearby_car;
                driver->avoid.right.valid = 1;
                any = 1;
            }
        } else {
            f32 v = driver->now.lateral + x;
            if (v > driver->avoid.left.best) {
                driver->avoid.left.best = v;
                driver->avoid.left.hit = *nearby_car;
                driver->avoid.left.valid = 1;
                any = 1;
            }
        }
    }
    if (any) {
        driver->avoid.x = x;
        driver->avoid.y = z;
        driver->avoid.car = nearby_car->other;
    }
    if (x > 0.0f) {
        driver->avoid.right.count++;
    } else {
        driver->avoid.left.count++;
    }
    return 0;
}

void BlendAiToPitLine(AIDriver* driver, V2* target_pos) {
    if (driver->pitStep && driver->mode != 1) {
        driver->pitBlend += 0.5f * 0.016683351f;
        f32 k = driver->pitBlend;
        f32 off = driver->pitLine;
        V2 tgt;
        tgt.x = driver->drive.linePos.x + driver->drive.lineSide.x * off;
        tgt.y = driver->drive.linePos.y + driver->drive.lineSide.y * off;
        *target_pos = LerpV2(*target_pos, tgt, k);
    }
}

f32 DotVec2Difference(const V2* n, const V2* a, const V2* b);


void SteerAIAroundObstacles(AIDriver* driver, V2* target_pos) {
    if (driver->now.speed > Mph(10.0f)) {
        s32 o = GetOrbitSuicide(driver->index);
        CarBody* car = driver->body;
        V2 hit;
        V2 dir;
        dir.x = car->world.rot.x.x;
        dir.y = car->world.rot.x.z;
        f32 l = (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
        l = 0.01f > l ? 0.01f : l;
        f32 inv = 1.0f / l;
        dir.x *= inv;
        dir.y *= inv;
        if (FindAIObstacleGap(driver->body, &hit, 0, o)) {
            f32 t = driver->now.time;
            f32 lo = t - 0.9f;
            f32 hi = 4.0f * 0.016683351f + driver->times.last_obstacle_time;
            t = t < hi ? t : hi;
            t = t > lo ? t : lo;
            driver->times.last_obstacle_time = t;
            driver->obstacle_offset = DotVec2Difference(&dir, &hit, target_pos);
            target_pos->x = hit.x;
            target_pos->y = hit.y;
            if (driver->now.speed > 40.0f) {
                driver->flags |= 0x40;
            }
            driver->flags |= 0x800;
        } else {
            f32 dt = driver->now.time - driver->times.last_obstacle_time;
            if (dt < 0.9f) {
                f32 k = driver->obstacle_offset * (1.0f - dt / 0.9f);
                target_pos->x = target_pos->x + dir.x * k;
                target_pos->y = target_pos->y + dir.y * k;
            }
        }
    }
}

f32 DotVec2Difference(const V2* n, const V2* a, const V2* b) {
    V2 v;
    v.x = a->x - b->x;
    v.y = a->y - b->y;
    f32 nx = n->x;
    return nx * v.x + n->y * v.y;
}

void CheckAiCrowdedSides(AIDriver* driver);

// Keeps the car between its neighbours: the left/right side hits narrow the allowed lateral band
// [avoid.lo, avoid.hi]; when the band closes the two cars negotiate who yields, then the car is pulled toward the band.
// PROVISIONAL-AICAR-NEIGHBOR-BAND-OWNERS: real interpolation input snapshot.
// Existing V2/V2C layouts retained; original helper/input/scope ownership unproven.
// Inherited dead blend-test debt retained, not validated here.
// Retail's frame (96) holds two endpoint copies besides tgt/r/c: a caller V2 above tgt with only x stored (sp40)
// and an inline V2 below r with only y stored (sp12). Both are written here; how the original produced them is
// unproven (helper boundary and names PROVISIONAL).
static inline V2 BlendAvoidanceSnapshot(f32 k, f32 xv, f32 yv, const V2& b, f32 bx) {
    V2 ey;
    ey.y = b.y;
    V2 r;
    r.y = Lerp(yv, ey.y, k);
    r.x = Lerp(xv, bx, k);
    return r;
}
void ApplyAiSideClearance(AIDriver* driver, AITarget* target) {
    f32 diff = 0.0f;
    int decay = 1;
    int any = 0;
    if (driver->avoid.right.valid || driver->avoid.left.valid) {
        any = 1;
    }
    if (any) {
        CheckAiCrowdedSides(driver);
        if (driver->avoid.left.valid) {
            // PROVISIONAL: names for real neighbor-center and previous-bound values.
            f32 c0 = driver->avoid.left.hit.rel.x;
            f32 v0 = driver->avoid.left.hit.vel.x;
            f32 relativeCenter = c0 + 0.5f * v0;
            f32 priorLimit = driver->avoid.lo;
            f32 lo = (Ft(2.0f) + gAiCarWidth) + (driver->now.lateral + relativeCenter);
            driver->avoid.lo = priorLimit > lo ? priorLimit : lo;
        }
        if (driver->avoid.right.valid) {
            // PROVISIONAL: names for real neighbor-center and previous-bound values.
            f32 c0 = driver->avoid.right.hit.rel.x;
            f32 v0 = driver->avoid.right.hit.vel.x;
            f32 relativeCenter = c0 + 0.5f * v0;
            f32 priorLimit = driver->avoid.hi;
            f32 hi = (driver->now.lateral + relativeCenter) - (Ft(2.0f) + gAiCarWidth);
            driver->avoid.hi = priorLimit < hi ? priorLimit : hi;
        }
        if (driver->avoid.push > 0.0f) {
            driver->avoid.lo = MaxF(driver->avoid.lo, driver->now.lateral + driver->avoid.push);
        } else if (driver->avoid.push < 0.0f) {
            driver->avoid.hi = MinF(driver->avoid.hi, driver->now.lateral + driver->avoid.push);
        }
        NearCar* side;
        u32 blocked = 0;
        side = 0;
        f32 k = 2.0f;
        if (driver->avoid.hi < driver->avoid.lo) {
            int lcar;
            int which;
            u8 leftHit = driver->avoid.left.valid;  // read once: retail tests the loaded byte in both arms
            if (leftHit && driver->avoid.right.valid) {
                int rcar = driver->avoid.right.hit.other;
                lcar = driver->avoid.left.hit.other;
                int yields = ((ClearAiTalkCar(driver, lcar) & 0xFF) << 1) | (ClearAiTalkCar(driver, rcar) & 0xFF);
                if (yields != 0 && yields != 3) {
                    which = (yields >> 1) & 1;
                    side = which ? &driver->avoid.right.hit : &driver->avoid.left.hit;
                    int car = side->other;
                    blocked = RequestAIYield(driver, car, GetAIYieldState(driver, car)) == 0;
                } else {
                    int v;
                    if ((yields & 2) && (v = GetAIYieldState(driver, driver->avoid.left.hit.other)) != 0) {
                        which = 1;
                        v = 1;
                    } else if ((yields & 1) && (v = GetAIYieldState(driver, driver->avoid.right.hit.other)) != 0) {
                        which = 0;
                        v = 1;
                    } else {
                        which = 1;
                        v = 0;
                    }
                    side = which ? &driver->avoid.right.hit : &driver->avoid.left.hit;
                    blocked = RequestAIYield(driver, side->other, v) == 0;
                }
            } else {
                which = leftHit == 0;
                side = leftHit ? &driver->avoid.left.hit : &driver->avoid.right.hit;
                blocked = RequestAIYield(driver, side->other, 1) == 0;
            }
            if (which != 0) {
                driver->avoid.hi = driver->avoid.lo;
            } else {
                driver->avoid.lo = driver->avoid.hi;
            }
        } else {
            if (driver->avoid.left.valid && (u8)ClearAiTalkCar(driver, driver->avoid.left.hit.other)) {
                k *= 2.0f;
            }
            if (driver->avoid.right.valid && (u8)ClearAiTalkCar(driver, driver->avoid.right.hit.other)) {
                k *= 2.0f;
            }
        }
        if (blocked) {
            f32 room = side->rel.y;
            if (driver->talk.f1 || room < Ft(2.0f)) {
                driver->flags |= 0x40;
            }
        }
        f32 pos = driver->now.lateral + 0.5f * driver->now.latSpeed;
        if (pos < driver->avoid.lo) {
            diff = driver->avoid.lo - pos;
        } else if (pos > driver->avoid.hi) {
            diff = driver->avoid.hi - pos;
        }
        if ((f32)__fabs(diff) > 0.01f) {
            if (IsAiCarDisconnected(driver->avoid.car)) {
                driver->flags |= 0x40;
                target->speed -= Mph(5.0f);
            }
            driver->avoid.line = driver->now.lateral + diff;
            driver->avoid.push = 0.0f;
            f32 t = FAbs(diff) / Ft(2.0f);
            t = Clamp01(t);
            f32 cur = driver->avoid.weight;
            if (cur < t) {
                f32 m = 1.0f - 0.01f * k;
                driver->avoid.weight = t + m * m * (cur - t);
            } else {
                driver->avoid.weight = t + 0.997f * 0.997f * (cur - t);
            }
            decay = 0;
        } else {
            driver->avoid.push = 0.0f;
        }
    } else {
        driver->avoid.push = 0.0f;
    }
    if (driver->avoid.weight > 0.05f) {
        // The target still tests the line-switch blend (now - switch time < length) here and drops the result,
        // like the dead spin clamp in cardmg DetachWheelFromCar; the original's use of it is unknown.
        // PROVISIONAL: the blend picks the line record the target point is read from (both arms the same here).
        // The empty arm is a register copy that only disappears after scheduling, and the avoidance offset (0xE4)
        // is read after the join: retail's order (an `at` read before the test, as before, scheduled it early).
        int blend = driver->now.time - driver->lines.switchTime < 1.5f;
        AIDriver* line = driver;
        if (blend) {
            line = driver;
        }
        f32 at = driver->avoid.line;
        driver->onOffsetLine = 1;
        V2 ex;
        V2C tgt;
        tgt.x = line->drive.linePos.x + line->drive.lineSide.x * at;
        tgt.y = line->drive.linePos.y + line->drive.lineSide.y * at;
        ex.x = tgt.x;
        f32 xv = target->x;
        f32 yv = target->y;
        V2 c = BlendAvoidanceSnapshot(driver->avoid.weight, xv, yv, tgt, ex.x);
        target->x = c.x;
        target->y = c.y;
    }
    if (decay) {
        driver->avoid.weight *= 0.99f * 0.99f;
    }
}

void ConsiderFollowTarget(AIDriver* driver, s32 id, f32 prediction_time, f32 predicted_side, f32 relative_speed);

int CheckFollowTarget(AIDriver* driver, const NearCar* nearby_car) {
    int id;
    int r = 0;
    int same;
    int ok;
    double ax;
    f32 v;
    f32 dist;
    f32 lim;
    f32 w;
    if (driver->flags & 2) {
        return 0;
    }
    ok = 1;
    v = -nearby_car->vel.y;
    id = nearby_car->other;
    if (!(v > Mph(10.0f))) {
        same = 0;
        if (id == driver->tail.car && v > Mph(5.0f)) {
            same = 1;
        }
        if (!same) {
            ok = 0;
        }
    }
    if (ok && id != driver->rival) {
        v = GetPredictedLineX(nearby_car);
        ax = __fabs(v);
        lim = driver->now.lateral + nearby_car->rel.x;
        dist = (f32)ax;
        w = 5.0f + driver->now.laneHalf;
        dist = dist < lim ? dist : lim;
        if (dist < w) {
            ConsiderFollowTarget(driver, id, nearby_car->pair->time, v, nearby_car->vel.y);
            r = 1;
        }
    }
    return r;
}

void ConsiderFollowTarget(AIDriver* driver, s32 id, f32 prediction_time, f32 predicted_side, f32 relative_speed) {
    driver->tail.count++;
    int ok = 1;
    if (driver->tail.valid) {
        ok = driver->tail.time > prediction_time;
    }
    if (ok) {
        driver->tail.time = prediction_time;
        CarBody* car = GetRaceCarRec(id);
        V2 v;
        v.x = car->world.rot.z.x;
        v.y = car->world.rot.z.z;
        IdealFollower* o = GetDeityCar(id)->Ideal();
        if (o) {
            driver->tail.valid = 1;
            f32 ox;
            f32 vy;
            f32 oy;
            f32 vx;
            vy = v.y;
            oy = o->perp.y;
            ox = o->perp.x;
            vx = v.x;
            f32 s = 1.1f * (ox * vx + oy * vy);
            driver->tail.side = predicted_side;
            driver->tail.car = id;
            driver->tail.predicted_lateral = driver->now.lateral + driver->now.latSpeed * prediction_time;
            driver->tail.relSpeed = relative_speed;
            driver->tail.lateral_heading = s;
        }
    }
}

static inline int SignDiffers(f32 a, f32 b) { return SignBit(a) != SignBit(b); }

static inline void FollowingLineValue(AIDriver* driver, f32 gap, f32 dir, f32 cur, f32& result) {
    f32 to = driver->tail.side - gap * dir;
    f32 from = driver->now.lateral;
    f32 t = Clamp01(InvLerp(0.0f, driver->tail.time, cur));
    result = from + t * (to - from);
}

// Following: while the driver tails another car (0xFC), pick the side to pass on, ease the lateral line toward a
// point beside it and match its speed; then pull the target point toward the follow line by the follow weight,
// which fades out once the car is no longer close.

void SteerAroundFollowedCar(AIDriver* driver, AITarget* target) {
    int fade = 1;
    f32 lo = gAiCarWidth;
    f32 hi = 1.1f * gAiCarLength;
    AITarget* followingDestination;
    if (driver->tail.valid) {
        if (driver->tail.time < 4.0f || driver->tail.count > 1) {
            CountAIFollower(driver, driver->tail.car);
            f32 side;
            f32 k = FAbs(driver->tail.lateral_heading);
            f32 w = lo + k * (hi - lo);
            int mine = 0;
            AIDriver* o = gAiDrivers[driver->tail.car];
            if (o && driver->index == o->tail.car) {
                mine = 1;
            }
            f32 off;
            side = driver->tail.side;
            off = side - driver->tail.predicted_lateral;
            f64 sideMagnitude = __fabs(side);
            f32 margin = 0.6f * (gAiCarWidth + w);
            int wide = (f32)sideMagnitude > driver->now.laneHalf - margin;
            if (wide && SignDiffers(off, side) && !mine) {
                off = side > 0.0f ? 1.0f : -1.0f;
            }
            int moved = 0;
            if (driver->tail.car != driver->tail.lastCar || driver->tail.time > 1.1f) {
                moved = 1;
            }
            if (moved) {
                driver->tail.pass_side_offset = off;
            }
            f32 gap = Ft(3.0f) + 0.5f * (w + gAiCarWidth);
            if (FAbs(off) < gap) {
                int busy = 0;
                if (driver->avoid.right.valid || driver->avoid.left.valid) {
                    busy = 1;
                }
                if (busy && SignDiffers(off, driver->avoid.x)) {
                    RequestAIYield(driver, driver->avoid.car, 0);
                }
                f32 currentOffset = driver->drive.follow_lookahead_time;
                f32 dir = driver->tail.pass_side_offset > 0.0f ? 1.0f : -1.0f;
                f32 followingLine;
                FollowingLineValue(driver, gap, dir, currentOffset, followingLine);
                driver->tail.line = followingLine;
                f32 u = Clamp01(InvLerp(4.0f, 0.7f, driver->tail.time));
                driver->tail.weight = Lerp(driver->tail.weight, Lerp(0.0f, 1.0f, u), 0.5f);
                if (!fn_80193184(driver, driver->tail.car)) {
                    f32 base = driver->now.speed + driver->tail.relSpeed;
                    target->speed = Lerp(target->speed, Lerp(base, target->speed, 0.9f / (f32)driver->tail.count),
                                          driver->tail.weight);
                }
                fade = 0;
            }
            followingDestination = target;
        } else {
            followingDestination = target;
        }
    } else {
        driver->tail.car = -1;
        driver->tail.lastCar = -1;
        followingDestination = target;
    }
    target = followingDestination;
    if (driver->tail.weight > 0.05f) {
        f32 at = driver->tail.line;
        driver->onOffsetLine = 1;
        V2 tgt;
        tgt.x = driver->drive.linePos.x + driver->drive.lineSide.x * at;
        tgt.y = driver->drive.linePos.y + driver->drive.lineSide.y * at;
        *(V2*)target = LerpV2(*target, tgt, driver->tail.weight);
    }
    if (fade) {
        driver->tail.weight *= 0.986f * 0.986f;
    }
}

void SetAiPassTarget(AIDriver* driver, const NearCar* nearby_car, f32 distance, f32 predicted_distance);

/* Helper name unproven: the other car has no AI driver or one that is not asleep. */
static inline int IsAwake(int car) {
    AIDriver* driver = gAiDrivers[car];
    int awake = 1;
    if (driver && driver->asleep) {
        awake = 0;
    }
    return awake;
}

static inline int AdmissionWindow(f32 x, f32 limit, int forward) {
    int result = 0;
    int within = 0;
    if (x < limit && x > -5.0f * gAiCarLength) {
        within = 1;
    }
    if (within && forward) {
        result = 1;
    }
    return result;
}

int ConsiderPassTarget(AIDriver* driver, const NearCar* nearby_car) {
    int r = 0;
    if (!(driver->flags & 4)) {
        int b = 1;
        s32 st = driver->mode;
        f32 hi = 1.2f * gAiCarWidth;
        f32 lim = gAiCarLength + 5.0f * gAiCarLength;
        if (st != 0 && st != 3) {
            b = 0;
        }
        f32 k = b ? 0.5f : 1.0f;
        f32 lateralVelocity = nearby_car->vel.x;
        f32 z = AddScaledF(nearby_car->rel.x, lateralVelocity, k);
        driver->pass.prediction_time = k;
        f32 x = AddScaledF(nearby_car->rel.y, nearby_car->vel.y, k);
        int ahead = nearby_car->rel.y > 0.5f * gAiCarLength;
        int in_window = AdmissionWindow(x, lim, ahead);
        bool aligned = (f32)__fabs(z) < hi;
        int awake = IsAwake(nearby_car->other);
        if (awake && in_window && aligned) {
            SetAiPassTarget(driver, nearby_car, nearby_car->rel.y, x);
            r = 1;
        }
    }
    return r;
}

void SetAiPassTarget(AIDriver* driver, const NearCar* nearby_car, f32 distance, f32 predicted_distance) {
    int ok = 1;
    if (driver->pass.valid && distance > driver->pass.dist) {
        ok = 0;
    }
    if (ok) {
        driver->pass.valid = 1;
        driver->pass.nextDist = predicted_distance;
        driver->pass.dist = distance;
        driver->pass.side = nearby_car->rel.x;
        f32 relative_speed = nearby_car->vel.y;
        driver->pass.carSpeed = (driver->now.speed + relative_speed) - Mph(2.0f);
        driver->pass.car = nearby_car->other;
    }
}


// Lane blending while passing: eases the target lines towards the pass line (by how far into the pass zone the
// car is) and, when the pass slows down, nudges the lateral offset away from the other car.
/* Helper name unproven: the tail of UpdateAiPass; the boundary is needed (in place: UpdateAiPass 99.14 -> 98.84 with b as a local, 97.71 with d->pass.prediction_time written out) */
// PROVISIONAL: original passing input query names/existence unproven.
// Inline boundary supported by MWCC register allocation: exact replay; lo has
// relative window 60.5..61.5 preserving every mapped definition's side.
// Five distinct helper-free bodies miss: plain 62, inner bounds 72, non-rival
// bounds 72, direct length 50, shared AddScaledF bound 20 (asmcmp rows).
// Original helper structure and name unconfirmed.
static inline f32 PassingEaseLow(void) { return gAiCarLength; }
static inline f32 PassingBaseSpeed(const AIDriver* driver) { return driver->pass.carSpeed; }

static inline void EaseAndNudge(AITarget* target, f32 b, AIDriver* driver, f32 lo, f32 hi, f32 x) {
    f32 y = target->k;
    f32 k = Clamp01((driver->pass.nextDist - lo) / (hi - lo));
    target->k = b + (y - b) * k;
    if (driver->avoid.right.valid) {
        driver->pass.hold = 30;
    }
    if (driver->pass.hold == 0 && driver->mode != 3) {
        f32 hi = 10.0f;
        f32 span = hi - 1.0f;
        f32 lim = 4.0f * gAiCarWidth * gAiPushoutFactor;
        f32 r = span * ((x - driver->pass.carSpeed) - Mph(30.0f)) / Mph(60.0f);
        r = span < r ? span : r;
        r = r > 0.0f ? r : 0.0f;
        r = 1.0f + r;
        int go = 0;
        if (driver->pass.nudgeTime < 0.0f || driver->now.time > driver->pass.nudgeTime) {
            go = 1;
        }
        if (go) {
            driver->pass.nudgeTime = -1.0f;
            f32 side = driver->turn == 1 ? -1.0f : 1.0f;
            f32 sgn = driver->pass.side - Ft(2.0f * side) > 0.0f ? 1.0f : -1.0f;
            sgn = -sgn;
            f32 p = driver->pass.nudge + 0.08f * r * sgn;
            p = lim < p ? lim : p;
            p = p > -lim ? p : -lim;
            driver->pass.nudge = p;
        }
    }
}

void UpdateAiPass(AIDriver* driver, AITarget* target) {
    f32 base_speed;
    if (driver->pass.hold > 0) {
        driver->pass.hold--;
    }
    if (driver->pass.valid) {
        if (driver->pass.car != driver->pass.lastCar) {
            driver->pass.nudgeDecay = GetRandomFloatInRange(3, gAiMinHangout, gAiMaxHangout);
            driver->pass.lastCar = driver->pass.car;
        }
        f32 lo = PassingEaseLow();
        f32 hi = lo + 0.8f * driver->tuning.cur.pushSens * lo;
        int ok = 1;
        if (driver->tail.valid && driver->tail.car == driver->pass.car) {
            ok = 0;
        }
        if (driver->pass.car != driver->rival && ok) {
            if ((f32)AbsD(driver->pass.side) < gAiPushLatSensitivity * gAiCarWidth) {
                f32 target_speed = target->speed;
                base_speed = PassingBaseSpeed(driver);
                f32 k = Clamp01((driver->pass.nextDist - lo) / (hi - lo));
                // PROVISIONAL: shared result name/scope unproven; both real stores consume it.
                f32 easedSpeed = base_speed + (target_speed - base_speed) * k;
                driver->pass.speed = target->speed = easedSpeed;
                EaseAndNudge(target, driver->pass.prediction_time, driver, lo, hi, target_speed);
            }
        }
    }
    driver->pass.f154 = 0;
}

void CheckAiCrowdedSides(AIDriver* driver) {
    SideHit* left_hit = &driver->avoid.left;
    SideHit* right_hit = &driver->avoid.right;
    if (left_hit->valid + right_hit->valid + 1 > (int)driver->tuning.cur.checks) {
        int z = driver->turn == 0;
        if (z && left_hit->valid) {
            SetAiLiftTimer(driver, left_hit->Car());
        } else if (!z && right_hit->valid) {
            SetAiLiftTimer(driver, right_hit->Car());
        }
    }
}

void RequestAiCarAutoShift(void* car);
void SetCarHandbrake(void* car, f32 handbrake);
int HasOrbitInfTurbo(int i);
int HasOrbitTree(int i);
int GetOrbitLowGravity(int i);
int IsWithinOrbitRjDistance(int i);
int GetOrbitTurboTap(void);
int IsAboveOrbitThrottle(f32 throttle);


static inline f32 ControlsLateral(const V2& v, AIDriver* driver) {
    f32 ay = driver->drive.dir.y;
    f32 ax = driver->drive.dir.x;
    return v.y * ax + -v.x * ay;
}

// The AI driver's per-frame controls: steering toward the line (or the recovery steer when it is far off), the
// throttle/brake/gear from CalculateThrottleBrakeSplit with speed caps, launch and pit overrides, the reverse-out push, the
// turbo decision and an extra downhill push along the ground when the car is over the turbo speed.
void UpdateAiCarControls(AIDriver* d) {
    f32 stopped;
    f32 throttle = 1.0f;
    stopped = 0.0f;
    f32 brake = 0.0f;
    f32 steer;
    int rev = d->drive.target.speed < stopped;
    int wide = rev ? d->drive.target.y < -1.0f : d->drive.target.y > 1.0f;
    if (wide) {
        V2 v;
        v.x = 0.0f;
        v.y = 1.0f;
        f32 lat = ControlsLateral(v, d);
        if (rev) {
            f32 t = Clamp01(InvLerp(0.0f, 0.05f, (f32)__fabs(stopped)));
            throttle = Lerp(1.0f, 0.0f, t);
            steer = (lat + 0.9f * d->body->avel.y) / d->wheel_lock;
            steer = MIN(1.0f, steer);
            steer = MAX(steer, -1.0f);
        } else {
            steer = lat / d->wheel_lock;
        }
    } else {
        steer = d->drive.target.x;
        steer = MIN(1.0f, steer);
        steer = MAX(steer, -1.0f);
        d->times.f1D4 = d->now.time;
        if (d->now.lateral > 0.0f) {
            d->times.f1E0 = -1000.0f;
        }
        d->flags |= 0x800;
    }
    ApplyAiRaceSpeedPolicy(d);
    if (d->pass.speed != 0.0f) {
        d->drive.target.speed = MIN(d->drive.target.speed, d->pass.speed);
    }
    s32 sign = 1;
    CarBody* car = d->body;
    CalculateThrottleBrakeSplit(&throttle, &brake, &sign, d->drive.target.speed, PSVECDotProduct(&car->mtx.rot.z, &car->vel), d->drive.target.k);
    f32 grip = 0.0f;
    if (d->mode == 1 && GetGreenFlagTime() < d->now.time) {
        brake = 0.0f;
        CarBody* c = d->body;
        f32 speed = PSVECDotProduct(&c->mtx.rot.z, &c->vel);
        f32 hi = Mph(8.0f) + d->drive.target.speed;
        f32 lo = Mph(3.0f) + d->drive.target.speed;
        f32 t = Clamp01((speed - lo) / (hi - lo));
        grip = Lerp(0.0f, 1.0f, t);
        if (AbsFloat(d->drive.target.speed) <= __float_epsilon[0]) {
            brake = 1.0f;
        }
    }
    if (d->talk.liftTimer) {
        if (--d->talk.liftTimer > 10) {
            f32 gap = d->tuning.cur.checks < 2.0f ? Mph(30.0f) : Mph(10.0f);
            if (d->drive.target.speed - d->now.speed < gap) {
                throttle = 0.0f;
            }
        }
    }
    if (d->flags & 0x40) {
        throttle = 0.0f;
    }
    if ((d->flags & 0x1150) == 0x1150) {
        steer = 0.0f;
        brake = 1.0f;
    }
    if (d->mode != 3) {
        brake = MaxF(brake, d->hitBrake);
    }
    switch (d->pitStep) {
    case 2:
        brake = 0.5f;
        throttle = 0.0f;
        break;
    case 1:
        if (d->now.speed > Mph(20.0f)) {
            throttle = MIN(throttle, 0.2f);
        }
        break;
    }
    d->hitBrake *= 0.9025f;
    f32 full = 1.0f;
    if (brake > 0.01f) {
        throttle = 0.0f;
    }
    if (d->body->airborne == 0) {
        steer *= 4.0f;
    }
    ApplySmoothedAiSteering(d, steer);
    SetAiThrottle(d, throttle);
    SetAiBrakeInput(d, brake);
    if (sign == 1) {
        RequestAiCarAutoShift(d->body);
    } else {
        RequestCarGear(d->body, sign);
    }
    SetCarClutchEngagement(d->body, full);
    if (sign == -1) {
        CarBody* c = d->body;
        if (c->airborne >= 3 && c->speed < Mph(40.0f)) {
            f32 k = -Lbf(4000.0f) * Clamp01(throttle);
            RVec3 f;
            f.x = c->mtx.rot.z.x * k;
            f.y = c->mtx.rot.z.y * k;
            f.z = c->mtx.rot.z.z * k;
            d->body->AddForceAt(f, c->mtx.pos);
        }
    }
    if ((d->flags & 0x140) == 0x140) {
        SetAiSteerDamping(d, 0);
        SetCarHandbrake(d->body, 1.0f);
    } else {
        SetCarHandbrake(d->body, grip);
    }
    int pit = 0;
    if (d->body->car_type == kCarPlayer) {
        f32 own = d->now.time;
        f32 other = d->Body()->placement_time;
        if (own - other < 3.0f) {
            pit = 1;
        }
    }
    if (pit) {
        d->flags |= 0x800;
    }
    if (!(d->flags & 0x800)) {
        if (HasOrbitInfTurbo(d->index)) {
            d->body->engineHeat = 0.0f;
        }
        f32 wait = 4.0f;
        int on = ((s32)GetPhysicsRaceOpts()->type >> 19) & 1;
        int late = 0;
        if (d->now.time > d->times.overheat && d->body->car_type != kCarPlayer) {
            late = 1;
        }
        if (on && d->now.time - d->times.turbo > wait) {
            int tap = GetOrbitTurboTap();
            int go = IsAboveOrbitThrottle(d->ctl.throttle) && (!tap || d->now.time - d->times.airborne_start > 0.016683351f);
            int heat = d->body->engineHeat >= 0.55f;
            if (go) {
                if (!heat || late) {
                    d->flags |= 0x400;
                    d->times.turbo = -1000.0f;
                } else if (d->times.turbo < 0.0f) {
                    d->times.turbo = d->now.time;
                }
            }
            int air = d->body->overheatTime > 0.0f;
            if (air) {
                f32 r = PickAiOverheatTime();
                f32 now = d->now.time;
                d->times.turbo = now;
                d->times.overheat = now + r;
            }
        }
    }
    SetCarBoostHeld(d->body, (d->flags >> 10) & 1);
    if (HasOrbitTree(d->index)) {
        d->body->nAdded = 0;
    } else {
        d->body->nAdded = d->body->nSub;
    }
    if (GetOrbitLowGravity(d->index)) {
        d->body->air_gravity_blend = 0.0f;
    } else {
        d->body->air_gravity_blend = 1.0f;
    }
    f32 v = d->now.speed;
    if (v > Mph(100.0f)) {
        f32 over = MIN(Mph(120.0f) * 0.016683351f, d->drive.target.speed - v);
        over = MAX(over, 0.0f);
        if (over > 0.0f && (f32)__fabs(steer) < 0.05f && IsWithinOrbitRjDistance(d->index)) {
            CarBody*& downhillCar = car;
            downhillCar = d->body;
            RVec3 n;
            GetHeightfieldHeight(&n, downhillCar->mtx.pos.x, downhillCar->mtx.pos.z);
            IdealPoint* p = d->lines.cur.il.seg;
            RVec3 dir;
            dir.Set(p->dir.x, 0.0f, p->dir.y);
            RVec3 side;
            PSVECCrossProduct(&n, &dir, &side);
            PSVECCrossProduct(&side, &n, &dir);
            f32 m = PSVECMag(&dir);
            m = MAX(0.01f, m);
            f32 inv = 1.0f / m;
            dir.x *= inv;
            dir.y *= inv;
            dir.z *= inv;
            dir.y *= 1.1f;
            f32 k = over * d->body->mass / 0.016683351f;
            dir.x *= k;
            dir.y *= k;
            dir.z *= k;
            d->body->AddForceAt(dir, downhillCar->mtx.pos);
        }
    }
}

static inline void RemoveFromList(ListedDriver* d) {
    for (int i = 0; i < gAiDriverList.count; i++) {
        if (gAiDriverList.items[i] == d) {
            gAiDriverList.items[i] = gAiDriverList.items[--gAiDriverList.count];
            break;
        }
    }
}

}  // extern "C"

ListedDriver::~ListedDriver(void) { RemoveFromList(this); }

extern "C" {

void AiCarThrown(int car) {
    AIDriver* driver = gAiDrivers[car];
    if (driver->connected) {
        ReactToAICarThrown(driver);
    }
}

void OnAiCarThrown(int car) { AiCarThrown(car); }

}  // extern "C"

u32 AIDriver::Flags(void) { return 0; }

